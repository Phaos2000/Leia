#pragma once
// Allocation-free host note ownership. Each trigger captures its actual output
// channel/pitch list; references are shared across all source channels.
#include "ChordEngine.h"
#include "ChordFamilies.h"
#include "SmartDefaults.h"
#include "MusicalMemory.h"
#include "Performance.h"
#include "Feedback.h"
#include "Audition.h"
#include "SmartChordDisplay.h"
#include <array>
#include <cstdint>

namespace leia::plugin {
class NoteRouter {
public:
    static constexpr unsigned channelCount=16,keyCount=128,maxOwners=8;
    struct Output{int offset;uint8_t channel,pitch,velocity;bool on;};
    NoteRouter()noexcept{pendingPosition_.fill(noPending);}
    void setChord(mpk225::ChordType c)noexcept{
        if(static_cast<unsigned>(c)<static_cast<unsigned>(mpk225::ChordType::Count)&&chord_!=c){
            chord_=c;if(!smart_.smart)previous_={};
        }
    }
    mpk225::ChordType chord()const noexcept{return chord_;}
    void setFreeVoicing(bool enabled,bool snap)noexcept{
        if(freeVoiced_!=enabled||snap_!=snap)previous_={};
        freeVoiced_=enabled;snap_=snap;
    }
    template<class Emit>
    void setBypass(bool v,int at,Emit&& emit)noexcept{
        if(bypass_==v)return;
        if(v){stopSequence(at,emit);cancelGenerated(at,emit);}
        bypass_=v;previous_={};feedbackDirty_=true;
    }
    // Preserve independent raw notes, and keep retired input IDs until their
    // physical releases so a later attack of the same pitch is not cut off.
    template<class Emit>
    void cancelGenerated(int at,Emit&& emit)noexcept{
        stopAudition(at,emit);
        for(unsigned c=0;c<channelCount;++c)forOccupied(c,[&](unsigned k){
            auto& key=keys_[c][k];
            if(key.raw)return;
            releaseVoices(c,k,at,emit);
            key.retired=key.count;updateFeedbackKey(c,k);
        });
        previous_={};altDown_={};feedbackDirty_=true;
    }
    bool bypass()const noexcept{return bypass_;}
    bool sketchActive()const noexcept{return sketchMode_&&!bypass_;}
    void setSmartConfig(const SmartConfig& c)noexcept{
        const auto& a=smart_.settings;const auto& b=c.settings;
        if(a.tonic!=b.tonic||a.scale!=b.scale)smartKeySpeller_=mpk225::makeSpeller(b.tonic,b.scale);
        if(a.tonic!=b.tonic||a.scale!=b.scale||smart_.smart!=c.smart||smart_.layout!=c.layout)previous_={};
        if(a.tonic!=b.tonic||a.scale!=b.scale||smart_.layout!=c.layout)feedbackDirty_=true;smart_=c;
    }
    void setMemory(const MusicalMemory* mem,bool sketch,unsigned start,unsigned page)noexcept{
        if(memory_!=mem||sketchMode_!=sketch||start_!=start||page_!=page)feedbackDirty_=true;
        memory_=mem;sketchMode_=sketch;start_=start;page_=page;
    }
    void setupClock(double rate)noexcept{clock_.setup(rate);}
    void setTempo(double bpm)noexcept{clock_.tempo(bpm);}
    void finishBlock(int samples)noexcept{clock_.finish(samples);}
    const Capture& lastCapture()const noexcept{return feedback_.last;}
    const Capture& lastHarmony()const noexcept{return feedback_.trail[0];}
    void clearFeedback()noexcept{++feedback_.sequence;feedback_.last={};feedback_.trail={};feedbackDirty_=true;}
    void publishFeedback(FeedbackBank& bank,bool outputFailed=false)noexcept{
        if(outputFailed){feedback_.last={};feedback_.trail={};feedbackDirty_=true;}
        if(!feedbackDirty_)return;
        uint64_t mask=0;
        bool playing=activeCount_!=0;
        const auto pageStart=page_*sketchCells;
        // Visit occupied keys only. Output activity is independent of input
        // occupancy (audition, split bass and delayed strum all use it).
        for(unsigned c=0;c<channelCount;++c)for(unsigned word=0;word<2;++word){
            auto pitches=feedbackKeys_[c][word];
            if(!pitches)continue;
            playing=true;
            if(bypass_)continue;
            while(pitches){
                const unsigned k=word*64+lowBit(pitches);
                pitches&=pitches-1;
                const auto& key=keys_[c][k];
                if(!sketchMode_){
                    const auto t=mpk225::SmartChordMap::layoutKey(smart_.settings,smart_.layout,static_cast<uint8_t>(k));
                    mask|=uint64_t(1)<<(t%12);
                }else if(key.held()&&memory_&&key.sketchItem>=pageStart&&
                   key.sketchItem<pageStart+sketchCells&&key.sketchItem<memory_->size){
                    const auto& stored=memory_->sketch[key.sketchItem];
                    bool same=stored.count==key.voiceCount;
                    for(unsigned i=0;same&&i<stored.count;++i)same=key.voices[i].pitch==stored.notes[i];
                    if(same)mask|=uint64_t(1)<<(14+key.sketchItem-pageStart);
                }
            }
        }
        feedback_.status=mask|(playing?4096:0)|(auditionToken_?8192:0);bank.publish(feedback_);feedbackDirty_=false;
    }
    template<class Emit>
    void setPerformance(const Performance& next,int offset,Emit&& emit)noexcept{
        if(perf_.bassChannel!=next.bassChannel)panic(offset,emit);
        if(perf_.strum!=next.strum){clearPending();altDown_={};}
        if(perf_.latch&&!next.latch){
            for(unsigned c=0;c<channelCount;++c)forOccupied(c,[&](unsigned k){
                auto& key=keys_[c][k];
                if(!key.latched)return;
                key.latched=false;
                if(!key.held()&&!key.sustained)releaseVoices(c,k,offset,emit);
            });
        }
        perf_=next;
    }
    // Audition owns independent references, including when a generated or
    // sustained note shares the pitch. Never routes through chord/strum logic.
    template<class Emit>
    void stopAudition(int at,Emit&& emit)noexcept{
        if(!auditionToken_)return;
        for(unsigned i=0;i<audition_.count();++i){
            const unsigned n=audition_.note(i);
            if(--refs_[0][n]==0){
                cancel(0,n);
                if(active_[0][n])output(0,n,0,false,at,emit);
            }
        }
        audition_={};auditionToken_=auditionDeadline_=0;feedbackDirty_=true;
    }
    template<class Emit>
    void audition(const AuditionCommand& cmd,int at,Emit&& emit,bool persistent=false)noexcept{
        if(cmd.action==0){if(!cmd.token||cmd.token==auditionToken_)stopAudition(at,emit);return;}
        if(cmd.action==2){
            if(cmd.token&&cmd.token==auditionToken_)auditionDeadline_=clock_.at(at)+clock_.samples(2000);
            return;
        }
        if(cmd.action!=1||!cmd.token||!cmd.capture.valid())return;
        stopAudition(at,emit);
        audition_=cmd.capture;auditionToken_=cmd.token;auditionDeadline_=persistent?UINT64_MAX:clock_.at(at)+clock_.samples(2000);
        for(unsigned i=0;i<audition_.count();++i){
            const unsigned n=audition_.note(i);
            ++refs_[0][n];
            if(!active_[0][n])output(0,n,uint8_t(audition_.velocity(i)),true,at,emit);
        }
        // Mode 5 is a heard (not played) chord. It is capturable for STORE,
        // but cannot pollute the played history or FITS NEXT base.
        ++feedback_.sequence;feedback_.last=audition_;
        feedback_.last.info=(feedback_.last.info&~(uint64_t(7)<<28))|(uint64_t(5)<<28);
        feedbackDirty_=true;
    }
    // Sequencer voices are independent of manual keys, audition and source
    // strum queues. Only emitted attacks acquire a reference. Gate/transport
    // stop cancels un-emitted strum notes before releasing owned references.
    template<class Emit>
    void stopSequence(int at,Emit&& emit)noexcept{
        for(unsigned i=0;i<sequenceCount_;++i)releaseSequenceVoice(i,at,emit);
        sequenceCount_=sequenceNext_=0;
    }
    template<class Emit>
    bool startSequence(const uint8_t* notes,const uint8_t* velocity,unsigned count,unsigned channel,int at,Emit&& emit)noexcept{
        if(!notes||!velocity||!count||count>sequenceVoices_.size()||channel>=channelCount)return false;
        for(unsigned i=0;i<count;++i){
            if(notes[i]>=keyCount||!velocity[i]||velocity[i]>127)return false;
            for(unsigned j=0;j<i;++j)if(notes[j]==notes[i])return false;
        }
        stopSequence(at,emit);
        if(bypass_)return false;
        sequenceChannel_=uint8_t(channel);sequenceCount_=uint8_t(count);
        unsigned peak=1;
        for(unsigned i=0;i<count;++i){
            sequenceVoices_[i]={0,notes[i],velocity[i],false};
            peak=std::max(peak,unsigned(velocity[i]));
        }
        if(perf_.strum){
            std::sort(sequenceVoices_.begin(),sequenceVoices_.begin()+count,[](const auto& a,const auto& b){return a.pitch<b.pitch;});
            bool down=perf_.direction==1;
            if(perf_.direction==2){down=sequenceDown_;sequenceDown_=!sequenceDown_;}
            if(down)std::reverse(sequenceVoices_.begin(),sequenceVoices_.begin()+count);
        }
        const auto base=clock_.at(at);
        const auto gap=perf_.strum?clock_.gap(perf_,uint8_t(peak)):0.;
        sequenceOneStep_=perf_.strum&&perf_.oneStep;
        for(unsigned i=0;i<count;++i)sequenceVoices_[i].due=base+(i&&perf_.strum?std::max<uint64_t>(1,clock_.samples(i*gap)):0);
        while(sequenceNext_<sequenceCount_&&sequenceVoices_[sequenceNext_].due<=base)attackSequenceVoice(at,emit);
        return true;
    }
    template<class Emit>
    void expireAudition(int offset,Emit&& emit)noexcept{
        if(auditionToken_&&clock_.at(offset)>=auditionDeadline_)stopAudition(offset,emit);
    }
    template<class Emit>
    void advance(int offset,Emit&& emit)noexcept{
        const auto until=clock_.at(offset);

        while(pendingTotal_||sequenceNext_<sequenceCount_){
            if(sequenceNext_<sequenceCount_&&(!pendingTotal_||
                sequenceVoices_[sequenceNext_].due<=pending_[pendingHeap_[0]/keyCount][pendingHeap_[0]%keyCount].due)){
                const uint64_t due=sequenceVoices_[sequenceNext_].due;
                if(due>until)break;
                const int when=static_cast<int>(due>clock_.at(0)?due-clock_.at(0):0);
                attackSequenceVoice(when,emit);continue;
            }
            const unsigned slot=pendingHeap_[0];
            const unsigned bc=slot/keyCount,bn=slot%keyCount;
            const auto& first=pending_[bc][bn];
            if(first.due>until)break;
            const uint64_t best=first.due;
            auto p=first;cancel(bc,bn);
            const int when=static_cast<int>(best>clock_.at(0)?best-clock_.at(0):0);
            if(!refs_[bc][bn])continue;
            if(p.cut.pitch<128&&refs_[p.cut.channel][p.cut.pitch]==1&&active_[p.cut.channel][p.cut.pitch])
                output(p.cut.channel,p.cut.pitch,0,false,when,emit);
            if(!active_[bc][bn])output(bc,bn,p.velocity,true,when,emit);
        }
    }
    template<class Emit>
    bool noteOn(int channel,int pitch,int vel,int32_t id,int offset,Emit&& emit)noexcept{
        if(!valid(channel,pitch)||vel<0||vel>127)return false;
        if(!vel)return noteOff(channel,pitch,id,offset,emit);feedbackDirty_=true;
        auto& key=keys_[channel][pitch];
        if(id!=-1)for(unsigned i=0;i<key.count;++i)if(key.ids[i]==id)return true;
        if(key.count==maxOwners){
            if(id==-1&&key.rejectedAnonymous!=UINT32_MAX)++key.rejectedAnonymous;
            return false;
        }
        bool first=!key.held();
        key.ids[key.count++]=id;updateFeedbackKey(channel,pitch);
        if(!first)return true;
        const bool generated=!bypass_&&!sketchMode_;
        if(generated&&perf_.latch)releaseLatched(channel,pitch,offset,emit);
        releaseVoices(channel,pitch,offset,emit);
        key.generated=generated;key.raw=bypass_;
        mpk225::VoicedChord v{};
        uint8_t root=128,labelRoot=127,labelBass=127;mpk225::ChordType type=chord_;
        const auto target=mpk225::SmartChordMap::layoutKey(smart_.settings,smart_.layout,static_cast<uint8_t>(pitch));
        bool pinned=false;const char* label=nullptr;
        char chordName[96]{};
        if(bypass_){v.count=1;v.notes[0]=static_cast<uint8_t>(pitch);}
        else if(sketchMode_){
            int cell=sketchCell(start_,static_cast<unsigned>(pitch));
            unsigned ix=page_*sketchCells+(cell<0?0u:static_cast<unsigned>(cell));
            if(memory_&&cell>=0&&ix<memory_->size){
                const auto& stored=memory_->sketch[ix];v.count=stored.count;label=stored.name.data();
                std::copy_n(stored.notes.begin(),v.count,v.notes);
                key.sketchItem=static_cast<uint16_t>(ix);
            }
        }else if(memory_&&memory_->pins[pitch].count){
            const auto& p=memory_->pins[pitch];v.count=p.count;label=p.name.data();
            std::copy_n(p.notes.begin(),v.count,v.notes);
            previous_[channel]=v;pinned=true;
        }else if(smart_.smart){
            mpk225::ChordCandidate chosen{};
            const bool selected=defaults_.select(smart_.settings,target%12,chosen,smart_.choices[mpk225::SmartChordMap::degreeOf(smart_.settings,target%12)]);
            if(selected){
                if(chosen.root==chosen.bass)root=chosen.root; type=chosen.type;
                labelRoot=chosen.root;labelBass=chosen.bass;
                mpk225::formatCandidateName(chordName,sizeof(chordName),smartKeySpeller_,smart_.settings.scale,chosen);
            }
            v=SmartDefaults::voiceSelected(smart_,target,selected?&chosen:nullptr,previous_[channel]);
            if(!previous_[channel].count){root=128;labelRoot=labelBass=127;}
            else label=chordName;
        }else if(freeVoiced_){
            auto t=target;
            if(snap_)t=mpk225::ChordFamilies::snapToScale(t,mpk225::SmartChordMap::scaleMask(smart_.settings));
            const uint8_t lo=smart_.style==mpk225::VoicingStyle::Original?0:(t>12?static_cast<uint8_t>(t-12):0);
            const uint8_t hi=smart_.style==mpk225::VoicingStyle::Original?127:(t<99?static_cast<uint8_t>(t+28):127);
            if(mpk225::VoicingPlanner::planStyled(t%12,chord_,mpk225::VoicingPlanner::kNoBass,smart_.style,t,previous_[channel],lo,hi,v)){
                previous_[channel]=v;root=t%12;labelRoot=labelBass=root;
                mpk225::formatChordName(chordName,sizeof(chordName),root,type,root,smartKeySpeller_);
                label=chordName;
            }else{previous_[channel]={};v={};v.count=1;v.notes[0]=t;}
        }else{
            labelRoot=labelBass=static_cast<uint8_t>(pitch%12);
            const auto& def=mpk225::kChords[static_cast<unsigned>(chord_)];
            for(unsigned i=0;i<def.count;++i)if(pitch+def.semitone[i]<=127)
                v.notes[v.count++]=static_cast<uint8_t>(pitch+def.semitone[i]);
        }
        if(!v.count)return true;
        const uint8_t lowest=v.notes[0];
        if(generated&&perf_.bass&&!pinned){
            if((smart_.smart||freeVoiced_)&&smart_.style==mpk225::VoicingStyle::Rootless&&root<12&&v.notes[0]%12!=root){
                const bool six=type==mpk225::ChordType::KennyBarronMinor11||type==mpk225::ChordType::Resonance||
                    type==mpk225::ChordType::Dominant13Add11||type==mpk225::ChordType::SixNoteFourths;
                ::addRootBass(v.notes,v.count,root,six);
            }else ::addBass(v.notes,v.count);
        }
        const bool split=v.count>1&&v.notes[0]<lowest&&perf_.bassChannel<16&&perf_.bassChannel!=unsigned(channel);
        std::array<bool,6> fresh{};
        std::array<uint8_t,6> vels{};
        const bool human=generated&&perf_.humanize,strum=generated&&perf_.strum;
        for(unsigned i=0;i<v.count;++i){
            Voice voice{static_cast<uint8_t>(split&&i==0?perf_.bassChannel:unsigned(channel)),v.notes[i]};
            key.voices[key.voiceCount++]=voice;
            fresh[i]=refs_[voice.channel][voice.pitch]++==0;
            ++sourceRefs_[channel][voice.channel!=channel][voice.pitch];
            vels[i]=human?humanVelocity(static_cast<uint8_t>(vel),i+1==v.count):static_cast<uint8_t>(vel);
        }
        {
            const unsigned mode=bypass_?4u:sketchMode_?3u:pinned?2u:smart_.smart?0u:1u;
            const auto a=Capture::make(pitch,channel,target,labelRoot,labelBass,unsigned(type),mode,v.notes,vels.data(),v.count,label);
            if(a.valid()){
                ++feedback_.sequence;feedback_.last=a;
                if(generated&&(pinned||labelRoot<12)&&(!feedback_.trail[0].count()||!a.sameChord(feedback_.trail[0]))){
                    for(unsigned i=unsigned(feedback_.trail.size())-1;i>0;--i)feedback_.trail[i]=feedback_.trail[i-1];
                    feedback_.trail[0]=a;
                }
            }
        }
        if(!strum){
            bool firstAttack=true;
            for(unsigned i=0;i<v.count;++i)if(fresh[i]){
                auto n=key.voices[i];
                if(human&&!firstAttack)queue(n,channel,clock_.at(offset)+std::max<uint64_t>(1,clock_.samples(1+random(6))),vels[i],{});
                else output(n.channel,n.pitch,vels[i],true,offset,emit);
                firstAttack=false;
            }
            return true;
        }
        cancelSource(channel);
        bool down=perf_.direction==1;
        if(perf_.direction==2){
            bool other=false;
            for(unsigned k=0;k<keyCount;++k)if(k!=unsigned(pitch)&&keys_[channel][k].held()){other=true;break;}
            if(!other&&clock_.at(offset)>=lastUp_[channel]+clock_.samples(kAlternateResetMs))altDown_[channel]=false;
            down=altDown_[channel];altDown_[channel]=!altDown_[channel];
        }
        const double gap=clock_.gap(perf_,vel);unsigned step=0;Voice prev{};
        for(unsigned i=0;i<v.count;++i){
            unsigned j=down?v.count-1-i:i;auto n=key.voices[j];
            if(active_[n.channel][n.pitch]||pending_[n.channel][n.pitch].used)continue;
            if(!step)output(n.channel,n.pitch,vels[j],true,offset,emit);
            else{
                unsigned jitter=human?random(1+static_cast<unsigned>(std::clamp(gap/2.,0.,6.))):0;
                queue(n,channel,clock_.at(offset)+std::max<uint64_t>(1,clock_.samples(step*gap+jitter)),vels[j],perf_.oneStep?prev:Voice{});
            }
            ++step;prev=n;
        }
        return true;
    }
    template<class Emit>
    bool noteOff(int c,int k,int32_t id,int at,Emit&& emit)noexcept{
        if(!valid(c,k))return false;feedbackDirty_=true;
        auto& key=keys_[c][k];
        unsigned i=0;for(;i<key.count;++i)if(key.ids[i]==id)break;
        if(id==-1&&key.rejectedAnonymous){--key.rejectedAnonymous;return true;}
        if(i==key.count)return false;
        const bool retired=i<key.retired;
        for(unsigned j=i+1;j<key.count;++j)key.ids[j-1]=key.ids[j];
        --key.count;
        if(retired){--key.retired;return true;}
        if(!key.held()){
            lastUp_[c]=clock_.at(at);
            key.latched=perf_.latch&&key.generated&&!bypass_&&!sketchMode_&&key.voiceCount;
            key.sustained=sustain_[c]&&key.voiceCount;
            if(!key.latched&&!key.sustained)releaseVoices(c,k,at,emit);
            updateFeedbackKey(c,k);
        }
        return true;
    }
    template<class Emit>
    void sustain(unsigned c,bool down,int at,Emit&& emit)noexcept{
        if(c>=16||sustain_[c]==down)return;
        sustain_[c]=down;feedbackDirty_=true;
        if(!down)forOccupied(c,[&](unsigned k){
            auto& key=keys_[c][k];
            if(!key.sustained)return;
            key.sustained=false;
            if(!key.held()&&!key.latched)releaseVoices(c,k,at,emit);
        });
    }
    template<class Emit>
    void allNotesOff(unsigned c,int at,Emit&& emit)noexcept{
        if(c>=16)return;
        if(c==0)stopAudition(at,emit);
        if(c==sequenceChannel_)stopSequence(at,emit);
        for(unsigned k=0;k<keyCount;++k){
            releaseVoices(c,k,at,emit);keys_[c][k]={};
        }
        feedbackKeys_[c]={};
        feedbackDirty_=true;sustain_[c]=false;previous_[c]={};altDown_[c]=false;lastUp_[c]=clock_.at(at);
    }
    template<class Emit>
    void panic(int at,Emit&& emit)noexcept{
        // Drain in output order, independent of source/voice ownership.
        for(unsigned c=0;c<channelCount;++c)
            for(unsigned n=0;n<keyCount;++n)if(active_[c][n])output(c,n,0,false,at,emit);
        for(auto& channel:keys_)channel.fill(Key{});
        refs_={};sourceRefs_={};active_={};activeCount_=0;feedbackKeys_={};previous_={};sustain_={};clearPending();altDown_={};
        audition_={};auditionToken_=auditionDeadline_=0;
        sequenceCount_=sequenceNext_=0;sequenceDown_=false;
        lastUp_.fill(clock_.at(at));feedbackDirty_=true;
    }
    void reset()noexcept{panic(0,[](Output){});}
#ifdef LEIA_VERIFY_ROUTER_INDEX
    // Slow independent oracle for the test build, never in the audio path.
    bool feedbackIndexValid()const noexcept{
        unsigned active=0;
        for(unsigned c=0;c<channelCount;++c)for(unsigned k=0;k<keyCount;++k){
            const auto& key=keys_[c][k];
            const bool actual=(feedbackKeys_[c][k/64]&(uint64_t(1)<<(k%64)))!=0;
            if(actual!=(key.held()||key.latched||key.sustained))return false;
            if(!actual&&(key.voiceCount||key.sketchItem!=sketchCapacity))return false;
            if(active_[c][k])++active;
        }
        return active==activeCount_;
    }
#endif
private:
    struct Voice{uint8_t channel=0,pitch=128;};
    struct Key{
        std::array<int32_t,maxOwners> ids{};uint32_t rejectedAnonymous=0;
        std::array<Voice,6> voices{};
        uint16_t sketchItem=sketchCapacity;
        bool generated=false,latched=false,sustained=false,raw=false;
        uint8_t count=0,voiceCount=0,retired=0;
        unsigned held()const noexcept{return count-retired;}
    };
    static_assert(maxOwners<=UINT8_MAX&&sketchCapacity<=UINT16_MAX);
    struct Pending{uint64_t due=0,order=0;Voice cut{};uint8_t velocity=0,source=0;bool used=false;};
    std::array<std::array<Key,keyCount>,channelCount> keys_{};
    std::array<std::array<uint16_t,keyCount>,channelCount> refs_{};
    // Each source can route to its own channel and one independent bass
    // channel. Routing changes panic, so these two slots remain unambiguous.
    std::array<std::array<std::array<uint8_t,keyCount>,2>,channelCount> sourceRefs_{};
    std::array<std::array<bool,keyCount>,channelCount> active_{};
    std::array<std::array<uint64_t,2>,channelCount> feedbackKeys_{};
    unsigned activeCount_=0;
    std::array<std::array<Pending,keyCount>,channelCount> pending_{};
    // Indexed binary min-heap: slot IDs encode channel * 128 + pitch. This
    // keeps the audio-thread scheduler bounded without allocation and makes
    // arbitrary note cancellation logarithmic instead of rescanning the grid.
    static constexpr unsigned pendingCapacity=channelCount*keyCount;
    static constexpr uint16_t noPending=UINT16_MAX;
    std::array<uint16_t,pendingCapacity> pendingHeap_{};
    std::array<uint16_t,pendingCapacity> pendingPosition_{};
    // Source-indexed pitch masks let a new strum cancel only that source's
    // pending notes instead of scanning every MIDI channel and pitch.
    std::array<std::array<std::array<uint64_t,2>,channelCount>,channelCount> sourcePending_{};
    unsigned pendingHeapSize_=0;
    std::array<unsigned,channelCount> pendingCount_{};
    std::array<bool,channelCount> altDown_{},sustain_{};
    std::array<uint64_t,channelCount> lastUp_{};
    unsigned pendingTotal_=0;
    uint64_t serial_=0;uint32_t seed_=0xA341316Cu;
    Performance perf_{};PerformanceClock clock_{};
    FeedbackFrame feedback_{};
    struct SequenceVoice{uint64_t due=0;uint8_t pitch=0,velocity=0;bool held=false;};
    std::array<SequenceVoice,6> sequenceVoices_{};
    uint8_t sequenceCount_=0,sequenceNext_=0,sequenceChannel_=0;
    bool sequenceDown_=false,sequenceOneStep_=false;
    Capture audition_{};
    uint64_t auditionToken_=0,auditionDeadline_=0;
    bool feedbackDirty_=true;
    mpk225::ChordType chord_=mpk225::ChordType::Major;
    bool bypass_=false,sketchMode_=false,freeVoiced_=false,snap_=false;unsigned start_=60,page_=0;
    const MusicalMemory* memory_=nullptr;
    const SmartDefaults& defaults_=SmartDefaults::prepare();
    SmartConfig smart_{};
    mpk225::NoteSpeller smartKeySpeller_=mpk225::makeSpeller(0,mpk225::ScaleMode::Major);
    std::array<mpk225::VoicedChord,channelCount> previous_{};
    static bool valid(int c,int n)noexcept{return c>=0&&c<16&&n>=0&&n<128;}
    static unsigned lowBit(uint64_t bits)noexcept{
        // Portable C++17 bit index for a nonzero word: bounded six steps.
        unsigned n=0;
        if(!(bits&0xffffffffull)){n+=32;bits>>=32;}
        if(!(bits&0xffffull)){n+=16;bits>>=16;}
        if(!(bits&0xffull)){n+=8;bits>>=8;}
        if(!(bits&0xfull)){n+=4;bits>>=4;}
        if(!(bits&3ull)){n+=2;bits>>=2;}
        if(!(bits&1ull))++n;
        return n;
    }
    template<class Fn>
    void forOccupied(unsigned c,Fn&& fn)noexcept{
        // Copy each word before visiting: cancellation may clear its bits.
        // Ascending channel and pitch order matches the original full scan.
        for(unsigned word=0;word<2;++word){
            auto pitches=feedbackKeys_[c][word];
            while(pitches){
                const unsigned k=word*64+lowBit(pitches);
                pitches&=pitches-1;fn(k);
            }
        }
    }
    void updateFeedbackKey(unsigned c,unsigned k)noexcept{
        const auto& key=keys_[c][k];
        auto& word=feedbackKeys_[c][k/64];
        const auto bit=uint64_t(1)<<(k%64);
        if(key.held()||key.latched||key.sustained)word|=bit;else word&=~bit;
    }
    unsigned random(unsigned n)noexcept{seed_^=seed_<<13;seed_^=seed_>>17;seed_^=seed_<<5;return seed_%n;}
    uint8_t humanVelocity(uint8_t v,bool top)noexcept{
        int d=top?6+int(random(5)):int(random(11))-5;return static_cast<uint8_t>(std::clamp(int(v)+d,1,127));
    }
    static constexpr unsigned pendingSlot(unsigned c,unsigned n)noexcept{return c*keyCount+n;}
    bool pendingBefore(uint16_t a,uint16_t b)const noexcept{
        const auto& x=pending_[a/keyCount][a%keyCount];
        const auto& y=pending_[b/keyCount][b%keyCount];
        return x.due<y.due||(x.due==y.due&&x.order<y.order);
    }
    void swapPending(unsigned a,unsigned b)noexcept{
        const auto x=pendingHeap_[a],y=pendingHeap_[b];
        pendingHeap_[a]=y;pendingHeap_[b]=x;
        pendingPosition_[x]=static_cast<uint16_t>(b);pendingPosition_[y]=static_cast<uint16_t>(a);
    }
    void siftPendingUp(unsigned i)noexcept{
        while(i){const unsigned parent=(i-1)/2;if(!pendingBefore(pendingHeap_[i],pendingHeap_[parent]))break;
            swapPending(i,parent);i=parent;}
    }
    void siftPendingDown(unsigned i)noexcept{
        for(;;){const unsigned left=i*2+1;if(left>=pendingHeapSize_)break;
            const unsigned right=left+1,child=right<pendingHeapSize_&&pendingBefore(pendingHeap_[right],pendingHeap_[left])?right:left;
            if(!pendingBefore(pendingHeap_[child],pendingHeap_[i]))break;
            swapPending(i,child);i=child;}
    }
    void repairPending(unsigned i)noexcept{
        if(i&&pendingBefore(pendingHeap_[i],pendingHeap_[(i-1)/2]))siftPendingUp(i);else siftPendingDown(i);
    }
    void insertPending(uint16_t slot)noexcept{
        const unsigned i=pendingHeapSize_++;pendingHeap_[i]=slot;pendingPosition_[slot]=static_cast<uint16_t>(i);siftPendingUp(i);
    }
    void removePending(uint16_t slot)noexcept{
        const unsigned i=pendingPosition_[slot];
        if(i==noPending)return;
        pendingPosition_[slot]=noPending;
        --pendingHeapSize_;
        if(i!=pendingHeapSize_){pendingHeap_[i]=pendingHeap_[pendingHeapSize_];pendingPosition_[pendingHeap_[i]]=static_cast<uint16_t>(i);repairPending(i);}
    }
    void clearPending()noexcept{
        pending_={};pendingCount_={};sourcePending_={};pendingTotal_=pendingHeapSize_=0;
        pendingPosition_.fill(noPending);
    }
    void cancel(unsigned c,unsigned n)noexcept{
        auto& p=pending_[c][n];
        if(p.used){
            sourcePending_[p.source][c][n/64]&=~(uint64_t(1)<<(n%64));
            removePending(static_cast<uint16_t>(pendingSlot(c,n)));p.used=false;--pendingCount_[c];--pendingTotal_;
        }
    }
    void cancelSource(unsigned source)noexcept{
        if(!pendingTotal_)return;
        for(unsigned c=0;c<channelCount;++c)for(unsigned word=0;word<2;++word){
            uint64_t pitches=sourcePending_[source][c][word];
            while(pitches){
                const unsigned n=word*64+lowBit(pitches);
                const auto& p=pending_[c][n];
                // A new strum supersedes this source's previous strum, but
                // cannot cancel a pending pitch another source now owns.
                if(p.used&&p.source==source&&refs_[c][n]==sourceRefs_[source][c!=source][n])cancel(c,n);
                pitches&=pitches-1;
            }
        }
    }
    void queue(Voice n,unsigned source,uint64_t due,uint8_t vel,Voice cut)noexcept{
        const auto slot=static_cast<uint16_t>(pendingSlot(n.channel,n.pitch));
        if(!pending_[n.channel][n.pitch].used){++pendingCount_[n.channel];++pendingTotal_;}
        else{
            const auto oldSource=pending_[n.channel][n.pitch].source;
            sourcePending_[oldSource][n.channel][n.pitch/64]&=~(uint64_t(1)<<(n.pitch%64));
        }
        pending_[n.channel][n.pitch]={due,++serial_,cut,vel,static_cast<uint8_t>(source),true};
        sourcePending_[source][n.channel][n.pitch/64]|=uint64_t(1)<<(n.pitch%64);
        if(pendingPosition_[slot]==noPending)insertPending(slot);else repairPending(pendingPosition_[slot]);
    }
    template<class Emit>
    void output(unsigned c,unsigned n,uint8_t vel,bool on,int at,Emit& emit)noexcept{
        feedbackDirty_=true;
        if(active_[c][n]!=on){if(on)++activeCount_;else --activeCount_;active_[c][n]=on;}
        emit(Output{at,static_cast<uint8_t>(c),static_cast<uint8_t>(n),vel,on});
    }
    template<class Emit>
    void releaseSequenceVoice(unsigned i,int at,Emit& emit)noexcept{
        auto& v=sequenceVoices_[i];if(!v.held)return;v.held=false;
        if(--refs_[sequenceChannel_][v.pitch]==0){
            cancel(sequenceChannel_,v.pitch);
            if(active_[sequenceChannel_][v.pitch])output(sequenceChannel_,v.pitch,0,false,at,emit);
        }
    }
    template<class Emit>
    void attackSequenceVoice(int at,Emit& emit)noexcept{
        const unsigned i=sequenceNext_++;
        if(sequenceOneStep_&&i)releaseSequenceVoice(i-1,at,emit);
        auto& v=sequenceVoices_[i];v.held=true;++refs_[sequenceChannel_][v.pitch];
        if(!active_[sequenceChannel_][v.pitch])output(sequenceChannel_,v.pitch,v.velocity,true,at,emit);
    }
    template<class Emit>
    void releaseVoices(unsigned c,unsigned k,int at,Emit& emit)noexcept{
        auto& key=keys_[c][k];
        for(unsigned i=0;i<key.voiceCount;++i){
            auto v=key.voices[i];
            --sourceRefs_[c][v.channel!=c][v.pitch];
            if(--refs_[v.channel][v.pitch]==0){
                cancel(v.channel,v.pitch);
                if(active_[v.channel][v.pitch])output(v.channel,v.pitch,0,false,at,emit);
            }
        }
        key.voiceCount=0;key.sketchItem=sketchCapacity;key.latched=key.sustained=false;
        updateFeedbackKey(c,k);
    }
    template<class Emit>
    void releaseLatched(unsigned c,int except,int at,Emit& emit)noexcept{
        forOccupied(c,[&](unsigned k){
            auto& key=keys_[c][k];
            if(int(k)==except||!key.latched)return;
            key.latched=false;
            if(!key.sustained&&!key.held())releaseVoices(c,k,at,emit);
        });
    }
};
}
