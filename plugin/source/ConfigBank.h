#pragma once
#include "SmartDefaults.h"
#include "MusicalMemory.h"
#include <atomic>
#include <array>
#include <cstdint>
namespace leia::plugin {
// The host's state restore and audio automation have independent publication
// epochs. Only the audio thread writes automation; host state restores are
// serialized by the VST3 lifecycle. The audio thread never waits or locks.
struct MusicalState {
    uint32_t config=0;
    SmartChoices choices{};
    unsigned sketchMode=0, start=startIndex(60), page=0;
    uint32_t performance=(24u<<10)|(16u<<18);
};
class ConfigBank {
    static constexpr unsigned count=17;
    using Words=std::array<uint64_t,count>;
    std::array<std::atomic<uint64_t>,count> words_{};
    std::atomic<uint32_t> restoreEpoch_{0}, audioEpoch_{0};
    static uint32_t value(uint64_t w){return static_cast<uint32_t>(w);}
    static uint64_t tagged(uint32_t epoch,uint32_t v){return (uint64_t(epoch)<<32)|v;}
        static uint32_t field(const MusicalState& s,unsigned i){
        if(!i)return s.config;
        if(i<=12)return s.choices[i-1];
        return i==13?s.sketchMode:i==14?s.start:i==15?s.page:s.performance;
    }
    static MusicalState unpack(const Words& w){
        MusicalState s{};s.config=value(w[0]);
                for(unsigned i=1;i<=12;++i)s.choices[i-1]=static_cast<uint16_t>(value(w[i]));
        s.sketchMode=value(w[13]);s.start=value(w[14]);s.page=value(w[15]);s.performance=value(w[16]);
        return s;
    }
public:
    static_assert(std::atomic<uint64_t>::is_always_lock_free,"64-bit atomic words required");
    static_assert(std::atomic<uint32_t>::is_always_lock_free,"32-bit atomic epochs required");
    struct Snapshot{Words words{};MusicalState state{};uint32_t epoch=0;bool valid=false;};
    explicit ConfigBank(uint32_t defaultConfig,uint32_t defaultPerformance=MusicalState{}.performance){
        MusicalState state{};
        state.config=defaultConfig;
        state.performance=defaultPerformance;
        for(unsigned i=0;i<count;++i)words_[i].store(field(state,i));
    }
    Snapshot begin()const noexcept{
        Snapshot s{};
        const auto e=restoreEpoch_.load();
        if(e&1u)return s;
        for(unsigned i=0;i<count;++i)s.words[i]=words_[i].load();
        if(restoreEpoch_.load()!=e)return s;
        for(auto w:s.words)if(uint32_t(w>>32)!=e)return s;
        s.state=unpack(s.words);s.epoch=e;s.valid=true;return s;
    }
    void publish(const Snapshot& old,const MusicalState& next) noexcept{
        if(!old.valid||restoreEpoch_.load()!=old.epoch)return;
        audioEpoch_.fetch_add(1);
        for(unsigned i=0;i<count;++i){
            auto expected=old.words[i];
            auto v=field(next,i);
            if(value(expected)!=v)
                words_[i].compare_exchange_strong(expected,tagged(old.epoch,v));
        }
        audioEpoch_.fetch_add(1);
    }
    void restore(const MusicalState& s) noexcept{
        const auto e=restoreEpoch_.fetch_add(1)+2;
        for(unsigned i=0;i<count;++i)words_[i].store(tagged(e,field(s,i)));
        restoreEpoch_.store(e);
    }
    bool read(MusicalState& out)const noexcept{
        for(unsigned retry=0;retry<64;++retry){
            const auto e=audioEpoch_.load();
            if(e&1u)continue;
            auto s=begin();
            if(s.valid&&audioEpoch_.load()==e){out=s.state;return true;}
        }
        return false;
    }
};
}
