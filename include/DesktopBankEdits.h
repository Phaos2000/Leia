#pragma once
// Standalone command facade. The app will route all mutations here; the
// existing router pins and ChordMemory remain read/play/navigation projections.
#include "ChordBankModel.h"
class DesktopBankEdits {
    DesktopChordBank bank_;
    using Id=DesktopChordBank::Id;
    const DesktopChordBank::Step* step(int i)const{
        const auto& steps=bank_.state().steps;
        return i>=0&&size_t(i)<steps.size()?&steps[size_t(i)]:nullptr;
    }
    Id selected(const ChordMemory& sketch)const{
        const auto* s=step(sketch.cursor());return s?s->id:0;
    }
    int locate(Id id,int fallback)const{
        const auto& steps=bank_.state().steps;
        for(size_t i=0;i<steps.size();++i)if(steps[i].id==id)return int(i);
        return std::min(fallback,int(steps.size())-1);
    }
    bool refresh(ChordPins& pins,ChordMemory& sketch,int cursor,int page)const{
        if(!projectDesktopBank(bank_,pins,sketch))return false;
        if(cursor>=0&&cursor<sketch.size())sketch.select(cursor);
        else sketch.rewind();
        sketch.setPage(std::clamp(page,0,sketch.pageCount()-1));
        return true;
    }
public:
    const DesktopChordBank& bank()const{return bank_;}
    bool migrate(ChordPins& pins,ChordMemory& sketch){
        DesktopChordBank next;
        if(!migrateDesktopBank(pins,sketch,next))return false;
        bank_=std::move(next);return refresh(pins,sketch,sketch.cursor(),sketch.page());
    }
    bool restore(const uint8_t* bytes,size_t size,ChordPins& pins,ChordMemory& sketch){
        DesktopChordBank next;
        if(!next.decode(bytes,size))return false;
        bank_=std::move(next);return refresh(pins,sketch,-1,0);
    }
    bool canUndo()const{return bank_.canUndo();}
    bool canRedo()const{return bank_.canRedo();}
    bool canUndoAssignment(unsigned key)const{
        if(key>=128)return false;
        const auto* prev=bank_.undoState();if(!prev)return false;
        const auto& now=bank_.state();
        if(now.keys[key]==prev->keys[key]||now.steps.size()!=prev->steps.size())return false;
        for(unsigned k=0;k<128;++k)if(k!=key&&now.keys[k]!=prev->keys[k])return false;
        for(size_t i=0;i<now.steps.size();++i)
            if(now.steps[i].id!=prev->steps[i].id||now.steps[i].record!=prev->steps[i].record)return false;
        return true;
    }
    Id save(const MemoryItem& item,ChordPins& pins,ChordMemory& sketch){
        const auto revision=bank_.revision();
        const auto id=bank_.store(item);
        if(!id)return 0;
        if(revision!=bank_.revision()&&!refresh(pins,sketch,sketch.cursor(),sketch.page()))return 0;
        return id;
    }
    bool assign(unsigned key,Id expected,const MemoryItem& item,ChordPins& pins,ChordMemory& sketch){
        const auto revision=bank_.revision();
        if(!bank_.captureAndAssign(key,item,expected)||revision==bank_.revision())return false;
        return refresh(pins,sketch,sketch.cursor(),sketch.page());
    }
    bool assignRecord(unsigned key,Id id,Id expected,ChordPins& pins,ChordMemory& sketch){
        return bank_.assign(key,id,expected)&&refresh(pins,sketch,sketch.cursor(),sketch.page());
    }
    bool unassign(unsigned key,Id expected,ChordPins& pins,ChordMemory& sketch){
        return bank_.unassign(key,expected)&&refresh(pins,sketch,sketch.cursor(),sketch.page());
    }
    bool clearAssignments(ChordPins& pins,ChordMemory& sketch){
        return bank_.clearAssignments()&&refresh(pins,sketch,sketch.cursor(),sketch.page());
    }
    int store(const MemoryItem& item,ChordPins& pins,ChordMemory& sketch){
        const int page=sketch.page();
        if(!bank_.captureAndAppend(item))return -1;
        const auto i=int(bank_.state().steps.size())-1;
        return refresh(pins,sketch,i,page)?i:-1;
    }
    int appendRecord(Id id,ChordPins& pins,ChordMemory& sketch){
        const int page=sketch.page();
        if(!bank_.append(id))return -1;
        const auto i=int(bank_.state().steps.size())-1;
        return refresh(pins,sketch,i,page)?i:-1;
    }
    bool insert(int i,const MemoryItem& item,ChordPins& pins,ChordMemory& sketch){
        if(i<0||i>sketch.size()||!bank_.captureAndInsert(item,size_t(i)))return false;
        const int cursor=sketch.cursor()>=i?sketch.cursor()+1:sketch.cursor();
        return refresh(pins,sketch,cursor,i/ChordMemory::kCells);
    }
    bool replace(int i,const MemoryItem& item,ChordPins& pins,ChordMemory& sketch){
        const auto* s=step(i);
        return s&&bank_.captureAndReplace(s->id,item)&&refresh(pins,sketch,sketch.cursor(),sketch.page());
    }
    bool remove(int i,ChordPins& pins,ChordMemory& sketch){
        const auto* s=step(i);
        if(!s||!bank_.remove(s->id))return false;
        const int cursor=sketch.cursor()>=i?sketch.cursor()-1:sketch.cursor();
        return refresh(pins,sketch,cursor,sketch.page());
    }
    bool move(int from,int to,ChordPins& pins,ChordMemory& sketch){
        const auto id=selected(sketch);const auto* s=step(from);
        if(!s||to<0||!bank_.move(s->id,size_t(to)))return false;
        return refresh(pins,sketch,locate(id,sketch.cursor()),to/ChordMemory::kCells);
    }
    bool clearSketch(ChordPins& pins,ChordMemory& sketch){
        return bank_.clearSketch()&&refresh(pins,sketch,-1,0);
    }
    bool deleteRecord(Id id,DesktopChordBank::DeletePolicy policy,ChordPins& pins,ChordMemory& sketch){
        const auto selection=selected(sketch);
        return bank_.eraseRecord(id,policy)&&refresh(pins,sketch,locate(selection,sketch.cursor()-1),sketch.page());
    }
    bool undo(ChordPins& pins,ChordMemory& sketch){
        const auto selection=selected(sketch);
        return bank_.undo()&&refresh(pins,sketch,locate(selection,sketch.cursor()),sketch.page());
    }
    bool redo(ChordPins& pins,ChordMemory& sketch){
        const auto selection=selected(sketch);
        return bank_.redo()&&refresh(pins,sketch,locate(selection,sketch.cursor()),sketch.page());
    }
};
