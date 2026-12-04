#include "DesktopBankEdits.h"
#include "DesktopBankSettings.h"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(0)
int main(){
    ChordPins pins;ChordMemory sketch;DesktopBankEdits e;
    const uint8_t n[]={60,64,67},v[]={81,82,83},n2[]={62,65,69};
    const auto c=makeMemoryItem(n,v,3,"C"),d=makeMemoryItem(n2,v,3,"Dm");
    CHECK(e.migrate(pins,sketch));
    const auto id=e.save(c,pins,sketch);
    CHECK(id&&e.bank().state().records.size()==1&&sketch.empty()&&!pins.countPinned());
    CHECK(e.assignRecord(60,id,0,pins,sketch)&&e.assignRecord(72,id,0,pins,sketch));
    CHECK(pins.holds(60,n,3)&&pins.holds(72,n,3)&&e.canUndoAssignment(72));
    CHECK(!e.assign(72,0,d,pins,sketch));
    for(int i=0;i<9;++i)CHECK(e.appendRecord(id,pins,sketch)==i);
    CHECK(sketch.page()==0&&sketch.cursor()==8&&!e.canUndoAssignment(72));
    CHECK(sketch.select(7)&&sketch.page()==0);
    const auto selection=e.bank().state().steps[7].id;
    CHECK(e.insert(0,d,pins,sketch)&&sketch.cursor()==8&&sketch.page()==0);
    CHECK(e.bank().state().steps[8].id==selection);
    const auto step=e.bank().state().steps[0].id;
    CHECK(e.replace(0,c,pins,sketch)&&e.bank().state().steps[0].id==step);
    CHECK(e.move(8,0,pins,sketch)&&sketch.cursor()==0&&e.bank().state().steps[0].id==selection);
    CHECK(e.remove(0,pins,sketch)&&sketch.cursor()==-1);
    CHECK(e.unassign(60,id,pins,sketch)&&!pins.pinned(60)&&pins.pinned(72));
    CHECK(e.undo(pins,sketch)&&pins.pinned(60)&&sketch.size()==9);
    CHECK(e.redo(pins,sketch)&&!pins.pinned(60)&&sketch.size()==9);
    CHECK(e.clearAssignments(pins,sketch)&&e.clearSketch(pins,sketch));
    CHECK(e.bank().record(id)&&!e.bank().usage(id).keys&&!e.bank().usage(id).steps);
    sketch.setWrap(false);
    const auto data=e.bank().encode();
    std::vector<uint8_t> fromSettings;
    std::string remaining;
    const std::string legacyText="# settings\nmemwrap=off\npin=60:60,64,67\n";
    const auto graphLine=desktopGraphLine(e.bank());
    CHECK(extractDesktopGraph(legacyText+graphLine,fromSettings,remaining)==DesktopGraphRead::Valid);
    CHECK(fromSettings==data&&remaining==legacyText);
    CHECK(extractDesktopGraph(legacyText+graphLine+graphLine,fromSettings,remaining)==DesktopGraphRead::Invalid);
    CHECK(extractDesktopGraph(legacyText+"memgraph=abc\n",fromSettings,remaining)==DesktopGraphRead::Invalid);
    CHECK(extractDesktopGraph(legacyText+"memgraph=0000\n",fromSettings,remaining)==DesktopGraphRead::Invalid);
    CHECK(fromSettings==data&&remaining==legacyText);
    CHECK(extractDesktopGraph(legacyText,fromSettings,remaining)==DesktopGraphRead::Missing&&fromSettings.empty());
    DesktopBankEdits restored;ChordPins p;ChordMemory m;m.setWrap(false);
    CHECK(restored.restore(data.data(),data.size(),p,m)&&m.empty()&&!m.wrap()&&restored.bank().encode()==data);
    CHECK(restored.assignRecord(49,id,0,p,m)&&restored.appendRecord(id,p,m)==0);
    CHECK(!restored.deleteRecord(id,DesktopChordBank::DeletePolicy::UnreferencedOnly,p,m));
    CHECK(restored.deleteRecord(id,DesktopChordBank::DeletePolicy::Cascade,p,m)&&!p.pinned(49)&&m.empty());
    CHECK(restored.undo(p,m)&&p.pinned(49)&&m.size()==1&&*m.at(0)==c);
    CHECK(restored.redo(p,m)&&!p.pinned(49)&&m.empty());
    const auto before=restored.bank().encode();auto bad=before;bad[4]=2;
    CHECK(!restored.restore(bad.data(),bad.size(),p,m)&&restored.bank().encode()==before);
    // Exact legacy pin labels, including spaces, are not re-parsed through text.
    ChordPins old;ChordMemory empty;DesktopBankEdits legacy;
    CHECK(old.set(60,n,3," C "));
    CHECK(legacy.migrate(old,empty)&&old.find(60)->name==" C ");
    const auto imported=legacy.bank().state().keys[60];
    CHECK(legacy.appendRecord(imported,old,empty)==0&&empty.at(0)->name==" C ");
    // Legacy unsorted sketch data remains exact in memory; assignment playback is sorted for the engine.
    const uint8_t unordered[]={67,60,64};const auto u=makeMemoryItem(unordered,v,3,"C");
    const auto uid=legacy.save(u,old,empty);CHECK(uid&&legacy.assignRecord(72,uid,0,old,empty));
    CHECK(old.holds(72,n,3)&&legacy.bank().record(uid)->item==u);
    std::puts("PASS: standalone owning edit facade, independent assignments/occurrences, page and cursor semantics, global undo, exact graph persistence and legacy labels");
}
