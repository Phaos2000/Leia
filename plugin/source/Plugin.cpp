#include "NoteRouter.h"
#include "ConfigBank.h"
#include "Feedback.h"
#include "OutputFeedback.h"
#include "MemoryEdits.h"
#include "SequencePluginModel.h"
#include "SequencePluginTransport.h"
#include "SequenceEditorClient.h"
#include "PerformanceActions.h"
#include <thread>
#include <chrono>
#include "Audition.h"
#include "EditorState.h"
#include "pluginterfaces/vst/ivstmessage.h"
#include <cstring>
#ifdef LEIA_PIXEL_EDITOR
#include "PixelEditor.h"
#endif
#include <cstdio>
#include "SmartChordDisplay.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "base/source/fstreamer.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#if defined(_MSC_VER)
#include <intrin.h>
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;
namespace leia::plugin {
static const FUID processorId(0xA853C291,0x31C942CD,0x9F24DC9D,0x040525A1);
static const FUID controllerId(0x3C1CFA92,0x34A343C7,0xBD72D5B9,0xDC2F1492);
constexpr ParamID bypassId=0, chordId=1, modeId=2, tonicId=3, scaleId=4,
                  colourId=5, rangeId=6, styleId=7, layoutId=8, leadId=9, choiceFirst=10;
constexpr unsigned packedCount=10, sketchModeId=22, sketchStartId=23, sketchPageId=24, perfFirst=25, freeVoicedId=35, snapId=36, paramCount=37;
constexpr unsigned ccFirst=1000, ccCount=7, ccCursorEnd=paramCount+16*ccCount, cursorCount=ccCursorEnd+actionCount;
constexpr int ccNumbers[]={64,1,129,128,120,121,123};
static unsigned cursorIndex(ParamID id){
    if(id<paramCount)return id;
    if(id>=ccFirst&&id<ccFirst+16*ccCount)return paramCount+id-ccFirst;
    if(id>=actionFirst&&id<actionFirst+actionCount)return ccCursorEnd+id-actionFirst;
    return cursorCount;
}
constexpr uint32 chordMax=static_cast<uint32>(mpk225::ChordType::Count)-1;
constexpr uint32 bypassBit=0x100;
constexpr uint32 magic=0x4C454941;
constexpr uint32 smartBit=1u<<9;
constexpr uint32 defaultConfig=(1u<<20)|(1u<<22); // Legacy projects use fixed FREE.
constexpr uint32 newConfig=defaultConfig|smartBit;
constexpr uint32 newPerformance=MusicalState{}.performance|(1u<<23);
struct Field{unsigned shift,bits,max;};
constexpr Field fields[packedCount]={
    {8,1,1},{0,7,chordMax},{9,1,1},{10,4,11},
    {14,6,static_cast<unsigned>(mpk225::ScaleMode::Count)-1},
    {20,2,3},{22,2,2},{24,3,static_cast<unsigned>(mpk225::VoicingStyle::Count)-1},{27,1,1},{28,4,mpk225::kMaxLeadTarget}
};
constexpr Field perfFields[]={ {0,1,1},{1,2,2},{3,1,1},{4,5,20},{9,1,1},{10,5,26},{15,1,1},{16,1,1},{17,1,1},{18,5,16},{23,1,1},{24,1,1} };
constexpr uint32 fieldMask(Field f){return ((1u<<f.bits)-1u)<<f.shift;}
constexpr unsigned fieldValue(uint32 config,unsigned id){return (config&fieldMask(fields[id]))>>fields[id].shift;}
static uint32 writeField(uint32 config,unsigned id,unsigned value){
    auto f=fields[id];return (config&~fieldMask(f))|(value<<f.shift);
}
static bool validConfig(uint32 config){
    uint32 allowed=0;
    for(unsigned i=0;i<packedCount;++i){
        if(fieldValue(config,i)>fields[i].max)return false;
        allowed|=fieldMask(fields[i]);
    }
    return (config&~allowed)==0;
}
static unsigned perfValue(uint32 p,unsigned i){auto f=perfFields[i];return (p&fieldMask(f))>>f.shift;}
static bool validPerformance(uint32 p){
    if(p&~0x1ffffffu)return false;
    for(unsigned i=0;i<12;++i)if(perfValue(p,i)>perfFields[i].max)return false;
    return true;
}
static Performance performance(uint32 p){
    Performance v{};v.strum=perfValue(p,0)!=0;v.direction=perfValue(p,1);
    v.oneStep=perfValue(p,2)!=0;v.rate=perfValue(p,3);v.sync=perfValue(p,4)!=0;
    v.noteValue=perfValue(p,5);v.humanize=perfValue(p,6)!=0;v.latch=perfValue(p,7)!=0;v.bass=perfValue(p,8)!=0;v.bassChannel=perfValue(p,9);return v;
}
static unsigned paramMax(unsigned id){
    if(id>=perfFirst)return perfFields[id-perfFirst].max;
    if(id<packedCount)return fields[id].max;
    if(id<sketchModeId)return choiceMax;
    return id==sketchModeId?1:id==sketchStartId?sketchStartCount()-1:sketchPages-1;
}
static unsigned paramValue(const MusicalState& s,unsigned id){
    if(id>=perfFirst)return perfValue(s.performance,id-perfFirst);
    if(id<packedCount)return fieldValue(s.config,id);
    if(id<sketchModeId)return s.choices[id-choiceFirst];
    return id==sketchModeId?s.sketchMode:id==sketchStartId?s.start:s.page;
}
static void setParameter(MusicalState& state,unsigned id,unsigned value){
    if(id<packedCount)state.config=writeField(state.config,id,value);
    else if(id<sketchModeId)state.choices[id-choiceFirst]=static_cast<uint16_t>(value);
    else if(id==sketchModeId)state.sketchMode=value;
    else if(id==sketchStartId)state.start=value;
    else if(id==sketchPageId)state.page=value;
    else {
        const auto f=perfFields[id-perfFirst];
        state.performance=(state.performance&~fieldMask(f))|(value<<f.shift);
    }
}
static SmartConfig smartConfig(const MusicalState& state){
    const uint32 c=state.config;
    SmartConfig s{};
    s.smart=fieldValue(c,modeId)!=0;
    s.settings.tonic=static_cast<uint8_t>(fieldValue(c,tonicId));
    s.settings.scale=static_cast<mpk225::ScaleMode>(fieldValue(c,scaleId));
    s.settings.colour=static_cast<mpk225::ChordColour>(fieldValue(c,colourId));
    s.settings.range=static_cast<mpk225::ChordRange>(fieldValue(c,rangeId));
    s.style=static_cast<mpk225::VoicingStyle>(fieldValue(c,styleId));
    s.layout=static_cast<mpk225::KeyLayout>(fieldValue(c,layoutId));
    const unsigned lead=fieldValue(c,leadId);
    s.settings.target=lead?static_cast<uint8_t>(lead-1):mpk225::kNoLeadTarget;
    s.choices=state.choices;
    return s;
}
static bool readItem(IBStreamer& s,StoredNotes& item){
    return s.readRaw(&item.count,1)==1 &&
           s.readRaw(item.notes.data(),6)==6 && s.readRaw(item.velocity.data(),6)==6 &&
           s.readRaw(item.name.data(),25)==25;
}
static bool writeItem(IBStreamer& s,const StoredNotes& item){
    return s.writeRaw(&item.count,1)==1 &&
           s.writeRaw(item.notes.data(),6)==6 && s.writeRaw(item.velocity.data(),6)==6 &&
           s.writeRaw(item.name.data(),25)==25;
}
static bool readState(IBStream* stream,MusicalState& state,MusicalMemory& memory,seq::Document* sequence=nullptr){
    if(!stream)return false;
    IBStreamer s(stream,kLittleEndian);
    uint32 m=0,v=0,c=0;
    if(!s.readInt32u(m)||!s.readInt32u(v)||!s.readInt32u(c))return false;
    if(m!=magic)return false;
    if(v==1){
        if((c&~(bypassBit|0xffu))||(c&0xffu)>chordMax)return false;
        c|=defaultConfig;
    }else if(v==2){
        if(c&0xf0000000u)return false;
    }else if(v!=3&&v!=4&&v!=5&&v!=6&&v!=7&&v!=8)return false;
    if(!validConfig(c))return false;
    MusicalState next{};
    next.config=c;
    if(v>=3){
        for(auto& choice:next.choices){
            uint32 x=0;if(!s.readInt32u(x)||x>choiceMax)return false;
            choice=static_cast<uint16_t>(x);
        }
    }
    if(v>=4){
        uint32 mode=0,start=0,page=0,size=0;
        if(!s.readInt32u(mode)||!s.readInt32u(start)||!s.readInt32u(page)||!s.readInt32u(size)||
           mode>1||start>=sketchStartCount()||page>=sketchPages||size>sketchCapacity)return false;
        next.sketchMode=mode;next.start=start;next.page=page;memory.resizeSketch(size);
        for(auto& pin:memory.pins)if(!readItem(s,pin))return false;
        for(unsigned i=0;i<size;++i)if(!readItem(s,memory.sketch[i]))return false;
        if(!memory.valid())return false;
        if(v<8)for(const auto& item:memory.sketch)if(!item.valid(6,false))return false;
    }
    if(v>=5){
        if(!s.readInt32u(next.performance))return false;
        if(v==5){
            if(next.performance&~0x1ffffu)return false;
            next.performance|=16u<<18;
        }
        if(v==6&&(next.performance&~0x7fffffu))return false;
        if(!validPerformance(next.performance))return false;
    }
    if(v==8){
        uint32 length=0;if(!s.readInt32u(length)||!length||length>INT32_MAX)return false;
        std::vector<uint8_t> bytes;std::array<uint8_t,65536> chunk{};
        for(uint32 left=length;left;){auto n=std::min<uint32>(left,uint32(chunk.size()));
            if(s.readRaw(chunk.data(),n)!=int32(n))return false;
            bytes.insert(bytes.end(),chunk.begin(),chunk.begin()+n);left-=n;}
        seq::Document decoded;
        if(!seq::decode(decoded,bytes.data(),bytes.size())||!sameProjection(decoded,memory))return false;
        if(sequence&&!sequence->restore(decoded.state(),decoded.nextId()))return false;
    }else if(sequence&&!migrateSequence(memory,*sequence))return false;
    state=next;return true;
}
class Processor final:public AudioEffect {
public:
    Processor(){setControllerClass(controllerId);}
    ~Processor()override{stopActionWorker();}
    tresult PLUGIN_API terminate()override{
        stopActionWorker();
        return AudioEffect::terminate();
    }
    static FUnknown* create(void*){return static_cast<IAudioProcessor*>(new Processor);}
    tresult PLUGIN_API notify(IMessage* message)override{
        if(!message||!message->getMessageID())return kInvalidArgument;
        if(std::strcmp(message->getMessageID(),sequenceRequest)==0){
            int64 known=0;
            if(!message->getAttributes()||message->getAttributes()->getInt(sequenceRevisionField,known)!=kResultOk||known<0)return kResultFalse;
            return sendSequence(uint64_t(known));
        }
        if(std::strcmp(message->getMessageID(),sequenceEdit)==0){
            const void* data=nullptr;uint32 size=0;seq::EditCommand command{};
            if(!message->getAttributes()||message->getAttributes()->getBinary(sequenceCommandField,data,size)!=kResultOk||
               !data||size!=sizeof(command))return kResultFalse;
            std::memcpy(&command,data,size);
            try{
                std::lock_guard<std::mutex> guard(stateWriter_);drainActionsLocked();syncCursorLocked();
                auto memory=std::make_unique<MusicalMemory>();memory_.copyTo(*memory);
                auto draft=sequenceDocument_;draft.setMainCursor(memoryEdits_.meta().cursor);
                const auto oldId=draft.state().edit;
                if(!seq::applyEdit(draft,command)||!projectSequence(draft,*memory))return kResultFalse;
                if(draft.state().edit!=oldId)draft.setMainCursor(0);
                else draft.setMainCursor(draft.state().mainCursor);
                seq::PlaybackPlan plan;if(!seq::compilePlaybackPlan(draft,plan))return kResultFalse;
                sequenceDocument_=std::move(draft);
                memoryEdits_.sequenceChanged(sequenceDocument_.state().mainCursor,sequenceDocument_.canUndo(),sequenceDocument_.canRedo());
                if(!sequencePlans_.publish(std::move(plan))||!publishMemory(*memory))return kResultFalse;
            }catch(...){return kResultFalse;}
            sendSequence(0);sendMemory(0);return kResultOk;
        }
        if(std::strcmp(message->getMessageID(),sequenceTransportMessage)==0){
            const void* bytes=nullptr;uint32 size=0;SequenceCommand command;
            if(!message->getAttributes()||message->getAttributes()->getBinary(sequenceCommandField,bytes,size)!=kResultOk||
                !bytes||size!=sizeof(command))return kResultFalse;
            std::memcpy(&command,bytes,size);if(!command.valid())return kResultFalse;
            std::lock_guard<std::mutex> guard(stateWriter_);drainActionsLocked();
            if(command.action==uint64_t(SequenceAction::PlaySequence)&&!sequenceDocument_.state().find(command.sequence))return kResultFalse;
            if(command.action==uint64_t(SequenceAction::PlayArrangement)&&sequenceDocument_.state().arrangement.empty())return kResultFalse;
            if(command.action==uint64_t(SequenceAction::PlaySequence)||command.action==uint64_t(SequenceAction::PlayArrangement)){
                if(!publishSequence())return kResultFalse;sequenceStop_.store(false);
            }
            sequenceRequests_.publish(command);return kResultOk;
        }
        if(std::strcmp(message->getMessageID(),navigationWrapMessage)==0){
            int64 wrap=0;
            if(!message->getAttributes()||message->getAttributes()->getInt(navigationWrapField,wrap)!=kResultOk||
               (wrap!=0&&wrap!=1))return kResultFalse;
            navigationWrap_.store(wrap!=0);return kResultOk;
        }
        if(std::strcmp(message->getMessageID(),panicMessage)==0){
            sequenceStop_.store(true);auditions_.cancel();
            releasePending_.store(true,std::memory_order_release);
            deliveredOutput_.invalidate();
            return kResultOk;
        }
        if(std::strcmp(message->getMessageID(),presetApplyMessage)==0){
            const void* bytes=nullptr;uint32 size=0;
            if(!message->getAttributes()||message->getAttributes()->getBinary(presetApplyField,bytes,size)!=kResultOk||
               !bytes||size!=sizeof(PresetParameters))return kResultFalse;
            PresetParameters preset{};
            std::memcpy(&preset,bytes,size);
            if(preset.reserved||preset.changed>>paramCount)return kResultFalse;
            for(unsigned i=0;i<paramCount;++i)
                if((preset.changed>>i&1u)&&preset.values[i]>paramMax(i))return kResultFalse;
            std::lock_guard<std::mutex> guard(stateWriter_);
            MusicalState next{};
            if(!config_.read(next))return kResultFalse;
            for(unsigned i=0;i<paramCount;++i)
                if(preset.changed>>i&1u)setParameter(next,i,preset.values[i]);
            drainActionsLocked();
            const auto writing=stateEpoch_.fetch_add(1)+1;
            auditions_.cancel();
            generatedReleaseEpoch_.store(writing+1);
            config_.restore(next);
            stateEpoch_.fetch_add(1);
            deliveredOutput_.invalidate();
            return kResultOk;
        }
        if(std::strcmp(message->getMessageID(),auditionMessage)==0){
            const void* bytes=nullptr;uint32 size=0;
            if(!message->getAttributes()||message->getAttributes()->getBinary(auditionField,bytes,size)!=kResultOk||
                !bytes||size!=sizeof(AuditionCommand))return kResultFalse;
            AuditionCommand cmd{};std::memcpy(&cmd,bytes,size);
            if(cmd.action>2||(cmd.token>>63)||(cmd.action==1&&(!cmd.token||!cmd.capture.valid()))||
                (cmd.action!=1&&cmd.capture.count()))return kResultFalse;
            std::lock_guard<std::mutex> guard(stateWriter_);
            drainActionsLocked();
            const auto stamp=auditions_.stamp();
            if(cmd.action==1&&cmd.revision!=memoryEdits_.meta().revision)return kResultFalse;
            if(!processing_.load()&&cmd.action!=0)return kResultFalse;
            if(cmd.index>sketchCapacity||(cmd.action!=1&&cmd.index))return kResultFalse;
            if(cmd.action==1&&cmd.index){
                auto m=std::make_unique<MusicalMemory>();memory_.copyTo(*m);
                if(cmd.index>m->size)return kResultFalse;
                const auto& stored=m->sketch[cmd.index-1];
                if(cmd.capture.count()!=stored.count)return kResultFalse;
                for(unsigned i=0;i<stored.count;++i)
                    if(cmd.capture.note(i)!=stored.notes[i]||cmd.capture.velocity(i)!=stored.velocity[i])return kResultFalse;
                if(!auditions_.push(cmd,stamp))return kResultFalse;
                memoryEdits_.select(unsigned(cmd.index-1),*m);
                navigation_.replace(memoryEdits_.meta().revision,unsigned(cmd.index));
            }else if(!auditions_.push(cmd,stamp))return kResultFalse;
            return kResultOk;
        }
        if(std::strcmp(message->getMessageID(),memoryRequest)==0){
            int64 known=0;if(!message->getAttributes()||
                message->getAttributes()->getInt(memoryRevisionField,known)!=kResultOk||known<0)return kResultFalse;
            int64 cursor=-1,pageStamp=-1;
            message->getAttributes()->getInt(navigationCursorField,cursor);
            message->getAttributes()->getInt(navigationPageField,pageStamp);
            return sendMemory(uint64_t(known),cursor,pageStamp);
        }
        if(std::strcmp(message->getMessageID(),memoryEdit)==0){
            const void* bytes=nullptr;uint32 size=0;
            if(!message->getAttributes()||message->getAttributes()->getBinary(memoryCommandField,bytes,size)!=kResultOk||
               !bytes||size!=sizeof(MemoryCommand))return kResultFalse;
            MemoryCommand cmd{};std::memcpy(&cmd,bytes,size);
            {
                std::lock_guard<std::mutex> guard(stateWriter_);
                drainActionsLocked();
                auto next=std::make_unique<MusicalMemory>();memory_.copyTo(*next);
                if(!applyMemoryEdit(*next,cmd))return kResultFalse;
                if(!publishMemory(*next))return kResultFalse;
            }
            // Reply after releasing the writer lock: hosts may route synchronously.
            // A committed edit remains successful if the reply is dropped;
            // the next revision poll can recover the editor's snapshot.
            sendMemory(0);return kResultOk;
        }
        if(std::strcmp(message->getMessageID(),outputRequest)==0){
            const void* bytes=nullptr;uint32 size=0;
            if(!message->getAttributes()||message->getAttributes()->getBinary(outputField,bytes,size)!=kResultOk||
               !bytes||size!=sizeof(OutputRequest))return kResultFalse;
            OutputReply payload{};
            std::memcpy(&payload.correlation,bytes,size);
            if(!payload.correlation.session||!payload.correlation.request||!deliveredOutput_.read(payload.snapshot))return kResultFalse;
            auto reply=owned(allocateMessage());if(!reply||!reply->getAttributes())return kResultFalse;
            reply->setMessageID(outputReply);
            if(reply->getAttributes()->setBinary(outputField,&payload,sizeof(payload))!=kResultOk)return kResultFalse;
            return sendMessage(reply.get());
        }
        if(std::strcmp(message->getMessageID(),feedbackRequest)!=0)return AudioEffect::notify(message);
        const auto stateEpoch=stateEpoch_.load();
        const auto before=publishedFeedbackEpoch_.load();
        FeedbackFrame frame{};
        if(!feedback_.read(frame))return kResultFalse;
                if(releasePending_.load())frame.status=0;
                if(before!=stateEpoch||publishedFeedbackEpoch_.load()!=before||stateEpoch_.load()!=stateEpoch){
            frame.last={};frame.trail={};frame.status=0;
        }
        auto reply=owned(allocateMessage());if(!reply||!reply->getAttributes())return kResultFalse;
        reply->setMessageID(feedbackReply);
        if(reply->getAttributes()->setBinary(feedbackField,&frame,sizeof(frame))!=kResultOk)return kResultFalse;
        return sendMessage(reply.get());
    }
    tresult PLUGIN_API initialize(FUnknown* context) override {
        auto rc=AudioEffect::initialize(context);if(rc!=kResultOk)return rc;
        addEventInput(STR16("Notes In"),16);
        addEventOutput(STR16("Chords Out"),16);
        // Silent instrument bus is intentional: hosts such as Renoise classify
        // MIDI generators as instruments, not audio effects.
        addAudioOutput(STR16("Silent Output"),SpeakerArr::kStereo);
        actionStop_.store(false);
        try{
            actionWorker_=std::thread([this]{
                while(!actionStop_.load()){
                    if(actions_.pending()){
                        std::lock_guard<std::mutex> guard(stateWriter_);
                        drainActionsLocked();
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
            });
        }catch(...){return kResultFalse;}
        return kResultOk;
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement*,int32 ni,
                                          SpeakerArrangement* out,int32 no) override{
        if(ni!=0||no!=1||!out||out[0]!=SpeakerArr::kStereo)return kResultFalse;
        return kResultOk;
    }
    tresult PLUGIN_API canProcessSampleSize(int32 size) override{
        return size==kSample32||size==kSample64?kResultTrue:kResultFalse;
    }
    uint32 PLUGIN_API getProcessContextRequirements() override{
        return IProcessContextRequirements::kNeedTempo|IProcessContextRequirements::kNeedTransportState|IProcessContextRequirements::kNeedProjectTimeMusic;
    }
    tresult PLUGIN_API setupProcessing(ProcessSetup& setup) override{
        router_.setupClock(setup.sampleRate);sequenceSampleRate_=setup.sampleRate;sequenceStop_.store(true);
        transportPlaying_=false;
        releasePending_.store(true);
        deliveredOutput_.invalidate();
        return AudioEffect::setupProcessing(setup);
    }
    tresult PLUGIN_API setProcessing(TBool state) override{
        processing_.store(state!=0);
        if(!state){sequenceStop_.store(true);auditions_.cancel();releasePending_.store(true,std::memory_order_release);deliveredOutput_.invalidate();}
        return kResultOk;
    }
    tresult PLUGIN_API setActive(TBool state) override{
        if(!state){sequenceStop_.store(true);processing_.store(false);auditions_.cancel();releasePending_.store(true,std::memory_order_release);deliveredOutput_.invalidate();}
        return AudioEffect::setActive(state);
    }
    tresult PLUGIN_API disconnect(IConnectionPoint* other)override{
        auditions_.cancel();return AudioEffect::disconnect(other);
    }
    tresult PLUGIN_API getState(IBStream* stream) override{
        if(!stream)return kInvalidArgument;
        IBStreamer s(stream,kLittleEndian);
        std::lock_guard<std::mutex> guard(stateWriter_);
        MusicalState state{};
        auto memory=std::make_unique<MusicalMemory>();
        drainActionsLocked();
        if(!config_.read(state))return kResultFalse;
        memory_.copyTo(*memory);
        if(!s.writeInt32u(magic)||!s.writeInt32u(8)||!s.writeInt32u(state.config))return kResultFalse;
        for(auto choice:state.choices)if(!s.writeInt32u(choice))return kResultFalse;
        if(!s.writeInt32u(state.sketchMode)||!s.writeInt32u(state.start)||
           !s.writeInt32u(state.page)||!s.writeInt32u(memory->size))return kResultFalse;
        for(const auto& pin:memory->pins)if(!writeItem(s,pin))return kResultFalse;
        for(unsigned i=0;i<memory->size;++i)if(!writeItem(s,memory->sketch[i]))return kResultFalse;
        if(!s.writeInt32u(state.performance))return kResultFalse;
        const auto bytes=seq::encode(sequenceDocument_);
        if(bytes.size()>INT32_MAX||!s.writeInt32u(uint32(bytes.size()))||s.writeRaw(const_cast<uint8_t*>(bytes.data()),uint32(bytes.size()))!=int32(bytes.size()))return kResultFalse;
        return kResultOk;
    }
    tresult PLUGIN_API setState(IBStream* stream) override{
        MusicalState state{};auto memory=std::make_unique<MusicalMemory>();
        seq::Document decoded;
        if(!readState(stream,state,*memory,&decoded))return kResultFalse;
        std::lock_guard<std::mutex> guard(stateWriter_);
        drainActionsLocked();
        if(!sequenceDocument_.restore(decoded.state(),decoded.nextId())||!publishSequence())return kResultFalse;
        sequenceRequests_.publish({});sequenceStop_.store(true);
        stateEpoch_.fetch_add(1);auditions_.cancel();
        memoryEdits_.restored();publishMemory(*memory);
        config_.restore(state);
        navigationPageStamp_.fetch_add(1);
        stateEpoch_.fetch_add(1);
        deliveredOutput_.invalidate();
        return kResultOk;
    }
    tresult PLUGIN_API process(ProcessData& data) override{
        const auto outputEpoch=deliveredOutput_.beginBlock();
        const bool outputProcessing=processing_.load();
        for(int32 b=0;b<data.numOutputs;++b){
            auto& bus=data.outputs[b];
            bus.silenceFlags=0;
            for(int32 c=0;c<bus.numChannels;++c){
                if(c<64)bus.silenceFlags|=uint64(1)<<c;
                if(data.numSamples<=0)continue;
                if(data.symbolicSampleSize==kSample64){
                    if(bus.channelBuffers64&&bus.channelBuffers64[c])
                        std::fill_n(bus.channelBuffers64[c],data.numSamples,0.);
                }else if(bus.channelBuffers32&&bus.channelBuffers32[c])
                    std::fill_n(bus.channelBuffers32[c],data.numSamples,0.f);
            }
        }
        if(data.processContext&&data.numSamples>0){
            const auto& context=*data.processContext;
            if(context.state&ProcessContext::kTempoValid)router_.setTempo(context.tempo);
            const bool playing=(context.state&ProcessContext::kPlaying)!=0;
            if(transportPlaying_&&!playing){
                auditions_.cancel();
                releasePending_.store(true);
                deliveredOutput_.invalidate();
            }
            transportPlaying_=playing;
        }

        const auto epoch=stateEpoch_.load();
        auto memory=memory_.acquire();
        const auto snapshot=config_.begin();
        const bool coherent=!(epoch&1u)&&memory.data&&snapshot.valid&&stateEpoch_.load()==epoch;
        // A racing restore is rare: defer new notes until a coherent state
        // arrives and preserve delivered-note recovery in the next block.
        if(!coherent){auditions_.cancel();releasePending_.store(true);deliveredOutput_.invalidate();router_.finishBlock(data.numSamples);return kResultOk;}
        if(lastFeedbackEpoch_!=epoch){router_.clearFeedback();lastFeedbackEpoch_=epoch;}
        MusicalState state=snapshot.state;
        auto& config=state.config;
        bool navigationPageChanged=false;
        auto publish=[&]{
            config_.publish(snapshot,state);
            if(navigationPageChanged&&stateEpoch_.load()==epoch)navigationPageStamp_.fetch_add(1);
        };
        auto update=[&]{
            router_.setChord(static_cast<mpk225::ChordType>(fieldValue(config,chordId)));
            router_.setSmartConfig(smartConfig(state));
            router_.setFreeVoicing(perfValue(state.performance,10)!=0,perfValue(state.performance,11)!=0);
            router_.setMemory(memory.data,state.sketchMode!=0,startForIndex(state.start),state.page);
        };
        // Each queue is monotonic in sample offset. Merge all automation
        // queues with incoming note events; parameters win ties.
        struct Cursor {
            IParamValueQueue* q;int32 i,offset;
            ParamValue value;bool valid;
            void next(){
                valid=false;
                while(q&&i<q->getPointCount()){
                    if(q->getPoint(i++,offset,value)==kResultTrue){valid=true;return;}
                }
            }
        } cursors[cursorCount];
        constexpr unsigned activeWordCount=(cursorCount+63)/64;
        std::uint64_t activeMask[activeWordCount]{};
        if(auto* p=data.inputParameterChanges){
            for(int32 i=0;i<p->getParameterCount();++i){
                auto* q=p->getParameterData(i);
                if(q){
                    const auto index=cursorIndex(q->getParameterId());
                    if(index<cursorCount){
                        auto& c=cursors[index];
                        c.q=q;c.i=0;c.offset=0;c.value=0;c.valid=false;
                        activeMask[index/64]|=std::uint64_t(1)<<(index%64);
                    }
                }
            }
        }
        // Keep only queues with a valid point, in canonical parameter-ID order.
        // The common empty block and sparse CC block avoid scanning all 149+ queues.
        unsigned activeCursors[cursorCount],activeCount=0,activeParams=0,activeCCEnd=0;
        for(unsigned word=0;word<activeWordCount;++word){
            auto bits=activeMask[word];
            while(bits){
                unsigned bit=0;
#if defined(_MSC_VER) && defined(_M_X64)
                unsigned long found=0;
                _BitScanForward64(&found,bits);
                bit=static_cast<unsigned>(found);
#elif defined(__GNUC__) || defined(__clang__)
                bit=static_cast<unsigned>(__builtin_ctzll(bits));
#else
                while(((bits>>bit)&1u)==0)++bit;
#endif
                bits&=bits-1;
                const unsigned i=word*64+bit;
                auto& c=cursors[i];
                c.next();
                if(!c.valid)continue;
                activeCursors[activeCount++]=i;
                if(i<paramCount)++activeParams;
                if(i<ccCursorEnd)++activeCCEnd;
            }
        }
        const bool canEmit=data.outputEvents&&data.numSamples>0;
        bool failed=false,deliveredDirty=false;
        auto emit=[&](NoteRouter::Output n){
            if(failed||!canEmit)return;
            // Track what the host actually accepted, not only what the
            // internal chord engine intended to send. An output-list failure
            // must never make us forget an already delivered note.
            auto& channel=delivered_[n.channel];
            const bool sent=channel.has(n.pitch);
            if(!n.on&&!sent)return;
            if(n.on&&sent){failed=true;return;}
            Event e{};
            e.busIndex=0;e.sampleOffset=n.offset;
            const int32 id=kNoteIDUserRangeUpperBound-int32(n.channel)*128-int32(n.pitch);
            if(n.on){
                e.type=Event::kNoteOnEvent;e.noteOn.channel=n.channel;e.noteOn.pitch=n.pitch;
                e.noteOn.velocity=float(n.velocity)/127.f;e.noteOn.noteId=id;
            }else{
                e.type=Event::kNoteOffEvent;e.noteOff.channel=n.channel;e.noteOff.pitch=n.pitch;
                e.noteOff.velocity=0;e.noteOff.noteId=id;
            }
            if(data.outputEvents->addEvent(e)!=kResultOk)failed=true;
            else {deliveredDirty|=sent!=n.on;channel.set(n.pitch,n.on);}
        };
        auto ccEmit=[&](unsigned ch,unsigned cc,unsigned val,unsigned val2,int at){
            if(!canEmit||failed)return;
            Event e{};e.busIndex=0;e.sampleOffset=at;e.type=Event::kLegacyMIDICCOutEvent;
            e.midiCCOut.channel=static_cast<int8>(ch);e.midiCCOut.controlNumber=static_cast<uint8>(cc);
            e.midiCCOut.value=static_cast<int8>(val);e.midiCCOut.value2=static_cast<int8>(val2);
            if(data.outputEvents->addEvent(e)!=kResultOk)failed=true;
            else if(cc==1)mod_[ch]=val;
            else if(cc==129)bend_[ch]=val|(val2<<7);
            else if(cc==128)pressure_[ch]=val;
        };
        auto resetExpression=[&](unsigned ch,int at){
            if(mod_[ch])ccEmit(ch,1,0,0,at);
            if(bend_[ch]!=8192)ccEmit(ch,129,0,64,at);
            if(pressure_[ch])ccEmit(ch,128,0,0,at);
        };
        auto midiControl=[&](unsigned i,double v,int at){
            unsigned c=(i-paramCount)/ccCount,kind=(i-paramCount)%ccCount;
            if(!canEmit||failed)return;
            switch(kind){
                case 0:router_.sustain(c,v>=.5,at,emit);break;
                case 1:ccEmit(c,1,unsigned(std::lround(v*127)),0,at);break;
                case 2:{auto n=unsigned(std::lround(v*16383));ccEmit(c,129,n&127,n>>7,at);break;}
                case 3:ccEmit(c,128,unsigned(std::lround(v*127)),0,at);break;
                case 4:case 6:router_.allNotesOff(c,at,emit);break;
                case 5:router_.sustain(c,false,at,emit);resetExpression(c,at);break;
            }
        };
        auto releaseSequence=[&](int at){router_.stopSequence(at,emit);};
        auto advanceSequenced=[&](int at){
            if(!canEmit||failed)return;
            sequenceTransport_.dispatchThrough(at,[&](int t){if(t>0&&!failed)router_.advance(t-1,emit);},
                releaseSequence,[&](int t,const seq::Attack& attack){
                    if(!failed)router_.startSequence(attack.notes.data(),attack.velocity.data(),attack.count,0,t,emit);
                });
            if(!failed)router_.advance(at,emit);
        };
        auto updateAt=[&](int32 offset){
            if(!canEmit||failed)return;
            const bool was=router_.sketchActive();
            router_.setBypass((config&bypassBit)!=0,offset,emit);
            update();
            auto perf=performance(state.performance);
            if(router_.bypass()||router_.sketchActive())perf.latch=false;
            router_.setPerformance(perf,offset,emit);
            if(was!=router_.sketchActive())router_.cancelGenerated(offset,emit);
        };
        auto applyThrough=[&](int32 offset){
            // Process same-offset parameter changes together, in time order.
            for(;;){
                int32 at=INT32_MAX;
                for(unsigned j=0;j<activeCount;++j){const auto& c=cursors[activeCursors[j]];if(c.valid&&c.offset<at)at=c.offset;}
                if(at==INT32_MAX||at>offset)break;
                const int32 atSample=std::clamp(at,0,std::max(0,data.numSamples-1));
                if(canEmit&&!failed&&atSample>0)advanceSequenced(atSample-1);
                for(unsigned j=0;j<activeParams;++j){
                    const auto i=activeCursors[j];auto& c=cursors[i];
                    while(c.valid&&c.offset==at){
                        if(std::isfinite(c.value)){
                            const double normalized=std::clamp(c.value,0.,1.);
                            // Musical automation wins ties with controller and note events.
                            const unsigned value=static_cast<unsigned>(std::lround(normalized*paramMax(i)));
                            setParameter(state,i,value);
                        }
                        c.next();
                    }
                }
                updateAt(atSample);
                for(unsigned j=activeParams;j<activeCCEnd;++j){
                    const auto i=activeCursors[j];auto& c=cursors[i];
                    while(c.valid&&c.offset==at){
                        if(std::isfinite(c.value))midiControl(i,std::clamp(c.value,0.,1.),atSample);
                        c.next();
                    }
                }
                for(unsigned j=activeCCEnd;j<activeCount;++j){
                    const auto index=activeCursors[j],i=index-ccCursorEnd;auto& c=cursors[index];
                    while(c.valid&&c.offset==at){
                        const auto action=static_cast<PerformanceAction>(i);
                        const bool was=actions_.held(i);
                        const bool edge=std::isfinite(c.value)&&actions_.edge(i,std::clamp(c.value,0.,1.));
                        const bool heldAction=action==PerformanceAction::Previous||action==PerformanceAction::Next;
                        if(heldAction&&was&&!actions_.held(i)&&navigationHold_==i+1){
                            if(canEmit&&!failed)router_.audition({0,navigationToken_,0,0,{}},atSample,emit);
                            else if(navigationToken_)navigationRelease_=true;
                            navigationHold_=0;
                        }
                        if(edge){
                            if(action==PerformanceAction::ChordToggle){
                                config^=bypassBit;
                                updateAt(atSample);
                                if(data.outputParameterChanges){
                                    int32 index=0;
                                    auto* q=data.outputParameterChanges->addParameterData(bypassId,index);
                                    if(q)q->addPoint(atSample,(config&bypassBit)?1.:0.,index);
                                }
                            }else if(action==PerformanceAction::PageLeft||action==PerformanceAction::PageRight){
                                if(!(config&bypassBit)){
                                    const unsigned next=stepPage(state.page,memory.data->size,action==PerformanceAction::PageRight);
                                    if(next!=state.page){state.page=next;navigationPageChanged=true;updateAt(atSample);
                                        publishNavigationPage(data,atSample,state.page);}
                                }
                            }else if(heldAction){
                                if(canEmit&&!failed&&!(config&bypassBit)&&!navigationRelease_){
                                    const auto selected=navigation_.step(memory.revision,memory.data->size,
                                        action==PerformanceAction::Next,navigationWrap_.load());
                                    if(selected){
                                        const auto& item=memory.data->sketch[selected-1];
                                        state.page=(selected-1)/sketchCells;navigationPageChanged=true;
                                        updateAt(atSample);publishNavigationPage(data,atSample,state.page);
                                        const auto capture=Capture::make(0,0,0,127,127,0,5,item.notes.data(),
                                            item.velocity.data(),item.count,item.name.data());
                                        navigationToken_=(uint64_t(1)<<63)|(++navigationSerial_);
                                        navigationHold_=i+1;
                                        router_.audition({0,navigationToken_,selected,1,capture},atSample,emit,true);
                                    }
                                }
                            }else if(action==PerformanceAction::Panic){
                                sequenceTransport_.stop(atSample,releaseSequence);auditions_.cancel();
                                if(canEmit&&!failed)router_.panic(atSample,emit);
                                else {releasePending_.store(true);deliveredOutput_.invalidate();}
                            }else if((canEmit||data.numSamples==0)&&!failed&&!(config&bypassBit)){
                                const Capture capture=(action==PerformanceAction::Pin||action==PerformanceAction::UndoPin)
                                    ?router_.lastHarmony():router_.lastCapture();
                                if(action!=PerformanceAction::Pin||!state.sketchMode)
                                    actions_.push({epoch,action,capture});
                            }
                        }
                        c.next();
                    }
                }
            }
        };
        if(!canEmit){
            if(data.numSamples>0){sequenceStop_.store(true);auditions_.cancel();releasePending_.store(true);deliveredOutput_.invalidate();}
            applyThrough(INT32_MAX);publish();router_.finishBlock(data.numSamples);
            return kResultOk;
        }
        if(releasePending_.exchange(false,std::memory_order_acq_rel)){
            router_.reset();
            for(unsigned c=0;c<16&&!failed;++c)
                for(unsigned n=0;n<128&&!failed;++n)
                    if(delivered_[c].has(n))
                        emit({0,static_cast<uint8_t>(c),static_cast<uint8_t>(n),0,false});
            for(unsigned c=0;c<16&&!failed;++c)resetExpression(c,0);
            // A capacity-limited event list may need multiple blocks to
            // drain. Ignore new input until recovery has finished.
        }
        // Recovery has completed before any new input is delivered.
        // A subsequent partial chord is still a known accepted delivery.
        const bool outputEstablished=!failed;
        // Consume only requests represented by this coherent state snapshot.
        // A racing newer preset remains pending for the next process block.
        auto requested=generatedReleaseEpoch_.load();
        if(!failed&&requested&&requested<=epoch&&
           generatedReleaseEpoch_.compare_exchange_strong(requested,0))
            router_.cancelGenerated(0,emit);
        if(navigationRelease_&&!failed){
            router_.audition({0,navigationToken_,0,0,{}},0,emit);navigationRelease_=false;
        }
        updateAt(0);
        auditions_.synchronize([&]{router_.stopAudition(0,emit);});
        applyThrough(0);
        if(!failed){
            SequenceCommand command;const bool requestedCommand=sequenceRequests_.read(sequenceSeen_,command);
            if(sequenceStop_.exchange(false)){sequenceTransport_.stop(0,releaseSequence);hostSequenceClock_.reset();}
            else if(requestedCommand){
                const auto action=static_cast<SequenceAction>(command.action);
                if(action==SequenceAction::Stop){sequenceTransport_.stop(0,releaseSequence);hostSequenceClock_.reset();
                    sequenceClock_=static_cast<SequenceClock>(command.clock);sequenceTempo_=double(command.tempoMilli)/1000.;}
                else if(action==SequenceAction::SetTempo){if(sequenceClock_==SequenceClock::Internal)sequenceTempo_=double(command.tempoMilli)/1000.;}
                else if(action==SequenceAction::Rewind){if(sequenceTransport_.armed())sequenceTransport_.seek(0,releaseSequence);hostSequenceClock_.reset();}
                else {sequenceClock_=static_cast<SequenceClock>(command.clock);sequenceTempo_=double(command.tempoMilli)/1000.;
                    hostSequenceClock_.reset();sequenceTransport_.start(action==SequenceAction::PlaySequence?seq::Scope::Sequence:seq::Scope::Arrangement,command.sequence,releaseSequence);}
            }
            if(sequenceTransport_.armed()){
                bool valid=true;double tempo=sequenceTempo_;
                if(sequenceClock_==SequenceClock::Host){
                    const auto* c=data.processContext;valid=c&&(c->state&ProcessContext::kTempoValid);
                    if(valid)tempo=c->tempo;
                    valid=hostSequenceClock_.block(valid&&(c->state&ProcessContext::kPlaying),
                        valid&&(c->state&ProcessContext::kProjectTimeMusicValid),c?c->projectTimeMusic:0.,tempo,sequenceSampleRate_,data.numSamples,
                        [&](seq::Tick tick){return sequenceTransport_.seek(tick,releaseSequence);});
                }
                if(valid&&std::isfinite(tempo)&&tempo>=1&&tempo<=1000)sequenceDisplayTempo_=tempo;
                sequenceTransport_.beginBlock(data.numSamples,sequenceSampleRate_,tempo,valid,releaseSequence);
            }
        }
        if(!failed)router_.expireAudition(0,emit);
        if(!failed)auditions_.drain([&](const AuditionCommand& c){if(!failed)router_.audition(c,0,emit);},
            [&]{router_.stopAudition(0,emit);});
        if(auto* events=data.inputEvents){
            for(int32 i=0;i<events->getEventCount()&&!failed;++i){
                Event e{};if(events->getEvent(i,e)!=kResultOk||e.busIndex!=0)continue;
                if(e.sampleOffset<0||e.sampleOffset>=data.numSamples)continue;
                applyThrough(e.sampleOffset);
                if(!failed)advanceSequenced(e.sampleOffset);
                if(failed)break;
                if(e.type==Event::kNoteOnEvent){
                    if(!std::isfinite(e.noteOn.velocity))continue;
                    int vel=static_cast<int>(std::lround(std::clamp(e.noteOn.velocity,0.f,1.f)*127.f));
                    if(e.noteOn.velocity>0&&vel==0)vel=1;
                    router_.noteOn(e.noteOn.channel,e.noteOn.pitch,vel,e.noteOn.noteId,e.sampleOffset,emit);
                }else if(e.type==Event::kNoteOffEvent){
                    router_.noteOff(e.noteOff.channel,e.noteOff.pitch,e.noteOff.noteId,e.sampleOffset,emit);
                }
            }
        }
        applyThrough(INT32_MAX);
        if(!failed)advanceSequenced(data.numSamples-1);
        if(!failed)router_.expireAudition(data.numSamples-1,emit);
        sequenceTransport_.finishBlock();if(failed){sequenceStop_.store(true);}
        if(sequenceClock_==SequenceClock::Internal)sequenceDisplayTempo_=sequenceTempo_;
        const bool armed=sequenceTransport_.armed()&&!failed;
        sequenceStatus_.publish({armed?(sequenceTransport_.running()?2u:1u):0u,uint64_t(sequenceTransport_.scope()),
            armed?sequenceTransport_.sequenceId():0,armed?sequenceTransport_.occurrenceId():0,
            armed?sequenceTransport_.playingStep():seq::capacity,armed?sequenceTransport_.repeat():0,
            uint64_t(sequenceClock_),uint64_t(std::lround(sequenceDisplayTempo_*1000.)),armed&&sequenceTransport_.pendingStructure()});
        publish();router_.finishBlock(data.numSamples);
        router_.publishFeedback(feedback_,failed);publishedFeedbackEpoch_.store(epoch);
        if(deliveredDirty){
            deliveredPitches_={};
            for(const auto& channel:delivered_){
                deliveredPitches_.words[0]|=channel.words[0];
                deliveredPitches_.words[1]|=channel.words[1];
            }
        }
        if(outputProcessing&&processing_.load())deliveredOutput_.publish(outputEpoch,deliveredPitches_,outputEstablished);
        if(failed){auditions_.cancel();releasePending_.store(true,std::memory_order_release);}
        return kResultOk;
    }
private:
    static void publishNavigationPage(ProcessData& data,int at,unsigned page){
        if(!data.outputParameterChanges)return;
        int32 index=0;
        auto* q=data.outputParameterChanges->addParameterData(sketchPageId,index);
        if(q)q->addPoint(at,double(page)/(sketchPages-1),index);
    }
    void syncCursorLocked(){
        unsigned cursor=0;
        if(navigation_.read(memoryEdits_.meta().revision,cursor))memoryEdits_.syncCursor(cursor);
    }
    bool publishMemory(const MusicalMemory& memory){
        const auto& meta=memoryEdits_.meta();
        if(!memory_.replace(memory,meta.revision))return false;
        navigation_.replace(meta.revision,unsigned(meta.cursor));return true;
    }
    tresult sendSequence(uint64_t known){
        std::vector<uint8_t> bytes;uint64_t revision=0;SequenceStatus status{};
        {
            std::lock_guard<std::mutex> guard(stateWriter_);drainActionsLocked();
            revision=sequenceDocument_.revision();if(known!=revision)bytes=seq::encode(sequenceDocument_);
        }
        if(!sequenceStatus_.read(status))return kResultFalse;
        if(!processing_.load()){status.state=status.scope=status.sequence=status.occurrence=status.repeat=status.pending=0;status.step=seq::capacity;}
        auto reply=owned(allocateMessage());if(!reply||!reply->getAttributes())return kResultFalse;
        reply->setMessageID(sequenceReply);auto* a=reply->getAttributes();
        if(a->setInt(sequenceRevisionField,static_cast<int64>(revision))!=kResultOk||
            a->setBinary(sequenceStatusField,&status,sizeof(status))!=kResultOk)return kResultFalse;
        if(!bytes.empty()&&(bytes.size()>UINT32_MAX||a->setBinary(sequenceDocumentField,bytes.data(),uint32(bytes.size()))!=kResultOk))return kResultFalse;
        return sendMessage(reply.get());
    }
    bool publishSequence(){
        seq::PlaybackPlan plan;return seq::compilePlaybackPlan(sequenceDocument_,plan)&&sequencePlans_.publish(std::move(plan));
    }
    bool applyMemoryEdit(MusicalMemory& memory,const MemoryCommand& cmd){
        const auto before=sequenceDocument_.revision();
        if(!editMainSequence(sequenceDocument_,memoryEdits_,memory,cmd))return false;
        return before==sequenceDocument_.revision()||publishSequence();
    }
    void drainActionsLocked(){
        syncCursorLocked();
        actions_.drain([&](const ActionRequest& req){
            if(req.epoch!=stateEpoch_.load())return;
            syncCursorLocked();
            MemoryCommand cmd{};
            if(!commandFor(req,memoryEdits_.meta(),cmd))return;
            try{
                auto next=std::make_unique<MusicalMemory>();
                memory_.copyTo(*next);
                if(applyMemoryEdit(*next,cmd))publishMemory(*next);
            }catch(...){
                // Never throw through a host callback or terminate the worker.
            }
        });
    }
    void stopActionWorker(){
        actionStop_.store(true);
        if(actionWorker_.joinable())actionWorker_.join();
        std::lock_guard<std::mutex> guard(stateWriter_);
        drainActionsLocked();
    }
    tresult sendMemory(uint64_t known,int64 knownCursor=-1,int64 knownPageStamp=-1){
        std::vector<uint8_t> payload;
        uint64_t stamp=0;unsigned page=0;
        {
            std::lock_guard<std::mutex> guard(stateWriter_);
            drainActionsLocked();
            syncCursorLocked();
            stamp=navigationPageStamp_.load();
            MusicalState state{};if(!config_.read(state))return kResultFalse;
            page=state.page;
            if(known==memoryEdits_.meta().revision&&
               (knownCursor<0||uint64_t(knownCursor)==memoryEdits_.meta().cursor)&&
               (knownPageStamp<0||uint64_t(knownPageStamp)==stamp))return kResultOk;
            auto m=std::make_unique<MusicalMemory>();memory_.copyTo(*m);
            payload=encodeMemory(memoryEdits_.meta(),*m);
        }
        auto reply=owned(allocateMessage());if(!reply||!reply->getAttributes())return kResultFalse;
        reply->setMessageID(memoryReply);
        if(reply->getAttributes()->setInt(navigationPageField,static_cast<int64>(stamp))!=kResultOk||
           reply->getAttributes()->setInt(navigationPageValueField,page)!=kResultOk)return kResultFalse;
        if(reply->getAttributes()->setBinary(memoryField,payload.data(),static_cast<uint32>(payload.size()))!=kResultOk)return kResultFalse;
        return sendMessage(reply.get());
    }
    AuditionQueue auditions_;
    std::atomic<bool> processing_{false};
    MemoryEdits memoryEdits_;
    PerformanceActions actions_;
    NavigationCursor navigation_;
    std::atomic<bool> navigationWrap_{true};
    std::atomic<uint64_t> navigationPageStamp_{0};
    uint64_t navigationSerial_=0,navigationToken_=0;
    unsigned navigationHold_=0;
    bool navigationRelease_=false;
    std::atomic<bool> actionStop_{true};
    std::thread actionWorker_;
    seq::Document sequenceDocument_;
    seq::PlanMailbox sequencePlans_;
    seq::Transport sequenceTransport_{sequencePlans_};
    SequenceRequests sequenceRequests_;
    SequenceStatusBank sequenceStatus_;
    HostSequenceClock hostSequenceClock_;
    std::atomic<bool> sequenceStop_{false};
    uint64_t sequenceSeen_=0;
    SequenceClock sequenceClock_=SequenceClock::Internal;
    double sequenceTempo_=120.,sequenceSampleRate_=48000.,sequenceDisplayTempo_=120.;
    NoteRouter router_;
    FeedbackBank feedback_;std::atomic<uint32_t> publishedFeedbackEpoch_{0};uint32_t lastFeedbackEpoch_=0;
    std::array<unsigned,16> mod_{},pressure_{};
    std::array<unsigned,16> bend_=[](){std::array<unsigned,16> a{};a.fill(8192);return a;}();
    std::array<PitchSet,16> delivered_{};
    PitchSet deliveredPitches_{};
    OutputPublication deliveredOutput_;
    static_assert(std::atomic<uint32>::is_always_lock_free,"Real-time config needs lock-free atomics");
    ConfigBank config_{newConfig,newPerformance};
    MemoryBank memory_;
    std::mutex stateWriter_;
    std::atomic<uint32_t> stateEpoch_{0};
    std::atomic<bool> releasePending_{false};
    std::atomic<uint32_t> generatedReleaseEpoch_{0};
    bool transportPlaying_=false;
};
class Controller final:public EditController,public IMidiMapping {
#ifdef LEIA_PIXEL_EDITOR
    std::unique_ptr<MusicalMemory> editorMemory_=std::make_unique<MusicalMemory>();
    unsigned editorRevision_=0;
    FeedbackBank editorFeedback_;std::mutex feedbackWriter_;
    OutputClient editorOutput_;
    MemoryInbox memoryInbox_;
    MemoryMeta editorMeta_{};
    SequenceEditorClient sequenceClient_;
    void pollSequence(){
        sequenceClient_.take();
        auto m=owned(allocateMessage());if(!m||!m->getAttributes())return;
        m->setMessageID(sequenceRequest);
        if(m->getAttributes()->setInt(sequenceRevisionField,static_cast<int64>(sequenceClient_.revision))==kResultOk)sendMessage(m.get());
        sequenceClient_.take();
    }
    bool editSequence(seq::EditCommand command){
        auto m=owned(allocateMessage());if(!m||!m->getAttributes())return false;
        m->setMessageID(sequenceEdit);
        if(m->getAttributes()->setBinary(sequenceCommandField,&command,sizeof(command))!=kResultOk||sendMessage(m.get())!=kResultOk)return false;
        const auto action=static_cast<seq::EditAction>(command.action);
        if(action==seq::EditAction::Select||action==seq::EditAction::New||action==seq::EditAction::Duplicate||action==seq::EditAction::DeleteSequence){
            if(beginEdit(sketchPageId)==kResultOk){setParamNormalized(sketchPageId,0.);performEdit(sketchPageId,0.);endEdit(sketchPageId);}
        }
        setDirty(true);return true;
    }
    bool transportSequence(SequenceCommand command){
        auto m=owned(allocateMessage());if(!m||!m->getAttributes())return false;
        m->setMessageID(sequenceTransportMessage);
        return m->getAttributes()->setBinary(sequenceCommandField,&command,sizeof(command))==kResultOk&&sendMessage(m.get())==kResultOk;
    }
    uint64_t pendingEdit_=0,pendingAction_=0;
    int sentWrap_=-1;
    uint64_t seenNavigationPage_=0;
    std::atomic<uint64_t> receivedNavigationPage_{0};
    void sendWrap(){
        const int wrap=editorPreferences_.sketchWrap?1:0;
        if(wrap==sentWrap_)return;
        auto m=owned(allocateMessage());if(!m||!m->getAttributes())return;
        m->setMessageID(navigationWrapMessage);
        if(m->getAttributes()->setInt(navigationWrapField,wrap)==kResultOk&&sendMessage(m.get())==kResultOk)
            sentWrap_=wrap;
    }
    void pollEditor(bool forceMemory=false){
        sendWrap();
        sendMessageID(feedbackRequest);
        OutputRequest req{};
        if(editorOutput_.request(outputNowMs(),req)){
            auto poll=owned(allocateMessage());
            if(poll&&poll->getAttributes()){
                poll->setMessageID(outputRequest);
                if(poll->getAttributes()->setBinary(outputField,&req,sizeof(req))!=kResultOk||
                   sendMessage(poll.get())!=kResultOk)editorOutput_.failed(req);
            }else editorOutput_.failed(req);
        }
        auto m=owned(allocateMessage());
        if(m&&m->getAttributes()){
            m->setMessageID(memoryRequest);
            m->getAttributes()->setInt(memoryRevisionField,static_cast<int64>(forceMemory?0:editorMeta_.revision));
            m->getAttributes()->setInt(navigationCursorField,static_cast<int64>(editorMeta_.cursor));
            m->getAttributes()->setInt(navigationPageField,static_cast<int64>(seenNavigationPage_));
            sendMessage(m.get());
        }
        const auto pageWord=receivedNavigationPage_.load();
        if((pageWord>>16)>seenNavigationPage_){
            seenNavigationPage_=pageWord>>16;
            setParamNormalized(sketchPageId,double(pageWord&0xffff)/(sketchPages-1));
            setDirty(true);
        }
        if(memoryInbox_.take(*editorMemory_,editorMeta_)){
            ++editorRevision_;
            if(pendingEdit_&&editorMeta_.revision>pendingEdit_){
                const unsigned current=unsigned(std::lround(getParamNormalized(sketchPageId)*(sketchPages-1)));
                const unsigned maxPage=editorMemory_->size?(editorMemory_->size-1)/8:0;
                unsigned page=std::min(current,maxPage);
                const auto action=static_cast<MemAction>(pendingAction_);
                if((action==MemAction::UndoSketch||action==MemAction::RedoSketch)&&editorMeta_.cursor)
                    page=unsigned((editorMeta_.cursor-1)/8);
                if(page!=current&&beginEdit(sketchPageId)==kResultOk){
                    const double v=double(page)/(sketchPages-1);
                    setParamNormalized(sketchPageId,v);performEdit(sketchPageId,v);endEdit(sketchPageId);
                }
                setDirty(true);pendingEdit_=pendingAction_=0;
            }
        }
    }
    void editMemory(const MemoryCommand& cmd){
        if(!editorMeta_.revision||cmd.revision!=editorMeta_.revision)return;
        auto m=owned(allocateMessage());if(!m||!m->getAttributes())return;
        m->setMessageID(memoryEdit);
        if(m->getAttributes()->setBinary(memoryCommandField,&cmd,sizeof(cmd))!=kResultOk)return;
        pendingEdit_=cmd.revision;pendingAction_=cmd.action;
        if(sendMessage(m.get())!=kResultOk)pendingEdit_=pendingAction_=0;
        pollEditor();
    }
    bool sendAudition(const AuditionCommand& cmd){
        auto m=owned(allocateMessage());if(!m||!m->getAttributes())return false;
        m->setMessageID(auditionMessage);
        if(m->getAttributes()->setBinary(auditionField,&cmd,sizeof(cmd))!=kResultOk)return false;
        const bool ok=sendMessage(m.get())==kResultOk;
        if(ok&&cmd.action==1&&cmd.index)pollEditor(true);
        return ok;
    }
    void applyPreset(const EditorModel::Edits& edits){
        auto message=owned(allocateMessage());
        if(!message||!message->getAttributes())return;
        PresetParameters payload{};
        for(const auto& [id,value]:edits){
            payload.changed|=uint64_t(1)<<id;
            payload.values[id]=value;
        }
        message->setMessageID(presetApplyMessage);
        if(message->getAttributes()->setBinary(presetApplyField,&payload,sizeof(payload))==kResultOk)
            sendMessage(message.get());
    }
    static bool writeText(IBStreamer& stream,const std::string& text){
        return stream.writeInt32u(uint32(text.size()))&&
            (text.empty()||stream.writeRaw(text.data(),uint32(text.size()))==int32(text.size()));
    }
    static bool readText(IBStreamer& stream,std::string& text,uint32 maxSize){
        uint32 size=0;
        if(!stream.readInt32u(size)||size>maxSize)return false;
        text.resize(size);
        return (!size||stream.readRaw(text.data(),size)==int32(size))&&
            text.find('\0')==std::string::npos&&chordsgui::validPresetUtf8(text);
    }
    EditorState editorPreferences_{};
#endif
public:
#ifdef LEIA_PIXEL_EDITOR
    tresult PLUGIN_API getState(IBStream* stream)override{
        if(!stream)return kInvalidArgument;
        IBStreamer s(stream,kLittleEndian);
        const auto& prefs=editorPreferences_;
        if(!s.writeInt32u(0x4c454955)||!s.writeInt32u(4)||!s.writeInt32u(prefs.light?1:0)||
           !s.writeInt32u(uint32(prefs.zoom))||!s.writeInt32u(prefs.sketchWrap?1:0)||!writeText(s,prefs.presetName)||
           !writeText(s,prefs.tuning.name)||!writeText(s,tuning::tuningKeysText(prefs.tuning))||
           !s.writeInt32u(uint32(prefs.userPresets.size())))return kResultFalse;
        for(const auto& p:prefs.userPresets)
            if(!writeText(s,p.name)||!writeText(s,p.text))return kResultFalse;
        return s.writeInt32u(prefs.exportPrefs.bpm)&&s.writeInt32u(prefs.exportPrefs.beats)&&
            s.writeInt32u(prefs.exportPrefs.channel)&&s.writeInt32u(prefs.controlColours?1:0)?kResultOk:kResultFalse;
    }
    tresult PLUGIN_API setState(IBStream* stream)override{
        if(!stream)return kInvalidArgument;
        IBStreamer s(stream,kLittleEndian);
        uint32 magic=0,version=0,light=0,zoom=0;
        if(!s.readInt32u(magic)||magic!=0x4c454955||!s.readInt32u(version)||version<1||version>4||
           !s.readInt32u(light)||light>1||!s.readInt32u(zoom)||zoom>=chordsgui::kZoomCount)return kResultFalse;
        EditorState next{};
        next.light=light!=0;
        next.zoom=int(zoom);
        if(version>=2){
            uint32 wrap=0,count=0;
            std::string tuningKeys;
            if(!s.readInt32u(wrap)||wrap>1||!readText(s,next.presetName,128)||
               !readText(s,next.tuning.name,tuning::kTuningNameMax)||!readText(s,tuningKeys,512)||
               (!tuningKeys.empty()&&!tuning::parseTuningKeys(tuningKeys,next.tuning))||
               !s.readInt32u(count)||count>EditorState::maxUserPresets)return kResultFalse;
            next.sketchWrap=wrap!=0;
            for(unsigned i=0;i<count;++i){
                UserPreset p;
                if(!readText(s,p.name,chordsgui::kPresetNameMax)||!chordsgui::presetNameOk(p.name)||
                   !readText(s,p.text,chordsgui::kPresetMaxBytes))return kResultFalse;
                std::string kept;
                chordsgui::PresetReadReport report;
                if(!chordsgui::preparePresetText(p.text,kept,report))return kResultFalse;
                next.userPresets.push_back(std::move(p));
            }
        }
        if(version>=3){
            uint32 bpm=0,beats=0,channel=0;
            if(!s.readInt32u(bpm)||bpm<20||bpm>300||!s.readInt32u(beats)||!s.readInt32u(channel)||channel>15||
               std::find(std::begin(chordsgui::kExportStepBeats),std::end(chordsgui::kExportStepBeats),beats)==
                    std::end(chordsgui::kExportStepBeats))return kResultFalse;
            next.exportPrefs.bpm=bpm;next.exportPrefs.beats=beats;next.exportPrefs.channel=uint8_t(channel);
        }
        if(version>=4){uint32 colours=0;if(!s.readInt32u(colours)||colours>1)return kResultFalse;next.controlColours=colours!=0;}
        editorPreferences_=std::move(next);
        sendWrap();
        ++editorRevision_;
        return kResultOk;
    }
    tresult PLUGIN_API connect(IConnectionPoint* other)override{
        sequenceClient_.reset();editorOutput_.reset();sentWrap_=-1;seenNavigationPage_=0;receivedNavigationPage_.store(0);
        const auto result=EditController::connect(other);if(result==kResultOk)sendWrap();return result;
    }
    tresult PLUGIN_API disconnect(IConnectionPoint* other)override{
        sequenceClient_.reset();editorOutput_.reset();return EditController::disconnect(other);
    }
    tresult PLUGIN_API notify(IMessage* message)override{
        if(!message||!message->getMessageID())return kInvalidArgument;
        if(std::strcmp(message->getMessageID(),sequenceReply)==0){
            int64 revision=0;const void* data=nullptr;uint32 size=0;SequenceStatus status{};
            auto* a=message->getAttributes();if(!a||a->getInt(sequenceRevisionField,revision)!=kResultOk||revision<=0||
                a->getBinary(sequenceStatusField,data,size)!=kResultOk||!data||size!=sizeof(status))return kResultFalse;
            std::memcpy(&status,data,size);data=nullptr;size=0;
            if(a->getBinary(sequenceDocumentField,data,size)!=kResultOk){data=nullptr;size=0;}
            return sequenceClient_.receive(uint64_t(revision),data,size,status)?kResultOk:kResultFalse;
        }
        if(std::strcmp(message->getMessageID(),outputReply)==0){
            const void* bytes=nullptr;uint32 size=0;
            if(!message->getAttributes()||message->getAttributes()->getBinary(outputField,bytes,size)!=kResultOk||
               !bytes||size!=sizeof(OutputReply))return kResultFalse;
            OutputReply payload{};std::memcpy(&payload,bytes,size);
            return editorOutput_.receive(payload,outputNowMs())?kResultOk:kResultFalse;
        }
        if(std::strcmp(message->getMessageID(),memoryReply)==0){
            const void* bytes=nullptr;uint32 size=0;
            if(!message->getAttributes()||message->getAttributes()->getBinary(memoryField,bytes,size)!=kResultOk||
               !memoryInbox_.receive(bytes,size))return kResultFalse;
            int64 stamp=0,page=0;
            if(message->getAttributes()&&message->getAttributes()->getInt(navigationPageField,stamp)==kResultOk&&
               message->getAttributes()->getInt(navigationPageValueField,page)==kResultOk&&
               stamp>0&&uint64_t(stamp)<(uint64_t(1)<<48)&&page>=0&&page<sketchPages){
                const uint64_t next=(uint64_t(stamp)<<16)|uint64_t(page);
                auto old=receivedNavigationPage_.load();
                while((old>>16)<uint64_t(stamp)&&!receivedNavigationPage_.compare_exchange_weak(old,next)){}
            }
            return kResultOk;
        }
        if(std::strcmp(message->getMessageID(),feedbackReply)!=0)return EditController::notify(message);
        const void* data=nullptr;uint32 size=0;
        if(!message->getAttributes()||message->getAttributes()->getBinary(feedbackField,data,size)!=kResultOk||
           !data||size!=sizeof(FeedbackFrame))return kResultFalse;
        FeedbackFrame frame{};std::memcpy(&frame,data,size);
        if(!frame.valid())return kResultFalse;
        // Non-audio connection point; serialize host message delivery.
        std::lock_guard<std::mutex> guard(feedbackWriter_);
        editorFeedback_.publish(frame);return kResultOk;
    }
    IPlugView* PLUGIN_API createView(FIDString name)override{
        if(name&&std::strcmp(name,ViewType::kEditor)==0){
            sequenceClient_.poll=[this]{pollSequence();};
            sequenceClient_.edit=[this](seq::EditCommand c){return editSequence(c);};
            sequenceClient_.transport=[this](SequenceCommand c){return transportSequence(c);};
            return new PixelEditor(this,*editorMemory_,editorRevision_,editorPreferences_,editorFeedback_,editorOutput_,editorMeta_,sequenceClient_,
                [this]{pollEditor();},[this](const MemoryCommand& cmd){editMemory(cmd);},
                [this](const AuditionCommand& cmd){return sendAudition(cmd);},
                [this](const EditorModel::Edits& edits){applyPreset(edits);});
        }
        return nullptr;
    }
#endif
    static FUnknown* create(void*){return static_cast<IEditController*>(new Controller);}
    tresult PLUGIN_API getMidiControllerAssignment(int32 bus,int16 ch,CtrlNumber cc,ParamID& id)override{
        if(bus!=0||ch<0||ch>=16)return kResultFalse;
        for(unsigned i=0;i<ccCount;++i)if(cc==ccNumbers[i]){id=ccFirst+ch*ccCount+i;return kResultTrue;}
        return kResultFalse;
    }
    OBJ_METHODS(Controller,EditController)
    DEFINE_INTERFACES
        DEF_INTERFACE(IMidiMapping)
    END_DEFINE_INTERFACES(EditController)
    REFCOUNT_METHODS(EditController)
    tresult PLUGIN_API initialize(FUnknown* context) override{
        auto rc=EditController::initialize(context);if(rc!=kResultOk)return rc;
        parameters.addParameter(STR16("Bypass"),nullptr,1,0,
                                ParameterInfo::kCanAutomate|ParameterInfo::kIsBypass,bypassId);
        auto* p=new StringListParameter(STR16("Chord"),chordId);
        for(auto& c:mpk225::kChords){
            String128 name{};unsigned i=0;
            while(c.name[i]&&i<127){name[i]=static_cast<TChar>(c.name[i]);++i;}
            p->appendString(name);
        }
        parameters.addParameter(p);
        auto add=[&](ParamID id,const TChar* title,const char* const* labels,unsigned count){
            auto* list=new StringListParameter(title,id);
            for(unsigned n=0;n<count;++n){
                String128 name{};
                unsigned i=0;
                while(labels[n][i]&&i<127){name[i]=static_cast<TChar>(labels[n][i]);++i;}
                list->appendString(name);
            }
            list->getInfo().defaultNormalizedValue=double(fieldValue(newConfig,id))/fields[id].max;
            list->setNormalized(list->getInfo().defaultNormalizedValue);
            parameters.addParameter(list);
        };
        const char* modes[]={"FREE (fixed shape)","SMART"};
        const char* keys[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        const char* colours[]={"Triads","7ths","9ths","11ths / 13ths"};
        const char* ranges[]={"In key","In key + spice","Anything"};
        const char* styles[]={"Close","Drop 2 and 4","Wide","Voice leading","Drop 2","Rootless","Original"};
        const char* layouts[]={"All keys","White keys"};
        add(modeId,STR16("Mode"),modes,2);
        add(tonicId,STR16("Key"),keys,12);
        add(scaleId,STR16("Scale"),mpk225::kScaleLongNames,fields[scaleId].max+1);
        add(colourId,STR16("Extensions"),colours,4);
        add(rangeId,STR16("Range"),ranges,3);
        add(styleId,STR16("Voicing"),styles,7);
        add(layoutId,STR16("Keys"),layouts,2);
        const char* leads[]={"Off","I","II","III","IV","V","VI","VII","VIII","IX","X"};
        add(leadId,STR16("Lead to"),leads,11);
        // Generic host controls are a temporary editing route. The custom
        // editor will expose just the current candidate list for each key.
        for(unsigned degree=0;degree<12;++degree){
            char title[40];std::snprintf(title,sizeof(title),"Choice tonic + %u",degree);
            String128 name{};
            for(unsigned j=0;title[j];++j)name[j]=static_cast<TChar>(title[j]);
            auto* list=new StringListParameter(name,choiceFirst+degree);
            list->appendString(STR16("Automatic"));
            for(unsigned type=0;type<static_cast<unsigned>(mpk225::ChordType::Count);++type)
                for(unsigned offset=0;offset<12;++offset){
                    char label[100];
                    std::snprintf(label,sizeof(label),"%s (root +%u from bass)",mpk225::kChords[type].name,offset);
                    String128 text{};
                    for(unsigned j=0;label[j];++j)text[j]=static_cast<TChar>(label[j]);
                    list->appendString(text);
                }
            parameters.addParameter(list);
        }
        auto* sketch=new StringListParameter(STR16("Sketch playback"),sketchModeId);
        sketch->appendString(STR16("Off"));sketch->appendString(STR16("On"));
        parameters.addParameter(sketch);
        auto* starts=new StringListParameter(STR16("Sketch first MIDI key"),sketchStartId);
        for(unsigned i=0;i<sketchStartCount();++i){
            char text[32];std::snprintf(text,sizeof(text),"MIDI note %u",startForIndex(i));
            String128 name{};for(unsigned j=0;text[j];++j)name[j]=static_cast<TChar>(text[j]);
            starts->appendString(name);
        }
        starts->getInfo().defaultNormalizedValue=double(startIndex(60))/(sketchStartCount()-1);
        starts->setNormalized(starts->getInfo().defaultNormalizedValue);
        parameters.addParameter(starts);
        parameters.addParameter(STR16("Sketch page (0-based)"),nullptr,sketchPages-1,0,ParameterInfo::kCanAutomate,sketchPageId);
        auto perfList=[&](unsigned i,const TChar* title,const char* const* names,unsigned count){
            auto* list=new StringListParameter(title,perfFirst+i);
            for(unsigned n=0;n<count;++n){
                String128 text{};for(unsigned j=0;names[n][j]&&j<127;++j)text[j]=static_cast<TChar>(names[n][j]);
                list->appendString(text);
            }
            list->getInfo().defaultNormalizedValue=double(perfValue(newPerformance,i))/perfFields[i].max;
            list->setNormalized(list->getInfo().defaultNormalizedValue);
            parameters.addParameter(list);
        };
        const char* toggle[]={"Off","On"},*direction[]={"Up","Down","Alternate"},*length[]={"Ring","One step"};
        const char* rates[]={"Velocity","2 ms","3 ms","5 ms","8 ms","10 ms","15 ms","20 ms","30 ms","40 ms","50 ms","75 ms","100 ms","150 ms","200 ms","300 ms","500 ms","750 ms","1000 ms","1500 ms","2000 ms"};
        perfList(0,STR16("Strum"),toggle,2);perfList(1,STR16("Strum direction"),direction,3);
        perfList(2,STR16("Strum length"),length,2);perfList(3,STR16("Strum rate"),rates,21);
        std::array<const char*,kNoteValueCount> noteValues{};
        for(unsigned i=0;i<noteValues.size();++i)noteValues[i]=kNoteValues[i].list;
        perfList(4,STR16("Host tempo sync"),toggle,2);
        perfList(5,STR16("Strum note value"),noteValues.data(),unsigned(noteValues.size()));
        perfList(6,STR16("Humanize"),toggle,2);perfList(7,STR16("Latch"),toggle,2);
        perfList(8,STR16("Bass"),toggle,2);
        const char* channels[]={"1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16","Same"};
        perfList(9,STR16("Bass channel"),channels,17);
        const char* freeModes[]={"Fixed (legacy)","Voiced"};
        perfList(10,STR16("FREE voicing mode"),freeModes,2);
        perfList(11,STR16("Snap to key"),toggle,2);
        const char* ccNames[]={"Sustain","Mod wheel","Pitch bend","Channel pressure","All sound off","Reset controllers","All notes off"};
        for(unsigned ch=0;ch<16;++ch)for(unsigned i=0;i<ccCount;++i){
            char label[64];std::snprintf(label,sizeof(label),"%s ch %u",ccNames[i],ch+1);
            String128 title{};for(unsigned j=0;label[j];++j)title[j]=static_cast<TChar>(label[j]);
            parameters.addParameter(title,nullptr,0,i==2?.5:0.,ParameterInfo::kCanAutomate,ccFirst+ch*ccCount+i);
        }
        const TChar* actionNames[]={STR16("PIN LAST (trigger)"),STR16("UNDO PIN (trigger)"),STR16("ADD TO SKETCH (trigger)"),
            STR16("UNDO SKETCH (trigger)"),STR16("REDO SKETCH (trigger)"),STR16("PANIC (trigger)"),STR16("PAGE LEFT (trigger)"),STR16("PAGE RIGHT (trigger)"),STR16("PLAY PREVIOUS (hold)"),STR16("PLAY NEXT (hold)"),STR16("CHORDS ON/OFF (trigger)")};
        for(unsigned i=0;i<actionCount;++i)
            parameters.addParameter(actionNames[i],nullptr,1,0.,ParameterInfo::kCanAutomate,actionFirst+i);
        return kResultOk;
    }
    tresult PLUGIN_API setComponentState(IBStream* stream) override{
        MusicalState state{};auto memory=std::make_unique<MusicalMemory>();
        if(!readState(stream,state,*memory))return kResultFalse;
        for(unsigned i=0;i<paramCount;++i)
            setParamNormalized(i,double(paramValue(state,i))/paramMax(i));
#ifdef LEIA_PIXEL_EDITOR
        sequenceClient_.reset();*editorMemory_=*memory;editorMeta_={};memoryInbox_.discard();pendingEdit_=pendingAction_=0;
        ++editorRevision_;
#endif
        return kResultOk;
    }
};
}
BEGIN_FACTORY_DEF("Phaos","https://github.com/Phaos2000","")
DEF_CLASS2(INLINE_UID_FROM_FUID(leia::plugin::processorId),PClassInfo::kManyInstances,
    kVstAudioEffectClass,"Leia",0,"Instrument|Tools","0.1.0",kVstVersionString,leia::plugin::Processor::create)
DEF_CLASS2(INLINE_UID_FROM_FUID(leia::plugin::controllerId),PClassInfo::kManyInstances,
    kVstComponentControllerClass,"Leia Controller",0,"","0.1.0",kVstVersionString,leia::plugin::Controller::create)
END_FACTORY
