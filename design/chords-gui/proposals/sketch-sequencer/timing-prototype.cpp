// Design proof only. No production dependency; validates candidate timing rules.
#include "ChordMemory.h"
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
namespace seq {
constexpr unsigned ppq=960, capacity=9999;
struct Range {
    unsigned first=0,last=0,loopFirst=0,loopLast=0;
    bool loop=false;
    bool valid(unsigned n)const noexcept{
        return n&&n<=capacity&&first<=last&&last<n&&first<=loopFirst&&loopFirst<=loopLast&&loopLast<=last;
    }
    // n==0 is an inert empty sequence. The caller must never play it.
    void clamp(unsigned n)noexcept{
        if(!n){*this={};return;}
        first=std::min(first,n-1);last=std::clamp(last,first,n-1);
        loopFirst=std::clamp(loopFirst,first,last);loopLast=std::clamp(loopLast,loopFirst,last);
    }
    int next(unsigned i,unsigned n)const noexcept{
        if(!valid(n)||i<first||i>last)return -1;
        if(loop&&i==loopLast)return int(loopFirst);
        return i<last?int(i+1):-1;
    }
};
struct Timing {
    unsigned ticks=0; // 0 follows the global step duration
    unsigned gatePermille=900,velocityPercent=100;
    bool muted=false;
    unsigned length(unsigned step)const noexcept{return ticks?ticks:step;}
    uint64_t gateTicks(unsigned step)const noexcept{
        return (uint64_t(length(step))*std::clamp(gatePermille,1u,1000u)+500)/1000;
    }
    uint8_t velocity(uint8_t captured)const noexcept{
        if(muted||!captured)return 0;
        return uint8_t(std::clamp((unsigned(captured)*std::clamp(velocityPercent,1u,200u)+50)/100,1u,127u));
    }
};
template<class Chord> struct TimedChord {Chord chord; Timing timing;};
}
int main(){
    using namespace seq;
    Range r{0,47,8,23,false};
    assert(r.valid(48)&&!r.valid(0)&&!r.valid(47));
    for(unsigned i=0;i<47;++i)assert(r.next(i,48)==int(i+1));
    assert(r.next(47,48)==-1);r.loop=true;
    for(unsigned i=0;i<23;++i)assert(r.next(i,48)==int(i+1));
    assert(r.next(23,48)==8&&r.next(47,48)==-1);
    for(unsigned n: {1u,8u,9u,9999u}){
        Range q{0,n-1,n-1,n-1,true};assert(q.valid(n)&&q.next(n-1,n)==int(n-1));
        q.clamp(n/2);assert(n/2?q.valid(n/2):!q.valid(0));
    }
    Timing t{};assert(t.length(ppq)==960&&t.gateTicks(ppq)==864);
    for(unsigned v=1;v<=127;++v)assert(t.velocity(uint8_t(v))==v);
    t.velocityPercent=50;assert(t.velocity(1)==1&&t.velocity(110)==55);
    t.velocityPercent=200;assert(t.velocity(80)==127);t.muted=true;assert(t.velocity(64)==0);
    t.muted=false;t.ticks=ppq*2;t.gatePermille=500;assert(t.gateTicks(ppq)==960);
    auto c=makeMemoryNote(60,110);auto d=makeMemoryNote(64,87);
    std::vector<TimedChord<MemoryItem>> list{{c,t},{d,{}}};
    std::rotate(list.begin(),list.begin()+1,list.end());
    assert(list[1].chord==c&&list[1].timing.ticks==1920&&list[0].chord==d);
    std::cout<<"Timing prototype: range, loops, 9999 capacity, gate, captured velocity, move payload PASS\n";
}
