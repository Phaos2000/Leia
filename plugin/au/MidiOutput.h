#pragma once
// Portable AU transport boundary. No Apple headers or allocation required.
// MIDI bytes are consumed by the native AU MIDI output callback adapter.
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include <array>
#include <cmath>
#include <cstdint>

namespace leia::au {
struct MidiMessage {
    std::array<uint8_t,3> bytes{};
    uint8_t size=0;
    uint32_t offset=0;
};
inline MidiMessage translate(const Steinberg::Vst::Event& event)noexcept{
    using namespace Steinberg::Vst;
    if(event.busIndex!=0||event.sampleOffset<0)return {};
    auto make=[&](unsigned status,int ch,int a,int b,unsigned size=3)->MidiMessage{
        if(ch<0||ch>15||a<0||a>127||b<0||b>127)return {};
        return {{uint8_t(status|unsigned(ch)),uint8_t(a),uint8_t(b)},uint8_t(size),uint32_t(event.sampleOffset)};
    };
    auto velocity=[](float v)->int{
        return std::isfinite(v)&&v>=0.f&&v<=1.f?int(std::lround(v*127.f)):-1;
    };
    switch(event.type){
        case Event::kNoteOnEvent:
            return make(0x90,event.noteOn.channel,event.noteOn.pitch,velocity(event.noteOn.velocity));
        case Event::kNoteOffEvent:
            return make(0x80,event.noteOff.channel,event.noteOff.pitch,velocity(event.noteOff.velocity));
        case Event::kLegacyMIDICCOutEvent:{
            const auto& c=event.midiCCOut;
            if(c.controlNumber<128)return make(0xB0,c.channel,c.controlNumber,c.value);
            switch(c.controlNumber){
                case kAfterTouch:return make(0xD0,c.channel,c.value,0,2);
                case kPitchBend:return make(0xE0,c.channel,c.value,c.value2);
                case kCtrlProgramChange:return make(0xC0,c.channel,c.value,0,2);
                case kCtrlPolyPressure:return make(0xA0,c.channel,c.value,c.value2);
                default:return {};
            }
        }
        default:return {};
    }
}
}