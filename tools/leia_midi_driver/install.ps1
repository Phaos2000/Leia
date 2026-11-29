<#
.SYNOPSIS
  Installs the Leia WinMM user-mode MIDI driver (one "Leia" output and one "Leia" input).

.DESCRIPTION
  What it changes, and nothing else:
    1. Copies leiamidi64.drv to C:\Windows\System32 and leiamidi32.drv to C:\Windows\SysWOW64.
       An existing file of the same name is never overwritten (an identical copy is reused).
    2. Adds one string value midiN = leiamidi64.drv under
         HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32
       and one value midiN = leiamidi32.drv under
         HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows NT\CurrentVersion\Drivers32
       using the first free name of midi1 .. midi9. An existing value is never changed,
       except with -ReplaceDuplicate (below).
  Before any change it:
    - exports both Drivers32 keys to .reg files in the backup folder;
    - creates a System Restore point (or stops, unless -NoRestorePoint is given).
  It writes install-state.json in the backup folder; uninstall.ps1 reads it and removes
  exactly what is listed there.

  Run from an elevated 64-bit PowerShell. -WhatIf shows the plan and changes nothing
  except writing the registry backups.

  See D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_DRIVER.md.

.PARAMETER DriverFolder
  Folder holding leiamidi64.drv and leiamidi32.drv (the output folder of build.cmd).

.PARAMETER BackupFolder
  Where the .reg backups and install-state.json go. Default:
  <repository>\local-test\leia-midi-driver-install

.PARAMETER NoRestorePoint
  Go on without a new restore point (for example when System Restore is off).

.PARAMETER ReplaceDuplicate
  Used only when no midi1..midi9 name is free. Windows loads wdmaud.drv once however many
  values name it, so a repeated wdmaud.drv value is a spare copy. This option replaces the
  value named by -Slot (default midi9) in both keys, but only while it holds wdmaud.drv and
  another value of the same key also holds wdmaud.drv. The value 'midi' is never touched.
  install-state.json records the old data; uninstall.ps1 puts it back.
  Windows 10 (2004 and later) may rebuild these values at restart, which would undo the
  swap; check for the "Leia" port after a restart.

.PARAMETER Slot
  The value -ReplaceDuplicate replaces (midi1 .. midi9). Default midi9.

.PARAMETER TestRoot
  For the automated test only: uses fake keys under HKCU:\Software\LeiaDriverTest and fake
  system folders under this folder; skips the administrator check and the restore point.
  HKLM and C:\Windows are never touched in this mode.
#>
[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [Parameter(Mandatory = $true)][string]$DriverFolder,
    [string]$BackupFolder = (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'local-test\leia-midi-driver-install'),
    [switch]$NoRestorePoint,
    [switch]$ReplaceDuplicate,
    [ValidatePattern('^midi[1-9]$')][string]$Slot = 'midi9',
    [string]$TestRoot
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ($TestRoot) {
    $Key64 = 'HKCU:\Software\LeiaDriverTest\Drivers32'
    $Key32 = 'HKCU:\Software\LeiaDriverTest\WOW6432Node\Drivers32'
    $RegKey64 = 'HKCU\Software\LeiaDriverTest\Drivers32'
    $RegKey32 = 'HKCU\Software\LeiaDriverTest\WOW6432Node\Drivers32'
    $Sys64 = Join-Path $TestRoot 'System32'
    $Sys32 = Join-Path $TestRoot 'SysWOW64'
    $NoRestorePoint = $true
} else {
    $Key64 = 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32'
    $Key32 = 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows NT\CurrentVersion\Drivers32'
    $RegKey64 = 'HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32'
    $RegKey32 = 'HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows NT\CurrentVersion\Drivers32'
    $Sys64 = Join-Path $env:windir 'System32'
    $Sys32 = Join-Path $env:windir 'SysWOW64'
}
$SlotNames = 1..9 | ForEach-Object { "midi$_" }   # midi0 is not valid; 'midi' itself is the first in-box slot
$InBox = 'wdmaud.drv'

function Stop-Install([string]$why) {
    Write-Host "Nothing installed: $why" -ForegroundColor Red
    exit 1
}

# --- checks ---------------------------------------------------------------
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $TestRoot -and -not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Stop-Install 'run this from an elevated (administrator) PowerShell.'
}
if (-not [Environment]::Is64BitOperatingSystem) { Stop-Install 'this script is for 64-bit Windows.' }
if (-not [Environment]::Is64BitProcess) {
    Stop-Install 'run it from 64-bit PowerShell (32-bit PowerShell sees a redirected System32 and registry).'
}
$src64 = Join-Path $DriverFolder 'leiamidi64.drv'
$src32 = Join-Path $DriverFolder 'leiamidi32.drv'
foreach ($f in $src64, $src32) { if (-not (Test-Path -LiteralPath $f -PathType Leaf)) { Stop-Install "missing $f (run build.cmd first)." } }
foreach ($k in $Key64, $Key32) { if (-not (Test-Path -LiteralPath $k)) { Stop-Install "registry key $k does not exist." } }

