#include "ChordsGui.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
using namespace chordsgui;
static void check(bool b,int line){if(!b){std::fprintf(stderr,"FAIL %d\n",line);std::exit(1);}}
#define CHECK(x) check((x),__LINE__)
static bool sameRow(const Row& a,const Row& b){
    return a.header==b.header&&a.name==b.name&&a.numeral==b.numeral&&a.purpose==b.purpose&&
        a.tag==b.tag&&a.value==b.value&&a.current==b.current&&a.tones==b.tones&&a.isDefault==b.isDefault;
}
int main(){
    ChordRouter r;KnobLearn knob;View cached;
    auto compare=[&](int key){
        fillFromRouter(cached,r,key,knob);
        std::array<ChordCandidate,SmartChordMap::kMaxCandidates> last{};
        const auto n=r.map.listSize();std::copy_n(r.map.list(),n,last.begin());
        View fresh;fillFromRouter(fresh,r,key,knob);
        for(unsigned i=0;i<12;++i)CHECK(cached.tiles[i]==fresh.tiles[i]);
        CHECK(cached.listTitle==fresh.listTitle&&cached.rows.size()==fresh.rows.size());
        for(size_t i=0;i<cached.rows.size();++i)CHECK(sameRow(cached.rows[i],fresh.rows[i]));
        CHECK(r.map.listSize()==n);
        for(size_t i=0;i<n;++i){
            const auto& a=last[i];const auto& b=r.map.list()[i];
            CHECK(a.root==b.root&&a.bass==b.bass&&a.type==b.type&&a.kind==b.kind&&a.tag==b.tag&&a.mask==b.mask);
        }
    };
    for(unsigned mode=0;mode<4;++mode){
        r.mode=static_cast<ChordPlayMode>(mode);
        for(unsigned scale=0;scale<unsigned(ScaleMode::Count);++scale){
            SmartChordSettings s{};s.scale=static_cast<ScaleMode>(scale);s.tonic=scale%12;
            CHECK(r.map.setSettings(s));
            for(int k=0;k<12;++k){compare(k);compare(k);}
            r.bypass=!r.bypass;compare(0);compare(0);
            r.snap=!r.snap;compare(1);
            s.colour=static_cast<ChordColour>((scale+1)%unsigned(ChordColour::Count));
            s.range=static_cast<ChordRange>((scale+1)%unsigned(ChordRange::Count));
            s.target=0;
            CHECK(r.map.setSettings(s));compare(2);compare(2);
            r.family=static_cast<ChordFamily>((scale+1)%unsigned(ChordFamily::Count));
            r.shape=0;compare(3);compare(3);
            if(ChordFamilies::size(r.family)>1){r.shape=1;compare(3);}
            StoredChordChoice c{};c.custom=true;c.type=ChordType::Minor;
            CHECK(r.map.setChoice(1,c));compare(1);compare(1);
            r.map.resetAll();compare(1);
        }
    }
    std::puts("PASS: cached and fresh harmony views, list side effects, scale/tonic/mode/bypass/snap/choice invalidation");
    // Same workload, same code, with and without cache hits.
    if(!std::getenv("LEIA_GUI_CACHE_BENCH"))return 0;
    r=ChordRouter{};r.mode=ChordPlayMode::Smart;
    auto measure=[&](bool forceFresh){
        View v;
        constexpr int count=12000;
        size_t checksum=0;
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<count;++i){
            if(forceFresh)v.harmonyKeyValid=false;
            fillFromRouter(v,r,(i/2)%12,knob);
            checksum+=v.rows.size()+v.tiles[0].chord.size();
        }
        const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        std::printf("%s %.2f ms / %d refreshes, checksum %zu\n",forceFresh?"uncached":"cached",ms,count,checksum);
        return checksum;
    };
    for(int repeat=0;repeat<3;++repeat){const auto before=measure(true);CHECK(measure(false)==before);}
}