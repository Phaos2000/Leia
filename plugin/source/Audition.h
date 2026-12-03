#pragma once
#include "Feedback.h"
namespace leia::plugin {
// Serialized non-audio producer, one audio consumer. A full queue or stop
// invalidates outstanding commands, never drops an off while retaining an on.
struct AuditionCommand{
    uint64_t revision=0,token=0,index=0,action=0; // 0 release, 1 start, 2 renew
    Capture capture{};
};
static_assert(sizeof(AuditionCommand)==88);
inline constexpr char auditionMessage[]="Leia.Audition.1";
inline constexpr char auditionField[]="audition";
class AuditionQueue {
    static constexpr unsigned capacity=32;
    struct Entry{AuditionCommand cmd{};uint64_t epoch=0;};
    std::array<Entry,capacity> entries_{};
    std::atomic<unsigned> read_{0},write_{0};
    std::atomic<uint64_t> epoch_{1};
    uint64_t consumedEpoch_=1;
public:
    void cancel()noexcept{epoch_.fetch_add(1);}
    uint64_t stamp()const noexcept{return epoch_.load();}
    bool push(const AuditionCommand& cmd,uint64_t e)noexcept{
        if(epoch_.load()!=e)return false;
        auto w=write_.load(std::memory_order_relaxed),r=read_.load(std::memory_order_acquire);
        if(w-r>=capacity){cancel();return false;}
        entries_[w%capacity]={cmd,e};
        write_.store(w+1,std::memory_order_release);return true;
    }
    template<class Stop>
    void synchronize(Stop&& stop)noexcept{
        const auto e=epoch_.load();
        if(e!=consumedEpoch_){stop();consumedEpoch_=e;}
    }
    template<class Apply,class Stop>
    void drain(Apply&& apply,Stop&& stop)noexcept{
        const auto e=epoch_.load();
        if(e!=consumedEpoch_){stop();consumedEpoch_=e;}
        auto r=read_.load(std::memory_order_relaxed);
        const auto w=write_.load(std::memory_order_acquire);
        while(r!=w){
            const auto item=entries_[r%capacity];
            if(epoch_.load()!=e)break;
            if(item.epoch==e)apply(item.cmd);
            read_.store(++r,std::memory_order_release);
        }
        if(epoch_.load()!=e)stop();
    }
};
}
