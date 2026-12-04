// Plugin adapter: preserve exact existing wire payloads and publish projections
// to the current immutable audio memory snapshot.
#pragma once
#include "MusicalMemory.h"
#include "SharedChordBank.h"
namespace leia::plugin {
struct PluginBankTraits {
    static bool valid(const StoredNotes& i){return i.valid(6,false);}
    static bool assignable(const StoredNotes& i){return i.valid(5,false);}
    static bool equal(const StoredNotes& a,const StoredNotes& b){
        return a.count==b.count&&a.notes==b.notes&&a.velocity==b.velocity&&a.name==b.name;
    }
    static std::vector<uint8_t> encode(const StoredNotes& i){
        std::vector<uint8_t> b{i.count};
        b.insert(b.end(),i.notes.begin(),i.notes.end());
        b.insert(b.end(),i.velocity.begin(),i.velocity.end());
        for(char c:i.name)b.push_back(uint8_t(c));
        return b;
    }
    static bool decode(const uint8_t* b,size_t n,StoredNotes& i){
        if(n!=38)return false;
        StoredNotes m;m.count=b[0];
        std::copy_n(b+1,6,m.notes.begin());std::copy_n(b+7,6,m.velocity.begin());
        for(unsigned j=0;j<25;++j)m.name[j]=char(b[13+j]);
        if(!valid(m))return false;
        i=m;return true;
    }
};
using PluginChordBank=SharedChordBank<StoredNotes,PluginBankTraits>;
inline bool migratePluginBank(const MusicalMemory& old,PluginChordBank& bank){
    if(!old.valid())return false;
    std::array<const StoredNotes*,128> keys{};
    for(unsigned k=0;k<128;++k)if(old.pins[k].count)keys[k]=&old.pins[k];
    PluginChordBank::State s;
    return PluginChordBank::migrate(keys,old.sketch,s)&&bank.restore(std::move(s));
}
inline bool projectPluginBank(const PluginChordBank& bank,MusicalMemory& out){
    MusicalMemory m;
    for(unsigned k=0;k<128;++k)if(const auto* r=bank.assigned(k))m.pins[k]=r->item;
    m.resizeSketch(unsigned(bank.state().steps.size()));
    for(unsigned i=0;i<m.size;++i){
        const auto* r=bank.record(bank.state().steps[i].record);
        if(!r)return false;
        m.sketch[i]=r->item;
    }
    if(!m.valid())return false;
    out=std::move(m);return true;
}
}