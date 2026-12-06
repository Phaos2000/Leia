#pragma once
// Portable musical memory with stable wire encoding. The reader owns one immutable bank
// for an audio block. All writes and allocations occur outside processing.
#include <array>
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>
namespace leia::plugin {
constexpr unsigned sketchCapacity=9999, sketchCells=8, sketchPages=(sketchCapacity+7)/8;
struct StoredNotes {
    uint8_t count=0;
    std::array<uint8_t,6> notes{},velocity{};
    std::array<char,25> name{};
    bool valid(unsigned maxCount,bool allowEmpty,bool ordered=true)const noexcept {
        if(count>maxCount||(!allowEmpty&&!count)||name[24]!=0)return false;
        if(!count){
            for(auto x:notes)if(x)return false;
            for(auto x:velocity)if(x)return false;
            for(auto x:name)if(x)return false;
            return true;
        }
        for(unsigned i=0;i<6;++i){
            if(i<count){if(notes[i]>127||!velocity[i]||velocity[i]>127||
                (ordered&&i&&notes[i]<=notes[i-1]))return false;
                for(unsigned j=0;j<i;++j)if(notes[i]==notes[j])return false;}
            else if(notes[i]||velocity[i])return false;
        }
        bool ended=false;
        for(char c:name){
            if(!c){ended=true;continue;}
            const unsigned u=static_cast<unsigned char>(c);
            if(ended||u<32||u==127||c=='|')return false;
        }
        return true;
    }
};
struct MusicalMemory {
    std::array<StoredNotes,128> pins{};
    unsigned size=0;
    // Grow only for stored entries; published slots are immutable to audio.
    std::vector<StoredNotes> sketch;
    void resizeSketch(unsigned count) { sketch.resize(count); size=count; }
    bool valid()const noexcept {
        if(size>sketchCapacity||size!=sketch.size())return false;
        for(const auto& p:pins)if(!p.valid(5,true))return false;
        for(unsigned i=0;i<size;++i)if(!sketch[i].valid(6,true,false))return false;
        return true;
    }
};
constexpr bool whiteKey(unsigned n) noexcept {
    return n<=127&&((0xAB5u>>(n%12u))&1u);
}
constexpr unsigned sketchStartCount() noexcept {
    unsigned n=0;for(unsigned k=0;k<=115;++k)if(whiteKey(k))++n;return n;
}
constexpr unsigned startForIndex(unsigned index) noexcept {
    for(unsigned k=0;k<=115;++k)if(whiteKey(k)){if(!index)return k;--index;}
    return 60;
}
constexpr unsigned startIndex(unsigned start) noexcept {
    unsigned i=0;for(unsigned k=0;k<start;++k)if(whiteKey(k))++i;return i;
}
constexpr int sketchCell(unsigned start,unsigned key) noexcept {
    if(start>115||!whiteKey(start)||key<start||key>start+12||!whiteKey(key))return -1;
    int n=0;for(unsigned k=start;k<key;++k)if(whiteKey(k))++n;return n;
}
static_assert(sketchStartCount()==68,"standalone range count");
class MemoryBank {
    // Single audio reader, serialized non-audio writers. Three slots ensure
    // one is always available even while another is read and one published.
    std::unique_ptr<MusicalMemory[]> slots_=std::make_unique<MusicalMemory[]>(3);
    std::atomic<int> published_{0}, hazard_{-1};
    std::array<uint64_t,3> revisions_{1,1,1};
    mutable std::mutex writer_;
public:
    struct Read {
        MemoryBank* bank=nullptr;const MusicalMemory* data=nullptr;uint64_t revision=0;
        Read()=default;Read(const Read&)=delete;Read& operator=(const Read&)=delete;
        Read(Read&& r)noexcept:bank(r.bank),data(r.data),revision(r.revision){r.bank=nullptr;r.data=nullptr;}
        ~Read(){if(bank)bank->hazard_.store(-1);}
    };
    Read acquire()noexcept {
        Read out;
        for(unsigned retry=0;retry<3;++retry){
            int p=published_.load();
            hazard_.store(p);
            if(published_.load()==p){out.bank=this;out.data=&slots_[p];out.revision=revisions_[p];return out;}
        }
        hazard_.store(-1);return out;
    }
    // Only non-audio threads may call these.
    bool replace(const MusicalMemory& next,uint64_t revision=1){
        if(!next.valid())return false;
        std::lock_guard<std::mutex> guard(writer_);
        const int p=published_.load(), h=hazard_.load();
        int n=0;while(n==p||n==h)++n;
        slots_[n]=next;
        if(!next.size)std::vector<StoredNotes>().swap(slots_[n].sketch);
        revisions_[n]=revision;published_.store(n);return true;
    }
    void copyTo(MusicalMemory& out)const{
        std::lock_guard<std::mutex> guard(writer_);
        out=slots_[published_.load()];
    }
};
}
