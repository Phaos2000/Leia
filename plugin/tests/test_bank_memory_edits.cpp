#include "../source/BankMemoryEdits.h"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(0)
using namespace leia::plugin;
int main(){
    BankMemoryEdits e;MusicalMemory m;
    const uint8_t n[]={60,64,67},v[]={85,90,95},n2[]={62,65,69};
    const auto c=Capture::make(60,0,60,0,0,0,0,n,v,3,"C");
    const auto d=Capture::make(62,0,62,0,0,0,0,n2,v,3,"Dm");
    auto doEdit=[&](MemAction action,unsigned index=0,unsigned destination=0,Capture capture={}){
        return e.apply(m,{e.meta().revision,uint64_t(action),index,destination,capture});
    };
    const uint8_t sixNotes[]={48,55,60,64,67,71},sixVel[]={80,81,82,83,84,85};
    const auto six=Capture::make(60,0,60,0,0,0,0,sixNotes,sixVel,6,"Cmaj7");
    CHECK(six.valid()&&!doEdit(MemAction::Pin,0,0,six)&&!doEdit(MemAction::TogglePin,0,0,six)&&!m.pins[60].count);
    CHECK(doEdit(MemAction::AssignKey,60,0,c));
    const auto id=e.bank().state().keys[60];
    const auto stale=Capture::make(60,0,60,0,0,0,0,n2,v,3,"Dm");
    CHECK(!doEdit(MemAction::Pin,0,0,stale)&&!doEdit(MemAction::TogglePin,0,0,stale)&&e.bank().state().keys[60]==id);
    CHECK(id&&doEdit(MemAction::AssignKey,72,0,c));
    CHECK(e.bank().state().keys[72]==id&&e.bank().state().records.size()==1);
    CHECK(doEdit(MemAction::Store,0,0,c));
    CHECK(doEdit(MemAction::Store,0,0,c));
    const auto first=e.bank().state().steps[0].id,second=e.bank().state().steps[1].id;
    CHECK(first!=second&&e.bank().usage(id).steps==2&&e.bank().usage(id).keys==2);
    CHECK(!e.meta().canUndoPin(72));
    CHECK(!doEdit(MemAction::UndoPin,72));
    CHECK(doEdit(MemAction::Insert,1,0,d));
    CHECK(e.bank().state().steps[0].id==first&&e.bank().state().steps[2].id==second);
    const auto inserted=e.bank().state().steps[1].id;
    CHECK(doEdit(MemAction::Replace,1,0,c));
    CHECK(e.bank().state().steps[1].id==inserted&&e.bank().state().steps[1].record==id);
    CHECK(doEdit(MemAction::MoveSelect,2,0)&&e.bank().state().steps[0].id==second&&e.meta().cursor==1);
    CHECK(doEdit(MemAction::UnassignKey,60,0,c)&&m.pins[60].count==0&&m.pins[72].count==3&&m.size==3);
    CHECK(doEdit(MemAction::UndoSketch)&&m.pins[60].count==3&&m.size==3);
    CHECK(doEdit(MemAction::RedoSketch)&&m.pins[60].count==0&&m.size==3);
    CHECK(doEdit(MemAction::ClearPins)&&doEdit(MemAction::ClearSketch));
    CHECK(m.valid()&&m.size==0&&e.bank().record(id)&&e.bank().usage(id).keys==0&&e.bank().usage(id).steps==0);
    auto bytes=e.bank().encode();PluginChordBank decoded;
    CHECK(decoded.decode(bytes.data(),bytes.size()));
    BankMemoryEdits restored;MusicalMemory projection;
    CHECK(restored.restored(decoded.state(),projection)&&restored.bank().encode()==bytes);
    CHECK(projection.valid()&&projection.size==0&&!restored.meta().canUndoSketch());
    const auto before=restored.bank().encode();
    CHECK(!restored.apply(projection,{1,uint64_t(MemAction::Store),0,0,c})&&restored.bank().encode()==before);
    CHECK(doEdit(MemAction::SaveBank,0,0,c)==false); // exact existing record
    CHECK(doEdit(MemAction::AssignBank,id,64));
    CHECK(doEdit(MemAction::AppendBank,id)&&e.bank().usage(id).steps==1);
    CHECK(!doEdit(MemAction::DeleteBank,id));
    const auto rev=e.meta().revision;
    const auto graph=e.bank().encode(),wire=encodeMemory(e.meta(),m);
    BankMemoryInbox inbox;
    CHECK(inbox.receive(wire.data(),wire.size(),graph.data(),graph.size()));
    MusicalMemory gui;PluginChordBank::State guiGraph;MemoryMeta guiMeta{};
    CHECK(inbox.take(gui,guiGraph,guiMeta)&&guiMeta.revision==rev&&guiGraph.keys[64]==id&&gui.size==1);
    CHECK(!inbox.receive(wire.data(),wire.size(),bytes.data(),bytes.size()));
    CHECK(!inbox.take(gui,guiGraph,guiMeta));
    CHECK(doEdit(MemAction::DeleteBankCascade,id)&&!e.bank().record(id)&&m.size==0&&!m.pins[64].count);
    CHECK(doEdit(MemAction::UndoSketch)&&e.bank().record(id)&&m.size==1&&m.pins[64].count==3);
    CHECK(doEdit(MemAction::Remove,0)&&doEdit(MemAction::UnassignKey,64,0,c)&&doEdit(MemAction::DeleteBank,id));
    CHECK(!e.bank().record(id));
    std::puts("PASS: authoritative graph edits, exact shared alias, repeat, insert/replace stable IDs, move selection, chronological undo, orphan persistence, graph IPC consistency and stale command rejection");
}
