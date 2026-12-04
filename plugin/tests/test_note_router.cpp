#define LEIA_VERIFY_ROUTER_INDEX 1
#include "NoteRouter.h"
#include <cstdio>
#include <array>
#include <cstdlib>
using leia::plugin::NoteRouter;
static void check(bool ok,int line){if(!ok){std::printf("FAIL %d\n",line);std::exit(1);}}
#define CHECK(x) check((x),__LINE__)
int main(){
    NoteRouter r;
    std::array<std::array<bool,128>,16> held{};
    unsigned on=0,off=0;int expectedOffset=0;
    auto out=[&](NoteRouter::Output e){
        CHECK(e.offset==expectedOffset);CHECK(e.channel<16 && e.pitch<128);
        CHECK(held[e.channel][e.pitch]!=e.on);held[e.channel][e.pitch]=e.on;
        if(e.on)++on;else ++off;
    };
    auto press=[&](int c,int n,int id,int offset){expectedOffset=offset;return r.noteOn(c,n,100,id,offset,out);};
    auto release=[&](int c,int n,int id,int offset){expectedOffset=offset;return r.noteOff(c,n,id,offset,out);};
    r.setChord(mpk225::ChordType::Major);
    {NoteRouter capture;capture.setChord(mpk225::ChordType::Major);auto silent=[](NoteRouter::Output){};
        CHECK(capture.noteOn(0,60,41,1,0,silent));CHECK(capture.noteOff(0,60,1,0,silent));
        CHECK(capture.lastHarmony().velocity(0)==41);
        CHECK(capture.noteOn(0,60,109,2,0,silent));CHECK(capture.noteOff(0,60,2,0,silent));
        CHECK(capture.lastHarmony().velocity(0)==109&&capture.lastHarmony().sameChord(capture.lastCapture()));}
    CHECK(press(0,60,1,3));CHECK(on==3 && held[0][60] && held[0][64] && held[0][67]);
    CHECK(press(0,64,2,9));CHECK(on==5);
    CHECK(press(0,60,3,10));CHECK(on==5);
    CHECK(release(0,60,1,11));CHECK(off==0);
    CHECK(release(0,60,3,12));CHECK(off==2 && held[0][64]);
    CHECK(release(0,64,2,14));CHECK(off==on);
    CHECK(press(1,60,10,15));CHECK(press(0,60,10,16));
    expectedOffset=16;r.setBypass(true,16,out);CHECK(on==off);r.setChord(mpk225::ChordType::Minor);
    CHECK(press(0,61,11,17));CHECK(held[0][61] && !held[0][65]);
    CHECK(release(1,60,10,18));CHECK(!held[0][60]);
    CHECK(release(0,60,10,19));CHECK(release(0,61,11,20));CHECK(on==off);
    expectedOffset=21;r.setBypass(false,21,out);CHECK(press(15,127,5,21));CHECK(release(15,127,5,22));
    for(int i=0;i<8;++i)CHECK(press(0,60,i,23));
    CHECK(!press(0,60,9,24));CHECK(!release(0,60,9,25));
    for(int i=0;i<8;++i)CHECK(release(0,60,i,26));
    for(int i=0;i<8;++i)CHECK(press(0,60,-1,27));
    CHECK(!press(0,60,-1,28));
    for(int i=0;i<9;++i)CHECK(release(0,60,-1,29));
    CHECK(on==off);
    CHECK(!press(-1,60,1,30));CHECK(!press(0,128,1,30));
    for(int c=0;c<16;++c) for(int n=0;n<128;++n)CHECK(press(c,n,n,31));
    expectedOffset=32;r.panic(32,out);CHECK(on==off);
    // Raw E4 shares a pitch with the generated C chord. OFF cancels only
    // generated ownership; an old key-up cannot release a new raw C.
    r.setChord(mpk225::ChordType::Major);
    expectedOffset=32;r.setBypass(true,32,out);CHECK(press(0,64,90,32));
    r.setBypass(false,32,out);CHECK(press(0,60,91,32));
    CHECK(held[0][60]&&held[0][64]&&held[0][67]);
    r.setBypass(true,32,out);
    CHECK(!held[0][60]&&held[0][64]&&!held[0][67]);
    CHECK(press(0,60,92,32));CHECK(release(0,60,91,32)&&held[0][60]);
    CHECK(release(0,60,92,32)&&!held[0][60]);CHECK(release(0,64,90,32)&&on==off);
    // Scheduled strum notes must not escape after cancellation.
    r.setBypass(false,32,out);
    leia::plugin::Performance slow{};slow.strum=true;slow.rate=15;
    r.setPerformance(slow,32,out);CHECK(press(0,60,93,32));
    r.setBypass(true,32,out);r.advance(100000,out);CHECK(on==off);
    CHECK(release(0,60,93,32));r.setPerformance({},32,out);r.setBypass(false,32,out);
    // Sustain retains raw ownership, but cannot keep a cancelled harmony alive.
    r.setBypass(true,32,out);CHECK(press(0,64,94,32));
    r.sustain(0,true,32,out);CHECK(release(0,64,94,32));
    r.setBypass(false,32,out);CHECK(press(0,60,95,32));
    CHECK(release(0,60,95,32));CHECK(held[0][60]&&held[0][67]);
    r.setBypass(true,32,out);CHECK(held[0][64]&&!held[0][60]&&!held[0][67]);
    r.sustain(0,false,32,out);CHECK(on==off);
    // LATCH and anonymous note ID ordering through a fresh raw attack.
    r.setBypass(false,32,out);leia::plugin::Performance latched{};latched.latch=true;
    r.setPerformance(latched,32,out);CHECK(press(0,60,-1,32));
    r.setBypass(true,32,out);CHECK(on==off);CHECK(press(0,60,-1,32));
    CHECK(release(0,60,-1,32)&&held[0][60]);CHECK(release(0,60,-1,32)&&on==off);
    r.setBypass(false,32,out);CHECK(press(0,60,96,32));CHECK(release(0,60,96,32));CHECK(held[0][60]);
    r.cancelGenerated(32,out);CHECK(on==off);r.setPerformance({},32,out);
    // Exercise every shared chord definition at all 128 MIDI pitches.
    for(unsigned type=0;type<static_cast<unsigned>(mpk225::ChordType::Count);++type){
        r.setChord(static_cast<mpk225::ChordType>(type));
        const auto& definition=mpk225::kChords[type];
        for(int key=0;key<128;++key){
            unsigned expected=0;
            for(unsigned n=0;n<definition.count;++n) if(key+definition.semitone[n]<=127) ++expected;
            unsigned beforeOn=on,beforeOff=off;
            CHECK(press(0,key,key,33));CHECK(on-beforeOn==expected);
            for(unsigned n=0;n<definition.count;++n)
                if(key+definition.semitone[n]<=127) CHECK(held[0][key+definition.semitone[n]]);
            CHECK(release(0,key,key,34));CHECK(off-beforeOff==expected && on==off);
        }
    }
    // The standalone uses eight natural notes, with the eighth exactly one
    // octave above the first. Exhaust all supported ranges and MIDI pitches.
    auto mem=std::make_unique<leia::plugin::MusicalMemory>();
    mem->resizeSketch(8);
    for(unsigned i=0;i<8;++i){
        auto& cell=mem->sketch[i];cell.count=1;cell.notes[0]=static_cast<uint8_t>(40+i);cell.velocity[0]=100;
    }
    CHECK(mem->valid());
    unsigned mappingChecks=0;
    for(unsigned startIndex=0;startIndex<leia::plugin::sketchStartCount();++startIndex){
        const auto start=leia::plugin::startForIndex(startIndex);
        r.setMemory(mem.get(),true,start,0);
        unsigned cell=0;
        for(unsigned key=0;key<128;++key){
            const bool expected=key>=start&&key<=start+12&&leia::plugin::whiteKey(key);
            const unsigned before=on;
            CHECK(press(0,key,key,35));CHECK(on-before==unsigned(expected));
            if(expected){CHECK(held[0][40+cell]);++cell;}
            CHECK(release(0,key,key,36));CHECK(on==off);++mappingChecks;
        }
        CHECK(cell==8);
    }
    // A held read guard keeps the bank immutable over repeated publications.
    leia::plugin::MemoryBank bank;
    CHECK(bank.replace(*mem));
    {
        auto original=bank.acquire();CHECK(original.data&&original.data->sketch[0].notes[0]==40);
        for(unsigned i=0;i<100;++i){
            mem->sketch[0].notes[0]=static_cast<uint8_t>(50+i%10);
            CHECK(bank.replace(*mem));CHECK(original.data->sketch[0].notes[0]==40);
        }
    }
    {
        auto latest=bank.acquire();CHECK(latest.data&&latest.data->sketch[0].notes[0]==59);
    }
    mem->sketch[0].notes[0]=128;
    CHECK(!bank.replace(*mem));
    r.setMemory(nullptr,false,60,0);
    // Compare the sparse occupancy index to the original full-grid definition
    // after every random transition, including retired owners and sketch keys.
    {
        using namespace leia::plugin;
        NoteRouter stress;FeedbackBank feedback;
        stress.setupClock(48000);
        SmartConfig config{};Performance performance{};
        auto memory=std::make_unique<MusicalMemory>();
        memory->resizeSketch(8);
        for(unsigned i=0;i<8;++i){
            auto& cell=memory->sketch[i];cell.count=1;cell.notes[0]=static_cast<uint8_t>(48+i);cell.velocity[0]=100;
        }
        auto emit=[](NoteRouter::Output){};
        uint32_t seed=0x7AFE3D2Bu;bool sketch=false;
        for(unsigned i=0;i<30000;++i){
            seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
            const unsigned ch=(seed>>16)%16,key=(seed>>4)%128,action=seed%44;
            const int32_t id=(seed&256)?int32_t(key):-1;
            if(action<13)stress.noteOn(ch,key,1+(seed>>24)%127,id,0,emit);
            else if(action<26)stress.noteOff(ch,key,id,0,emit);
            else if(action<29)stress.sustain(ch,action==26,0,emit);
            else if(action==29)stress.setBypass((seed>>30)&1,0,emit);
            else if(action==30){performance.latch=!performance.latch;stress.setPerformance(performance,0,emit);}
            else if(action==31){performance.strum=!performance.strum;stress.setPerformance(performance,0,emit);}
            else if(action==32){performance.humanize=!performance.humanize;stress.setPerformance(performance,0,emit);}
            else if(action==33){performance.bass=!performance.bass;performance.bassChannel=ch;stress.setPerformance(performance,0,emit);}
            else if(action==34){config.smart=!config.smart;config.layout=static_cast<mpk225::KeyLayout>(1-unsigned(config.layout));stress.setSmartConfig(config);}
            else if(action==35)stress.cancelGenerated(0,emit);
            else if(action==36)stress.allNotesOff(ch,0,emit);
            else if(action==37)stress.panic(0,emit);
            else if(action==38)stress.clearFeedback();
            else if(action==39){sketch=!sketch;stress.setMemory(memory.get(),sketch,60,0);}
            else if(action==40)stress.setMemory(memory.get(),sketch,48,0);
            else if(action==41)stress.setMemory(nullptr,sketch,60,0);
            stress.advance(127,emit);stress.expireAudition(127,emit);
            CHECK(stress.feedbackIndexValid());
            stress.publishFeedback(feedback,action==43);
            stress.finishBlock(128);
        }
        stress.panic(0,emit);CHECK(stress.feedbackIndexValid());
        std::puts("PASS: 30000 randomized feedback-index comparisons with original full-grid oracle");
    }
    std::printf("PASS: %u sketch key mapping checks; immutable bank retention and validation\n",mappingChecks);
    std::printf("PASS: %u chord types at every MIDI pitch\n",static_cast<unsigned>(mpk225::ChordType::Count));
    std::printf("PASS: shared pitches, channels, note IDs, bounds, bypass/type changes, capacity and panic; %u balanced notes\n",on);
}