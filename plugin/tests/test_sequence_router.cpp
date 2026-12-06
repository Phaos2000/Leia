#include "NoteRouter.h"
#include <cstdlib>
#include <cstdio>
#include <vector>
using leia::plugin::NoteRouter;
static void check(bool b,int line){if(!b){std::printf("FAIL %d\n",line);std::abort();}}
#define CHECK(x) check((x),__LINE__)
int main(){
    NoteRouter router;router.setupClock(48000);router.setChord(mpk225::ChordType::Major);
    std::vector<NoteRouter::Output> events;bool held[16][128]{};
    auto out=[&](NoteRouter::Output e){CHECK(held[e.channel][e.pitch]!=e.on);held[e.channel][e.pitch]=e.on;events.push_back(e);};
    uint8_t notes[]={60,64,67},vel[]={60,90,105};
    CHECK(router.noteOn(0,60,100,1,0,out));CHECK(events.size()==3);
    CHECK(router.startSequence(notes,vel,3,0,1,out));CHECK(events.size()==3);
    CHECK(router.noteOff(0,60,1,2,out));CHECK(events.size()==3);
    router.stopSequence(3,out);CHECK(events.size()==6&&!held[0][60]&&!held[0][64]&&!held[0][67]);
    events.clear();
    CHECK(router.startSequence(notes,vel,3,0,4,out));CHECK(events.size()==3&&events[0].velocity==60&&events[1].velocity==90);
    CHECK(router.noteOn(0,60,100,2,5,out));router.stopSequence(6,out);CHECK(events.size()==3&&held[0][60]);
    CHECK(router.noteOff(0,60,2,7,out));CHECK(events.size()==6);
    // Gate cancellation must not emit delayed attacks after the gate.
    leia::plugin::Performance strum{};strum.strum=true;strum.rate=15;
    router.setPerformance(strum,0,out);events.clear();
    CHECK(router.startSequence(notes,vel,3,0,0,out));CHECK(events.size()==1&&events[0].pitch==60);
    router.stopSequence(1,out);router.advance(100000,out);CHECK(events.size()==2&&!held[0][60]&&!held[0][64]&&!held[0][67]);
    // Scheduled strum uses captured velocity and all releases are owned.
    events.clear();CHECK(router.startSequence(notes,vel,3,1,0,out));router.advance(100000,out);
    CHECK(events.size()==3&&events[1].offset>0&&events[2].offset>=events[1].offset&&held[1][67]);
    CHECK(events[1].velocity==90);router.allNotesOff(1,100001,out);CHECK(events.size()==6);
    // Panic drains notes once and clears the sequence queue.
    events.clear();CHECK(router.startSequence(notes,vel,3,0,0,out));router.panic(1,out);router.advance(100000,out);
    CHECK(events.size()==2&&!held[0][60]);
    events.clear();strum.oneStep=true;router.setPerformance(strum,0,out);
    CHECK(router.startSequence(notes,vel,3,0,0,out));router.advance(100000,out);CHECK(events.size()==5&&held[0][67]&&!held[0][60]&&!held[0][64]);
    router.stopSequence(100001,out);CHECK(events.size()==6&&!held[0][67]);
    std::puts("PASS: native NoteRouter sequencer ownership, gate cancellation, strum timing, one-step, all notes off, panic");
}
