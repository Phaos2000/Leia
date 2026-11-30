// STRUM on, random sequences (D:\000 software projects\MPK225 OpenKlave\.goal\strum-plan.md, "Tests").
// Every sequence plays seeded random input with STRUM on: chord keys from both sources, notes on other
// channels, knob steps, 1-5 note pins, BASS, LATCH, modes, CHORD SELECT, setChannels, OFF, stop, a source
// going away, auditions, passed-through CC 123 / CC 120 / 0xFF, STRUM switched off and on, and RATE,
// DIRECTION and NOTE LENGTH changed while notes wait. Waiting notes go out both ways the app sends them:
// tick() and the app's note sender (nextStep, send, takeNextStep). STRUM release 2 adds a host clock on
// CLOCK IN (ticks at a random 40-240 BPM, with gaps, start / continue / stop / reset, the port lost), note
// value RATEs and TEMPO; CLOCK IN has a port in half the sequences. After every step the waiting notes' dues
// must never go down the queue.
// What the synth hears is checked note by note: never a second note-on for a note already sounding, never a
// note-off for a note not sounding (unless an all-notes-off since cleared it). Each sequence then ends the
// way a player ends: LATCH off, every key up, the audition stopped, the raw notes released, time run on.
// Nothing may still sound and needsTick() must be false, checked before any panic.
#include "PcChordRouter.h"
#include <cmath>
#include <memory>
#include <stdio.h>
#include <vector>
using namespace mpk225;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

struct Rng {
    uint32_t s;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    unsigned below(unsigned n) { return next() % n; }
};

// What the synth has heard: which notes sound on each channel.
struct Synth {
    bool on[16][128]{};
    bool cleared[16][128]{};  // an all-notes-off since this note last started: a late note-off is harmless
    unsigned doubleOn = 0, strayOff = 0, notesOn = 0;
    uint32_t inputOff = 0;  // the input's own note-off, passed through byte for byte: not one Leia made
    void hear(uint32_t m) {
        const uint8_t status = m & 0xFF, a = m >> 8 & 0x7F, b = m >> 16 & 0x7F, ch = status & 0x0F;
        if (status == 0xFF) { clearAll(); return; }
        if (status >= 0xF0) return;
        const uint8_t kind = status & 0xF0;
        if (kind == 0x90 && b > 0) {
            if (on[ch][a]) ++doubleOn;
            on[ch][a] = true;
            cleared[ch][a] = false;
            ++notesOn;
        } else if (kind == 0x80 || kind == 0x90) {
            if (!on[ch][a] && !cleared[ch][a] && m != inputOff) ++strayOff;
            on[ch][a] = false;
        } else if (kind == 0xB0 && (a == 123 || a == 120)) {
            for (int n = 0; n < 128; ++n) if (on[ch][n]) { on[ch][n] = false; cleared[ch][n] = true; }
        }
    }
    void clearAll() {
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n) if (on[c][n]) { on[c][n] = false; cleared[c][n] = true; }
    }
    unsigned sounding() const {
        unsigned count = 0;
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n) count += on[c][n] ? 1u : 0u;
        return count;
    }
};

enum OpKind : uint8_t {
    OpKey, OpOtherNote, OpPassCc, OpClear, OpSystem, OpKnob, OpTick, OpSender, OpRate, OpDir, OpLength,
    OpBass, OpLatch, OpMode, OpStyle, OpFamily, OpSnap, OpLayout, OpPin, OpUnpin, OpChannels, OpBypass, OpStop,
    OpReleaseSource, OpReleaseRaw, OpSelect, OpGroup, OpAuditionOn, OpAuditionOff, OpStrumSwitch,
    OpClock, OpTransport, OpClockLost, OpNoteValue, OpTempo, OpCount
};

static void setUp(ChordRouter& r) {
    applyAppDefaults(r);
    r.controls.knobChannel = 0;
    for (int k = 0; k < 4; ++k) r.controls.knobs[k] = 20 + k;
}

