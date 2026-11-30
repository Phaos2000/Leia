// STRUM off sends exactly what Leia sent before the STRUM redesign (D:\000 software projects\MPK225 OpenKlave\
// .goal\strum-plan.md, "Tests"). The router as it was in commit 579f7a0 (tests\legacy\PcChordRouter_579f7a0.h,
// namespace legacy579) and today's router play the same seeded random sequences: chord keys from both
// sources, notes on other channels, knob steps, 5-note, unsorted and duplicate pins, BASS, LATCH, modes, voicings,
// setChannels, OFF, PANIC, stop, a source going away, auditions, passed-through CC 123 / CC 120 / 0xFF.
// Today's router also gets STRUM settings other than the defaults and setStrum(off) calls; with STRUM off
// they must change nothing. Every message sent must match byte for byte.
#include "PcChordRouter.h"
#include "legacy/PcChordRouter_579f7a0.h"
#include <algorithm>
#include <memory>
#include <stdio.h>
#include <type_traits>
#include <vector>
using namespace mpk225;  // the shared chord engine keeps its old namespace (see DESIGN.md)
#define LEIA_STRUM_R1 1  // today's router has STRUM's settings and setStrum

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

struct Rng {
    uint32_t s;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    unsigned below(unsigned n) { return next() % n; }
};

enum OpKind : uint8_t {
    OpKey, OpOtherNote, OpPassCc, OpClear, OpSystem, OpKnob, OpBass, OpLatch, OpMode, OpStyle, OpFamily,
    OpSnap, OpLayout, OpPin, OpUnpin, OpChannels, OpBypass, OpStop, OpPanic, OpReleaseSource, OpReleaseRaw,
    OpTick, OpSelect, OpGroup, OpAuditionOn, OpAuditionOff, OpSysex, OpStrumOff, OpCount
};

struct Op {
    OpKind kind;
    uint8_t a, b, c, d;
    uint64_t now;
    uint8_t notes[6];
};

static Op makeOp(Rng& g, uint64_t now) {
    Op op{};
    op.now = now;
    const unsigned roll = g.below(100);
    // Mostly chord keys, so chords overlap, share notes, latch and repeat.
    if (roll < 45) op.kind = OpKey;
    else if (roll < 50) op.kind = OpOtherNote;
    else if (roll < 54) op.kind = OpPassCc;
    else if (roll < 56) op.kind = OpClear;
    else if (roll < 57) op.kind = OpSystem;
    else if (roll < 62) op.kind = OpKnob;
    else if (roll < 67) op.kind = OpTick;
    else op.kind = static_cast<OpKind>(OpBass + g.below(OpCount - OpBass));
    op.a = static_cast<uint8_t>(g.next());
    op.b = static_cast<uint8_t>(g.next());
    op.c = static_cast<uint8_t>(g.next());
    op.d = static_cast<uint8_t>(g.next());
    for (uint8_t& n : op.notes) n = static_cast<uint8_t>(48 + g.below(30));
    if (op.kind == OpPin && (op.d & 3) == 0) op.notes[1] = op.notes[0];  // a duplicate note in the pin
    return op;
}

