# GUEST ONLY. This is an experimental signing/install harness, not a release installer.
# Does not change host security, reboot, or invoke any action without approval switches.
[CmdletBinding()]
param(
    [ValidateSet('ConfigureTestSigning','SignAndInstall','Remove')] [string]$Action,
    [switch]$ApprovedGuestTestSigning,
    [switch]$ApprovedGuestDriverOperation
)
$ErrorActionPreference='Stop'
$cs=Get-CimInstance Win32_ComputerSystem
$os=Get-CimInstance Win32_OperatingSystem
if($cs.Manufacturer -ne 'Microsoft Corporation' -or $cs.Model -ne 'Virtual Machine' -or $env:COMPUTERNAME -ne 'LEIA-TEST' -or $os.BuildNumber -ne '19045'){
    throw 'REFUSED: not the identified disposable Windows 10 Hyper-V guest'
}
if($PSScriptRoot -ne 'C:\LeiaTest' -or !(Test-Path 'C:\LeiaTest\LeiaDisposableVm.marker' -PathType Leaf)){
    throw 'REFUSED: missing guest-only package marker or unexpected path'
}
$p=New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if(!$p.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){throw 'Guest administrator required'}
if(!$Action){throw 'Explicit action required'}
$devcon='C:\LeiaTest\tools\devcon.exe'
$sign='C:\LeiaTest\tools\sign\signtool.exe'
$inf2cat='C:\LeiaTest\tools\inf2cat\Inf2Cat.exe'
$hardware='ROOT\LEIAMIDIKS'
$work='C:\LeiaTest\driver-signed'
function CheckExit($label,[int[]]$accepted=@(0)){
    if($LASTEXITCODE -notin $accepted){throw "$label failed: $LASTEXITCODE"}
}
function OwnDevices{
    @(Get-PnpDevice -Class MEDIA -ErrorAction Stop | Where-Object {
        $ids=(Get-PnpDeviceProperty -InstanceId $_.InstanceId -KeyName DEVPKEY_Device_HardwareIds -ErrorAction SilentlyContinue).Data
        $ids -contains $hardware
    })
}
if($Action -eq 'ConfigureTestSigning'){
    if(!$ApprovedGuestTestSigning){throw 'Explicit guest-only security approval required'}
    if(Confirm-SecureBootUEFI){throw 'Guest Secure Boot is still enabled; firmware operation must be separately authorized'}
    & bcdedit.exe /set '{current}' testsigning on
    CheckExit 'Guest test-signing BCD change'
    'GUEST ONLY: test signing set, guest restart required; not restarted automatically'
    exit 0
}
if(!$ApprovedGuestDriverOperation){throw 'Explicit guest driver operation approval required'}
if($Action -eq 'SignAndInstall'){
    if(!$ApprovedGuestTestSigning){throw 'Explicit guest-only test-signing approval required'}
    if(Confirm-SecureBootUEFI){throw 'Guest Secure Boot still enabled'}
    $bcd=@(& bcdedit.exe /enum '{current}')
    CheckExit 'Guest BCD read'
    if(!($bcd -match '^testsigning\s+Yes\s*$')){throw 'Guest test signing not enabled'}
    if(@(OwnDevices).Count){throw 'Leia device exists; refusing duplicate root creation'}
    if(Test-Path $work){throw 'Signing work directory already exists; not overwriting'}
    foreach($f in @($devcon,$sign,$inf2cat,'C:\LeiaTest\LeiaMidiKs.sys','C:\LeiaTest\LeiaMidiKs.inf')){
        if(!(Test-Path $f -PathType Leaf)){throw "Missing $f"}
    }
    $expected='F3F7137CA7E5051AF064191849B7B7437231F953CD35FAE3B07A8CBFEE5CC9C7'
    if((Get-FileHash C:\LeiaTest\LeiaMidiKs.sys -Algorithm SHA256).Hash -ne $expected){throw 'Unsigned SYS hash mismatched'}
    New-Item -ItemType Directory $work | Out-Null
    Copy-Item C:\LeiaTest\LeiaMidiKs.sys,C:\LeiaTest\LeiaMidiKs.inf $work
    $cert=New-SelfSignedCertificate -Type CodeSigningCert -Subject ('CN=Leia Disposable VM Test '+[Guid]::NewGuid()) -CertStoreLocation Cert:\LocalMachine\My -KeyExportPolicy NonExportable -KeyAlgorithm RSA -KeyLength 2048 -HashAlgorithm SHA256 -NotAfter (Get-Date).AddDays(90)
    $thumb=$cert.Thumbprint
    Set-Content -LiteralPath "$work\certificate-thumbprint.txt" $thumb
    $public=Join-Path $work 'LeiaDisposableTest.cer'
    Export-Certificate -Cert $cert -FilePath $public | Out-Null
    Import-Certificate -FilePath $public -CertStoreLocation Cert:\LocalMachine\Root | Out-Null
    Import-Certificate -FilePath $public -CertStoreLocation Cert:\LocalMachine\TrustedPublisher | Out-Null
    & $sign sign /sm /s My /sha1 $thumb /fd SHA256 "$work\LeiaMidiKs.sys"
    CheckExit 'SYS test signature'
    # Catalog must be generated AFTER embedded SYS signing.
    & $inf2cat "/driver:$work" /os:10_VB_X64 /verbose
    CheckExit 'Catalog generation'
    if(!(Test-Path "$work\LeiaMidiKs.cat" -PathType Leaf)){throw 'Catalog missing'}
    & $sign sign /sm /s My /sha1 $thumb /fd SHA256 "$work\LeiaMidiKs.cat"
    CheckExit 'Catalog test signature'
    foreach($f in @("$work\LeiaMidiKs.sys","$work\LeiaMidiKs.cat")){
        & $sign verify /pa /v $f
        CheckExit 'Local test signature verification'
    }
    & $devcon install "$work\LeiaMidiKs.inf" $hardware
    CheckExit 'Guest root device installation' @(0,1)
    $devices=@(OwnDevices)
    if($devices.Count -ne 1){throw 'Unexpected device count after install'}
    $d=$devices[0]
    $service=(Get-PnpDeviceProperty -InstanceId $d.InstanceId -KeyName DEVPKEY_Device_Service).Data
    $inf=(Get-PnpDeviceProperty -InstanceId $d.InstanceId -KeyName DEVPKEY_Device_DriverInfPath).Data
    if($service -ne 'LeiaMidiKs' -or $inf -notmatch '^oem\d+\.inf$'){throw 'PnP device did not bind expected service/INF'}
    [pscustomobject]@{InstanceId=$d.InstanceId;Service=$service;Inf=$inf;Status=$d.Status;Thumbprint=$thumb} | ConvertTo-Json | Set-Content "$work\owned-device.json"
    $d | Format-List FriendlyName,Status,InstanceId
    'GUEST INSTALL ATTEMPT COMPLETE: check PnP status, WinMM and reboot persistence; not a production signature'
    exit 0
}
if($Action -eq 'Remove'){
    if(!(Test-Path "$work\owned-device.json")){throw 'No exact ownership record; refusing removal'}
    $owned=Get-Content -Raw "$work\owned-device.json" | ConvertFrom-Json
    $devices=@(OwnDevices)
    if($devices.Count -ne 1 -or $devices[0].InstanceId -ne $owned.InstanceId -or $owned.Service -ne 'LeiaMidiKs' -or $owned.Inf -notmatch '^oem\d+\.inf$'){throw 'Ownership mismatch; refusing removal'}
    $currentService=(Get-PnpDeviceProperty -InstanceId $owned.InstanceId -KeyName DEVPKEY_Device_Service).Data
    $currentInf=(Get-PnpDeviceProperty -InstanceId $owned.InstanceId -KeyName DEVPKEY_Device_DriverInfPath).Data
    if($currentService -ne $owned.Service -or $currentInf -ne $owned.Inf){throw 'Current PnP identity mismatch'}
    & $devcon remove ('@'+$owned.InstanceId)
    CheckExit 'Guest exact instance removal' @(0,1)
    & pnputil.exe /delete-driver $owned.Inf /uninstall
    CheckExit 'Guest exact OEM INF removal'
    if(@(OwnDevices).Count){throw 'Owned device still exists'}
    foreach($store in 'My','Root','TrustedPublisher'){
        $certPath="Cert:\LocalMachine\$store\$($owned.Thumbprint)"
        if(Test-Path $certPath){Remove-Item -LiteralPath $certPath}
    }
    'GUEST REMOVED: exact PnP device, OEM INF and test certificate; no host changes'
}
