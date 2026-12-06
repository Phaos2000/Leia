#pragma once
// Processor control thread: the authored document is the sole sketch source.
// MusicalMemory is a disposable projection used by the existing eight-cell
// performance router and controller protocol. Pins remain independent.
#include "SequenceCodec.h"
#include "MemoryEdits.h"
namespace leia::plugin {
inline seq::Chord sequenceChord(const StoredNotes& item) noexcept {
    seq::Chord c;c.count=item.count;c.notes=item.notes;c.velocities=item.velocity;c.name=item.name;return c;
}
inline StoredNotes storedChord(const seq::Chord& c) noexcept {
    StoredNotes item;item.count=c.count;item.notes=c.notes;item.velocity=c.velocities;item.name=c.name;return item;
}
inline bool projectSequence(const seq::Document& doc,MusicalMemory& memory){
    const auto* s=doc.state().find(doc.state().edit);if(!s)return false;
    memory.resizeSketch(unsigned(s->steps.size()));
    for(size_t i=0;i<s->steps.size();++i)memory.sketch[i]=storedChord(s->steps[i].chord);
    return memory.valid();
}
inline bool migrateSequence(const MusicalMemory& memory,seq::Document& document){
    auto s=std::make_shared<seq::Sequence>();s->id=1;s->steps.reserve(memory.size);
    for(const auto& item:memory.sketch){auto chord=sequenceChord(item);if(!chord.valid()||!chord.count)return false;s->steps.push_back({chord});}
    if(!s->grow()||!s->valid())return false;
    seq::State state;state.edit=1;state.pool.push_back(std::move(s));return document.restore(std::move(state),2);
}
inline bool sameProjection(const seq::Document& doc,const MusicalMemory& memory){
    auto s=doc.state().find(doc.state().edit);if(!s||s->steps.size()!=memory.size)return false;
    for(size_t i=0;i<s->steps.size();++i){const auto item=storedChord(s->steps[i].chord);
        if(std::memcmp(&item,&memory.sketch[i],sizeof(item)))return false;}
    return true;
}
inline bool editMainSequence(seq::Document& doc,MemoryEdits& edits,MusicalMemory& memory,const MemoryCommand& cmd){
    if(cmd.revision!=edits.meta().revision||cmd.index>sketchCapacity||cmd.destination>=sketchCapacity)return false;
    auto id=doc.state().edit;auto s=doc.state().find(id);if(!s)return false;
    const auto action=static_cast<MemAction>(cmd.action);
    doc.setMainCursor(edits.meta().cursor);
    auto cursor=edits.meta().cursor;const size_t from=size_t(cmd.index),to=size_t(cmd.destination);
    bool changed=false;
    switch(action){
        case MemAction::Pin:case MemAction::TogglePin:case MemAction::UndoPin:case MemAction::ClearPins:
            if(!edits.apply(memory,cmd))return false;
            edits.sequenceFlags(doc.canUndo(),doc.canRedo());return true;
        case MemAction::Store:case MemAction::Insert:case MemAction::Replace:{
            auto item=captureItem(cmd.capture,memory,false);if(!item.valid(6,false))return false;
            auto chord=sequenceChord(item);
            if(action==MemAction::Store){changed=doc.append(id,chord);cursor=memory.size+1;}
            else if(action==MemAction::Insert){changed=doc.drop(id,from,chord,seq::Document::Drop::Insert,doc.revision());cursor=from+1;}
            else {
                if(from>=s->steps.size())return false;
                auto prior=storedChord(s->steps[from].chord);if(!std::memcmp(&prior,&item,sizeof(item)))return false;
                changed=doc.drop(id,from,chord,seq::Document::Drop::Replace,doc.revision());
            }break;
        }
        case MemAction::UndoSketch:changed=doc.undo();cursor=doc.state().mainCursor;break;
        case MemAction::RedoSketch:changed=doc.redo();cursor=doc.state().mainCursor;break;
        case MemAction::Remove:
            changed=doc.clear(id,from,true);if(cursor>from)--cursor;break;
        case MemAction::Move:case MemAction::MoveSelect:
            changed=doc.moveStep(id,from,to,doc.revision());
            if(cursor){const auto c=cursor-1;if(c==from)cursor=to+1;
                else if(from<to&&c>from&&c<=to)--cursor;else if(to<from&&c<from&&c>=to)++cursor;}
            if(action==MemAction::MoveSelect)cursor=to+1;break;
        case MemAction::ClearSketch:changed=doc.clearAll(id);cursor=0;break;
        default:return false;
    }
    if(!changed||!projectSequence(doc,memory))return false;
    doc.setMainCursor(std::min<uint64_t>(cursor,memory.size));
    edits.sequenceChanged(doc.state().mainCursor,doc.canUndo(),doc.canRedo());return true;
}
}
