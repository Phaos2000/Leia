#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include "MusicalMemory.h"
namespace leia::plugin {
// Fixed-size wire format: versioned message ID, no pointers, no dynamic
// allocation. Only the process thread publishes; request/reply is non-RT.
struct Capture {
    uint64_t pitches=0, velocities=0, info=0;
    std::array<char,32> name{};
    unsigned count()const noexcept{return unsigned((pitches>>49)&7);}
    unsigned key()const noexcept{return unsigned((pitches>>42)&127);}
    unsigned channel()const noexcept{return unsigned((pitches>>52)&15);}
    unsigned target()const noexcept{return unsigned(info&127);}
    unsigned root()const noexcept{return unsigned((info>>7)&127);}
    unsigned bass()const noexcept{return unsigned((info>>14)&127);}
    unsigned type()const noexcept{return unsigned((info>>21)&127);}
    unsigned mode()const noexcept{return unsigned((info>>28)&7);}
    unsigned note(unsigned i)const noexcept{return unsigned((pitches>>(7*i))&127);}
    unsigned velocity(unsigned i)const noexcept{return unsigned((velocities>>(7*i))&127);}
    bool valid()const noexcept{
                if(!count()||count()>6||mode()>5||info>>31||pitches>>56||velocities>>42)return false;
        bool ended=false;
        for(unsigned i=0;i<name.size();++i){
            unsigned u=static_cast<unsigned char>(name[i]);
            if(!u){ended=true;continue;}
            if(ended||i>=24||u<32||u==127||u=='|')return false;
        }
        for(unsigned i=0;i<count();++i)if(!velocity(i)||(i&&note(i)<=note(i-1)))return false;
        return true;
    }
    static Capture make(unsigned key,unsigned ch,unsigned target,unsigned root,unsigned bass,
                        unsigned type,unsigned mode,const uint8_t* notes,const uint8_t* vels,unsigned count,const char* name=nullptr){
        Capture a{};
        a.pitches=(uint64_t(key)<<42)|(uint64_t(count)<<49)|(uint64_t(ch)<<52);
        a.info=uint64_t(target)|(uint64_t(root)<<7)|(uint64_t(bass)<<14)|(uint64_t(type)<<21)|(uint64_t(mode)<<28);
        for(unsigned i=0;i<count;++i){a.pitches|=uint64_t(notes[i])<<(7*i);a.velocities|=uint64_t(vels[i])<<(7*i);}
        if(name)for(unsigned i=0;i<24&&name[i];++i)a.name[i]=name[i];
        return a;
    }
    bool sameChord(const Capture& other)const noexcept {
        return (pitches&((uint64_t(1)<<52)-1))==(other.pitches&((uint64_t(1)<<52)-1));
    }
};
struct FeedbackFrame{
    uint64_t sequence=0, status=0; // chord keys 0..11, playing 12, audition 13, sketch cells 14..21
    std::array<Capture,6> trail{};
    Capture last{};
    bool valid()const noexcept{
        if(status>>22)return false;
        if(last.count()&&!last.valid())return false;
        bool empty=false;
        for(const auto& c:trail){
            if(!c.count())empty=true;
            else if(empty||!c.valid())return false;
        }
        return true;
    }
};
static_assert(sizeof(Capture)==56&&sizeof(FeedbackFrame)==408);
class FeedbackBank {
    static constexpr unsigned words=sizeof(FeedbackFrame)/sizeof(uint64_t);
    std::array<std::atomic<uint64_t>,words> data_{};
    std::atomic<uint64_t> epoch_{0};
public:
    static_assert(std::atomic<uint64_t>::is_always_lock_free);
    void publish(const FeedbackFrame& f)noexcept{
        std::array<uint64_t,words> w{};std::memcpy(w.data(),&f,sizeof(f));
        epoch_.fetch_add(1);
        for(unsigned i=0;i<words;++i)data_[i].store(w[i]);
        epoch_.fetch_add(1);
    }
    bool read(FeedbackFrame& f)const noexcept{
        for(unsigned r=0;r<4;++r){
            auto e=epoch_.load();if(e&1)continue;
            std::array<uint64_t,words> w{};
            for(unsigned i=0;i<words;++i)w[i]=data_[i].load();
            if(epoch_.load()!=e)continue;
            std::memcpy(&f,w.data(),sizeof(f));return true;
        }
        return false;
    }
};
inline constexpr char feedbackRequest[]="Leia.Feedback.Request.1";
inline constexpr char feedbackReply[]="Leia.Feedback.Reply.1";
inline constexpr char feedbackField[]="frame";
}
