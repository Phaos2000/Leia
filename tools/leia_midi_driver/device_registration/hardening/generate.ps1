$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
$root=Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$repo=Split-Path (Split-Path $root -Parent) -Parent
$src=Join-Path $root 'leia_midi_driver.cpp'
$test=Join-Path $repo 'tests\test_leia_midi_driver.cpp'
if((Get-FileHash -LiteralPath $src).Hash -ne 'A3A1044B73FCD104A4BE3A59E6D2F48B03F4206D37CA8A2EB320F9DB2BFB870C'){throw 'Unexpected driver baseline'}
if((Get-FileHash -LiteralPath $test).Hash -ne '08EE6B3C43EF45854FAE5E68825B76697D2D6E9CD278390BD6E70E5B7B29ECCD'){throw 'Unexpected test baseline'}
$nl=[string][char]10
function Read-LF([string]$path){return [IO.File]::ReadAllText($path).Replace([string][char]13,'')}
function Change([string]$text,[string]$old,[string]$new){
    $old=$old.Replace([string][char]13,'')
    $new=$new.Replace([string][char]13,'')
    $i=$text.IndexOf($old,[StringComparison]::Ordinal)
    if($i -lt 0 -or $text.IndexOf($old,$i+$old.Length,[StringComparison]::Ordinal) -ge 0){throw "Missing/nonunique anchor: $old"}
    return $text.Substring(0,$i)+$new+$text.Substring($i+$old.Length)
}
$s=Read-LF $src
$s=Change $s '#include <sddl.h>' ('#include <sddl.h>'+$nl+'#include <aclapi.h>')
$s=Change $s 'wchar_t g_ns[64] = L"LeiaMidi.v1";' 'wchar_t g_ns[64] = L"LeiaMidi.v2";'
$a=$s.IndexOf('// Any process of the logged-on session may use the objects',[StringComparison]::Ordinal)
$b=$s.IndexOf('// Per-process shared state (one per process, reference counted)',[StringComparison]::Ordinal)
if($a -lt 0 -or $b -le $a){throw 'IPC section anchor failed'}
$s=$s.Substring(0,$a)+(Read-LF (Join-Path $PSScriptRoot 'security.inc.txt'))+$nl+$s.Substring($b)
$s=Change $s 'c.ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, name);' 'c.ev = Checked(OpenEventW(EVENT_MODIFY_STATE | READ_CONTROL, FALSE, name));'
$old=@'
    DWORD w = WaitForSingleObject(s->mutex, kWriteLockTimeoutMs);
    return w == WAIT_OBJECT_0 || w == WAIT_ABANDONED;
'@
$new=@'
    DWORD w = WaitForSingleObject(s->mutex, kWriteLockTimeoutMs);
    if (w != WAIT_OBJECT_0 && w != WAIT_ABANDONED) return false;
    const LONG64 seq = s->hdr ? Load64(&s->hdr->writeSeq) : 0;
    if (seq < 0 || seq >= kBusy - 4096) { ReleaseMutex(s->mutex); return false; }
    return true;
'@
$s=Change $s $old $new
$old=@'
    LONG64 d = qpc - in->startQpc;
    if (d < 0) d = 0;
    return (DWORD)(d * 1000 / in->shared->qpcFreq);
'@
$new=@'
    const LONG64 now = NowQpc();
    if (qpc < in->startQpc || qpc > now || in->startQpc < 0) return 0;
    const LONG64 d = qpc - in->startQpc;
    const LONG64 f = in->shared->qpcFreq;
    return static_cast<DWORD>((static_cast<ULONGLONG>(d / f) * 1000u) +
        static_cast<ULONGLONG>((d % f) * 1000 / f));
'@
$s=Change $s $old $new
$s=Change $s '        if (c >= ws) return;' '        if (ws < 0 || ws >= kBusy - 4096 || c < 0 || c >= ws) return;'
$s=Change $s 'extern "C" int WINAPI LeiaTestSetNamespace(const wchar_t* ns) {' ('#ifdef LEIA_TEST_BUILD'+$nl+'extern "C" int WINAPI LeiaTestSetNamespace(const wchar_t* ns) {')
$s=Change $s '// Nothing happens at load: every resource is made on the first open and freed' ('#endif'+$nl+$nl+'// Nothing happens at load: every resource is made on the first open and freed')
$t=Read-LF $test
$t=Change $t '#include <mmddk.h>' ('#include <mmddk.h>'+$nl+'#include <sddl.h>')
$anchor='}  // namespace'+$nl+$nl+'int wmain(int argc, wchar_t** argv) {'
$t=Change $t $anchor ((Read-LF (Join-Path $PSScriptRoot 'security_tests.inc.txt'))+$nl+$anchor)
$t=Change $t '    TestOpenErrors();' ('    TestOpenErrors();'+$nl+'    TestUnsafeObjects(ns);'+$nl+'    TestCorruptSequence(ns);')
$enc=[Text.UTF8Encoding]::new($false)
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'leia_midi_driver.cpp'),$s,$enc)
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'test_leia_midi_driver.cpp'),$t,$enc)
'Isolated hardened source and regression suite generated from verified baselines.'
