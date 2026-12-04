#pragma once
#include "Feedback.h"
#include "SmartChordDisplay.h"
#include <vector>
#include <deque>
#include <mutex>
#include <memory>
namespace leia::plugin {
enum class MemAction:uint64_t{Pin=1,UndoPin,ClearPins,Store,UndoSketch,RedoSketch,Remove,Move,ClearSketch,TogglePin,Insert,Replace,MoveSelect,AssignKey,UnassignKey,SaveBank,AssignBank,AppendBank,DeleteBank,DeleteBankCascade};
struct MemoryCommand{
    uint64_t revision=0,action=0,index=0,destination=0;
    Capture capture{};
};
struct MemoryMeta{
    uint64_t revision=0,undoLow=0,undoHigh=0,flags=0,cursor=0;
    bool canUndoPin(unsigned key)const noexcept{return key<128&&((key<64?undoLow:undoHigh)&(uint64_t(1)<<(key%64)));}
    bool canUndoSketch()const noexcept{return flags&1;}
    bool canRedoSketch()const noexcept{return flags&2;}
};
static_assert(sizeof(MemoryCommand)==88&&sizeof(MemoryMeta)==40&&sizeof(StoredNotes)==38);
inline constexpr char memoryRequest[]="Leia.Memory.Request.1";
inline constexpr char memoryReply[]="Leia.Memory.Reply.1";
inline constexpr char memoryEdit[]="Leia.Memory.Edit.1";
inline constexpr char memoryField[]="memory";
inline constexpr char bankField[]="bank";
inline constexpr char memoryRevisionField[]="revision";
inline constexpr char memoryCommandField[]="command";
inline StoredNotes captureItem(const Capture& c,const MusicalMemory& memory,bool pin){
    StoredNotes item{};
    if(!c.valid())return item;
    item.count=static_cast<uint8_t>(std::min(c.count(),pin?5u:6u));
    for(unsigned i=0;i<item.count;++i){item.notes[i]=uint8_t(c.note(i));item.velocity[i]=uint8_t(c.velocity(i));}
    if(c.mode()>=2||c.name[0])std::copy_n(c.name.begin(),25,item.name.begin());
    else if(c.root()<12&&c.bass()<12&&c.type()<unsigned(mpk225::ChordType::Count)){
        char name[96]{};
        mpk225::formatChordName(name,sizeof(name),uint8_t(c.root()),static_cast<mpk225::ChordType>(c.type()),uint8_t(c.bass()));
        for(unsigned i=0;i<24&&name[i];++i)item.name[i]=name[i];
    }
    return item;
}
// State editing is serialized with project restore, never called from process.
class MemoryEdits {
    struct SketchSnapshot{std::vector<StoredNotes> items;uint64_t cursor=0;};
    std::array<StoredNotes,128> before_{};
    std::deque<SketchSnapshot> undo_,redo_;
    MemoryMeta meta_{1,0,0,0,0};
    static void push(std::deque<SketchSnapshot>& stack,const MusicalMemory& m,uint64_t cursor){
        SketchSnapshot snap{};snap.items.assign(m.sketch.begin(),m.sketch.begin()+m.size);snap.cursor=cursor;
        stack.push_back(std::move(snap));if(stack.size()>64)stack.pop_front();
    }
    static void load(MusicalMemory& m,SketchSnapshot&& snap){
        m.sketch=std::move(snap.items);m.size=unsigned(m.sketch.size());
    }
    void remember(const MusicalMemory& m){push(undo_,m,meta_.cursor);redo_.clear();}
    void pinUndo(unsigned key,bool flag){
        auto& bits=key<64?meta_.undoLow:meta_.undoHigh;
        const auto bit=uint64_t(1)<<(key%64);
        if(flag)bits|=bit;else bits&=~bit;
    }
    bool swap(MusicalMemory& m,std::deque<SketchSnapshot>& from,std::deque<SketchSnapshot>& to){
        if(from.empty())return false;
        push(to,m,meta_.cursor);auto snap=std::move(from.back());from.pop_back();
        meta_.cursor=snap.cursor;load(m,std::move(snap));return true;
    }
public:
    const MemoryMeta& meta()const noexcept{return meta_;}
    void syncCursor(unsigned cursor)noexcept{meta_.cursor=cursor;}
    bool select(unsigned index,const MusicalMemory& m)noexcept{
        if(index>=m.size)return false;
        meta_.cursor=index+1;return true;
    }
    void restored()noexcept{
        ++meta_.revision;meta_.undoLow=meta_.undoHigh=meta_.flags=meta_.cursor=0;
        before_={};undo_.clear();redo_.clear();
    }
    bool apply(MusicalMemory& m,const MemoryCommand& cmd){
        if(cmd.revision!=meta_.revision||cmd.index>sketchCapacity||cmd.destination>=sketchCapacity)return false;
        const auto action=static_cast<MemAction>(cmd.action);
        const unsigned index=unsigned(cmd.index),dest=unsigned(cmd.destination),key=cmd.capture.key();
        switch(action){
            case MemAction::Pin:case MemAction::TogglePin:{
                auto item=captureItem(cmd.capture,m,true);
                if(!item.valid(5,false))return false;
                const auto& current=m.pins[key];
                const bool same=current.count==cmd.capture.count()&&
                    std::equal(item.notes.begin(),item.notes.begin()+item.count,current.notes.begin());
                if(same&&action==MemAction::Pin)return false;
                before_[key]=current;pinUndo(key,true);
                m.pins[key]=same&&action==MemAction::TogglePin?StoredNotes{}:item;break;
            }
            case MemAction::AssignKey:{
                if(index>=128||!cmd.capture.valid()||cmd.capture.count()>5)return false;
                const auto item=captureItem(cmd.capture,m,true);
                if(!item.valid(5,false)||std::memcmp(&item,&m.pins[index],sizeof(item))==0)return false;
                before_[index]=m.pins[index];pinUndo(index,true);m.pins[index]=item;break;
            }
            case MemAction::UnassignKey:{
                if(index>=128||!cmd.capture.valid()||!m.pins[index].count)return false;
                const auto& current=m.pins[index];
                if(current.count!=cmd.capture.count())return false;
                for(unsigned i=0;i<current.count;++i)if(current.notes[i]!=cmd.capture.note(i))return false;
                before_[index]=current;pinUndo(index,true);m.pins[index]={};break;
            }
            case MemAction::UndoPin:
                if(index>=128||!meta_.canUndoPin(index))return false;
                m.pins[index]=before_[index];before_[index]={};pinUndo(index,false);break;
            case MemAction::ClearPins:
                if(std::none_of(m.pins.begin(),m.pins.end(),[](const StoredNotes& p){return p.count!=0;}))return false;
                m.pins={};before_={};meta_.undoLow=meta_.undoHigh=0;break;
            case MemAction::Store:{
                auto item=captureItem(cmd.capture,m,false);
                if(m.size>=sketchCapacity||!item.valid(6,false))return false;
                remember(m);m.sketch.push_back(item);++m.size;meta_.cursor=m.size;break;
            }
            case MemAction::Insert:{
                const auto item=captureItem(cmd.capture,m,false);
                if(index>m.size||m.size>=sketchCapacity||!item.valid(6,false))return false;
                remember(m);m.sketch.insert(m.sketch.begin()+index,item);
                ++m.size;meta_.cursor=index+1;break;
            }
            case MemAction::Replace:{
                const auto item=captureItem(cmd.capture,m,false);
                if(index>=m.size||!item.valid(6,false)||std::memcmp(&item,&m.sketch[index],sizeof(item))==0)return false;
                remember(m);m.sketch[index]=item;break;
            }
            case MemAction::UndoSketch:if(!swap(m,undo_,redo_))return false;break;
            case MemAction::RedoSketch:if(!swap(m,redo_,undo_))return false;break;
            case MemAction::Remove:
                if(index>=m.size)return false;
                remember(m);m.sketch.erase(m.sketch.begin()+index);
                --m.size;if(meta_.cursor>index)--meta_.cursor;break;
            case MemAction::Move:case MemAction::MoveSelect:{
                if(index>=m.size||dest>=m.size||index==dest)return false;
                remember(m);const auto item=m.sketch[index];
                if(index<dest)std::move(m.sketch.begin()+index+1,m.sketch.begin()+dest+1,m.sketch.begin()+index);
                else std::move_backward(m.sketch.begin()+dest,m.sketch.begin()+index,m.sketch.begin()+index+1);
                m.sketch[dest]=item;
                if(meta_.cursor){
                    const auto c=meta_.cursor-1;
                    if(c==index)meta_.cursor=dest+1;
                    else if(index<dest&&c>index&&c<=dest)--meta_.cursor;
                    else if(dest<index&&c>=dest&&c<index)++meta_.cursor;
                }
                if(action==MemAction::MoveSelect)meta_.cursor=dest+1;
                break;
            }
            case MemAction::ClearSketch:
                if(!m.size)return false;
                remember(m);std::vector<StoredNotes>().swap(m.sketch);m.size=0;meta_.cursor=0;break;
            default:return false;
        }
        ++meta_.revision;meta_.flags=(!undo_.empty()?1:0)|(!redo_.empty()?2:0);
        return true;
    }
};
inline std::vector<uint8_t> encodeMemory(const MemoryMeta& meta,const MusicalMemory& m){
    const size_t pins=sizeof(m.pins),items=size_t(m.size)*sizeof(StoredNotes);
    std::vector<uint8_t> data(sizeof(meta)+8+pins+items);
    const uint64_t count=m.size;
    std::memcpy(data.data(),&meta,sizeof(meta));
    std::memcpy(data.data()+sizeof(meta),&count,8);
    std::memcpy(data.data()+sizeof(meta)+8,m.pins.data(),pins);
    if(items)std::memcpy(data.data()+sizeof(meta)+8+pins,m.sketch.data(),items);
    return data;
}
inline bool decodeMemory(const void* data,size_t size,MemoryMeta& meta,MusicalMemory& m){
    const size_t header=sizeof(meta)+8,pins=sizeof(m.pins);
    if(!data||size<header+pins)return false;
    const auto* bytes=static_cast<const uint8_t*>(data);MemoryMeta next{};uint64_t count=0;
    std::memcpy(&next,bytes,sizeof(next));std::memcpy(&count,bytes+sizeof(next),8);
    if(!next.revision||next.flags>3||count>sketchCapacity||next.cursor>count||
       size!=header+pins+count*sizeof(StoredNotes))return false;
    m.resizeSketch(unsigned(count));std::memcpy(m.pins.data(),bytes+header,pins);
    if(count)std::memcpy(m.sketch.data(),bytes+header+pins,count*sizeof(StoredNotes));
    if(!m.valid())return false;
    meta=next;return true;
}
class MemoryInbox{
    std::mutex lock_;
    std::unique_ptr<MusicalMemory> pending_;
    MemoryMeta meta_{};
public:
    bool receive(const void* bytes,size_t size){
        auto m=std::make_unique<MusicalMemory>();MemoryMeta meta{};
        if(!decodeMemory(bytes,size,meta,*m))return false;
        std::lock_guard<std::mutex> guard(lock_);
        if(meta.revision<meta_.revision)return true;
        meta_=meta;pending_=std::move(m);return true;
    }
    void discard(){std::lock_guard<std::mutex> guard(lock_);pending_.reset();}
    bool take(MusicalMemory& m,MemoryMeta& meta){
        std::lock_guard<std::mutex> guard(lock_);
        if(!pending_)return false;
        if(meta_.revision<meta.revision){pending_.reset();return false;}
        m=std::move(*pending_);meta=meta_;pending_.reset();return true;
    }
};
}
