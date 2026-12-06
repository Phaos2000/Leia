# Creates an isolated Generation 2 VM from the verified evaluation ISO.
# No host security setting changes, no host reboots; formats ONLY a new VHDX.
[CmdletBinding()]
param([switch]$Provision,[switch]$Plan,[ValidateRange(2048,4096)][int]$GuestMemoryMB=4096)
$guestMemory=[int64]$GuestMemoryMB*1MB
$ErrorActionPreference='Stop'
$repo=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$root=Join-Path $repo 'local-test\leia-hyperv'
$iso=Join-Path $root 'media\Win10-Enterprise-Eval-22H2-x64-en-us.iso'
$expected='EF7312733A9F5D7D51CFA04AC497671995674CA5E1058D5164D6028F0938D668'
$name='Leia-Win10-19045-Test'
$package=Join-Path $root 'guest-payload'
function AnswerXml([string]$password){
    $escaped=[System.Security.SecurityElement]::Escape($password)
    @"
<?xml version="1.0" encoding="utf-8"?>
<unattend xmlns="urn:schemas-microsoft-com:unattend" xmlns:wcm="http://schemas.microsoft.com/WMIConfig/2002/State">
  <settings pass="specialize">
    <component name="Microsoft-Windows-Shell-Setup" processorArchitecture="amd64" publicKeyToken="31bf3856ad364e35" language="neutral" versionScope="nonSxS">
      <ComputerName>LEIA-TEST</ComputerName>
      <RegisteredOwner>Leia Driver Testing</RegisteredOwner>
    </component>
  </settings>
  <settings pass="oobeSystem">
    <component name="Microsoft-Windows-International-Core" processorArchitecture="amd64" publicKeyToken="31bf3856ad364e35" language="neutral" versionScope="nonSxS">
      <InputLocale>en-US</InputLocale><SystemLocale>en-US</SystemLocale><UILanguage>en-US</UILanguage><UserLocale>en-US</UserLocale>
    </component>
    <component name="Microsoft-Windows-Shell-Setup" processorArchitecture="amd64" publicKeyToken="31bf3856ad364e35" language="neutral" versionScope="nonSxS">
      <OOBE><HideEULAPage>true</HideEULAPage><HideOnlineAccountScreens>true</HideOnlineAccountScreens><HideWirelessSetupInOOBE>true</HideWirelessSetupInOOBE><ProtectYourPC>1</ProtectYourPC></OOBE>
      <UserAccounts><LocalAccounts><LocalAccount wcm:action="add">
        <Name>LeiaTestAdmin</Name><Group>Administrators</Group><DisplayName>Leia Test Administrator</DisplayName>
        <Password><Value>$escaped</Value><PlainText>true</PlainText></Password>
      </LocalAccount></LocalAccounts></UserAccounts>
    </component>
  </settings>
</unattend>
"@
}
if($Plan){
    [xml]$xml=AnswerXml 'sample&<>'
    if($xml.DocumentElement.LocalName -ne 'unattend'){throw 'Answer file invalid'}
    if(!$xml.OuterXml.Contains('sample&amp;&lt;&gt;')){throw 'XML escaping failed'}
    "VM=$name"
    "ISO=$iso"
    "64 GiB dynamic VHDX; $GuestMemoryMB MiB RAM; 2 vCPU; disconnected network; Secure Boot enabled; no auto-start."
    'PLAN ONLY: XML parse and escape passed. No VM or disk changes.'
    exit 0
}
if(!$Provision){throw 'Explicit -Provision required'}
$p=New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if(!$p.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){throw 'Administrator required'}
if(!(Get-CimInstance Win32_ComputerSystem).HypervisorPresent){throw 'Hypervisor is not active; host restart required'}
Import-Module Hyper-V
if(Get-VM -Name $name -ErrorAction SilentlyContinue){throw 'VM name already exists; not replacing'}
if(!(Test-Path $iso -PathType Leaf)){throw 'Verified ISO is missing'}
if((Get-FileHash $iso -Algorithm SHA256).Hash -ne $expected){throw 'ISO hash mismatch'}
if((Get-PSDrive D).Free -lt 80GB){throw 'Insufficient space for disposable guest'}
if(!(Test-Path "$package\SHA256SUMS.txt")){throw 'Staged Leia package missing'}
foreach($line in Get-Content "$package\SHA256SUMS.txt"){
    if($line -notmatch '^([A-F0-9]{64})  (.+)$'){throw 'Invalid payload manifest'}
    $expectedFileHash=$Matches[1]; $relative=$Matches[2]
    $full=[IO.Path]::GetFullPath((Join-Path $package $relative))
    if(!$full.StartsWith($package+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Manifest path escapes payload'}
    if((Get-FileHash -LiteralPath $full -Algorithm SHA256).Hash -ne $expectedFileHash){throw "Payload changed: $relative"}
}
$run=Join-Path $root ('guest-{0:yyyyMMdd-HHmmss}' -f (Get-Date))
if(Test-Path $run){throw 'Output exists'}
New-Item -ItemType Directory $run | Out-Null
$log=Join-Path $run 'provision.log'
function Log($message){("[$(Get-Date -Format o)] $message") | Tee-Object -FilePath $log -Append}
$vhd=Join-Path $run 'Windows10.vhdx'
$mountedIso=$false
$mountedVhd=$false
$cred=$null
try {
    Log 'Mount verified installation ISO read-only'
    $img=Get-DiskImage -ImagePath $iso
    if($img.Attached){throw 'ISO is already mounted externally; not changing its mount'}
    Mount-DiskImage -ImagePath $iso -Access ReadOnly | Out-Null
    $mountedIso=$true
    $vol=@(Get-DiskImage -ImagePath $iso | Get-Volume | Where-Object DriveLetter)
    if($vol.Count -ne 1){throw 'Unexpected ISO volume count'}
    $disc="$($vol[0].DriveLetter):\"
    $wim=Join-Path $disc 'sources\install.wim'
    if(!(Test-Path $wim)){ $wim=Join-Path $disc 'sources\install.esd' }
    if(!(Test-Path $wim)){throw 'Installation image not present'}
    $im=@(Get-WindowsImage -ImagePath $wim | Where-Object ImageName -eq 'Windows 10 Enterprise Evaluation')
    if($im.Count -ne 1){throw 'Unexpected evaluation image name or count'}
    $details=Get-WindowsImage -ImagePath $wim -Index $im[0].ImageIndex
    if("$($details.Version)" -notmatch '^10\.0\.1904[15]\.' -or "$($details.Architecture)" -notmatch '^(9|x64|amd64)$'){
        throw "Unexpected source image version or architecture: $($details.Version), $($details.Architecture)"
    }
    Log "Image index $($im[0].ImageIndex): $($im[0].ImageName), $($details.Version)"
    Log 'Allocate a NEW dynamic VHDX'
    New-VHD -Path $vhd -Dynamic -SizeBytes 64GB | Out-Null
    $mount=Mount-VHD -Path $vhd -PassThru
    $mountedVhd=$true
    $disk=Get-Disk -Number $mount.DiskNumber
    if((Get-VHD -Path $vhd).DiskNumber -ne $disk.Number -or $disk.IsBoot -or $disk.IsSystem -or
       $disk.PartitionStyle -ne 'RAW' -or $disk.Size -ne 64GB -or
       "$($disk.BusType)" -notmatch 'Virtual|File Backed'){
        throw 'Refusing to initialize: disk identity or blank-state check failed'
    }
    if(@(Get-Partition -DiskNumber $disk.Number -ErrorAction SilentlyContinue).Count){throw 'New disk unexpectedly has partitions'}
    Log "Verified disposable virtual disk number $($disk.Number)"
    Initialize-Disk -Number $disk.Number -PartitionStyle GPT | Out-Null
    $efi=New-Partition -DiskNumber $disk.Number -Size 260MB -GptType '{c12a7328-f81f-11d2-ba4b-00a0c93ec93b}' -AssignDriveLetter
    $msr=New-Partition -DiskNumber $disk.Number -Size 16MB -GptType '{e3c9e316-0b5c-4db8-817d-f92df00215ae}'
    $os=New-Partition -DiskNumber $disk.Number -UseMaximumSize -GptType '{ebd0a0a2-b9e5-4433-87c0-68b6b72699c7}' -AssignDriveLetter
    if(!$efi.DriveLetter -or !$os.DriveLetter -or $efi.DriveLetter -eq $os.DriveLetter){throw 'Unexpected partition access paths'}
    foreach($part in @($efi,$msr,$os)){
        if($part.DiskNumber -ne $disk.Number){throw 'Partition identity changed'}
    }
    Format-Volume -Partition $efi -FileSystem FAT32 -NewFileSystemLabel LEIAEFI -Confirm:$false | Out-Null
    Format-Volume -Partition $os -FileSystem NTFS -NewFileSystemLabel LEIAOS -Confirm:$false | Out-Null
    $e="$($efi.DriveLetter):\"
    $w="$($os.DriveLetter):\"
    if((Get-Partition -DriveLetter $efi.DriveLetter).DiskNumber -ne $disk.Number -or
       (Get-Partition -DriveLetter $os.DriveLetter).DiskNumber -ne $disk.Number){throw 'Drive letters no longer belong to virtual disk'}
    Log 'Apply evaluation OS image to guest-only Windows partition'
    Expand-WindowsImage -ImagePath $wim -Index $im[0].ImageIndex -ApplyPath $w -CheckIntegrity | Out-Null
    if(!(Test-Path (Join-Path $w 'Windows\System32\ntoskrnl.exe'))){throw 'Expected Windows directory missing'}
    # Random guest-only credential; encrypted for this Windows user on the host.
    $bytes=New-Object byte[] 24
    $rng=[System.Security.Cryptography.RandomNumberGenerator]::Create()
    try{$rng.GetBytes($bytes)}finally{$rng.Dispose()}
    $password=[Convert]::ToBase64String($bytes)+'aA7!'
    $secure=ConvertTo-SecureString $password -AsPlainText -Force
    $cred=New-Object System.Management.Automation.PSCredential('LEIA-TEST\LeiaTestAdmin',$secure)
    $cred | Export-Clixml -LiteralPath (Join-Path $run 'guest-credential.xml')
    $panther=Join-Path $w 'Windows\Panther'
    New-Item -ItemType Directory -Force $panther | Out-Null
    AnswerXml $password | Set-Content -LiteralPath (Join-Path $panther 'unattend.xml') -Encoding UTF8
    $password=$null
    Log 'Write UEFI boot files to guest EFI partition only'
    & bcdboot.exe (Join-Path $w 'Windows') /s "$($efi.DriveLetter):" /f UEFI
    if($LASTEXITCODE -ne 0){throw "Guest BCDBoot failed: $LASTEXITCODE"}
    if(!(Test-Path (Join-Path $e 'EFI\Microsoft\Boot\BCD'))){throw 'Guest BCD missing'}
} finally{
    if($mountedVhd){Dismount-VHD -Path $vhd}
    if($mountedIso){Dismount-DiskImage -ImagePath $iso | Out-Null}
}
Log 'Register new guest VM'
New-VM -Name $name -Generation 2 -Path $run -VHDPath $vhd -MemoryStartupBytes $guestMemory | Out-Null
Set-VMProcessor -VMName $name -Count 2
Set-VMMemory -VMName $name -DynamicMemoryEnabled $false -StartupBytes $guestMemory
Set-VM -Name $name -AutomaticStartAction Nothing -AutomaticStopAction ShutDown -CheckpointType Standard
Get-VMNetworkAdapter -VMName $name | Where-Object SwitchName | Disconnect-VMNetworkAdapter
if(@(Get-VMNetworkAdapter -VMName $name | Where-Object SwitchName).Count){throw 'Guest network still connected'}
Set-VMFirmware -VMName $name -EnableSecureBoot On -SecureBootTemplate MicrosoftWindows
Get-VM -Name $name | Format-List Name,State,Generation,MemoryStartup,ProcessorCount
Get-VMFirmware -VMName $name | Format-List SecureBoot,SecureBootTemplate
Start-VM -Name $name | Out-Null
Log 'Guest started; waiting for PowerShell Direct (no network)'
$session=$null
for($i=0;$i -lt 100;$i++){
    try{$session=New-PSSession -VMName $name -Credential $cred -ErrorAction Stop; break}catch{Start-Sleep 6}
}
if(!$session){throw 'Guest not reachable with PowerShell Direct yet; retain VM and logs'}
try{
    $guest=Invoke-Command -Session $session -ScriptBlock {
        $os=Get-CimInstance Win32_OperatingSystem
        $cs=Get-CimInstance Win32_ComputerSystem
        [pscustomobject]@{Caption=$os.Caption; Build=$os.BuildNumber; Model=$cs.Model; ComputerName=$env:COMPUTERNAME}
    }
    $guest | Format-List
    if($guest.Build -ne '19045' -or $guest.Model -notmatch 'Virtual Machine' -or $guest.ComputerName -ne 'LEIA-TEST'){throw 'Unexpected guest identity/build'}
    Invoke-Command -Session $session -ScriptBlock {New-Item -ItemType Directory -Force C:\LeiaTest | Out-Null}
    Copy-Item -Path "$package\*" -Destination C:\LeiaTest -ToSession $session -Recurse
    Invoke-Command -Session $session -ScriptBlock {
        Set-Content C:\LeiaTest\LeiaDisposableVm.marker 'Isolated Leia driver test VM'
        $f='C:\Windows\Panther\unattend.xml'
        if(Test-Path $f){Remove-Item -LiteralPath $f -Force}
        & C:\LeiaTest\probe64.exe
        "PROBE_EXIT=$LASTEXITCODE"
    }
}finally{Remove-PSSession $session}
Checkpoint-VM -Name $name -SnapshotName Clean-Windows10-19045
Log 'CLEAN GUEST READY; guest security unchanged; no Leia driver installed'
