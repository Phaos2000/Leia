// Verify installed WinMM port discovery. No port is opened or written.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <cstdio>
#include <cwchar>
#include <array>
#pragma comment(lib,"winmm.lib")

struct Counts { unsigned inputs=0,outputs=0,errors=0; };
int result(const Counts& c) {
    if (c.errors) return 3;
    if (c.inputs==1 && c.outputs==1) return 0;
    if (!c.inputs && !c.outputs) return 4;
    return 5;
}
int selfTest() {
    const std::array<Counts,7> samples={{{0,0,0},{1,1,0},{1,0,0},{0,1,0},{2,1,0},{1,2,0},{1,1,1}}};
    const std::array<int,7> expected={{4,0,5,5,5,5,3}};
    unsigned failed=0;
    for (size_t i=0;i<samples.size();++i) if (result(samples[i])!=expected[i]) ++failed;
    std::printf("Discovery self-test: %zu checks, %u failed\n",samples.size(),failed);
    return failed?1:0;
}
int wmain(int argc,wchar_t** argv) {
    if (argc==2 && std::wcscmp(argv[1],L"--self-test")==0) return selfTest();
    if (argc!=1) { std::printf("Usage: leia_port_probe [--self-test]\n"); return 2; }
    Counts c;
    std::wprintf(L"WinMM discovery (%zu-bit process)\n",8*sizeof(void*));
    const UINT nIn=midiInGetNumDevs(), nOut=midiOutGetNumDevs();
    for (UINT i=0;i<nIn;++i) {
        MIDIINCAPSW caps={};
        const MMRESULT r=midiInGetDevCapsW(i,&caps,sizeof caps);
        if (r!=MMSYSERR_NOERROR) { ++c.errors; std::wprintf(L"IN  %u error=%u\n",i,r); continue; }
        caps.szPname[MAXPNAMELEN-1]=0;
        if (!std::wcscmp(caps.szPname,L"Leia")) ++c.inputs;
        std::wprintf(L"IN  %u %ls\n",i,caps.szPname);
    }
    for (UINT i=0;i<nOut;++i) {
        MIDIOUTCAPSW caps={};
        const MMRESULT r=midiOutGetDevCapsW(i,&caps,sizeof caps);
        if (r!=MMSYSERR_NOERROR) { ++c.errors; std::wprintf(L"OUT %u error=%u\n",i,r); continue; }
        caps.szPname[MAXPNAMELEN-1]=0;
        if (!std::wcscmp(caps.szPname,L"Leia")) ++c.outputs;
        std::wprintf(L"OUT %u %ls\n",i,caps.szPname);
    }
    const int rc=result(c);
    std::wprintf(L"Total: %u inputs, %u outputs; Leia: %u input, %u output; errors=%u; result=%d\n",
        nIn,nOut,c.inputs,c.outputs,c.errors,rc);
    return rc;
}
