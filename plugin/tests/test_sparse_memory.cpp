#include "MemoryEdits.h"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <atomic>
using namespace leia::plugin;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(0)
static MusicalMemory make(unsigned n,uint8_t note){
    MusicalMemory m;m.resizeSketch(n);
    for(auto& cell:m.sketch){cell.count=1;cell.notes[0]=note;cell.velocity[0]=100;}
    CHECK(m.valid());return m;
}
int main(){
    MusicalMemory empty;CHECK(empty.valid()&&empty.sketch.empty());
    auto full=make(sketchCapacity,60),small=make(8,64);
    MemoryMeta meta{1,0,0,0,0},decodedMeta{};
    for(const auto* m:{&empty,&small,&full}){
        const auto bytes=encodeMemory(meta,*m);
        // Legacy wire layout is independent of the in-memory representation.
        CHECK(bytes.size()==sizeof(MemoryMeta)+8+128*sizeof(StoredNotes)+m->size*sizeof(StoredNotes));
        MusicalMemory decoded;
        CHECK(decodeMemory(bytes.data(),bytes.size(),decodedMeta,decoded));
        CHECK(decoded.valid()&&decoded.size==m->size);
        CHECK(encodeMemory(decodedMeta,decoded)==bytes);
        if(m->size)CHECK(decoded.sketch.back().notes[0]==m->sketch.back().notes[0]);
    }
    MemoryBank bank;
    CHECK(bank.replace(full,1));
    {
        auto read=bank.acquire();CHECK(read.data&&read.data->size==sketchCapacity);
        for(unsigned i=0;i<32;++i){
            CHECK(bank.replace(i%2?small:empty,i+2));
            CHECK(read.data->size==sketchCapacity&&read.data->sketch.back().notes[0]==60);
        }
    }
    CHECK(bank.replace(small,100));
    std::atomic<bool> started{false},finished{false};
    std::thread writer([&]{
        started.store(true);
        for(unsigned i=0;i<600;++i)CHECK(bank.replace(i%2?small:empty,101+i));
        finished.store(true);
    });
    while(!started.load())std::this_thread::yield();
    unsigned reads=0;
    do{
        auto read=bank.acquire();
        if(!read.data)continue;
        CHECK(read.data->valid());CHECK(read.data->size==0||read.data->size==8);
        const auto revision=read.revision;const auto n=read.data->size;
        std::this_thread::yield();
        CHECK(read.revision==revision&&read.data->size==n);
        if(n)CHECK(read.data->sketch.back().notes[0]==64);
        ++reads;
    }while(!finished.load());
    writer.join();
    MusicalMemory latest;bank.copyTo(latest);CHECK(latest.valid()&&latest.size==8);
    // Full capacity, clear, undo, redo and no allocation for empty storage.
    MemoryEdits edits;MemoryCommand cmd{};cmd.revision=edits.meta().revision;
    cmd.action=static_cast<uint64_t>(MemAction::Store);
    const uint8_t notes[]={60},vels[]={100};
    cmd.capture=Capture::make(60,0,60,0,0,0,0,notes,vels,1,"C");
    CHECK(!edits.apply(full,cmd));
    cmd.action=static_cast<uint64_t>(MemAction::ClearSketch);
    CHECK(edits.apply(full,cmd)&&full.valid()&&full.sketch.empty());
    cmd.revision=edits.meta().revision;cmd.action=static_cast<uint64_t>(MemAction::UndoSketch);
    CHECK(edits.apply(full,cmd)&&full.valid()&&full.size==sketchCapacity);
    cmd.revision=edits.meta().revision;cmd.action=static_cast<uint64_t>(MemAction::RedoSketch);
    CHECK(edits.apply(full,cmd)&&full.valid()&&full.size==0);
    cmd.revision=edits.meta().revision;cmd.action=static_cast<uint64_t>(MemAction::Store);
    CHECK(edits.apply(full,cmd)&&full.valid()&&full.size==1);
    CHECK(full.sketch[0].notes[0]==60);
    std::printf("Sparse musical memory: empty/full/wire/undo/redo/held snapshots and %u concurrent reads passed; object %zu bytes.\n",reads,sizeof(MusicalMemory));
}