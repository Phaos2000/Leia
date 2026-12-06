#include "midi_fifo.h"
#include <cstdio>
#include <vector>
#include <deque>
#include <random>
#include <algorithm>
#include <cstdlib>

unsigned checks=0;
void check(bool ok,const char* what){
    ++checks;
    if(!ok){ std::fprintf(stderr,"FAIL: %s at check %u\n",what,checks);std::exit(1); }
}
int main(){
    leia::MidiFifo<8> q;
    unsigned char data[]={0x90,60,127,0x80,60,0,0xf0,1,0xf8,0xf7};
    unsigned char out[16]={};
    check(q.size()==0 && q.space()==8,"initial");
    check(q.write(nullptr,9)==0 && q.read(nullptr,9)==0,"null");
    check(q.write(data,3)==3,"three byte write");
    check(q.write(data+3,7)==4,"partial aligned");
    check(q.write(data+7,3)==0,"busy does not overwrite");
    check(q.read(out,5)==5,"read 5");
    check(std::equal(out,out+5,data),"ordered notes");
    check(q.write(data+7,3)==3,"final short write");
    check(q.read(out,16)==5,"wrap read");
    check(std::equal(out,out+5,data+5),"wrap data");
    check(q.read(out,1)==0,"drained");
    check(q.write(data,3)==3,"write before clear");
    q.clear();check(q.size()==0&&q.read(out,3)==0,"no stale data after clear");

    leia::MidiFifo<65536> ring;
    std::vector<unsigned char> bytes(200003);
    for(size_t i=0;i<bytes.size();++i) bytes[i]=static_cast<unsigned char>((i*73u+31u)&127u);
    bytes.front()=0xf0;bytes.back()=0xf7;
    // Deliberately includes real-time bytes within SysEx.
    for(size_t i=513;i+1<bytes.size();i+=997) bytes[i]=0xf8;
    size_t write=0,read=0;
    std::vector<unsigned char> received(bytes.size());
    while(read<bytes.size()){
        if(write<bytes.size()){
            unsigned n=ring.write(bytes.data()+write,static_cast<unsigned>(bytes.size()-write));
            check(n<=4096 && (write+n==bytes.size() || n%4==0),"write contract");
            write+=n;
        }
        if(ring.size()>32000||write==bytes.size()){
            const auto n=ring.read(received.data()+read,337);
            check(n>0,"read progress");
            read+=n;
        }
    }
    check(bytes==received,"large SysEx exact byte equality");

    leia::MidiFifo<256> small;
    std::deque<unsigned char> expected;
    std::mt19937 rng(0x4c454941);
    unsigned char input[400],output[400];
    for(unsigned i=0;i<100000;++i){
        unsigned n=rng()%401u;
        unsigned op=rng()%20u;
        if(op==0){small.clear();expected.clear();}
        else if(op<11){
            for(unsigned j=0;j<n;++j)input[j]=static_cast<unsigned char>(rng());
            unsigned want=(std::min)(n,static_cast<unsigned>(256-expected.size()));
            if(want<n)want&=~3u;
            unsigned actual=small.write(input,n);
            check(actual==want,"fuzz write count");
            for(unsigned j=0;j<actual;++j)expected.push_back(input[j]);
        }else{
            unsigned want=(std::min)(n,static_cast<unsigned>(expected.size()));
            unsigned actual=small.read(output,n);
            check(actual==want,"fuzz read count");
            for(unsigned j=0;j<actual;++j){
                check(output[j]==expected.front(),"fuzz byte");
                expected.pop_front();
            }
        }
        check(small.size()==expected.size()&&small.space()+small.size()==256,"fuzz invariant");
    }
    std::printf("FIFO: %u checks passed (large SysEx, partial writes, wrap, reset, randomized byte order)\n",checks);
}
