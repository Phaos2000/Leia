#pragma once
#include "PcChordRouter.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
namespace leia::plugin {
struct Performance {
    bool strum=false,oneStep=false,sync=false,humanize=false,latch=false;
    unsigned direction=0,rate=0,noteValue=kNoteValueDefault;
    bool bass=false;
    unsigned bassChannel=16; // SAME
};
inline constexpr unsigned fixedStrumMs(unsigned index)noexcept{
    return index?kStrumRates[std::min(index,kStrumRateCount)-1]:kStrumVelocity;
}
class PerformanceClock {
public:
    void setup(double sampleRate) noexcept {
        if(std::isfinite(sampleRate)&&sampleRate>=1&&sampleRate<=1000000) rate_=sampleRate;
    }
    void tempo(double bpm) noexcept { if(std::isfinite(bpm)&&bpm>=1&&bpm<=1000) bpm_=bpm; }
    uint64_t at(int offset)const noexcept{return base_+static_cast<unsigned>(std::max(0,offset));}
    uint64_t samples(double ms)const noexcept{return static_cast<uint64_t>(std::llround(ms*rate_/1000.));}
    double gap(const Performance& p,unsigned velocity)const noexcept{
        if(p.sync)return noteValueMs(p.noteValue,usPerTickAtBpm(bpm_));
        return p.rate?fixedStrumMs(p.rate):ChordRouter::strumGap(static_cast<uint8_t>(velocity));
    }
    void finish(int samples)noexcept{base_+=static_cast<unsigned>(std::max(0,samples));}
private:
    uint64_t base_=0;
    double rate_=48000.,bpm_=120.;
};
}
