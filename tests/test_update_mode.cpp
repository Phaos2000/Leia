// Update-mode request and handover reproduced from stock MPK225 v1.02.
// Pure host test with a recording fake hardware layer: nothing is sent
// to a keyboard and no flash is touched.
#include "Mpk225UpdateMode.h"
#include "EmbeddedSmartChordController.h"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace mpk225;
using namespace mpk225::update_mode;

namespace {

enum Op : uint8_t { Disconnect, Read, Unlock, Clear, Erase, Program, Lock, Delay, Nvic, Vtor, Jump, StopTick };
struct Call { Op op; uint32_t a; uint32_t b; };

struct FakeHal {
    Call log[1200];
    unsigned calls = 0;
    uint8_t flash[kFlashPageBytes];
    bool eraseOk = true;
    unsigned programFailAt = 0xFFFFFFFFu;  // halfword index that fails
    FakeHal() {
        static const char kOld[] = "AD4A_Richard";
        std::memset(flash, 0xFF, sizeof flash);
        std::memcpy(flash, kOld, 12);
        flash[12] = 0; flash[13] = 1; flash[14] = 0; flash[15] = 2;
        flash[100] = 0x5A;  // something else on the page that must survive
    }
    void add(Op op, uint32_t a = 0, uint32_t b = 0) {
        assert(calls < 1200);
        log[calls++] = Call{op, a, b};
    }
    void usbDisconnect() { add(Disconnect); }
    void readFlash(uint32_t address, uint8_t* out, unsigned n) {
        add(Read, address, n);
        std::memcpy(out, flash, n);
    }
    void flashUnlock() { add(Unlock); }
    void flashClearFlags(uint32_t f) { add(Clear, f); }
    bool flashErasePage(uint32_t address) {
        add(Erase, address);
        if (eraseOk) std::memset(flash, 0xFF, sizeof flash);
        return eraseOk;
    }
    bool flashProgramHalfword(uint32_t address, uint16_t v) {
        add(Program, address, v);
        const unsigned i = address - kTokenPageAddress;
        if (i / 2 == programFailAt) return false;
        flash[i] = static_cast<uint8_t>(v);
        flash[i + 1] = static_cast<uint8_t>(v >> 8);
        return true;
    }
    void flashLock() { add(Lock); }
    void delayTicks(uint32_t t) { add(Delay, t); }
    void stopSysTick() { add(StopTick); }
    void nvicDisableAndClearAll() { add(Nvic); }
    void setVectorTable(uint32_t base) { add(Vtor, base); }
    void jumpToBootloader(uint32_t base) { add(Jump, base); }
};

// Standard USB-MIDI 1.0 packetising of one SysEx message on one cable.
struct Packets {
    uint8_t p[1400][4];
    unsigned n = 0;
    unsigned next = 0;
    void raw(uint8_t b0, uint8_t b1, uint8_t b2 = 0, uint8_t b3 = 0) {
        assert(n < 1400);
        p[n][0] = b0; p[n][1] = b1; p[n][2] = b2; p[n][3] = b3;
        ++n;
    }
    void sysex(const uint8_t* m, unsigned len, uint8_t cable = 0) {
        const uint8_t hi = static_cast<uint8_t>(cable << 4);
        unsigned i = 0;
        while (len - i > 3) { raw(hi | 4u, m[i], m[i + 1], m[i + 2]); i += 3; }
        const unsigned left = len - i;
        raw(static_cast<uint8_t>(hi | (4u + left)), m[i],
            left > 1 ? m[i + 1] : 0, left > 2 ? m[i + 2] : 0);
    }
    bool operator()(uint8_t out[4]) {
        if (next == n) return false;
        std::memcpy(out, p[next++], 4);
        return true;
    }
};

const uint8_t kRequest[8] = {0xF0, 0x47, 0x00, 0x23, 0x72, 0x00, 0x00, 0xF7};

// Feed every packet, then parse until nothing is complete.
ParseResult run(UpdateModeHandler<FakeHal>& h, Packets& s) {
    ParseResult last = ParseResult::Idle;
    for (unsigned guard = 0; guard < 400; ++guard) {
        const ParseResult r = h.service(s);
        if (r == ParseResult::EnterUpdate) return r;
        if (r != ParseResult::Idle) last = r;
        if (s.next == s.n && !h.assembler().complete()) return last;
    }
    assert(false);
    return last;
}

bool triggers(Packets& s) {
    FakeHal hal;
    SysExStorage store; UpdateModeHandler<FakeHal> h(hal, store);
    return run(h, s) == ParseResult::EnterUpdate && h.handedOver();
}

bool triggersMessage(const uint8_t* m, unsigned len, uint8_t cable = 0) {
    Packets s;
    s.sysex(m, len, cable);
    return triggers(s);
}

void exactHandover() {
    FakeHal hal;
    SysExStorage store; UpdateModeHandler<FakeHal> h(hal, store);
    Packets s;
    s.sysex(kRequest, 8);
    assert(s.n == 3);  // 04 F0 47 00 | 04 23 72 00 | 06 00 F7 00
    assert(h.service(s) == ParseResult::EnterUpdate && h.handedOver());

    // Exactly what 0x08010D68 does, in order.
    unsigned k = 0;
    auto expect = [&](Op op, uint32_t a = 0, uint32_t b = 0) {
        assert(k < hal.calls);
        const Call c = hal.log[k++];
        assert(c.op == op && c.a == a && c.b == b);
    };
    expect(Disconnect);
    expect(Read, 0x08033800u, 0x800);
    expect(Unlock);
    expect(Clear, 0x35);
    expect(Erase, 0x08033800u);
    expect(Unlock);
    expect(Clear, 0x35);
    expect(Program, 0x08033800u, 0x0301);  // bytes 01 03, low byte first
    expect(Program, 0x08033802u, 0x0402);  // bytes 02 04
    expect(Program, 0x08033804u, tokenHalfword('_', 'R'));
    uint8_t page[kFlashPageBytes];
    std::memset(page, 0xFF, sizeof page);
    const uint8_t head[16] = {1, 3, 2, 4, '_', 'R', 'i', 'c', 'h', 'a', 'r', 'd', 0, 1, 0, 2};
    std::memcpy(page, head, 16);
    page[100] = 0x5A;
    for (unsigned i = 6; i < kFlashPageBytes; i += 2)
        expect(Program, 0x08033800u + i, tokenHalfword(page[i], page[i + 1]));
    expect(Lock);
    expect(Lock);
    expect(Delay, 10000);
    expect(StopTick);  // deliberate: SysTick off, as at power-on
    expect(Nvic);
    expect(Vtor, 0x08000000u);
    expect(Jump, 0x08000000u);
    assert(k == hal.calls);

    // Net flash effect: "AD4A" becomes 01 03 02 04, the rest is kept.
    const uint8_t want[16] = {1, 3, 2, 4, '_', 'R', 'i', 'c', 'h', 'a', 'r', 'd', 0, 1, 0, 2};
    assert(std::memcmp(hal.flash, want, 16) == 0);
    assert(hal.flash[100] == 0x5A && hal.flash[2047] == 0xFF);
    static_assert(kHandoverDelayCoreCycles == 48000000u, "4800-cycle SysTick x 10000");
}

void tokenAlreadyPresent() {
    FakeHal hal;
    hal.flash[0] = 1; hal.flash[1] = 3; hal.flash[2] = 2; hal.flash[3] = 4;
    SysExStorage store; UpdateModeHandler<FakeHal> h(hal, store);
    Packets s;
    s.sysex(kRequest, 8);
    assert(h.service(s) == ParseResult::EnterUpdate);
    const Op want[] = {Disconnect, Read, Delay, StopTick, Nvic, Vtor, Jump};
    assert(hal.calls == 7);
    for (unsigned i = 0; i < 7; ++i) assert(hal.log[i].op == want[i]);
}

void flashFailures() {
    {   // Erase fails: no programming, one lock, page left as the erase left it.
        FakeHal hal;
        hal.eraseOk = false;
        uint8_t page[kFlashPageBytes];
        assert(!writeBootToken(hal, page));
        const Op want[] = {Read, Unlock, Clear, Erase, Lock};
        assert(hal.calls == 5);
        for (unsigned i = 0; i < 5; ++i) assert(hal.log[i].op == want[i]);
    }
    {   // Programming stops at the first failed halfword.
        FakeHal hal;
        hal.programFailAt = 3;
        uint8_t page[kFlashPageBytes];
        assert(writeBootToken(hal, page));
        unsigned programs = 0;
        for (unsigned i = 0; i < hal.calls; ++i) programs += hal.log[i].op == Program;
        assert(programs == 4);
        assert(hal.log[hal.calls - 1].op == Lock && hal.log[hal.calls - 2].op == Lock);
    }
}

void nearMisses() {
    // Cables 0, 1, 3 trigger (one SysEx state); cable 2 is the DIN cable.
    assert(triggersMessage(kRequest, 8, 0));
    assert(triggersMessage(kRequest, 8, 1));
    assert(triggersMessage(kRequest, 8, 3));
    assert(!triggersMessage(kRequest, 8, 2));
    // Cables 4-15 reach the buffer in v1.02 too (the firmware USB layer
    // discards unadvertised cables before this point).
    assert(triggersMessage(kRequest, 8, 5));

    // Any device byte; trailing bytes before F7 are ignored.
    const uint8_t dev7f[8] = {0xF0, 0x47, 0x7F, 0x23, 0x72, 0x00, 0x00, 0xF7};
    assert(triggersMessage(dev7f, 8));
    const uint8_t trailing[10] = {0xF0, 0x47, 0x00, 0x23, 0x72, 0x00, 0x00, 0x11, 0x22, 0xF7};
    assert(triggersMessage(trailing, 10));

    // Another model, another command, another manufacturer, a payload.
    const uint8_t m24[8] = {0xF0, 0x47, 0x00, 0x24, 0x72, 0x00, 0x00, 0xF7};
    const uint8_t m25[8] = {0xF0, 0x47, 0x00, 0x25, 0x72, 0x00, 0x00, 0xF7};
    const uint8_t m26[8] = {0xF0, 0x47, 0x00, 0x26, 0x72, 0x00, 0x00, 0xF7};
    const uint8_t c70[8] = {0xF0, 0x47, 0x00, 0x23, 0x70, 0x00, 0x00, 0xF7};
    const uint8_t c76[8] = {0xF0, 0x47, 0x00, 0x23, 0x76, 0x00, 0x00, 0xF7};
    const uint8_t roland[8] = {0xF0, 0x41, 0x00, 0x23, 0x72, 0x00, 0x00, 0xF7};
    const uint8_t payload[9] = {0xF0, 0x47, 0x00, 0x23, 0x72, 0x00, 0x01, 0x00, 0xF7};
    assert(!triggersMessage(m24, 8) && !triggersMessage(m25, 8) && !triggersMessage(m26, 8));
    assert(!triggersMessage(c70, 8) && !triggersMessage(c76, 8));
    assert(!triggersMessage(roland, 8) && !triggersMessage(payload, 9));

    // The vendor updater's own sequence: 0x23, then 0x24, then 0x25.
    {
        Packets s;
        s.sysex(kRequest, 8); s.sysex(m24, 8); s.sysex(m25, 8);
        assert(triggers(s));
    }
    // 0x24 then 0x23 in one transfer: the 0x24 message is consumed by its
    // own length (payload + 8) and the 0x23 request behind it still runs.
    {
        Packets s;
        s.sysex(m24, 8); s.sysex(kRequest, 8);
        FakeHal hal;
        SysExStorage store; UpdateModeHandler<FakeHal> h(hal, store);
        assert(h.service(s) == ParseResult::Consumed);
        assert(h.assembler().complete() && h.assembler().length() == 8);
        assert(h.poll() == ParseResult::EnterUpdate);
    }
    // A foreign SysEx in the same transfer makes v1.02 discard everything.
    {
        Packets s;
        s.sysex(roland, 8); s.sysex(kRequest, 8);
        FakeHal hal;
        SysExStorage store; UpdateModeHandler<FakeHal> h(hal, store);
        assert(h.service(s) == ParseResult::Consumed);
        assert(!h.assembler().complete() && h.assembler().length() == 0);
        assert(h.poll() == ParseResult::Idle && !h.handedOver());
        Packets again;
        again.sysex(kRequest, 8);
        assert(run(h, again) == ParseResult::EnterUpdate);
    }

    // Truncated: shorter than 8 bytes.
    const uint8_t shortMsg[6] = {0xF0, 0x47, 0x00, 0x23, 0x72, 0xF7};
    assert(!triggersMessage(shortMsg, 6));
    // Truncated with no F7: the next request is appended to it and fails
    // (payload byte becomes F0); a second request then works.
    {
        Packets s;
        s.raw(0x04, 0xF0, 0x47, 0x00);
        s.raw(0x04, 0x23, 0x72, 0x00);
        s.sysex(kRequest, 8);
        FakeHal hal;
        SysExStorage store; UpdateModeHandler<FakeHal> h(hal, store);
        assert(run(h, s) == ParseResult::Consumed && !h.handedOver());
        Packets again;
        again.sysex(kRequest, 8);
        assert(run(h, again) == ParseResult::EnterUpdate);
    }
}

void interleavedAndSplit() {
    // Realtime F8-FC on cable 0/1 is handled before the SysEx path.
    for (uint8_t rt = 0xF8; rt <= 0xFC; ++rt) {
        Packets s;
        s.raw(0x04, 0xF0, 0x47, 0x00);
        s.raw(0x1F, rt);
        s.raw(0x04, 0x23, 0x72, 0x00);
        s.raw(0x0F, rt);
        s.raw(0x06, 0x00, 0xF7);
        assert(triggers(s));
    }
    // FE (active sensing) on cable 0 is fed and lands inside the message.
    {
        Packets s;
        s.raw(0x04, 0xF0, 0x47, 0x00);
        s.raw(0x0F, 0xFE);
        s.raw(0x04, 0x23, 0x72, 0x00);
        s.raw(0x06, 0x00, 0xF7);
        assert(!triggers(s));
    }
    // F8 on cable 3 is not filtered and also breaks it.
    {
        Packets s;
        s.raw(0x04, 0xF0, 0x47, 0x00);
        s.raw(0x3F, 0xF8);
        s.raw(0x04, 0x23, 0x72, 0x00);
        s.raw(0x06, 0x00, 0xF7);
        assert(!triggers(s));
    }
    // Channel messages on cables 0/1 do not touch the SysEx state.
    {
        Packets s;
        s.raw(0x04, 0xF0, 0x47, 0x00);
        s.raw(0x09, 0x90, 60, 100);
        s.raw(0x1B, 0xB0, 7, 100);
        s.raw(0x04, 0x23, 0x72, 0x00);
        s.raw(0x06, 0x00, 0xF7);
        assert(triggers(s));
    }
    // Packets of one message spread over cables 0, 1 and 3.
    {
        Packets s;
        s.raw(0x04, 0xF0, 0x47, 0x00);
        s.raw(0x14, 0x23, 0x72, 0x00);
        s.raw(0x36, 0x00, 0xF7);
        assert(triggers(s));
    }
    // Single-byte CIN F packets, and every 4/5/6/7 ending.
    {
        Packets s;
        for (unsigned i = 0; i < 8; ++i) s.raw(0x0F, kRequest[i]);
        assert(triggers(s));
        const uint8_t nine[9] = {0xF0, 0x47, 0x00, 0x23, 0x72, 0x00, 0x00, 0x00, 0xF7};
        const uint8_t ten[10] = {0xF0, 0x47, 0x00, 0x23, 0x72, 0x00, 0x00, 0x00, 0x00, 0xF7};
        assert(triggersMessage(nine, 9));   // ends with CIN 5
        assert(triggersMessage(ten, 10));   // ends with CIN 6
        assert(!triggersMessage(kRequest, 7));  // F7 missing: 7 bytes < 8
    }
    // Split across USB transfers / service calls.
    {
        FakeHal hal;
        SysExStorage store; UpdateModeHandler<FakeHal> h(hal, store);
        Packets a, b;
        a.raw(0x04, 0xF0, 0x47, 0x00);
        a.raw(0x04, 0x23, 0x72, 0x00);
        b.raw(0x06, 0x00, 0xF7);
        assert(h.service(a) == ParseResult::Idle && h.assembler().inSysEx());
        assert(h.service(b) == ParseResult::EnterUpdate);
    }
    // F0 7E (universal) swallows the next packet on that cable.
    {
        FakeHal hal;
        SysExStorage store; UpdateModeHandler<FakeHal> h(hal, store);
        Packets s;
        s.raw(0x04, 0xF0, 0x7E, 0x7F);
        s.sysex(kRequest, 8);
        assert(run(h, s) != ParseResult::EnterUpdate && !h.handedOver());
        Packets again;
        again.sysex(kRequest, 8);
        assert(run(h, again) == ParseResult::EnterUpdate);
    }
    {   // ...but only on that cable.
        Packets s;
        s.raw(0x14, 0xF0, 0x7E, 0x7F);
        s.sysex(kRequest, 8, 0);
        assert(triggers(s));
    }
    // Routes.
    {
        SysExStorage astore; V102SysExAssembler a(astore);
        const uint8_t id1[4] = {0x04, 0xF0, 0x7E, 0x7F};
        const uint8_t id2[4] = {0x07, 0x06, 0x01, 0xF7};
        const uint8_t rt[4] = {0x0F, 0xF8, 0, 0};
        const uint8_t din[4] = {0x24, 0xF0, 0x47, 0x00};
        const uint8_t clk3[4] = {0x3F, 0xF8, 0, 0};
        assert(a.feed(id1) == PacketRoute::Universal);
        assert(a.feed(id2) == PacketRoute::IdentityRequest);
        assert(a.feed(rt) == PacketRoute::Handled);
        assert(a.feed(din) == PacketRoute::ToDin);
        assert(a.feed(clk3) == PacketRoute::Fed && a.length() == 0);  // S==0, not F0
    }
    // A stray end packet with no SysEx open marks the buffer complete with
    // nothing appended; the parse then clears it.
    {
        SysExStorage astore; V102SysExAssembler a(astore);
        const uint8_t stray[4] = {0x05, 0xF7, 0, 0};
        assert(a.feed(stray) == PacketRoute::Fed && a.complete() && a.length() == 0);
        assert(a.parse() == ParseResult::Consumed && !a.complete());
    }
}

void overflowAndBackpressure() {
    SysExStorage astore; V102SysExAssembler a(astore);
    const uint8_t start[4] = {0x04, 0xF0, 0x01, 0x02};
    const uint8_t data[4] = {0x04, 0x03, 0x04, 0x05};
    a.feed(start);
    for (unsigned i = 1; i < 682; ++i) a.feed(data);
    assert(a.length() == 2046);
    a.feed(data);                        // 2049 > 0x800: length reset, no copy
    assert(a.length() == 0 && a.inSysEx());
    a.feed(data);
    assert(a.length() == 3);

    // While a complete message waits, the source is not read (v1.02 does
    // not re-arm the OUT endpoint). 17 packets: one transfer is 16.
    FakeHal hal;
    SysExStorage store; UpdateModeHandler<FakeHal> h(hal, store);
    Packets s;
    const uint8_t m24[8] = {0xF0, 0x47, 0x00, 0x24, 0x72, 0x00, 0x00, 0xF7};
    s.sysex(m24, 8);
    s.sysex(kRequest, 8);
    for (unsigned i = 0; i < 11; ++i) s.raw(0x0F, 0xF8);
    assert(s.n == 17);
    assert(h.service(s) == ParseResult::Consumed && s.next == 16);
    assert(h.assembler().complete());
    assert(h.service(s) == ParseResult::EnterUpdate && s.next == 16);
}

// The firmware's buffer sits in a NOLOAD section and is never cleared.
// Stale bytes that spell a whole request must not trigger by themselves.
void uninitialisedStorage() {
    for (unsigned fill = 0; fill < 2; ++fill) {
        FakeHal hal;
        SysExStorage store;
        for (unsigned i = 0; i < kBufferCapacity; ++i)
            store[i] = fill ? kRequest[i % 8] : static_cast<uint8_t>(0xF7 - (i & 1u) * 7u);
        UpdateModeHandler<FakeHal> h(hal, store);
        Packets s;
        s.raw(0x05, 0xF7);                    // stray end: complete, length 0
        s.raw(0x06, 0x00, 0xF7);              // end with no F0: nothing appended
        s.raw(0x07, 0x47, 0x00, 0xF7);
        const uint8_t shortMsg[6] = {0xF0, 0x47, 0x00, 0x23, 0x72, 0xF7};
        s.sysex(shortMsg, 6);                 // 6 bytes appended over stale ones
        assert(run(h, s) == ParseResult::Consumed && !h.handedOver() && hal.calls == 0);
        Packets again;
        again.sysex(kRequest, 8);
        assert(run(h, again) == ParseResult::EnterUpdate && h.handedOver());
    }
}

// The handler shares no state with the chord/pad/LCD code: the request
// works with the keyboard in SMART or FREE play and in the plain build.
void allBuildsAndModes() {
    EmbeddedSmartChordController dev{};
#if MPK225_CANDIDATE_SMART_ON_BOOT
    const ChordPlayMode modes[2] = {ChordPlayMode::Smart, ChordPlayMode::Free};
    for (const ChordPlayMode mode : modes) {
        assert(dev.setPlayMode(mode) && dev.playMode() == mode);
        assert(dev.consume({0xFF, 91, 60, 0}));
        assert(triggersMessage(kRequest, 8));
        assert(dev.consume({0xFE, 0, 60, 0}));
        assert(triggersMessage(kRequest, 8));
    }
    std::printf("  build: SMART (Smart and Free play modes)\n");
#elif MPK225_CANDIDATE_CHORD_ON_BOOT
    assert(dev.chordEnabled());
    assert(dev.consume({0xFF, 91, 60, 0}));
    assert(triggersMessage(kRequest, 8));
    std::printf("  build: chord\n");
#else
    assert(!dev.chordEnabled());
    assert(dev.consume({0xFF, 91, 60, 0}));
    assert(triggersMessage(kRequest, 8));
    std::printf("  build: plain\n");
#endif
}

}  // namespace

int main() {
    exactHandover();
    tokenAlreadyPresent();
    flashFailures();
    nearMisses();
    interleavedAndSplit();
    overflowAndBackpressure();
    uninitialisedStorage();
    allBuildsAndModes();
    std::printf("PASS: update-mode request and handover match v1.02 "
                "(model 0x23, command 0x72, token 01 03 02 04 at 0x08033800)\n");
    return 0;
}
