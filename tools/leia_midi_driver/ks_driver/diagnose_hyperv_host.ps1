# Read-only diagnostics plus a normal start of the already-enabled VMMS service.
# No host configuration, pagefile, boot, security, registry, or driver changes.
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$log=Join-Path $root ('local-test\leia-hyperv\vmms-diagnostic-{0:yyyyMMdd-HHmmss}.txt' -f (Get-Date))
Start-Transcript -Path $log
try {
    $admin=([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    if(!$admin){throw 'Administrator required'}
    Get-CimInstance Win32_OperatingSystem | Select TotalVisibleMemorySize,FreePhysicalMemory,TotalVirtualMemorySize,FreeVirtualMemory | Format-List
    Get-Service vmms | Format-List Name,Status,StartType
    try { Start-Service vmms -ErrorAction Stop } catch { Write-Warning $_.Exception.Message }
    Get-Service vmms | Format-List Name,Status,StartType
    foreach($channel in 'Microsoft-Windows-Hyper-V-VMMS-Admin','Microsoft-Windows-Hyper-V-Hypervisor-Admin'){
        Get-WinEvent -LogName $channel -MaxEvents 12 -ErrorAction SilentlyContinue | Format-List TimeCreated,Id,LevelDisplayName,Message
    }
    Get-WinEvent -FilterHashtable @{LogName='System';ProviderName='Service Control Manager';StartTime=(Get-Date).AddHours(-4)} -ErrorAction SilentlyContinue | Where-Object Message -match 'Hyper-V Virtual Machine Management|vmms' | Select -First 8 | Format-List TimeCreated,Id,Message
    if((Get-Service vmms).Status -eq 'Running'){Get-VM | Format-Table Name,State}
} finally { Stop-Transcript }
