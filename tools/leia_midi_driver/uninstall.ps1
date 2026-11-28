<#
.SYNOPSIS
  Removes the Leia WinMM user-mode MIDI driver, exactly as install.ps1 recorded it.

.DESCRIPTION
  Reads install-state.json from the backup folder and undoes only what it lists:
    - each Drivers32 value, and only while it still holds the recorded file name;
    - each copied .drv file, and only while its SHA-256 still matches the recorded one.
  Anything that has changed since is left alone and reported.
  Before removing values it exports both Drivers32 keys again.
  Close every music program first: a loaded .drv file cannot be deleted.

  Without a state file it changes nothing and lists any Drivers32 value that points at
  leiamidi64.drv or leiamidi32.drv, so it can be checked by hand.

  Run from an elevated 64-bit PowerShell. -WhatIf shows the plan and changes nothing
  except writing the registry backups.

.PARAMETER BackupFolder
  The folder install.ps1 used. Default: <repository>\local-test\leia-midi-driver-install
#>
[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [string]$BackupFolder = (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'local-test\leia-midi-driver-install')
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$Key64 = 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32'
$Key32 = 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows NT\CurrentVersion\Drivers32'
$RegKey64 = 'HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32'
$RegKey32 = 'HKLM\SOFTWARE\WOW6432Node\Microsoft\Windows NT\CurrentVersion\Drivers32'

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Write-Host 'Nothing removed: run this from an elevated (administrator) PowerShell.' -ForegroundColor Red; exit 1
}
if (-not [Environment]::Is64BitProcess) {
    Write-Host 'Nothing removed: run it from 64-bit PowerShell.' -ForegroundColor Red; exit 1
}

$statePath = Join-Path $BackupFolder 'install-state.json'
if (-not (Test-Path -LiteralPath $statePath)) {
    Write-Host "No state file at $statePath. Nothing changed." -ForegroundColor Yellow
    foreach ($k in $Key64, $Key32) {
        if (-not (Test-Path -LiteralPath $k)) { continue }
        $props = Get-ItemProperty -LiteralPath $k
        foreach ($p in $props.PSObject.Properties) {
            if ($p.Name -like 'PS*') { continue }
            if ([string]$p.Value -match '^leiamidi(64|32)\.drv$') { Write-Host "  Found $k : $($p.Name) = $($p.Value)" }
        }
    }
    exit 1
}
$state = Get-Content -LiteralPath $statePath -Raw | ConvertFrom-Json

Write-Host 'Plan:'
foreach ($v in @($state.registryValues)) { Write-Host "  $($v.key) : remove $($v.name) (if it still = $($v.data))" }
foreach ($f in @($state.copiedFiles)) { Write-Host "  $($f.path) : delete (if unchanged)" }

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$bak64 = Join-Path $BackupFolder "Drivers32-64bit-before-uninstall-$stamp.reg"
$bak32 = Join-Path $BackupFolder "Drivers32-WOW6432Node-before-uninstall-$stamp.reg"
& reg.exe export $RegKey64 $bak64 /y | Out-Null
if ($LASTEXITCODE -ne 0) { Write-Host "Nothing removed: could not export $RegKey64." -ForegroundColor Red; exit 1 }
& reg.exe export $RegKey32 $bak32 /y | Out-Null
if ($LASTEXITCODE -ne 0) { Write-Host "Nothing removed: could not export $RegKey32." -ForegroundColor Red; exit 1 }
Write-Host "Backed up the registry keys to:"
Write-Host "  $bak64"
Write-Host "  $bak32"

if (-not $PSCmdlet.ShouldProcess('the recorded Drivers32 values and files', 'remove the Leia MIDI driver')) {
    Write-Host 'WhatIf: nothing changed apart from the backups.'
    exit 0
}

$problems = 0
foreach ($v in @($state.registryValues)) {
    $cur = Get-ItemProperty -LiteralPath $v.key -Name $v.name -ErrorAction SilentlyContinue
    if ($null -eq $cur) { Write-Host "Already gone: $($v.key) : $($v.name)"; continue }
    $data = [string]$cur.($v.name)
    if ($data -ine $v.data) {
        Write-Host "Left alone: $($v.key) : $($v.name) is now '$data', not '$($v.data)'." -ForegroundColor Yellow
        $problems++
        continue
    }
    Remove-ItemProperty -LiteralPath $v.key -Name $v.name
    Write-Host "Removed $($v.key) : $($v.name) = $($v.data)"
}
foreach ($f in @($state.copiedFiles)) {
    if (-not (Test-Path -LiteralPath $f.path)) { Write-Host "Already gone: $($f.path)"; continue }
    $hash = (Get-FileHash -LiteralPath $f.path -Algorithm SHA256).Hash
    if ($hash -ne $f.sha256) {
        Write-Host "Left alone: $($f.path) has changed since install." -ForegroundColor Yellow
        $problems++
        continue
    }
    try {
        Remove-Item -LiteralPath $f.path
        Write-Host "Deleted $($f.path)"
    } catch {
        Write-Host "Could not delete $($f.path) ($($_.Exception.Message)). Close every music program and run this again." -ForegroundColor Yellow
        $problems++
    }
}

if ($problems -eq 0) {
    $done = Join-Path $BackupFolder "install-state-removed-$stamp.json"
    Move-Item -LiteralPath $statePath -Destination $done
    Write-Host "Removed. The state file is kept as $done"
    exit 0
}
Write-Host "$problems item(s) left; the state file stays at $statePath so this can be rerun." -ForegroundColor Yellow
exit 1
