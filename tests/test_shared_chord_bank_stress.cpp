#include "SharedChordBank.h"
#include <random>
#include <cstdlib>
#include <cstdio>
#include <set>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(0)
struct Traits {
 static bool valid(int x){return x>0&&x<=255;}
 static bool assignable(int x){return valid(x)&&x<200;}
 static bool equal(int a,int b){return a==b;}
 static std::vector<uint8_t> encode(int x){return {uint8_t(x)};}
 static bool decode(const uint8_t* p,size_t n,int& x){if(n!=1||!valid(*p))return false;x=*p;return true;}
};
using B=SharedChordBank<int,Traits>;
int main(){
 std::mt19937 rng(0x1E1A); B b; std::set<B::Id> freshR,freshS;
 unsigned rejected=0, accepted=0, roundtrips=0, mutations=0;
 for(int i=0;i<30000;i++){
  auto old=b.encode();auto rev=b.revision();
  auto s=b.state();unsigned key=rng()%128;int item=1+rng()%255; B::Id r=s.records.empty()?0:s.records[rng()%s.records.size()].id;
  B::Id step=s.steps.empty()?0:s.steps[rng()%s.steps.size()].id;
  bool changed=false;
  switch(rng()%15){
   case 0: changed=b.store(item)!=0;break;
   case 1: changed=b.assign(key,r,s.keys[key]);break;
   case 2: changed=b.captureAndAssign(key,item,s.keys[key])!=0;break;
   case 3: changed=b.unassign(key,s.keys[key]);break;
   case 4: changed=b.append(r)!=0;break;
   case 5: changed=b.captureAndAppend(item)!=0;break;
   case 6: changed=b.remove(step);break;
   case 7: changed=b.move(step,s.steps.empty()?0:rng()%s.steps.size());break;
   case 8: changed=b.eraseRecord(r,B::DeletePolicy::Cascade);break;
   case 9: changed=b.eraseRecord(r);break;
   case 10: changed=b.clearAssignments();break;
   case 11: changed=b.clearSketch();break;
   case 12: changed=b.undo();break;
   case 13: changed=b.redo();break;
   case 14: changed=b.assign(key,r,s.keys[key]+1);CHECK(!changed);break;
  }
  CHECK(B::validState(b.state()));
  if(!changed){CHECK(b.encode()==old&&b.revision()==rev);rejected++;} else accepted++;
  CHECK(b.state().nextRecord>=s.nextRecord&&b.state().nextStep>=s.nextStep);
  if (b.state().nextRecord>s.nextRecord) for(auto n=s.nextRecord;n<b.state().nextRecord;n++)CHECK(freshR.insert(n).second);
  if (b.state().nextStep>s.nextStep) for(auto n=s.nextStep;n<b.state().nextStep;n++)CHECK(freshS.insert(n).second);
  if(i%5==0){
    auto bytes=b.encode(); B restored; CHECK(restored.decode(bytes.data(),bytes.size()));CHECK(restored.encode()==bytes);roundtrips++;
    auto mutated=bytes;mutated[rng()%mutated.size()]^=uint8_t(1+(rng()%255)); auto prev=restored.encode(); auto rv=restored.revision();
    if(restored.decode(mutated.data(),mutated.size())){CHECK(B::validState(restored.state()));CHECK(restored.encode()==mutated);}else{CHECK(restored.encode()==prev&&restored.revision()==rv);}mutations++;
    CHECK(!restored.decode(bytes.data(),rng()%bytes.size()));
  }
 }
 printf("PASS: 30000 randomized edits (%u accepted, %u rejected), %u exact roundtrips, %u mutated-state checks, monotonic identities, atomic rejection\n",accepted,rejected,roundtrips,mutations);
}
