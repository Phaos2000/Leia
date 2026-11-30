// MIDI clock follower (include\MidiClockFollower.h; .goal\strum-plan.md, release 2, sections 2.3 and the
// release 2 tests): steady and block-quantised ticks, tempo steps and ramps, an outlier, start / stop /
// continue / reset, the lost time, and ticks the app lost. Made-up times only: no port, no timer.
#include "MidiClockFollower.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <stdio.h>
using namespace midiclock;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static double usPerTickAt(double bpm) { return 60e6 / (kTicksPerQuarter * bpm); }

// A seeded generator for the scatter: uniform in [-1, 1).
struct Lcg {
    uint32_t s;
    double next() { s = s * 1664525u + 1013904223u; return (s >> 8) / 8388608.0 - 1.0; }
};

// A host's clock: true tick times from a tempo that may change, delivered at the end of the audio block
// each falls in (block 0: no blocks), plus seeded scatter.
struct Host {
    double t = 1e6;  // true time of the next tick, us
    double blockUs = 0, phaseUs = 0, scatterUs = 0;
    Lcg rng{12345u};
    int64_t next(double bpm) {
        double at = t;
        if (blockUs > 0) at = std::ceil((t - phaseUs) / blockUs) * blockUs + phaseUs;
        if (scatterUs > 0) at += scatterUs * rng.next();
        t += usPerTickAt(bpm);
        return static_cast<int64_t>(std::llround(at));
    }
};

static void steady() {
    MidiClockFollower f;
    CHECK(!f.hasTempo() && f.state() == ClockState::None && f.show(0) == ClockShow::NoTempo);
    Host h;
    int64_t last = 0;
    for (int i = 0; i < 48; ++i) f.tick(last = h.next(120.0));
    CHECK(f.ticks() == 48 && f.state() == ClockState::Running && f.lines() == 1);
    CHECK(std::fabs(f.bpm() - 120.0) < 0.01);
    CHECK(f.show(last) == ClockShow::Tempo && f.canPlaceInTicks(last));
    // The line both ways: the next tick's time, and the tick at a time half way to it.
    const int64_t want = h.next(120.0);
    CHECK(std::llabs(f.timeOfTickUs(48.0) - want) <= 2);
    CHECK(std::fabs(f.tickAtUs(last + (want - last) / 2) - 47.5) < 0.01);
    // Fewer than kMinLine ticks give no tempo yet.
    MidiClockFollower g;
    Host h2;
    for (int i = 0; i < MidiClockFollower::kMinLine - 1; ++i) g.tick(h2.next(120.0));
    CHECK(!g.hasTempo());
    g.tick(h2.next(120.0));
    CHECK(g.hasTempo() && std::fabs(g.bpm() - 120.0) < 0.01);
}

// Ticks bunched to audio blocks of 512 and 1024 samples at 44.1 and 48 kHz, plus 1 ms of scatter. The
// worst tempo error from 48 ticks on, and from 96 on, is printed; no false tempo change is allowed.
// Measured (2026-11-29): from tick 96 every case is within 0.19 BPM; from tick 48, 512-sample blocks are
// within 0.16 BPM but 1024-sample blocks only within 0.47 (44.1 kHz) and 0.70 BPM (48 kHz): a 1024-sample
// block at 48 kHz is 21.3 ms against 20.8 ms ticks at 120 BPM, so the bunching repeats only every 42
// ticks, and two beats of ticks hold barely one round of it.
static void blocks() {
    const double rates[] = {44100.0, 48000.0};
    const int sizes[] = {512, 1024};
    for (double sr : rates)
        for (int bs : sizes) {
            MidiClockFollower f;
            Host h;
            h.blockUs = bs * 1e6 / sr, h.phaseUs = 3777.0, h.scatterUs = 1000.0;
            double worst48 = 0, worst96 = 0, worstLs96 = 0;
            for (int i = 1; i <= 2400; ++i) {
                f.tick(h.next(120.0));
                const double e = std::fabs(f.bpm() - 120.0);
                if (i >= 48) worst48 = std::max(worst48, e);
                if (i >= 96) {
                    worst96 = std::max(worst96, e);
                    worstLs96 = std::max(worstLs96, std::fabs(60e6 / (kTicksPerQuarter * f.lsUsPerTick()) - 120.0));
                }
            }
            printf("blocks %d @ %.0f Hz: worst error from tick 48 %.3f BPM, from tick 96 %.3f BPM "
                   "(least squares alone %.3f); lines %d, left out %d\n",
                   bs, sr, worst48, worst96, worstLs96, f.lines(), f.rejected());
            CHECK(f.lines() == 1);
            CHECK(worst96 <= 0.2);
            CHECK(worst48 <= (bs == 512 ? 0.2 : 0.75));
        }
}

// A step from 120 to 140 BPM, clean and block-quantised, is followed within 12 to 24 ticks.
static void step() {
    for (int quantised = 0; quantised < 2; ++quantised) {
        MidiClockFollower f;
        Host h;
        if (quantised) h.blockUs = 512 * 1e6 / 48000.0, h.scatterUs = 1000.0;
        for (int i = 0; i < 200; ++i) f.tick(h.next(120.0));
        CHECK(std::fabs(f.bpm() - 120.0) < 0.2);
        int followedAt = -1;
        for (int i = 1; i <= 96; ++i) {
            f.tick(h.next(140.0));
            if (followedAt < 0 && std::fabs(f.bpm() - 140.0) < 1.0) followedAt = i;
        }
        printf("step 120 to 140 (%s): within 1 BPM after %d ticks, lines %d\n", quantised ? "blocks" : "clean",
               followedAt, f.lines());
        CHECK(followedAt >= 1 && followedAt <= 24);
        CHECK(f.lines() == 2);
        CHECK(std::fabs(f.bpm() - 140.0) < 0.2);
    }
}

