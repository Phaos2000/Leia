#include "PerformanceActions.h"
#include <cstdio>
#include <cstdlib>
using namespace leia::plugin;
static void ck(bool b,int l){if(!b){std::fprintf(stderr,"FAIL %d\n",l);std::exit(1);}}
#define CHECK(x) ck((x),__LINE__)
int main(){
    PerformanceActions a;
    for(unsigned i=0;i<actionCount;++i){
        CHECK(!a.edge(i,0));CHECK(!a.edge(i,.499));CHECK(a.edge(i,.5));
        CHECK(!a.edge(i,1));CHECK(!a.edge(i,.5));CHECK(!a.edge(i,0));CHECK(a.edge(i,1));
    }
    CHECK(!a.edge(actionCount,1));
    CHECK(!a.pending());
    const uint8_t n[]={60,64,67},v[]={90,90,90};
    const auto cap=Capture::make(60,0,60,0,0,0,1,n,v,3,"C");
    for(unsigned i=0;i<128;++i)CHECK(a.push({i,PerformanceAction::Store,cap}));
    CHECK(!a.push({129,PerformanceAction::Store,cap})&&a.dropped()==1&&a.pending());
    unsigned i=0;
    a.drain([&](const ActionRequest& x){CHECK(x.epoch==i++&&x.capture.note(1)==64);});
    CHECK(i==128&&!a.pending());
    CHECK(a.push({130,PerformanceAction::Pin,cap}));
    a.drain([&](const ActionRequest& x){CHECK(x.epoch==130);});
    CHECK(!a.pending());
    MemoryMeta meta{};meta.revision=17;MemoryCommand cmd{};
    CHECK(commandFor({1,PerformanceAction::Pin,cap},meta,cmd)&&cmd.revision==17&&cmd.action==uint64_t(MemAction::Pin));
    CHECK(!commandFor({1,PerformanceAction::UndoPin,cap},meta,cmd));
    meta.undoLow=uint64_t(1)<<60;
    CHECK(commandFor({1,PerformanceAction::UndoPin,cap},meta,cmd)&&cmd.index==60);
    CHECK(commandFor({1,PerformanceAction::Store,cap},meta,cmd)&&cmd.capture.count()==3);
    CHECK(!commandFor({1,PerformanceAction::Store,{}},meta,cmd));
    CHECK(!commandFor({1,PerformanceAction::Panic,cap},meta,cmd));
    for(unsigned n=0;n<=sketchCapacity;++n){
        CHECK(stepSketch(0,n,true,true)==(n?1u:0u));
        CHECK(stepSketch(0,n,false,true)==n);
        CHECK(stepSketch(0,n,false,false)==(n?1u:0u));
        CHECK(stepSketch(n,n,true,false)==n);
        CHECK(stepSketch(n,n,true,true)==(n?1u:0u));
        CHECK(stepSketch(1,n,false,true)==n);
        CHECK(stepPage(sketchPages-1,n,true)==(n?(n-1)/8:0));
        CHECK(stepPage(0,n,false)==0);
    }
    NavigationCursor nav;
    unsigned cursor=99;
    CHECK(nav.read(1,cursor)&&cursor==0);
    CHECK(nav.step(1,10,true,true)==1&&nav.step(1,10,false,true)==10);
    nav.replace(2,4);
    CHECK(!nav.step(1,10,true,true)&&!nav.read(1,cursor));
    CHECK(nav.step(2,10,true,true)==5&&nav.read(2,cursor)&&cursor==5);
    CHECK(stepPage(1,25,true)==2&&stepPage(2,25,false)==1);
    std::puts("PASS: momentary edges, queue saturation, FIFO reuse, capture conversion and malformed commands");
    std::puts("PASS: 80000 navigation bounds/wrap checks, shared cursor and stale revision rejection");
}