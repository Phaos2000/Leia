#include "../include/ChordBankModel.h"
#include "../plugin/source/ChordBankModel.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
using namespace leia::plugin;
static MemoryItem chord(const char* name,unsigned velocity=90){
    const uint8_t n[]={55,60,64,67},v[]={uint8_t(velocity),91,92,93};
    return makeMemoryItem(n,v,4,name);
}
static StoredNotes pluginItem(const MemoryItem& m){
    StoredNotes s;s.count=m.count;
    for(unsigned i=0;i<m.count;++i){s.notes[i]=m.notes[i];s.velocity[i]=m.velocity[i];}
    std::copy(m.name.begin(),m.name.end(),s.name.begin());return s;
}
int main(){
    DesktopChordBank bank;
    auto a=chord("Cmaj7"), samePitches=chord("Am7"), differentVelocity=chord("Cmaj7",80);
    auto id=bank.store(a);CHECK(id&&bank.store(a)==id&&bank.state().records.size()==1);
    auto other=bank.store(samePitches),vel=bank.store(differentVelocity);
    CHECK(other&&other!=id&&vel&&vel!=id);
    CHECK(bank.assign(60,id,0)&&bank.assign(72,id,0));
    auto x=bank.append(id),y=bank.append(id),z=bank.append(other);CHECK(x&&y&&z&&x!=y);
    CHECK(bank.usage(id).keys==2&&bank.usage(id).steps==2);
    CHECK(bank.move(y,0)&&bank.state().steps[0].id==y);
    CHECK(bank.remove(x)&&bank.usage(id).steps==1&&bank.assigned(60)->id==id);
    CHECK(bank.unassign(60,id)&&!bank.assigned(60)&&bank.record(id)&&bank.assigned(72)->id==id);
    CHECK(!bank.eraseRecord(id));
    const auto before=bank.encode();
    CHECK(!bank.assign(72,other,0)&&bank.encode()==before);
    CHECK(bank.eraseRecord(id,DesktopChordBank::DeletePolicy::Cascade));
    CHECK(!bank.record(id)&&!bank.assigned(72)&&!bank.occurrence(y)&&bank.occurrence(z));
    CHECK(bank.undo()&&bank.encode()==before);
    CHECK(bank.redo()&&!bank.record(id));CHECK(bank.undo()&&bank.record(id));
    const auto current=bank.encode();
    DesktopChordBank restored;CHECK(restored.decode(current.data(),current.size())&&restored.encode()==current);
    CHECK(!restored.canUndo()&&restored.record(vel)&&restored.usage(vel).keys==0&&restored.usage(vel).steps==0);
    auto corrupted=current;corrupted[4]=2;
    CHECK(!restored.decode(corrupted.data(),corrupted.size())&&restored.encode()==current);
    corrupted=current;corrupted[24]=0xff;corrupted[25]=0xff;corrupted[26]=0xff;corrupted[27]=0x7f;
    CHECK(!restored.decode(corrupted.data(),corrupted.size())&&restored.encode()==current);
    CHECK(!restored.decode(current.data(),current.size()-1)&&restored.encode()==current);
    auto invalid=restored.state();invalid.steps.push_back(invalid.steps[0]);
    CHECK(!restored.restore(invalid)&&restored.encode()==current);
    auto newId=restored.store(chord("New"));CHECK(newId&&restored.undo()&&!restored.record(newId));
    CHECK(restored.store(chord("Another"))>newId);
    const auto beforeCapture=restored.state().records.size();
    auto captured=restored.captureAndAssign(61,chord("Capture"),0);
    CHECK(captured&&restored.assigned(61)->id==captured&&restored.state().records.size()==beforeCapture+1);
    CHECK(restored.undo()&&!restored.assigned(61)&&!restored.record(captured));
    CHECK(restored.redo()&&restored.assigned(61)->id==captured&&restored.record(captured));
    CHECK(restored.clearAssignments()&&restored.record(captured));CHECK(restored.clearSketch()&&restored.record(other));
    const uint8_t sixN[]={48,52,55,59,62,65},sixV[]={80,81,82,83,84,85};
    auto six=makeMemoryItem(sixN,sixV,6,"Six");
    auto sixId=restored.store(six);CHECK(sixId&&restored.append(sixId)&&!restored.assign(60,sixId,0));
    std::puts("PASS: identities, aliases, independent relationships, repeat occurrences, atomic capture, stale target, undo/redo, persistence and corruption rejection");
    // Highest legal legacy state: all 128 keys and 9999 sketch occurrences.
    ChordPins oldPins;ChordMemory oldSketch;
    for(unsigned k=0;k<128;++k)CHECK(oldPins.set(uint8_t(k),a.notes,a.count,a.name));
    for(int i=0;i<ChordMemory::kMaxItems;++i)
        CHECK(oldSketch.applyLine("memitem",ChordMemory::itemValue(i%2?six:a)));
    oldSketch.setWrap(false);CHECK(oldSketch.select(9998));
    DesktopChordBank migrated;CHECK(migrateDesktopBank(oldPins,oldSketch,migrated));
    CHECK(migrated.state().records.size()==10127&&migrated.state().steps.size()==9999);
    CHECK(migrated.assigned(60)->id!=migrated.assigned(72)->id);
    CHECK(migrated.state().steps[0].record!=migrated.state().steps[2].record);
    ChordPins projectedPins;ChordMemory projectedSketch=oldSketch;
    CHECK(projectDesktopBank(migrated,projectedPins,projectedSketch));
    CHECK(projectedPins.saveLines()==oldPins.saveLines());
    CHECK(projectedSketch.items()==oldSketch.items()&&!projectedSketch.wrap()&&projectedSketch.cursor()==9998);
    auto encoded=migrated.encode();DesktopChordBank migratedAgain;
    CHECK(migratedAgain.decode(encoded.data(),encoded.size())&&migratedAgain.encode()==encoded);
    auto full=migratedAgain.state();
    while(full.records.size()<DesktopChordBank::maxRecords)full.records.push_back({full.nextRecord++,a});
    CHECK(migratedAgain.restore(std::move(full)));
    auto fullBefore=migratedAgain.encode();
    CHECK(!migratedAgain.captureAndAssign(0,chord("Unstored"),migratedAgain.assigned(0)->id)&&migratedAgain.encode()==fullBefore);
    CHECK(migratedAgain.assign(0,migratedAgain.assigned(1)->id,migratedAgain.assigned(0)->id));
    // Full bank: an existing chord can still be captured, a new one is reported as no room.
    CHECK(migratedAgain.canCapture(a)&&!migratedAgain.canCapture(chord("Unstored")));
    {
        DesktopChordBank fresh;CHECK(fresh.canCapture(chord("Unstored")));
        auto exhausted=fresh.state();exhausted.nextRecord=std::numeric_limits<DesktopChordBank::Id>::max();
        CHECK(!DesktopChordBank::validState(exhausted)&&!fresh.restore(exhausted));
        exhausted=fresh.state();exhausted.nextStep=std::numeric_limits<DesktopChordBank::Id>::max();
        CHECK(!fresh.restore(exhausted));
    }
    std::puts("PASS: maximum legacy desktop migration, exact snapshot projection, capacity and no eviction");
    MusicalMemory old;
    old.pins[0]=pluginItem(a);old.pins[127]=pluginItem(differentVelocity);
    old.resizeSketch(4);old.sketch[0]=pluginItem(a);old.sketch[1]=pluginItem(six);
    old.sketch[2]=pluginItem(a);old.sketch[3]=pluginItem(samePitches);
    PluginChordBank pb;CHECK(migratePluginBank(old,pb)&&pb.state().records.size()==6);
    CHECK(pb.state().steps[0].record!=pb.state().steps[2].record);
    MusicalMemory projected;CHECK(projectPluginBank(pb,projected)&&projected.size==old.size);
    for(unsigned i=0;i<128;++i)CHECK(PluginBankTraits::equal(projected.pins[i],old.pins[i]));
    for(unsigned i=0;i<old.size;++i)CHECK(PluginBankTraits::equal(projected.sketch[i],old.sketch[i]));
    auto neutral=pb.store(pluginItem(chord("Neutral")));CHECK(neutral);
    auto bytes=pb.encode();PluginChordBank pb2;CHECK(pb2.decode(bytes.data(),bytes.size())&&pb2.encode()==bytes);
    CHECK(pb2.record(neutral)&&pb2.usage(neutral).keys==0&&pb2.usage(neutral).steps==0);
    CHECK(projectPluginBank(pb2,projected));
    MemoryBank rt;CHECK(rt.replace(projected,pb2.revision()));
    auto read=rt.acquire();CHECK(read.data&&read.data->size==4&&PluginBankTraits::equal(read.data->pins[127],old.pins[127]));
    std::puts("PASS: exact plugin migration/roundtrip, orphan retention and immutable audio projection");
}