function Get-DriverValues([string]$key) {
    $props = Get-ItemProperty -LiteralPath $key
    $out = @{}
    foreach ($p in $props.PSObject.Properties) {
        if ($p.Name -like 'PS*') { continue }
        $out[$p.Name] = [string]$p.Value
    }
    return $out
}
$vals64 = Get-DriverValues $Key64
$vals32 = Get-DriverValues $Key32

foreach ($pair in @(@($vals64, 'leiamidi64.drv', $Key64), @($vals32, 'leiamidi32.drv', $Key32))) {
    foreach ($name in $pair[0].Keys) {
        if ($pair[0][$name] -ieq $pair[1]) { Stop-Install "already installed: $($pair[2]) has $name = $($pair[1])." }
    }
}

# A name free in both keys is preferred so both programs see the same slot name.
$free64 = @($SlotNames | Where-Object { -not $vals64.ContainsKey($_) })
$free32 = @($SlotNames | Where-Object { -not $vals32.ContainsKey($_) })
$replace64 = $null; $replace32 = $null   # old data of a replaced value, or $null when the value is new
if ($free64.Count -gt 0 -and $free32.Count -gt 0) {
    $both = @($free64 | Where-Object { $free32 -contains $_ })
    if ($both.Count -gt 0) { $slot64 = $both[0]; $slot32 = $both[0] } else { $slot64 = $free64[0]; $slot32 = $free32[0] }
} elseif (-not $ReplaceDuplicate) {
    $full = if ($free64.Count -eq 0) { $Key64 } else { $Key32 }
    Stop-Install "no free midi1..midi9 value in $full (Windows reads only ten MIDI driver entries). If the repeated values are all wdmaud.drv, -ReplaceDuplicate can swap one spare copy."
} else {
    # Replace the same spare copy in both keys so both programs see the same slot name.
    foreach ($pair in @(@($vals64, $Key64), @($vals32, $Key32))) {
        $vals = $pair[0]
        if (-not $vals.ContainsKey($Slot)) { Stop-Install "$($pair[1]) has no $Slot value to replace." }
        if ($vals[$Slot] -ine $InBox) { Stop-Install "$($pair[1]) : $Slot = $($vals[$Slot]), not $InBox; only a spare $InBox copy is replaced." }
        $others = @(@('midi') + $SlotNames | Where-Object { $_ -ne $Slot -and $vals.ContainsKey($_) -and $vals[$_] -ieq $InBox })
        if ($others.Count -eq 0) { Stop-Install "$($pair[1]) : $Slot is the only $InBox value, so it is not a spare copy." }
    }
    $slot64 = $Slot; $slot32 = $Slot
    $replace64 = $vals64[$Slot]; $replace32 = $vals32[$Slot]
}

function Test-FileTarget([string]$src, [string]$dst) {
    if (-not (Test-Path -LiteralPath $dst)) { return 'copy' }
    $a = (Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash
    $b = (Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash
    if ($a -eq $b) { return 'same' }
    return 'different'
}
$dst64 = Join-Path $Sys64 'leiamidi64.drv'
$dst32 = Join-Path $Sys32 'leiamidi32.drv'
$act64 = Test-FileTarget $src64 $dst64
$act32 = Test-FileTarget $src32 $dst32
if ($act64 -eq 'different') { Stop-Install "$dst64 already exists and differs; remove it with uninstall.ps1 first or check what it is." }
if ($act32 -eq 'different') { Stop-Install "$dst32 already exists and differs; remove it with uninstall.ps1 first or check what it is." }

Write-Host 'Plan:'
foreach ($p in @(@($Key64, $slot64, 'leiamidi64.drv', $replace64), @($Key32, $slot32, 'leiamidi32.drv', $replace32))) {
    if ($null -eq $p[3]) { Write-Host "  $($p[0]) : add $($p[1]) = $($p[2])" }
    else { Write-Host "  $($p[0]) : replace $($p[1]) = $($p[3]) (a spare copy) with $($p[2])" }
}
Write-Host "  $dst64 : $(if ($act64 -eq 'copy') { 'copy from ' + $src64 } else { 'identical copy already there, reused' })"
Write-Host "  $dst32 : $(if ($act32 -eq 'copy') { 'copy from ' + $src32 } else { 'identical copy already there, reused' })"

# --- backups (always, even with -WhatIf) ------------------------------------
New-Item -ItemType Directory -Force -Path $BackupFolder -WhatIf:$false | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$bak64 = Join-Path $BackupFolder "Drivers32-64bit-$stamp.reg"
$bak32 = Join-Path $BackupFolder "Drivers32-WOW6432Node-$stamp.reg"
& reg.exe export $RegKey64 $bak64 /y | Out-Null
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $bak64)) { Stop-Install "could not export $RegKey64." }
& reg.exe export $RegKey32 $bak32 /y | Out-Null
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $bak32)) { Stop-Install "could not export $RegKey32." }
Write-Host "Backed up the registry keys to:"
Write-Host "  $bak64"
Write-Host "  $bak32"