template <typename R>
static void apply(R& r, const Op& op, std::vector<uint32_t>& out) {
    auto send = [&](uint32_t m) { out.push_back(m); };
    const uint8_t key = static_cast<uint8_t>(48 + op.a % 30);
    using Source = std::conditional_t<std::is_same_v<R, ChordRouter>, KeySource, legacy579::KeySource>;
    const Source src = static_cast<Source>(op.d & 1);  // 0 = the MIDI keyboard, 1 = the PC keyboard
    switch (op.kind) {
        case OpKey: {
            // The keyboard channel most of the time, so chords play; sometimes another channel.
            const uint8_t ch = (op.c & 7) == 0 ? static_cast<uint8_t>(op.c >> 4 & 3) : r.keysChannel();
            const bool on = op.b & 1;
            const uint8_t vel = on ? static_cast<uint8_t>(1 + op.b % 127) : static_cast<uint8_t>(op.b & 2 ? 0 : 64);
            const uint8_t status = static_cast<uint8_t>((on ? 0x90 : ((op.b & 4) ? 0x90 : 0x80)) | ch);
            r.consume(pack(status, key, on ? vel : (status & 0xF0) == 0x90 ? 0 : vel), op.now, send, src);
            break;
        }
        case OpOtherNote: {
            const uint8_t ch = static_cast<uint8_t>(1 + op.c % 4);
            r.consume(pack(static_cast<uint8_t>(((op.b & 1) ? 0x90 : 0x80) | ch), key, 90), op.now, send, src);
            break;
        }
        case OpPassCc: {
            static const uint8_t cc[] = {64, 1, 7, 10, 74};
            const uint8_t ch = static_cast<uint8_t>(op.c % 3);
            if (op.d & 2) r.consume(pack(static_cast<uint8_t>(0xE0 | ch), op.a & 0x7F, op.b & 0x7F), op.now, send, src);
            else r.consume(pack(static_cast<uint8_t>(0xB0 | ch), cc[op.a % 5], op.b & 0x7F), op.now, send, src);
            break;
        }
        case OpClear: {  // all notes off / all sound off passed through, on the chord channel or another
            const uint8_t ch = (op.c & 1) ? r.chordChannel() : static_cast<uint8_t>(op.c >> 1 & 3);
            r.consume(pack(static_cast<uint8_t>(0xB0 | ch), (op.b & 1) ? 123 : 120, 0), op.now, send, src);
            break;
        }
        case OpSystem: {
            static const uint8_t sys[] = {0xFF, 0xF8, 0xFA, 0xFC, 0xFE};
            r.consume(pack(sys[op.a % 5], 0, 0), op.now, send, src);
            break;
        }
        case OpKnob: {
            const uint8_t value = (op.c & 3) == 0 ? (op.b & 1 ? 127 : 0) : static_cast<uint8_t>(op.b & 0x7F);
            r.consume(pack(0xB0, static_cast<uint8_t>(20 + op.a % 4), value), op.now, send, src);
            break;
        }
        case OpBass: r.bassNote = op.b & 1; break;
        case OpLatch: r.latch = op.b & 1; break;
        case OpMode: r.mode = static_cast<ChordPlayMode>(op.b % 3); break;
        case OpStyle: r.style = static_cast<VoicingStyle>(op.b % static_cast<unsigned>(VoicingStyle::Count)); break;
        case OpFamily: r.family = static_cast<ChordFamily>(op.b % static_cast<unsigned>(ChordFamily::Count)); r.shape = 0; break;
        case OpSnap: r.snap = op.b & 1; break;
        case OpLayout: r.layout = static_cast<KeyLayout>(op.b % static_cast<unsigned>(KeyLayout::Count)); break;
        case OpPin: {
            uint8_t notes[6];
            // 1 to 5 notes. A 6-note pin (only a hand-edited pin= line makes one) overruns the 5-note chord
            // in play() in both routers, so it has no defined behaviour to compare; it is reported, not tested.
            const uint8_t count = static_cast<uint8_t>(1 + op.b % 5);
            for (int i = 0; i < 6; ++i) notes[i] = op.notes[i];
            if (op.c & 1) std::sort(notes, notes + count);
            (void)r.pins.set(key, notes, count, (op.c & 2) ? "Pin" : "");
            break;
        }
        case OpUnpin: (void)r.pins.unpin(key); break;
        case OpChannels: {
            static const uint8_t kb[] = {0, 1, 0, 16};
            static const uint8_t to[] = {16, 16, 2, 0};
            r.setChannels(kb[op.b % 4], to[op.c % 4], send);
            break;
        }
        case OpBypass: r.setBypass((op.b % 4) == 0, send); break;
        case OpStop: r.stop(send); break;
        case OpPanic: if ((op.b & 3) == 0) r.panic(send); break;
        case OpReleaseSource: r.releaseSource(src, op.now, send); break;
        case OpReleaseRaw: r.releaseRawHeld(send); break;
        case OpTick: r.tick(op.now, send); break;
        case OpSelect: r.selectStep((op.b & 1) ? 1 : -1, op.now, send); break;
        case OpGroup: r.groupStep((op.b & 1) ? 1 : -1); break;
        case OpAuditionOn: r.auditionOn(r.lastPlayed, send); break;
        case OpAuditionOff: r.auditionOff(send); break;
        case OpSysex: {
            const uint8_t data[] = {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7};
            r.consumeSysex(data, sizeof(data), [&](const uint8_t* p, size_t n) {
                for (size_t i = 0; i < n; ++i) out.push_back(0x100u + p[i]);
            });
            break;
        }
        case OpStrumOff:
#if LEIA_STRUM_R1
            if constexpr (std::is_same_v<R, ChordRouter>) r.setStrum(false, op.now, send);
#endif
            break;
        default: break;
    }
}