static unsigned randomRate(Rng& g) {
    const unsigned i = g.below(kStrumRateCount + 1);
    return i == kStrumRateCount ? kStrumVelocity : kStrumRates[i];
}

int main() {
    const unsigned sequences = 10000, steps = 200;
    unsigned long long heard = 0, senderSteps = 0;
    unsigned waitedAtEnd = 0, unordered = 0;
    unsigned long long clockTicks = 0, tickPlaced = 0;
    for (unsigned seq = 0; seq < sequences && failures < 10; ++seq) {
        Rng g{0x51ED270Bu ^ (seq * 2654435761u + 7u)};
        auto r = std::make_unique<ChordRouter>();
        setUp(*r);
        Synth synth;
        auto send = [&](uint32_t m) { synth.hear(m); ++heard; };
        uint64_t now = 1000 + g.below(1000);
        r->strumMs = randomRate(g);
        r->strumDir = static_cast<StrumDirection>(g.below(3));
        r->strumLength = static_cast<StrumLength>(g.below(2));
        r->strumRate = g.below(kNoteValueCount);
        r->tempo = 20 + g.below(281);  // TEMPO is always a BPM; SYNC TO TEMPO picks note values or ms (M134)
        r->syncTempo = g.below(4) != 0;
        if (seq & 1) r->clockPort = "Leia Clock";
        // The host clock: while it runs, its ticks up to now arrive before each step (at most 200 at once; a
        // longer wait drops the older ones, as a gap).
        bool clockRuns = g.below(2) == 0;
        double bpm = 40 + g.below(201), nextTickUs = 0;
        auto catchUp = [&]() {
            if (!clockRuns) return;
            const double nowUs = static_cast<double>(now) * 1000.0, perTick = 60e6 / (24.0 * bpm);
            if (nextTickUs < nowUs - 200 * perTick) nextTickUs = nowUs - 200 * perTick;
            while (nextTickUs <= nowUs) {
                (void)r->clockByte(0xF8, std::llround(nextTickUs));
                ++clockTicks;
                nextTickUs += perTick;
            }
        };
        r->setStrum(true, now, send);
        for (unsigned i = 0; i < steps && failures < 10; ++i) {
            now += g.below(4) == 0 ? g.below(900) : g.below(40);
            catchUp();
            const unsigned roll = g.below(100);
            OpKind kind;
            if (roll < 42) kind = OpKey;
            else if (roll < 46) kind = OpOtherNote;
            else if (roll < 49) kind = OpPassCc;
            else if (roll < 51) kind = OpClear;
            else if (roll < 52) kind = OpSystem;
            else if (roll < 55) kind = OpKnob;
            else if (roll < 60) kind = OpTick;
            else if (roll < 67) kind = OpSender;
            else if (roll < 70) kind = OpClock;
            else kind = static_cast<OpKind>(OpRate + g.below(OpCount - OpRate));
            const uint8_t a = static_cast<uint8_t>(g.next()), b = static_cast<uint8_t>(g.next());
            const uint8_t c = static_cast<uint8_t>(g.next()), d = static_cast<uint8_t>(g.next());
            const uint8_t key = static_cast<uint8_t>(48 + a % 30);
            const KeySource src = static_cast<KeySource>(d & 1);
            switch (kind) {
                case OpKey: {
                    const uint8_t ch = (c & 7) == 0 ? static_cast<uint8_t>(c >> 4 & 3) : r->keysChannel();
                    const bool on = b & 1;
                    const uint8_t status = static_cast<uint8_t>((on || (b & 4) ? 0x90 : 0x80) | ch);
                    const uint8_t vel = on ? static_cast<uint8_t>(1 + b % 127) : (status & 0xF0) == 0x90 ? 0 : 64;
                    if (!on) synth.inputOff = pack(status, key, vel);
                    r->consume(pack(status, key, vel), now, send, src);
                    synth.inputOff = 0;
                    break;
                }
                case OpOtherNote: {
                    const uint8_t ch = static_cast<uint8_t>(1 + c % 4);
                    if (!(b & 1)) synth.inputOff = pack(static_cast<uint8_t>(0x80 | ch), key, 90);
                    r->consume(pack(static_cast<uint8_t>(((b & 1) ? 0x90 : 0x80) | ch), key, 90), now, send, src);
                    synth.inputOff = 0;
                    break;
                }
                case OpPassCc: {
                    static const uint8_t cc[] = {64, 1, 7, 10, 74};
                    const uint8_t ch = static_cast<uint8_t>(c % 3);
                    if (d & 2) r->consume(pack(static_cast<uint8_t>(0xE0 | ch), a & 0x7F, b & 0x7F), now, send, src);
                    else r->consume(pack(static_cast<uint8_t>(0xB0 | ch), cc[a % 5], b & 0x7F), now, send, src);
                    break;
                }
                case OpClear: {
                    const uint8_t ch = (c & 1) ? r->chordChannel() : static_cast<uint8_t>(c >> 1 & 3);
                    r->consume(pack(static_cast<uint8_t>(0xB0 | ch), (b & 1) ? 123 : 120, 0), now, send, src);
                    break;
                }
                case OpSystem: {
                    static const uint8_t sys[] = {0xFF, 0xF8, 0xFA, 0xFC, 0xFE};
                    r->consume(pack(sys[a % 5], 0, 0), now, send, src);
                    break;
                }
                case OpKnob: {
                    const uint8_t value = (c & 3) == 0 ? (b & 1 ? 127 : 0) : static_cast<uint8_t>(b & 0x7F);
                    r->consume(pack(0xB0, static_cast<uint8_t>(20 + a % 4), value), now, send, src);
                    break;
                }
                case OpTick: r->tick(now, send); break;
                case OpSender: {
                    // The app's note sender: every due note, one step at a time, the bytes sent by the app.
                    while (!r->pending.empty() && r->pending.front().due <= now) {
                        const auto s = r->nextStep();
                        for (uint8_t k = 0; k < s.count; ++k) send(s.msgs[k]);
                        CHECK(r->takeNextStep(s));
                        ++senderSteps;
                    }
                    break;
                }
                case OpRate: r->strumMs = randomRate(g); break;
                case OpDir: r->strumDir = static_cast<StrumDirection>(b % 3); break;
                case OpLength: r->strumLength = static_cast<StrumLength>(b & 1); break;
                case OpBass: r->bassNote = b & 1; break;
                case OpLatch: r->latch = b & 1; break;
                case OpMode: r->mode = static_cast<ChordPlayMode>(b % 3); break;
                case OpStyle: r->style = static_cast<VoicingStyle>(b % static_cast<unsigned>(VoicingStyle::Count)); break;
                case OpFamily: r->family = static_cast<ChordFamily>(b % static_cast<unsigned>(ChordFamily::Count)); r->shape = 0; break;
                case OpSnap: r->snap = b & 1; break;
                case OpLayout: r->layout = static_cast<KeyLayout>(b % static_cast<unsigned>(KeyLayout::Count)); break;
                case OpPin: {
                    uint8_t notes[5];
                    const uint8_t count = static_cast<uint8_t>(1 + b % 5);
                    for (int k = 0; k < 5; ++k) notes[k] = static_cast<uint8_t>(48 + g.below(30));
                    if ((d & 6) == 0) notes[1] = notes[0];  // a duplicate note in the pin
                    (void)r->pins.set(key, notes, count, "");
                    break;
                }
                case OpUnpin: (void)r->pins.unpin(key); break;
                case OpChannels: {
                    static const uint8_t kb[] = {0, 1, 0, 16};
                    static const uint8_t to[] = {16, 16, 2, 0};
                    r->setChannels(kb[b % 4], to[c % 4], send);
                    break;
                }
                case OpBypass: r->setBypass((b % 4) == 0, send); break;
                case OpStop: r->stop(send); break;
                case OpReleaseSource: r->releaseSource(src, now, send); break;
                case OpReleaseRaw: r->releaseRawHeld(send); break;
                case OpSelect: r->selectStep((b & 1) ? 1 : -1, now, send); break;
                case OpGroup: r->groupStep((b & 1) ? 1 : -1); break;
                case OpAuditionOn: r->auditionOn(r->lastPlayed, send); break;
                case OpAuditionOff: r->auditionOff(send); break;
                case OpStrumSwitch: r->setStrum((b % 4) != 0, now, send); break;  // mostly on
                case OpClock:  // the host's clock starts or stops sending ticks, or its tempo changes
                    if (b & 1) clockRuns = !clockRuns;
                    else bpm = 40 + g.below(201);
                    break;
                case OpTransport: {
                    static const uint8_t bytes[] = {0xFA, 0xFB, 0xFC, 0xFF};
                    (void)r->clockByte(bytes[b % 4], static_cast<int64_t>(now) * 1000);
                    break;
                }
                case OpClockLost: r->clockPortLost(); break;
                case OpNoteValue: r->strumRate = g.below(kNoteValueCount); break;
                case OpTempo: if (b & 1) r->syncTempo = !r->syncTempo; else r->tempo = 20 + g.below(281); break;
                default: break;
            }
            if (!r->strum && (b & 8)) r->setStrum(true, now, send);  // back on soon after
            for (size_t k = 0; k < r->pending.size(); ++k) {
                if (r->pending[k].tick >= 0) ++tickPlaced;
                if (k && r->pending[k].due < r->pending[k - 1].due) {
                    if (!unordered++) printf("FAIL sequence %u step %u: waiting note %zu due %llu before %llu\n", seq, i, k,
                                             static_cast<unsigned long long>(r->pending[k].due),
                                             static_cast<unsigned long long>(r->pending[k - 1].due));
                }
            }
        }
        // The player stops: LATCH off, every key up from both sources, the audition stopped, the raw notes
        // released, then time runs on until nothing waits. No panic, no stop.
        r->latch = false;
        r->releaseSource(KeySource::Midi, now, send);
        r->releaseSource(KeySource::Pc, now, send);
        r->auditionOff(send);
        r->releaseRawHeld(send);
        if (r->needsTick()) ++waitedAtEnd;
        for (int k = 0; k < 64 && r->needsTick(); ++k) { now += 2000; r->tick(now, send); }
        const unsigned left = synth.sounding();
        if (left || r->needsTick()) printf("FAIL sequence %u: %u notes still sound, needsTick %d\n", seq, left, r->needsTick() ? 1 : 0);
        CHECK(left == 0);
        CHECK(!r->needsTick());
        bool routerSounding = false;
        for (bool s : r->sounding) routerSounding |= s;
        CHECK(!routerSounding);
        if (synth.doubleOn || synth.strayOff)
            printf("FAIL sequence %u: %u second note-ons, %u note-offs for silent notes\n", seq, synth.doubleOn, synth.strayOff);
        CHECK(synth.doubleOn == 0);
        CHECK(synth.strayOff == 0);
        r->panic(send);  // only now
        CHECK(synth.sounding() == 0);
    }
    CHECK(heard > 500000);
    CHECK(senderSteps > 10000);
    CHECK(unordered == 0);
    CHECK(clockTicks > 100000 && tickPlaced > 1000);
    printf("test_strum_scheduler: %u sequences, %llu messages, %llu sender steps, %u ended with notes waiting, "
           "%llu clock ticks, %llu waiting-note checks placed in ticks, %d failure(s)\n",
           sequences, heard, senderSteps, waitedAtEnd, clockTicks, tickPlaced, failures);
    return failures ? 1 : 0;
}
