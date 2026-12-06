#pragma once
// Pure bounded byte FIFO for the PortCls MIDI prototype. No allocation,
// synchronization, OS calls, or interpretation of MIDI byte sequences.
// Caller owns synchronization. Each call copies at most 4096 bytes.
// PortCls partial writes must be multiples of four; a complete final
// write may have any byte count.
namespace leia {
template<unsigned Capacity> class MidiFifo {
    static_assert(Capacity >= 8 && (Capacity & (Capacity-1)) == 0);
    static_assert(Capacity <= 65536);
    unsigned head_=0, size_=0;
    unsigned char data_[Capacity];
public:
    static constexpr unsigned maxTransfer=4096;
    unsigned size() const noexcept {return size_;}
    unsigned space() const noexcept {return Capacity-size_;}
    void clear() noexcept {head_=size_=0;}
    unsigned write(const unsigned char* source,unsigned count) noexcept {
        if(!source || !count) return 0;
        unsigned n=count;
        if(n>space()) n=space();
        if(n>maxTransfer) n=maxTransfer;
        if(n<count) n &= ~3u;
        unsigned tail=(head_+size_)&(Capacity-1);
        for(unsigned i=0;i<n;++i) data_[(tail+i)&(Capacity-1)]=source[i];
        size_+=n;
        return n;
    }
    unsigned read(unsigned char* destination,unsigned count) noexcept {
        if(!destination || !count) return 0;
        unsigned n=count;
        if(n>size_) n=size_;
        if(n>maxTransfer) n=maxTransfer;
        for(unsigned i=0;i<n;++i) destination[i]=data_[(head_+i)&(Capacity-1)];
        head_=(head_+n)&(Capacity-1);
        size_-=n;
        return n;
    }
};
}
