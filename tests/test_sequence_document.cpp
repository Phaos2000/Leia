#include "SequenceDocument.h"
#include "SequenceCodec.h"
#include "SequencePlaybackPlan.h"
#include "MusicalMemory.h"
#include <cstdlib>
#include <iostream>
using namespace leia::seq;
static void check(bool ok){if(!ok){std::cerr<<"FAIL\n";std::abort();}}
int main(){
    ChordMemory old;uint8_t notes[]={67,60,64},vel[]={90,110,50};
    auto m=makeMemoryItem(notes,vel,3,"C");check(old.store(m)==0);
    Document d;check(d.importLegacy(old));auto id=d.state().edit;
    auto current=[&]()->const Sequence&{return *d.state().find(id);};
    check(current().steps[0].chord.memory()==m);
    auto c=current().steps[0].chord;check(d.timing(id,0,480,75,55,false));
    check(current().steps[0].velocity(0)==45&&current().steps[0].velocity(1)==55&&current().steps[0].velocity(2)==25);
    check(d.drop(id,3,c,Document::Drop::FillOrExtend,d.revision()));
    check(current().steps.size()==4&&!current().steps[1].chord.count);
    check(d.timing(id,1,1920,30,80,true));
    check(d.drop(id,1,c,Document::Drop::FillOrExtend,d.revision()));
    check(current().steps[1].span==1920&&current().steps[1].gate==30&&current().steps[1].peak==80&&current().steps[1].mute);
    auto rev=d.revision();check(d.clear(id,1,false));check(!d.moveStep(id,0,1,rev));
    check(d.moveStep(id,0,3,d.revision()));check(current().steps[3].span==480);
    check(d.undo()&&current().steps[0].span==480);check(d.redo()&&current().steps[3].span==480);
    check(d.drop(id,capacity-1,c,Document::Drop::FillOrExtend,d.revision()));
    check(current().steps.size()==capacity);
    rev=d.revision();check(!d.append(id,c)&&d.revision()==rev);
    check(d.drop(id,capacity-1,c,Document::Drop::Replace,d.revision()));
    check(d.bars(id,2));check(current().steps.size()==capacity&&current().length.end==8*ppq);
    check(d.loop(id,{ppq,2*ppq},true));check(d.length(id,{2*ppq,3*ppq}));check(current().loop.start==2*ppq&&current().loop.end==2*ppq+1);
    auto second=d.create(id);check(second&&second!=id);
    auto a=d.insertOccurrence(id,0),b=d.insertOccurrence(id,1,3);check(a&&b);
    check(!d.eraseSequence(id));check(d.independent(b));check(d.state().arrangement[1].sequence!=id&&d.state().arrangement[1].repeats==3);
    check(d.reorderPool(0,1)&&d.state().arrangement[0].id==a);
    check(d.reorderArrangement(0,1)&&d.state().arrangement[1].id==a);
    check(d.eraseSequence(id,true)&&d.state().arrangement.size()==1);check(d.undo()&&d.state().arrangement.size()==2);
    // Existing plugin StoredNotes capture is fixed-size and sorted; its wire payload is unchanged.
    leia::plugin::StoredNotes p{};p.count=3;p.notes={60,64,67};p.velocity={110,50,90};p.name[0]='C';
    check(p.valid(6,false));auto pm=makeMemoryItem(p.notes.data(),p.velocity.data(),p.count,p.name.data());auto pc=Chord::fromMemory(pm);
    check(pc.memory()==pm&&pc.peak()==110);
    Tick total=0;check(d.state().duration(total)&&total==4*ppq);
    auto bytes=encode(d);Document restored;check(decode(restored,bytes.data(),bytes.size()));check(encode(restored)==bytes);
    auto prev=restored.revision();check(!decode(restored,bytes.data(),bytes.size()-1)&&restored.revision()==prev);
    auto bad=bytes;bad[4]=2;check(!decode(restored,bad.data(),bad.size()));check(encode(restored)==bytes);
    auto invalid=d.state();invalid.arrangement[0].id=invalid.pool.front()->id;
    check(!restored.restore(invalid,d.nextId())&&encode(restored)==bytes);
    invalid=d.state();invalid.arrangement[0].sequence=0;
    check(!restored.restore(invalid,d.nextId()));
    Document empty;auto emptyBytes=encode(empty);check(decode(restored,emptyBytes.data(),emptyBytes.size()));
    check(encode(restored)==emptyBytes);
    Document play;auto pid=play.state().edit;check(play.append(pid,c));check(play.append(pid,c));check(play.append(pid,c));
    check(play.timing(pid,0,ppq,100,0,false));check(play.timing(pid,1,ppq,50,55,false));
    check(play.length(pid,{0,2*ppq+ppq/2}));auto occurrence=play.insertOccurrence(pid,0,2);check(occurrence);
    PlaybackPlan plan;check(compilePlaybackPlan(play,plan));check(plan.duration==5*ppq);
    Position pos;check(plan.locate(2*ppq+ppq/2,pos)&&pos.repeat==1&&pos.inSequence==0);
    auto& compiled=plan.sequences[plan.sequenceIndex(pid)];check(compiled.attacks.size()==3);
    check(compiled.attacks[1].velocity[1]==55);
    PassCursor cursor;std::vector<Tick> ons,offs;auto release=[&](Tick t){offs.push_back(t);};auto trigger=[&](const Attack& a){ons.push_back(a.onset);};
    cursor.seek(compiled,0);check(cursor.advance(compiled,compiled.length,ppq,release,trigger));
    check(cursor.advance(compiled,compiled.length,compiled.length.end,release,trigger));
    check(ons==std::vector<Tick>({0,ppq,2*ppq}));
    check(offs==std::vector<Tick>({ppq,ppq+ppq/2,2*ppq+ppq/2}));
    ons.clear();offs.clear();cursor.seek(compiled,ppq/2);check(cursor.advance(compiled,{ppq/2,ppq+ppq/4},ppq+ppq/4,release,trigger));
    check(ons==std::vector<Tick>({ppq})&&offs==std::vector<Tick>({ppq+ppq/4}));
    std::cout<<"PASS: migration, capacity, timing, rests, immutable undo, arrangement, plugin capture\n";
    std::cout<<"Step bytes: "<<sizeof(Step)<<" / max payload: "<<sizeof(Step)*capacity<<"\n";
}
