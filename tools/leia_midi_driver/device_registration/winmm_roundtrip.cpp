// Actual WinMM round-trip acceptance utility for an approved Leia test port.
// --self-test never opens MIDI; --roundtrip sends test traffic ONLY if there
// is exactly one input and one output named Leia, with complete discovery.
// Run --roundtrip only in the isolated VM / approved installation test.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <new>
#pragma comment(lib,"winmm.lib")

namespace {
constexpr unsigned maxEvents=4096;
constexpr unsigned sxSize=513;
struct Event {
    volatile LONG ready=0;
    UINT message=0;
    DWORD_PTR value=0;
    DWORD_PTR timestamp=0;
    LONGLONG arrival=0;
};
LONGLONG qpc(){
    LARGE_INTEGER value={};
    QueryPerformanceCounter(&value);
    return value.QuadPart;
}
struct Collector {
    HANDLE changed=nullptr;
    volatile LONG reserved=0;
    volatile LONG overflow=0;
    std::array<Event,maxEvents> events{};
};
void CALLBACK onMidi(HMIDIIN,UINT message,DWORD_PTR context,DWORD_PTR p1,DWORD_PTR p2){
    if(message!=MIM_DATA && message!=MIM_LONGDATA && message!=MIM_ERROR &&
       message!=MIM_LONGERROR && message!=MIM_MOREDATA) return;
    auto* c=reinterpret_cast<Collector*>(context);
    if(!c) return;
    const LONG index=InterlockedIncrement(&c->reserved)-1;
    if(index<0 || static_cast<unsigned>(index)>=maxEvents){
        InterlockedExchange(&c->overflow,1);
    }else{
        Event& e=c->events[static_cast<unsigned>(index)];
        e.arrival=qpc(); e.message=message; e.value=p1; e.timestamp=p2;
        InterlockedExchange(&e.ready,1);
    }
    if(c->changed) SetEvent(c->changed);
}
bool await(Collector& c,unsigned index,DWORD timeout=2000){
    if(index>=maxEvents) return false;
    const ULONGLONG deadline=GetTickCount64()+timeout;
    for(;;){
        if(InterlockedCompareExchange(&c.overflow,0,0)) return false;
        if(InterlockedCompareExchange(&c.events[index].ready,0,0)) return true;
        const ULONGLONG now=GetTickCount64();
        if(now>=deadline) return false;
        const DWORD r=WaitForSingleObject(c.changed,static_cast<DWORD>(deadline-now));
        if(r!=WAIT_OBJECT_0) return false;
    }
}
DWORD packed(BYTE status,BYTE d1=0,BYTE d2=0){
    return static_cast<DWORD>(status)|(static_cast<DWORD>(d1)<<8)|
        (static_cast<DWORD>(d2)<<16);
}
DWORD maskFor(DWORD value){
    const BYTE s=static_cast<BYTE>(value&0xff);
    if(s>=0xf8 || s==0xf6) return 0xff;
    if((s&0xe0)==0xc0 || s==0xf1 || s==0xf3) return 0xffff;
    return 0xffffff;
}
bool matches(const Event& e,DWORD expected){
    const DWORD mask=maskFor(expected);
    return e.message==MIM_DATA &&
        (static_cast<DWORD>(e.value)&mask)==(expected&mask);
}
struct Ports { UINT input=0,output=0; unsigned inCount=0,outCount=0,errors=0; };
int result(const Ports& p){
    if(p.errors) return 3;
    if(p.inCount==1 && p.outCount==1) return 0;
    if(!p.inCount && !p.outCount) return 4;
    return 5;
}
Ports findLeia(){
    Ports p;
    const UINT ins=midiInGetNumDevs(),outs=midiOutGetNumDevs();
    for(UINT i=0;i<ins;++i){
        MIDIINCAPSW caps={};
        if(midiInGetDevCapsW(i,&caps,sizeof caps)!=MMSYSERR_NOERROR){++p.errors;continue;}
        caps.szPname[MAXPNAMELEN-1]=0;
        if(std::wcscmp(caps.szPname,L"Leia")==0){++p.inCount;p.input=i;}
    }
    for(UINT i=0;i<outs;++i){
        MIDIOUTCAPSW caps={};
        if(midiOutGetDevCapsW(i,&caps,sizeof caps)!=MMSYSERR_NOERROR){++p.errors;continue;}
        caps.szPname[MAXPNAMELEN-1]=0;
        if(std::wcscmp(caps.szPname,L"Leia")==0){++p.outCount;p.output=i;}
    }
    return p;
}
bool mm(MMRESULT r,const wchar_t* step){
    if(r==MMSYSERR_NOERROR) return true;
    std::wprintf(L"FAIL %ls: %u\n",step,r); return false;
}
struct Trial {
    Collector collector;
    HMIDIIN in=nullptr;
    HMIDIOUT out=nullptr;
    MIDIHDR inHeader={},outHeader={};
    std::array<char,1024> input{};
    std::array<char,sxSize> output{};
    bool inPrepared=false,outPrepared=false;
    bool close(){
        bool ok=true;
        if(out){
            if(!mm(midiOutReset(out),L"output reset")) ok=false;
            if(outPrepared && !mm(midiOutUnprepareHeader(out,&outHeader,sizeof outHeader),L"output unprepare")) ok=false;
            if(mm(midiOutClose(out),L"output close")) out=nullptr; else ok=false;
        }
        if(in){
            if(!mm(midiInStop(in),L"input stop")) ok=false;
            if(!mm(midiInReset(in),L"input reset")) ok=false;
            if(inPrepared && !mm(midiInUnprepareHeader(in,&inHeader,sizeof inHeader),L"input unprepare")) ok=false;
            if(mm(midiInClose(in),L"input close")) in=nullptr; else ok=false;
        }
        return ok;
    }
};
bool run(Trial& t,const Ports& p){
    t.collector.changed=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!t.collector.changed) return false;
    if(!mm(midiInOpen(&t.in,p.input,reinterpret_cast<DWORD_PTR>(&onMidi),
        reinterpret_cast<DWORD_PTR>(&t.collector),CALLBACK_FUNCTION),L"input open")) return false;
    if(!mm(midiOutOpen(&t.out,p.output,0,0,CALLBACK_NULL),L"output open")) return false;
    t.inHeader.lpData=t.input.data();
    t.inHeader.dwBufferLength=static_cast<DWORD>(t.input.size());
    if(!mm(midiInPrepareHeader(t.in,&t.inHeader,sizeof t.inHeader),L"input prepare")) return false;
    t.inPrepared=true;
    if(!mm(midiInAddBuffer(t.in,&t.inHeader,sizeof t.inHeader),L"input add buffer") ||
        !mm(midiInStart(t.in),L"input start")) return false;