template <typename R>
static void setUp(R& r) {
    applyAppDefaults(r);
    r.controls.knobChannel = 0;
    for (int k = 0; k < 4; ++k) r.controls.knobs[k] = 20 + k;
}

int main(int argc, char**) {
    const bool trace = argc > 1;  // any argument: print each step before it runs, to find a crash
    const unsigned sequences = 3000, steps = 220;
    unsigned compared = 0, notesSeen = 0;
    for (unsigned seq = 0; seq < sequences && failures < 10; ++seq) {
        Rng g{0x9E3779B9u ^ (seq * 2654435761u + 1u)};
        auto oldR = std::make_unique<legacy579::ChordRouter>();
        auto newR = std::make_unique<ChordRouter>();
        setUp(*oldR);
        setUp(*newR);
#if LEIA_STRUM_R1
        // Today's router: STRUM settings other than the defaults; with STRUM off they change nothing.
        newR->strumMs = 300;
        newR->strumDir = static_cast<StrumDirection>(1 + seq % 2);  // DOWN or ALTERNATE
        newR->strumLength = StrumLength::OneStep;
#endif
        uint64_t now = 1000 + g.below(1000);
        for (unsigned i = 0; i < steps && failures < 10; ++i) {
            now += g.below(4) == 0 ? g.below(800) : g.below(40);
            const Op op = makeOp(g, now);
            std::vector<uint32_t> a, b;
            if (trace) { printf("%u %u op %u a%u b%u c%u d%u\n", seq, i, static_cast<unsigned>(op.kind), op.a, op.b, op.c, op.d); fflush(stdout); }
            apply(*oldR, op, a);
            apply(*newR, op, b);
            ++compared;
            for (uint32_t m : a) notesSeen += (m & 0xE0u) == 0x80u ? 1u : 0u;
            if (a != b) {
                ++failures;
                printf("FAIL sequence %u step %u op %u: legacy sent %u messages, today's router %u\n", seq, i,
                       static_cast<unsigned>(op.kind), static_cast<unsigned>(a.size()), static_cast<unsigned>(b.size()));
                const size_t n = a.size() > b.size() ? a.size() : b.size();
                for (size_t k = 0; k < n && k < 12; ++k)
                    printf("  %06X  %06X\n", k < a.size() ? a[k] : 0u, k < b.size() ? b[k] : 0u);
            }
            CHECK(oldR->needsTick() == newR->needsTick());
        }
        CHECK(!newR->needsTick());
    }
    CHECK(notesSeen > 100000);  // the sequences really played chords
    printf("test_strum_off_legacy: %u steps compared, %u note messages, %d failure(s)\n", compared, notesSeen, failures);
    return failures ? 1 : 0;
}
