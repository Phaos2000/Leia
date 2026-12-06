#pragma once
// Immutable playback data: control thread compiles, audio thread only reads.
// No authoring strings, shared_ptr ownership, repeat expansion, or refcounting
// is needed in a callback. Publication and MIDI ownership belong to adapters.
#include "SequenceDocument.h"
namespace leia::seq {
struct Attack {
    Tick onset=0,release=0;
    uint32_t ordinal=0;
    uint8_t count=0;
    std::array<uint8_t,6> notes{},velocity{};
};
struct CompiledSequence {
    Id id=0;Range length{},loop{};bool loopOn=false;
    std::vector<Attack> attacks;
    uint32_t firstOrdinal=0;
    std::vector<Tick> onsets; // includes rests and mutes; stable across parameter-only revisions
    size_t atOrAfter(Tick t)const noexcept {
        return size_t(std::lower_bound(attacks.begin(),attacks.end(),t,[](const Attack& a,Tick tick){return a.onset<tick;})-attacks.begin());
    }
};
struct CompiledOccurrence {
    Id id=0;size_t sequenceIndex=0;uint32_t repeats=0;Tick start=0,end=0,passLength=0;
};
struct Position {
    size_t occurrence=0;uint32_t repeat=0;Tick inSequence=0;
};
struct PlaybackPlan {
    uint64_t revision=0,structure=0;bool arrangementLoop=false;
    std::vector<CompiledSequence> sequences; // sorted stable ID
    std::vector<CompiledOccurrence> arrangement; // ordered
    std::vector<std::pair<Id,size_t>> occurrenceIndex; // sorted stable ID
    Tick duration=0;
    size_t sequenceIndex(Id id)const noexcept {
        auto at=std::lower_bound(sequences.begin(),sequences.end(),id,[](const CompiledSequence& s,Id i){return s.id<i;});
        return at!=sequences.end()&&at->id==id?size_t(at-sequences.begin()):sequences.size();
    }
    size_t occurrenceById(Id id)const noexcept {
        auto at=std::lower_bound(occurrenceIndex.begin(),occurrenceIndex.end(),id,[](const auto& row,Id i){return row.first<i;});
        return at!=occurrenceIndex.end()&&at->first==id?at->second:arrangement.size();
    }
    bool locate(Tick t,Position& pos)const noexcept {
        if(t>=duration)return false;
        auto at=std::upper_bound(arrangement.begin(),arrangement.end(),t,[](Tick tick,const auto& o){return tick<o.end;});
        if(at==arrangement.end())return false;
        const Tick offset=t-at->start;
        pos={size_t(at-arrangement.begin()),uint32_t(offset/at->passLength),sequences[at->sequenceIndex].length.start+offset%at->passLength};
        return true;
    }
};
inline bool compilePlaybackPlan(const Document& document,PlaybackPlan& target){
    PlaybackPlan plan;auto& state=document.state();plan.revision=document.revision();plan.structure=document.structure();plan.arrangementLoop=state.arrangementLoop;
    for(const auto& seq:state.pool){
        if(!seq->valid())return false;
        CompiledSequence compiled;compiled.id=seq->id;compiled.length=seq->length;compiled.loop=seq->loop;compiled.loopOn=seq->loopOn;
        Tick t=0;uint32_t ordinal=0;
        for(const auto& step:seq->steps){
            Tick next;if(!add(t,step.span,next))return false;
            if(t>=seq->length.start&&t<seq->length.end){if(compiled.onsets.empty())compiled.firstOrdinal=ordinal;compiled.onsets.push_back(t);}
            // No historical onset chase: retain only attacks starting inside LENGTH.
            if(t>=seq->length.start&&t<seq->length.end&&!step.mute&&step.chord.count&&step.gate){
                Tick gate=(step.span/100)*step.gate+(step.span%100)*step.gate/100;
                gate=std::max<Tick>(1,gate);
                Attack a;a.onset=t;a.release=std::min(seq->length.end,t+gate);a.ordinal=ordinal;a.count=step.chord.count;
                for(size_t i=0;i<a.count;++i){a.notes[i]=step.chord.notes[i];a.velocity[i]=uint8_t(step.velocity(i));}
                compiled.attacks.push_back(a);
            }
            t=next;++ordinal;
        }
        plan.sequences.push_back(std::move(compiled));
    }
    std::sort(plan.sequences.begin(),plan.sequences.end(),[](const auto& a,const auto& b){return a.id<b.id;});
    for(const auto& occurrence:state.arrangement){
        const auto index=plan.sequenceIndex(occurrence.sequence);if(index==plan.sequences.size()||!occurrence.repeats)return false;
        const auto r=plan.sequences[index].length;const auto duration=r.end-r.start;
        Tick end;if(duration>std::numeric_limits<Tick>::max()/occurrence.repeats||!add(plan.duration,duration*occurrence.repeats,end))return false;
        plan.occurrenceIndex.push_back({occurrence.id,plan.arrangement.size()});
        plan.arrangement.push_back({occurrence.id,index,occurrence.repeats,plan.duration,end,duration});plan.duration=end;
    }
    std::sort(plan.occurrenceIndex.begin(),plan.occurrenceIndex.end());
    target=std::move(plan);return true;
}
// A single pass, half-open. Adapter owns transport and chooses boundaries.
// Gate release wins at equal ticks. A callback receives a copied attack before
// the plan may be replaced, and can cancel pending strum at release. Cursor
// never owns a plan; its index is valid only for the pinned immutable snapshot.
class PassCursor {
    size_t next_=0;Tick release_=0;bool active_=false;
public:
    void seek(const CompiledSequence& seq,Tick t)noexcept {next_=seq.atOrAfter(t);active_=false;release_=0;}
    template<class Release>
    void clear(Tick at,Release&& release)noexcept {if(active_){release(at);active_=false;}}
    template<class Release,class Trigger>
    bool advance(const CompiledSequence& seq,Range pass,Tick end,Release&& release,Trigger&& trigger)noexcept {
        if(!pass.valid()||end>pass.end)return false;
        while(true){
            const bool due=next_<seq.attacks.size()&&seq.attacks[next_].onset<end&&seq.attacks[next_].onset<pass.end;
            // At the pass end release held notes even though new attacks are excluded.
            if(active_&&(release_<end||(end==pass.end&&release_==end))&&(!due||release_<=seq.attacks[next_].onset)){
                release(release_);active_=false;continue;
            }
            if(!due)break;
            const auto& a=seq.attacks[next_++];
            if(a.onset<pass.start)continue;
            if(active_){release(a.onset);active_=false;}
            release_=std::min(a.release,pass.end);trigger(a);active_=true;
        }
        return true;
    }
};
} // namespace leia::seq