    LARGE_INTEGER freq={};
    if(!QueryPerformanceFrequency(&freq) || freq.QuadPart<=0) return false;
    std::array<double,64> latency{};
    unsigned next=0;
    auto sendAndWait=[&](DWORD message){
        const LONGLONG sent=qpc();
        if(!mm(midiOutShortMsg(t.out,message),L"short send")) return false;
        if(!await(t.collector,next) || !matches(t.collector.events[next],message)){
            std::wprintf(L"FAIL short receive at %u, expected 0x%06lX\n",next,message);
            return false;
        }
        latency[next]=1000.0*static_cast<double>(t.collector.events[next].arrival-sent)/
            static_cast<double>(freq.QuadPart);
        ++next; return true;
    };
    for(unsigned i=0;i<32;++i){
        const BYTE channel=static_cast<BYTE>(i%16);
        const BYTE note=static_cast<BYTE>(48+i%24);
        if(!sendAndWait(packed(static_cast<BYTE>(0x90|channel),note,80)) ||
           !sendAndWait(packed(static_cast<BYTE>(0x80|channel),note,0))) return false;
    }
    std::sort(latency.begin(),latency.end());
    std::wprintf(L"64 paced note messages: PASS; latency ms p50=%.3f p95=%.3f max=%.3f\n",
        latency[31],latency[60],latency.back());

    constexpr unsigned burstPairs=512;
    for(unsigned i=0;i<burstPairs;++i){
        const BYTE channel=static_cast<BYTE>(i%16),note=static_cast<BYTE>(32+i%64);
        if(!mm(midiOutShortMsg(t.out,packed(static_cast<BYTE>(0x90|channel),note,73)),L"burst note on") ||
           !mm(midiOutShortMsg(t.out,packed(static_cast<BYTE>(0x80|channel),note,0)),L"burst note off")) return false;
    }
    for(unsigned i=0;i<burstPairs;++i){
        const BYTE channel=static_cast<BYTE>(i%16),note=static_cast<BYTE>(32+i%64);
        const DWORD messages[]={packed(static_cast<BYTE>(0x90|channel),note,73),
                                packed(static_cast<BYTE>(0x80|channel),note,0)};
        for(DWORD msg:messages){
            if(!await(t.collector,next) || !matches(t.collector.events[next],msg)){
                std::wprintf(L"FAIL burst receive at %u\n",next); return false;
            }
            ++next;
        }
    }
    std::wprintf(L"1024 burst note messages: PASS (exact order and values)\n");
    const DWORD other[]={packed(0xb0,1,100),packed(0xe0,1,64),packed(0xc0,9),packed(0xf8)};
    for(DWORD msg:other){
        if(!mm(midiOutShortMsg(t.out,msg),L"other short send") ||
           !await(t.collector,next) || !matches(t.collector.events[next],msg)) return false;
        ++next;
    }
    std::wprintf(L"CC, pitch bend, program change, MIDI clock: PASS\n");

