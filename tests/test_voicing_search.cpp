#include "PcChordRouter.h"
#include <cstdio>
#include <cstdlib>
#ifdef LEIA_REFERENCE_PLANNER
#include "VoicingPlanner.reference.h"
#endif
using namespace mpk225;
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);} } while(0)
static uint64_t hash=14695981039346656037ull,checks=0;
static void mix(unsigned v){hash=(hash^v)*1099511628211ull;}
static bool equal(const VoicedChord& a,const VoicedChord& b){
    if(a.count!=b.count||a.inversion!=b.inversion||a.movement!=b.movement)return false;
    for(unsigned i=0;i<6;++i)if(a.notes[i]!=b.notes[i])return false;
    return true;
}
static void test(uint8_t root,ChordType type,uint8_t bass,VoicingStyle style,uint8_t target,
                 const VoicedChord& previous,uint8_t low,uint8_t high){
    VoicedChord original{{1,2,3,4,5,6},3,2,71},result=original;
    bool ok=VoicingPlanner::planStyled(root,type,bass,style,target,previous,low,high,result);
#ifdef LEIA_REFERENCE_PLANNER
    VoicedChord ref=original;
    CHECK(ok==ReferenceVoicingPlanner::planStyled(root,type,bass,style,target,previous,low,high,ref));
    CHECK(equal(ref,result));
#endif
    if(!ok)CHECK(equal(result,original));
    mix(ok);mix(result.count);mix(result.inversion);mix(result.movement);
    for(auto n:result.notes)mix(n);
    ++checks;
}
static uint32_t rng=0x23471450u;
static uint32_t next(){rng=rng*1664525u+1013904223u;return rng;}
static bool spellingEqual(const NoteSpeller& a,const NoteSpeller& b){
    if(a.tonic!=b.tonic||a.tonicLetter!=b.tonicLetter)return false;
    for(unsigned i=0;i<12;++i)if(a.pc[i].letter!=b.pc[i].letter||a.pc[i].acc!=b.pc[i].acc)return false;
    return true;
}
int main(){
    const VoicedChord prevs[]={ {},{{35,48,51,55,66,78},6,0,0},{{48,55,64},3,0,0} };
    for(unsigned type=0;type<unsigned(ChordType::Count);++type)
      for(unsigned root=0;root<12;++root)
       for(unsigned bass=0;bass<13;++bass)
        for(unsigned style=0;style<unsigned(VoicingStyle::Count);++style)
         for(unsigned p=0;p<3;++p){
            uint8_t b=bass==12?VoicingPlanner::kNoBass:static_cast<uint8_t>(bass);
            uint8_t target=static_cast<uint8_t>(p==0?root:p==1?60+root:120+root>127?127:120+root);
            uint8_t low=p==0?0:p==1?29:100,high=p==0?127:p==1?97:127;
            test(static_cast<uint8_t>(root),static_cast<ChordType>(type),b,static_cast<VoicingStyle>(style),target,prevs[p],low,high);
         }
    for(unsigned i=0;i<250000;++i){
        const auto root=static_cast<uint8_t>((next()>>16)%12);
        auto type=static_cast<ChordType>((next()>>16)%unsigned(ChordType::Count));
        const auto b=(next()>>16)%13;
        auto style=static_cast<VoicingStyle>((next()>>16)%unsigned(VoicingStyle::Count));
        auto target=static_cast<uint8_t>((next()>>16)%128);
        auto low=static_cast<uint8_t>((next()>>16)%128),high=static_cast<uint8_t>((next()>>16)%128);
        if(low>high)std::swap(low,high);
        test(root,type,b==12?VoicingPlanner::kNoBass:static_cast<uint8_t>(b),style,target,prevs[(next()>>16)%3],low,high);
    }
    ChordRouter router;
    for(unsigned scale=0;scale<unsigned(ScaleMode::Count);++scale)
     for(uint8_t tonic=0;tonic<12;++tonic){
        router.map.setScale(static_cast<ScaleMode>(scale));router.map.setTonic(tonic);
        for(auto mode:{ChordPlayMode::Smart,ChordPlayMode::Free,ChordPlayMode::Fixed,ChordPlayMode::Sketch}){
            router.mode=mode;
            auto expected=mode==ChordPlayMode::Fixed?plainSpeller():makeSpeller(tonic,static_cast<ScaleMode>(scale));
            CHECK(spellingEqual(router.keySpeller(),expected));CHECK(spellingEqual(router.keySpeller(),expected));
            auto copy=router;CHECK(spellingEqual(copy.keySpeller(),expected));
        }
     }
    std::printf("Voicing: %llu results, hash %llu; desktop key spelling checked.\n",
        (unsigned long long)checks,(unsigned long long)hash);
#ifndef LEIA_REFERENCE_PLANNER
    CHECK(hash==14507686424234548508ull); // verified against the original exhaustive octave scan
#endif
}