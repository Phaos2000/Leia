#pragma once
#include "SequenceTransport.h"
namespace leia::plugin {
// Discrete explicit transport requests. A single producer is serialized by
// stateWriter_ and latest request wins. An atomic trivially copyable packed
// value avoids locks or allocation in the processor. Sequence IDs use a
// separate mailbox guarded by the command serial (single writer).
enum class SequenceClock : uint8_t {Internal,Host};
enum class SequenceAction : uint8_t {Stop,PlaySequence,PlayArrangement,Rewind,SetTempo};
struct SequenceCommand {
    uint64_t action=0,sequence=0,clock=0,tempoMilli=120000;
    bool valid() const noexcept {
        return action<=uint64_t(SequenceAction::SetTempo)&&clock<=uint64_t(SequenceClock::Host)&&
            tempoMilli>=1000&&tempoMilli<=1000000&&(action!=uint64_t(SequenceAction::PlaySequence)||sequence);
    }
};
inline constexpr char sequenceTransportMessage[]="Leia.Sequence.Transport.1";
inline constexpr char sequenceCommandField[]="command";
class SequenceRequests {
    std::atomic<uint64_t> serial_{0},id_{0},control_{0};
public:
    static_assert(std::atomic<uint64_t>::is_always_lock_free);
    void publish(const SequenceCommand& c) noexcept {
        serial_.fetch_add(1);
        id_.store(c.sequence);control_.store(c.action|(c.clock<<8)|(c.tempoMilli<<16));
        serial_.fetch_add(1);
    }
    bool read(uint64_t& seen,SequenceCommand& c) const noexcept {
        auto a=serial_.load();if(a==seen||(a&1))return false;
        auto id=id_.load(),word=control_.load();
        if(serial_.load()!=a)return false;
        c={word&255,id,(word>>8)&255,word>>16};seen=a;return true;
    }
};
class HostSequenceClock {
    bool anchorValid_=false,previousValid_=false;
    long double anchor_=0,expected_=0;
public:
    void reset()noexcept{anchorValid_=previousValid_=false;}
    // At first valid host beat, selected scope starts at its authored start.
    // A discontinuity seeks relative to that origin. Stop/loss never advances.
    template<class Seek>
    bool block(bool playing,bool ppqValid,double ppq,double bpm,double sampleRate,int frames,Seek&& seek)noexcept{
        if(!playing||!ppqValid||!std::isfinite(ppq)||!std::isfinite(bpm)||bpm<1||bpm>1000||
            !std::isfinite(sampleRate)||sampleRate<1||sampleRate>1000000){previousValid_=false;return false;}
        if(!anchorValid_){anchor_=ppq;anchorValid_=true;}
        else if(!previousValid_||std::abs(static_cast<long double>(ppq)-expected_)>std::max(2.L*bpm/(60.L*sampleRate),1e-8L)){
            long double ticks=(static_cast<long double>(ppq)-anchor_)*seq::ppq;
            if(ticks<0){anchor_=ppq;ticks=0;}
            if(ticks>=static_cast<long double>(UINT64_MAX)||!seek(seq::Tick(std::ceil(ticks-1e-8L))))return false;
        }
        expected_=static_cast<long double>(ppq)+static_cast<long double>(frames)*bpm/(60.L*sampleRate);
        previousValid_=true;return true;
    }
};
}
