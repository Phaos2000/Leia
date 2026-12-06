#include "ChordFitExplore.h"
#include "ChordsGui.h"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace mpk225;
static void check(bool ok,const char* what){if(!ok){std::cerr<<"FAIL: "<<what<<"\n";std::abort();}}
static MemoryItem chord(std::initializer_list<uint8_t> notes){
    uint8_t n[6]{},v[6]{};unsigned i=0;for(auto note:notes){n[i]=note;v[i++]=90;}return makeMemoryItem(n,v,i,"");
}
static uint16_t mask(const FitSuggestion& f){return pitchClassMask(f.notes,f.count);}
static unsigned countOutside(const FitSuggestion* f,unsigned n){unsigned out=0;for(unsigned i=0;i<n;++i)out+=f[i].outside!=0;return out;}
static void checkList(const FitSuggestion* f,unsigned n,const MemoryItem& prior,const FitContext& ctx){
    std::bitset<4096> seen;for(unsigned i=0;i<n;++i){
        auto m=mask(f[i]);check(m&&m!=pitchClassMask(prior.notes,prior.count),"previous chord excluded");
        check(!seen.test(m),"unique pitch set");seen.set(m);
        check(f[i].item(90).valid(),"playable exact item");check(f[i].outside==outsideCount(f[i].item(90),ctx.tonic,ctx.scale),"outside count");
        if(f[i].purpose=="chromatic mediant")check(fit_explore_detail::quality(f[i].root,m)!=0,"no altered fifth mediant");
    }
}
static void checkUi(){
    ChordRouter r;
    applyAppDefaults(r);
    r.map.setScale(ScaleMode::Major);
    r.map.setTonic(0);
    r.map.setColour(ChordColour::Sevenths);
    r.map.setRange(ChordRange::InKey);
    ChordMemory mem;
    chordsgui::View v{};
    r.lastPlayed=chord({60,64,67});
    r.lastPlayedCount=1;
    r.lastHeard=false;
    r.lastVelocity=90;
    auto outside=[&](){
        unsigned n=0;
        for(int i=0;i<chordsgui::kFitCells;++i){
            check(v.fitSet[i]&&v.fitItem[i].valid(),"UI suggestion playable");
            n+=outsideCount(v.fitItem[i],0,ScaleMode::Major)!=0;
        }
        return n;
    };
    chordsgui::fillMemory(v,mem,r);
    check(outside()==0,"UI in-key");
    r.map.setRange(ChordRange::InKeyPlusSpice);
    chordsgui::fillMemory(v,mem,r);
    check(outside()==2,"UI range invalidates cache");
    check(v.fitFull[0].find("AFTER C")!=std::string::npos&&v.fitFull[0].find("RIGHT-CLICK TO ADD TO SKETCH")!=std::string::npos,"source and action in HINT");
    for(int size=0;size<chordsgui::kMetricsCount;size++)for(bool labels:{false,true})for(bool light:{false,true}){
        using namespace chordsgui;
        useMetrics(size);v.labelsInside=labels;v.light=light;
        const auto& l=layout(v);auto cs=controls(v);
        check(l.rowFit>=l.rowTiles+kTileH&&l.rowFit<l.rowListTitle,"TRY NEXT below tiles");
        check(l.list.y+l.list.h<=l.rowActions&&l.rowMem<l.foot,"list and sketch bounds");
        // Keep-chords: RESET NOTE and RESET ALL sit on the list title row, between TRY NEXT and the list.
        auto skipReset=[&](int id,bool back){while(id==C_RESET_NOTE||id==C_RESET_ALL)id=tabNext(cs,id,back);return id;};
        check(tabNext(cs,C_TILE0+11,false)==C_FIT0&&skipReset(tabNext(cs,C_FIT0+4,false),false)==C_LIST,"tab follows row");
        check(skipReset(tabNext(cs,C_LIST,true),true)==C_FIT0+4,"reverse tab follows row");
        for(int i=0;i<kFitCells;i++){
            auto q=cs[C_FIT0+i].r;
            check(hitTest(cs,q.x+q.w/2,q.y+q.h/2)==C_FIT0+i,"TRY NEXT hit test");
        }
        Canvas canvas(kW,l.h);render(v,canvas,cs);
        for(auto px:canvas.px)check(px<kPaletteCount,"palette bounds");
    }
    chordsgui::useMetrics(0);
    r.auditionCount=1;
    r.map.setRange(ChordRange::Anything);
    chordsgui::fillMemory(v,mem,r);
    check(outside()==2,"UI stays still during audition");
    r.auditionCount=0;
    chordsgui::fillMemory(v,mem,r);
    check(outside()==3,"UI refresh after audition");
    auto saved=v.fitItem[0];
    chordsgui::fillMemory(v,mem,r);
    check(v.fitCacheValid&&v.fitItem[0]==saved,"UI unchanged during idle");
    r.lastVelocity=77;
    chordsgui::fillMemory(v,mem,r);
    check(v.fitCachedVelocity==77,"UI velocity invalidates cache");
    std::cout<<"PASS shared UI range, audition freeze, idle and velocity cache\n";
}

