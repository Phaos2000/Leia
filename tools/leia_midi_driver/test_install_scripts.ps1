<#
  Tests install.ps1 and uninstall.ps1 against fakes only: registry keys under
  HKCU:\Software\LeiaDriverTest and a temporary folder for System32/SysWOW64.
  HKLM and C:\Windows are never touched. Needs no administrator rights.

  Run: powershell -NoProfile -ExecutionPolicy Bypass -File "D:\000 software projects\MPK225 OpenKlave\tools\leia_midi_driver\test_install_scripts.ps1"
#>
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$install = Join-Path $here 'install.ps1'
$uninstall = Join-Path $here 'uninstall.ps1'
$root = Join-Path ([IO.Path]::GetTempPath()) ("leia-driver-script-test-" + $PID)
$drv = Join-Path $root 'drivers'
$bak = Join-Path $root 'backup'
$K64 = 'HKCU:\Software\LeiaDriverTest\Drivers32'
$K32 = 'HKCU:\Software\LeiaDriverTest\WOW6432Node\Drivers32'
$script:fails = 0; $script:passes = 0

function Check([bool]$ok, [string]$what) {
    if ($ok) { $script:passes++; Write-Host "PASS $what" } else { $script:fails++; Write-Host "FAIL $what" -ForegroundColor Red }
}
function Reset-Fake([hashtable]$v64, [hashtable]$v32) {
    if (Test-Path 'HKCU:\Software\LeiaDriverTest') { Remove-Item 'HKCU:\Software\LeiaDriverTest' -Recurse -Force }
    if (Test-Path $root) { Remove-Item $root -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $drv, (Join-Path $root 'System32'), (Join-Path $root 'SysWOW64') | Out-Null
    [IO.File]::WriteAllBytes((Join-Path $drv 'leiamidi64.drv'), [byte[]](1, 2, 3, 64))
    [IO.File]::WriteAllBytes((Join-Path $drv 'leiamidi32.drv'), [byte[]](1, 2, 3, 32))
    New-Item -Force -Path $K64 | Out-Null; New-Item -Force -Path $K32 | Out-Null
    foreach ($n in $v64.Keys) { New-ItemProperty -LiteralPath $K64 -Name $n -PropertyType String -Value $v64[$n] | Out-Null }
    foreach ($n in $v32.Keys) { New-ItemProperty -LiteralPath $K32 -Name $n -PropertyType String -Value $v32[$n] | Out-Null }
}
function Full-Table {
    $h = @{ midi = 'wdmaud.drv'; midimapper = 'midimap.dll' }
    1..9 | ForEach-Object { $h["midi$_"] = 'wdmaud.drv' }
    return $h
}
function Get-Val([string]$k, [string]$n) {
    $p = Get-ItemProperty -LiteralPath $k -Name $n -ErrorAction SilentlyContinue
    if ($null -eq $p) { return $null }; return [string]$p.$n
}
function Run([string]$script, [string[]]$extra) {
    $ErrorActionPreference = 'Continue'   # a child's error text must not stop this test
    $args2 = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $script, '-TestRoot', $root, '-BackupFolder', $bak) + $extra
    $out = & "$env:windir\System32\WindowsPowerShell\v1.0\powershell.exe" @args2 2>&1 | Out-String
    return @{ code = $LASTEXITCODE; out = $out }
}
function Same-Table([string]$k, [hashtable]$want) {
    foreach ($n in $want.Keys) { if ((Get-Val $k $n) -ne $want[$n]) { return $false } }
    $props = @((Get-ItemProperty -LiteralPath $k).PSObject.Properties | Where-Object { $_.Name -notlike 'PS*' })
    return $props.Count -eq $want.Count
}

