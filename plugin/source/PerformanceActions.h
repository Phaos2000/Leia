#pragma once
#include "MemoryEdits.h"
#include <atomic>
#include <array>
namespace leia::plugin {
// Stable IDs outside the existing musical and per-channel MIDI ranges.
// All commands are momentary: a rising crossing of 0.5 fires once.
inline constexpr unsigned actionFirst=2000;
enum class PerformanceAction:unsigned {Pin,UndoPin,Store,UndoSketch,RedoSketch,Panic,PageLeft,PageRight,Previous,Next,ChordToggle,Count};
inline constexpr unsigned actionCount=unsigned(PerformanceAction::Count);
struct ActionRequest{
    uint32_t epoch=0;
    PerformanceAction action{};
    Capture capture{};
};
class PerformanceActions{
    // One audio producer, serialized non-audio consumers. No allocation or
    // mutex on the producer path. Reject new commands on saturation.
    static constexpr unsigned capacity=128;
    std::array<ActionRequest,capacity> commands_{};
    std::array<bool,actionCount> high_{};
    std::atomic<unsigned> read_{0},write_{0},dropped_{0};
public:
    bool edge(unsigned action,double value)noexcept{
        if(action>=actionCount)return false;
        const bool high=value>=0.5,trigger=high&&!high_[action];
        high_[action]=high;return trigger;
    }
    bool held(unsigned action)const noexcept{return action<actionCount&&high_[action];}
    void resetEdges()noexcept{high_={};}
    bool push(const ActionRequest& cmd)noexcept{
        const auto w=write_.load(std::memory_order_relaxed),r=read_.load(std::memory_order_acquire);
        if(w-r>=capacity){dropped_.fetch_add(1,std::memory_order_relaxed);return false;}
        commands_[w%capacity]=cmd;write_.store(w+1,std::memory_order_release);return true;
    }
    bool pending()const noexcept{return read_.load(std::memory_order_acquire)!=write_.load(std::memory_order_acquire);}
    unsigned dropped()const noexcept{return dropped_.load(std::memory_order_relaxed);}
    template<class Apply>
    void drain(Apply&& apply){
        auto r=read_.load(std::memory_order_relaxed);
        const auto w=write_.load(std::memory_order_acquire);
        while(r!=w){
            const auto cmd=commands_[r%capacity];apply(cmd);
            read_.store(++r,std::memory_order_release);
        }
    }
};
inline constexpr char navigationWrapMessage[]="Leia.Navigation.Wrap.1";
inline constexpr char navigationWrapField[]="wrap";
inline constexpr char navigationCursorField[]="cursor";
inline constexpr char navigationPageField[]="pageStamp";
inline constexpr char navigationPageValueField[]="page";
inline unsigned stepSketch(unsigned cursor,unsigned size,bool next,bool wrap)noexcept{
    if(!size)return 0;
    if(!cursor||cursor>size)return next||!wrap?1:size;
    if(next)return cursor<size?cursor+1:wrap?1:size;
    return cursor>1?cursor-1:wrap?size:1;
}
inline unsigned stepPage(unsigned page,unsigned size,bool right)noexcept{
    const unsigned last=size?(size-1)/sketchCells:0;
    page=std::min(page,last);
    return right?std::min(page+1,last):page?page-1:0;
}
// Cursor is paired with the revision of the immutable memory snapshot.
// Stale audio blocks cannot update a newly edited list's cursor.
class NavigationCursor{
    static constexpr uint64_t mask=0xffff;
    std::atomic<uint64_t> word_{uint64_t(1)<<16};
public:
    void replace(uint64_t revision,unsigned cursor)noexcept{word_.store((revision<<16)|cursor);}
    bool read(uint64_t revision,unsigned& cursor)const noexcept{
        const auto w=word_.load();if((w>>16)!=revision)return false;
        cursor=unsigned(w&mask);return true;
    }
    unsigned step(uint64_t revision,unsigned size,bool next,bool wrap)noexcept{
        auto w=word_.load();
        for(unsigned retry=0;retry<4;++retry){
            if((w>>16)!=revision)return 0;
            const unsigned selected=stepSketch(unsigned(w&mask),size,next,wrap);
            if(!selected)return 0;
            if(word_.compare_exchange_strong(w,(revision<<16)|selected))return selected;
        }
        return 0;
    }
};
inline bool commandFor(const ActionRequest& req,const MemoryMeta& meta,MemoryCommand& cmd){
    cmd={};cmd.revision=meta.revision;
    switch(req.action){
        case PerformanceAction::Pin:
            if(!req.capture.valid()||req.capture.mode()>=3)return false;
            cmd.action=uint64_t(MemAction::Pin);cmd.capture=req.capture;break;
        case PerformanceAction::UndoPin:
            if(!req.capture.valid()||!meta.canUndoPin(req.capture.key()))return false;
            cmd.action=uint64_t(MemAction::UndoPin);cmd.index=req.capture.key();break;
        case PerformanceAction::Store:
            if(!req.capture.valid())return false;
            cmd.action=uint64_t(MemAction::Store);cmd.capture=req.capture;break;
        case PerformanceAction::UndoSketch:cmd.action=uint64_t(MemAction::UndoSketch);break;
        case PerformanceAction::RedoSketch:cmd.action=uint64_t(MemAction::RedoSketch);break;
        default:return false;
    }
    return true;
}
}