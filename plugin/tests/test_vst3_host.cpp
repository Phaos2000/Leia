#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/common/memorystream.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "ChordEngine.h"
#include "../source/MemoryEdits.h"
#include "../source/Audition.h"
#include "../source/EditorState.h"
#include "../source/OutputFeedback.h"
#include "../source/SequenceEditorClient.h"
#include "../source/SequencePluginTransport.h"
#include "../source/PerformanceActions.h"
#include <thread>
#include <chrono>
#include "pluginterfaces/vst/ivstmessage.h"
#include "base/source/fstreamer.h"
#include "SmartHarmony.h"
#include "SmartChordMap.h"
#include "VoicingPlanner.h"
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "pluginterfaces/gui/iplugview.h"
#ifdef LEIA_PIXEL_EDITOR
#include "ChordsGui.h"
#include "PopupMenuGui.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/base/keycodes.h"
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#endif
using namespace Steinberg;
using namespace Steinberg::Vst;
static void check(bool b,int l){if(!b){std::fprintf(stderr,"FAIL line %d\n",l);std::exit(1);}}
#define CHECK(x) check((x),__LINE__)
class MessageProbe final:public IConnectionPoint {
public:
    leia::plugin::FeedbackFrame frame{};
    leia::plugin::OutputReply output{};
    unsigned outputs=0;
    leia::plugin::MemoryMeta meta{};
    std::unique_ptr<leia::plugin::MusicalMemory> memory=std::make_unique<leia::plugin::MusicalMemory>();
    leia::seq::Document sequenceDoc;
    uint64_t sequenceRevision=0;
    leia::plugin::SequenceStatus sequenceStatus{};
    IConnectionPoint* forward=nullptr;
    unsigned frames=0,memories=0;
    tresult PLUGIN_API queryInterface(const TUID iid,void** obj)override{
        if(!obj)return kInvalidArgument;
        *obj=nullptr;
        if(FUnknownPrivate::iidEqual(iid,IConnectionPoint::iid)||FUnknownPrivate::iidEqual(iid,FUnknown::iid)){
            *obj=static_cast<IConnectionPoint*>(this);addRef();return kResultOk;
        }
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef()override{return ++refs;}
    uint32 PLUGIN_API release()override{return --refs;}
    tresult PLUGIN_API connect(IConnectionPoint*)override{return kResultOk;}
    tresult PLUGIN_API disconnect(IConnectionPoint*)override{return kResultOk;}
    tresult PLUGIN_API notify(IMessage* m)override{
        using namespace leia::plugin;
        const void* data=nullptr;uint32 size=0;
        if(std::strcmp(m->getMessageID(),feedbackReply)==0){
            CHECK(m->getAttributes()->getBinary(feedbackField,data,size)==kResultOk&&size==sizeof(frame));
            std::memcpy(&frame,data,size);CHECK(frame.valid());++frames;
        }else if(std::strcmp(m->getMessageID(),outputReply)==0){
            CHECK(m->getAttributes()->getBinary(outputField,data,size)==kResultOk&&size==sizeof(output));
            std::memcpy(&output,data,size);CHECK(output.snapshot.valid());++outputs;
        }else if(std::strcmp(m->getMessageID(),memoryReply)==0){
            CHECK(m->getAttributes()->getBinary(memoryField,data,size)==kResultOk);
            CHECK(decodeMemory(data,size,meta,*memory));++memories;
        }else if(std::strcmp(m->getMessageID(),sequenceReply)==0){
            int64 rev=0;CHECK(m->getAttributes()->getInt(sequenceRevisionField,rev)==kResultOk&&rev>0);
            sequenceRevision=uint64_t(rev);
            CHECK(m->getAttributes()->getBinary(sequenceStatusField,data,size)==kResultOk&&size==sizeof(sequenceStatus));
            std::memcpy(&sequenceStatus,data,size);CHECK(sequenceStatus.valid());
            if(m->getAttributes()->getBinary(sequenceDocumentField,data,size)==kResultOk)
                CHECK(leia::seq::decode(sequenceDoc,data,size));
        }
        return forward?forward->notify(m):kResultOk;
    }
private:
    uint32 refs=1;
};
#if defined(LEIA_PIXEL_EDITOR) && defined(_WIN32)
class TestHandler final:public IComponentHandler {
public:
    unsigned begins=0,ends=0,edits=0;
    ParamID last=0;ParamValue value=0;
    tresult PLUGIN_API queryInterface(const TUID iid,void** obj)override{
        if(!obj)return kInvalidArgument;
        *obj=nullptr;
        if(FUnknownPrivate::iidEqual(iid,IComponentHandler::iid)||FUnknownPrivate::iidEqual(iid,FUnknown::iid)){
            *obj=static_cast<IComponentHandler*>(this);addRef();return kResultOk;
        }
        return kNoInterface;
    }
    uint32 PLUGIN_API addRef()override{return ++refs;}
    uint32 PLUGIN_API release()override{return --refs;}
    tresult PLUGIN_API beginEdit(ParamID)override{++begins;return kResultOk;}
    tresult PLUGIN_API performEdit(ParamID id,ParamValue v)override{++edits;last=id;value=v;return kResultOk;}
    tresult PLUGIN_API endEdit(ParamID)override{++ends;return kResultOk;}
    tresult PLUGIN_API restartComponent(int32)override{return kResultOk;}
private:
    uint32 refs=1;
};
#endif
int main(int argc,char** argv){
    setvbuf(stdout,nullptr,_IONBF,0);setvbuf(stderr,nullptr,_IONBF,0);
#if defined(LEIA_PIXEL_EDITOR) && defined(_WIN32)
    CHECK(argc==2||argc==3);
    struct ComScope{
        bool initialized=false;
        ~ComScope(){if(initialized)CoUninitialize();}
    } com;
    if(argc==3){
        CHECK(std::string(argv[2])=="--com");
        CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
        com.initialized=true;
    }
#else
    CHECK(argc==2);
#endif
    std::string error;
    auto module=VST3::Hosting::Module::create(argv[1],error);
    if(!module)std::fprintf(stderr,"%s\n",error.c_str());
    CHECK(bool(module));
    auto host=owned(new HostApplication);
    const auto& factory=module->getFactory();
    factory.setHostContext(host.get());
    IPtr<IComponent> component;
    IPtr<IEditController> controller;
    for(const auto& c:factory.classInfos()){
        if(c.category()==kVstAudioEffectClass)component=factory.createInstance<IComponent>(c.ID());
        if(c.category()==kVstComponentControllerClass)controller=factory.createInstance<IEditController>(c.ID());
    }
    CHECK(component&&controller);
    CHECK(component->initialize(host.get())==kResultOk);
    CHECK(controller->initialize(host.get())==kResultOk);
    FUnknownPtr<IAudioProcessor> processor(component);
    CHECK(processor);
    CHECK(component->getBusCount(kEvent,kInput)==1&&component->getBusCount(kEvent,kOutput)==1);
    CHECK(component->getBusCount(kAudio,kInput)==0&&component->getBusCount(kAudio,kOutput)==1);
    CHECK(controller->getParameterCount()==149+leia::plugin::actionCount);
    for(unsigned i=0;i<leia::plugin::actionCount;++i){
        ParameterInfo info{};
        CHECK(controller->getParameterInfo(149+i,info)==kResultOk);
        CHECK(info.id==leia::plugin::actionFirst+i&&info.stepCount==1&&
            (info.flags&ParameterInfo::kCanAutomate)&&info.defaultNormalizedValue==0.);
    }
#ifdef LEIA_PIXEL_EDITOR
    {
        auto saved=owned(new MemoryStream);
        CHECK(controller->getState(saved.get())==kResultOk);
        CHECK(saved->getSize()>=16);
        const auto* bytes=reinterpret_cast<const uint8_t*>(saved->getData());
        std::vector<uint8_t> raw(bytes,bytes+saved->getSize());
        CHECK(raw[4]==4&&raw[5]==0&&raw[6]==0&&raw[7]==0&&raw[raw.size()-4]==1);
        auto readBack=[&](const std::vector<uint8_t>& data){
            auto stream=owned(new MemoryStream(const_cast<uint8_t*>(data.data()),data.size()));
            return controller->setState(stream.get());
        };
        auto checkPreference=[&](unsigned expected){
            auto stream=owned(new MemoryStream);
            CHECK(controller->getState(stream.get())==kResultOk);
            const auto* data=reinterpret_cast<const uint8_t*>(stream->getData());
            CHECK(stream->getSize()==saved->getSize()&&data[stream->getSize()-4]==expected);
        };
        auto off=raw;off[off.size()-4]=0;
        CHECK(readBack(off)==kResultOk);checkPreference(0);
        auto invalid=off;invalid[invalid.size()-4]=2;
        CHECK(readBack(invalid)!=kResultOk);checkPreference(0);
        auto legacy=raw;legacy[4]=3;legacy.resize(legacy.size()-4);
        CHECK(readBack(legacy)==kResultOk);checkPreference(1);
        CHECK(readBack(raw)==kResultOk);checkPreference(1);
        std::puts("PASS: controller colour preference roundtrip, malformed rejection and legacy v3 default");
    }
#endif
    CHECK(component->activateBus(kEvent,kInput,0,true)==kResultOk);
    CHECK(component->activateBus(kEvent,kOutput,0,true)==kResultOk);
    CHECK(component->activateBus(kAudio,kOutput,0,true)==kResultOk);
    ProcessSetup setup{};setup.processMode=kRealtime;setup.symbolicSampleSize=kSample32;
    setup.maxSamplesPerBlock=128;setup.sampleRate=48000;
    CHECK(processor->setupProcessing(setup)==kResultOk);
    CHECK(component->setActive(true)==kResultOk);
    CHECK(processor->setProcessing(true)==kResultOk);
    EventList in(128),out(512);ParameterChanges changes(149+leia::plugin::actionCount);
    std::array<float,128> l{},r{};
    float* buffers[]={l.data(),r.data()};
    AudioBusBuffers bus{};bus.numChannels=2;bus.channelBuffers32=buffers;
    ProcessData d{};d.processMode=kRealtime;d.symbolicSampleSize=kSample32;d.numSamples=128;
    d.numOutputs=1;d.outputs=&bus;d.inputEvents=&in;d.outputEvents=&out;d.inputParameterChanges=&changes;
    auto push=[&](bool on,int offset,int pitch,int id,int channel=0){
        Event e{};e.busIndex=0;e.sampleOffset=offset;
        if(on){e.type=Event::kNoteOnEvent;e.noteOn.channel=static_cast<int16>(channel);e.noteOn.pitch=static_cast<int16>(pitch);e.noteOn.velocity=1.f;e.noteOn.noteId=id;}
        else{e.type=Event::kNoteOffEvent;e.noteOff.channel=static_cast<int16>(channel);e.noteOff.pitch=static_cast<int16>(pitch);e.noteOff.noteId=id;}
        CHECK(in.addEvent(e)==kResultOk);
    };
    auto param=[&](ParamID id,int offset,double v){
        int32 i=0;auto* q=changes.addParameterData(id,i);CHECK(q);CHECK(q->addPoint(offset,v,i)==kResultOk);
    };
    // Opt-in timing of the actual loaded module; ordinary CTest is unchanged.
    if(std::getenv("LEIA_PROCESS_BENCH")){
        using Clock=std::chrono::steady_clock;
        auto measure=[&](const char* name,int blocks,auto prepare){
            const auto start=Clock::now();
            uint64_t emitted=0;
            for(int i=0;i<blocks;++i){
                in.clear();out.clear();changes.clearQueue();prepare(i);
                CHECK(processor->process(d)==kResultOk);
                emitted+=out.getEventCount();
            }
            const auto us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            std::printf("%s: %.3f us/block, %llu events\n",name,us/blocks,(unsigned long long)emitted);
        };
        param(0,0,1);CHECK(processor->process(d)==kResultOk);changes.clearQueue();out.clear();
        measure("empty",100000,[](int){});
        measure("dense note traffic",20000,[&](int){
            for(int k=0;k<16;++k)push(true,k,48+k,k,k); for(int k=0;k<16;++k)push(false,32+k,48+k,k,k);
        });
        measure("sparse automation",20000,[&](int){for(int k=15;k>=0;--k)param(1001,k*4,(k%2)*1.0);});
        measure("mixed dense MIDI and automation",10000,[&](int){
            for(int k=0;k<16;++k)push(true,k,48+k,k,k);
            for(int k=0;k<16;++k)push(false,32+k,48+k,k,k);
            for(int q=0;q<16;++q)for(int point=0;point<4;++point)
                param(static_cast<ParamID>(q),point*32,((q+point)&1)?1.0:0.0);
        });
        CHECK(processor->setProcessing(false)==kResultOk);
        CHECK(component->setActive(false)==kResultOk);
        CHECK(controller->terminate()==kResultOk);CHECK(component->terminate()==kResultOk);
        return 0;
    }
    std::array<std::array<int32,128>,16> sounding{};
    for(auto& ch:sounding)ch.fill(-1);
    unsigned ons=0,offs=0;
    auto run=[&]{
        out.clear();l.fill(1);r.fill(1);
        CHECK(processor->process(d)==kResultOk);
        CHECK(bus.silenceFlags==3);
        CHECK(std::all_of(l.begin(),l.end(),[](float x){return x==0;}));
        CHECK(std::all_of(r.begin(),r.end(),[](float x){return x==0;}));
        for(int32 i=0;i<out.getEventCount();++i){
            Event e{};CHECK(out.getEvent(i,e)==kResultOk);
            CHECK(e.sampleOffset>=0&&e.sampleOffset<128);
            if(e.type==Event::kNoteOnEvent){
                auto& v=sounding[e.noteOn.channel][e.noteOn.pitch];CHECK(v==-1);
                v=e.noteOn.noteId;CHECK(v<=-1000&&v>=-10000);++ons;
            }else if(e.type==Event::kNoteOffEvent){
                auto& v=sounding[e.noteOff.channel][e.noteOff.pitch];
                CHECK(v==e.noteOff.noteId);v=-1;++offs;
            }else CHECK(e.type==Event::kLegacyMIDICCOutEvent);
        }
        in.clear();changes.clearQueue();
    };
    auto event=[&](int i,bool on,int offset,int pitch){
        Event e{};CHECK(out.getEvent(i,e)==kResultOk);CHECK(e.sampleOffset==offset);
        CHECK(e.type==(on?Event::kNoteOnEvent:Event::kNoteOffEvent));
        CHECK((on?e.noteOn.pitch:e.noteOff.pitch)==pitch);
    };
    using namespace leia::plugin;
    FUnknownPtr<IConnectionPoint> processorPoint(component),controllerPoint(controller);
    CHECK(processorPoint&&controllerPoint);
    MessageProbe messageProbe;CHECK(processorPoint->connect(&messageProbe)==kResultOk);
    uint64_t outputRequestId=0;
    auto assertOutput=[&](bool known){
        auto m=owned(new HostMessage);m->setMessageID(outputRequest);
        OutputRequest req{1,++outputRequestId};
        CHECK(m->getAttributes()->setBinary(outputField,&req,sizeof(req))==kResultOk);
        const auto before=messageProbe.outputs;
        CHECK(processorPoint->notify(m.get())==kResultOk&&messageProbe.outputs==before+1);
        CHECK(messageProbe.output.correlation.session==req.session&&messageProbe.output.correlation.request==req.request);
        const auto& snapshot=messageProbe.output.snapshot;
        CHECK(bool(snapshot.available)==known);
        leia::PitchSet expected{};
        if(known)for(const auto& channel:sounding)for(unsigned n=0;n<128;++n)
            if(channel[n]!=-1)expected.set(n);
        CHECK(snapshot.pitches==expected);
    };
    assertOutput(false);
    CHECK(controller->getParamNormalized(2)==1.&&controller->getParamNormalized(35)==1.);
    push(true,7,60,97);push(false,39,60,97);run();
    CHECK(out.getEventCount()==8);event(0,true,7,60);event(3,true,7,71);CHECK(ons==offs);assertOutput(true);
    param(2,0,0);param(35,0,0);
    push(true,7,60,100);push(true,19,64,101);run();
    CHECK(out.getEventCount()==5);
    event(0,true,7,60);event(1,true,7,64);event(2,true,7,67);
    event(3,true,19,68);event(4,true,19,71);
    // OFF cancels generated voices at the exact automation offset.
    param(0,32,1);push(true,31,70,102);push(true,32,72,103);
    push(false,50,60,100);push(false,51,64,101);push(false,52,70,102);push(false,53,72,103);
    run();CHECK(out.getEventCount()==13);CHECK(ons==offs);
    event(3,false,32,60);event(11,true,32,72);event(12,false,53,72);
    param(0,0,0);param(1,9,1./(static_cast<unsigned>(mpk225::ChordType::Count)-1));
    push(true,9,60,-1001,1);push(true,12,60,-1002,1);
    push(false,20,60,-1001,1);push(false,21,60,-1002,1);run();
    CHECK(out.getEventCount()==6);event(1,true,9,63);event(3,false,21,60);CHECK(ons==offs);
    auto state=owned(new MemoryStream);
    CHECK(component->getState(state.get())==kResultOk);
    param(0,0,1);param(1,0,0);run();
    CHECK(state->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(component->setState(state.get())==kResultOk);
    CHECK(state->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(controller->setComponentState(state.get())==kResultOk);
    CHECK(controller->getParamNormalized(0)==0);
    push(true,4,60,500);run();CHECK(out.getEventCount()==3);event(1,true,4,63);
    assertOutput(true);
    CHECK(processor->setProcessing(false)==kResultOk);assertOutput(false);
    CHECK(processor->setProcessing(true)==kResultOk);assertOutput(false);run();
    CHECK(out.getEventCount()==3);event(0,false,0,60);CHECK(ons==offs);assertOutput(true);
    // The host may decline event insertion. Keep track of actually delivered
    // voices and retry note-offs across blocks, with no stuck or phantom notes.
    CHECK(processor->setProcessing(false)==kResultOk);assertOutput(false);
    CHECK(processor->setProcessing(true)==kResultOk);assertOutput(false);
    // First block in the new epoch: partial delivery must already be known.
    out.setMaxSize(1);
    push(true,4,60,501);run();
    CHECK(out.getEventCount()==1 && ons==offs+1);assertOutput(true);
    run();CHECK(out.getEventCount()==1 && ons==offs);assertOutput(true);
    out.setMaxSize(512);
    push(true,4,60,502);run();CHECK(out.getEventCount()==3);
    out.setMaxSize(1);
    push(false,7,60,502);run();CHECK(ons==offs+2);assertOutput(true);
    run();CHECK(ons==offs+1);assertOutput(true);
    run();CHECK(ons==offs);assertOutput(true);
    out.setMaxSize(512);
    // A temporarily absent event output is handled without new held notes.
    push(true,4,60,503);run();CHECK(ons==offs+3);
    d.outputEvents=nullptr;
    push(true,5,62,504);
    CHECK(processor->process(d)==kResultOk);
    in.clear();
    assertOutput(false);
    d.outputEvents=&out;run();CHECK(ons==offs);assertOutput(true);
    std::puts("PASS: delivered OUT snapshot equals host accepted event ledger; partial on/off, cleanup, null list and stop/restart");
    // SMART defaults: same-sample automation changes C major seventh to
    // C minor seventh while a different trigger is held.
    param(2,0,1);
    param(3,0,0);param(4,0,0);param(5,0,1./3);param(6,0,0.5);
    push(true,4,60,600);run();
    CHECK(out.getEventCount()==4);event(0,true,4,60);event(3,true,4,71);
    param(4,10,5./(static_cast<unsigned>(mpk225::ScaleMode::Count)-1));
    push(true,10,60,601,1);run();
    CHECK(out.getEventCount()==4);event(1,true,10,63);event(3,true,10,70);
    push(false,3,60,600);push(false,4,60,601,1);run();CHECK(ons==offs);
    // Verify the actual processor and controller both restore SMART parameters.
    auto smartState=owned(new MemoryStream);
    CHECK(component->getState(smartState.get())==kResultOk);
    param(2,0,0);param(4,0,0);run();
    CHECK(smartState->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(component->setState(smartState.get())==kResultOk);
    CHECK(smartState->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(controller->setComponentState(smartState.get())==kResultOk);
    CHECK(controller->getParamNormalized(2)==1.);
    push(true,6,60,602);run();CHECK(out.getEventCount()==4);event(1,true,6,63);
    push(false,9,60,602);run();CHECK(ons==offs);
    // Explicit legacy v1 little-endian state: magic, version, chord index.
    auto oldState=owned(new MemoryStream);
    unsigned char v1[]={0x41,0x49,0x45,0x4c,1,0,0,0,1,0,0,0};
    int32 written=0;
    CHECK(oldState->write(v1,12,&written)==kResultOk && written==12);
    CHECK(oldState->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(component->setState(oldState.get())==kResultOk);
    CHECK(oldState->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(controller->setComponentState(oldState.get())==kResultOk);
    CHECK(controller->getParamNormalized(2)==0.);
    push(true,7,60,603);run();CHECK(out.getEventCount()==3);event(1,true,7,63);
    push(false,8,60,603);run();CHECK(ons==offs);
    // Custom tonic-relative chord, sample offset, transposition.
    constexpr double maxChoice=12.*static_cast<unsigned>(mpk225::ChordType::Count);
    param(2,0,1);param(3,0,0);param(4,0,0);param(10,10,1./maxChoice);
    push(true,9,60,700);push(true,10,72,701);run();
    CHECK(out.getEventCount()==7);event(3,true,9,71);event(4,true,10,72);
    push(false,1,60,700);push(false,2,72,701);run();CHECK(ons==offs);
    param(3,0,2./11);push(true,9,62,702);run();
    CHECK(out.getEventCount()==3);event(0,true,9,62);event(1,true,9,66);
    push(false,1,62,702);run();CHECK(ons==offs);
    // Use a lead candidate offered only while LEAD TO II is active.
    mpk225::SmartChordMap map,probe;
    mpk225::SmartChordSettings settings{};settings.target=1;
    CHECK(map.setSettings(settings));
    unsigned key=0,code=0;mpk225::ChordCandidate chosen{};
    for(unsigned k=0;k<12&&!code;++k){
        mpk225::SmartChordMap::Selection sel{};
        CHECK(map.select(static_cast<uint8_t>(k),sel));
        for(size_t j=0;j<map.listSize();++j){
            const auto c=map.list()[j];
            if(c.kind!=mpk225::CandidateKind::Lead)continue;
            const auto offset=static_cast<uint8_t>((c.root+12u-c.bass)%12u);
            probe.resetAll();probe.setChoice(static_cast<uint8_t>(k),{true,c.type,offset});
            mpk225::SmartChordMap::Selection fallback{};
            if(probe.select(static_cast<uint8_t>(k),fallback)&&fallback.choiceMissing){
                key=k;code=1+12*static_cast<unsigned>(c.type)+offset;chosen=c;break;
            }
        }
    }
    CHECK(code);
    param(3,0,0);param(10,0,0);param(9,0,0.2);param(10+key,0,code/maxChoice);
    push(true,4,60+key,703);run();
    mpk225::VoicedChord previous{},expected{};
    CHECK(mpk225::VoicingPlanner::planStyled(chosen.root,chosen.type,chosen.bass,mpk225::VoicingStyle::Close,
            static_cast<uint8_t>(60+key),previous,static_cast<uint8_t>(48+key),static_cast<uint8_t>(88+key),expected));
    CHECK(out.getEventCount()==expected.count);
    for(unsigned i=0;i<expected.count;++i)event(i,true,4,expected.notes[i]);
    push(false,5,60+key,703);run();CHECK(ons==offs);
    auto custom=owned(new MemoryStream);
    CHECK(component->getState(custom.get())==kResultOk);
    param(9,0,0);push(true,5,60+key,704);run();
    mpk225::SmartChordMap::Selection fallback{};
    CHECK(probe.select(static_cast<uint8_t>(key),fallback)&&fallback.choiceMissing);
    mpk225::VoicedChord fallbackVoice{};
    CHECK(mpk225::VoicingPlanner::planStyled(fallback.chord.root,fallback.chord.type,fallback.chord.bass,mpk225::VoicingStyle::Close,
            static_cast<uint8_t>(60+key),previous,static_cast<uint8_t>(48+key),static_cast<uint8_t>(88+key),fallbackVoice));
    CHECK(out.getEventCount()==fallbackVoice.count);
    for(unsigned i=0;i<fallbackVoice.count;++i)event(i,true,5,fallbackVoice.notes[i]);
    push(false,6,60+key,704);run();CHECK(ons==offs);
    param(10+key,0,0);run();
    CHECK(custom->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(component->setState(custom.get())==kResultOk);
    CHECK(custom->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(controller->setComponentState(custom.get())==kResultOk);
    CHECK(std::abs(controller->getParamNormalized(9)-0.2)<1e-9);
    CHECK(std::abs(controller->getParamNormalized(10+key)-code/maxChoice)<1e-9);
    push(true,6,60+key,705);run();CHECK(out.getEventCount()==expected.count);
    for(unsigned i=0;i<expected.count;++i)event(i,true,6,expected.notes[i]);
    push(false,8,60+key,705);run();CHECK(ons==offs);
    // Truncated v3 state must fail without changing the current state.
    auto invalid=owned(new MemoryStream);
    unsigned char truncated[]={0x41,0x49,0x45,0x4c,3,0,0,0,0,0,0,0};
    CHECK(invalid->write(truncated,12,&written)==kResultOk);
    CHECK(invalid->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(component->setState(invalid.get())!=kResultOk);
    push(true,7,60+key,706);run();CHECK(out.getEventCount()==expected.count);
    push(false,8,60+key,706);run();CHECK(ons==offs);
    std::puts("PASS: host SMART custom choices, lead target, fallback, transposition and persistence");
    // A v4 project fixture with one PIN and a nine-item SKETCH. This is
    // deliberately encoded independently of the plugin's state writer.
    auto mem=owned(new MemoryStream);
    auto word=[&](uint32_t x){
        unsigned char v[4]={static_cast<unsigned char>(x),static_cast<unsigned char>(x>>8),
            static_cast<unsigned char>(x>>16),static_cast<unsigned char>(x>>24)};
        int32 n=0;CHECK(mem->write(v,4,&n)==kResultOk&&n==4);
    };
    auto item=[&](std::initializer_list<unsigned> notes){
        unsigned char v[38]{};
        v[0]=static_cast<unsigned char>(notes.size());unsigned i=0;
        for(unsigned n:notes){v[1+i]=static_cast<unsigned char>(n);v[7+i]=90;++i;}
        int32 w=0;CHECK(mem->write(v,38,&w)==kResultOk&&w==38);
    };
    word(0x4C454941);word(4);word((1u<<20)|(1u<<22));
    for(int i=0;i<12;++i)word(0);
    word(0);word(35);word(0);word(9);
    for(int i=0;i<128;++i){if(i==60)item({48,55,64});else item({});}
    item({60,64,67});item({64,67,71});item({40,52,59,64,68,76});
    for(int i=3;i<8;++i)item({unsigned(70+i)});
    item({36,43});
    auto restore=[&](MemoryStream* stream){
        CHECK(stream->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
        CHECK(component->setState(stream)==kResultOk);
        CHECK(stream->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
        CHECK(controller->setComponentState(stream)==kResultOk);
    };
    restore(mem.get());
    CHECK(std::abs(controller->getParamNormalized(23)-35./67)<1e-9);
    push(true,3,60,800);run();CHECK(out.getEventCount()==3);event(0,true,3,48);event(2,true,3,64);
    // Enter SKETCH with no input note at the same offset: old pin released.
    param(22,31,1);run();CHECK(out.getEventCount()==3);event(0,false,31,48);CHECK(ons==offs);
    push(false,1,60,800);push(true,2,61,801);push(true,3,59,802);push(true,4,73,803);run();
    CHECK(out.getEventCount()==0);
    push(false,1,61,801);push(false,2,59,802);push(false,3,73,803);
    push(true,5,60,804);push(true,8,62,805);run();CHECK(out.getEventCount()==4);
    event(0,true,5,60);event(3,true,8,71);
    // Same triggers on a new page must not change the old held notes.
    param(24,13,1./1249);push(false,20,60,804);run();CHECK(out.getEventCount()==1);event(0,false,20,60);
    push(true,1,60,806);push(true,2,64,807);push(false,9,62,805);run();
    CHECK(out.getEventCount()==5);event(0,true,1,36);event(1,true,1,43);
    push(false,3,60,806);push(false,4,64,807);run();CHECK(ons==offs);
    param(24,0,0);push(true,5,64,808);run();CHECK(out.getEventCount()==6);
    event(0,true,5,40);event(5,true,5,76);
    // Move trigger range while held, then release exact original pitches.
    param(23,4,36./67);push(false,9,64,808);run();CHECK(out.getEventCount()==6);CHECK(ons==offs);
    push(true,5,62,809);run();CHECK(out.getEventCount()==3);event(0,true,5,60);
    push(false,9,62,809);run();CHECK(ons==offs);
    // Save and restore memory, page and trigger range.
    auto stored=owned(new MemoryStream);CHECK(component->getState(stored.get())==kResultOk);
    restore(oldState.get());restore(stored.get());
    CHECK(controller->getParamNormalized(22)==1.);
    CHECK(std::abs(controller->getParamNormalized(23)-36./67)<1e-9);
    push(true,2,62,810);run();CHECK(out.getEventCount()==3);
    param(22,21,0);run();CHECK(out.getEventCount()==3);event(0,false,21,60);
    push(false,1,62,810);push(true,8,60,811);run();CHECK(out.getEventCount()==3);event(0,true,8,48);
    push(false,9,60,811);run();CHECK(ons==offs);
    // Malformed v4 memory must be rejected atomically.
    auto invalidMemory=owned(new MemoryStream(stored->getData(),stored->getSize()-1));
    CHECK(component->setState(invalidMemory.get())!=kResultOk);
    push(true,6,60,812);run();CHECK(out.getEventCount()==3);event(0,true,6,48);
    push(false,8,60,812);run();CHECK(ons==offs);
    std::puts("PASS: PIN, SKETCH exact pitches, overlap, six-note cells, page/range changes, mode release, v4 state and malformed-state rejection");
    // Restore v1: FREE minor triad, all new performance controls default.
    restore(oldState.get());
    param(1,0,0);param(25,0,1);param(28,0,1./20);
    push(true,40,60,900);run();CHECK(out.getEventCount()==1);event(0,true,40,60);
    run();CHECK(out.getEventCount()==2);event(0,true,8,64);event(1,true,104,67);
    push(false,3,60,900);run();CHECK(out.getEventCount()==3);CHECK(ons==offs);
    // Release before the delayed note is due; no orphan note-on.
    push(true,40,60,901);run();CHECK(out.getEventCount()==1);
    push(false,4,60,901);run();CHECK(out.getEventCount()==1);event(0,false,4,60);
    run();CHECK(out.getEventCount()==0&&ons==offs);
    // Down, one-step: each next attack cuts the previous unshared pitch.
    param(26,0,0.5);param(27,0,1);
    push(true,40,60,902);run();CHECK(out.getEventCount()==1);event(0,true,40,67);
    run();CHECK(out.getEventCount()==4);event(0,false,8,67);event(1,true,8,64);
    event(2,false,104,64);event(3,true,104,60);
    push(false,3,60,902);run();CHECK(out.getEventCount()==1);CHECK(ons==offs);
    // Tempo-synced 1/256 triplet at 240 BPM = 125 samples at 48 kHz.
    ProcessContext context{};context.state=ProcessContext::kTempoValid;context.tempo=240.;
    d.processContext=&context;param(26,0,0);param(27,0,0);param(29,0,1);param(30,0,1);
    push(true,10,60,903);run();CHECK(out.getEventCount()==1);
    run();CHECK(out.getEventCount()==1);event(0,true,7,64);
    run();CHECK(out.getEventCount()==1);event(0,true,4,67);
    push(false,4,60,903);run();CHECK(ons==offs);
    d.processContext=nullptr;
    // Humanization bounds and delayed cancellation. Use a lower attack velocity
    // in the standalone router regression; host fixture checks pitch and timing.
    param(25,0,0);param(31,0,1);
    push(true,127,60,904);run();CHECK(out.getEventCount()==1);
    push(false,0,60,904);run();CHECK(out.getEventCount()==1);CHECK(ons==offs);
    run();CHECK(out.getEventCount()==0);
    // LATCH retains a released chord, but the next chord releases it.
    param(31,0,0);param(32,0,1);
    push(true,4,60,905);push(false,5,60,905);run();CHECK(out.getEventCount()==3);
    push(true,9,62,906);push(false,10,62,906);run();CHECK(out.getEventCount()==6);
    event(0,false,9,60);event(3,true,9,62);
    param(32,17,0);run();CHECK(out.getEventCount()==3);event(0,false,17,62);CHECK(ons==offs);
    // Persist performance state through actual component/controller restore.
    param(25,0,1);param(28,0,1./20);param(29,0,0);param(26,0,0.5);run();
    auto perfState=owned(new MemoryStream);CHECK(component->getState(perfState.get())==kResultOk);
    restore(oldState.get());restore(perfState.get());
    CHECK(controller->getParamNormalized(25)==1.);
    CHECK(controller->getParamNormalized(26)==0.5);
    push(true,40,60,907);run();CHECK(out.getEventCount()==1);event(0,true,40,67);
    CHECK(processor->setProcessing(false)==kResultOk);
    CHECK(processor->setProcessing(true)==kResultOk);run();CHECK(out.getEventCount()==1);
    CHECK(ons==offs);run();CHECK(out.getEventCount()==0);
    std::puts("PASS: sample-accurate cross-block strum, ring/one-step, host tempo, cancellation, humanize, latch, v5 state, transport cleanup");
    restore(oldState.get());param(1,0,0);param(33,0,1);param(34,0,1./16);
    // Bass of ch 0 and a raw note of ch 1 share the same output pitch.
    push(true,4,60,1000,0);run();CHECK(out.getEventCount()==4);
    Event bass{};CHECK(out.getEvent(0,bass)==kResultOk);
    CHECK(bass.noteOn.channel==1&&bass.noteOn.pitch==48);
    param(33,0,0);push(true,3,48,1001,1);run();CHECK(out.getEventCount()==2);
    push(false,6,60,1000,0);run();CHECK(out.getEventCount()==3);CHECK(sounding[1][48]!=-1);
    push(false,7,48,1001,1);run();CHECK(out.getEventCount()==3&&ons==offs);
    // SAME channel, and channel changes stop both generated routes.
    param(33,0,1);param(34,0,1);push(true,4,60,1002);run();
    CHECK(out.getEventCount()==4);event(0,true,4,48);
    param(34,17,1./16);run();CHECK(out.getEventCount()==4&&ons==offs);
    // MIDI CC64 is delivered via IMidiMapping, not incoming raw MIDI.
    FUnknownPtr<IMidiMapping> mapping(controller);
    CHECK(mapping);ParamID pedal=0,mod=0,bend=0,pressure=0,panic=0;
    CHECK(mapping->getMidiControllerAssignment(0,0,64,pedal)==kResultTrue);
    CHECK(mapping->getMidiControllerAssignment(0,0,1,mod)==kResultTrue);
    CHECK(mapping->getMidiControllerAssignment(0,0,129,bend)==kResultTrue);
    CHECK(mapping->getMidiControllerAssignment(0,0,128,pressure)==kResultTrue);
    CHECK(mapping->getMidiControllerAssignment(0,0,123,panic)==kResultTrue);
    CHECK(pedal!=mod&&bend!=pressure);
    param(pedal,3,1);push(true,5,60,1003);push(false,9,60,1003);run();
    CHECK(out.getEventCount()==4);CHECK(ons==offs+4);
    param(pedal,22,0);run();CHECK(out.getEventCount()==4&&ons==offs);
    param(pedal,0,1);push(true,4,60,1004);push(false,7,60,1004);run();
    CHECK(ons==offs+4);
    param(panic,11,1);run();CHECK(ons==offs);
    // Expression events go through the actual host event list.
    // Host queue enumeration order is unspecified; output remains ordered by CC parameter ID.
    param(pressure,10,.5);param(bend,8,0);param(mod,5,1);run();
    CHECK(out.getEventCount()==3);
    Event cc{};CHECK(out.getEvent(0,cc)==kResultOk);
    CHECK(cc.type==Event::kLegacyMIDICCOutEvent&&cc.midiCCOut.controlNumber==1&&cc.midiCCOut.value==127&&cc.sampleOffset==5);
    CHECK(out.getEvent(1,cc)==kResultOk&&cc.midiCCOut.controlNumber==129&&cc.midiCCOut.value==0&&cc.midiCCOut.value2==0);
    CHECK(out.getEvent(2,cc)==kResultOk&&cc.midiCCOut.controlNumber==128&&cc.midiCCOut.value==64);
    CHECK(processor->setProcessing(false)==kResultOk);
    CHECK(processor->setProcessing(true)==kResultOk);run();CHECK(out.getEventCount()==3);
    CHECK(out.getEvent(1,cc)==kResultOk&&cc.midiCCOut.controlNumber==129&&cc.midiCCOut.value2==64);
    auto bassState=owned(new MemoryStream);CHECK(component->getState(bassState.get())==kResultOk);
    restore(oldState.get());restore(bassState.get());
    CHECK(controller->getParamNormalized(33)==1.);
    CHECK(std::abs(controller->getParamNormalized(34)-1./16)<1e-9);
    push(true,5,60,1005);run();CHECK(out.getEventCount()==4);
    CHECK(out.getEvent(0,bass)==kResultOk&&bass.noteOn.channel==1&&bass.noteOn.pitch==48);
    push(false,9,60,1005);run();CHECK(ons==offs);
    std::puts("PASS: independent bass shared ownership, sustain, controller mapping, expression output and v6 persistence");
    // Real SDK IConnectionPoint request/reply; host proxy observes payloads,
    // not internal processor or editor objects.

    auto feedback=[&]{
        auto m=owned(new HostMessage);m->setMessageID(feedbackRequest);
        CHECK(processorPoint->notify(m.get())==kResultOk);
    };
    auto requestMemory=[&](uint64_t known=0){
        auto m=owned(new HostMessage);m->setMessageID(memoryRequest);
        CHECK(m->getAttributes()->setInt(memoryRevisionField,static_cast<int64>(known))==kResultOk);
        CHECK(processorPoint->notify(m.get())==kResultOk);
    };
    auto editMemory=[&](const MemoryCommand& c,bool success=true){
        auto m=owned(new HostMessage);m->setMessageID(memoryEdit);
        CHECK(m->getAttributes()->setBinary(memoryCommandField,&c,sizeof(c))==kResultOk);
        CHECK((processorPoint->notify(m.get())==kResultOk)==success);
    };
    restore(oldState.get());requestMemory();CHECK(messageProbe.memory->size==0&&messageProbe.meta.revision);
    unsigned messages=messageProbe.memories;requestMemory(messageProbe.meta.revision);CHECK(messageProbe.memories==messages);
    unsigned framesBefore=messageProbe.frames;
    param(1,0,0);push(true,4,60,1100);run();CHECK(out.getEventCount()==3);
    CHECK(messageProbe.frames==framesBefore); // no audio-thread messaging
    feedback();CHECK(messageProbe.frame.last.valid()&&messageProbe.frame.last.key()==60&&messageProbe.frame.last.count()==3);
    CHECK(messageProbe.frame.last.note(0)==60&&messageProbe.frame.last.note(1)==64&&messageProbe.frame.last.note(2)==67);
    CHECK(messageProbe.frame.status&4096);CHECK(messageProbe.frame.status&1);
    const auto captured=messageProbe.frame.last;const auto sequence=messageProbe.frame.sequence;
    push(false,5,60,1100);run();feedback();CHECK(messageProbe.frame.status==0);
    push(true,2,60,1101);push(false,5,60,1101);run();feedback();
    CHECK(messageProbe.frame.sequence==sequence+1&&!messageProbe.frame.trail[1].count());
    MemoryCommand pin{messageProbe.meta.revision,uint64_t(MemAction::Pin),0,0,captured};
    editMemory(pin);CHECK(messageProbe.memory->pins[60].count==3&&messageProbe.meta.canUndoPin(60));
    editMemory(pin,false);
    // Changing the shape after pinning cannot change the captured pitches.
    param(1,0,1./72);push(true,4,60,1102);run();CHECK(out.getEventCount()==3);
    event(1,true,4,64);push(false,8,60,1102);run();feedback();
    CHECK(messageProbe.frame.last.mode()==2&&ons==offs);
    MemoryCommand store{messageProbe.meta.revision,uint64_t(MemAction::Store),0,0,messageProbe.frame.last};
    editMemory(store);CHECK(messageProbe.memory->size==1&&messageProbe.memory->sketch[0].notes[1]==64);
    editMemory({messageProbe.meta.revision,uint64_t(MemAction::UndoPin),60,0,{}});
    CHECK(!messageProbe.memory->pins[60].count&&!messageProbe.meta.canUndoPin(60));
    editMemory({messageProbe.meta.revision,uint64_t(MemAction::UndoSketch),0,0,{}});
    CHECK(messageProbe.memory->size==0&&messageProbe.meta.canRedoSketch());
    editMemory({messageProbe.meta.revision,uint64_t(MemAction::RedoSketch),0,0,{}});
    CHECK(messageProbe.memory->size==1&&messageProbe.meta.canUndoSketch());
    param(22,0,1);push(true,4,60,1103);run();CHECK(out.getEventCount()==3);event(1,true,4,64);
    feedback();CHECK(messageProbe.frame.last.mode()==3&&messageProbe.frame.last.note(1)==64);
    push(false,9,60,1103);run();CHECK(ons==offs);
    param(0,0,1);push(true,6,63,1104);run();CHECK(out.getEventCount()==1);event(0,true,6,63);
    feedback();CHECK(messageProbe.frame.last.mode()==4&&messageProbe.frame.last.count()==1);
    push(false,7,63,1104);run();CHECK(ons==offs);
    editMemory({messageProbe.meta.revision,uint64_t(MemAction::Store),0,0,messageProbe.frame.last});
    CHECK(messageProbe.memory->size==2&&messageProbe.memory->sketch[1].count==1&&messageProbe.memory->sketch[1].notes[0]==63);
    auto editedState=owned(new MemoryStream);CHECK(component->getState(editedState.get())==kResultOk);
    const auto oldRevision=messageProbe.meta.revision;restore(oldState.get());restore(editedState.get());requestMemory();
    CHECK(messageProbe.meta.revision>oldRevision&&messageProbe.memory->size==2&&!messageProbe.meta.canUndoSketch());
    feedback();CHECK(!messageProbe.frame.last.count()&&!messageProbe.frame.trail[0].count());
    editMemory({oldRevision,uint64_t(MemAction::ClearSketch),0,0,{}},false);
    std::puts("PASS: loaded-module non-RT feedback, exact PIN, SKETCH and OFF capture, memory edits, undo/redo, stale revisions and state persistence");
    // Actual processor transport, not the portable scheduler harness.
    auto transportCommand=[&](SequenceAction action,SequenceClock clock){
        auto m=owned(new HostMessage);m->setMessageID(sequenceTransportMessage);
        SequenceCommand cmd{uint64_t(action),1,uint64_t(clock),1000000};
        CHECK(m->getAttributes()->setBinary(sequenceCommandField,&cmd,sizeof(cmd))==kResultOk);
        CHECK(processorPoint->notify(m.get())==kResultOk);
    };
    param(0,0,0);run();CHECK(ons==offs);
    transportCommand(SequenceAction::PlaySequence,SequenceClock::Internal);
    run();CHECK(out.getEventCount()==3);event(0,true,0,60);event(1,true,0,64);event(2,true,0,67);
    const int beat=int(std::ceil(60.*setup.sampleRate/1000.));
    for(int base=128;base<=beat;base+=128){
        run();if(base+128<=beat)CHECK(out.getEventCount()==0);
        else {CHECK(out.getEventCount()==4);event(0,false,beat-base,60);event(3,true,beat-base,63);}
    }
    transportCommand(SequenceAction::Stop,SequenceClock::Internal);run();
    CHECK(out.getEventCount()==1);event(0,false,0,63);CHECK(ons==offs);
    ProcessContext seqContext{};seqContext.tempo=120.;seqContext.projectTimeMusic=4.;
    transportCommand(SequenceAction::PlaySequence,SequenceClock::Host);
    run();CHECK(out.getEventCount()==0); // no host context
    d.processContext=&seqContext;
    seqContext.state=ProcessContext::kPlaying|ProcessContext::kTempoValid;
    run();CHECK(out.getEventCount()==0); // missing PPQ
    seqContext.state|=ProcessContext::kProjectTimeMusicValid;
    run();CHECK(out.getEventCount()==3);event(0,true,0,60);
    seqContext.state&=~ProcessContext::kPlaying;
    run();CHECK(out.getEventCount()==3);event(0,false,0,60);CHECK(ons==offs);
    run();CHECK(out.getEventCount()==0);
    seqContext.state|=ProcessContext::kPlaying;seqContext.projectTimeMusic=4.5;
    run();CHECK(out.getEventCount()==0); // seek inside prior chord, no chase
    seqContext.projectTimeMusic=5.;
    run();CHECK(out.getEventCount()==1);event(0,true,0,63);
    transportCommand(SequenceAction::Stop,SequenceClock::Host);
    run();CHECK(out.getEventCount()==1);event(0,false,0,63);CHECK(ons==offs);
    d.processContext=nullptr;
    std::puts("PASS: actual native processor sequence INTERNAL and HOST clock, exact gate/retrigger, invalid PPQ wait, host stop/resume and seek without chase");
    // The editor is detached: the real module's host-assigned actions must
    // work headlessly and be serialized by an immediate project save.
    restore(oldState.get());
    param(1,0,0);push(true,4,60,1800);push(false,5,60,1800);run();
    const auto aid=[](PerformanceAction a){return ParamID(actionFirst+unsigned(a));};
    // The controller trigger is live while bypassed and only fires on a rising edge.
    const auto toggleId=aid(PerformanceAction::ChordToggle);
    param(toggleId,0,1);push(true,4,60,1880);push(false,5,60,1880);run();
    CHECK(out.getEventCount()==2);
    param(toggleId,0,1);push(true,4,60,1881);push(false,5,60,1881);run();
    CHECK(out.getEventCount()==2);
    param(toggleId,0,0);param(toggleId,1,1);push(true,4,60,1882);push(false,5,60,1882);run();
    CHECK(out.getEventCount()==6);
    restore(oldState.get());param(1,0,0);push(true,4,60,1800);push(false,5,60,1800);run();
    param(aid(PerformanceAction::Pin),6,1);run();
    auto actionSaved=owned(new MemoryStream);
    CHECK(component->getState(actionSaved.get())==kResultOk);
    requestMemory();CHECK(messageProbe.memory->pins[60].count==3);
    const auto revision=messageProbe.meta.revision;
    param(aid(PerformanceAction::Pin),3,1);run();
    requestMemory();CHECK(messageProbe.meta.revision==revision);
    param(aid(PerformanceAction::UndoPin),3,1);run();
    requestMemory();CHECK(!messageProbe.memory->pins[60].count);
    // Capture at the actual action offset, before the later D chord.
    push(true,4,60,1801);push(false,5,60,1801);
    param(aid(PerformanceAction::Store),6,1);
    push(true,9,62,1802);push(false,10,62,1802);run();
    requestMemory();CHECK(messageProbe.memory->size==1&&messageProbe.memory->sketch[0].notes[0]==60);
    param(aid(PerformanceAction::Store),3,1);run();requestMemory();CHECK(messageProbe.memory->size==1);
    param(aid(PerformanceAction::Store),3,0);param(aid(PerformanceAction::Store),4,1);run();
    requestMemory();CHECK(messageProbe.memory->size==2&&messageProbe.memory->sketch[1].notes[0]==62);
    param(aid(PerformanceAction::UndoSketch),3,1);run();
    requestMemory();CHECK(messageProbe.memory->size==1);
    param(aid(PerformanceAction::RedoSketch),3,1);run();
    requestMemory();CHECK(messageProbe.memory->size==2);
    push(true,4,65,1803);param(aid(PerformanceAction::Panic),8,1);run();
    CHECK(ons==offs);event(3,false,8,65);assertOutput(true);
    push(false,9,65,1803);run();CHECK(!out.getEventCount());
    restore(actionSaved.get());requestMemory();
    CHECK(messageProbe.memory->pins[60].count==3&&messageProbe.memory->size==0);
    // A trigger sent as a zero-sample parameter flush still performs the
    // non-audio memory edit; it must not need an output event list.
    restore(oldState.get());
    param(1,0,0);push(true,4,60,1804);push(false,5,60,1804);run();
    param(aid(PerformanceAction::Store),0,0);run();
    param(aid(PerformanceAction::Store),0,1);
    const auto samples=d.numSamples;auto* outputList=d.outputEvents;
    d.numSamples=0;d.outputEvents=nullptr;
    CHECK(processor->process(d)==kResultOk);changes.clearQueue();
    d.numSamples=samples;d.outputEvents=outputList;
    requestMemory();CHECK(messageProbe.memory->size==1&&messageProbe.memory->sketch[0].notes[0]==60);
    // Prove the worker itself commits headlessly, without saving or requesting
    // memory. A new minor chord at the pinned key must play the captured major.
    param(aid(PerformanceAction::Pin),0,0);run();
    param(aid(PerformanceAction::Pin),0,1);run();
    bool workerCommitted=false;
    for(int attempt=0;attempt<200&&!workerCommitted;++attempt){
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        param(1,0,1./72);push(true,4,60,1900+attempt);push(false,5,60,1900+attempt);run();
        Event e{};CHECK(out.getEventCount()==6&&out.getEvent(1,e)==kResultOk);
        workerCommitted=e.noteOn.pitch==64;
    }
    CHECK(workerCommitted&&ons==offs);
    // Unknown parameter IDs are ignored, not routed as arbitrary actions.
    param(999999,0,1);run();CHECK(!out.getEventCount());
    std::puts("PASS: headless automatable PIN/UNDO, STORE/UNDO/REDO, PANIC, edge detection, exact capture and immediate save/restore");
    std::puts("PASS: zero-sample trigger, independent headless worker commit and unknown parameter rejection");
    // Relative paging is clamped and held navigation uses actual stored
    // notes. Cursor changes are observable even without a memory revision.
    restore(editedState.get());param(0,0,0);param(22,0,0);run();
    requestMemory();CHECK(messageProbe.memory->size==2&&messageProbe.meta.cursor==0);
    const auto navRevision=messageProbe.meta.revision;
    auto navPoll=[&](unsigned previous){
        auto m=owned(new HostMessage);m->setMessageID(memoryRequest);
        CHECK(m->getAttributes()->setInt(memoryRevisionField,navRevision)==kResultOk);
        CHECK(m->getAttributes()->setInt(navigationCursorField,previous)==kResultOk);
        CHECK(processorPoint->notify(m.get())==kResultOk);
    };
    auto wrap=[&](int value,bool ok=true){
        auto m=owned(new HostMessage);m->setMessageID(navigationWrapMessage);
        CHECK(m->getAttributes()->setInt(navigationWrapField,value)==kResultOk);
        CHECK((processorPoint->notify(m.get())==kResultOk)==ok);
    };
    wrap(2,false);wrap(1);
    const auto nextId=aid(PerformanceAction::Next),prevId=aid(PerformanceAction::Previous);
    param(prevId,4,1);run();CHECK(out.getEventCount()==1);event(0,true,4,63);assertOutput(true);
    navPoll(0);CHECK(messageProbe.meta.revision==navRevision&&messageProbe.meta.cursor==2);
    const auto countBefore=messageProbe.memories;navPoll(2);CHECK(messageProbe.memories==countBefore);
    // Hold more than the GUI audition's two-second lease: no implicit release.
    for(int i=0;i<800;++i){run();CHECK(!out.getEventCount());}
    param(nextId,7,1);run();CHECK(out.getEventCount()==4);event(0,false,7,63);event(1,true,7,60);
    navPoll(2);CHECK(messageProbe.meta.cursor==1);
    param(prevId,8,0);run();CHECK(!out.getEventCount());assertOutput(true);
    param(nextId,9,0);run();CHECK(out.getEventCount()==3&&ons==offs);event(0,false,9,60);
    wrap(0);
    param(prevId,5,1);run();CHECK(out.getEventCount()==3);event(0,true,5,60);
    param(prevId,6,0);run();CHECK(ons==offs);
    // A flush release cannot emit immediately, but must drain on next block.
    param(nextId,4,1);run();CHECK(out.getEventCount()==1);event(0,true,4,63);
    param(nextId,0,0);d.numSamples=0;d.outputEvents=nullptr;
    CHECK(processor->process(d)==kResultOk);changes.clearQueue();d.numSamples=samples;d.outputEvents=outputList;
    run();CHECK(out.getEventCount()==1&&ons==offs);event(0,false,0,63);
    // Extend to a second page through the actual edit path.
    requestMemory();
    for(unsigned i=2;i<10;++i)
        editMemory({messageProbe.meta.revision,uint64_t(MemAction::Store),0,0,captured});
    CHECK(messageProbe.memory->size==10);
    ParameterChanges navOutput(1);d.outputParameterChanges=&navOutput;
    param(24,0,0);param(aid(PerformanceAction::PageRight),12,1);run();
    CHECK(navOutput.getParameterCount()==1);
    {auto* q=navOutput.getParameterData(0);int32 offset=0;ParamValue value=0;
        CHECK(q&&q->getParameterId()==24&&q->getPoint(0,offset,value)==kResultOk);
        CHECK(offset==12&&std::lround(value*(sketchPages-1))==1);}
    navOutput.clearQueue();
    param(aid(PerformanceAction::PageRight),5,0);param(aid(PerformanceAction::PageRight),8,1);run();
    CHECK(navOutput.getParameterCount()==0);
    param(aid(PerformanceAction::PageLeft),9,1);run();CHECK(navOutput.getParameterCount()==1);
    navOutput.clearQueue();d.outputParameterChanges=nullptr;
    // Stop/restart releases a held navigation audition without retriggering.
    param(prevId,5,1);run();CHECK(out.getEventCount()==3);
    CHECK(processor->setProcessing(false)==kResultOk);assertOutput(false);
    CHECK(processor->setProcessing(true)==kResultOk);run();CHECK(ons==offs);
    param(prevId,5,1);run();CHECK(!out.getEventCount());
    param(prevId,6,0);run();
    wrap(1);
    std::puts("PASS: held previous/next exact offsets, shared cursor, wrap/clamp, zero-sample release, page automation and stop/restart");
    // A no-change preset load still releases existing generated notes. The
    // actual message path, rather than mere model edits, must perform recovery.
    restore(oldState.get());param(1,0,0);push(true,4,60,1400);run();
    CHECK(out.getEventCount()==3);assertOutput(true);
    {
        PresetParameters noChange{};
        auto m=owned(new HostMessage);m->setMessageID(presetApplyMessage);
        CHECK(m->getAttributes()->setBinary(presetApplyField,&noChange,sizeof(noChange))==kResultOk);
        CHECK(processorPoint->notify(m.get())==kResultOk);assertOutput(false);
        run();CHECK(out.getEventCount()==3&&ons==offs);assertOutput(true);
        push(false,5,60,1400);run();CHECK(out.getEventCount()==0&&ons==offs);
    }
    // Preserve raw E across OFF->FREE and the subsequent preset recall,
    // including shared pitch references and a late generated key-up.
    param(0,0,1);push(true,4,64,1410);run();CHECK(out.getEventCount()==1);
    param(0,0,0);push(true,4,60,1411);run();CHECK(out.getEventCount()==2);assertOutput(true);
    {
        PresetParameters noChange{};
        auto m=owned(new HostMessage);m->setMessageID(presetApplyMessage);
        CHECK(m->getAttributes()->setBinary(presetApplyField,&noChange,sizeof(noChange))==kResultOk);
        CHECK(processorPoint->notify(m.get())==kResultOk);assertOutput(false);
        run();CHECK(out.getEventCount()==2);event(0,false,0,60);event(1,false,0,67);
        CHECK(ons==offs+1&&sounding[0][64]!=-1);assertOutput(true);
        push(false,6,60,1411);run();CHECK(out.getEventCount()==0);
        push(false,7,64,1410);run();CHECK(out.getEventCount()==1&&ons==offs);
    }
    std::puts("PASS: same-value preset release, shared raw-note ownership and late physical release");
    // A second real processor/controller pair must not share note delivery,
    // sketch memory, parameter state or USER preset library with the first.
    restore(editedState.get());
    {
        IPtr<IComponent> b;
        IPtr<IEditController> bc;
        for(const auto& c:factory.classInfos()){
            if(c.category()==kVstAudioEffectClass)b=factory.createInstance<IComponent>(c.ID());
            if(c.category()==kVstComponentControllerClass)bc=factory.createInstance<IEditController>(c.ID());
        }
        CHECK(b&&bc&&b.get()!=component.get()&&bc.get()!=controller.get());
        CHECK(b->initialize(host.get())==kResultOk&&bc->initialize(host.get())==kResultOk);
        FUnknownPtr<IAudioProcessor> bp(b);
        FUnknownPtr<IConnectionPoint> bpoint(b);
        CHECK(bp&&bpoint);
        MessageProbe probeB;CHECK(bpoint->connect(&probeB)==kResultOk);
        auto bytesOf=[](auto* object){
            auto stream=owned(new MemoryStream);CHECK(object->getState(stream.get())==kResultOk);
            const auto* p=reinterpret_cast<const uint8_t*>(stream->getData());
            return std::vector<uint8_t>(p,p+stream->getSize());
        };
        const auto componentA=bytesOf(component.get());
        const auto componentB=bytesOf(b.get());CHECK(componentA!=componentB);
        auto bm=owned(new HostMessage);bm->setMessageID(memoryRequest);
        CHECK(bm->getAttributes()->setInt(memoryRevisionField,0)==kResultOk);
        CHECK(bpoint->notify(bm.get())==kResultOk&&probeB.memory->size==0);
        requestMemory();CHECK(messageProbe.memory->size==2);
        CHECK(b->activateBus(kEvent,kInput,0,true)==kResultOk);
        CHECK(b->activateBus(kEvent,kOutput,0,true)==kResultOk);
        CHECK(b->activateBus(kAudio,kOutput,0,true)==kResultOk);
        CHECK(bp->setupProcessing(setup)==kResultOk&&b->setActive(true)==kResultOk&&bp->setProcessing(true)==kResultOk);
        EventList bin(32),bout(128);ParameterChanges bchanges(149+actionCount);
        ProcessData bd=d;bd.inputEvents=&bin;bd.outputEvents=&bout;bd.inputParameterChanges=&bchanges;
        uint64_t bid=0;
        auto checkB=[&](bool known,const std::initializer_list<unsigned>& pitches){
            auto m=owned(new HostMessage);m->setMessageID(outputRequest);
            OutputRequest req{2,++bid};
            CHECK(m->getAttributes()->setBinary(outputField,&req,sizeof(req))==kResultOk);
            CHECK(bpoint->notify(m.get())==kResultOk);
            leia::PitchSet expected{};for(unsigned n:pitches)expected.set(n);
            CHECK(probeB.output.correlation.session==2&&probeB.output.correlation.request==bid);
            CHECK(bool(probeB.output.snapshot.available)==known&&probeB.output.snapshot.pitches==expected);
        };
        auto bnote=[&](bool on,int pitch){
            Event e{};e.busIndex=0;e.sampleOffset=6;
            if(on){e.type=Event::kNoteOnEvent;e.noteOn.channel=0;e.noteOn.pitch=int16(pitch);e.noteOn.velocity=1.f;e.noteOn.noteId=1501;}
            else{e.type=Event::kNoteOffEvent;e.noteOff.channel=0;e.noteOff.pitch=int16(pitch);e.noteOff.noteId=1501;}
            CHECK(bin.addEvent(e)==kResultOk);bout.clear();
            CHECK(bp->process(bd)==kResultOk);bin.clear();
        };
        checkB(false,{});
        push(true,4,63,1401);run();CHECK(out.getEventCount()==1);assertOutput(true);
        bnote(true,60);CHECK(bout.getEventCount()==4);checkB(true,{60,64,67,71});assertOutput(true);
        push(false,5,63,1401);run();CHECK(ons==offs);assertOutput(true);checkB(true,{60,64,67,71});
        bnote(false,60);CHECK(bout.getEventCount()==4);checkB(true,{});
        // A component snapshot round-trips into a new, previously independent
        // instance, including its two stored sketch items and parameter state.
        auto copy=owned(new MemoryStream(const_cast<uint8_t*>(componentA.data()),componentA.size()));
        CHECK(b->setState(copy.get())==kResultOk);
        CHECK(copy->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk&&bc->setComponentState(copy.get())==kResultOk);
        CHECK(bytesOf(b.get())==componentA&&bc->getParamNormalized(0)==1.);
        CHECK(bpoint->notify(bm.get())==kResultOk&&probeB.memory->size==2);
        bnote(true,62);CHECK(bout.getEventCount()==1);checkB(true,{62});
        bnote(false,62);CHECK(bout.getEventCount()==1);checkB(true,{});
#ifdef LEIA_PIXEL_EDITOR
        const auto uiA=bytesOf(controller.get()),uiB=bytesOf(bc.get());
        auto custom=owned(new MemoryStream);
        IBStreamer w(custom.get(),kLittleEndian);
        auto txt=[&](const std::string& value){
            CHECK(w.writeInt32u(uint32(value.size())));
            CHECK(value.empty()||w.writeRaw(value.data(),uint32(value.size()))==int32(value.size()));
        };
        CHECK(w.writeInt32u(0x4c454955)&&w.writeInt32u(4)&&w.writeInt32u(1)&&w.writeInt32u(2)&&w.writeInt32u(0));
        txt("Audit User");txt("");txt("");CHECK(w.writeInt32u(1));
        txt("Audit User");txt(chordsgui::kBuiltinPresets[0].text);
        CHECK(w.writeInt32u(120)&&w.writeInt32u(4)&&w.writeInt32u(0)&&w.writeInt32u(0));
        const auto* raw=reinterpret_cast<const uint8_t*>(custom->getData());
        const std::vector<uint8_t> customBytes(raw,raw+custom->getSize());
        CHECK(custom->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk&&bc->setState(custom.get())==kResultOk);
        CHECK(bytesOf(bc.get())==customBytes&&bytesOf(controller.get())==uiA);
        auto truncated=customBytes;truncated.pop_back();
        auto malformed=owned(new MemoryStream(truncated.data(),truncated.size()));
        CHECK(bc->setState(malformed.get())!=kResultOk&&bytesOf(bc.get())==customBytes);
        auto back=owned(new MemoryStream(const_cast<uint8_t*>(uiB.data()),uiB.size()));
        CHECK(bc->setState(back.get())==kResultOk&&bytesOf(bc.get())==uiB);
#endif
        CHECK(bpoint->disconnect(&probeB)==kResultOk);
        CHECK(bp->setProcessing(false)==kResultOk&&b->setActive(false)==kResultOk);
        CHECK(bc->terminate()==kResultOk&&b->terminate()==kResultOk);
        CHECK(bytesOf(component.get())==componentA);
    }
    std::puts("PASS: two actual module instances, independent OUT and memory, fresh component restore and controller USER preset state roundtrip");
    // Connect the real controller via the host observer for native UI tests.
    messageProbe.forward=controllerPoint.get();CHECK(controllerPoint->connect(processorPoint.get())==kResultOk);
    // Enable the new voiced FREE path without changing any pre-v7 state.
    restore(oldState.get());
    param(35,0,1);param(36,0,1);param(7,0,6./6);
    push(true,5,61,1006);run();CHECK(out.getEventCount()>0);
    push(false,7,61,1006);run();CHECK(ons==offs);
    auto voicedState=owned(new MemoryStream);CHECK(component->getState(voicedState.get())==kResultOk);
    restore(oldState.get());CHECK(controller->getParamNormalized(35)==0.);
    restore(voicedState.get());CHECK(controller->getParamNormalized(35)==1.&&controller->getParamNormalized(36)==1.);
    ProcessContext transport{};
    transport.state=ProcessContext::kPlaying|ProcessContext::kTempoValid;transport.tempo=120;
    d.processContext=&transport;
    param(0,0,1);push(true,4,60,1201);run();CHECK(out.getEventCount()==1);
    transport.state=ProcessContext::kTempoValid;
    run();CHECK(out.getEventCount()==1);event(0,false,0,60);CHECK(ons==offs);
    d.processContext=nullptr;
    restore(voicedState.get());

    leia::plugin::PresetParameters batch{};
    batch.changed=(uint64_t(1)<<0)|(uint64_t(1)<<2);
    batch.values[0]=1;batch.values[2]=1;
    auto presetMessage=owned(new HostMessage);
    CHECK(presetMessage);
    presetMessage->setMessageID(leia::plugin::presetApplyMessage);
    CHECK(presetMessage->getAttributes()->setBinary(leia::plugin::presetApplyField,&batch,sizeof(batch))==kResultOk);
    CHECK(processorPoint->notify(presetMessage.get())==kResultOk);
    auto appliedPreset=owned(new MemoryStream);
    CHECK(component->getState(appliedPreset.get())==kResultOk);
    CHECK(appliedPreset->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk);
    CHECK(controller->setComponentState(appliedPreset.get())==kResultOk);
    CHECK(controller->getParamNormalized(0)==1.&&controller->getParamNormalized(2)==1.);
    restore(voicedState.get());
#ifdef LEIA_PIXEL_EDITOR
    // Native editor creation, dimensions, platform and attachment lifecycle.
    CHECK(controller->createView("invalid")==nullptr);
    auto view=owned(controller->createView(ViewType::kEditor));CHECK(view);
    ViewRect rect{};CHECK(view->getSize(&rect)==kResultOk);
    CHECK(rect.getWidth()==720&&rect.getHeight()==590);
    ViewRect oversized(0,0,1000,1000);
    CHECK(view->checkSizeConstraint(&oversized)==kResultOk);
    CHECK(oversized.getWidth()==chordsgui::zoomW(2)&&oversized.getHeight()==chordsgui::zoomH(2));
    CHECK(view->canResize()==kResultTrue);
    FUnknownPtr<IPlugViewContentScaleSupport> scaleSupport(view);
    CHECK(scaleSupport&&scaleSupport->setContentScaleFactor(1.25f)==kResultOk);
    CHECK(view->getSize(&rect)==kResultOk&&rect.getWidth()==chordsgui::zoomW(1)&&rect.getHeight()==chordsgui::zoomH(1));
    CHECK(scaleSupport->setContentScaleFactor(1.f)==kResultOk);
    CHECK(view->getSize(&rect)==kResultOk&&rect.getWidth()==chordsgui::zoomW(0)&&rect.getHeight()==chordsgui::zoomH(0));
    // All six exact host-requested sizes; invalid geometry must not change
    // either the current size or the persisted manual zoom.
    for(int z=0;z<chordsgui::kZoomCount;++z){
        ViewRect wanted(0,0,chordsgui::zoomW(z),chordsgui::zoomH(z));
        CHECK(view->onSize(&wanted)==kResultOk);
        CHECK(view->getSize(&rect)==kResultOk&&rect.getWidth()==wanted.getWidth()&&rect.getHeight()==wanted.getHeight());
        ViewRect wrong(0,0,wanted.getWidth()+1,wanted.getHeight());
        CHECK(view->onSize(&wrong)!=kResultOk);
        CHECK(view->getSize(&rect)==kResultOk&&rect.getWidth()==wanted.getWidth());
    }
    ViewRect resetSize(0,0,chordsgui::zoomW(0),chordsgui::zoomH(0));
    CHECK(view->onSize(&resetSize)==kResultOk);
    CHECK(view->isPlatformTypeSupported("invalid")!=kResultTrue);
#if defined(__APPLE__)
    CHECK(view->isPlatformTypeSupported(kPlatformTypeNSView)==kResultTrue);
#elif defined(__linux__)
    CHECK(view->isPlatformTypeSupported(kPlatformTypeX11EmbedWindowID)==kResultTrue);
#if !defined(LEIA_WAYLAND_EDITOR)
    CHECK(view->isPlatformTypeSupported(kPlatformTypeWaylandSurfaceID)!=kResultTrue);
    CHECK(view->attached(reinterpret_cast<void*>(1),kPlatformTypeWaylandSurfaceID)!=kResultOk);
#endif
    CHECK(view->isPlatformTypeSupported(nullptr)!=kResultTrue);
    CHECK(view->attached(nullptr,kPlatformTypeX11EmbedWindowID)!=kResultOk);
    CHECK(view->attached(reinterpret_cast<void*>(1),"invalid")!=kResultOk);
    std::puts("PASS: Linux editor rejects invalid attachment and unsupported platform");
#endif
    std::puts("PASS: all six exact editor zoom sizes, invalid geometry rejection and platform-type contract");
#if defined(_WIN32)
    CHECK(view->isPlatformTypeSupported(kPlatformTypeHWND)==kResultTrue);
    TestHandler handler;
    CHECK(controller->setComponentHandler(&handler)==kResultOk);
    HWND parent=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"Leia test",
        WS_POPUP,-10000,-10000,720,590,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    CHECK(parent!=nullptr);
    ShowWindow(parent,SW_SHOWNOACTIVATE);
    for(int i=0;i<2;++i){
        CHECK(view->attached(parent,kPlatformTypeHWND)==kResultOk); HWND child=GetWindow(parent,GW_CHILD);CHECK(child&&IsWindow(child));
        // The real original-layout OFF/SMART controls are at these model
        // rectangles. Send native mouse events, not calls to editor internals.
        chordsgui::useMetrics(0);
        const auto layout=chordsgui::layout(true);
        const auto r=layout.r[i?chordsgui::C_SMART:chordsgui::C_OFF];
        const LPARAM pos=MAKELPARAM(r.x+r.w/2,r.y+r.h/2);
        SendMessageW(child,WM_MOUSEMOVE,0,pos);
        const auto before=handler.edits;
        SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,pos);
        CHECK(handler.edits==before);
        SendMessageW(child,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(1,1));
        SendMessageW(child,WM_LBUTTONUP,0,MAKELPARAM(1,1));
        CHECK(handler.edits==before);
        SendMessageW(child,WM_MOUSEMOVE,0,pos);
        SendMessageW(child,WM_LBUTTONDOWN,MK_LBUTTON,pos);
        CHECK(handler.edits==before);
        SendMessageW(child,WM_LBUTTONUP,0,pos);
        MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        CHECK(handler.edits>0&&handler.begins==handler.ends);
        CHECK(controller->getParamNormalized(0)==(i?0.:1.));
        if(i){
            CHECK(controller->getParamNormalized(2)==1.);
            using namespace chordsgui;
            const auto scale=layout.r[C_SCALE];
            auto send=[&](UINT msg,WPARAM flags,int x,int y){SendMessageW(child,msg,flags,MAKELPARAM(x,y));};
            auto tap=[&](int x,int y){send(WM_LBUTTONDOWN,MK_LBUTTON,x,y);send(WM_LBUTTONUP,0,x,y);};
            int x=scale.x+scale.w/2,y=scale.y+scale.h/2;
            unsigned current=unsigned(std::lround(controller->getParamNormalized(4)*(static_cast<unsigned>(mpk225::ScaleMode::Count)-1)));
            auto reference=PopupMenu::dropDown(scaleMenuItems(),scaleMenuRow(current),scale,{0,0,kW,zoomH(0)});
            const auto nEdits=handler.edits;
            tap(x,y);CHECK(handler.edits==nEdits);
            const auto track=reference.p.track;CHECK(track.h>0);
            const auto th=scrollThumb(track,reference.p.listTotal,reference.p.listShown,reference.first);
            const int tx=th.x+th.w/2,ty=th.y+th.h-1;
            send(WM_LBUTTONDOWN,MK_LBUTTON,tx,ty);CHECK(reference.barPress(tx,ty));
            send(WM_MOUSEMOVE,MK_LBUTTON,tx-30,track.y+track.h+40);reference.barMove(tx-30,track.y+track.h+40);
            send(WM_LBUTTONUP,0,tx-30,track.y+track.h+40);reference.barRelease(tx-30,track.y+track.h+40);
            CHECK(handler.edits==nEdits);
            int candidate=-1;
            for(unsigned j=0;j<reference.p.info.size();++j){
                const int row=reference.p.info[j].cmd;
                if(row>=0&&reference.p.cells[j].enabled&&scaleMenuModeAt(row)>=0){
                    candidate=int(j);if(unsigned(scaleMenuModeAt(row))!=current)break;
                }
            }
            CHECK(candidate>=0);
            auto cell=reference.p.cells[candidate].r;
            unsigned expected=unsigned(scaleMenuModeAt(reference.p.info[candidate].cmd));
            send(WM_LBUTTONDOWN,MK_LBUTTON,cell.x+cell.w/2,cell.y+cell.h/2);CHECK(handler.edits==nEdits);
            send(WM_LBUTTONUP,0,cell.x+cell.w/2,cell.y+cell.h/2);
            CHECK(handler.edits==nEdits+1&&handler.last==4);
            CHECK(std::abs(controller->getParamNormalized(4)-double(expected)/(static_cast<unsigned>(mpk225::ScaleMode::Count)-1))<1e-9);
            tap(x,y);const auto editsAfterPick=handler.edits;
            tap(1,1);CHECK(handler.edits==editsAfterPick);
            // Click cancellation must never leak a release into the underlying UI.
            std::puts("PASS: native popup thumb drag, release-only selection, and outside dismissal");
            // Exercise the host's actual VST3 keyboard delivery path.
            tap(x,y);
            auto countBeforeKeys=handler.edits;
            CHECK(view->onKeyDown(0,KEY_HOME,0)==kResultTrue);
            CHECK(handler.edits==countBeforeKeys);
            CHECK(view->onKeyDown(0,KEY_SPACE,0)==kResultTrue);
            CHECK(handler.edits==countBeforeKeys+1&&handler.last==4);
            const auto firstMenu=PopupMenu::dropDown(scaleMenuItems(),0,scale,{0,0,kW,zoomH(0)});
            const int firstScale=scaleMenuModeAt(firstMenu.lit);
            CHECK(firstScale>=0);
            CHECK(std::abs(controller->getParamNormalized(4)-double(firstScale)/(static_cast<unsigned>(mpk225::ScaleMode::Count)-1))<1e-9);
            tap(x,y);countBeforeKeys=handler.edits;
            CHECK(view->onKeyDown(0,KEY_ESCAPE,0)==kResultTrue);
            CHECK(handler.edits==countBeforeKeys);
            // Held paging is driven by the platform timer, not simulated
            // by additional clicks. Wait with a live message pump; the
            // reference scrolls until its thumb reaches the same pointer.
            auto paging=PopupMenu::dropDown(scaleMenuItems(),scaleMenuRow(firstScale),scale,{0,0,kW,zoomH(0)});
            tap(x,y);
            const int px=paging.p.track.x+1,py=paging.p.track.y+paging.p.track.h-1;
            CHECK(paging.barPress(px,py));CHECK(paging.bar.paging());
            send(WM_LBUTTONDOWN,MK_LBUTTON,px,py);
            const int immediate=paging.first;
            for(int j=0;j<100;++j)paging.barRepeat();
            CHECK(paging.first>=immediate);
            const auto until=GetTickCount64()+1000;
            do{
                MSG message{};
                while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
                Sleep(5);
            }while(GetTickCount64()<until);
            send(WM_LBUTTONUP,0,px,py);paging.barRelease(px,py);
            CHECK(handler.edits==countBeforeKeys);
            int lastCell=-1;
            for(int j=int(paging.p.info.size())-1;j>=0;--j)
                if(paging.p.cells[j].enabled&&scaleMenuModeAt(paging.p.info[j].cmd)>=0){lastCell=j;break;}
            CHECK(lastCell>=0);
            const auto lastR=paging.p.cells[lastCell].r;
            const int expectedLast=scaleMenuModeAt(paging.p.info[lastCell].cmd);
            tap(lastR.x+lastR.w/2,lastR.y+lastR.h/2);
            CHECK(handler.edits==countBeforeKeys+1&&handler.last==4);
            CHECK(std::abs(controller->getParamNormalized(4)-double(expectedLast)/(static_cast<unsigned>(mpk225::ScaleMode::Count)-1))<1e-9);
            std::puts("PASS: native VST3 host keyboard selection/cancel and held-track paging timer");
            // Play a chord in the real processor; its timer-fed editor must
            // enable PIN LAST and ADD TO SKETCH. Use actual window gestures.
            param(0,0,0);param(22,0,0);param(2,0,0);param(35,0,0);param(1,0,0);
            push(true,4,60,1105);push(false,8,60,1105);run();
            const auto tickUntil=GetTickCount64()+250;
            do{MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(5);}while(GetTickCount64()<tickUntil);
            CHECK(messageProbe.frame.last.count()==3&&messageProbe.frame.last.key()==60);
            auto tapControl=[&](int id){auto r=layout.r[id];tap(r.x+r.w/2,r.y+r.h/2);};
            const unsigned beforePin=messageProbe.memory->pins[60].count;
            CHECK(beforePin==0);tapControl(C_KEEP);CHECK(messageProbe.memory->pins[60].count==3);
            tapControl(C_UNDO);CHECK(messageProbe.memory->pins[60].count==0);
            const auto beforeStore=messageProbe.memory->size;
            tapControl(C_STORE);CHECK(messageProbe.memory->size==beforeStore+1);
            tapControl(C_MEM_UNDO);CHECK(messageProbe.memory->size==beforeStore);
            tapControl(C_MEM_REDO);CHECK(messageProbe.memory->size==beforeStore+1);
            CHECK(view->onKeyDown(0,KEY_INSERT,0)==kResultTrue);CHECK(messageProbe.memory->size==beforeStore+2);
            CHECK(view->onKeyDown('z',0,kCommandKey)==kResultTrue);CHECK(messageProbe.memory->size==beforeStore+1);
            CHECK(view->onKeyDown('y',0,kCommandKey)==kResultTrue);CHECK(messageProbe.memory->size==beforeStore+2);
            CHECK(view->onKeyDown(0,KEY_RETURN,kCommandKey)==kResultTrue);CHECK(messageProbe.memory->size==beforeStore+3);
            std::puts("PASS: real native PIN, UNDO PIN, ADD TO SKETCH, undo/redo and memory shortcuts via controller-processor connection");
            const auto sketchCell=layout.r[C_MEM0];
            const auto firstSketch=messageProbe.memory->sketch[0];
            const int cx=sketchCell.x+sketchCell.w/2,cy=sketchCell.y+sketchCell.h/2;
            send(WM_LBUTTONDOWN,MK_LBUTTON,cx,cy);
            run();CHECK(out.getEventCount()==firstSketch.count);
            for(unsigned n=0;n<firstSketch.count;++n)event(n,true,0,firstSketch.notes[n]);
            send(WM_LBUTTONUP,0,cx,cy);
            run();CHECK(out.getEventCount()==firstSketch.count&&ons==offs);
            CHECK(view->onKeyDown('1',0,0)==kResultTrue);
            run();CHECK(out.getEventCount()==firstSketch.count);
            CHECK(view->onFocus(false)==kResultOk);
            run();CHECK(out.getEventCount()==firstSketch.count&&ons==offs);
            std::puts("PASS: actual native held sketch input and release on pointer-up or host focus loss");
            auto pumpEditor=[]{
                const auto until=GetTickCount64()+200;
                do{MSG m{};while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}Sleep(5);}while(GetTickCount64()<until);
            };
            // The GUI just auditioned the first cell. The processor cursor
            // must be the same one used by learned host NEXT/PREVIOUS.
            requestMemory();CHECK(messageProbe.meta.cursor==1&&messageProbe.memory->size>=3);
            param(nextId,4,1);run();CHECK(out.getEventCount()==messageProbe.memory->sketch[1].count);
            param(nextId,8,0);run();CHECK(ons==offs);pumpEditor();
            requestMemory();CHECK(messageProbe.meta.cursor==2);
            const auto previous=layout.r[C_MEM_PREV];
            send(WM_LBUTTONDOWN,MK_LBUTTON,previous.x+previous.w/2,previous.y+previous.h/2);
            run();CHECK(out.getEventCount()==firstSketch.count);
            send(WM_LBUTTONUP,0,previous.x+previous.w/2,previous.y+previous.h/2);
            run();CHECK(ons==offs);requestMemory();CHECK(messageProbe.meta.cursor==1);
            while(messageProbe.memory->size<10)
                editMemory({messageProbe.meta.revision,uint64_t(MemAction::Store),0,0,captured});
            param(24,0,0);param(aid(PerformanceAction::PageRight),0,0);run();
            param(aid(PerformanceAction::PageRight),8,1);run();pumpEditor();
            CHECK(std::lround(controller->getParamNormalized(24)*(sketchPages-1))==1);
            param(aid(PerformanceAction::PageLeft),0,0);run();
            param(aid(PerformanceAction::PageLeft),8,1);run();pumpEditor();
            CHECK(std::lround(controller->getParamNormalized(24)*(sketchPages-1))==0);
            // Restored controller preferences synchronize to the processor
            // without requiring the title menu or another editor gesture.
            auto wrapState=owned(new MemoryStream);
            CHECK(controller->getState(wrapState.get())==kResultOk);
            auto* wrapBytes=reinterpret_cast<uint8_t*>(wrapState->getData());
            CHECK(wrapState->getSize()>20&&wrapBytes[16]==1);
            wrapBytes[16]=0;
            CHECK(wrapState->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk&&controller->setState(wrapState.get())==kResultOk);
            send(WM_LBUTTONDOWN,MK_LBUTTON,cx,cy);run();
            send(WM_LBUTTONUP,0,cx,cy);run();CHECK(ons==offs);
            param(prevId,5,1);run();requestMemory();CHECK(messageProbe.meta.cursor==1);
            param(prevId,6,0);run();CHECK(ons==offs);
            wrapBytes[16]=1;
            CHECK(wrapState->seek(0,IBStream::kIBSeekSet,nullptr)==kResultOk&&controller->setState(wrapState.get())==kResultOk);
            param(prevId,5,1);run();requestMemory();CHECK(messageProbe.meta.cursor==messageProbe.memory->size);
            param(prevId,6,0);run();CHECK(ons==offs);pumpEditor();
            std::puts("PASS: native GUI and host navigation share cursor, page updates and restored wrap preference");
            const auto panicButton=layout.r[C_PANIC];
            for(int pass=0;pass<2;++pass){
                push(true,4,60,1300+pass);run();CHECK(ons>offs);
                tap(panicButton.x+panicButton.w/2,panicButton.y+panicButton.h/2);
                run();CHECK(ons==offs);
                push(false,5,60,1300+pass);run();CHECK(ons==offs);
            }
            std::puts("PASS: native PANIC repeated presses release real output notes");
            // Native page navigation and editing: all actions are actual
            // HWND mouse messages; only the document inspection uses IPC.
            auto inspectSequence=[&]{
                auto m=owned(new HostMessage);m->setMessageID(sequenceRequest);
                CHECK(m->getAttributes()->setInt(sequenceRevisionField,0)==kResultOk);
                CHECK(processorPoint->notify(m.get())==kResultOk);
                CHECK(messageProbe.sequenceRevision>0);
            };
            auto pageTap=[&](int col,int row,int cols=1){
                tap(gM.margin+col*gM.colPitch+(cols*gM.colPitch-gM.gap)/2,gM.row0+row*gM.pitch+gM.ctlH/2);
                pumpEditor();
            };
            inspectSequence();const auto priorId=messageProbe.sequenceDoc.state().edit;
            const auto priorCount=messageProbe.sequenceDoc.state().find(priorId)->steps.size();
            tap(gM.margin+4*gM.colPitch+gM.colW/2,gM.titleBtnY+gM.ctlH/2);pumpEditor();
            RedrawWindow(child,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            pageTap(6,1,2);inspectSequence();
            const auto seqId=messageProbe.sequenceDoc.state().edit;
            CHECK(seqId!=priorId&&messageProbe.sequenceDoc.state().find(seqId)->steps.empty());
            CHECK(messageProbe.sequenceDoc.state().find(priorId)->steps.size()==priorCount);
            pageTap(0,0,2); // MAIN
            param(0,0,0);param(22,0,0);param(2,0,0);param(35,0,0);param(1,0,0);
            push(true,4,60,2301);push(false,8,60,2301);run();pumpEditor();
            tapControl(C_STORE);pumpEditor();inspectSequence();
            CHECK(messageProbe.sequenceDoc.state().find(seqId)->steps.size()==1);
            CHECK(messageProbe.memory->size==1);
            tap(gM.margin+4*gM.colPitch+gM.colW/2,gM.titleBtnY+gM.ctlH/2);pumpEditor();
            RedrawWindow(child,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            pageTap(9,19,3);inspectSequence();CHECK(messageProbe.sequenceDoc.state().find(seqId)->steps.size()==2);
            CHECK(!messageProbe.sequenceDoc.state().find(seqId)->steps[0].chord.count);
            const int chordY=gM.row0+9*gM.pitch+gM.ctlH/2;
            int rx=gM.margin+gM.colPitch+gM.colW/2;
            send(WM_LBUTTONDOWN,MK_LBUTTON,rx,chordY);send(WM_MOUSEMOVE,MK_LBUTTON,rx+gM.colPitch,chordY);
            send(WM_LBUTTONUP,0,rx+gM.colPitch,chordY);pumpEditor();inspectSequence();
            CHECK(messageProbe.sequenceDoc.state().find(seqId)->steps[0].chord.count==3);
            CHECK(!messageProbe.sequenceDoc.state().find(seqId)->steps[1].chord.count);
            pageTap(4,0,2); // ARRANGE
            const int poolX=gM.margin+2*gM.colPitch+gM.colW/2,poolY=gM.row0+4*gM.pitch+gM.ctlH/2;
            const int blockX=gM.margin+gM.colW/2,blockY=gM.row0+11*gM.pitch+gM.ctlH/2;
            send(WM_LBUTTONDOWN,MK_LBUTTON,poolX,poolY);send(WM_MOUSEMOVE,MK_LBUTTON,blockX,blockY);
            send(WM_LBUTTONUP,0,blockX,blockY);pumpEditor();inspectSequence();
            CHECK(messageProbe.sequenceDoc.state().arrangement.size()==1&&messageProbe.sequenceDoc.state().arrangement[0].sequence==seqId);
            if(messageProbe.sequenceStatus.clock){pageTap(0,22,2);run();pumpEditor();}
 pageTap(6,0,2);run();CHECK(out.getEventCount()==3);
            tap(gM.margin+10*gM.colPitch+gM.colW/2,gM.titleBtnY+gM.ctlH/2);pumpEditor();
            HWND detached=FindWindowW(L"Leia.Sequencer.V4",L"Leia / Sequencer");DWORD pid=0;
            CHECK(detached&&GetWindowThreadProcessId(detached,&pid)&&pid==GetCurrentProcessId());
            HWND seqChild=GetWindow(detached,GW_CHILD);CHECK(seqChild&&IsWindow(seqChild));
            run();CHECK(out.getEventCount()==0&&ons>offs); // pop-out did not stop transport
            RedrawWindow(seqChild,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            const auto dock=MAKELPARAM(gM.margin+10*gM.colPitch+gM.colW/2,gM.titleBtnY+gM.ctlH/2);
            SendMessageW(seqChild,WM_LBUTTONDOWN,MK_LBUTTON,dock);SendMessageW(seqChild,WM_LBUTTONUP,0,dock);pumpEditor();
            CHECK(!IsWindow(detached));run();CHECK(out.getEventCount()==0&&ons>offs);
            pageTap(8,0,2);run();CHECK(out.getEventCount()==3&&ons==offs);
            pageTap(0,0,2);inspectSequence();
            CHECK(messageProbe.sequenceDoc.state().find(priorId)->steps.size()==priorCount);
            const auto exact=messageProbe.sequenceDoc.state().find(seqId)->steps[0].chord.memory();
            tap(gM.margin+4*gM.colPitch+gM.colW/2,gM.titleBtnY+gM.ctlH/2);pumpEditor();
            RedrawWindow(child,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            tap(gM.margin+10*gM.colPitch+gM.colW/2,gM.titleBtnY+gM.ctlH/2);pumpEditor();
            HWND copyWindow=FindWindowW(L"Leia.Sequencer.V4",L"Leia / Sequencer");CHECK(copyWindow&&IsWindow(copyWindow));
            HWND copyChild=GetWindow(copyWindow,GW_CHILD);CHECK(copyChild&&IsWindow(copyChild));
            RedrawWindow(copyChild,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            POINT destination{gM.margin+2*gM.colPitch+gM.colW/2,chordY};
            ClientToScreen(copyWindow,&destination);ScreenToClient(parent,&destination);
            const auto source=layout.r[C_MEM0];
            send(WM_LBUTTONDOWN,MK_LBUTTON,source.x+source.w/2,source.y+source.h/2);
            send(WM_MOUSEMOVE,MK_LBUTTON,destination.x,destination.y);
            send(WM_LBUTTONUP,0,destination.x,destination.y);pumpEditor();inspectSequence();run();
            const auto* copied=messageProbe.sequenceDoc.state().find(seqId);
            POINT debugPoint=destination;ClientToScreen(parent,&debugPoint);auto wh=WindowFromPoint(debugPoint);std::fprintf(stderr,"COPY DEBUG count=%zu first=%u second=%u exact=%d hit=%p detached=%p child=%p dest=%ld,%ld\n",copied->steps.size(),unsigned(copied->steps.empty()?0:copied->steps[0].chord.count),unsigned(copied->steps.size()<2?0:copied->steps[1].chord.count),int(copied->steps.size()>1&&copied->steps[1].chord.memory()==exact),wh,copyWindow,copyChild,destination.x,destination.y);
            CHECK(copied->steps.size()==2&&copied->steps[0].chord.memory()==exact&&copied->steps[1].chord.memory()==exact);
            SendMessageW(copyWindow,WM_CLOSE,0,0);pumpEditor();CHECK(!IsWindow(copyWindow));
            CHECK(messageProbe.sequenceDoc.state().find(priorId)->steps.size()==priorCount);
            std::puts("PASS: native MAIN drag copies exact chord into detached timed rest without deleting source");
            RedrawWindow(child,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            const auto header=layout.r[C_SKETCH];auto targetPick=[&](WPARAM navKey){
                tap(header.x+gM.colW/2,header.y+header.h/2);
                SendMessageW(child,WM_KEYDOWN,navKey,1);SendMessageW(child,WM_KEYUP,navKey,1);
                SendMessageW(child,WM_KEYDOWN,VK_RETURN,1);SendMessageW(child,WM_KEYUP,VK_RETURN,1);
                pumpEditor();inspectSequence();
            };
            targetPick(VK_HOME);CHECK(messageProbe.sequenceDoc.state().edit==priorId);
            targetPick(VK_END);CHECK(messageProbe.sequenceDoc.state().edit==seqId);
            std::puts("PASS: MAIN capture target selector changes target without altering authored chords");
            std::puts("PASS: HWND MAIN to SEQ, new target capture, explicit rest, drag reorder, linked ARRANGE, pop-out/dock without stopping, explicit STOP");
        }
        CHECK(view->removed()==kResultOk); CHECK(GetWindow(parent,GW_CHILD)==nullptr);
    }
    DestroyWindow(parent);
    CHECK(controller->setComponentHandler(nullptr)==kResultOk);
    std::printf("PASS: actual native VST3 HWND attach/remove twice, real mouse edits (%u), host begin/end gestures\n",handler.edits);
#else
    std::puts("PASS: editor creation and native size contract (attachment requires a graphical host)");
#endif
#endif
    CHECK(controllerPoint->disconnect(processorPoint.get())==kResultOk);
    messageProbe.forward=nullptr;CHECK(processorPoint->disconnect(&messageProbe)==kResultOk);
    CHECK(processor->setProcessing(false)==kResultOk);
    CHECK(component->setActive(false)==kResultOk);
    CHECK(controller->terminate()==kResultOk);
    CHECK(component->terminate()==kResultOk);
    std::printf("PASS: actual VST3 module loaded, note offsets, overlapping pitches/IDs, automation, state restore, transport stop; %u balanced notes\n",ons);
}
