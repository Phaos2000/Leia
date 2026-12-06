# Read-only guest acceptance: no installation, registry writes, or restart.
# Sends MIDI only for -RunRoundTrip, in a marked disposable virtual machine.
[CmdletBinding()]
param(
    [ValidateSet('Baseline','Installed','AfterReboot1','AfterReboot2','Removed')] [string]$Phase,
    [string]$EvidenceDir,
    [switch]$RunRoundTrip,
    [switch]$AllowUnsaturatedBaseline,
    [switch]$SelfTest
)
$ErrorActionPreference='Stop'
function Same([object[]]$A,[object[]]$B) {
    $a1=@($A | Sort-Object)
    $b1=@($B | Sort-Object)
    if($a1.Count -ne $b1.Count){return $false}
    for($i=0;$i -lt $a1.Count;$i++){if($a1[$i] -cne $b1[$i]){return $false}}
    return $true
}
function Names([string[]]$Lines,[string]$Direction,[bool]$ExcludeLeia) {
    @($Lines | ForEach-Object {
        if($_ -match ('^'+$Direction+'\s+\d+\s+(.+)$')){
            $name=$Matches[1].Trim()
            if(!$ExcludeLeia -or $name -cne 'Leia MIDI'){$name}
        }
    })
}
if($SelfTest){
    if(!(Same @('a','b','a') @('a','a','b'))){throw 'Order'}
    if(Same @('a','a') @('a','b')){throw 'Duplicate'}
    if(Same @('a') @('A')){throw 'Case'}
    if(!(Same @('a') @(Names @('IN  0 a','IN  1 Leia MIDI','OUT  4 b') 'IN' $true))){throw 'Port filter'}
    if(!(Same @('a','Leia MIDI') @(Names @('IN  0 a','IN  1 Leia MIDI') 'IN' $false))){throw 'Port all'}
    'SELF-TEST: 5 checks passed';exit 0
}
if(!$Phase -or !$EvidenceDir){throw 'Specify Phase and EvidenceDir'}
$cs=Get-CimInstance Win32_ComputerSystem
if(($cs.Manufacturer+' '+$cs.Model) -notmatch 'Virtual Machine|VMware|VirtualBox|QEMU|KVM|Bochs|Xen|Parallels'){
    throw 'REFUSED: physical or unidentified host. Use a disposable test VM.'
}
if(!(Test-Path -LiteralPath (Join-Path $PSScriptRoot 'LeiaDisposableVm.marker') -PathType Leaf)){
    throw 'REFUSED: missing explicit disposable-VM marker beside harness'
}
if($RunRoundTrip -and $Phase -notin @('Installed','AfterReboot1','AfterReboot2')){
    throw 'Round trip requires installed phase'
}
function Aliases {
    $list=New-Object 'System.Collections.Generic.List[string]'
    foreach($view in @([Microsoft.Win32.RegistryView]::Registry64,[Microsoft.Win32.RegistryView]::Registry32)){
        $root=[Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,$view)
        try{
            $key=$root.OpenSubKey('SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32')
            if(!$key){throw "Drivers32 inaccessible: $view"}
            try{
                for($i=0;$i -lt 10;$i++){
                    $n=if($i -eq 0){'midi'}else{'midi'+$i}
                    $v=$key.GetValue($n,$null)
                    if($null -eq $v){$list.Add("$view|${n}|ABSENT")}
                    else{$list.Add("$view|${n}|$($key.GetValueKind($n))|$v")}
                }
            }finally{$key.Dispose()}
        }finally{$root.Dispose()}
    }
    $list.ToArray()
}
function Owners{
    $root=[Microsoft.Win32.Registry]::LocalMachine.OpenSubKey('SYSTEM\CurrentControlSet\Control\Class\{4d36e96c-e325-11ce-bfc1-08002be10318}')
    if(!$root){throw 'MEDIA class unavailable'}
    try{
        foreach($id in $root.GetSubKeyNames() | Where-Object {$_ -match '^\d{4}$'}){
            $m=$root.OpenSubKey("$id\Drivers\midi")
            if(!$m){continue}
            try{
                foreach($driver in $m.GetSubKeyNames()){
                    $k=$m.OpenSubKey($driver)
                    if(!$k){throw "Unable to inspect $id/$driver"}
                    try{
                        $a=$k.GetValue('Alias',$null)
                        if($a){"$id|$driver|$a"}
                    }finally{$k.Dispose()}
                }
            }finally{$m.Dispose()}
        }
    }finally{$root.Dispose()}
}
$phaseDir=Join-Path $EvidenceDir $Phase
if(Test-Path -LiteralPath $phaseDir){throw 'Phase already exists; use a fresh evidence directory'}
New-Item -ItemType Directory -Path $phaseDir -Force | Out-Null
$os=Get-CimInstance Win32_OperatingSystem
$expected=if($Phase -in @('Baseline','Removed')){4}else{0}
# Require our own PnP identity, not merely a same-named third-party port.
$matchesDevice=@(Get-PnpDevice -Class MEDIA | Where-Object {
    $_.FriendlyName -eq 'Leia Virtual MIDI (Experimental)'
} | Where-Object {
    $ids=(Get-PnpDeviceProperty -InstanceId $_.InstanceId -KeyName DEVPKEY_Device_HardwareIds -ErrorAction Stop).Data
    $ids -contains 'ROOT\LEIAMIDIKS'
})
if($expected -eq 0){
    if($matchesDevice.Count -ne 1 -or $matchesDevice[0].Status -ne 'OK'){throw 'Leia PnP device missing, duplicated or not started'}
    $service=(Get-PnpDeviceProperty -InstanceId $matchesDevice[0].InstanceId -KeyName DEVPKEY_Device_Service).Data
    if($service -ne 'LeiaMidiKs'){throw 'Unexpected Leia device service'}
}else{
    if($matchesDevice.Count){throw 'Leia PnP device unexpectedly present'}
}
$data=[ordered]@{
    Phase=$Phase; OS=$os.Caption; Build=$os.BuildNumber
    Boot=$os.LastBootUpTime.ToString('o'); Model=$cs.Model
    Aliases=@(Aliases); Owners=@(Owners)
}
foreach($bit in 64,32){
    $p=Join-Path $PSScriptRoot "probe$bit.exe"
    $lines=@(& $p)
    $rc=$LASTEXITCODE
    $lines | Set-Content -LiteralPath (Join-Path $phaseDir "probe$bit.txt")
    if($rc -ne $expected){throw "WinMM $bit discovery expected $expected, got $rc"}
    $data["In$bit"]=@(Names $lines 'IN' $true)
    $data["Out$bit"]=@(Names $lines 'OUT' $true)
}
$data | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $phaseDir 'snapshot.json')
if($Phase -eq 'Baseline'){
    if(@($data.Aliases | Where-Object {$_ -match '\|ABSENT$'}).Count){
        if(!$AllowUnsaturatedBaseline){throw 'Baseline is not full: this VM cannot prove saturated-table coexistence'}
        Write-Warning 'Clean/unsaturated trial only; not evidence of saturated-table coexistence'
    }
}else{
    $baselineFile=Join-Path $EvidenceDir 'Baseline\snapshot.json'
    if(!(Test-Path -LiteralPath $baselineFile)){throw 'Baseline missing'}
    $baseline=Get-Content -Raw -LiteralPath $baselineFile | ConvertFrom-Json
    if(@($baseline.Aliases | Where-Object {$_ -match '\|ABSENT$'}).Count){
        if(!$AllowUnsaturatedBaseline){throw 'Baseline was not full'}
        Write-Warning 'Clean/unsaturated trial only'
    }
    foreach($property in 'Aliases','Owners','In64','Out64','In32','Out32'){
        if(!(Same @($baseline.$property) @($data[$property]))){throw "Unexpected change: $property"}
    }
    if($Phase -match 'AfterReboot'){
        $prior=if($Phase -eq 'AfterReboot1'){'Installed'}else{'AfterReboot1'}
        $old=Get-Content -Raw -LiteralPath (Join-Path $EvidenceDir "$prior\snapshot.json") | ConvertFrom-Json
        if($old.Boot -eq $data.Boot){throw 'No new boot observed'}
    }
}
if($RunRoundTrip){
    foreach($bit in 64,32){
        $p=Join-Path $PSScriptRoot "roundtrip$bit.exe"
        $lines=@(& $p --roundtrip)
        $rc=$LASTEXITCODE
        $lines | Set-Content -LiteralPath (Join-Path $phaseDir "roundtrip$bit.txt")
        if($rc -ne 0){throw "WinMM $bit round trip failed: $rc"}
    }
}
"PASS $Phase; boot $($data.Boot); roundtrip=$RunRoundTrip"
