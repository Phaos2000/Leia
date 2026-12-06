# Elevated entry point for isolated guest provisioning (no host reboot or security changes).
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$log=Join-Path $root ('local-test\leia-hyperv\provision-transcript-{0:yyyyMMdd-HHmmss}.txt' -f (Get-Date))
Start-Transcript -Path $log
try{
    if((Get-Service vmms).Status -ne 'Running'){throw 'VMMS not running; stop before provisioning'}
    $os=Get-CimInstance Win32_OperatingSystem
    if($os.FreePhysicalMemory -lt 3400000){throw 'Insufficient free host RAM for 2560 MiB guest plus headroom'}
    & (Join-Path $PSScriptRoot 'provision_win10_guest.ps1') -Provision -GuestMemoryMB 2560
}catch{
    Write-Error $_ -ErrorAction Continue
    throw
}finally{Stop-Transcript}
