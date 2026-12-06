# Read-only baseline for the isolated Leia VM; no security or driver operations.
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$root=Join-Path $root 'local-test\leia-hyperv'
$name='Leia-Win10-19045-Test'
$vm=Get-VM -Name $name
if($vm.Generation -ne 2 -or $vm.State -ne 'Running'){throw 'Unexpected VM generation or state'}
if(@(Get-VMNetworkAdapter -VMName $name | Where-Object SwitchName).Count){throw 'Guest is network-connected'}
if((Get-VMFirmware -VMName $name).SecureBoot -ne 'On'){throw 'Expected clean guest Secure Boot On'}
if(!(Get-VMSnapshot -VMName $name -Name Clean-Windows10-19045 -ErrorAction SilentlyContinue)){throw 'Clean checkpoint missing'}
$run=Get-ChildItem -LiteralPath $root -Directory -Filter 'guest-20*' | Where-Object {Test-Path (Join-Path $_.FullName 'guest-credential.xml')} | Sort LastWriteTime -Descending | Select -First 1
if(!$run){throw 'Guest setup credential not found'}
if(@(Get-VMHardDiskDrive -VMName $name | Where-Object {$_.Path -like ($run.FullName+'\*')}).Count -ne 1){throw 'VM disk location mismatch'}
$cred=Import-Clixml -LiteralPath (Join-Path $run.FullName 'guest-credential.xml')
$dest=Join-Path $run.FullName ('baseline-{0:yyyyMMdd-HHmmss}' -f (Get-Date))
New-Item -ItemType Directory $dest | Out-Null
Start-Transcript -Path (Join-Path $dest 'host-transcript.txt')
$s=$null
try{
    $s=New-PSSession -VMName $name -Credential $cred
    $e=Invoke-Command -Session $s -ScriptBlock {
        $ErrorActionPreference='Stop'
        $os=Get-CimInstance Win32_OperatingSystem
        $cs=Get-CimInstance Win32_ComputerSystem
        if($os.BuildNumber -ne '19045' -or $cs.Model -ne 'Virtual Machine' -or $env:COMPUTERNAME -ne 'LEIA-TEST' -or !(Test-Path C:\LeiaTest\LeiaDisposableVm.marker)){throw 'Unexpected guest identity'}
        if(!(Confirm-SecureBootUEFI)){throw 'Expected Secure Boot'}
        $e='C:\LeiaTest\evidence-'+(Get-Date -Format yyyyMMdd-HHmmss)
        & C:\LeiaTest\vm_acceptance.ps1 -Phase Baseline -EvidenceDir $e -AllowUnsaturatedBaseline | Out-Host
        $e
    }
    Copy-Item -FromSession $s -Path "$e\*" -Destination $dest -Recurse
    Set-Content -LiteralPath (Join-Path $dest 'guest-evidence-path.txt') $e
    'BASELINE COMPLETE'
}finally{if($s){Remove-PSSession $s};Stop-Transcript}
