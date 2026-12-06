# Download Microsoft's 90-day Windows 10 Enterprise 22H2 x64 evaluation ISO.
# Only writes project-local files; resumable and hash-verified before use.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$repo=(Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$dir=Join-Path $repo 'local-test\leia-hyperv\media'
New-Item -ItemType Directory -Force $dir | Out-Null
$url='https://software-static.download.prss.microsoft.com/dbazure/988969d5-f34g-4e03-ac9d-1f9786c66750/19045.2006.220908-0225.22h2_release_svc_refresh_CLIENTENTERPRISEEVAL_OEMRET_x64FRE_en-us.iso'
$expectedHash='EF7312733A9F5D7D51CFA04AC497671995674CA5E1058D5164D6028F0938D668'
$expectedLength=5550497792L
$final=Join-Path $dir 'Win10-Enterprise-Eval-22H2-x64-en-us.iso'
$part=$final+'.download'
$log=Join-Path $dir 'download-progress.txt'
function Log($msg){$line="[$(Get-Date -Format o)] $msg"; $line | Tee-Object -FilePath $log -Append}
if(Test-Path $final){
    if((Get-FileHash $final -Algorithm SHA256).Hash -ne $expectedHash){throw 'Existing final ISO hash is wrong; not replacing'}
    Log 'Existing ISO verified';exit 0
}
if((Get-PSDrive D).Free -lt 12GB){throw 'Insufficient space'}
$noProgress=0
while($true){
    $before=if(Test-Path $part){(Get-Item $part).Length}else{0L}
    if($before -gt $expectedLength){throw 'Partial file exceeds expected length'}
    if($before -eq $expectedLength){break}
    Log "Resuming from $before/$expectedLength bytes"
    & curl.exe --fail --location --silent --show-error --connect-timeout 30 --speed-limit 16384 --speed-time 120 --max-time 1800 --continue-at - --output $part $url
    $rc=$LASTEXITCODE
    $after=if(Test-Path $part){(Get-Item $part).Length}else{0L}
    Log "Download attempt returned $rc; $after/$expectedLength bytes"
    if($after -le $before){$noProgress++}else{$noProgress=0}
    if($noProgress -ge 8){throw 'Download made no progress after eight attempts'}
    if($after -lt $expectedLength){Start-Sleep -Seconds 2}
}
Log 'Computing SHA-256'
$hash=(Get-FileHash $part -Algorithm SHA256).Hash
if($hash -ne $expectedHash){throw "ISO HASH MISMATCH: $hash"}
Move-Item -LiteralPath $part -Destination $final
Log "VERIFIED $hash $final"