if (-not $PSCmdlet.ShouldProcess('Drivers32 and the Windows system folders', 'install the Leia MIDI driver')) {
    Write-Host 'WhatIf: nothing changed apart from the backups.'
    exit 0
}

# --- restore point ------------------------------------------------------------
if (-not $NoRestorePoint) {
    $before = Get-Date
    try {
        Checkpoint-Computer -Description 'Before Leia MIDI driver install' -RestorePointType 'APPLICATION_INSTALL'
    } catch {
        Stop-Install "could not create a restore point ($($_.Exception.Message)). Turn on System Restore, or rerun with -NoRestorePoint."
    }
    # Windows makes at most one restore point a day and only warns otherwise; check one exists from today.
    $recent = @(Get-ComputerRestorePoint | Where-Object {
        [Management.ManagementDateTimeConverter]::ToDateTime($_.CreationTime) -gt $before.AddHours(-24) })
    if ($recent.Count -eq 0) { Stop-Install 'no restore point from the last 24 hours exists. Rerun with -NoRestorePoint to go on without one.' }
    Write-Host "Restore point: $($recent[-1].Description) ($([Management.ManagementDateTimeConverter]::ToDateTime($recent[-1].CreationTime)))"
}

# --- changes ------------------------------------------------------------------
$state = [ordered]@{
    installedAt = (Get-Date).ToString('s')
    backup64 = $bak64
    backup32 = $bak32
    registryValues = @()
    copiedFiles = @()
}
$statePath = Join-Path $BackupFolder 'install-state.json'
function Save-State { $state | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $statePath -Encoding UTF8 }

foreach ($f in @(@($src64, $dst64, $act64), @($src32, $dst32, $act32))) {
    if ($f[2] -eq 'copy') {
        Copy-Item -LiteralPath $f[0] -Destination $f[1]
        $state.copiedFiles = @($state.copiedFiles) + ,([ordered]@{ path = $f[1]; sha256 = (Get-FileHash -LiteralPath $f[1] -Algorithm SHA256).Hash })
        Save-State
        Write-Host "Copied $($f[1])"
    }
}
foreach ($v in @(@($Key64, $slot64, 'leiamidi64.drv', $replace64), @($Key32, $slot32, 'leiamidi32.drv', $replace32))) {
    # Check again just before writing: a new value must still be absent, a replaced one unchanged.
    $cur = Get-ItemProperty -LiteralPath $v[0] -Name $v[1] -ErrorAction SilentlyContinue
    if ($null -eq $v[3]) {
        if ($null -ne $cur) {
            Save-State
            Stop-Install "$($v[0]) gained a $($v[1]) value meanwhile; run uninstall.ps1 to undo the steps above."
        }
        New-ItemProperty -LiteralPath $v[0] -Name $v[1] -PropertyType String -Value $v[2] | Out-Null
        $state.registryValues = @($state.registryValues) + ,([ordered]@{ key = $v[0]; name = $v[1]; data = $v[2] })
        Save-State
        Write-Host "Added $($v[0]) : $($v[1]) = $($v[2])"
    } else {
        if ($null -eq $cur -or [string]$cur.($v[1]) -ine $v[3]) {
            Save-State
            Stop-Install "$($v[0]) : $($v[1]) changed meanwhile; run uninstall.ps1 to undo the steps above."
        }
        # Record first, so an interrupted run can still be undone.
        $state.registryValues = @($state.registryValues) + ,([ordered]@{ key = $v[0]; name = $v[1]; data = $v[2]; replaced = $v[3] })
        Save-State
        Set-ItemProperty -LiteralPath $v[0] -Name $v[1] -Value $v[2]
        Write-Host "Replaced $($v[0]) : $($v[1]) = $($v[3]) with $($v[2])"
    }
}

Write-Host ''
Write-Host "Installed. State file: $statePath"
Write-Host 'Programs started from now on list an output and an input named "Leia". Restart any music program that was open.'
Write-Host 'To remove it: uninstall.ps1 (same backup folder).'
