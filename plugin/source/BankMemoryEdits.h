#pragma once
// One authoritative graph on the non-audio writer. MusicalMemory is a projection,
// never an independent edit source. Legacy command numbers remain unchanged.
#include "MemoryEdits.h"
#include "ChordBankModel.h"
namespace leia::plugin {
class BankMemoryEdits {
    PluginChordBank bank_;
    MemoryMeta meta_{1,0,0,0,0};
    using Id=PluginChordBank::Id;
    Id selected()const{
        return meta_.cursor&&meta_.cursor<=bank_.state().steps.size()
            ?bank_.state().steps[size_t(meta_.cursor-1)].id:0;
    }
    void retainSelection(Id id,unsigned fallback){
        const auto& steps=bank_.state().steps;
        for(size_t i=0;i<steps.size();++i)if(steps[i].id==id){meta_.cursor=i+1;return;}
        meta_.cursor=std::min<size_t>(fallback,steps.size());
    }
    void refresh(){
        meta_.flags=(bank_.canUndo()?1u:0u)|(bank_.canRedo()?2u:0u);
        meta_.undoLow=meta_.undoHigh=0;
        // The legacy per-key undo control must never undo an unrelated edit.
        // Expose it only when the newest edit changed exactly one key and
        // did not change the sketch relationships.
        const auto* prev=bank_.undoState();
        if(!prev)return;
        const auto& now=bank_.state();
        if(prev->steps.size()!=now.steps.size())return;
        for(size_t i=0;i<now.steps.size();++i)
            if(prev->steps[i].id!=now.steps[i].id||prev->steps[i].record!=now.steps[i].record)return;
        unsigned changed=128;
        for(unsigned k=0;k<128;++k)if(prev->keys[k]!=now.keys[k]){
            if(changed!=128)return;
            changed=k;
        }
        if(changed<128)(changed<64?meta_.undoLow:meta_.undoHigh)=uint64_t(1)<<(changed%64);
    }
public:
    const MemoryMeta& meta()const noexcept{return meta_;}
    const PluginChordBank& bank()const noexcept{return bank_;}
    void syncCursor(unsigned cursor)noexcept{meta_.cursor=std::min<size_t>(cursor,bank_.state().steps.size());}
    bool select(unsigned index,const MusicalMemory&)noexcept{
        if(index>=bank_.state().steps.size())return false;
        meta_.cursor=index+1;return true;
    }
    bool restored(PluginChordBank::State state,MusicalMemory& m){
        PluginChordBank next;
        if(!next.restore(std::move(state))||!projectPluginBank(next,m))return false;
        bank_=std::move(next);++meta_.revision;meta_.cursor=0;refresh();return true;
    }
    bool apply(MusicalMemory& m,const MemoryCommand& cmd){
        if(cmd.revision!=meta_.revision)return false;
        const auto action=static_cast<MemAction>(cmd.action);
        const bool bankAction=action>=MemAction::SaveBank&&action<=MemAction::DeleteBankCascade;
        if(bankAction){
            if(cmd.index>std::numeric_limits<Id>::max()||cmd.destination>=128)return false;
        }else if(cmd.index>sketchCapacity||cmd.destination>=sketchCapacity)return false;
        const unsigned index=unsigned(cmd.index),dest=unsigned(cmd.destination),key=cmd.capture.key();
        const auto& state=bank_.state();
        const auto count=state.steps.size();
        const Id selection=selected();
        const unsigned cursor=unsigned(meta_.cursor);
        bool changed=false;
        switch(action){
            case MemAction::Pin:case MemAction::TogglePin:{
                if(cmd.capture.count()>5)return false;
                const auto item=captureItem(cmd.capture,m,true);
                if(!item.valid(5,false)||key>=128)return false;
                const auto* current=bank_.assigned(key);
                const bool same=current&&current->item.count==cmd.capture.count()&&
                    std::equal(item.notes.begin(),item.notes.begin()+item.count,current->item.notes.begin());
                if(same)changed=action==MemAction::TogglePin&&bank_.unassign(key,state.keys[key]);
                else if(!current)changed=bank_.captureAndAssign(key,item,state.keys[key])!=0;
                break;
            }
            case MemAction::AssignKey:{
                if(index>=128||!cmd.capture.valid()||cmd.capture.count()>5)return false;
                const auto item=captureItem(cmd.capture,m,true);
                const auto* current=bank_.assigned(index);
                if(current&&PluginBankTraits::equal(current->item,item))return false;
                changed=bank_.captureAndAssign(index,item,state.keys[index])!=0;break;
            }
            case MemAction::UnassignKey:{
                if(index>=128||!cmd.capture.valid())return false;
                const auto* current=bank_.assigned(index);
                if(!current||current->item.count!=cmd.capture.count())return false;
                for(unsigned i=0;i<current->item.count;++i)if(current->item.notes[i]!=cmd.capture.note(i))return false;
                changed=bank_.unassign(index,state.keys[index]);break;
            }
            case MemAction::UndoPin:
                if(!meta_.canUndoPin(index))return false;
                changed=bank_.undo();break;
            case MemAction::ClearPins:changed=bank_.clearAssignments();break;
            case MemAction::Store:case MemAction::Insert:{
                const auto item=captureItem(cmd.capture,m,false);
                const size_t at=action==MemAction::Store?count:index;
                if(at>count)return false;
                changed=bank_.captureAndInsert(item,at)!=0;
                if(changed)meta_.cursor=at+1;
                break;
            }
            case MemAction::Replace:
                if(index>=count)return false;
                changed=bank_.captureAndReplace(state.steps[index].id,captureItem(cmd.capture,m,false));break;
            case MemAction::UndoSketch:changed=bank_.undo();break;
            case MemAction::RedoSketch:changed=bank_.redo();break;
            case MemAction::Remove:
                if(index>=count)return false;
                changed=bank_.remove(state.steps[index].id);break;
            case MemAction::Move:case MemAction::MoveSelect:
                if(index>=count||dest>=count)return false;
                changed=bank_.move(state.steps[index].id,dest);
                if(changed&&action==MemAction::MoveSelect)meta_.cursor=dest+1;
                break;
            case MemAction::ClearSketch:changed=bank_.clearSketch();break;
            case MemAction::SaveBank:{
                const auto rev=bank_.revision();
                if(cmd.index||cmd.destination)return false;
                changed=bank_.store(captureItem(cmd.capture,m,false))!=0&&bank_.revision()!=rev;break;
            }
            case MemAction::AssignBank:
                if(cmd.capture.count())return false;
                changed=bank_.assign(dest,Id(index),state.keys[dest]);break;
            case MemAction::AppendBank:
                if(cmd.destination||cmd.capture.count())return false;
                changed=bank_.append(Id(index))!=0;
                if(changed)meta_.cursor=bank_.state().steps.size();
                break;
            case MemAction::DeleteBank:case MemAction::DeleteBankCascade:
                if(cmd.destination||cmd.capture.count())return false;
                changed=bank_.eraseRecord(Id(index),action==MemAction::DeleteBankCascade
                    ?PluginChordBank::DeletePolicy::Cascade:PluginChordBank::DeletePolicy::UnreferencedOnly);break;
            default:return false;
        }
        if(!changed)return false;
        if(action!=MemAction::Store&&action!=MemAction::Insert&&action!=MemAction::MoveSelect&&action!=MemAction::AppendBank)
            retainSelection(selection,action==MemAction::Remove&&cursor>index?cursor-1:cursor);
        if(!projectPluginBank(bank_,m))return false;
        ++meta_.revision;refresh();return true;
    }
};
// Controller receives the graph and routing projection as one revision.
// Reject disagreement rather than rendering a different chord than audio plays.
class BankMemoryInbox{
    struct Snapshot {MusicalMemory memory;PluginChordBank::State graph;MemoryMeta meta;};
    std::mutex lock_;
    std::unique_ptr<Snapshot> pending_;
    uint64_t latest_=0;
public:
    bool receive(const void* bytes,size_t size,const void* graphBytes,size_t graphSize){
        auto next=std::make_unique<Snapshot>();
        PluginChordBank bank;MusicalMemory projected;
        if(!decodeMemory(bytes,size,next->meta,next->memory)||
           !bank.decode(static_cast<const uint8_t*>(graphBytes),graphSize)||
           !projectPluginBank(bank,projected)||projected.size!=next->memory.size)return false;
        for(unsigned k=0;k<128;++k)
            if(!PluginBankTraits::equal(projected.pins[k],next->memory.pins[k]))return false;
        for(unsigned i=0;i<projected.size;++i)
            if(!PluginBankTraits::equal(projected.sketch[i],next->memory.sketch[i]))return false;
        next->graph=bank.state();
        std::lock_guard<std::mutex> guard(lock_);
        if(next->meta.revision<latest_)return true;
        latest_=next->meta.revision;pending_=std::move(next);return true;
    }
    void discard(){std::lock_guard<std::mutex> guard(lock_);pending_.reset();}
    bool take(MusicalMemory& m,PluginChordBank::State& graph,MemoryMeta& meta){
        std::lock_guard<std::mutex> guard(lock_);
        if(!pending_)return false;
        if(pending_->meta.revision<meta.revision){pending_.reset();return false;}
        m=std::move(pending_->memory);graph=std::move(pending_->graph);meta=pending_->meta;
        pending_.reset();return true;
    }
};
}
