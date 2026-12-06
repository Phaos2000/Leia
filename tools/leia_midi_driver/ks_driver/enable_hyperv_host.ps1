# Approved host Hyper-V provisioning step. Does not restart Windows.
# Does not change Secure Boot, HVCI, driver signing, or any MIDI registry data.
[CmdletBinding()]
param([switch]$EnableHyperV)
$ErrorActionPreference='Stop'
if(!$EnableHyperV){throw 'Explicit -EnableHyperV switch required'}
$id=[Security.Principal.WindowsIdentity]::GetCurrent()
$p=New-Object Security.Principal.WindowsPrincipal($id)
if(!$p.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){throw 'Administrator required'}
$repo=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$logDir=Join-Path $repo 'local-test\leia-hyperv'
New-Item -ItemType Directory -Force -Path $logDir | Out-Null
$log=Join-Path $logDir ('enable-{0:yyyyMMdd-HHmmss}.txt' -f (Get-Date))
Start-Transcript -Path $log
try {
    $os=Get-CimInstance Win32_OperatingSystem
    $cpu=Get-CimInstance Win32_Processor
    if($os.Caption -notmatch 'Windows 10 Pro|Windows 10 Enterprise|Windows 10 Education|Windows 11 Pro|Windows 11 Enterprise|Windows 11 Education' -or $os.OSArchitecture -ne '64-bit'){throw 'Unexpected or unsupported host OS'}
    if(!$cpu.VirtualizationFirmwareEnabled -or !$cpu.SecondLevelAddressTranslationExtensions){throw 'Required CPU virtualization capability unavailable'}
    $before=Get-WindowsOptionalFeature -Online -FeatureName Microsoft-Hyper-V-All
    "BEFORE: $($before.State)"
    if($before.State -eq 'Enabled'){"Already enabled"}
    elseif($before.State -eq 'EnablePending'){"Already pending restart"}
    elseif($before.State -eq 'Disabled'){
        $r=Enable-WindowsOptionalFeature -Online -FeatureName Microsoft-Hyper-V-All -All -NoRestart
        $r | Format-List
    }else{throw "Unexpected feature state $($before.State)"}
    $after=Get-WindowsOptionalFeature -Online -FeatureName Microsoft-Hyper-V-All
    "AFTER: $($after.State)"
    'COMPLETE: no automatic reboot'
} catch {
    "FAILED: $($_.Exception.Message)"
    throw
} finally {Stop-Transcript}
