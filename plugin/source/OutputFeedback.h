#pragma once
#include "DeliveredOutput.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <type_traits>

namespace leia::plugin {
// Separate versioned output channel. The legacy musical capture wire remains
// 408 bytes and its request/reply identifiers are unchanged.
inline constexpr char outputRequest[]="Leia.Output.Request.2";
inline constexpr char outputReply[]="Leia.Output.Reply.2";
inline constexpr char outputField[]="output";
struct OutputRequest { uint64_t session=0,request=0; };
struct OutputSnapshot {
    uint64_t epoch=0,generation=0,available=0;
    PitchSet pitches{};
    bool valid()const noexcept{return available<=1&&(available||pitches.empty());}
};
struct OutputReply { OutputRequest correlation{};OutputSnapshot snapshot{}; };
static_assert(sizeof(OutputRequest)==16&&sizeof(OutputSnapshot)==40&&sizeof(OutputReply)==56);
static_assert(std::is_trivially_copyable_v<OutputReply>);
static_assert(std::atomic<uint64_t>::is_always_lock_free);

// One audio-thread writer. All payload words and sequence operations are
// sequentially consistent, so an unchanged even sequence brackets one
// coherent payload in the single total order. Readers retry at most four times.
class OutputPublication {
    std::atomic<uint64_t> lifecycle_{1},sequence_{0};
    std::array<std::atomic<uint64_t>,5> data_{};
    uint64_t established_=0,generation_=0; // audio writer only
public:
    void invalidate()noexcept{lifecycle_.fetch_add(1);}
    uint64_t beginBlock()const noexcept{return lifecycle_.load();}
    void publish(uint64_t blockEpoch,const PitchSet& pitches,bool recoveryComplete)noexcept{
        if(blockEpoch!=lifecycle_.load())return;
        if(recoveryComplete)established_=blockEpoch;
        const bool known=established_==blockEpoch;
        sequence_.fetch_add(1);
        data_[0].store(blockEpoch);data_[1].store(++generation_);
        data_[2].store(known?1u:0u);
        data_[3].store(known?pitches.words[0]:0);
        data_[4].store(known?pitches.words[1]:0);
        sequence_.fetch_add(1);
    }
    bool read(OutputSnapshot& out)const noexcept{
        for(unsigned r=0;r<4;++r){
            const uint64_t before=lifecycle_.load();
            const uint64_t sequence=sequence_.load();if(sequence&1)continue;
            OutputSnapshot next{};
            next.epoch=data_[0].load();next.generation=data_[1].load();
            next.available=data_[2].load();
            next.pitches.words[0]=data_[3].load();next.pitches.words[1]=data_[4].load();
            if(sequence_.load()!=sequence)continue;
            const uint64_t after=lifecycle_.load();
            if(before!=after||next.epoch!=after){out={};out.epoch=after;return true;}
            out=next;return true;
        }
        return false;
    }
};
inline uint64_t outputNowMs(){
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}
// Non-audio-only client. No lock is held across host messaging. The polling
// view expires an unanswered or old snapshot after a bounded interval.
class OutputClient {
    inline static std::atomic<uint64_t> sessions_{0};
    static constexpr uint64_t timeoutMs=250;
    mutable std::mutex mutex_;
    uint64_t session_=++sessions_,nextRequest_=0,pending_=0,pendingSince_=0,receivedAt_=0;
    bool received_=false;
    OutputSnapshot last_{};
public:
    void reset(){
        std::lock_guard<std::mutex> lock(mutex_);
        session_=++sessions_;nextRequest_=pending_=pendingSince_=receivedAt_=0;
        received_=false;last_={};
    }
    bool request(uint64_t now,OutputRequest& out){
        std::lock_guard<std::mutex> lock(mutex_);
        if(pending_&&now-pendingSince_<timeoutMs)return false;
        pending_=++nextRequest_;pendingSince_=now;
        out={session_,pending_};return true;
    }
    void failed(const OutputRequest& req){
        std::lock_guard<std::mutex> lock(mutex_);
        if(req.session==session_&&req.request==pending_)pending_=0;
    }
    bool receive(const OutputReply& reply,uint64_t now){
        std::lock_guard<std::mutex> lock(mutex_);
        if(!pending_||reply.correlation.session!=session_||reply.correlation.request!=pending_||
           now-pendingSince_>=timeoutMs||!reply.snapshot.valid()||!reply.snapshot.epoch)return false;
        const auto& s=reply.snapshot;
        if(received_&&(s.epoch<last_.epoch||(s.epoch==last_.epoch&&s.generation<last_.generation)))return false;
        last_=s;received_=true;receivedAt_=now;pending_=0;return true;
    }
    OutputSnapshot snapshot(uint64_t now)const{
        std::lock_guard<std::mutex> lock(mutex_);
        return received_&&now-receivedAt_<timeoutMs?last_:OutputSnapshot{};
    }
};
}