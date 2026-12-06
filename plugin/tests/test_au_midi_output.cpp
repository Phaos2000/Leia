#include "../au/MidiOutput.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
using namespace Steinberg::Vst;
using namespace leia::au;
static unsigned checks=0;
static void ck(bool ok,int line){++checks;if(!ok){std::fprintf(stderr,"FAIL %d\n",line);std::exit(1);}}
#define CHECK(x) ck((x),__LINE__)
int main(){
    Event e{};e.sampleOffset=17;
    auto expect=[&](unsigned status,unsigned a,unsigned b,unsigned size){
        const auto m=translate(e);
        CHECK(m.size==size&&m.bytes[0]==status&&m.bytes[1]==a&&m.bytes[2]==b&&m.offset==17);
    };
    for(int c=0;c<16;++c){
        for(int p=0;p<128;++p){
            e.type=Event::kNoteOnEvent;e.noteOn.channel=c;e.noteOn.pitch=p;e.noteOn.velocity=1.f;
            expect(0x90|c,p,127,3);
            e.noteOn.velocity=0.f;expect(0x90|c,p,0,3);
            e.type=Event::kNoteOffEvent;e.noteOff.channel=c;e.noteOff.pitch=p;e.noteOff.velocity=0.f;
            expect(0x80|c,p,0,3);
        }
        e.type=Event::kLegacyMIDICCOutEvent;e.midiCCOut.channel=c;
        for(int cc=0;cc<128;++cc){
            e.midiCCOut.controlNumber=cc;e.midiCCOut.value=127;e.midiCCOut.value2=0;
            expect(0xB0|c,cc,127,3);
        }
        e.midiCCOut.controlNumber=kPitchBend;e.midiCCOut.value=0;e.midiCCOut.value2=64;
        expect(0xE0|c,0,64,3);
        e.midiCCOut.controlNumber=kAfterTouch;e.midiCCOut.value=64;expect(0xD0|c,64,0,2);
        e.midiCCOut.controlNumber=kCtrlProgramChange;expect(0xC0|c,64,0,2);
        e.midiCCOut.controlNumber=kCtrlPolyPressure;expect(0xA0|c,64,64,3);
    }
    e.type=Event::kNoteOnEvent;e.noteOn.channel=0;e.noteOn.pitch=60;e.noteOn.velocity=.5f;expect(0x90,60,64,3);
    e.noteOn.velocity=std::numeric_limits<float>::quiet_NaN();CHECK(!translate(e).size);
    e.noteOn.velocity=1.f;e.noteOn.channel=16;CHECK(!translate(e).size);
    e.noteOn.channel=0;e.noteOn.pitch=128;CHECK(!translate(e).size);
    e.noteOn.pitch=60;e.sampleOffset=-1;CHECK(!translate(e).size);
    e.sampleOffset=17;e.busIndex=1;CHECK(!translate(e).size);
    e.busIndex=0;e.type=Event::kLegacyMIDICCOutEvent;e.midiCCOut.channel=0;e.midiCCOut.controlNumber=255;CHECK(!translate(e).size);
    e.midiCCOut.controlNumber=1;e.midiCCOut.value=-1;CHECK(!translate(e).size);
    e.type=Event::kDataEvent;CHECK(!translate(e).size);
    std::printf("PASS: AU MIDI transport conversion: %u independent byte/length/offset and malformed-event checks\n",checks);
}