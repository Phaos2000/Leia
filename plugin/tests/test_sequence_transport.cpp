#include "SequenceTransport.h"
#include "NoteRouter.h"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <tuple>
#include <chrono>
using namespace leia::seq;
using leia::plugin::NoteRouter;
static void check(bool b,int line){if(!b){std::printf("FAIL %d\n",line);std::abort();}}
#define CHECK(x) check((x),__LINE__)
static Chord note(uint8_t n,uint8_t v=100){return Chord::fromMemory(makeMemoryItem(&n,&v,1));}
static void publish(PlanMailbox& mb,const Document& doc){PlaybackPlan p;CHECK(compilePlaybackPlan(doc,p));CHECK(mb.publish(std::move(p)));}
struct Rig {
    PlanMailbox mb;Transport t{mb};NoteRouter router;
    int64_t frame=0;std::vector<std::tuple<int64_t,bool,int,int>> events;
    explicit Rig(double sr){router.setupClock(sr);}
    auto output(){return [this](NoteRouter::Output e){events.emplace_back(frame+e.offset,e.on,e.pitch,e.velocity);};}
    auto release(){return [this](int at){router.stopSequence(at,output());};}
    void block(int n,double sr,double bpm,bool valid=true){
        if(t.beginBlock(n,sr,bpm,valid,release())){
            t.dispatchThrough(n-1,[&](int at){if(at>0)router.advance(at-1,output());},release(),
              [&](int at,const Attack& a){CHECK(router.startSequence(a.notes.data(),a.velocity.data(),a.count,0,at,output()));});
        }
        router.advance(n-1,output());router.finishBlock(n);t.finishBlock();frame+=n;
    }
};
static auto run(double sr,const std::vector<int>& sizes){
    Document d;auto id=d.state().edit;CHECK(d.append(id,note(60)));CHECK(d.append(id,note(60)));
    CHECK(d.timing(id,0,ppq,100,0,false));CHECK(d.timing(id,1,ppq,50,80,false));
    CHECK(d.length(id,{0,2*ppq}));CHECK(d.loop(id,{0,2*ppq},true));
    Rig r(sr);publish(r.mb,d);CHECK(r.t.start(Scope::Sequence,id,r.release()));
    size_t n=0;while(r.events.size()<2048)r.block(sizes[n++%sizes.size()],sr,137.3);
    r.events.resize(2048);return r.events;
}
int main(){
    for(double sr:{44100.,48000.,96000.}){
        auto a=run(sr,{512}),b=run(sr,{17,127,512,1024,61,256});CHECK(a==b);
        CHECK(std::get<1>(a[0])&&std::get<0>(a[0])==0);
        CHECK(!std::get<1>(a[1])&&std::get<1>(a[2])&&std::get<0>(a[1])==std::get<0>(a[2]));
        for(size_t i=0;i<a.size();i+=4){
            auto expected=static_cast<long double>(i/4)*2*60.L*sr/137.3L;
            CHECK(std::abs(std::get<0>(a[i])-expected)<=1.0001L);
        }
    }
    Document d;auto id=d.state().edit;CHECK(d.append(id,note(60)));CHECK(d.append(id,note(62)));
    CHECK(d.length(id,{0,2*ppq}));CHECK(d.loop(id,{0,2*ppq},true));
    Rig r(48000);publish(r.mb,d);CHECK(r.t.start(Scope::Sequence,id,r.release()));
    r.block(12000,48000,120);CHECK(r.events.size()==1);
    CHECK(d.timing(id,1,ppq,100,60,false));publish(r.mb,d);r.block(12001,48000,120);
    CHECK(r.events.size()==3&&std::get<3>(r.events[2])==60); // next authored onset
    r.block(1200,48000,120,false);CHECK(r.events.size()==4&&!r.t.running()&&r.t.armed());
    r.block(1200,48000,120,false);CHECK(r.events.size()==4);
    r.block(1000,48000,120);CHECK(r.events.size()==4); // no historical chase
    CHECK(r.t.seek(ppq/2,r.release()));r.block(12001,48000,120);
    CHECK(r.events.size()==5&&std::get<2>(r.events.back())==62);
    r.t.stop(0,r.release());CHECK(r.events.size()==6);
    // Structural changes only at a completed pass. Delete currently active
    // occurrence: stop at its boundary, never silently play another row.
    Document a;auto x=a.state().edit;CHECK(a.append(x,note(65)));CHECK(a.length(x,{0,ppq}));
    auto y=a.create();CHECK(a.append(y,note(67)));CHECK(a.length(y,{0,ppq}));
    auto o=a.insertOccurrence(x,0,2);CHECK(o&&a.insertOccurrence(y,1));
    Rig z(48000);publish(z.mb,a);CHECK(z.t.start(Scope::Arrangement,0,z.release()));z.block(12000,48000,120);
    CHECK(a.retarget(o,y));publish(z.mb,a);CHECK(z.t.pendingStructure());z.block(12001,48000,120);CHECK(!z.t.pendingStructure());
    CHECK(z.events.size()==3&&std::get<2>(z.events.back())==67&&z.t.repeat()==1);
    CHECK(a.removeOccurrence(o));publish(z.mb,a);z.block(24000,48000,120);
    CHECK(!z.t.armed()&&z.events.size()==4);
    // Snapshot mailbox stress with actual immutable plan payloads, not a
    // reference-counted pointer. Consumer only reads pinned data.
    PlanMailbox mailbox;std::atomic<bool> done{false};std::thread producer([&]{
        for(uint64_t i=1;i<=10000;++i){PlaybackPlan p;p.revision=i;p.structure=(i-1)/20+1;
            p.sequences.resize(1);p.sequences[0].id=i;p.sequences[0].onsets.resize(i%20==0?9999:32,i);
            while(!mailbox.publish(std::move(p)))std::this_thread::yield();}
        done.store(true,std::memory_order_release);
    });
    uint64_t last=0;size_t count=0;while(!done.load(std::memory_order_acquire)){
        if(++count%31)mailbox.onset();else mailbox.boundary();
        if(auto* p=mailbox.current()){CHECK(p->revision>=last);last=p->revision;CHECK(p->sequences[0].id==last&&p->sequences[0].onsets.back()==last);}
    }
    producer.join();mailbox.boundary();CHECK(mailbox.current()->revision==10000);mailbox.shutdown();
    // Capacity profile: dense authored notes, optimized native transport and router.
    Document full;auto sid=full.state().edit;auto state=full.state();auto filled=std::make_shared<Sequence>(*state.find(sid));
    Step step;step.chord=note(60);step.span=ppq/16;step.gate=50;
    filled->steps.assign(capacity,step);CHECK(filled->grow());state.pool[0]=filled;
    CHECK(full.restore(state,full.nextId()));CHECK(full.loop(sid,filled->length,true));
    Rig load(48000);load.events.reserve(100000);publish(load.mb,full);CHECK(load.t.start(Scope::Sequence,sid,load.release()));
    auto start=std::chrono::steady_clock::now();
    constexpr int blocks=50000;for(int i=0;i<blocks;++i)load.block(512,48000,120);
    auto duration=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count();
    load.t.stop(0,load.release());CHECK(!load.events.empty()&&load.events.size()%2==0);
    std::printf("9999 active cells: %.3f us/512-frame block, %zu note events, authored Step payload %zu bytes\n",duration/blocks,load.events.size(),sizeof(Step)*capacity);
    std::puts("PASS: native router-backed transport; block partition invariance 44.1/48/96k, next-onset parameter edit, structural boundary, external clock wait/loss, seek, 10000 snapshot publications");
}
