#pragma once
// Versioned little-endian musical state. Length and count fields are checked
// before allocation. Transport, pending edits, and undo are never serialized.
#include "SequenceDocument.h"
#include <cstring>
namespace leia::seq {
namespace wire {
struct Writer {
    std::vector<uint8_t> bytes;
    void u64(uint64_t x){for(unsigned i=0;i<8;++i)bytes.push_back(uint8_t(x>>(8*i)));}
    void u32(uint32_t x){for(unsigned i=0;i<4;++i)bytes.push_back(uint8_t(x>>(8*i)));}
    void u8(uint8_t x){bytes.push_back(x);}
    void raw(const void* p,size_t n){auto b=static_cast<const uint8_t*>(p);bytes.insert(bytes.end(),b,b+n);}
};
struct Reader {
    const uint8_t* data;size_t size,offset=0;bool good=true;
    size_t left()const{return size-offset;}
    bool raw(void* p,size_t n){if(!good||n>left()){good=false;return false;}std::memcpy(p,data+offset,n);offset+=n;return true;}
    uint64_t u64(){uint8_t b[8]{};if(!raw(b,8))return 0;uint64_t v=0;for(unsigned i=0;i<8;++i)v|=uint64_t(b[i])<<(8*i);return v;}
    uint32_t u32(){uint8_t b[4]{};if(!raw(b,4))return 0;uint32_t v=0;for(unsigned i=0;i<4;++i)v|=uint32_t(b[i])<<(8*i);return v;}
    uint8_t u8(){uint8_t b=0;raw(&b,1);return b;}
    bool flag(){auto b=u8();if(b>1)good=false;return b!=0;}
};
constexpr uint32_t magic=0x5145534c; // LSEQ
constexpr uint32_t version=1;
constexpr size_t stepBytes=49, sequenceMinimum=67, occurrenceBytes=20;
}
inline std::vector<uint8_t> encode(const Document& doc){
    wire::Writer w;const auto& d=doc.state();
    w.u32(wire::magic);w.u32(wire::version);w.u64(doc.nextId());w.u64(d.edit);w.u8(d.arrangementLoop);
    w.u64(d.pool.size());w.u64(d.arrangement.size());
    for(const auto& s:d.pool){
        w.u64(s->id);w.u8(uint8_t(s->name.size()));if(!s->name.empty())w.raw(s->name.data(),s->name.size());
        w.u32(s->meter.beats);w.u32(s->meter.denominator);w.u32(s->barPreset);w.u64(s->defaultSpan);
        w.u64(s->length.start);w.u64(s->length.end);w.u64(s->loop.start);w.u64(s->loop.end);
        w.u8(s->autoLength);w.u8(s->loopOn);w.u32(uint32_t(s->steps.size()));
        for(const auto& t:s->steps){
            w.u8(t.chord.count);w.raw(t.chord.notes.data(),6);w.raw(t.chord.velocities.data(),6);w.raw(t.chord.name.data(),25);
            w.u64(t.span);w.u8(t.peak);w.u8(t.gate);w.u8(t.mute);
        }
    }
    for(const auto& o:d.arrangement){w.u64(o.id);w.u64(o.sequence);w.u32(o.repeats);}
    return std::move(w.bytes);
}
inline bool decode(Document& document,const void* bytes,size_t size){
    if(!bytes)return false;
    wire::Reader r{static_cast<const uint8_t*>(bytes),size};if(r.u32()!=wire::magic||r.u32()!=wire::version)return false;
    const auto next=r.u64();State d;d.edit=r.u64();d.arrangementLoop=r.flag();
    const auto pools=r.u64(),rows=r.u64();
    if(!r.good||!pools||pools>r.left()/wire::sequenceMinimum||rows>r.left()/wire::occurrenceBytes)return false;
    for(uint64_t i=0;i<pools;++i){
        auto s=std::make_shared<Sequence>();s->id=r.u64();unsigned name=r.u8();if(name>24||name>r.left())return false;
        s->name.resize(name);if(name&&!r.raw(s->name.data(),name))return false;
        s->meter.beats=r.u32();s->meter.denominator=r.u32();s->barPreset=r.u32();s->defaultSpan=r.u64();
        s->length={r.u64(),r.u64()};s->loop={r.u64(),r.u64()};s->autoLength=r.flag();s->loopOn=r.flag();
        unsigned count=r.u32();if(!r.good||count>capacity||count>r.left()/wire::stepBytes)return false;
        s->steps.resize(count);
        for(auto& t:s->steps){
            t.chord.count=r.u8();r.raw(t.chord.notes.data(),6);r.raw(t.chord.velocities.data(),6);r.raw(t.chord.name.data(),25);
            t.span=r.u64();t.peak=r.u8();t.gate=r.u8();t.mute=r.flag();
            if(!r.good||!t.valid())return false;
        }
        if(!s->valid())return false;d.pool.push_back(std::move(s));
    }
    if(rows>r.left()/wire::occurrenceBytes)return false;
    for(uint64_t i=0;i<rows;++i)d.arrangement.push_back({r.u64(),r.u64(),r.u32()});
    return r.good&&!r.left()&&document.restore(std::move(d),next);
}
} // namespace leia::seq
