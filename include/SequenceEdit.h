#pragma once
#include "SequenceDocument.h"
namespace leia::seq {
// Fixed-width, one transaction per command; never send a mutable editor copy
// or a replacement document over the edit channel. Ids are stable and every
// command checks the authoritative revision before touching the document.
enum class EditAction:uint64_t {
    None,New,Duplicate,Select,DeleteSequence,Rename,MoveStep,Timing,ClearStep,RemoveStep,InsertRest,AppendChord,DropChord,
    Length,Loop,Bars,Automatic,Meter,DefaultSpan,MovePool,InsertOccurrence,Retarget,MoveArrangement,
    RemoveOccurrence,Independent,Repeats,ArrangementLoop,Undo,Redo
};
struct EditCommand {
    uint64_t revision=0,action=0,id=0,index=0,a=0,b=0,c=0,flags=0;
    Chord chord{};
    std::array<char,25> text{};
};
inline EditCommand edit(EditAction action,Id id=0,uint64_t index=0,uint64_t a=0,uint64_t b=0,uint64_t c=0,uint64_t flags=0){
    EditCommand cmd;cmd.action=uint64_t(action);cmd.id=id;cmd.index=index;cmd.a=a;cmd.b=b;cmd.c=c;cmd.flags=flags;return cmd;
}
inline bool applyEdit(Document& d,const EditCommand& e){
    if(e.revision!=d.revision()||e.index>SIZE_MAX||e.flags>1)return false;
    const auto i=size_t(e.index);const auto id=e.id;
    switch(static_cast<EditAction>(e.action)){
        case EditAction::New:return d.create()!=0;
        case EditAction::Duplicate:return id&&d.create(id)!=0;
        case EditAction::Select:return d.select(id);
        case EditAction::DeleteSequence:return d.eraseSequence(id,e.flags!=0);
        case EditAction::Rename:
            if(e.text.back()!=0)return false;
            return d.rename(id,e.text.data());
        case EditAction::MoveStep:return e.a<=SIZE_MAX&&d.moveStep(id,i,size_t(e.a),e.revision);
        case EditAction::Timing:return e.b<=100&&e.c<=127&&d.timing(id,i,e.a,unsigned(e.b),unsigned(e.c),e.flags!=0);
        case EditAction::ClearStep:return d.clear(id,i,false);
        case EditAction::RemoveStep:return d.clear(id,i,true);
        case EditAction::InsertRest:return d.insertRest(id,i,e.revision);
        case EditAction::AppendChord:return e.chord.count&&d.append(id,e.chord);
        case EditAction::DropChord:return e.a<=uint64_t(Document::Drop::Replace)&&d.drop(id,i,e.chord,static_cast<Document::Drop>(e.a),e.revision);
        case EditAction::Length:return d.length(id,{e.a,e.b});
        case EditAction::Loop:return d.loop(id,{e.a,e.b},e.flags!=0);
        case EditAction::Bars:return e.a<=64&&d.bars(id,unsigned(e.a));
        case EditAction::Automatic:return d.automatic(id,e.flags!=0);
        case EditAction::Meter:return e.a<=255&&e.b<=128&&d.meter(id,{unsigned(e.a),unsigned(e.b)});
        case EditAction::DefaultSpan:return d.defaultSpan(id,e.a);
        case EditAction::MovePool:return e.a<=SIZE_MAX&&d.reorderPool(i,size_t(e.a));
        case EditAction::InsertOccurrence:return e.a&&e.a<=UINT32_MAX&&d.insertOccurrence(id,i,uint32_t(e.a))!=0;
        case EditAction::Retarget:return d.retarget(id,e.a);
        case EditAction::MoveArrangement:return e.a<=SIZE_MAX&&d.reorderArrangement(i,size_t(e.a));
        case EditAction::RemoveOccurrence:return d.removeOccurrence(id);
        case EditAction::Independent:return d.independent(id);
        case EditAction::Repeats:return e.a&&e.a<=UINT32_MAX&&d.repeats(id,uint32_t(e.a));
        case EditAction::ArrangementLoop:return d.arrangementLoop(e.flags!=0);
        case EditAction::Undo:return d.undo();
        case EditAction::Redo:return d.redo();
        default:return false;
    }
}
}