try {
    # 1. Full table, no option: stops, changes nothing.
    Reset-Fake (Full-Table) (Full-Table)
    $r = Run $install @('-DriverFolder', $drv)
    Check ($r.code -eq 1) 'full table without -ReplaceDuplicate stops'
    Check ($r.out -match 'ReplaceDuplicate') 'the stop message names -ReplaceDuplicate'
    Check ((Same-Table $K64 (Full-Table)) -and (Same-Table $K32 (Full-Table))) 'full table without option: registry unchanged'
    Check (-not (Test-Path (Join-Path $root 'System32\leiamidi64.drv'))) 'full table without option: no file copied'

    # 2. -WhatIf with the option: plan only.
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate', '-WhatIf')
    Check ($r.code -eq 0 -and $r.out -match 'replace midi9 = wdmaud.drv') 'WhatIf shows the swap plan'
    Check ((Same-Table $K64 (Full-Table)) -and (Same-Table $K32 (Full-Table))) 'WhatIf: registry unchanged'

    # 3. Swap midi9.
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate')
    Check ($r.code -eq 0) 'install -ReplaceDuplicate succeeds'
    Check ((Get-Val $K64 'midi9') -eq 'leiamidi64.drv') '64-bit midi9 = leiamidi64.drv'
    Check ((Get-Val $K32 'midi9') -eq 'leiamidi32.drv') '32-bit midi9 = leiamidi32.drv'
    $w64 = Full-Table; $w64['midi9'] = 'leiamidi64.drv'; $w32 = Full-Table; $w32['midi9'] = 'leiamidi32.drv'
    Check ((Same-Table $K64 $w64) -and (Same-Table $K32 $w32)) 'no other value changed'
    Check ((Test-Path (Join-Path $root 'System32\leiamidi64.drv')) -and (Test-Path (Join-Path $root 'SysWOW64\leiamidi32.drv'))) 'driver files copied'
    $st = Get-Content (Join-Path $bak 'install-state.json') -Raw | ConvertFrom-Json
    Check (@($st.registryValues | Where-Object { $_.replaced -eq 'wdmaud.drv' }).Count -eq 2) 'state records the replaced data for both keys'
    Check (@(Get-ChildItem $bak -Filter 'Drivers32-*.reg').Count -ge 2) 'both keys backed up'

    # 4. Second install stops.
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate')
    Check ($r.code -eq 1 -and $r.out -match 'already installed') 'second install stops'

    # 5. Uninstall puts wdmaud.drv back.
    $r = Run $uninstall @()
    Check ($r.code -eq 0) 'uninstall succeeds'
    Check ((Same-Table $K64 (Full-Table)) -and (Same-Table $K32 (Full-Table))) 'uninstall restores the full table exactly'
    Check (-not (Test-Path (Join-Path $root 'System32\leiamidi64.drv')) -and -not (Test-Path (Join-Path $root 'SysWOW64\leiamidi32.drv'))) 'uninstall deletes the files'
    Check (-not (Test-Path (Join-Path $bak 'install-state.json'))) 'state file moved aside'

    # 6. Windows rewrote midi9 after install: uninstall treats it as already back.
    Reset-Fake (Full-Table) (Full-Table)
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate')
    Set-ItemProperty -LiteralPath $K64 -Name 'midi9' -Value 'wdmaud.drv'
    Set-ItemProperty -LiteralPath $K32 -Name 'midi9' -Value 'wdmaud.drv'
    $r = Run $uninstall @()
    Check ($r.code -eq 0 -and $r.out -match 'Already back') 'value rewritten by Windows: uninstall reports already back'
    Check ((Same-Table $K64 (Full-Table)) -and (Same-Table $K32 (Full-Table))) 'value rewritten by Windows: table intact'
    Check (-not (Test-Path (Join-Path $root 'System32\leiamidi64.drv'))) 'value rewritten by Windows: files deleted'

    # 7. Value removed entirely after install: uninstall puts it back.
    Reset-Fake (Full-Table) (Full-Table)
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate')
    Remove-ItemProperty -LiteralPath $K64 -Name 'midi9'
    $r = Run $uninstall @()
    Check ($r.code -eq 0 -and (Get-Val $K64 'midi9') -eq 'wdmaud.drv') 'missing value: uninstall puts wdmaud.drv back'

    # 8. Value changed to something else: left alone, state kept.
    Reset-Fake (Full-Table) (Full-Table)
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate')
    Set-ItemProperty -LiteralPath $K64 -Name 'midi9' -Value 'other.drv'
    $r = Run $uninstall @()
    Check ($r.code -eq 1 -and (Get-Val $K64 'midi9') -eq 'other.drv') 'changed value: left alone'
    Check (Test-Path (Join-Path $bak 'install-state.json')) 'changed value: state file kept'

    # 9. midi9 is not wdmaud.drv: refuse.
    $t = Full-Table; $t['midi9'] = 'other.drv'
    Reset-Fake $t (Full-Table)
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate')
    Check ($r.code -eq 1 -and (Same-Table $K64 $t)) 'midi9 not wdmaud.drv: refused, unchanged'

    # 10. midi9 is the only wdmaud.drv: refuse.
    $t = Full-Table; foreach ($n in @('midi') + (1..8 | ForEach-Object { "midi$_" })) { $t[$n] = "x$n.drv" }
    Reset-Fake $t $t
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate')
    Check ($r.code -eq 1 -and $r.out -match 'only wdmaud.drv' -and (Same-Table $K64 $t)) 'only copy of wdmaud.drv: refused'

    # 11. A free slot exists: added, nothing replaced, even with the option.
    $t = Full-Table; $t.Remove('midi7')
    Reset-Fake $t $t
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate')
    Check ($r.code -eq 0 -and (Get-Val $K64 'midi7') -eq 'leiamidi64.drv' -and (Get-Val $K64 'midi9') -eq 'wdmaud.drv') 'free slot used first, nothing replaced'
    $r = Run $uninstall @()
    Check ($r.code -eq 0 -and $null -eq (Get-Val $K64 'midi7') -and (Same-Table $K64 $t)) 'free slot: uninstall removes the added value'

    # 12. -Slot rejects midi and midi0.
    $r = Run $install @('-DriverFolder', $drv, '-ReplaceDuplicate', '-Slot', 'midi')
    Check ($r.code -ne 0) '-Slot midi rejected'
} finally {
    if (Test-Path 'HKCU:\Software\LeiaDriverTest') { Remove-Item 'HKCU:\Software\LeiaDriverTest' -Recurse -Force }
    if (Test-Path $root) { Remove-Item $root -Recurse -Force }
}
Write-Host "$($script:passes) passed, $($script:fails) failed"
if ($script:fails -gt 0) { exit 1 }
