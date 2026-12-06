#pragma once
// Single producer (control), single consumer (audio). No vector copies,
// locks, deletion or refcounting occur on the consumer.
#include "SequencePlaybackPlan.h"
#include <atomic>
#include <cmath>
#include <climits>
namespace leia::seq {
class PlanMailbox {
    struct Slot{std::atomic<bool> free{true};PlaybackPlan plan;};
    std::array<Slot,4> slots_;
    std::atomic<int> mail_{-1};
    std::atomic<uint64_t> publishedStructure_{0};
    int active_=-1,pending_=-1;
    void release(int i)noexcept{if(i>=0)slots_[i].free.store(true,std::memory_order_release);}
    void collect()noexcept{int i=mail_.exchange(-1,std::memory_order_acq_rel);if(i>=0){release(pending_);pending_=i;}}
    void adopt()noexcept{if(pending_>=0){int old=active_;active_=pending_;pending_=-1;release(old);}}
public:
    static_assert(std::atomic<int>::is_always_lock_free&&std::atomic<bool>::is_always_lock_free);
    bool publish(PlaybackPlan&& plan){
        for(int i=0;i<int(slots_.size());++i){bool free=true;
            if(!slots_[i].free.compare_exchange_strong(free,false,std::memory_order_acquire,std::memory_order_relaxed))continue;
            const auto structure=plan.structure;slots_[i].plan=std::move(plan);release(mail_.exchange(i,std::memory_order_acq_rel));publishedStructure_.store(structure,std::memory_order_release);return true;}
        return false;
    }
    const PlaybackPlan* current()const noexcept{return active_>=0?&slots_[active_].plan:nullptr;}
    bool pendingStructure()const noexcept{return active_>=0&&slots_[active_].plan.structure!=publishedStructure_.load(std::memory_order_acquire);}
    void boundary()noexcept{collect();adopt();}
    void onset()noexcept{collect();if(pending_>=0&&(active_<0||slots_[active_].plan.structure==slots_[pending_].plan.structure))adopt();}
    // Only after producer and consumer are quiescent.
    void shutdown()noexcept{release(mail_.exchange(-1,std::memory_order_acq_rel));release(active_);release(pending_);active_=pending_=-1;}
};
enum class Scope:uint8_t {None,Sequence,Arrangement};
class Transport {
    PlanMailbox& plans_;
    Scope scope_=Scope::None;
    Id sequence_=0,occurrence_=0;
    uint32_t repeat_=0;size_t onset_=0,playingStep_=capacity;
    Range pass_{};
    Tick origin_=0,end_=0,release_=0;
    bool held_=false,running_=false;
    long double segmentBase_=0,rate_=0,blockStart_=0;
    uint64_t segmentFrames_=0;int frames_=0;
    const CompiledSequence* sequence()const noexcept{
        const auto* p=plans_.current();if(!p)return nullptr;auto i=p->sequenceIndex(sequence_);return i<p->sequences.size()?&p->sequences[i]:nullptr;
    }
    bool enter(Id id,Range range,Tick origin,Tick seek)noexcept{
        sequence_=id;pass_=range;origin_=origin;playingStep_=capacity;
        const auto* s=sequence();if(!s||!range.valid()||!add(origin,range.end-range.start,end_))return false;
        onset_=size_t(std::lower_bound(s->onsets.begin(),s->onsets.end(),seek)-s->onsets.begin());return true;
    }
    bool arrangementPass(size_t row,uint32_t repeat,Tick origin,Tick seek=0)noexcept{
        const auto* p=plans_.current();if(!p||row>=p->arrangement.size())return false;
        auto& o=p->arrangement[row];if(repeat>=o.repeats)return false;
        occurrence_=o.id;repeat_=repeat;const auto& s=p->sequences[o.sequenceIndex];
        return enter(s.id,s.length,origin,std::max(seek,s.length.start));
    }
    long double phase()const noexcept{return segmentBase_+static_cast<long double>(segmentFrames_)*rate_;}
    void resetPhase(Tick position)noexcept{segmentBase_=static_cast<long double>(position);segmentFrames_=0;blockStart_=segmentBase_;}
    int frame(Tick tick)const noexcept{
        if(!(rate_>0))return INT_MAX;
        long double f=std::ceil((static_cast<long double>(tick)-blockStart_)/rate_-1e-8L);
        return f<=0?0:f>=INT_MAX?INT_MAX:int(f);
    }
    bool transition()noexcept{
        auto oldId=sequence_,oldOccurrence=occurrence_;auto completed=uint64_t(repeat_)+1;auto nextOrigin=end_;
        plans_.boundary();const auto* p=plans_.current();if(!p)return false;
        if(scope_==Scope::Sequence){
            auto index=p->sequenceIndex(oldId);if(index==p->sequences.size())return false;
            const auto& s=p->sequences[index];return s.loopOn&&enter(s.id,s.loop,nextOrigin,s.loop.start);
        }
        auto row=p->occurrenceById(oldOccurrence);if(row==p->arrangement.size())return false;
        if(completed<p->arrangement[row].repeats)return arrangementPass(row,uint32_t(completed),nextOrigin);
        if(++row>=p->arrangement.size()){if(!p->arrangementLoop)return false;row=0;}
        return arrangementPass(row,0,nextOrigin);
    }
    void disarm()noexcept{scope_=Scope::None;running_=false;held_=false;playingStep_=capacity;}
public:
    explicit Transport(PlanMailbox& p):plans_(p){}
    bool armed()const noexcept{return scope_!=Scope::None;}
    bool pendingStructure()const noexcept{return armed()&&plans_.pendingStructure();}
    bool running()const noexcept{return running_;}
    Id sequenceId()const noexcept{return sequence_;}
    Id occurrenceId()const noexcept{return occurrence_;}
    uint32_t repeat()const noexcept{return repeat_;}
    Scope scope()const noexcept{return scope_;}
    size_t playingStep()const noexcept{return playingStep_;}
    // Consumer-only: next musical transition in frames at the last valid rate.
    // Standalone arms its existing one-shot wake only when a transition is due.
    long double tickPosition()const noexcept{return phase();}
    int nextDelayFrames()const noexcept{
        if(!armed()||!running_||!(rate_>0))return INT_MAX;
        const auto* s=sequence();if(!s)return 0;
        Tick next=end_;
        if(onset_<s->onsets.size()&&s->onsets[onset_]>=pass_.start&&s->onsets[onset_]<pass_.end)
            next=std::min(next,origin_+(s->onsets[onset_]-pass_.start));
        if(held_)next=std::min(next,release_);
        const auto f=std::ceil((static_cast<long double>(next)-phase())/rate_-1e-8L);
        return f<=0?0:f>=INT_MAX?INT_MAX:int(f);
    }
    template<class Release>
    void stop(int at,Release&& release)noexcept{if(held_)release(at);disarm();}
    // Must be called on consumer, between blocks. New scope explicitly stops
    // old owned notes; no autoplay merely because document was restored.
    template<class Release>
    bool start(Scope scope,Id sequenceId,Release&& release)noexcept{
        stop(0,release);plans_.boundary();const auto* p=plans_.current();if(!p)return false;
        scope_=scope;resetPhase(0);bool ok=false;
        if(scope==Scope::Sequence){
            auto i=p->sequenceIndex(sequenceId);if(i<p->sequences.size()){auto& s=p->sequences[i];
                Range r=s.length;if(s.loopOn)r.end=s.loop.end;occurrence_=0;repeat_=0;ok=enter(s.id,r,0,r.start);}
        }else if(scope==Scope::Arrangement)ok=arrangementPass(0,0,0);
        if(!ok)disarm();return ok;
    }
    // An absolute seek in the selected scope. No chase of historical onsets.
    template<class Release>
    bool seek(Tick position,Release&& release)noexcept{
        if(!armed())return false;if(held_)release(0);held_=false;
        plans_.boundary();const auto* p=plans_.current();if(!p){disarm();return false;}bool ok=false;
        if(scope_==Scope::Arrangement){
            if(p->arrangementLoop&&p->duration)position%=p->duration;
            Position pos;if(p->locate(position,pos)){auto& row=p->arrangement[pos.occurrence];ok=arrangementPass(pos.occurrence,pos.repeat,row.start+Tick(pos.repeat)*row.passLength,pos.inSequence);}
        }else{
            auto i=p->sequenceIndex(sequence_);if(i<p->sequences.size()){auto& s=p->sequences[i];Range r=s.length;if(s.loopOn)r.end=s.loop.end;
                const Tick len=r.end-r.start;if(position>=len&&s.loopOn){position=len+(position-len)%(s.loop.end-s.loop.start);ok=enter(s.id,s.loop,len,s.loop.start+position-len);}
                else if(position<len)ok=enter(s.id,r,0,r.start+position);}
        }
        if(!ok){disarm();return false;}resetPhase(position);return true;
    }
    // Clock validity comes from the INTERNAL / HOST / MIDI adapter. Invalid
    // external clock releases once, pauses phase, and never extrapolates forever.
    template<class Release>
    bool beginBlock(int frames,double sampleRate,double tempo,bool valid,Release&& release)noexcept{
        frames_=0;
        if(!armed()||frames<=0)return false;
        if(!valid||!std::isfinite(sampleRate)||!std::isfinite(tempo)||sampleRate<1||sampleRate>1000000||tempo<1||tempo>1000){
            if(held_)release(0);held_=false;running_=false;return false;
        }
        const long double next=static_cast<long double>(tempo)*ppq/(60.L*sampleRate);
        if(!(next>0)||!std::isfinite(next)){if(held_)release(0);held_=false;running_=false;return false;}
        if(next!=rate_){segmentBase_=phase();segmentFrames_=0;rate_=next;}
        blockStart_=phase();frames_=frames;running_=true;return true;
    }
    // Caller merges this with the native router and existing MIDI/automation
    // timeline. Before each event drain router pending through offset-1;
    // release wins ties, including a strum note scheduled at the gate.
    template<class Before,class Release,class Trigger>
    void dispatchThrough(int offset,Before&& before,Release&& release,Trigger&& trigger)noexcept{
        if(!running_||!armed()||frames_<=0)return;offset=std::min(offset,frames_-1);
        while(armed()){
            const auto* s=sequence();if(!s){stop(0,release);break;}
            Tick next=end_;enum Kind{Pass,ReleaseNote,Onset}kind=Pass;
            if(onset_<s->onsets.size()&&s->onsets[onset_]>=pass_.start&&s->onsets[onset_]<pass_.end){
                Tick t=origin_+(s->onsets[onset_]-pass_.start);if(t<next){next=t;kind=Onset;}}
            if(held_&&release_<=next){next=release_;kind=ReleaseNote;}
            const int at=frame(next);if(at>offset)break;
            before(at);
            if(kind==ReleaseNote){release(at);held_=false;continue;}
            if(kind==Pass){if(held_){release(at);held_=false;}if(!transition()){disarm();break;}continue;}
            const Tick local=s->onsets[onset_];plans_.onset();s=sequence();
            if(!s){stop(at,release);break;}
            // Structural generation unchanged: same authored onset index,
            // even after an unmute/rest change.
            playingStep_=size_t(s->firstOrdinal)+onset_;++onset_;const auto i=s->atOrAfter(local);
            if(i<s->attacks.size()&&s->attacks[i].onset==local){
                auto a=s->attacks[i];a.release=std::min(a.release,pass_.end);
                if(held_)release(at);held_=true;
                release_=origin_+(std::min(a.release,pass_.end)-pass_.start);trigger(at,a);
            }
        }
    }
    void finishBlock()noexcept{
        if(frames_>0){if(uint64_t(frames_)>UINT64_MAX-segmentFrames_){segmentBase_=phase();segmentFrames_=0;}segmentFrames_+=uint64_t(frames_);}
        frames_=0;
    }
};
} // namespace leia::seq
