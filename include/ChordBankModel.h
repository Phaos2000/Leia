// Standalone adapter: the existing router and sketch consume projections.
// DesktopBankEdits owns the graph mutations; these helpers project for playback.
#pragma once
#include "ChordMemory.h"
#include "ChordPins.h"
#include "SharedChordBank.h"
struct DesktopBankTraits {
    static bool valid(const MemoryItem& i){return i.valid();}
    static bool assignable(const MemoryItem& i){return valid(i)&&i.count<=ChordPins::kMaxNotes;}
    static bool equal(const MemoryItem& a,const MemoryItem& b){return a==b;}
    static std::vector<uint8_t> encode(const MemoryItem& i){
        std::vector<uint8_t> b{i.count,uint8_t(i.name.size())};
        for(unsigned j=0;j<i.count;++j){b.push_back(i.notes[j]);b.push_back(i.velocity[j]);}
        b.insert(b.end(),i.name.begin(),i.name.end());return b;
    }
    static bool decode(const uint8_t* b,size_t n,MemoryItem& i){
        if(n<2||!b[0]||b[0]>6||b[1]>24||n!=size_t(2+2*b[0]+b[1]))return false;
        MemoryItem m;m.count=b[0];
        for(unsigned j=0;j<m.count;++j){m.notes[j]=b[2+2*j];m.velocity[j]=b[3+2*j];}
        m.name.assign(reinterpret_cast<const char*>(b+2+2*m.count),b[1]);
        if(!m.valid())return false;
        i=std::move(m);return true;
    }
};
using DesktopChordBank=SharedChordBank<MemoryItem,DesktopBankTraits>;
inline bool migrateDesktopBank(const ChordPins& pins,const ChordMemory& sketch,DesktopChordBank& bank){
    std::array<MemoryItem,128> items{};
    std::array<const MemoryItem*,128> keys{};
    for(unsigned k=0;k<128;++k)if(const auto* p=pins.find(uint8_t(k))){
        auto& m=items[k];m.count=p->count;m.name=p->name;
        for(unsigned j=0;j<m.count;++j){m.notes[j]=p->notes[j];m.velocity[j]=100;}
        keys[k]=&m;
    }
    DesktopChordBank::State s;
    return DesktopChordBank::migrate(keys,sketch.items(),s)&&bank.restore(std::move(s));
}
inline bool projectDesktopBank(const DesktopChordBank& bank,ChordPins& pins,ChordMemory& sketch){
    ChordPins p;ChordMemory m;
    const bool wrap=sketch.wrap();const int page=sketch.page(),cursor=sketch.cursor();
    for(unsigned k=0;k<128;++k)if(const auto* r=bank.assigned(k)){
        const auto& i=r->item;
        uint8_t ordered[6]{};std::copy(i.notes,i.notes+i.count,ordered);std::sort(ordered,ordered+i.count);
        if(!p.set(uint8_t(k),ordered,i.count,i.name))return false;
        p.canUndo[k]=false;p.before[k]={};
    }
    std::vector<MemoryItem> items;items.reserve(bank.state().steps.size());
    for(const auto& o:bank.state().steps){
        const auto* r=bank.record(o.record);
        if(!r)return false;
        items.push_back(r->item);
    }
    if(!m.loadProjection(std::move(items)))return false;
    m.setWrap(wrap);
    if(cursor>=0&&cursor<m.size())m.select(cursor);
    m.setPage(std::min(page,m.pageCount()-1));
    pins=std::move(p);sketch=std::move(m);return true;
}