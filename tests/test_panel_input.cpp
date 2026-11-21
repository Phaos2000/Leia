// Pure models of the MPK225 panel inputs reproduced from stock v1.02:
// data encoder (0x08014038), knob hysteresis (0x0800DEAC) and the button
// image/edge scan (0x08009408 / 0x0800DD98). No hardware access.
#include "Mpk225Encoder.h"
#include "Mpk225KnobReader.h"
#include "Mpk225PanelButtons.h"
#include <cassert>
#include <cstdio>
using namespace mpk225;

// s = (PD3 << 1) | PD4 is the stock swapped state; feed() takes bit0 = PD3.
static uint8_t pinsFor(uint8_t s) { return static_cast<uint8_t>(((s & 1u) << 1) | (s >> 1)); }
static int run(Mpk225EncoderDecoder& e, const uint8_t* s, unsigned n) {
    int sum = 0;
    for (unsigned i = 0; i < n; ++i) sum += e.feed(pinsFor(s[i]));
    return sum;
}

static void encoderTests() {
    // Exact 0x08014038 truth table spot checks.
    uint8_t arm = 0;
    assert(Mpk225EncoderDecoder::stockStep(1, 3, arm) == 0 && arm == 2);
    assert(Mpk225EncoderDecoder::stockStep(2, 0, arm) == 1 && arm == 0);
    arm = 0;
    assert(Mpk225EncoderDecoder::stockStep(2, 3, arm) == 0 && arm == 1);
    assert(Mpk225EncoderDecoder::stockStep(1, 0, arm) == 2 && arm == 0);
    arm = 1;
    assert(Mpk225EncoderDecoder::stockStep(2, 0, arm) == 0 && arm == 1); // wrong way: kept
    assert(Mpk225EncoderDecoder::stockStep(0, 3, arm) == 0 && arm == 1); // 3 -> 0 skip: no arm
    assert(Mpk225EncoderDecoder::stockStep(3, 1, arm) == 0 && arm == 1); // old 1/2: nothing
    assert(Mpk225EncoderDecoder::stockStep(0, 2, arm) == 0 && arm == 1);

    Mpk225EncoderDecoder e;
    assert(e.count() == 0);
    // +1 direction: 3 -> 1 arms, leaving 0 towards 2 counts. Boot state 0.
    const uint8_t up[] = {2, 3, 1, 0, 2, 3, 1, 0, 2};
    assert(run(e, up, 9) == 2 && e.count() == 2);
    // Same sample again does nothing.
    assert(e.feed(pinsFor(2)) == 0);
    // -1 direction from state 2.
    const uint8_t down[] = {0, 1, 3, 2, 0, 1, 3, 2, 0, 1};
    // 2->0 nothing, 0->1 (arm 0) nothing, 3->2 arms 1, 0->1 counts (twice).
    assert(run(e, down, 10) == -2 && e.count() == 0);
    // Contact bounce between neighbours does not double count.
    e.reset();
    const uint8_t bounce[] = {2, 3, 1, 3, 1, 3, 1, 0, 2, 0, 2, 0, 2};
    assert(run(e, bounce, 13) == 1 && e.count() == 1);
    // Wraps like the stock halfword.
    e.reset();
    const uint8_t back[] = {1, 3, 2, 0, 1};
    assert(run(e, back, 5) == -1 && e.count() == 0xFFFFu);
    // Inversion for the hardware direction test.
    e.reset();
    e.setInverted(true);
    assert(run(e, up, 9) == -2);
    // Only bits 0..1 matter.
    e.reset();
    assert(e.feed(0xFC) == 0 && e.count() == 0);
    std::puts("PASS: encoder = stock 0x08014038 quadrature (one count per cycle, bounce-safe, wraps, invertible)");
}

static void knobTests() {
    using H = Mpk225AnalogHysteresis;
    assert(H::apply(5000, 32, 0x40) == 0);
    assert(H::apply(5000, 33, 0x40) != 0);
    assert(H::apply(5000, 0x3FFF - 32, 0x40) == 0x3FFF);
    assert(H::apply(5000, 0x3FFF - 33, 0x40) != 0x3FFF);
    assert(H::apply(1000, 1064, 0x40) == 1000);  // h + t == raw: hold
    assert(H::apply(1000, 1065, 0x40) == 1033);  // raw - t/2
    assert(H::apply(1000, 936, 0x40) == 1000);   // h == raw + t: hold
    assert(H::apply(1000, 935, 0x40) == 967);    // raw + t/2
    assert(H::apply(1000, 0, 0x80) == 0 && H::apply(1000, 64, 0x80) == 0);

    Mpk225KnobReader k;
    assert(!k.sample(8, 100));
    assert(k.update() == 0);                      // nothing sampled
    assert(k.sample(0, 8000));
    assert(k.update() == 0 && k.primed(0));       // first pass = baseline only
    assert(k.held(0) == 7968 && k.value7(0) == 62);
    assert(!k.primed(1) && k.value7(1) == 0);
    k.sample(0, 8040);                            // +72: held moves, value stays 62
    assert(k.update() == 0 && k.held(0) == 8008 && k.value7(0) == 62);
    k.sample(0, 8200);
    assert(k.update() == 0x01 && k.value7(0) == 63);
    k.sample(0, 8210);                            // noise inside the band
    assert(k.update() == 0 && k.held(0) == 8168);
    k.sample(3, 0x3FFF);
    assert(k.update() == 0 && k.value7(3) == 127); // slot 3 priming
    k.sample(3, 0);
    k.sample(0, 0x3FFF);
    assert(k.update() == 0x09 && k.value7(3) == 0 && k.value7(0) == 127);
    assert(k.knobValue7(0) == 127 && k.knobValue7(3) == 0 && k.knobValue7(4) == 0);
    assert(Mpk225KnobReader::from12Bit(4095) == 16380 && Mpk225KnobReader::from12Bit(0xF001) == 4);
    assert(k.sample(1, 0xFFFF) && k.update() == 0 && k.held(1) == 0x3FFF); // masked to 14 bits
    for (unsigned i = 0; i < 8; ++i) assert(k.nextSlot() == i);
    assert(k.nextSlot() == 0);
    std::puts("PASS: knobs = stock 0x0800DEAC hysteresis (t=0x40), 0..127 = h>>7, no report at boot");
}

