#pragma once
// Standalone/desktop-only cache. Firmware continues to use SmartChordMap
// unchanged in size. List generation is pure for a given settings/bass pair;
// choices are applied by the original selection logic on every access.
#include "SmartChordMap.h"
#include <array>

namespace mpk225 {
class DesktopSmartChordMap : public SmartChordMap {
    struct Entry {
        std::array<ChordCandidate,kMaxCandidates> list{};
        size_t count=0, defaultChoice=0;
    };
    std::array<Entry,12> cache_{};
    SmartChordSettings cachedSettings_{};
    uint16_t validMask_=0;

    static bool sameSettings(const SmartChordSettings& a,const SmartChordSettings& b) noexcept {
        return a.tonic==b.tonic&&a.scale==b.scale&&a.colour==b.colour&&
               a.range==b.range&&a.target==b.target;
    }
public:
    bool select(uint8_t keyPc, Selection& out) {
        const auto& s=settings();
        if(keyPc>11||!valid(s))return false;
        if(!sameSettings(s,cachedSettings_)){cachedSettings_=s;validMask_=0;}
        const uint8_t key=effectiveKey(s,keyPc);
        auto& entry=cache_[key];
        const uint16_t bit=static_cast<uint16_t>(1u<<key);
        if(!(validMask_&bit)){
            entry.count=build(s,key,entry.list.data(),entry.list.size());
            entry.defaultChoice=defaultIndex(s,key,entry.list.data(),entry.count);
            validMask_=static_cast<uint16_t>(validMask_|bit);
        }
        return selectPrepared(keyPc,key,entry.list.data(),entry.count,entry.defaultChoice,out);
    }

    // Keep the original step/clamping semantics, but do not build the same
    // list twice when the user turns the chord-selection control.
    bool step(uint8_t keyPc,int delta,Selection& out) {
        Selection now;
        if(!select(keyPc,now))return false;
        long target=static_cast<long>(now.index)+delta;
        if(target<0)target=0;
        if(target>=static_cast<long>(now.count))target=static_cast<long>(now.count)-1;
        const auto& c=list()[static_cast<size_t>(target)];
        const StoredChordChoice chosen{true,c.type,static_cast<uint8_t>((c.root+12u-c.bass)%12u)};
        if(!setChoice(degreeOf(settings(),keyPc),chosen))return false;
        return select(keyPc,out);
    }
};
}