// Experimental PortCls MIDI loopback. Build-only; never load on production PC.
// Original implementation; no third-party MIDI libraries or private protocols.
#include <ntddk.h>
#include <initguid.h>
#include <portcls.h>
#include "midi_fifo.h"

constexpr ULONG tag=0x4d41654c; // LeAM
void* operator new(size_t,void* p) noexcept {return p;}
void operator delete(void* p) noexcept {if(p)ExFreePoolWithTag(p,tag);}
void operator delete(void* p,size_t) noexcept {if(p)ExFreePoolWithTag(p,tag);}

namespace {
constexpr ULONG renderPin=0,capturePin=3;
WCHAR subdeviceName[]=L"LeiaMidiKs";

KSDATARANGE_MUSIC musicRange={
    {sizeof(KSDATARANGE_MUSIC),0,0,0,
     {STATIC_KSDATAFORMAT_TYPE_MUSIC},{STATIC_KSDATAFORMAT_SUBTYPE_MIDI},{STATIC_KSDATAFORMAT_SPECIFIER_NONE}},
    {STATIC_KSMUSIC_TECHNOLOGY_PORT},0,0,0xffff
};
PKSDATARANGE ranges[]={reinterpret_cast<PKSDATARANGE>(&musicRange)};
const GUID pinNameRender={0xcae61a63,0x6776,0x42b4,{0xab,0xe1,0x0c,0x3b,0x30,0x09,0xad,0x01}};
const GUID pinNameCapture={0xcae61a63,0x6776,0x42b4,{0xab,0xe1,0x0c,0x3b,0x30,0x09,0xad,0x02}};
const GUID categories[]={
    {STATIC_KSCATEGORY_AUDIO},{STATIC_KSCATEGORY_RENDER},{STATIC_KSCATEGORY_CAPTURE}
};
const PCPIN_DESCRIPTOR pins[]={
    {1,1,0,nullptr,{0,nullptr,0,nullptr,1,ranges,KSPIN_DATAFLOW_IN,KSPIN_COMMUNICATION_SINK,&KSCATEGORY_AUDIO,&pinNameRender,{0}}},
    {0,0,0,nullptr,{0,nullptr,0,nullptr,1,ranges,KSPIN_DATAFLOW_OUT,KSPIN_COMMUNICATION_NONE,&KSNODETYPE_MIDI_JACK,nullptr,{0}}},
    {0,0,0,nullptr,{0,nullptr,0,nullptr,1,ranges,KSPIN_DATAFLOW_IN,KSPIN_COMMUNICATION_NONE,&KSNODETYPE_MIDI_JACK,nullptr,{0}}},
    {1,1,0,nullptr,{0,nullptr,0,nullptr,1,ranges,KSPIN_DATAFLOW_OUT,KSPIN_COMMUNICATION_SINK,&KSCATEGORY_AUDIO,&pinNameCapture,{0}}}
};
const PCCONNECTION_DESCRIPTOR connections[]={
    {PCFILTER_NODE,0,PCFILTER_NODE,1},
    {PCFILTER_NODE,2,PCFILTER_NODE,3}
};
PCFILTER_DESCRIPTOR descriptor={
    0,nullptr,sizeof(PCPIN_DESCRIPTOR),RTL_NUMBER_OF(pins),pins,
    sizeof(PCNODE_DESCRIPTOR),0,nullptr,RTL_NUMBER_OF(connections),connections,
    RTL_NUMBER_OF(categories),categories
};

bool guidEqual(const GUID& a,const GUID& b){
    return RtlCompareMemory(&a,&b,sizeof(GUID))==sizeof(GUID);
}
bool formatValid(PKSDATAFORMAT f){
    return f && f->FormatSize>=sizeof(KSDATAFORMAT) &&
        guidEqual(f->MajorFormat,KSDATAFORMAT_TYPE_MUSIC) &&
        guidEqual(f->SubFormat,KSDATAFORMAT_SUBTYPE_MIDI) &&
        guidEqual(f->Specifier,KSDATAFORMAT_SPECIFIER_NONE);
}

class Miniport;
class Stream final:public IMiniportMidiStream {
    volatile LONG ref_=1;
    Miniport* parent_;
    bool capture_;
    KSSTATE state_=KSSTATE_STOP; // guarded by parent lock
public:
    Stream(Miniport* p,bool c);
    ~Stream();
    STDMETHODIMP_(NTSTATUS) QueryInterface(REFIID id,PVOID* result) override;
    STDMETHODIMP_(ULONG) AddRef() override {return static_cast<ULONG>(InterlockedIncrement(&ref_));}
    STDMETHODIMP_(ULONG) Release() override;
    STDMETHODIMP_(NTSTATUS) SetFormat(PKSDATAFORMAT f) override {
        return formatValid(f)?STATUS_SUCCESS:STATUS_NO_MATCH;
    }
    STDMETHODIMP_(NTSTATUS) SetState(KSSTATE s) override;
    STDMETHODIMP_(NTSTATUS) Read(PVOID buffer,ULONG count,PULONG read) override;
    STDMETHODIMP_(NTSTATUS) Write(PVOID buffer,ULONG count,PULONG written) override;
    friend class Miniport;
};

class Miniport final:public IMiniportMidi {
    volatile LONG ref_=1;
    KSPIN_LOCK lock_;
    leia::MidiFifo<65536> fifo_;
    Stream* reader_=nullptr;
    Stream* writer_=nullptr;
    PSERVICEGROUP group_=nullptr;
    bool blocked_=false;
    void notify(){if(group_)group_->RequestService();}
public:
    Miniport(){KeInitializeSpinLock(&lock_);}
    ~Miniport(){if(group_)group_->Release();}
    STDMETHODIMP_(NTSTATUS) QueryInterface(REFIID id,PVOID* result) override {
        if(!result) return STATUS_INVALID_PARAMETER;
        *result=nullptr;
        if(guidEqual(id,IID_IUnknown)||guidEqual(id,IID_IMiniport)||guidEqual(id,IID_IMiniportMidi)){
            *result=static_cast<IMiniportMidi*>(this);
            AddRef();return STATUS_SUCCESS;
        }
        return STATUS_NOINTERFACE;
    }
    STDMETHODIMP_(ULONG) AddRef() override {return static_cast<ULONG>(InterlockedIncrement(&ref_));}
    STDMETHODIMP_(ULONG) Release() override {
        LONG n=InterlockedDecrement(&ref_);
        if(!n){this->~Miniport();ExFreePoolWithTag(this,tag);}
        return static_cast<ULONG>(n);
    }
    STDMETHODIMP_(NTSTATUS) GetDescription(PPCFILTER_DESCRIPTOR* result) override {
        if(!result)return STATUS_INVALID_PARAMETER;
        *result=&descriptor;return STATUS_SUCCESS;
    }
    STDMETHODIMP_(NTSTATUS) DataRangeIntersection(ULONG pin,PKSDATARANGE requested,
            PKSDATARANGE matching,ULONG length,PVOID result,PULONG required) override {
        if(!required||!requested||!matching)return STATUS_INVALID_PARAMETER;
        *required=0;
        if(pin>=RTL_NUMBER_OF(pins)||requested->FormatSize<sizeof(KSDATARANGE)||
           matching->FormatSize<sizeof(KSDATARANGE))return STATUS_NO_MATCH;
        if(!guidEqual(requested->MajorFormat,KSDATAFORMAT_TYPE_MUSIC)&&
           !guidEqual(requested->MajorFormat,KSDATAFORMAT_TYPE_WILDCARD))return STATUS_NO_MATCH;
        if(!guidEqual(requested->SubFormat,KSDATAFORMAT_SUBTYPE_MIDI)&&
           !guidEqual(requested->SubFormat,KSDATAFORMAT_SUBTYPE_WILDCARD))return STATUS_NO_MATCH;
        if(!guidEqual(requested->Specifier,KSDATAFORMAT_SPECIFIER_NONE)&&
           !guidEqual(requested->Specifier,KSDATAFORMAT_SPECIFIER_WILDCARD))return STATUS_NO_MATCH;
        *required=sizeof(KSDATAFORMAT);
        if(!length)return STATUS_BUFFER_OVERFLOW;
        if(length<*required)return STATUS_BUFFER_TOO_SMALL;
        if(!result)return STATUS_INVALID_PARAMETER;
        KSDATAFORMAT f={sizeof(KSDATAFORMAT),0,0,0,{STATIC_KSDATAFORMAT_TYPE_MUSIC},
                       {STATIC_KSDATAFORMAT_SUBTYPE_MIDI},{STATIC_KSDATAFORMAT_SPECIFIER_NONE}};
        RtlCopyMemory(result,&f,sizeof(f));
        return STATUS_SUCCESS;
    }
    STDMETHODIMP_(NTSTATUS) Init(PUNKNOWN,PRESOURCELIST,PPORTMIDI port,PSERVICEGROUP* service) override {
        if(!port||!service)return STATUS_INVALID_PARAMETER;
        *service=nullptr;
        if(group_)return STATUS_INVALID_DEVICE_STATE;
        NTSTATUS s=PcNewServiceGroup(&group_,nullptr);
        if(!NT_SUCCESS(s))return s;
        group_->AddRef();
        *service=group_;
        // PortCls registers its service sink using the returned group.
        return STATUS_SUCCESS;
    }
    STDMETHODIMP_(void) Service() override {}
    STDMETHODIMP_(NTSTATUS) NewStream(PMINIPORTMIDISTREAM* result,PUNKNOWN outer,POOL_TYPE,
            ULONG pin,BOOLEAN capture,PKSDATAFORMAT format,PSERVICEGROUP* service) override {
        if(!result||!service)return STATUS_INVALID_PARAMETER;
        *result=nullptr;*service=nullptr;
        if(outer)return STATUS_NOT_SUPPORTED; // explicit non-aggregation first slice
        if(!group_||!formatValid(format)||pin!=(capture?capturePin:renderPin))return STATUS_NO_MATCH;
        void* memory=ExAllocatePool2(POOL_FLAG_NON_PAGED,sizeof(Stream),tag);
        if(!memory)return STATUS_INSUFFICIENT_RESOURCES;
        auto* stream=new(memory)Stream(this,capture!=FALSE);
        KIRQL old;KeAcquireSpinLock(&lock_,&old);
        Stream*& slot=capture?reader_:writer_;
        bool occupied=slot!=nullptr;
        if(!occupied)slot=stream;
        KeReleaseSpinLock(&lock_,old);
        if(occupied){stream->Release();return STATUS_DEVICE_BUSY;}
        group_->AddRef();*service=group_;*result=stream;
        return STATUS_SUCCESS;
    }
    friend class Stream;
};

Stream::Stream(Miniport* p,bool c):parent_(p),capture_(c){parent_->AddRef();}
Stream::~Stream(){
    bool wake=false;
    KIRQL old;KeAcquireSpinLock(&parent_->lock_,&old);
    auto*& slot=capture_?parent_->reader_:parent_->writer_;
    if(slot==this){
        slot=nullptr;
        if(capture_){parent_->fifo_.clear();wake=parent_->blocked_;parent_->blocked_=false;}
    }
    KeReleaseSpinLock(&parent_->lock_,old);
    if(wake)parent_->notify();
    parent_->Release();
}
STDMETHODIMP_(NTSTATUS) Stream::QueryInterface(REFIID id,PVOID* result){
    if(!result)return STATUS_INVALID_PARAMETER;
    *result=nullptr;
    if(guidEqual(id,IID_IUnknown)||guidEqual(id,IID_IMiniportMidiStream)){
        *result=static_cast<IMiniportMidiStream*>(this);AddRef();return STATUS_SUCCESS;
    }
    return STATUS_NOINTERFACE;
}
STDMETHODIMP_(ULONG) Stream::Release(){
    LONG n=InterlockedDecrement(&ref_);
    if(!n){this->~Stream();ExFreePoolWithTag(this,tag);}
    return static_cast<ULONG>(n);
}
STDMETHODIMP_(NTSTATUS) Stream::SetState(KSSTATE s){
    if(s<KSSTATE_STOP||s>KSSTATE_RUN)return STATUS_INVALID_PARAMETER;
    bool wake=false;
    KIRQL old;KeAcquireSpinLock(&parent_->lock_,&old);
    state_=s;
    if(capture_&&s!=KSSTATE_RUN){
        parent_->fifo_.clear();wake=parent_->blocked_;parent_->blocked_=false;
    }
    KeReleaseSpinLock(&parent_->lock_,old);
    if(wake)parent_->notify();
    return STATUS_SUCCESS;
}
STDMETHODIMP_(NTSTATUS) Stream::Read(PVOID buffer,ULONG count,PULONG read){
    if(!read)return STATUS_INVALID_PARAMETER;*read=0;
    if(!capture_||(!buffer&&count))return STATUS_INVALID_DEVICE_REQUEST;
    bool wake=false;
    KIRQL old;KeAcquireSpinLock(&parent_->lock_,&old);
    if(state_==KSSTATE_RUN){
        *read=parent_->fifo_.read(static_cast<unsigned char*>(buffer),count);
        if(*read&&parent_->blocked_){parent_->blocked_=false;wake=true;}
    }
    KeReleaseSpinLock(&parent_->lock_,old);
    if(wake)parent_->notify();
    return STATUS_SUCCESS;
}
STDMETHODIMP_(NTSTATUS) Stream::Write(PVOID buffer,ULONG count,PULONG written){
    if(!written)return STATUS_INVALID_PARAMETER;*written=0;
    if(capture_||(!buffer&&count))return STATUS_INVALID_DEVICE_REQUEST;
    bool wake=false;
    KIRQL old;KeAcquireSpinLock(&parent_->lock_,&old);
    if(state_==KSSTATE_RUN){
        if(!parent_->reader_||parent_->reader_->state_!=KSSTATE_RUN){
            // No subscriber: consume, rather than replay stale MIDI at later open.
            *written=count;
        }else{
            bool empty=parent_->fifo_.size()==0;
            *written=parent_->fifo_.write(static_cast<const unsigned char*>(buffer),count);
            if(*written<count&&parent_->fifo_.space()<4)parent_->blocked_=true;
            wake=empty&&*written!=0;
        }
    }
    KeReleaseSpinLock(&parent_->lock_,old);
    if(wake)parent_->notify();
    return STATUS_SUCCESS;
}

NTSTATUS NTAPI StartDevice(PDEVICE_OBJECT device,PIRP irp,PRESOURCELIST resources){
    PPORT port=nullptr;
    NTSTATUS s=PcNewPort(&port,CLSID_PortMidi);
    if(!NT_SUCCESS(s))return s;
    void* memory=ExAllocatePool2(POOL_FLAG_NON_PAGED,sizeof(Miniport),tag);
    if(!memory){port->Release();return STATUS_INSUFFICIENT_RESOURCES;}
    auto* mini=new(memory)Miniport();
    s=port->Init(device,irp,mini,nullptr,resources);
    if(NT_SUCCESS(s))s=PcRegisterSubdevice(device,subdeviceName,port);
    mini->Release();
    port->Release();
    return s;
}
NTSTATUS AddDevice(PDRIVER_OBJECT driver,PDEVICE_OBJECT pdo){
    return PcAddAdapterDevice(driver,pdo,StartDevice,1,0);
}
}
extern "C" NTSTATUS DriverEntry(PDRIVER_OBJECT driver,PUNICODE_STRING path){
    return PcInitializeAdapterDriver(driver,path,AddDevice);
}