int main(){
    checkUi();
    FitContext ctx{};ctx.colour=ChordColour::Sevenths;
    auto c=chord({60,64,67});FitSuggestion a[5],b[5],d[5];
    check(rankNextExploration(ctx,c,ChordRange::InKey,a,5)==5,"strict count");
    check(rankNext(ctx,c,b,5)==5,"legacy count");
    for(unsigned i=0;i<5;++i)check(a[i].name==b[i].name&&a[i].score==b[i].score&&mask(a[i])==mask(b[i]),"strict order unchanged");
    unsigned n=rankNextExploration(ctx,c,ChordRange::InKeyPlusSpice,a,5);
    check(n==5&&countOutside(a,n)==2,"spice balance");
    bool borrowed=false;for(auto& f:a)borrowed|=f.purpose.find("borrowed")!=std::string::npos;
    check(borrowed,"borrowed harmony offered");
    n=rankNextExploration(ctx,c,ChordRange::Anything,b,5);
    check(n==5&&countOutside(b,n)==3,"anything broader");
    checkList(a,5,c,ctx);checkList(b,5,c,ctx);
    auto resolve=[&](MemoryItem prev,uint8_t root,ScaleMode scale){
        ctx.scale=scale;auto n=rankNextExploration(ctx,prev,ChordRange::InKeyPlusSpice,a,5);
        check(n&&a[0].root==root&&a[0].purpose=="dominant resolution","functional resolution first");
        check(fit_explore_detail::quality(a[0].root,mask(a[0]))!=0,"resolution has defined quality");
        checkList(a,n,prev,ctx);
    };
    resolve(chord({62,66,69,72}),7,ScaleMode::Major);
    resolve(chord({61,65,68,71}),0,ScaleMode::Major);
    resolve(chord({55,59,62,65}),0,ScaleMode::NaturalMinor);
    // All tonics, modes, colours and range policies against exact source pitches.
    unsigned cases=0;
    for(unsigned tonic=0;tonic<12;++tonic)for(unsigned scale=0;scale<unsigned(ScaleMode::Count);++scale)
    for(unsigned colour=0;colour<unsigned(ChordColour::Count);++colour){
        ctx.tonic=uint8_t(tonic);ctx.scale=ScaleMode(scale);ctx.colour=ChordColour(colour);
        auto p=chord({uint8_t(48+tonic),uint8_t(52+tonic),uint8_t(55+tonic)});
        for(auto mode:{ChordRange::InKey,ChordRange::InKeyPlusSpice,ChordRange::Anything}){
            unsigned n=rankNextExploration(ctx,p,mode,a,5);
            check(n<=5,"bounded");checkList(a,n,p,ctx);
            auto repeat=rankNextExploration(ctx,p,mode,d,5);check(n==repeat,"determinism count");
            for(unsigned i=0;i<n;++i)check(a[i].name==d[i].name&&mask(a[i])==mask(d[i])&&a[i].score==d[i].score,"determinism");
            if(mode==ChordRange::InKey){auto m=rankNext(ctx,p,b,5);check(n==m,"legacy count parity");
                for(unsigned i=0;i<n;++i)check(a[i].name==b[i].name&&mask(a[i])==mask(b[i])&&a[i].score==b[i].score,"legacy exact parity");}
            ++cases;
        }
    }
    ctx=FitContext{};ctx.colour=ChordColour::Sevenths;
    unsigned baseline=rankNextExploration(ctx,c,ChordRange::InKeyPlusSpice,b,5);
    for(unsigned t=1;t<12;++t){
        ctx.tonic=uint8_t(t);auto p=chord({uint8_t(60+t),uint8_t(64+t),uint8_t(67+t)});
        unsigned n=rankNextExploration(ctx,p,ChordRange::InKeyPlusSpice,a,5);check(n==baseline,"transpose count");
        for(unsigned i=0;i<n;++i){unsigned m=mask(b[i]);unsigned shifted=((m<<t)|(m>>(12-t)))&0xfff;
            check(mask(a[i])==shifted&&a[i].score==b[i].score,"transposition equivariance");}
    }
    check(rankNextExploration(ctx,MemoryItem{},ChordRange::Anything,a,5)==0,"no source");
    std::cout<<"PASS "<<cases<<" mode/tonic/colour/range contexts, strict parity, contextual resolutions, transposition, determinism and pitch-set uniqueness\n";
}