static void buttonTests() {
    // Function table sanity: unique button indices, all inside the image.
    bool seen[Mpk225PanelButtons::kButtons] = {};
    unsigned fitted = 0;
    for (unsigned f = 0; f < Mpk225PanelButtons::kFunctions; ++f) {
        const int b = Mpk225PanelButtons::buttonForFunction(f);
        if (b < 0) continue;
        assert(b < static_cast<int>(Mpk225PanelButtons::kButtons) && !seen[b]);
        seen[b] = true;
        ++fitted;
        assert(Mpk225PanelButtons::functionForButton(static_cast<unsigned>(b)) == static_cast<int>(f));
    }
    assert(fitted == 34);
    assert(Mpk225PanelButtons::buttonForFunction(2) == 32);
    assert(Mpk225PanelButtons::buttonForFunction(8) == 0);
    assert(Mpk225PanelButtons::buttonForFunction(53) == 21);
    assert(Mpk225PanelButtons::buttonForFunction(54) == -1);
    assert(Mpk225PanelButtons::functionForButton(33) == -1);

    // Image: all released (inputs high).
    const uint8_t chainUp[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    const uint32_t dUp = 0xFFFFu, cUp = 0xFFFFu;
    uint8_t img[5];
    Mpk225PanelButtons::buildImage(chainUp, dUp, cUp, img);
    for (unsigned i = 0; i < 5; ++i) assert(img[i] == 0);
    // PD5 low = index 32; PC9 low = index 36; chain byte 1 bit 2 low = index 10.
    const uint8_t chainOne[4] = {0xFF, 0xFB, 0xFF, 0xFF};
    Mpk225PanelButtons::buildImage(chainOne, dUp & ~(1u << 5), cUp & ~(1u << 9), img);
    assert(img[1] == 0x04 && img[4] == 0x11 && (img[4] & 0xE0) == 0); // phantom bits masked

    Mpk225PanelButtons b;
    PanelButtonEvent ev;
    // Boot with a button held: baseline only, no event.
    b.feed(img);
    assert(b.primed() && !b.nextEvent(ev) && b.pressed(10) && b.pressed(32) && b.pressed(36));
    // Release all, press index 3 and 33.
    uint8_t now[5] = {0x08, 0, 0, 0, 0x02};
    b.feed(now);
    // Lowest index first, consumer may stop (backpressure) and resume later.
    assert(b.nextEvent(ev) && ev.index == 3 && ev.pressed);
    assert(b.nextEvent(ev) && ev.index == 10 && !ev.pressed);
    b.feed(now);  // nothing new: remaining edges still pending
    assert(b.nextEvent(ev) && ev.index == 32 && !ev.pressed);
    assert(b.nextEvent(ev) && ev.index == 33 && ev.pressed);
    assert(b.nextEvent(ev) && ev.index == 36 && !ev.pressed);
    assert(!b.nextEvent(ev));
    // A press and release both before the edges were read: collapsed.
    uint8_t tap[5] = {0x08, 0x80, 0, 0, 0x02};
    b.feed(tap);
    b.feed(now);
    assert(!b.nextEvent(ev));

    // Optional debounce: 3 equal samples needed; a one-sample glitch is dropped.
    Mpk225PanelButtons d;
    d.setStableSamples(3);
    assert(d.stableSamples() == 3);
    const uint8_t idle[5] = {};
    const uint8_t hit[5] = {0, 0, 0x01, 0, 0};
    d.feed(idle);
    d.feed(hit);
    d.feed(idle);
    d.feed(hit);
    d.feed(hit);
    assert(!d.nextEvent(ev));
    d.feed(hit);
    assert(d.nextEvent(ev) && ev.index == 16 && ev.pressed);
    d.setStableSamples(0);
    assert(d.stableSamples() == 1);
    d.setStableSamples(200);
    assert(d.stableSamples() == 15);
    std::puts("PASS: buttons = stock 50 ms image (active-low, 32 chain + 5 direct), lowest-first edges, optional debounce, 0x0801E2A4 table");
}

int main() {
    encoderTests();
    knobTests();
    buttonTests();
}