    t.output.front()=static_cast<char>(0xf0); t.output[1]=0x7d;
    for(unsigned i=2;i+1<sxSize;++i) t.output[i]=static_cast<char>((i*13)%128);
    t.output.back()=static_cast<char>(0xf7);
    t.outHeader.lpData=t.output.data();
    t.outHeader.dwBufferLength=static_cast<DWORD>(t.output.size());
    if(!mm(midiOutPrepareHeader(t.out,&t.outHeader,sizeof t.outHeader),L"output prepare")) return false;
    t.outPrepared=true;
    if(!mm(midiOutLongMsg(t.out,&t.outHeader,sizeof t.outHeader),L"SysEx send")) return false;
    if(!await(t.collector,next,5000)) {std::wprintf(L"FAIL SysEx receive timeout\n");return false;}
    const Event& e=t.collector.events[next];
    if(e.message!=MIM_LONGDATA || e.value!=reinterpret_cast<DWORD_PTR>(&t.inHeader) ||
        t.inHeader.dwBytesRecorded!=sxSize ||
        std::memcmp(t.input.data(),t.output.data(),sxSize)!=0){
        std::wprintf(L"FAIL SysEx mismatch: message=%u bytes=%lu\n",e.message,t.inHeader.dwBytesRecorded);
        return false;
    }
    const ULONGLONG deadline=GetTickCount64()+5000;
    // MHDR_DONE is set asynchronously by WinMM/the driver.
    const volatile DWORD* flags=&t.outHeader.dwFlags;
    while(!(*flags&MHDR_DONE) && GetTickCount64()<deadline) Sleep(1);
    if(!(*flags&MHDR_DONE)) {std::wprintf(L"FAIL SysEx output completion\n");return false;}
    ++next;
    if(InterlockedCompareExchange(&t.collector.reserved,0,0)!=static_cast<LONG>(next)){
        std::wprintf(L"FAIL unexpected input traffic\n");return false;
    }
    std::wprintf(L"513-byte SysEx: PASS (exact bytes, output completion)\n");
    return true;
}
int selfTest(){
    auto* c=new(std::nothrow) Collector;
    if(!c) return 1;
    c->changed=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!c->changed){delete c;return 1;}
    unsigned n=0,failed=0;
    auto check=[&](bool b){++n;if(!b)++failed;};
    check(result(Ports{})==4);
    Ports p; p.inCount=p.outCount=1; check(result(p)==0);
    p.outCount=2; check(result(p)==5); p.errors=1; check(result(p)==3);
    check(maskFor(packed(0x90,1,2))==0xffffff);
    check(maskFor(packed(0xc0,1))==0xffff);
    check(maskFor(packed(0xf8))==0xff);
    const auto ctx=reinterpret_cast<DWORD_PTR>(c);
    onMidi(nullptr,MIM_OPEN,ctx,0,0);
    check(c->reserved==0);
    onMidi(nullptr,MIM_DATA,ctx,packed(0x90,60,73),7);
    check(await(*c,0,10)); check(matches(c->events[0],packed(0x90,60,73)));
    check(!matches(c->events[0],packed(0x80,60,0)));
    check(c->events[0].timestamp==7);
    onMidi(nullptr,MIM_DATA,ctx,packed(0xc0,9,127),8);
    check(await(*c,1,10)); check(matches(c->events[1],packed(0xc0,9)));
    onMidi(nullptr,MIM_ERROR,ctx,0,0);
    check(await(*c,2,10)); check(!matches(c->events[2],0));
    check(!await(*c,3,5));
    InterlockedExchange(&c->reserved,static_cast<LONG>(maxEvents));
    onMidi(nullptr,MIM_DATA,ctx,0,0);
    check(c->overflow==1); check(!await(*c,0,10));
    CloseHandle(c->changed); delete c;
    std::wprintf(L"Round-trip self-test: %u checks, %u failed\n",n,failed);
    return failed?1:0;
}
}
int wmain(int argc,wchar_t** argv){
    if(argc==2 && std::wcscmp(argv[1],L"--self-test")==0) return selfTest();
    if(argc!=2 || std::wcscmp(argv[1],L"--roundtrip")!=0){
        std::wprintf(L"Usage: leia_roundtrip --self-test | --roundtrip (approved isolated Leia port only)\n");
        return 2;
    }
    const Ports p=findLeia();
    const int status=result(p);
    if(status){
        std::wprintf(L"BLOCKED: Leia inputs=%u outputs=%u discovery errors=%u; no ports opened.\n",
            p.inCount,p.outCount,p.errors);
        return status;
    }
    auto* trial=new(std::nothrow) Trial;
    if(!trial) return 1;
    const bool ok=run(*trial,p);
    const bool cleaned=trial->close();
    // If either close failed, retain callback/header memory until process exit.
    if(!trial->in && !trial->out){
        if(trial->collector.changed) CloseHandle(trial->collector.changed);
        delete trial;
    }
    std::wprintf(L"Actual WinMM round-trip: %ls\n",ok&&cleaned?L"PASS":L"FAIL");
    return ok&&cleaned?0:1;
}
