#pragma once
// Control-thread authored sequencer model. Independent of editor, route and clock.
// The immutable shared nodes are NOT audio-thread ownership objects.
#include "ChordMemory.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace leia::seq {
using Id = uint64_t;
using Tick = uint64_t;
constexpr Tick ppq = 960;
constexpr size_t capacity = ChordMemory::kMaxItems;
inline bool add(Tick a, Tick b, Tick& out) noexcept {
    if (b > std::numeric_limits<Tick>::max()-a) return false;
    out=a+b; return true;
}
struct Range { Tick start=0, end=4*4*ppq; bool valid()const noexcept{return start<end;} };
struct Meter {
    unsigned beats=4, denominator=4;
    bool valid()const noexcept {return beats && beats<=255 && denominator && denominator<=128 && !(denominator&(denominator-1)) && (4*ppq)%denominator==0;}
    Tick bar()const noexcept {return valid()?Tick(beats)*(4*ppq/denominator):0;}
};
struct Chord {
    std::array<uint8_t,6> notes{}, velocities{};
    std::array<char,25> name{};
    uint8_t count=0;
    bool valid()const noexcept {
        if (count>notes.size()||name.back()!=0) return false;
        bool ended=false;
        for(char c:name){if(!c){ended=true;continue;} if(ended||!count||static_cast<unsigned char>(c)<32||c==127||c=='|')return false;}
        for(size_t n=0;n<notes.size();++n){if(n>=count){if(notes[n]||velocities[n])return false;continue;}
            if(notes[n]>127||!velocities[n]||velocities[n]>127)return false;
            for(size_t j=0;j<n;++j)if(notes[n]==notes[j])return false;}
        return true;
    }
    static Chord fromMemory(const MemoryItem& item){
        Chord c; if(!item.valid())return c; c.count=item.count;
        std::copy_n(item.notes,item.count,c.notes.begin());std::copy_n(item.velocity,item.count,c.velocities.begin());
        std::copy(item.name.begin(),item.name.end(),c.name.begin());return c;
    }
    MemoryItem memory()const {MemoryItem m;if(!count||!valid())return m;m.count=count;
        std::copy_n(notes.begin(),count,m.notes);std::copy_n(velocities.begin(),count,m.velocity);m.name=name.data();return m;}
    unsigned peak()const noexcept {unsigned v=0;for(size_t i=0;i<count;++i)v=std::max(v,unsigned(velocities[i]));return v;}
};
struct Step {
    Chord chord{};Tick span=ppq;uint8_t peak=0, gate=100;bool mute=false;
    // peak=0 means captured velocity. Rest has count=0, but still consumes span.
    bool valid()const noexcept{return span&&peak<=127&&gate<=100&&chord.valid();}
    unsigned velocity(size_t note)const noexcept {
        if(note>=chord.count)return 0;
        const unsigned v=chord.velocities[note], p=chord.peak();
        return peak?std::max(1u,(v*peak+p/2)/p):v;
    }
};
struct Sequence {
    Id id=0;std::string name;Meter meter{};Tick defaultSpan=ppq;
    Range length{},loop{};unsigned barPreset=4;bool autoLength=true,loopOn=false;
    std::vector<Step> steps;
    bool content(Tick& total)const noexcept {total=0;for(const auto& s:steps)if(!s.valid()||!add(total,s.span,total))return false;return true;}
    bool valid()const {
        Tick n=0;return id&&name.size()<=24&&memoryName(name)==name&&meter.valid()&&defaultSpan&&steps.size()<=capacity&&length.valid()&&loop.valid()&&loop.start>=length.start&&loop.end<=length.end&&content(n)&&(!autoLength||n<=length.end)&&(!barPreset||(length.start==0&&length.end==Tick(barPreset)*meter.bar()));
    }
    void clampLoop()noexcept {loop.start=std::clamp(loop.start,length.start,length.end-1);loop.end=std::clamp(loop.end,loop.start+1,length.end);}
    bool grow()noexcept {
        Tick n=0;if(!content(n))return false;if(!autoLength||n<=length.end)return true;
        const bool whole=loop.start==length.start&&loop.end==length.end;
        const Tick bar=meter.bar(), rem=n%bar;if(rem&&!add(n,bar-rem,n))return false;
        length.end=n;barPreset=0;if(whole)loop=length;clampLoop();return true;
    }
    bool setLength(Range r,unsigned bars=0)noexcept{
        if(!r.valid())return false;const bool whole=loop.start==length.start&&loop.end==length.end;
        length=r;barPreset=bars;autoLength=false;if(whole)loop=r;clampLoop();return true;
    }
};
struct Occurrence {Id id=0,sequence=0;uint32_t repeats=1;};
struct State {
    std::vector<std::shared_ptr<const Sequence>> pool;
    std::vector<Occurrence> arrangement;
    Id edit=0;bool arrangementLoop=false;uint64_t mainCursor=0; // control-only, not serialized
    const Sequence* find(Id id)const noexcept{for(const auto& s:pool)if(s->id==id)return s.get();return nullptr;}
    bool duration(Tick& total)const noexcept{
        total=0;for(const auto& row:arrangement){auto s=find(row.sequence);if(!s||!row.repeats)return false;
            auto n=s->length.end-s->length.start;if(n>std::numeric_limits<Tick>::max()/row.repeats||!add(total,n*row.repeats,total))return false;}return true;
    }
};
class Document {
    State state_;std::deque<State> undo_,redo_;Id next_=1;uint64_t revision_=1,structure_=1;
    void commit(State&& s,bool structural=true){undo_.push_back(std::move(state_));if(undo_.size()>ChordMemory::kUndoDepth)undo_.pop_front();state_=std::move(s);redo_.clear();++revision_;if(structural)++structure_;}
    template<class F> bool editSequence(Id id,uint64_t revision,F f,bool structural=true){
        if(revision!=revision_)return false;State draft=state_;
        for(auto& node:draft.pool)if(node->id==id){auto s=std::make_shared<Sequence>(*node);if(!f(*s)||!s->grow()||!s->valid())return false;node=std::move(s);
            Tick total;if(!draft.duration(total))return false;commit(std::move(draft),structural);return true;}return false;
    }
    template<class T> static bool move(std::vector<T>& list,size_t from,size_t to){
        if(from>=list.size()||to>=list.size()||from==to)return false;
        if(from<to)std::rotate(list.begin()+from,list.begin()+from+1,list.begin()+to+1);
        else std::rotate(list.begin()+to,list.begin()+from,list.begin()+from+1);return true;
    }
public:
    Document(){auto s=std::make_shared<Sequence>();s->id=next_++;state_.edit=s->id;state_.pool.push_back(std::move(s));}
    const State& state()const noexcept{return state_;}uint64_t revision()const noexcept{return revision_;}uint64_t structure()const noexcept{return structure_;}
    Id nextId()const noexcept{return next_;}
    bool canUndo()const noexcept{return !undo_.empty();}
    bool canRedo()const noexcept{return !redo_.empty();}
    void setMainCursor(uint64_t cursor)noexcept{const auto* s=state_.find(state_.edit);state_.mainCursor=s?std::min<uint64_t>(cursor,s->steps.size()):0;}
    bool clearAll(Id id){return editSequence(id,revision_,[](Sequence& s){if(s.steps.empty())return false;s.steps.clear();return true;});}
    bool restore(State draft,Id next){
        if(!next||draft.pool.empty())return false;
        std::vector<Id> ids;ids.reserve(draft.pool.size()+draft.arrangement.size());
        for(const auto& s:draft.pool){if(!s||!s->valid()||s->id>=next)return false;ids.push_back(s->id);}
        for(const auto& o:draft.arrangement){if(!o.id||o.id>=next)return false;ids.push_back(o.id);}
        std::sort(ids.begin(),ids.end());if(std::adjacent_find(ids.begin(),ids.end())!=ids.end())return false;
        Tick total;if(!draft.find(draft.edit)||!draft.duration(total))return false;
        state_=std::move(draft);next_=next;undo_.clear();redo_.clear();++revision_;++structure_;return true;
    }
    bool select(Id id){if(!state_.find(id)||state_.edit==id)return false;state_.edit=id;state_.mainCursor=0;++revision_;return true;}
    // Legacy migration preserves note order and individual velocities. No transport/history is restored.
    bool importLegacy(const ChordMemory& memory){
        State draft;auto s=std::make_shared<Sequence>();s->id=1;for(const auto& item:memory.items()){auto c=Chord::fromMemory(item);if(!c.count)return false;s->steps.push_back({c});}
        if(!s->grow()||!s->valid())return false;draft.edit=s->id;draft.pool.push_back(std::move(s));next_=2;state_=std::move(draft);undo_.clear();redo_.clear();++revision_;++structure_;return true;
    }
    Id create(Id duplicate=0){
        if(next_==std::numeric_limits<Id>::max())return 0;auto old=state_.find(duplicate);if(duplicate&&!old)return 0;
        auto s=old?std::make_shared<Sequence>(*old):std::make_shared<Sequence>();s->id=next_;
        State draft=state_;draft.pool.push_back(s);draft.edit=s->id;commit(std::move(draft));return next_++;
    }
    bool eraseSequence(Id id,bool removeReferences=false){
        if(state_.pool.size()==1||!state_.find(id))return false;State d=state_;
        const auto ref=[&](const Occurrence& o){return o.sequence==id;};
        if(!removeReferences&&std::any_of(d.arrangement.begin(),d.arrangement.end(),ref))return false;
        d.arrangement.erase(std::remove_if(d.arrangement.begin(),d.arrangement.end(),ref),d.arrangement.end());
        d.pool.erase(std::remove_if(d.pool.begin(),d.pool.end(),[&](const auto& s){return s->id==id;}),d.pool.end());if(d.edit==id)d.edit=d.pool.front()->id;commit(std::move(d));return true;
    }
    bool rename(Id id,const std::string& name){return editSequence(id,revision_,[&](Sequence& s){auto n=memoryName(name);if(n==s.name)return false;s.name=std::move(n);return true;},false);}
    bool append(Id id,Chord chord){return editSequence(id,revision_,[&](Sequence& s){if(s.steps.size()==capacity||!chord.valid())return false;s.steps.push_back({chord,s.defaultSpan});return true;});}
    enum class Drop {Insert,FillOrExtend,Replace};
    bool drop(Id id,size_t index,Chord chord,Drop how,uint64_t revision){const auto* old=state_.find(id);const bool structural=!old||index>=old->steps.size()||how==Drop::Insert;return editSequence(id,revision,[&](Sequence& s){
        if(index>=capacity||!chord.count||!chord.valid())return false;
        if(how==Drop::Replace||(how==Drop::FillOrExtend&&index<s.steps.size())){if(index>=s.steps.size()||(how==Drop::FillOrExtend&&s.steps[index].chord.count))return false;s.steps[index].chord=chord;return true;}
        if(s.steps.size()==capacity)return false;if(how==Drop::Insert){if(index>s.steps.size())return false;s.steps.insert(s.steps.begin()+index,Step{chord,s.defaultSpan});}
        else{while(s.steps.size()<index)s.steps.push_back({{},s.defaultSpan});s.steps.push_back({chord,s.defaultSpan});}return true;},structural);}
    bool insertRest(Id id,size_t index,uint64_t revision){return editSequence(id,revision,[&](Sequence& s){if(index>=capacity||s.steps.size()==capacity)return false;if(index>=s.steps.size())s.steps.resize(index+1,Step{{},s.defaultSpan});else s.steps.insert(s.steps.begin()+index,Step{{},s.defaultSpan});return true;});}
    bool arrangementLoop(bool on){if(state_.arrangementLoop==on)return false;State d=state_;d.arrangementLoop=on;commit(std::move(d));return true;}
    bool clear(Id id,size_t index,bool remove){return editSequence(id,revision_,[&](Sequence& s){if(index>=s.steps.size())return false;if(remove)s.steps.erase(s.steps.begin()+index);else s.steps[index].chord={};return true;},remove);}
    bool moveStep(Id id,size_t from,size_t to,uint64_t revision){return editSequence(id,revision,[&](Sequence& s){return move(s.steps,from,to);});}
    bool timing(Id id,size_t index,Tick span,unsigned gate,unsigned peak,bool mute){const auto* old=state_.find(id);const bool structural=!old||index>=old->steps.size()||old->steps[index].span!=span;return editSequence(id,revision_,[&](Sequence& s){if(index>=s.steps.size()||!span||gate>100||peak>127)return false;auto& t=s.steps[index];t.span=span;t.gate=uint8_t(gate);t.peak=uint8_t(peak);t.mute=mute;return true;},structural);}
    bool length(Id id,Range r){return editSequence(id,revision_,[&](Sequence& s){return s.setLength(r);});}
    bool bars(Id id,unsigned bars){return editSequence(id,revision_,[&](Sequence& s){if(bars!=1&&bars!=2&&bars!=4&&bars!=8&&bars!=16&&bars!=32&&bars!=64)return false;return s.setLength({0,Tick(bars)*s.meter.bar()},bars);});}
    bool loop(Id id,Range r,bool on){return editSequence(id,revision_,[&](Sequence& s){if(!r.valid()||r.start<s.length.start||r.end>s.length.end)return false;s.loop=r;s.loopOn=on;return true;});}
    bool automatic(Id id,bool on){return editSequence(id,revision_,[&](Sequence& s){s.autoLength=on;return true;});}
    bool meter(Id id,Meter m){return editSequence(id,revision_,[&](Sequence& s){if(!m.valid())return false;bool whole=s.loop.start==s.length.start&&s.loop.end==s.length.end;s.meter=m;if(s.barPreset){s.length={0,Tick(s.barPreset)*m.bar()};if(whole)s.loop=s.length;s.clampLoop();}return true;});}
    bool defaultSpan(Id id,Tick span){return editSequence(id,revision_,[&](Sequence& s){if(!span)return false;s.defaultSpan=span;return true;});}
    Id insertOccurrence(Id sequence,size_t index,uint32_t repeats=1){if(!state_.find(sequence)||index>state_.arrangement.size()||!repeats||next_==std::numeric_limits<Id>::max())return 0;State d=state_;d.arrangement.insert(d.arrangement.begin()+index,{next_,sequence,repeats});Tick total;if(!d.duration(total))return 0;commit(std::move(d));return next_++;}
    bool retarget(Id occurrence,Id sequence){if(!state_.find(sequence))return false;State d=state_;for(auto& row:d.arrangement)if(row.id==occurrence){row.sequence=sequence;Tick total;if(!d.duration(total))return false;commit(std::move(d));return true;}return false;}
    bool repeats(Id occurrence,uint32_t count){if(!count)return false;State d=state_;for(auto& row:d.arrangement)if(row.id==occurrence){row.repeats=count;Tick total;if(!d.duration(total))return false;commit(std::move(d));return true;}return false;}
    bool reorderPool(size_t from,size_t to){State d=state_;if(!move(d.pool,from,to))return false;commit(std::move(d));return true;}
    bool reorderArrangement(size_t from,size_t to){State d=state_;if(!move(d.arrangement,from,to))return false;commit(std::move(d));return true;}
    bool removeOccurrence(Id id){State d=state_;auto i=std::find_if(d.arrangement.begin(),d.arrangement.end(),[&](auto& x){return x.id==id;});if(i==d.arrangement.end())return false;d.arrangement.erase(i);commit(std::move(d));return true;}
    bool independent(Id occurrence){if(next_==std::numeric_limits<Id>::max())return false;State d=state_;for(auto& row:d.arrangement)if(row.id==occurrence){auto s=std::make_shared<Sequence>(*d.find(row.sequence));s->id=next_;d.pool.push_back(s);row.sequence=next_;commit(std::move(d));++next_;return true;}return false;}
    bool undo(){if(undo_.empty())return false;redo_.push_back(std::move(state_));state_=std::move(undo_.back());undo_.pop_back();++revision_;++structure_;return true;}
    bool redo(){if(redo_.empty())return false;undo_.push_back(std::move(state_));state_=std::move(redo_.back());redo_.pop_back();++revision_;++structure_;return true;}
};
} // namespace leia::seq
