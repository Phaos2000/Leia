// Stable, instance-local chord ownership. Payloads are immutable after insertion.
// Bank records survive unassignment and removal of sketch occurrences.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

template<class Item, class Traits>
class SharedChordBank {
public:
    using Id = uint32_t;
    static constexpr size_t maxRecords = 12288; // 9999 legacy steps + 128 legacy keys + headroom
    static constexpr size_t maxSteps = 9999;
    static constexpr size_t maxHistory = 64;
    static constexpr size_t maxHistoryBytes = 8u*1024u*1024u;
    struct Record { Id id; Item item; };
    struct Step { Id id, record; };
    struct State {
        std::vector<Record> records;
        std::array<Id,128> keys{};
        std::vector<Step> steps;
        Id nextRecord = 1, nextStep = 1;
    };
    enum class DeletePolicy { UnreferencedOnly, Cascade };
    struct Usage { unsigned keys=0, steps=0; };
private:
    State state_;
    std::vector<State> undo_, redo_;
    uint64_t revision_ = 1;

    static const Record* find(const State& s, Id id) {
        if (!id) return nullptr;
        const auto it = std::lower_bound(s.records.begin(),s.records.end(),id,
            [](const Record& r, Id v){return r.id < v;});
        return it != s.records.end() && it->id == id ? &*it : nullptr;
    }
    static Id fresh(Id& next) {
        if (!next || next == std::numeric_limits<Id>::max()) return 0;
        return next++;
    }
    static Id insertRecord(State& s,const Item& item,bool reuse) {
        if (!Traits::valid(item)) return 0;
        if (reuse) for (const auto& r:s.records) if (Traits::equal(r.item,item)) return r.id;
        if (s.records.size() >= maxRecords) return 0;
        const Id id=fresh(s.nextRecord);
        if(id) s.records.push_back({id,item});
        return id;
    }
    static Id insertStep(State& s,Id record,size_t at) {
        if(at>s.steps.size() || s.steps.size()>=maxSteps || !find(s,record)) return 0;
        const Id id=fresh(s.nextStep);
        if(id) s.steps.insert(s.steps.begin()+at,Step{id,record});
        return id;
    }
    static void push(std::vector<State>& history,const State& state) {
        history.push_back(state);
        size_t bytes=0;
        for(const auto& x:history)bytes+=sizeof(State)+x.records.size()*(sizeof(Record)+24)+x.steps.size()*sizeof(Step);
        while(history.size()>1&&(history.size()>maxHistory||bytes>maxHistoryBytes)){
            const auto& x=history.front();
            bytes-=sizeof(State)+x.records.size()*(sizeof(Record)+24)+x.steps.size()*sizeof(Step);
            history.erase(history.begin());
        }
    }
    void commit(State&& s) {
        push(undo_,state_);
        redo_.clear();
        state_=std::move(s);
        ++revision_;
    }
    bool swapHistory(std::vector<State>& from,std::vector<State>& to) {
        if(from.empty())return false;
        push(to,state_);
        auto next=std::move(from.back());from.pop_back();
        // Never reuse an identity after undo on the same document.
        next.nextRecord=std::max(next.nextRecord,state_.nextRecord);
        next.nextStep=std::max(next.nextStep,state_.nextStep);
        state_=std::move(next);++revision_;return true;
    }
    static size_t stepIndex(const State& s,Id id) {
        for(size_t i=0;i<s.steps.size();++i)if(s.steps[i].id==id)return i;
        return s.steps.size();
    }
public:
    const State& state()const{return state_;}
    uint64_t revision()const{return revision_;}
    const Record* record(Id id)const{return find(state_,id);}
    const Record* assigned(unsigned key)const{return key<128?record(state_.keys[key]):nullptr;}
    const Record* occurrence(Id id)const{
        const auto i=stepIndex(state_,id);
        return i<state_.steps.size()?record(state_.steps[i].record):nullptr;
    }
    Usage usage(Id id)const{
        Usage u{};
        if(!record(id))return u;
        for(Id k:state_.keys)u.keys+=k==id;
        for(const auto& o:state_.steps)u.steps+=o.record==id;
        return u;
    }
    // True when a capture of `item` can succeed: it is already a record, or a new record fits.
    static bool canCapture(const State& s,const Item& item) {
        if(!Traits::valid(item))return false;
        for(const auto& r:s.records)if(Traits::equal(r.item,item))return true;
        return hasRoom(s);
    }
    static bool hasRoom(const State& s){
        return s.records.size()<maxRecords&&s.nextRecord&&s.nextRecord!=std::numeric_limits<Id>::max();
    }
    bool canCapture(const Item& item)const{return canCapture(state_,item);}
    static bool validState(const State& s) {
        // An exhausted id counter needs ~4 billion creations; treat it as damage,
        // because every later capture would fail.
        constexpr Id idLimit=std::numeric_limits<Id>::max();
        if(s.records.size()>maxRecords||s.steps.size()>maxSteps||!s.nextRecord||!s.nextStep||
           s.nextRecord==idLimit||s.nextStep==idLimit)return false;
        Id last=0;
        for(const auto& r:s.records){
            if(!r.id||r.id<=last||r.id>=s.nextRecord||!Traits::valid(r.item))return false;
            last=r.id;
        }
        for(Id id:s.keys)if(id){
            const auto* r=find(s,id);
            if(!r||!Traits::assignable(r->item))return false;
        }
        std::vector<Id> ids;
        ids.reserve(s.steps.size());
        for(const auto& o:s.steps){
            if(!o.id||o.id>=s.nextStep||!find(s,o.record))return false;
            ids.push_back(o.id);
        }
        std::sort(ids.begin(),ids.end());
        return std::adjacent_find(ids.begin(),ids.end())==ids.end();
    }
    bool restore(State next) {
        if(!validState(next))return false;
        state_=std::move(next);undo_.clear();redo_.clear();++revision_;return true;
    }
    // Legacy migration deliberately preserves separate records, even when equal.
    // Empty key slots are represented by a null pointer in the source array.
    static bool migrate(const std::array<const Item*,128>& keys,const std::vector<Item>& sketch,State& out) {
        if(sketch.size()>maxSteps)return false;
        State s;
        s.records.reserve(128+sketch.size());
        s.steps.reserve(sketch.size());
        for(unsigned k=0;k<128;++k)if(keys[k]){
            if(!Traits::assignable(*keys[k]))return false;
            const Id id=insertRecord(s,*keys[k],false);
            if(!id)return false;
            s.keys[k]=id;
        }
        for(const auto& item:sketch){
            const Id id=insertRecord(s,item,false);
            if(!id||!insertStep(s,id,s.steps.size()))return false;
        }
        if(!validState(s))return false;
        out=std::move(s);return true;
    }
    Id store(const Item& item){
        State s=state_;
        const Id id=insertRecord(s,item,true);
        if(!id)return 0;
        if(s.records.size()!=state_.records.size())commit(std::move(s));
        return id;
    }
    // Compare expected target ID to prevent replacing an assignment that changed
    // while the context picker was open. Zero means the target must be empty.
    bool assign(unsigned key,Id recordId,Id expected){
        if(key>=128||state_.keys[key]!=expected||recordId==expected)return false;
        const auto* r=record(recordId);
        if(!r||!Traits::assignable(r->item))return false;
        State s=state_;s.keys[key]=recordId;commit(std::move(s));return true;
    }
    Id captureAndAssign(unsigned key,const Item& item,Id expected){
        if(key>=128||state_.keys[key]!=expected||!Traits::assignable(item))return 0;
        State s=state_;const Id id=insertRecord(s,item,true);
        if(!id)return 0;
        if(id==expected)return id; // exact no-op
        s.keys[key]=id;commit(std::move(s));return id;
    }
    bool unassign(unsigned key,Id expected){
        if(key>=128||!expected||state_.keys[key]!=expected)return false;
        State s=state_;s.keys[key]=0;commit(std::move(s));return true;
    }
    Id append(Id recordId){
        State s=state_;const Id id=insertStep(s,recordId,s.steps.size());
        if(id)commit(std::move(s));
        return id;
    }
    Id captureAndAppend(const Item& item){
        State s=state_;const Id recordId=insertRecord(s,item,true);
        const Id id=insertStep(s,recordId,s.steps.size());
        if(id)commit(std::move(s));
        return id;
    }
    Id captureAndInsert(const Item& item,size_t at){
        if(at>state_.steps.size())return 0;
        State s=state_;const Id recordId=insertRecord(s,item,true);
        const Id id=insertStep(s,recordId,at);
        if(id)commit(std::move(s));
        return id;
    }
    bool captureAndReplace(Id occurrenceId,const Item& item){
        const auto i=stepIndex(state_,occurrenceId);
        if(i>=state_.steps.size()||!Traits::valid(item))return false;
        if(Traits::equal(record(state_.steps[i].record)->item,item))return false;
        State s=state_;const Id id=insertRecord(s,item,true);
        if(!id)return false;
        s.steps[i].record=id;commit(std::move(s));return true;
    }
    const State* undoState()const{return undo_.empty()?nullptr:&undo_.back();}
    bool remove(Id occurrenceId){
        const auto i=stepIndex(state_,occurrenceId);
        if(i==state_.steps.size())return false;
        State s=state_;s.steps.erase(s.steps.begin()+i);commit(std::move(s));return true;
    }
    bool move(Id occurrenceId,size_t to){
        const auto i=stepIndex(state_,occurrenceId);
        if(i>=state_.steps.size()||to>=state_.steps.size()||i==to)return false;
        State s=state_;const auto step=s.steps[i];s.steps.erase(s.steps.begin()+i);
        s.steps.insert(s.steps.begin()+to,step);commit(std::move(s));return true;
    }
    bool clearAssignments(){
        if(std::none_of(state_.keys.begin(),state_.keys.end(),[](Id id){return id!=0;}))return false;
        State s=state_;s.keys={};commit(std::move(s));return true;
    }
    bool clearSketch(){
        if(state_.steps.empty())return false;
        State s=state_;s.steps.clear();commit(std::move(s));return true;
    }
    bool eraseRecord(Id id,DeletePolicy policy=DeletePolicy::UnreferencedOnly){
        if(!record(id))return false;
        const auto u=usage(id);
        if(policy==DeletePolicy::UnreferencedOnly&&(u.keys||u.steps))return false;
        State s=state_;
        for(Id& k:s.keys)if(k==id)k=0;
        s.steps.erase(std::remove_if(s.steps.begin(),s.steps.end(),[id](const Step& o){return o.record==id;}),s.steps.end());
        s.records.erase(std::remove_if(s.records.begin(),s.records.end(),[id](const Record& r){return r.id==id;}),s.records.end());
        commit(std::move(s));return true;
    }
    // Compact versioned encoding of the complete owning graph, including
    // unreferenced cards and stable relation IDs. Undo is deliberately transient.
    std::vector<uint8_t> encode()const{
        std::vector<uint8_t> out{'L','B','N','K',1,0,0,0};
        auto put=[&](Id v){for(unsigned i=0;i<4;++i)out.push_back(uint8_t(v>>(8*i)));};
        put(Id(state_.records.size()));put(Id(state_.steps.size()));
        put(state_.nextRecord);put(state_.nextStep);
        for(Id id:state_.keys)put(id);
        for(const auto& r:state_.records){
            put(r.id);
            auto bytes=Traits::encode(r.item);
            put(Id(bytes.size()));out.insert(out.end(),bytes.begin(),bytes.end());
        }
        for(const auto& o:state_.steps){put(o.id);put(o.record);}
        return out;
    }
    bool decode(const uint8_t* bytes,size_t size){
        if(!bytes||size<24+128*4||size>2u*1024u*1024u)return false;
        const uint8_t magic[]={'L','B','N','K',1,0,0,0};
        if(!std::equal(magic,magic+8,bytes))return false;
        size_t pos=8;
        auto get=[&](Id& v){
            if(size-pos<4)return false;
            v=0;for(unsigned i=0;i<4;++i)v|=Id(bytes[pos++])<<(8*i);
            return true;
        };
        State s;Id records=0,steps=0;
        if(!get(records)||!get(steps)||records>maxRecords||steps>maxSteps||
           !get(s.nextRecord)||!get(s.nextStep))return false;
        for(Id& id:s.keys)if(!get(id))return false;
        s.records.reserve(records);s.steps.reserve(steps);
        for(Id i=0;i<records;++i){
            Id id=0,n=0;Item item{};
            if(!get(id)||!get(n)||n>size-pos||n>256||!Traits::decode(bytes+pos,n,item))return false;
            pos+=n;s.records.push_back({id,std::move(item)});
        }
        for(Id i=0;i<steps;++i){Step o{};if(!get(o.id)||!get(o.record))return false;s.steps.push_back(o);}
        return pos==size&&restore(std::move(s));
    }
    bool undo(){return swapHistory(undo_,redo_);}
    bool redo(){return swapHistory(redo_,undo_);}
    bool canUndo()const{return !undo_.empty();}
    bool canRedo()const{return !redo_.empty();}
};
