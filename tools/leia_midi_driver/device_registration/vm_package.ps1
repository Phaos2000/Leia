# Experimental Windows 10 VM package coordinator. Default is read-only Plan.
# Never writes Drivers32, changes security, restarts services or reboots.
[CmdletBinding()]
param(
    [ValidateSet('Plan','Install','Remove','SelfTest')][string]$Action='Plan',
    [string]$Package,
    [switch]$ApproveVmMutation
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$base='leia-midi-vm.drv'
function Hash([string]$p){(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash}
function RunNative([string]$exe,[string]$arg){
    & $exe $arg | Out-Host
    return $LASTEXITCODE
}
function CopyExclusive([string]$source,[string]$dest,[string]$expected){
    if((Hash $source) -ne $expected){throw "Source hash mismatch: $source"}
    if(Test-Path -LiteralPath $dest){throw "Destination already exists: $dest"}
    $dir=Split-Path $dest -Parent
    $temp=Join-Path $dir ('.leia-'+[Guid]::NewGuid().ToString('N')+'.tmp')
    $created=$false
    try {
        $inputStream=[IO.File]::OpenRead($source)
        try {
            $outStream=[IO.File]::Open($temp,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
            $created=$true
            try {$inputStream.CopyTo($outStream);$outStream.Flush($true)} finally {$outStream.Dispose()}
        } finally {$inputStream.Dispose()}
        if((Hash $temp) -ne $expected){throw "Staged hash mismatch: $temp"}
        [IO.File]::Move($temp,$dest)
        $created=$false
    } finally {
        if($created -and (Test-Path -LiteralPath $temp)){Remove-Item -LiteralPath $temp -Force}
    }
}
function RemoveOwnedFile([string]$p,[string]$expected){
    if(-not (Test-Path -LiteralPath $p)){return $true}
    if((Hash $p) -ne $expected){Write-Warning "Changed file retained: $p";return $false}
    Remove-Item -LiteralPath $p -ErrorAction Stop
    return (-not (Test-Path -LiteralPath $p))
}
function AssertVmGate {
    if(-not $ApproveVmMutation){throw 'Explicit -ApproveVmMutation required; nothing changed.'}
    if(-not [Environment]::Is64BitProcess){throw 'Use 64-bit PowerShell.'}
    $principal=[Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
    if(-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)){throw 'Elevation required.'}
    $computer=Get-CimInstance Win32_ComputerSystem
    if(($computer.Manufacturer+' '+$computer.Model) -notmatch 'Virtual Machine|VirtualBox|VMware|QEMU|KVM|Parallels|Xen'){
        throw 'Disposable VM not recognized. This experimental tool is not authorized for physical machines.'
    }
}
function AliasReferences([string]$name){
    $refs=@()
    foreach($view in 'Registry64','Registry32'){
        $root=[Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,[Microsoft.Win32.RegistryView]$view)
        try {
            $k=$root.OpenSubKey('SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32',$false)
            if($null -eq $k){throw "Cannot inspect $view Drivers32"}
            try {
                foreach($n in $k.GetValueNames()){
                    if($n -match '^midi[1-9]?$' -and [string]$k.GetValue($n) -ieq $name){$refs+=("$view/$n")}
                }
            } finally {$k.Dispose()}
        } finally {$root.Dispose()}
    }
    return $refs
}
function LoadPackage([string]$dir){
    if(-not $dir){throw 'Specify -Package with an explicit verified package directory.'}
    $dir=(Resolve-Path -LiteralPath $dir).Path
    $m=Get-Content -LiteralPath (Join-Path $dir 'package.json') -Raw | ConvertFrom-Json
    if($m.format -ne 1){throw 'Unknown package format.'}
    $files=@(
        @{Name='registration';Path=(Join-Path $dir 'leia_vm_registration.exe');Hash=[string]$m.registration},
        @{Name='x64';Path=(Join-Path $dir ('payload\x64\'+$base));Hash=[string]$m.x64},
        @{Name='x86';Path=(Join-Path $dir ('payload\x86\'+$base));Hash=[string]$m.x86}
    )
    foreach($f in $files){
        if($f.Hash -notmatch '^[0-9a-fA-F]{64}$' -or (Hash $f.Path) -ne $f.Hash){throw "Invalid package file: $($f.Name)"}
    }
    return [pscustomobject]@{Dir=$dir;Files=$files;Manifest=$m;State=(Join-Path $dir 'vm-install-state.json')}
}
function SaveState($p,$state){
    $json=$state | ConvertTo-Json -Depth 5
    $temp=$p.State+'.'+[Guid]::NewGuid().ToString('N')+'.tmp'
    [IO.File]::WriteAllText($temp,$json,[Text.UTF8Encoding]::new($false))
    if(Test-Path -LiteralPath $p.State){
        $backup=$p.State+'.'+[Guid]::NewGuid().ToString('N')+'.bak'
        [IO.File]::Replace($temp,$p.State,$backup)
        Remove-Item -LiteralPath $backup -Force
    }else{[IO.File]::Move($temp,$p.State)}
}
function Destinations {
    return @(
        (Join-Path $env:windir ('System32\'+$base)),
        (Join-Path $env:windir ('SysWOW64\'+$base))
    )
}
function CleanFiles($p,$state){
    if(@(AliasReferences $base).Count){throw 'A Drivers32 reference remains. Keep DLLs until Windows removes the reference.'}
    $dst=Destinations
    for($i=0;$i -lt 2;$i++){
        if($state.intent[$i]){
            if($state.owned[$i]){
                if(-not (RemoveOwnedFile $dst[$i] $p.Files[$i+1].Hash)){throw 'Changed file retained; inspect state.'}
            }elseif(Test-Path -LiteralPath $dst[$i]){
                throw 'Unconfirmed file ownership after interrupted staging; retain file for manual review.'
            }
            $state.owned[$i]=$false
            $state.intent[$i]=$false
            SaveState $p $state
        }
    }
}
function SelfTest {
    $tmp=Join-Path ([IO.Path]::GetTempPath()) ('LeiaStageTest-'+[Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $tmp | Out-Null
    $n=0
    try{
        $src=Join-Path $tmp 'src';$dst=Join-Path $tmp 'dst'
        [IO.File]::WriteAllText($src,'Leia test payload')
        $h=Hash $src
        CopyExclusive $src $dst $h
        if((Hash $dst) -ne $h){throw 'Copy check failed'};$n++
        $rejected=$false;try{CopyExclusive $src $dst $h}catch{$rejected=$true}
        if(-not $rejected){throw 'Overwrite not blocked'};$n++
        if((Hash $dst) -ne $h){throw 'Original overwritten'};$n++
        [IO.File]::WriteAllText($dst,'external edit')
        if(RemoveOwnedFile $dst $h){throw 'Changed file removed'};$n++
        if(-not (Test-Path -LiteralPath $dst)){throw 'Changed file missing'};$n++
        Remove-Item -LiteralPath $dst
        $rejected=$false;try{CopyExclusive $src $dst ('0'*64)}catch{$rejected=$true}
        if(-not $rejected -or (Test-Path -LiteralPath $dst)){throw 'Hash failure not safe'};$n++
        CopyExclusive $src $dst $h
        if(-not (RemoveOwnedFile $dst $h)){throw 'Removal failed'};$n++
        if(-not (RemoveOwnedFile $dst $h)){throw 'Idempotent removal failed'};$n++
        $p=[pscustomobject]@{State=(Join-Path $tmp 'state.json')}
        SaveState $p @{intent=@($true,$false)}
        SaveState $p @{intent=@($false,$true)}
        $read=Get-Content -LiteralPath $p.State -Raw | ConvertFrom-Json
        if($read.intent[0] -or -not $read.intent[1]){throw 'Journal replacement failed'};$n++
        $gate=$false;try{if($ApproveVmMutation){throw 'Self-test cannot approve mutation'};AssertVmGate}catch{$gate=$true}
        if(-not $gate){throw 'Missing approval was not rejected'};$n++
        Write-Host "Package coordinator self-test: $n checks passed."
    }finally{Remove-Item -LiteralPath $tmp -Recurse -Force}
}
if($Action -eq 'SelfTest'){SelfTest;exit 0}
$p=LoadPackage $Package
$exe=$p.Files[0].Path
if($Action -eq 'Plan'){
    Write-Host 'Package hashes verified. Read-only plan.'
    $rc=RunNative $exe '--describe';if($rc){exit $rc}
    $status=RunNative $exe '--status'
    $preflight=RunNative $exe '--plan'
    $dst=Destinations
    foreach($d in $dst){Write-Host "$d : exists=$(Test-Path -LiteralPath $d)"}
    Write-Host "Device status=$status; alias preflight=$preflight; no changes made."
    exit $preflight
}
AssertVmGate
if(-not $p.Manifest.mutationEnabled){throw 'Package contains a disabled registration executable; no changes.'}
if($Action -eq 'Install'){
    if(Test-Path -LiteralPath $p.State){throw 'Existing journal; use Remove/review, not reinstall.'}
    if((RunNative $exe '--status') -ne 4){throw 'Experiment instance is not proven absent.'}
    if((RunNative $exe '--plan') -ne 0){throw 'No verified free alias; do not reclaim slots automatically.'}
    if(@(AliasReferences $base).Count){throw 'Existing driver alias reference found.'}
    $dst=Destinations
    foreach($d in $dst){if(Test-Path -LiteralPath $d){throw "Existing DLL: $d"}}
    $state=[ordered]@{format=1;intent=@($false,$false);owned=@($false,$false);registrationHash=$p.Files[0].Hash;x64=$p.Files[1].Hash;x86=$p.Files[2].Hash;registrationAttempted=$false}
    SaveState $p $state
    try{
        for($i=0;$i -lt 2;$i++){
            $state.intent[$i]=$true;SaveState $p $state
            CopyExclusive $p.Files[$i+1].Path $dst[$i] $p.Files[$i+1].Hash
            $state.owned[$i]=$true;SaveState $p $state
        }
        $state.registrationAttempted=$true;SaveState $p $state
        if((RunNative $exe '--register-vm') -ne 0){throw 'Device registration failed; retain journal and run Remove to inspect/rollback.'}
        if((RunNative $exe '--status') -ne 0){throw 'Ownership could not be verified; retain journal for review.'}
        Write-Host 'Registration requested. Enumeration, reboot, WinMM tests, and removal verification still required.'
    }catch{
        if(-not $state.registrationAttempted){CleanFiles $p $state}
        throw
    }
    exit 0
}
if($Action -eq 'Remove'){
    if(-not (Test-Path -LiteralPath $p.State)){throw 'No experiment journal; no removal authorized.'}
    $state=Get-Content -LiteralPath $p.State -Raw | ConvertFrom-Json
    if($state.format -ne 1 -or $state.registrationHash -ne $p.Files[0].Hash -or
        $state.x64 -ne $p.Files[1].Hash -or $state.x86 -ne $p.Files[2].Hash -or @($state.intent).Count -ne 2 -or @($state.owned).Count -ne 2){throw 'Journal/package mismatch.'}
    $status=RunNative $exe '--status'
    if($status -eq 0){
        if(-not $state.registrationAttempted){throw 'Unexpected device; not owned by journal.'}
        if((RunNative $exe '--remove-vm') -ne 0){throw 'Removal failed; retain DLLs and journal.'}
        $status=RunNative $exe '--status'
    }
    if($status -ne 4){throw 'Device absence not verified; retain DLLs and journal.'}
    CleanFiles $p $state
    Write-Host 'Owned files removed or already absent. Journal retained as evidence.'
    exit 0
}