// A slow ramp, 120 to 132 BPM over 64 beats, is followed within 0.5 %.
static void ramp() {
    MidiClockFollower f;
    Host h;
    double bpm = 120.0, worst = 0;
    for (int i = 0; i < 96; ++i) f.tick(h.next(bpm));
    const int n = 64 * kTicksPerQuarter;
    for (int i = 0; i < n; ++i) {
        bpm = 120.0 + 12.0 * i / n;
        f.tick(h.next(bpm));
        worst = std::max(worst, std::fabs(f.bpm() - bpm) / bpm);
    }
    printf("ramp 120 to 132 over 64 beats: worst %.3f %%, lines %d\n", 100 * worst, f.lines());
    CHECK(worst <= 0.005);
}

// One tick 15 ms late is left out of the line but counted.
static void outlier() {
    MidiClockFollower f;
    Host h;
    for (int i = 0; i < 60; ++i) f.tick(h.next(120.0));
    f.tick(h.next(120.0) + 15000);
    for (int i = 0; i < 20; ++i) f.tick(h.next(120.0));
    CHECK(f.ticks() == 81 && f.rejected() == 1 && f.lines() == 1);
    CHECK(std::fabs(f.bpm() - 120.0) < 0.01);
    CHECK(std::llabs(f.timeOfTickUs(81.0) - h.next(120.0)) <= 2);
}

static void transport() {
    MidiClockFollower f;
    Host h;
    for (int i = 0; i < 100; ++i) f.tick(h.next(120.0));
    f.stop();
    CHECK(f.state() == ClockState::Stopped && f.hasTempo() && std::fabs(f.bpm() - 120.0) < 0.01);
    CHECK(f.show(static_cast<int64_t>(h.t)) == ClockShow::Stopped && !f.canPlaceInTicks(static_cast<int64_t>(h.t)));
    // After a stop the line carries on at the last tempo.
    CHECK(f.hasLine() && std::llabs(f.timeOfTickUs(124.0) - f.timeOfTickUs(100.0) - 500000) <= 2);
    // Five seconds stopped, then continue: the stopped time is never measured.
    h.t += 5e6;
    f.cont();
    CHECK(f.state() == ClockState::Running && !f.canPlaceInTicks(static_cast<int64_t>(h.t)));
    f.tick(h.next(120.0));
    CHECK(f.lines() == 2 && std::fabs(f.bpm() - 120.0) < 0.01 && f.ticks() == 101);
    for (int i = 0; i < 30; ++i) f.tick(h.next(120.0));
    CHECK(std::fabs(f.bpm() - 120.0) < 0.01);
    // Start at a new tempo: the kept tempo until the new line has kMinLine ticks, then its own.
    f.stop();
    h.t += 2e6;
    f.start();
    for (int i = 0; i < MidiClockFollower::kMinLine - 1; ++i) f.tick(h.next(100.0));
    CHECK(std::fabs(f.bpm() - 120.0) < 0.01);
    f.tick(h.next(100.0));
    CHECK(std::fabs(f.bpm() - 100.0) < 0.01);
    // 0xFF forgets everything.
    f.reset();
    CHECK(!f.hasTempo() && f.state() == ClockState::None && f.ticks() == 0 && f.show(0) == ClockShow::NoTempo);
    // A stop with no clock yet changes nothing.
    f.stop();
    CHECK(f.state() == ClockState::None);
}

static void lost() {
    for (double bpm : {120.0, 20.0}) {
        MidiClockFollower f;
        Host h;
        int64_t last = 0;
        for (int i = 0; i < 30; ++i) f.tick(last = h.next(bpm));
        const int64_t after = bpm == 120.0 ? 250000 : 500000;
        CHECK(!f.isLost(last + after - 1) && f.isLost(last + after + 1));
        CHECK(f.show(last + after + 1) == ClockShow::Stopped);
        // A tick after the gap (no start) begins a new line; the count goes on.
        h.t += 3e6;
        f.tick(h.next(bpm));
        CHECK(f.lines() == 2 && f.ticks() == 31 && std::fabs(f.bpm() - bpm) < 0.01);
    }
    MidiClockFollower none;
    CHECK(!none.isLost(10000000));
}

// The app's ring filled up and 5 ticks were lost: they are counted, the line restarts, numbers stay right.
static void overflow() {
    MidiClockFollower f;
    Host h;
    for (int i = 0; i < 50; ++i) f.tick(h.next(120.0));
    for (int i = 0; i < 5; ++i) h.next(120.0);
    f.tick(h.next(120.0), 5);
    CHECK(f.ticks() == 56 && f.lines() == 2);
    for (int i = 0; i < 20; ++i) f.tick(h.next(120.0));
    CHECK(f.ticks() == 76 && std::llabs(f.timeOfTickUs(76.0) - h.next(120.0)) <= 2);
}

int main() {
    steady();
    blocks();
    step();
    ramp();
    outlier();
    transport();
    lost();
    overflow();
    if (failures) { printf("%d FAILED\n", failures); return 1; }
    printf("test_midi_clock_follower: all passed\n");
    return 0;
}
