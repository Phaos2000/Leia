#include "DesktopSmartChordMap.h"
#include <cstdio>
#include <cstdlib>
using namespace mpk225;

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); std::exit(1); } } while(0)
static bool same(const ChordCandidate& a,const ChordCandidate& b) {
    return a.root==b.root && a.bass==b.bass && a.type==b.type &&
           a.kind==b.kind && a.tag==b.tag && a.mask==b.mask;
}
static void compare(const SmartChordMap& a,const DesktopSmartChordMap& b,
                    const SmartChordMap::Selection& x,const SmartChordMap::Selection& y) {
    CHECK(same(x.chord,y.chord));
    CHECK(x.index==y.index && x.count==y.count && x.key==y.key);
    CHECK(x.custom==y.custom && x.choiceMissing==y.choiceMissing);
    CHECK(a.listSize()==b.listSize());
    for(size_t i=0;i<a.listSize();++i) CHECK(same(a.list()[i],b.list()[i]));
}
static void verify(SmartChordMap& a,DesktopSmartChordMap& b,uint8_t key) {
    SmartChordMap::Selection x{},y{};
    const bool ok=a.select(key,x);
    CHECK(ok==b.select(key,y));
    if(ok) compare(a,b,x,y);
}
static uint32_t rng=0xef147139u;
static uint32_t next() { rng=rng*1664525u+1013904223u; return rng; }

int main() {
    SmartChordMap a;
    DesktopSmartChordMap b;
    unsigned long long checks=0;
    for(unsigned scale=0;scale<static_cast<unsigned>(ScaleMode::Count);++scale)
    for(unsigned colour=0;colour<static_cast<unsigned>(ChordColour::Count);++colour)
    for(unsigned range=0;range<static_cast<unsigned>(ChordRange::Count);++range)
    for(unsigned target=0;target<=kMaxLeadTarget;++target)
    for(unsigned tonic=0;tonic<12;++tonic) {
        const SmartChordSettings s{static_cast<uint8_t>(tonic),static_cast<ScaleMode>(scale),
            static_cast<ChordColour>(colour),static_cast<ChordRange>(range),
            target==kMaxLeadTarget?kNoLeadTarget:static_cast<uint8_t>(target)};
        CHECK(a.setSettings(s)==b.setSettings(s));
        for(uint8_t key=0;key<12;++key) {
            verify(a,b,key);
            ++checks;
        }
        // Reverse pass exercises hits, rather than simply rebuilding each key.
        for(int key=11;key>=0;--key) {
            verify(a,b,static_cast<uint8_t>(key));
            ++checks;
        }
    }
    for(unsigned i=0;i<25000;++i) {
        const uint8_t key=static_cast<uint8_t>(next()%12u);
        const unsigned op=(next()>>16)%10u;
        switch(op) {
        case 0: {
            const auto scale=static_cast<ScaleMode>(next()%static_cast<unsigned>(ScaleMode::Count));
            CHECK(a.setScale(scale)==b.setScale(scale)); break;
        }
        case 1: {
            const auto range=static_cast<ChordRange>(next()%static_cast<unsigned>(ChordRange::Count));
            CHECK(a.setRange(range)==b.setRange(range)); break;
        }
        case 2: {
            const auto colour=static_cast<ChordColour>(next()%static_cast<unsigned>(ChordColour::Count));
            auto s=a.settings(); s.colour=colour; s.tonic=key;
            CHECK(a.setSettings(s)==b.setSettings(s)); break;
        }
        case 3: {
            uint8_t target=static_cast<uint8_t>(next()%(kMaxLeadTarget+1u));
            if(target==kMaxLeadTarget)target=kNoLeadTarget;
            CHECK(a.setTarget(target)==b.setTarget(target)); break;
        }
        case 4: {
            SmartChordMap::Selection x{},y{};
            const int delta=static_cast<int>((next()>>16)%201)-100;
            const bool ok=a.step(key,delta,x);
            CHECK(ok==b.step(key,delta,y)); if(ok)compare(a,b,x,y); break;
        }
        case 5: {
            const StoredChordChoice c{true,static_cast<ChordType>(next()%static_cast<unsigned>(ChordType::Count)),static_cast<uint8_t>(next()%12)};
            CHECK(a.setChoice(key,c)==b.setChoice(key,c)); break;
        }
        case 6: a.resetKey(key); b.resetKey(key); break;
        case 7: a.resetAll(); b.resetAll(); break;
        case 8: CHECK(a.adoptBorrowedChoices()==b.adoptBorrowedChoices()); break;
        case 9: { auto copy=b; b=copy; CHECK(a.unavailableChoices()==b.unavailableChoices()); break; }
        }
        for(uint8_t k=0;k<12;++k) {
            verify(a,b,k);
            const auto x=a.choice(k),y=b.choice(k);
            CHECK(x.custom==y.custom && x.type==y.type && x.rootOffset==y.rootOffset);
            ++checks;
        }
        verify(a,b,255);
    }
    std::printf("Desktop SMART cache: %llu matching ordered selections; 25000 mixed operations. Firmware map %zu bytes, desktop map %zu bytes.\n",checks,sizeof(a),sizeof(b));
}
