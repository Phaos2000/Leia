#pragma once
#include <array>
#include <cstdint>

namespace leia {
// Outstanding accepted note deliveries, not a claim about downstream sound.
struct PitchSet {
    std::array<uint64_t,2> words{};
    bool operator==(const PitchSet& other)const noexcept{return words==other.words;}
    bool operator!=(const PitchSet& other)const noexcept{return !(*this==other);}
    bool empty()const noexcept{return !(words[0]|words[1]);}
    bool has(unsigned p)const noexcept{return p<128 && (words[p/64]&(uint64_t(1)<<(p%64)));}
    void set(unsigned p,bool on=true)noexcept{
        if(p>=128)return;
        const uint64_t bit=uint64_t(1)<<(p%64);
        if(on)words[p/64]|=bit;else words[p/64]&=~bit;
    }
};
class ShortDeliveryLedger {
    std::array<PitchSet,16> channels_{};
public:
    void clear()noexcept{channels_={};}
    PitchSet pitches()const noexcept{
        PitchSet result{};
        for(const auto& ch:channels_){
            result.words[0]|=ch.words[0];result.words[1]|=ch.words[1];
        }
        return result;
    }
    // Call ONLY for an accepted transport message. Note offs (including zero
    // velocity note ons) end the delivery, even if a receiver sustains audio.
    bool accept(uint32_t message)noexcept{
        const unsigned status=message&255u, type=status&240u;
        const unsigned a=(message>>8)&127u,b=(message>>16)&127u;
        if(status==255){const bool changed=!pitches().empty();clear();return changed;}
        auto& ch=channels_[status&15u];
        if(type==144u||type==128u){
            const bool on=type==144u&&b!=0;
            const bool changed=ch.has(a)!=on;ch.set(a,on);return changed;
        }
        // MIDI channel mode commands that imply All Notes Off. CC121 and
        // sustain do not by themselves end an outstanding note delivery.
        if(type==176u&&(a==120u||a>=123u)){
            const bool changed=!ch.empty();ch={};return changed;
        }
        return false;
    }
};
}