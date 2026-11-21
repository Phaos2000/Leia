#include "EmbeddedSmartChordController.h"
#include <cassert>
#include <cstdio>
using namespace mpk225;

[[maybe_unused]] static void checkFrame(EmbeddedSmartChordController& dev,
                       unsigned& ons, unsigned& offs, uint16_t allowedMask) {
    while (dev.queuedMessages() > 0) {
        const UsbFrame f = dev.takeUsbFrame();
        assert(f.length && f.length <= 8 && f.length % 4 == 0);
        for (unsigned i = 0; i < f.length; i += 4) {
            const unsigned pitch = f.bytes[i+2];
            if (f.bytes[i+1] == 0x90) {
                assert(f.bytes[i] == 9 && f.bytes[i+3] == 91);
                assert(allowedMask & (1u << (pitch % 12u)));
                ++ons;
            } else {
                assert(f.bytes[i+1] == 0x80 && f.bytes[i+3] == 0);
                ++offs;
            }
        }
    }
}

int main() {
    EmbeddedSmartChordController dev{};
#if MPK225_CANDIDATE_SMART_ON_BOOT
    assert(dev.smartEnabled());
    assert(dev.chordEnabled());
    const uint16_t major = SmartHarmony::scaleMask(0, ScaleMode::Major);
    // Actual firmware event path, not merely a Windows tester:
    // C4 produces a scale-compatible chord and releasing C4 ends every voice.
    assert(dev.consume({0xFF,91,60,0}));
    const unsigned cvoices = static_cast<unsigned>(dev.queuedMessages());
    assert(cvoices >= 3 && cvoices <= 5);
    unsigned on=0,off=0;
    checkFrame(dev,on,off,major);
    assert(on == cvoices && off == 0);
    assert(dev.consume({0xFE,0,60,0}));
    checkFrame(dev,on,off,major);
    assert(off == on);
    // Off-scale key: a "spice" chord with that key in the bass (default
    // In key + spice range), never a bare single note.
    on=off=0;
    assert(dev.filter()==HarmonyFilter::Borrowed);
    assert(dev.consume({0xFF,91,61,0}));
    const unsigned csvoices=static_cast<unsigned>(dev.queuedMessages());
    assert(dev.fallbackCount()==0 && csvoices>=3 && csvoices<=5);
    {
        const UsbFrame first=dev.takeUsbFrame();
        assert(first.bytes[1]==0x90 && first.bytes[2]==61); // bass = the key itself
        ++on;
        if (first.length==8) ++on;
    }
    checkFrame(dev,on,off,0xFFF);
    assert(on==csvoices);
    assert(dev.consume({0xFE,0,61,0}));
    checkFrame(dev,on,off,0xFFF);
    assert(off==on);
    // In key only: C# borrows the nearest scale key (C, tie goes down).
    assert(dev.setFilter(HarmonyFilter::Strict)==0);
    on=off=0;
    assert(dev.consume({0xFF,91,61,0}));
    checkFrame(dev,on,off,major);
    assert(on>=3 && dev.fallbackCount()==0);
    assert(dev.consume({0xFE,0,61,0}));
    checkFrame(dev,on,off,major);
    assert(off==on);
    (void)dev.setFilter(HarmonyFilter::Borrowed);
    // Every key on the keybed plays a 2-5 voice chord in every range.
    for (unsigned f=0;f<3;++f) {
        (void)dev.setFilter(static_cast<HarmonyFilter>(f));
        for (unsigned k=36;k<=96;++k) {
            assert(dev.consume({0xFF,91,static_cast<uint8_t>(k),0}));
            const size_t n=dev.queuedMessages();
            assert(n>=2 && n<=5);
            on=off=0;
            checkFrame(dev,on,off,0xFFF);
            assert(dev.consume({0xFE,0,static_cast<uint8_t>(k),0}));
            checkFrame(dev,on,off,0xFFF);
            assert(on==off);
        }
    }
    (void)dev.setFilter(HarmonyFilter::Borrowed);
    assert(dev.fallbackCount()==0);
    // Top key (G9 = 127): planStyled moves the whole voicing into the octave
    // that fits (115..127), so a full in-key chord plays, not a fallback.
    assert(dev.consume({0xFF,91,127,0}));
    const unsigned topVoices=static_cast<unsigned>(dev.queuedMessages());
    assert(dev.fallbackCount()==0 && topVoices>=3 && topVoices<=5);
    on=off=0;
    checkFrame(dev,on,off,major);
    assert(on==topVoices);
    assert(dev.consume({0xFE,0,127,0}));
    checkFrame(dev,on,off,0xFFF);
    assert(off==on);
    // A previous chord influences subsequent G voicing; all notes remain in key.
    on=off=0;
    assert(dev.consume({0xFF,91,67,0}));
    const unsigned gvoices=static_cast<unsigned>(dev.queuedMessages());
    assert(gvoices >= 3 && gvoices <= 5);
    checkFrame(dev,on,off,major);
    assert(on==gvoices);
    assert(dev.consume({0xFE,0,67,0}));
    checkFrame(dev,on,off,major);
    assert(off==on);

    // Backpressure is atomic: no smart history, note ownership, or
    // fallback counter may advance before an event is accepted.
    EmbeddedSmartChordController full{};
    for (unsigned i=0;i<94;++i)
        assert(full.consume({201,23,0,0}));
    assert(full.queuedMessages()==94);
    assert(!full.consume({0xFF,91,127,0}));
    assert(full.queuedMessages()==94);
    assert(full.fallbackCount()==0);
    while (full.queuedMessages())
        full.takeUsbFrame();
    // Accepted after the queue drains: key 127 plays a full chord in the
    // top octave (no fallback), same as the single-device case above.
    assert(full.consume({0xFF,91,127,0}));
    assert(full.queuedMessages()>=3 && full.fallbackCount()==0);
    assert(full.consume({0xFE,0,127,0}));
    while (full.queuedMessages())
        full.takeUsbFrame();
    for (unsigned i=0;i<94;++i)
        assert(full.consume({201,23,0,0}));
    assert(!full.consume({0xFF,91,61,0}));   // spice chord, also atomic
    assert(full.queuedMessages()==94);
    while (full.queuedMessages())
        full.takeUsbFrame();
    assert(full.consume({0xFF,91,61,0}));
    assert(full.queuedMessages()>=3 && full.fallbackCount()==0);
    assert(full.consume({0xFE,0,61,0}));
    // Stop/restart stress: 2000 sequential real key presses/releases.
    for (unsigned i=0;i<2000;++i) {
        const uint8_t key = static_cast<uint8_t>(48+(i%25));
        assert(dev.consume({0xFF,91,key,0}));
        on=off=0;
        checkFrame(dev,on,off,0xFFF);
        assert(on>=1 && on<=5);
        assert(dev.consume({0xFE,0,key,0}));
        checkFrame(dev,on,off,0xFFF);
        assert(off==on);
    }
    // FREE: one family shape on every key, pressed key = root and bass.
    {
        EmbeddedSmartChordController fr{};
        assert(fr.playMode()==ChordPlayMode::Smart);
        assert(!fr.setPlayMode(ChordPlayMode::Fixed));
        assert(fr.setPlayMode(ChordPlayMode::Free) && fr.setFamily(ChordFamily::Minor));
        assert(!fr.setFamilyShape(ChordFamilies::size(ChordFamily::Minor)));
        const uint16_t eMinor=(1u<<4)|(1u<<7)|(1u<<11);
        assert(fr.consume({0xFF,91,64,0}));
        on=off=0; const unsigned n=static_cast<unsigned>(fr.queuedMessages());
        checkFrame(fr,on,off,eMinor);
        assert(on==n && on>=3);
        assert(fr.consume({0xFE,0,64,0}));
        checkFrame(fr,on,off,eMinor);
        assert(off==on);
        const uint16_t fsMinor=(1u<<6)|(1u<<9)|(1u<<1);   // off-scale key still F# minor
        assert(fr.consume({0xFF,91,66,0}));
        on=off=0; checkFrame(fr,on,off,fsMinor); assert(on>=3);
        assert(fr.consume({0xFE,0,66,0}));
        checkFrame(fr,on,off,fsMinor); assert(off==on);
        fr.setFreeSnap(true);                       // C major: C# snaps down to C
        const uint16_t cMinor=(1u<<0)|(1u<<3)|(1u<<7);
        assert(fr.consume({0xFF,91,61,0}));
        on=off=0; checkFrame(fr,on,off,cMinor); assert(on>=3);
        assert(fr.consume({0xFE,0,61,0}));
        checkFrame(fr,on,off,cMinor); assert(off==on);
        assert(fr.setPlayMode(ChordPlayMode::Smart));
    }
    std::puts("PASS: embedded smart mode, shared chord map, spice on off-scale keys, safe fallback/releases, FIFO retry, 2000 plays, FREE family shapes and snap");
#else
    assert(!dev.smartEnabled());
    assert(!dev.chordEnabled());
    assert(dev.consume({0xFF,91,60,0}));
    assert(dev.queuedMessages()==1);
    UsbFrame f=dev.takeUsbFrame();
    assert(f.length==4 && f.bytes[1]==0x90 && f.bytes[2]==60 && f.bytes[3]==91);
    assert(dev.consume({0xFE,0,60,0}));
    f=dev.takeUsbFrame();
    assert(f.length==4 && f.bytes[1]==0x80 && f.bytes[2]==60);
    std::puts("PASS: default embedded adapter keeps normal one-note MIDI passthrough");
#endif
}
