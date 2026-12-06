# Build a disabled/read-only VM experiment package from pinned baselines.
# This script never installs a device, writes registry values or restarts Windows.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$OutputDirectory)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$repo=Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
$localTest=[IO.Path]::GetFullPath((Join-Path $repo 'local-test')).TrimEnd('\')+'\'
$out=[IO.Path]::GetFullPath($OutputDirectory)
if(-not $out.StartsWith($localTest,[StringComparison]::OrdinalIgnoreCase)){throw 'Output must be inside local-test.'}
if(Test-Path -LiteralPath $out){throw 'Output must be new; never overwrite an existing experiment.'}
New-Item -ItemType Directory -Path $out | Out-Null
function RequireExit([string]$label,[int]$code){if($code -ne 0){throw "$label failed: $code"}}
function Hash([string]$p){(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash}
$reg=Join-Path $out 'registration'
$hard=Join-Path $out 'hardened'
$pkg=Join-Path $out 'package'
& (Join-Path $PSScriptRoot 'verify.cmd') $reg
RequireExit 'registration verification' $LASTEXITCODE
& (Join-Path $PSScriptRoot 'hardening\verify.cmd') $hard
RequireExit 'driver hardening verification' $LASTEXITCODE
New-Item -ItemType Directory -Path (Join-Path $pkg 'payload\x64'),(Join-Path $pkg 'payload\x86') -Force | Out-Null
foreach($name in 'leia_vm_registration.exe','leia_preflight.exe','probe64.exe','probe32.exe','roundtrip64.exe','roundtrip32.exe'){
    Copy-Item -LiteralPath (Join-Path $reg $name) -Destination (Join-Path $pkg $name)
    if((Hash (Join-Path $reg $name)) -ne (Hash (Join-Path $pkg $name))){throw "Package copy hash mismatch: $name"}
}
foreach($arch in 'x64','x86'){
    $rel="payload\$arch\leia-midi-vm.drv"
    Copy-Item -LiteralPath (Join-Path $hard $rel) -Destination (Join-Path $pkg $rel)
    if((Hash (Join-Path $hard $rel)) -ne (Hash (Join-Path $pkg $rel))){throw "Package copy hash mismatch: $rel"}
}
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'vm_package.ps1') -Destination (Join-Path $pkg 'vm_package.ps1')
$m=[ordered]@{
    format=1;mutationEnabled=$false
    registration=(Hash (Join-Path $pkg 'leia_vm_registration.exe'))
    x64=(Hash (Join-Path $pkg 'payload\x64\leia-midi-vm.drv'))
    x86=(Hash (Join-Path $pkg 'payload\x86\leia-midi-vm.drv'))
}
$m | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $pkg 'package.json') -Encoding UTF8
& powershell.exe -NoProfile -File (Join-Path $pkg 'vm_package.ps1') -Action SelfTest
RequireExit 'package self-test' $LASTEXITCODE
& (Join-Path $pkg 'leia_vm_registration.exe') --register-vm
if($LASTEXITCODE -ne 6){throw 'Registration gate not enforced.'}
& (Join-Path $pkg 'leia_vm_registration.exe') --remove-vm
if($LASTEXITCODE -ne 6){throw 'Removal gate not enforced.'}
& powershell.exe -NoProfile -File (Join-Path $pkg 'vm_package.ps1') -Action Plan -Package $pkg
$plan=$LASTEXITCODE
if($plan -notin 0,4){throw "Package preflight failed: $plan"}
Write-Host "PACKAGE_VERIFIED=1 PLAN_EXIT=$plan PACKAGE=$pkg"
exit 0
