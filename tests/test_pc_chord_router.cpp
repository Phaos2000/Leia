// Host tests for the PC chord router used with a music program: pass-through of everything
// that is not a chord key, OFF bypass, the optional chord knob, settings file,
// port-name matching, choosing a chord from the list, function labels, and chord memory (the Trail,
// pins, PIN LAST / UNDO PIN learned controls, CHORD SELECT from a switch pedal).
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS // getenv for the optional LEIA_STEP29_EXPORT_DIR dump
#endif
#include "PcChordRouter.h"
#include "ChordFunctionLabel.h"
#include "MidiFileExport.h"
#include <fstream>
#include <iterator>
#include <array>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <stdio.h>
#include <memory>
#include <vector>
using namespace mpk225;  // the shared chord engine keeps its old namespace (see DESIGN.md)

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

struct Sink {
    std::vector<uint32_t> shortMsgs;
    std::vector<std::vector<uint8_t>> longMsgs;
    void operator()(uint32_t m) { shortMsgs.push_back(m); }
};

static ChordRouter appRouter() {
    ChordRouter r;
    applyAppDefaults(r);
    return r;
}

// Feed one message; true when exactly that message (and nothing else) came out.
static bool passesUnchanged(ChordRouter& r, uint32_t raw) {
    Sink s;
    r.consume(raw, 0, s);
    return s.shortMsgs.size() == 1 && s.shortMsgs[0] == (raw & 0xFFFFFFu);
}

static unsigned countStatus(const std::vector<uint32_t>& m, uint8_t status) {
    unsigned n = 0;
    for (uint32_t x : m) if ((x & 0xFFu) == status) ++n;
    return n;
}

static ChordCandidate cand(uint8_t root, uint8_t bass, ChordType t, CandidateKind k = CandidateKind::Root,
                           SpiceTag tag = SpiceTag::None) {
    ChordCandidate c;
    c.root = root;
    c.bass = bass;
    c.type = t;
    c.kind = k;
    c.tag = tag;
    return c;
}

#if defined(_MSC_VER)
// Each ChordRouter is now about 46 KB, and testMainEarly / testMainLater hold so many by value that their
// frames reach 1.4 MB and 1.2 MB with /O2, past Windows' 1 MB default: the test died with a stack overflow
// (0xC00000FD). Reserve 16 MB here so the test does not depend on the build script's link options.
#pragma comment(linker, "/STACK:16777216")
#define TEST_NOINLINE __declspec(noinline)
#else
#define TEST_NOINLINE __attribute__((noinline))
#endif
TEST_NOINLINE static void testTwoSources();
TEST_NOINLINE static void testAuditFixes();
TEST_NOINLINE static void testRenamedWords();
TEST_NOINLINE static void testStrumR1();
TEST_NOINLINE static void testStrumR1Settings();
TEST_NOINLINE static void testStrumR2();
TEST_NOINLINE static void testMainLater();
TEST_NOINLINE static void testMainEarly();
// main's frame is already near the 1 MB stack, so these routers live on the heap.
static std::unique_ptr<ChordRouter> newRouter() {
    auto r = std::make_unique<ChordRouter>();
    applyAppDefaults(*r);
    return r;
}

// The Leia port (fake port lists): the default output when listed, never the default keyboard input.
static void testLeiaPorts() {
    CHECK(pickDefaultInput({"Leia", "USB Keys"}, "loopMIDI Port") == 1);
    CHECK(pickDefaultInput({"2- leia", "loopMIDI Port"}, "Leia") == -1);
    CHECK(isLeiaPort("Leia") && isLeiaPort("2- LEIA") && !isLeiaPort("Leia Keys") && !isLeiaPort(""));
    CHECK(defaultOutputPort({"USB Keys", "Leia", "loopMIDI Port"}) == "Leia");
    CHECK(defaultOutputPort({"USB Keys", "loopMIDI Port"}) == "loopMIDI Port");
    CHECK(defaultOutputPort({}) == "loopMIDI Port");
    CHECK(chooseOutputPort({"Leia", "loopMIDI Port"}, "loopMIDI Port", false) == "Leia");          // Leia present
    CHECK(chooseOutputPort({"Leia", "loopMIDI Port"}, "loopMIDI Port", true) == "loopMIDI Port");  // saved pick wins
    CHECK(chooseOutputPort({"loopMIDI Port"}, "Leia", false) == "loopMIDI Port");                  // Leia absent
    CHECK(chooseOutputPort({"Leia"}, "My Port", true) == "My Port");
    CHECK(chooseOutputPort({"Leia"}, "", true) == "Leia");
}

// A fresh app router in r; the temporary lives only in this call's frame (main's frame is large at /Od).
static void resetRouter(ChordRouter& r) { r = appRouter(); }

// outputchosen=: the user's output pick is kept; the old default follows Leia / loopMIDI.
// Its own function, so its routers do not add to main's stack frame.
static void testOutputChosen() {
    std::unique_ptr<ChordRouter> a = std::make_unique<ChordRouter>();
    resetRouter(*a);
    CHECK(!a->outputChosen);
    CHECK(loadIni("output=loopMIDI Port\n", *a) == 0 && !a->outputChosen);  // older file, old default
    resetRouter(*a);
    CHECK(loadIni("output=My Port\n", *a) == 0 && a->outputChosen);  // older file, the user's pick
    resetRouter(*a);
    CHECK(loadIni("output=Leia\noutputchosen=off\n", *a) == 0 && !a->outputChosen && a->outputPort == "Leia");
    const std::string off = saveIni(*a);
    resetRouter(*a);
    CHECK(loadIni("output=loopMIDI Port\noutputchosen=on\n", *a) == 0 && a->outputChosen);
    const std::string on = saveIni(*a);
    resetRouter(*a);
    CHECK(loadIni(off, *a) == 0 && !a->outputChosen);
    CHECK(loadIni(on, *a) == 0 && a->outputChosen);
    resetRouter(*a);
    CHECK(loadIni("outputchosen=maybe\n", *a) == 1 && !a->outputChosen);
}

// KEYBOARD CHANNEL and SEND CHANNEL (D5): which channel makes chords, where chords go, the ini lines.
static void testChannels() {
    auto r = newRouter();
    CHECK(r->inputChannel == 0 && r->sendChannel == ChordRouter::kSameChannel && r->chordChannel() == 0);
    {
        Sink none;
        r->setChannels(1, ChordRouter::kSameChannel, none);  // keyboard channel 2
        CHECK(none.shortMsgs.empty());
    }
    CHECK(passesUnchanged(*r, pack(0x90, 60, 100)));  // channel 1 is not the keyboard channel now
    CHECK(passesUnchanged(*r, pack(0x80, 60, 0)));
    {
        Sink s;
        r->consume(pack(0x91, 60, 100), 0, s);  // channel 2 makes a chord, sent on channel 2
        CHECK(countStatus(s.shortMsgs, 0x91) >= 3 && countStatus(s.shortMsgs, 0x90) == 0);
        // A new SEND CHANNEL ends the sounding chord on the channel it went out on.
        Sink off;
        r->setChannels(1, 4, off);
        CHECK(!off.shortMsgs.empty());
        for (uint32_t m : off.shortMsgs) CHECK((m & 0x0Fu) == 1 && ((m & 0xF0u) == 0x80 || (m & 0xF0u) == 0x90));
        CHECK(!r->engine.isHeld(60));
        Sink rel;
        r->consume(pack(0x81, 60, 0), 0, rel);  // the late release sounds nothing new
        CHECK(countStatus(rel.shortMsgs, 0x91) == 0 && countStatus(rel.shortMsgs, 0x94) == 0);
    }
    {
        Sink s;
        r->consume(pack(0x91, 62, 100), 0, s);  // SEND CHANNEL 5
        CHECK(countStatus(s.shortMsgs, 0x94) >= 3 && countStatus(s.shortMsgs, 0x91) == 0);
        Sink rel;
        r->consume(pack(0x81, 62, 0), 0, rel);
        CHECK(countStatus(rel.shortMsgs, 0x84) + countStatus(rel.shortMsgs, 0x94) >= 3);
    }
    {
        Sink none;
        r->setChannels(ChordRouter::kAnyChannel, ChordRouter::kSameChannel, none);  // ANY
        CHECK(r->keysChannel() == 0 && r->chordChannel() == 0);
        Sink s;
        r->consume(pack(0x95, 64, 100), 0, s);  // channel 6 makes a chord, sent on channel 1
        CHECK(countStatus(s.shortMsgs, 0x90) >= 3);
        CHECK(r->chordInput(9) && r->chordInput(0));
        Sink rel;
        r->consume(pack(0x85, 64, 0), 0, rel);
        CHECK(!r->engine.isHeld(64));
    }
    // ini lines: written, read back, bad values keep the default, old files without them load the default.
    {
        auto a = newRouter();
        const std::string base = saveIni(*a);
        CHECK(base.find("keyboardchannel=1\n") != std::string::npos && base.find("sendchannel=same\n") != std::string::npos);
        Sink none;
        a->setChannels(ChordRouter::kAnyChannel, 15, none);
        const std::string text = saveIni(*a);
        CHECK(text.find("keyboardchannel=any\n") != std::string::npos && text.find("sendchannel=16\n") != std::string::npos);
        auto b = newRouter();
        CHECK(loadIni(text, *b) == 0 && b->inputChannel == ChordRouter::kAnyChannel && b->sendChannel == 15);
        CHECK(loadIni("keyboardchannel=3\nsendchannel=same\n", *b) == 0 && b->inputChannel == 2 &&
              b->sendChannel == ChordRouter::kSameChannel);
        CHECK(loadIni("keyboardchannel=17\nsendchannel=0\n", *b) == 2 && b->inputChannel == 0 &&
              b->sendChannel == ChordRouter::kSameChannel);
        CHECK(loadIni("keyboardchannel=same\nsendchannel=any\n", *b) == 2);
        auto c = newRouter();
        CHECK(loadIni("tonic=D\n", *c) == 0 && c->inputChannel == 0 && c->sendChannel == ChordRouter::kSameChannel);
    }
}

TEST_NOINLINE static void testMainEarly() {
    testChannels();
    // ---- pass-through with the app defaults (no control taken) ----
    {
        ChordRouter r = appRouter();
        CHECK(r.mode == ChordPlayMode::Smart);
        for (int k : r.controls.knobs) CHECK(k == -1);
        for (uint8_t pad = 36; pad <= 43; ++pad) {
            CHECK(passesUnchanged(r, pack(0x99, pad, 100)));  // pad on, channel 10
            CHECK(passesUnchanged(r, pack(0x89, pad, 0)));    // pad off
            CHECK(passesUnchanged(r, pack(0x99, pad, 0)));    // on with velocity 0
        }
        CHECK(passesUnchanged(r, pack(0xD9, 77, 0)));        // pad channel pressure
        CHECK(passesUnchanged(r, pack(0xA9, 36, 50)));       // pad poly pressure
        for (int cc : kChordKnobCc) CHECK(passesUnchanged(r, pack(0xB0, static_cast<uint8_t>(cc), 64)));
        CHECK(passesUnchanged(r, pack(0xE0, 0x00, 0x40)));   // pitch bend centre
        CHECK(passesUnchanged(r, pack(0xE0, 0x7F, 0x7F)));   // pitch bend top
        CHECK(passesUnchanged(r, pack(0xB0, 1, 90)));        // mod wheel
        CHECK(passesUnchanged(r, pack(0xB0, 64, 127)));      // sustain down
        CHECK(passesUnchanged(r, pack(0xB0, 64, 0)));        // sustain up
        CHECK(passesUnchanged(r, pack(0xD0, 30, 0)));        // keybed channel pressure
        CHECK(passesUnchanged(r, pack(0xC0, 5, 0)));         // program change
        CHECK(passesUnchanged(r, pack(0x91, 60, 90)));       // notes on other channels
        CHECK(passesUnchanged(r, pack(0x81, 60, 0)));
        for (int sys : {0xF8, 0xFA, 0xFB, 0xFC, 0xFE, 0xFF, 0xF6})
            CHECK(passesUnchanged(r, pack(static_cast<uint8_t>(sys), 0, 0))); // clock, transport, sensing
        CHECK(passesUnchanged(r, pack(0xF2, 0x10, 0x02)));   // song position
        CHECK(passesUnchanged(r, pack(0xF1, 0x23, 0)));      // MTC quarter frame
        CHECK(passesUnchanged(r, pack(0xF3, 4, 0)));         // song select
        {
            Sink s;
            r.consume(pack(0xF0, 0x47, 0), 0, s);            // stray short F0: dropped
            r.consume(pack(0xF7, 0, 0), 0, s);
            r.consume(pack(0x40, 0, 0), 0, s);                // running data byte: dropped
            CHECK(s.shortMsgs.empty());
        }
        // Whole SysEx forwarded unchanged.
        const uint8_t sysex[] = {0xF0, 0x47, 0x00, 0x23, 0x10, 0x00, 0x01, 0x19, 0x41, 0xF7};
        std::vector<std::vector<uint8_t>> longs;
        auto sendLong = [&](const uint8_t* p, size_t n) { longs.emplace_back(p, p + n); };
        r.consumeSysex(sysex, sizeof(sysex), sendLong);
        CHECK(longs.size() == 1 && longs[0] == std::vector<uint8_t>(sysex, sysex + sizeof(sysex)));
        const uint8_t broken[] = {0xF0, 0x47, 0x00};
        r.consumeSysex(broken, sizeof(broken), sendLong);
        r.consumeSysex(nullptr, 0, sendLong);
        CHECK(longs.size() == 1 && r.sysexForwarded == 1);
        // Nothing generated by any of the above.
        CHECK(r.engine.isHeld(60) == false);
    }

    // ---- a key plays a chord in SMART and releases it fully ----
    {
        ChordRouter r = appRouter();
        Sink s;
        r.consume(pack(0x90, 60, 100), 0, s);
        const unsigned ons = countStatus(s.shortMsgs, 0x90);
        CHECK(ons >= 3);
        r.consume(pack(0x80, 60, 0), 0, s);
        CHECK(countStatus(s.shortMsgs, 0x80) == ons);
        for (bool b : r.sounding) CHECK(!b);
    }

    // ---- chord knob: only the chosen CC is taken, the others still pass ----
    {
        ChordRouter r = appRouter();
        CHECK(chordKnobOption(r) == 0);
        setChordKnob(r, 4);
        CHECK(chordKnobOption(r) == 4 && r.controls.knobs[0] == 15);
        for (int k = 1; k < 4; ++k) CHECK(r.controls.knobs[k] == -1);
        CHECK(passesUnchanged(r, pack(0xB0, 7, 64)));
        CHECK(passesUnchanged(r, pack(0xB0, 8, 64)));
        CHECK(passesUnchanged(r, pack(0xB0, 14, 64)));
        CHECK(passesUnchanged(r, pack(0xB1, 15, 64)));       // CC15 on another channel passes
        Sink s;
        r.consume(pack(0x90, 62, 100), 0, s);                // touch D
        r.consume(pack(0x80, 62, 0), 0, s);
        SmartChordMap::Selection before, after;
        CHECK(r.map.select(2, before));
        const size_t n = s.shortMsgs.size();
        for (uint8_t v = 10; v <= 25; ++v) r.consume(pack(0xB0, 15, v), 0, s);  // 15 values of travel
        CHECK(s.shortMsgs.size() == n);                      // knob not forwarded
        CHECK(r.map.select(2, after));
        CHECK(after.index == before.index + 1);              // one step, not fifteen
        for (uint8_t v = 25; v >= 22; --v) r.consume(pack(0xB0, 15, v), 0, s);  // small turn back: no step
        CHECK(r.map.select(2, after));
        CHECK(after.index == before.index + 1);
        for (uint8_t v = 21; v >= 14; --v) r.consume(pack(0xB0, 15, v), 0, s);  // keep turning back: one step
        CHECK(r.map.select(2, after));
        CHECK(after.index == before.index);
        setChordKnob(r, 0);
        CHECK(passesUnchanged(r, pack(0xB0, 15, 64)));
        setChordKnob(r, 1);
        CHECK(r.controls.knobs[0] == 7 && chordKnobOption(r) == 1);
    }

    // ---- OFF: raw pass-through, and clean hand-over in both directions ----
    {
        ChordRouter r = appRouter();
        Sink s;
        r.setBypass(true, s);
        CHECK(s.shortMsgs.empty());
        CHECK(passesUnchanged(r, pack(0x90, 64, 80)));       // key held while OFF
        r.setBypass(false, s);                               // chords back on, key still down
        CHECK(s.shortMsgs.empty());
        CHECK(passesUnchanged(r, pack(0x80, 64, 0)));        // its release goes out raw
        CHECK(passesUnchanged(r, pack(0x90, 64, 0)) == false); // now a chord key again: no raw note
        // Chord held, then OFF: the chord is released at once.
        Sink t;
        r.consume(pack(0x90, 60, 100), 0, t);
        const unsigned ons = countStatus(t.shortMsgs, 0x90);
        CHECK(ons >= 3);
        r.setBypass(true, t);
        CHECK(countStatus(t.shortMsgs, 0x80) == ons);
        for (bool b : r.sounding) CHECK(!b);
        CHECK(passesUnchanged(r, pack(0x80, 60, 0)));        // its late release passes raw (harmless)
        // OFF passes pads (as always) and the chord knob.
        setChordKnob(r, 4);
        CHECK(passesUnchanged(r, pack(0xB0, 15, 64)));
        CHECK(passesUnchanged(r, pack(0x99, 36, 100)));
        r.setBypass(true, t);                                // already OFF: no change
    }

    // ---- keyboard unplugged while keys pressed in OFF are down: they are released ----
    {
        ChordRouter r = appRouter();
        Sink s;
        r.setBypass(true, s);
        CHECK(passesUnchanged(r, pack(0x90, 64, 80)));
        CHECK(passesUnchanged(r, pack(0x90, 67, 80)));
        CHECK(passesUnchanged(r, pack(0x80, 67, 0)));        // released normally
        Sink u;
        r.releaseRawHeld(u);
        CHECK(u.shortMsgs.size() == 1 && u.shortMsgs[0] == pack(0x80, 64, 0));
        Sink v;
        r.releaseRawHeld(v);                                 // nothing left
        CHECK(v.shortMsgs.empty());
    }

    // ---- settings file: each bad value is one rejected line and changes nothing (audit P12) ----
    {
        const std::string longName(65, 'x');
        const char* bad[] = {
            "scale=99", "scale=-1", "scale=", "tonic=H", "tonic=13", "tonic=c#x", "mode=loud", "mode=",
            "knobchannel=40", "knobchannel=0", "knobchannel=-1", "knobchannel=5x", "knobchannel=17",
            "knobs=-5,1,2,3", "knobs=1,2,3", "knobs=128,1,2,3", "knobs=1,2,3,4,5", "knobs=off,off,off,x",
            "input=", "output=", "shape=64", "shape=abc", "shape=4294967297", "shape=0000064",
            "target=0", "target=8", "target=-1", "choice12=maj,0", "choice0=maj,12", "choice0=nonsense,0",
            "choice0=maj", "choicex=maj,0", "colour=purple", "voicing=x", "family=x", "layout=x", "range=x",
            "latch=maybe", "bypass=2", "strum=", "chordnames=3", "chord=zz", "nokey=1", "garbage line",
            "middlec=6", "middlec=",
            "strumms=0", "strumms=7", "strumms=2001", "strumms=", "strumms=fast", "strumms=-5",
            "strumdirection=sideways", "strumdirection=", "strumdirection=UP", "strumlength=long", "strumlength=",
            "strumrate=1/3", "strumrate=1/512", "strumrate=", "strumrate=1/16x", "tempo=19", "tempo=301", "tempo=",
            "tempo=fast", "tempo=120.5",
        };
        std::vector<std::string> lines(std::begin(bad), std::end(bad));
        lines.push_back("input=" + longName);
        lines.push_back("output=" + longName);
        lines.push_back("clockin=" + longName);
        for (const std::string& line : lines) {
            ChordRouter r = appRouter();
            const std::string before = saveIni(r);
            const unsigned rejected = loadIni(line + "\n", r);
            if (rejected != 1 || saveIni(r) != before) {
                printf("bad settings line accepted or changed something: %s\n", line.c_str());
                CHECK(false);
            }
        }
        ChordRouter r = appRouter();                         // a bad line does not stop the good ones
        CHECK(loadIni("scale=99\ntonic=D\nknobchannel=40\nknobchannel=3\n", r) == 2);
        CHECK(r.map.settings().tonic == 2 && r.controls.knobChannel == 2);
    }

    // ---- unplug also releases notes passed through on other channels (audit P10) ----
    {
        ChordRouter r = appRouter();
        Sink s;
        CHECK(passesUnchanged(r, pack(0x91, 50, 90)));       // channel 2: passes through
        CHECK(passesUnchanged(r, pack(0x99, 60, 90)));       // channel 10
        CHECK(passesUnchanged(r, pack(0x93, 70, 90)));
        CHECK(passesUnchanged(r, pack(0x83, 70, 0)));        // released normally
        r.setBypass(true, s);
        CHECK(passesUnchanged(r, pack(0x95, 40, 90)));       // OFF, channel 6
        CHECK(passesUnchanged(r, pack(0x99, 36, 90)));       // OFF, a pad goes out raw
        r.setBypass(false, s);
        CHECK(passesUnchanged(r, pack(0x89, 36, 0)));        // its release goes out raw too
        Sink u;
        r.releaseRawHeld(u);
        CHECK(u.shortMsgs.size() == 3);
        CHECK(std::count(u.shortMsgs.begin(), u.shortMsgs.end(), pack(0x81, 50, 0)) == 1);
        CHECK(std::count(u.shortMsgs.begin(), u.shortMsgs.end(), pack(0x89, 60, 0)) == 1);
        CHECK(std::count(u.shortMsgs.begin(), u.shortMsgs.end(), pack(0x85, 40, 0)) == 1);
        Sink v;
        r.releaseRawHeld(v);
        CHECK(v.shortMsgs.empty());
    }

    // ---- strum spreads notes over time, needsTick while waiting ----
    {
        ChordRouter r = appRouter();
        r.strum = true;
        Sink s;
        r.consume(pack(0x90, 60, 100), 1000, s);
        CHECK(countStatus(s.shortMsgs, 0x90) == 1);
        CHECK(r.needsTick());
        r.tick(5000, s);
        CHECK(!r.needsTick());
        CHECK(countStatus(s.shortMsgs, 0x90) >= 3);
        // The notes shown as sent include the strummed ones still to come.
        Sink u;
        r.consume(pack(0x90, 64, 100), 6000, u);
        CHECK(countStatus(u.shortMsgs, 0x90) == 1);
        CHECK(r.sentCount >= 3 && r.sentKey == 64);
    }

    // ---- the notes of the last chord sent: names, BASS, log line ----
    {
        CHECK(noteNameOctave(60, 4) == "C4" && noteNameOctave(70, 4) == "Bb4" && noteNameOctave(0, 4) == "C-1" &&
              noteNameOctave(127, 4) == "G9" && noteNameOctave(57, 4) == "A3");
        // Middle C name: note 60 is C3, C4 or C5; the rest moves with it. Anything else shows as C4.
        CHECK(noteNameOctave(60, 3) == "C3" && noteNameOctave(0, 3) == "C-2" && noteNameOctave(127, 3) == "G8");
        CHECK(noteNameOctave(60, 5) == "C5" && noteNameOctave(0, 5) == "C0" && noteNameOctave(127, 5) == "G10");
        CHECK(noteNameOctave(60, 0) == "C4" && noteNameOctave(60, 9) == "C4");
        const uint8_t chord[] = {48, 52, 58, 62};
        CHECK(noteNamesText(chord, 4, 4) == "C3 E3 Bb3 D4");
        CHECK(noteNamesText(chord, 4, 3) == "C2 E2 Bb2 D3");
        CHECK(noteNamesText(chord, 4, 5) == "C4 E4 Bb4 D5");
        CHECK(noteNamesText(chord, 0, 4).empty());
        {   // A spelled note keeps the octave of its letter: Cb is one step under C4, so MIDI 59 reads Cb4.
            const NoteSpeller gb = makeSpellerOnLetter(6, 4, ScaleMode::Major);
            CHECK(noteNameOctave(59, 4, gb) == "Cb4" && noteNameOctave(66, 4, gb) == "Gb4");
            const NoteSpeller fs = makeSpeller(6, ScaleMode::Major);
            CHECK(noteNameOctave(65, 4, fs) == "E#4" && noteNameOctave(60, 4, fs) == "C4");
        }
        {   // The setting: middlec=3|4|5 in the settings file, default 4; a bad value falls back to 4.
            ChordRouter d = appRouter();
            CHECK(d.middleC == 4u && saveIni(d).find("\nmiddlec=4\n") != std::string::npos);
            for (unsigned o = 3; o <= 5; ++o) {
                ChordRouter m = appRouter();
                CHECK(loadIni("middlec=" + std::to_string(o) + "\n", m) == 0 && m.middleC == o);
                CHECK(saveIni(m).find("\nmiddlec=" + std::to_string(o) + "\n") != std::string::npos);
                ChordRouter back = appRouter();
                CHECK(loadIni(saveIni(m), back) == 0 && back.middleC == o);
            }
            for (const char* bad : {"middlec=6", "middlec=0", "middlec=", "middlec=C5", "middlec=44"}) {
                ChordRouter m = appRouter();
                m.middleC = 5;
                CHECK(loadIni(std::string(bad) + "\n", m) == 1 && m.middleC == 4u);
            }
            // Display only: the notes sent are the same whatever middle C is called.
            ChordRouter x = appRouter(), y = appRouter();
            y.middleC = 5;
            Sink sx, sy;
            x.consume(pack(0x90, 60, 100), 0, sx);
            y.consume(pack(0x90, 60, 100), 0, sy);
            CHECK(sx.shortMsgs == sy.shortMsgs && !sx.shortMsgs.empty());
            CHECK(y.log.back().find(" notes: " + noteNamesText(y.sentNotes, y.sentCount, 5)) != std::string::npos);
        }
        ChordRouter r = appRouter();
        CHECK(r.sentCount == 0 && r.sentKey == -1);
        Sink s;
        r.consume(pack(0x90, 60, 100), 0, s);
        std::vector<uint8_t> ons;
        for (uint32_t m : s.shortMsgs)
            if ((m & 0xFFu) == 0x90) ons.push_back(static_cast<uint8_t>((m >> 8) & 0x7Fu));
        CHECK(ons.size() == r.sentCount);
        for (size_t i = 0; i < ons.size() && i < r.sentCount; ++i) CHECK(ons[i] == r.sentNotes[i]);
        CHECK(r.log.back().find(" notes: " + noteNamesText(r.sentNotes, r.sentCount, r.middleC)) != std::string::npos);
        r.consume(pack(0x80, 60, 0), 0, s);
        const unsigned plain = r.sentCount;
        const uint8_t lowest = r.sentNotes[0];
        r.bassNote = true;
        r.consume(pack(0x90, 60, 100), 0, s);
        CHECK(r.sentNotes[0] == lowest - 12 && r.sentNotes[1] == lowest);
        CHECK(r.sentCount == (plain < 5 ? plain + 1 : 5));
        for (unsigned i = 1; i < r.sentCount; ++i) CHECK(r.sentNotes[i] > r.sentNotes[i - 1]);
        r.consume(pack(0x80, 60, 0), 0, s);
        // Fixed chords: key + the chord's intervals.
        r.bassNote = false;
        r.mode = ChordPlayMode::Fixed;
        r.consume(pack(0x90, 48, 100), 0, s);
        CHECK(noteNamesText(r.sentNotes, r.sentCount, 4).rfind("C3 ", 0) == 0);
        r.consume(pack(0x80, 48, 0), 0, s);
    }

    // ---- Rootless voicing: no root in the chord; BASS puts the root under it ----
    {
        ChordRouter r = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\ncolour=9ths\nvoicing=rootless\nbass=off\n", r) == 0);
        CHECK(r.style == VoicingStyle::Rootless);
        Sink s;
        r.consume(pack(0x90, 60, 100), 0, s);          // C in C major: a C chord with a 9th
        CHECK(r.sentCount >= 3);
        for (unsigned i = 0; i < r.sentCount; ++i) CHECK(r.sentNotes[i] % 12u != 0u);
        r.consume(pack(0x80, 60, 0), 0, s);
        r.bassNote = true;
        r.consume(pack(0x90, 60, 100), 0, s);
        CHECK(r.sentCount >= 4 && r.sentNotes[0] % 12u == 0u);
        CHECK(r.sentNotes[1] > r.sentNotes[0] && r.sentNotes[1] - r.sentNotes[0] < 12);
        for (unsigned i = 1; i < r.sentCount; ++i) CHECK(r.sentNotes[i] % 12u != 0u);
        r.consume(pack(0x80, 60, 0), 0, s);
        CHECK(countStatus(s.shortMsgs, 0x90) == countStatus(s.shortMsgs, 0x80));
        CHECK(saveIni(r).find("voicing=rootless\n") != std::string::npos);
        ChordRouter d = appRouter();
        CHECK(loadIni("voicing=drop-2\n", d) == 0 && d.style == VoicingStyle::Drop2);
        CHECK(saveIni(d).find("voicing=drop2\n") != std::string::npos);
        ChordRouter e = appRouter();
        CHECK(loadIni(saveIni(d), e) == 0 && e.style == VoicingStyle::Drop2);
    }

    // ---- Lead-to target: off by default (no lead chords anywhere); target=6 aims at vi ----
    {
        ChordRouter a = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\n", a) == 0);
        CHECK(a.map.settings().target == kNoLeadTarget);
        CHECK(saveIni(a).find("target=off\n") != std::string::npos);
        ChordCandidate out[SmartChordMap::kMaxCandidates];
        for (unsigned sc = 0; sc < static_cast<unsigned>(ScaleMode::Count); ++sc)
            for (unsigned rg = 0; rg < static_cast<unsigned>(ChordRange::Count); ++rg)
                for (uint8_t pc = 0; pc < 12; ++pc) {
                    SmartChordSettings s = a.map.settings();
                    s.scale = static_cast<ScaleMode>(sc);
                    s.range = static_cast<ChordRange>(rg);
                    const size_t n = SmartChordMap::build(s, pc, out, SmartChordMap::kMaxCandidates);
                    for (size_t i = 0; i < n; ++i) CHECK(out[i].kind != CandidateKind::Lead);
                }
        ChordRouter b = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\ntarget=6\n", b) == 0);
        CHECK(b.map.settings().target == 5 && SmartChordMap::leadTargetPc(b.map.settings()) == 9);
        CHECK(saveIni(b).find("target=6\n") != std::string::npos);
        ChordRouter c = appRouter();
        CHECK(loadIni(saveIni(b), c) == 0 && c.map.settings().target == 5);
        CHECK(loadIni("target=8\n", c) != 0 && loadIni("target=0\n", c) != 0 && c.map.settings().target == 5);
        auto has = [&](const SmartChordSettings& st, uint8_t key, uint8_t root, ChordType t, SpiceTag tag) {
            const size_t n = SmartChordMap::build(st, key, out, SmartChordMap::kMaxCandidates);
            for (size_t i = 0; i < n; ++i)
                if (out[i].root == root && out[i].bass == key && out[i].type == t && out[i].kind == CandidateKind::Lead &&
                    out[i].tag == tag)
                    return true;
            return false;
        };
        const SmartChordSettings vi = b.map.settings();
        CHECK(has(vi, 4, 4, ChordType::Dominant7, SpiceTag::Secondary));       // E7 into Am
        CHECK(has(vi, 4, 4, ChordType::DominantFlat9, SpiceTag::Secondary));   // E7b9: Am is minor
        CHECK(!has(vi, 4, 4, ChordType::Dominant9, SpiceTag::Secondary));
        CHECK(has(vi, 11, 4, ChordType::Dominant7, SpiceTag::Secondary));      // E7/B
        CHECK(has(vi, 10, 10, ChordType::Dominant7, SpiceTag::TritoneSub));    // Bb7 slides into Am
        CHECK(has(vi, 8, 8, ChordType::Diminished7, SpiceTag::Passing));       // G#dim7 steps up into Am
        CHECK(!has(vi, 0, 0, ChordType::Dominant7, SpiceTag::Secondary));
        CHECK(loadIni("target=5\n", c) == 0);                                  // G is major: V9/V is D9
        CHECK(has(c.map.settings(), 2, 2, ChordType::Dominant9, SpiceTag::Secondary));
        CHECK(!has(c.map.settings(), 2, 2, ChordType::DominantFlat9, SpiceTag::Secondary));
    }

    // ---- settings file round trip, including ports and the new switches ----
    {
        ChordRouter a = appRouter();
        a.inputPort = "2- USB Keys";
        a.outputPort = "loopMIDI Port 1";
        a.bypass = true;
        setChordKnob(a, 4);
        (void)a.map.setTonic(9);
        (void)a.map.setScale(ScaleMode::Dorian);
        CHECK(chooseCandidate(a, 2, 1));
        const std::string text = saveIni(a);
        CHECK(text.find("input=2- USB Keys\n") != std::string::npos);
        CHECK(text.find("protectinput=on\n") != std::string::npos);
        CHECK(text.find("output=loopMIDI Port 1\n") != std::string::npos);
        CHECK(text.find("padcontrols=") == std::string::npos && text.find("pads=") == std::string::npos &&
              text.find("padchannel=") == std::string::npos);
        CHECK(text.find("bypass=on\n") != std::string::npos);
        CHECK(text.find("knobs=15,off,off,off\n") != std::string::npos);
        ChordRouter b = appRouter();
        CHECK(loadIni(text, b) == 0);
        CHECK(saveIni(b) == text);
        CHECK(b.inputPort == "2- USB Keys" && b.outputPort == "loopMIDI Port 1");
        CHECK(b.bypass && chordKnobOption(b) == 4);
        ChordRouter c = appRouter();
        CHECK(loadIni("input=\npadcontrols=maybe\nbypass=off\n", c) == 1);  // only input= is bad
        CHECK(c.inputPort.empty() && !c.bypass);  // no input chosen until the app finds one
        CHECK(saveIni(c).find("\ninput=") == std::string::npos);  // an empty input is not written
        CHECK(text.find("outputchosen=off\n") != std::string::npos && !b.outputChosen);  // set here, not picked
    }
    testOutputChosen();

    // ---- NEVER SEND TO THE INPUT KEYBOARD: protectinput=on|off, on when bad or missing ----
    {
        ChordRouter a = appRouter();
        CHECK(a.protectInput);
        CHECK(loadIni("protectinput=off\n", a) == 0 && !a.protectInput);
        CHECK(saveIni(a).find("protectinput=off\n") != std::string::npos);
        CHECK(loadIni("protectinput=on\n", a) == 0 && a.protectInput);
        a.protectInput = false;
        CHECK(loadIni("protectinput=maybe\n", a) == 1 && a.protectInput);  // a bad value means on
        ChordRouter b = appRouter();
        b.protectInput = false;
        const std::string noKey = "tonic=D\n";
        ChordRouter c = appRouter();
        CHECK(loadIni(noKey, c) == 0 && c.protectInput);  // a missing key means on
        ChordRouter d = appRouter();
        CHECK(loadIni(saveIni(b), d) == 0 && !d.protectInput);
    }

    // ---- an old settings file with pad-control lines loads cleanly; pads still pass straight through (Q46) ----
    {
        ChordRouter r = appRouter();
        CHECK(loadIni("padcontrols=on\npadchannel=10\npads=36,37,38,39,40,41,42,43\ntonic=D\n", r) == 0);
        CHECK(r.map.settings().tonic == 2);
        const ChordPlayMode modeBefore = r.mode;
        for (uint8_t pad = 36; pad <= 43; ++pad) {
            CHECK(passesUnchanged(r, pack(0x99, pad, 100)));
            CHECK(passesUnchanged(r, pack(0x89, pad, 0)));
        }
        CHECK(r.mode == modeBefore && r.map.settings().tonic == 2);
        const std::string text = saveIni(r);
        CHECK(text.find("padcontrols=") == std::string::npos && text.find("pads=") == std::string::npos &&
              text.find("padchannel=") == std::string::npos);
    }
}

TEST_NOINLINE static void testSixNoteIntegration() {
    struct Case { ChordType type; const char* name; uint8_t intervals[6]; };
    const Case cases[] = {
        {ChordType::KennyBarronMinor11, "m11KB", {0,7,14,15,22,29}},
        {ChordType::Resonance, "6/9#11full", {0,4,7,9,14,18}},
        {ChordType::Dominant13Add11, "13add11", {0,4,10,14,17,21}},
        {ChordType::SixNoteFourths, "fourths6", {0,6,11,17,22,28}}
    };
    auto pitches = [](const Sink& s, unsigned status) { std::vector<uint8_t> out; for (auto m : s.shortMsgs) if ((m & 255u) == status) out.push_back(static_cast<uint8_t>((m >> 8) & 127u)); return out; };
    auto mask = [](const std::vector<uint8_t>& notes) { unsigned m = 0; for (auto n : notes) m |= 1u << (n % 12u); return m; };
    for (const auto& c : cases) {
        printf("Six-note integration: %s\n", c.name);
        std::vector<uint8_t> exact; for (auto n : c.intervals) exact.push_back(static_cast<uint8_t>(60 + n));
        auto rp = newRouter(); auto& r = *rp;
        CHECK(loadIni(std::string("mode=fixed\nchordnames=2\nchord=") + c.name + "\n", r) == 0);
        CHECK(r.engine.chordType() == c.type);
        r.strum = false; r.bassNote = false; Sink s;
        r.consume(pack(0x90,60,100),1000,s);
        CHECK(pitches(s,0x90) == exact);
        CHECK(r.sentCount == 6 && r.lastPlayed.count == 6 && !r.lastPlayed.name.empty());
        CHECK(r.trail.size == 1 && r.trail.newest(0).count == 6);
        for (unsigned i = 0; i < 6; ++i) CHECK(r.trail.newest(0).notes[i] == exact[i]);
        r.consume(pack(0x80,60,0),1100,s);
        auto offs = pitches(s,0x80); std::sort(offs.begin(),offs.end()); CHECK(offs == exact);
        CHECK(!r.engine.isHeld(60)); for (bool b : r.sounding) CHECK(!b);
        r.bassNote = true; Sink fullBass;
        r.consume(pack(0x90,60,100),1200,fullBass);
        auto lowered = exact; lowered[0] -= 12;
        CHECK(pitches(fullBass,0x90) == lowered);
        r.consume(pack(0x80,60,0),1300,fullBass);
        auto bo = pitches(fullBass,0x80); std::sort(bo.begin(),bo.end()); CHECK(bo == lowered);
        r.bassNote = false;
        for (auto direction : {StrumDirection::Up, StrumDirection::Down}) {
            r.strum = true; r.strumMs = 10; r.strumDir = direction; Sink st;
            r.consume(pack(0x90,60,100),2000,st); CHECK(pitches(st,0x90).size() == 1);
            r.tick(2100,st); auto expected = exact; if (direction == StrumDirection::Down) std::reverse(expected.begin(),expected.end());
            CHECK(pitches(st,0x90) == expected);
            r.consume(pack(0x80,60,0),2200,st); auto off = pitches(st,0x80); std::sort(off.begin(),off.end()); CHECK(off == exact);
            CHECK(!r.needsTick()); for (bool b : r.sounding) CHECK(!b);
        }
        auto fp = newRouter(); auto& f = *fp; f.mode = ChordPlayMode::Free; f.strum = false; f.bassNote = false;
        f.family = ChordFamilies::familyOf(c.type); f.shape = ChordFamilies::indexInFamily(c.type);
        CHECK(ChordFamilies::shape(f.family,f.shape) == c.type);
        Sink fs; f.consume(pack(0x90,60,100),3000,fs); auto voiced = pitches(fs,0x90);
        CHECK(voiced.size() == 6 && mask(voiced) == mask(exact));
        CHECK(f.lastPlayed.count == 6 && f.trail.newest(0).count == 6);
        f.consume(pack(0x80,60,0),3100,fs);
        auto fo = pitches(fs,0x80); std::sort(fo.begin(),fo.end()); CHECK(fo == voiced);
        // A six-note chord is refused for a key assignment, never cut to five notes.
        f.pinNewest(); CHECK(!f.pins.find(60));
        CHECK(!f.log.empty() && f.log.back().find("AT MOST FIVE NOTES") != std::string::npos);
        f.style = VoicingStyle::Rootless; Sink rs;
        f.consume(pack(0x90,60,100),4000,rs); auto rootless = pitches(rs,0x90);
        CHECK(rootless.size() == 5 && mask(rootless) == (mask(exact) & ~1u));
        f.consume(pack(0x80,60,0),4100,rs);
        f.bassNote = true; Sink bs; f.consume(pack(0x90,60,100),5000,bs); auto bass = pitches(bs,0x90);
        CHECK(bass.size() == 6 && mask(bass) == mask(exact));
        if (!bass.empty()) CHECK(bass.front() % 12u == 0);
        f.consume(pack(0x80,60,0),5100,bs); CHECK(countStatus(bs.shortMsgs,0x80) == 6);
        for (bool b : f.sounding) CHECK(!b);
    }
}

TEST_NOINLINE static void testSixNoteSmart() {
    const ChordType types[] = {ChordType::KennyBarronMinor11, ChordType::Resonance, ChordType::Dominant13Add11, ChordType::SixNoteFourths};
    const unsigned intervals[4][6] = {{0,7,14,15,22,29},{0,4,7,9,14,18},{0,4,10,14,17,21},{0,6,11,17,22,28}};
    for (unsigned i = 0; i < 4; ++i) {
        auto rp = newRouter(); auto& r = *rp;
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\nrange=chromatic\nextensions=11ths-13ths\nvoicing=close\n",r) == 0);
        ChordCandidate candidates[SmartChordMap::kMaxCandidates];
        size_t n = 0, index = 0;
        unsigned scale = 0;
        for (; scale < static_cast<unsigned>(ScaleMode::Count); ++scale) {
            (void)r.map.setScale(static_cast<ScaleMode>(scale));
            n = SmartChordMap::build(r.map.settings(),0,candidates,SmartChordMap::kMaxCandidates);
            index = n;
            for (size_t k = 0; k < n; ++k) if (candidates[k].type == types[i] && candidates[k].root == 0 && candidates[k].bass == 0) { index = k; break; }
            if (index < n) break;
        }
        printf("SMART scale index: %u\n",scale);
        printf("SMART shape %u: candidate %zu/%zu\n",i,index,n);
        CHECK(index < n); if (index == n) continue;
        CHECK(chooseCandidate(r,0,index));
        CHECK(r.map.choice(0).type == types[i]);
        r.strum = false; r.bassNote = false; Sink s;
        r.consume(pack(0x90,60,93),1000,s);
        CHECK(countStatus(s.shortMsgs,0x90) == 6 && r.sentCount == 6 && r.lastPlayed.count == 6);
        unsigned expected = 0, actual = 0;
        for (auto d : intervals[i]) expected |= 1u << (d % 12u);
        for (auto m : s.shortMsgs) if ((m & 255u) == 0x90) { actual |= 1u << (((m >> 8) & 127u) % 12u); CHECK(((m >> 16) & 127u) == 93); }
        CHECK(actual == expected);
        CHECK(r.trail.size == 1 && r.trail.newest(0).count == 6);
        CHECK(!r.lastPlayed.name.empty() && r.lastPlayed.name == r.trail.newest(0).name);
        printf("SMART name: %s\n",r.lastPlayed.name.c_str());
        r.consume(pack(0x80,60,0),1100,s);
        CHECK(countStatus(s.shortMsgs,0x80) == 6);
        CHECK(!r.engine.isHeld(60)); for (bool b : r.sounding) CHECK(!b);
        auto restored = newRouter(); CHECK(loadIni(saveIni(r),*restored) == 0);
        CHECK(restored->map.choice(0).type == types[i]);
        r.bassNote = true; Sink bs; r.consume(pack(0x90,60,93),2000,bs);
        printf("BASS shape %u: %s\n",i,noteNamesText(r.sentNotes,r.sentCount,4).c_str());
        CHECK(r.sentCount == 6 && countStatus(bs.shortMsgs,0x90) == 6);
        r.consume(pack(0x80,60,0),2100,bs); CHECK(countStatus(bs.shortMsgs,0x80) == 6);
        for (bool b : r.sounding) CHECK(!b);
    }
}

TEST_NOINLINE static void testSixNoteExport() {
    const char* names[] = {"m11KB","6/9#11full","13add11","fourths6"};
    const unsigned intervals[4][6] = {{0,7,14,15,22,29},{0,4,7,9,14,18},{0,4,10,14,17,21},{0,6,11,17,22,28}};
    std::vector<MemoryItem> items;
    using Event = std::array<unsigned,4>;
    std::vector<Event> expected;
    for (unsigned i = 0; i < 4; ++i) {
        auto rp = newRouter(); auto& r = *rp; Sink sink;
        CHECK(loadIni(std::string("mode=fixed\nchordnames=2\nchord=")+names[i]+"\n",r) == 0);
        r.strum = false; r.bassNote = false;
        r.consume(pack(0x90,60,uint8_t(91+i)),1000,sink);
        CHECK(r.lastPlayed.valid() && r.lastPlayed.count == 6);
        items.push_back(r.lastPlayed);
        for (auto d : intervals[i]) expected.push_back({i*480,0x92,60+d,91+i});
        for (auto d : intervals[i]) expected.push_back({i*480+360,0x82,60+d,64});
        r.consume(pack(0x80,60,0),1100,sink);
    }
    for (int format = 0; format <= 1; ++format) {
        MidiExportOptions opt; opt.format = format; opt.channel = 2; opt.stepTicks = 480; opt.gateTicks = 360;
        auto bytes = midiFileBytes(items,opt);
        CHECK(bytes.size() > 14); if (bytes.size() <= 14) continue;
        if (const char* dir = std::getenv("LEIA_STEP29_EXPORT_DIR")) {
            auto path = std::filesystem::path(dir)/("six-note-format"+std::to_string(format)+".mid");
            std::ofstream out(path,std::ios::binary); out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size()); out.close(); CHECK(out.good());
            std::ifstream in(path,std::ios::binary); std::vector<uint8_t> readback((std::istreambuf_iterator<char>(in)),{});
            CHECK(readback == bytes); bytes = std::move(readback);
        }
        std::vector<Event> events; std::vector<std::pair<unsigned,std::string>> markers;
        auto parse = [&]() {
            if (bytes.size() < 14 || std::string(bytes.begin(),bytes.begin()+4) != "MThd" || bytes[7] != 6 || bytes[9] != format || bytes[11] != format+1 || bytes[12] != 1 || bytes[13] != 224) return false;
            size_t p = 14;
            for (int track = 0; track <= format; ++track) {
                if (bytes.size()-p < 8 || std::string(bytes.begin()+p,bytes.begin()+p+4) != "MTrk") return false;
                size_t len = 0; for (unsigned j=4;j<8;++j) len = (len<<8)|bytes[p+j];
                p += 8; if (len > bytes.size()-p) return false; const size_t end=p+len;
                unsigned tick=0; bool eot=false;
                auto vlq = [&](unsigned& v) { v=0; for (int k=0;k<4;++k) { if(p>=end) return false; unsigned b=bytes[p++]; v=(v<<7)|(b&127); if(!(b&128)) return true; } return false; };
                while (p<end) {
                    unsigned delta=0; if (!vlq(delta) || p>=end) return false; tick+=delta; unsigned status=bytes[p++];
                    if (status==255) {
                        if(p>=end) return false; unsigned type=bytes[p++], size=0; if(!vlq(size)||size>end-p) return false;
                        if(type==6) markers.push_back({tick,std::string(bytes.begin()+p,bytes.begin()+p+size)});
                        p+=size; if(type==47) { if(size || p!=end || tick!=1920) return false; eot=true; }
                    } else {
                        if ((status!=0x92 && status!=0x82) || end-p<2) return false;
                        unsigned pitch=bytes[p++], velocity=bytes[p++]; events.push_back({tick,status,pitch,velocity});
                    }
                }
                if(!eot) return false;
            }
            return p==bytes.size();
        };
        CHECK(parse()); CHECK(events==expected); CHECK(markers.size()==4);
        for(unsigned i=0;i<markers.size() && i<4;++i) { CHECK(markers[i].first==i*480); CHECK(markers[i].second.find(names[i])!=std::string::npos); }
        printf("Six-note MIDI format %d: %zu events, %zu markers, %zu bytes\n",format,events.size(),markers.size(),bytes.size());
    }
}

TEST_NOINLINE static void testExtendedTargetPersistence() {
    for (unsigned degree=8; degree<=10; ++degree) {
        auto a=newRouter(); auto b=newRouter();
        CHECK(loadIni("scale=messiaen-7\n",*a)==0);
        CHECK(a->map.settings().scale==ScaleMode::Messiaen7);
    for (const auto& pair : {std::pair<const char*,ScaleMode>{"Tizita major",ScaleMode::MajorPentatonic}, {"Tizita minor",ScaleMode::Hirajoshi}, {"Bati major",ScaleMode::Okinawan}, {"Bati minor",ScaleMode::MinorPentatonic}, {"Ambassel",ScaleMode::JapaneseIn}, {"Ambassel II",ScaleMode::JapaneseYo}, {"Anchihoye",ScaleMode::Anchihoye}}) {
        ScaleMode mode=ScaleMode::Chromatic; CHECK(tryParseScale(pair.first,mode) && mode==pair.second);
    }
        const auto line=std::string("target=")+std::to_string(degree)+"\n";
        CHECK(loadIni(line,*a)==0);
        CHECK(a->map.settings().target==degree-1);
        const auto saved=saveIni(*a);
        CHECK(saved.find(line)!=std::string::npos);
        CHECK(loadIni(saved,*b)==0 && saveIni(*b)==saved);
        CHECK(b->map.settings().target==degree-1);
        b->map.setScale(ScaleMode::Major);
        CHECK(b->map.settings().target==kNoLeadTarget);
        CHECK(saveIni(*b).find("target=off\n")!=std::string::npos);
        CHECK(loadIni(saveIni(*b),*a)==0);
        CHECK(loadIni(line,*a)!=0);
    }
    printf("Extended target persistence: degrees VIII-X checked\n");
}




static bool humanizationTests() {
    ChordRouter r; r.mode = ChordPlayMode::Fixed; r.engine.setChordType(ChordType::Major); r.humanize = true;
    std::vector<uint32_t> events; auto send = [&](uint32_t m) { events.push_back(m); };
    auto on = [&](uint8_t n,uint8_t v,uint64_t t) { r.consume(pack(0x90,n,v),t,send); };
    auto off = [&](uint8_t n,uint64_t t) { r.consume(pack(0x80,n,0),t,send); };
    auto balanced = [&]() {
        int refs[16][128]{};
        for(uint32_t m:events) { const unsigned type=m&0xF0, c=m&15, n=(m>>8)&127, v=(m>>16)&127;
            if(type==0x90 && v) { if(++refs[c][n]!=1) return false; }
            else if(type==0x80 || type==0x90) { if(--refs[c][n]!=0) return false; } }
        for(auto& channel:refs) for(int n:channel) if(n) return false; return true;
    };
    for(unsigned rep=0;rep<512;++rep) {
        events.clear(); const uint8_t velocity=static_cast<uint8_t>(1+rep%127);
        on(60,velocity,100);
        if(events.size()!=1 || r.pending.size()!=2) return false;
        for(const auto& q:r.pending) if(q.due<101 || q.due>106 || !q.velocity) return false;
        r.tick(106,send); if(events.size()!=3 || !r.pending.empty()) return false;
        int top=-1, other=0; for(uint32_t m:events) { int v=(m>>16)&127; if(((m>>8)&127)==67) top=v; else other=std::max(other,v); }
        if(top<other || (velocity<=116 && top==other)) return false;
        off(60,107); if(!balanced()) return false;
    }
    events.clear(); on(60,80,200); off(60,200); r.tick(210,send); if(!balanced() || !r.pending.empty() || events.size()!=2) return false;
    events.clear(); on(60,80,300); on(64,80,300); off(60,300); r.tick(306,send);
    if(!r.sounding[64] || !r.sounding[68] || !r.sounding[71]) return false;
    off(64,307); if(!balanced()) return false;
    events.clear(); on(60,90,400); r.panic(send); r.tick(410,send); if(!balanced() || !r.pending.empty()) return false;
    r.strum=true; r.strumMs=20;
    for(auto d:{StrumDirection::Up,StrumDirection::Down,StrumDirection::Alternate}) {
        r.strumDir=d; events.clear(); on(60,90,500);
        if(r.pending.size()!=2 || r.pending[0].due<520 || r.pending[0].due>526 || r.pending[1].due<540 || r.pending[1].due>546) return false;
        r.tick(550,send); off(60,560); if(!balanced()) return false;
    }
    ChordRouter restored; if(loadIni(saveIni(r),restored)!=0 || !restored.humanize) return false;
    r.humanize=false; events.clear(); r.strum=false; on(60,90,600);
    if(events.size()!=3 || !r.pending.empty()) return false;
    for(auto m:events) if(((m>>16)&127)!=90) return false;
    off(60,601); if(!balanced()) return false;
    printf("PASS: humanization bounds, top voice, early release, overlapping keys, panic, strum and settings\n"); return true;
}

static bool independentBassTests() {
    ChordRouter r; r.mode=ChordPlayMode::Fixed; r.engine.setChordType(ChordType::Major); r.bassNote=true; r.bassChannel=1;
    std::vector<uint32_t> events; auto send=[&](uint32_t m){events.push_back(m);};
    auto note=[&](uint8_t status,uint8_t n,uint8_t v,uint64_t now){r.consume(pack(status,n,v),now,send);};
    auto balanced=[&](){ int refs[16][128]{}; for(auto m:events){unsigned type=m&0xF0,c=m&15,n=(m>>8)&127,v=(m>>16)&127; if(type==0x90 && v){if(++refs[c][n]!=1)return false;}else if(type==0x80 || type==0x90){if(--refs[c][n]!=0)return false;}} for(auto& ch:refs)for(int x:ch)if(x)return false;return true;};
    note(0x90,60,90,100);
    if(events.size()!=4 || events[0]!=pack(0x91,48,90) || events[1]!=pack(0x90,60,90) || !r.bassSounding[48]) return false;
    note(0x90,48,90,101);
    if(!r.sounding[48] || !r.bassSounding[48]) return false;
    note(0x80,60,0,102); if(r.bassSounding[48] || !r.sounding[48])return false;
    note(0x80,48,0,103); if(!balanced())return false;
    events.clear(); note(0x91,48,80,200); note(0x90,60,90,201); note(0x80,60,0,202);
    if(events.size()!=7 || !r.outOn(1,48))return false;
    note(0x81,48,0,203); if(!balanced())return false;
    events.clear(); note(0x90,60,90,300); r.setBassChannel(2,send); if(!balanced() || r.bassChannel!=2)return false;
    for(bool human:{false,true}) for(auto d:{StrumDirection::Up,StrumDirection::Down,StrumDirection::Alternate}) for(auto length:{StrumLength::Ring,StrumLength::OneStep}) {
        r.humanize=human; r.strum=true; r.strumMs=20; r.strumDir=d; r.strumLength=length; events.clear();
        note(0x90,60,90,400); r.tick(500,send); note(0x80,60,0,501); if(!balanced() || !r.pending.empty())return false;
        events.clear(); note(0x90,60,90,600); r.tick(621,send); note(0x80,60,0,622); r.tick(800,send); if(!balanced() || !r.pending.empty())return false;
    }
    r.strum=false; r.humanize=true; events.clear(); note(0x90,60,90,900); r.tick(906,send); r.panic(send); if(!balanced() || !r.pending.empty())return false;
    r.humanize=false; r.latch=true; events.clear(); note(0x90,60,90,1000); note(0x80,60,0,1001);
    if(!r.bassSounding[48])return false; note(0x90,64,90,1002); r.stop(send); if(!balanced())return false;
    ChordRouter restored; if(loadIni(saveIni(r),restored)!=0 || restored.bassChannel!=2)return false;
    ChordRouter a,b; a.bassNote=b.bassNote=true; b.bassChannel=0; std::vector<uint32_t> left,right; auto sa=[&](uint32_t m){left.push_back(m);}; auto sb=[&](uint32_t m){right.push_back(m);};
    for(unsigned i=0;i<128;++i){auto m=pack(0x90,static_cast<uint8_t>(i),90); a.consume(m,0,sa);b.consume(m,0,sb); m=pack(0x80,static_cast<uint8_t>(i),0);a.consume(m,1,sa);b.consume(m,1,sb);}
    if(left!=right)return false;
    printf("PASS: separate bass ownership, shared pitches, raw overlap, channel change, strum, humanize, latch, panic and SAME equivalence\n");return true;
}

static void testChordToggle() {
    auto p = newRouter(); auto& r = *p; Sink s;
    CHECK(applySetting(r, "chordtogglecc", "23,1"));
    CHECK(saveIni(r).find("chordtogglecc=23,1") != std::string::npos);
    r.consume(pack(0xB0,23,127),0,s); CHECK(r.bypass && s.shortMsgs.empty());
    r.consume(pack(0xB0,23,100),1,s); CHECK(r.bypass && s.shortMsgs.empty());
    CHECK(passesUnchanged(r,pack(0x90,61,88)));
    r.consume(pack(0xB0,23,0),2,s); CHECK(r.bypass && s.shortMsgs.empty());
    r.consume(pack(0xB0,23,64),3,s); CHECK(!r.bypass && s.shortMsgs.empty());
    CHECK(passesUnchanged(r,pack(0x80,61,0)));
    CHECK(applySetting(r,"chordtogglecc","n36,10"));
    r.actions.releaseAll();
    r.consume(pack(0x99,36,80),4,s); CHECK(r.bypass && s.shortMsgs.empty());
    r.consume(pack(0x89,36,0),5,s); CHECK(r.bypass && s.shortMsgs.empty());
    r.consume(pack(0x99,36,90),6,s); CHECK(!r.bypass && s.shortMsgs.empty());
}
int main() {
    testChordToggle();
    if(!independentBassTests()){printf("FAIL: independent bass tests\n");return 1;}

    if (!humanizationTests()) { printf("FAIL: humanization tests\n"); return 1; }

    testSixNoteIntegration();
    testSixNoteSmart();
    testExtendedTargetPersistence();
    testSixNoteExport();
    testMainEarly();
    testMainLater();
    testTwoSources();
    testAuditFixes();
    testRenamedWords();
    testStrumR1();

    if (failures) { printf("pc chord router: %d failures\n", failures); return 1; }
    printf("pc chord router: ok\n");
    return 0;
}

// The rest of main's old checks, in a frame of their own (testMainEarly holds the first half): one frame
// with all of them passed the 1 MB stack once each ChordRouter held the clock follower (see the /STACK note at the top).
TEST_NOINLINE static void testMainLater() {
    // ---- "maj7#11" is the true maj7#11 (C E G B F#) in old files too (no chordnames=2 line) ----
    {
        ChordRouter a = appRouter();
        CHECK(loadIni("chord=maj7#11\nchoice5=maj7#11,0\n", a) == 0);
        CHECK(a.engine.chordType() == ChordType::Major7Sharp11);
        CHECK(a.map.choice(5).custom && a.map.choice(5).type == ChordType::Major7Sharp11);
        ChordRouter a9 = appRouter();
        CHECK(loadIni("chord=maj9#11\n", a9) == 0 && a9.engine.chordType() == ChordType::Major9Sharp11);
        ChordRouter b = appRouter();
        CHECK(loadIni("# x\nchordnames=2\nchord=maj7#11\nchoice5=maj7#11,0\n", b) == 0);
        CHECK(b.engine.chordType() == ChordType::Major7Sharp11);
        CHECK(b.map.choice(5).type == ChordType::Major7Sharp11);
        const std::string text = saveIni(b);
        CHECK(text.find("chordnames=2\n") != std::string::npos);
        ChordRouter c = appRouter();
        CHECK(loadIni(text, c) == 0 && saveIni(c) == text);
        CHECK(c.map.choice(5).type == ChordType::Major7Sharp11);
        ChordRouter d = appRouter();
        CHECK(loadIni("chordnames=7\n", d) == 1);
        // Half-diminished 11th: lower case numeral with the o-slash 11 suffix.
        SmartChordSettings s;
        const std::string num = describeFunction(s, cand(2, 2, ChordType::Minor11Flat5)).numeral;
        CHECK(num == "ii\xC3\xB8" "11");
    }

    // ---- port names ----
    {
        const std::vector<std::string> ins = {"MIDIIN2 (USB Keys)", "USB Keys", "loopMIDI Port"};
        CHECK(findPortByName(ins, "USB Keys") == 1);
        CHECK(findPortByName(ins, "usb keys") == 1);
        CHECK(findPortByName(ins, "Missing") == -1);
        CHECK(findPortByName(ins, "") == -1);
        const std::vector<std::string> again = {"2- USB Keys", "loopMIDI Port"};
        CHECK(findPortByName(again, "USB Keys") == 0);
        CHECK(findPortByName(again, "loopmidi port") == 1);
        // NEVER SEND TO THE INPUT KEYBOARD: the same name, ignoring an "N- " prefix and case.
        CHECK(outputBlocked(true, "USB Keys", "USB Keys") && outputBlocked(true, "USB Keys", "2- usb keys"));
        CHECK(outputBlocked(true, "3- USB Keys", "USB KEYS"));
        CHECK(!outputBlocked(false, "USB Keys", "USB Keys"));  // unticked: allowed
        CHECK(!outputBlocked(true, "USB Keys", "loopMIDI Port") && !outputBlocked(true, "", ""));
        CHECK(!outputBlocked(true, "USB Keys", "MIDIOUT2 (USB Keys)"));  // only the same name is blocked
        // The first input: not loopMIDI and not the output; -1 when none fits.
        CHECK(pickDefaultInput({"loopMIDI Port", "USB Keys", "Other"}, "loopMIDI Port") == 1);
        CHECK(pickDefaultInput({"Thru", "USB Keys"}, "2- thru") == 1);
        CHECK(pickDefaultInput({"loopMIDI Port", "LoopMIDI Port 2"}, "Out") == -1);
        CHECK(pickDefaultInput({}, "loopMIDI Port") == -1);
        testLeiaPorts();
        CHECK(basePortName("12- Name") == "Name" && basePortName("Name") == "Name" && basePortName("3-x") == "3-x");
    }

    // ---- the settings file of the earlier version is read when leia.ini is missing ----
    {
        std::error_code ec;
        const std::filesystem::path top = std::filesystem::temp_directory_path(ec) / "leia-router-test-ini";
        std::filesystem::remove_all(top, ec);
        std::filesystem::create_directories(top, ec);
        const std::string np = (top / "leia.ini").string(), op = (top / "mpk225-chords-app.ini").string();
        std::string text;
        bool fromOld = true;
        CHECK(!readSettingsWithFallback(np, op, text, fromOld) && !fromOld);  // neither file
        CHECK(writeFile(op, "tonic=D\n"));
        CHECK(readSettingsWithFallback(np, op, text, fromOld) && fromOld && text == "tonic=D\n");
        CHECK(!readSettingsWithFallback(np, "", text, fromOld) && !fromOld);  // no old path given
        CHECK(writeFile(np, "tonic=E\n"));
        CHECK(readSettingsWithFallback(np, op, text, fromOld) && !fromOld && text == "tonic=E\n");
        std::filesystem::remove_all(top, ec);
    }

    // ---- choosing a chord from a key's list ----
    {
        ChordRouter r = appRouter();
        SmartChordMap::Selection sel;
        CHECK(r.map.select(2, sel));
        const size_t n = r.map.listSize();
        CHECK(n > 4);
        CHECK(chooseCandidate(r, 2, 3));
        CHECK(r.map.select(2, sel) && sel.index == 3 && sel.custom);
        CHECK(!chooseCandidate(r, 2, n));
        CHECK(!chooseCandidate(r, 12, 0));
        r.map.resetKey(2);
        CHECK(r.map.select(2, sel) && !sel.custom);
    }

    // ---- function labels ----
    {
        SmartChordSettings c;  // C major
        auto num = [&](const ChordCandidate& x) { return describeFunction(c, x).numeral; };
        auto why = [&](const ChordCandidate& x) { return describeFunction(c, x).purpose; };
        CHECK(num(cand(0, 0, ChordType::Major)) == "I");
        CHECK(why(cand(0, 0, ChordType::Major)) == "tonic");
        CHECK(num(cand(7, 7, ChordType::Dominant7)) == "V7");
        CHECK(why(cand(7, 7, ChordType::Dominant7)) == "dominant");
        CHECK(num(cand(2, 2, ChordType::Minor7)) == "ii7");
        CHECK(why(cand(2, 2, ChordType::Minor7)) == "supertonic (predominant)");
        CHECK(why(cand(5, 5, ChordType::Major7)) == "subdominant");
        CHECK(why(cand(9, 9, ChordType::Minor)) == "relative minor (tonic substitute)");
        CHECK(why(cand(11, 11, ChordType::HalfDiminished7)) == "leading-tone chord");
        CHECK(num(cand(5, 5, ChordType::Major7)) == "IVmaj7");
        CHECK(num(cand(11, 11, ChordType::HalfDiminished7)) == "vii\xC3\xB8" "7");
        CHECK(num(cand(9, 9, ChordType::Minor)) == "vi");
        CHECK(num(cand(0, 0, ChordType::MinorMajor7)) == "i(maj7)");
        CHECK(num(cand(0, 4, ChordType::Major, CandidateKind::Slash)) == "I, 3rd in bass");
        CHECK(num(cand(7, 2, ChordType::Major, CandidateKind::Slash)) == "V, 5th in bass");
        CHECK(num(cand(7, 5, ChordType::Dominant7, CandidateKind::Slash)) == "V7, 7th in bass");
        CHECK(num(cand(5, 2, ChordType::Major, CandidateKind::Slash)) == "IV, bass D");
        CHECK(describeFunction(c, cand(5, 2, ChordType::Major, CandidateKind::Slash)).group == "Bass");
        const ChordCandidate sec = cand(4, 4, ChordType::Dominant7, CandidateKind::Spice, SpiceTag::Secondary);
        CHECK(num(sec) == "V7/vi");
        CHECK(why(sec) == "secondary dominant (V of vi)");
        CHECK(describeFunction(c, sec).group == "Outside");
        CHECK(why(cand(1, 1, ChordType::Dominant7, CandidateKind::Spice, SpiceTag::TritoneSub)) == "tritone substitute (into I)");
        CHECK(why(cand(1, 1, ChordType::Diminished7, CandidateKind::Spice, SpiceTag::Passing)) == "passing diminished (into ii)");
        CHECK(num(cand(2, 2, ChordType::Dominant7, CandidateKind::Spice, SpiceTag::Secondary)) == "V7/V");
        CHECK(num(cand(9, 1, ChordType::Dominant7, CandidateKind::Spice, SpiceTag::Secondary)) == "V7/ii, 3rd in bass");
        CHECK(num(cand(1, 1, ChordType::Dominant7, CandidateKind::Spice, SpiceTag::TritoneSub)) == "subV7/I");
        CHECK(num(cand(1, 1, ChordType::Diminished7, CandidateKind::Spice, SpiceTag::Passing)) == "\xC2\xB0" "7 to ii");
        CHECK(num(cand(1, 1, ChordType::Major, CandidateKind::Spice, SpiceTag::Neapolitan)) == "bII");
        CHECK(why(cand(1, 1, ChordType::Major, CandidateKind::Spice, SpiceTag::Neapolitan)) == "Neapolitan");
        CHECK(num(cand(10, 10, ChordType::Major, CandidateKind::Spice, SpiceTag::Borrowed)) == "bVII");
        CHECK(why(cand(10, 10, ChordType::Major, CandidateKind::Spice, SpiceTag::Borrowed)) == "borrowed chord (from the parallel key)");

        // Q208: the major chord on the raised 4th is "#IV (raised fourth)" and listed under Chromatic, from
        // whichever list it comes; the minor or diminished chord there keeps its own group. The group is
        // shown as "Outside" (scale audit 04: "Chromatic" is the SCALE only).
        CHECK(num(cand(6, 6, ChordType::Major)) == "#IV");
        CHECK(why(cand(6, 6, ChordType::Major)) == "#IV (raised fourth)");
        CHECK(describeFunction(c, cand(6, 6, ChordType::Major)).group == "Outside");
        CHECK(describeFunction(c, cand(6, 10, ChordType::Major, CandidateKind::Slash)).group == "Outside");
        CHECK(why(cand(6, 6, ChordType::Major7, CandidateKind::Spice)) == "#IV (raised fourth)");
        CHECK(describeFunction(c, cand(6, 6, ChordType::Major, CandidateKind::Other)).group == "Other");
        CHECK(listedKind(c, cand(6, 6, ChordType::Major)) == CandidateKind::Spice);
        CHECK(listedKind(c, cand(6, 6, ChordType::HalfDiminished7)) == CandidateKind::Root);
        CHECK(why(cand(6, 6, ChordType::HalfDiminished7)) == "raised fourth, leads to V");
        CHECK(describeFunction(c, cand(6, 6, ChordType::HalfDiminished7)).group == "Main");
        {
            SmartChordSettings ly;  // C Lydian: its own chord on #4 is diminished and stays under Main
            ly.scale = ScaleMode::Lydian;
            CHECK(describeFunction(ly, cand(6, 6, ChordType::Diminished)).group == "Main");
            CHECK(describeFunction(ly, cand(6, 6, ChordType::Major)).group == "Outside");
        }
        {
            // Scale audit 06, 07: C Locrian's own major chord on the flat 5th (Gb Bb Db) is bV, under Main.
            SmartChordSettings lo;
            lo.scale = ScaleMode::Locrian;
            const ChordCandidate gb = cand(6, 6, ChordType::Major);
            CHECK(describeFunction(lo, gb).numeral == "bV");
            CHECK(describeFunction(lo, gb).purpose == "flat fifth (the scale's own 5th step)");
            CHECK(describeFunction(lo, gb).group == "Main");
            CHECK(listedKind(lo, gb) == CandidateKind::Root);
            CHECK(describeFunction(lo, cand(6, 6, ChordType::Major7)).numeral == "bVmaj7");
        }
        {
            // Scale audit 04: SCALE Chromatic has no steps, so no chord is "mediant" or "leading-tone chord".
            SmartChordSettings ch;
            ch.scale = ScaleMode::Chromatic;
            CHECK(describeFunction(ch, cand(0, 0, ChordType::Major)).purpose == "tonic");
            CHECK(describeFunction(ch, cand(11, 11, ChordType::Major)).purpose == "no key function (SCALE Chromatic)");
            CHECK(describeFunction(ch, cand(4, 4, ChordType::Major)).purpose == "no key function (SCALE Chromatic)");
            CHECK(describeFunction(ch, cand(4, 4, ChordType::Major)).numeral == "III");
        }

        SmartChordSettings a;  // A natural minor
        a.tonic = 9;
        a.scale = ScaleMode::NaturalMinor;
        CHECK(describeFunction(a, cand(9, 9, ChordType::Minor)).numeral == "i");
        CHECK(describeFunction(a, cand(0, 0, ChordType::Major)).numeral == "bIII");
        CHECK(describeFunction(a, cand(5, 5, ChordType::Major7)).numeral == "bVImaj7");
        CHECK(describeFunction(a, cand(4, 4, ChordType::Dominant7)).numeral == "V7");
        CHECK(describeFunction(a, cand(11, 11, ChordType::Diminished)).numeral == "ii\xC2\xB0");
        // Scale audit 06: the key's own V7 is not a secondary dominant. E7 in A natural minor reads V7, and
        // "borrowed" because its G# is not in the scale.
        const ChordCandidate e7 = cand(4, 4, ChordType::Dominant7, CandidateKind::Spice, SpiceTag::Secondary);
        CHECK(describeFunction(a, e7).numeral == "V7");
        CHECK(describeFunction(a, e7).purpose == "dominant, borrowed");
        const ChordCandidate e7lead = cand(4, 4, ChordType::Dominant7, CandidateKind::Lead, SpiceTag::Secondary);
        CHECK(describeFunction(a, e7lead).numeral == "V7");
        CHECK(describeFunction(a, e7lead).purpose == "dominant, borrowed (into Am)");
        // G7 in C major as a lead chord into C: in the scale, so plain "dominant".
        CHECK(describeFunction(c, cand(7, 7, ChordType::Dominant7, CandidateKind::Lead, SpiceTag::Secondary)).purpose
              == "dominant (into C)");
        CHECK(describeFunction(c, cand(7, 7, ChordType::Dominant7, CandidateKind::Lead, SpiceTag::Secondary)).numeral
              == "V7");

        // Every candidate of every list gets a numeral and a purpose.
        ChordCandidate list[SmartChordMap::kMaxCandidates];
        unsigned labelled = 0;
        for (uint8_t tonic = 0; tonic < 12; tonic += 5)
            for (unsigned sc = 0; sc < static_cast<unsigned>(ScaleMode::Count); ++sc)
                for (unsigned col = 0; col < static_cast<unsigned>(ChordColour::Count); ++col)
                    for (unsigned rg = 0; rg < static_cast<unsigned>(ChordRange::Count); ++rg) {
                        SmartChordSettings s;
                        s.tonic = tonic;
                        s.scale = static_cast<ScaleMode>(sc);
                        s.colour = static_cast<ChordColour>(col);
                        s.range = static_cast<ChordRange>(rg);
                        for (uint8_t key = 0; key < 12; ++key) {
                            const size_t n = SmartChordMap::build(s, key, list, SmartChordMap::kMaxCandidates);
                            for (size_t i = 0; i < n; ++i) {
                                const ChordFunctionText f = describeFunction(s, list[i]);
                                CHECK(!f.numeral.empty() && !f.purpose.empty() && !f.group.empty());
                                ++labelled;
                            }
                        }
                    }
        CHECK(labelled > 1000);
    }

    // ---- Voicing: CLOSE by default; an old settings file keeps its own voicing ----
    {
        ChordRouter r = appRouter();
        CHECK(r.style == VoicingStyle::Close);
        CHECK(loadIni("mode=smart\ntonic=C\n", r) == 0 && r.style == VoicingStyle::Close);
        ChordRouter o = appRouter();
        CHECK(loadIni("mode=smart\nvoicing=smooth\n", o) == 0 && o.style == VoicingStyle::Smooth);
        CHECK(saveIni(appRouter()).find("voicing=close\n") != std::string::npos);
    }

    // ---- Trail: the last 64 chords, newest first; the same chord twice in a row is one entry ----
    {
        ChordTrail t;
        TrailEntry e;
        e.count = 1;
        for (int i = 0; i < 70; ++i) {
            e.key = static_cast<uint8_t>(i);
            e.notes[0] = static_cast<uint8_t>(i);
            CHECK(t.push(e));
        }
        CHECK(ChordTrail::kCapacity == 64 && t.size == 64);
        CHECK(t.newest(0).key == 69 && t.newest(1).key == 68 && t.newest(63).key == 6);
        CHECK(!t.push(e) && t.size == 64);  // same key, same notes
        e.notes[0] = 1;
        CHECK(t.push(e) && t.newest(0).notes[0] == 1 && t.newest(1).key == 69);  // same key, other notes
        TrailEntry none;
        CHECK(!t.push(none));
        t.clear();
        CHECK(t.empty() && t.size == 0);

        ChordRouter r = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\n", r) == 0);
        Sink s;
        r.consume(pack(0x90, 60, 100), 0, s);
        r.consume(pack(0x80, 60, 0), 0, s);
        CHECK(r.trail.size == 1 && r.trail.newest(0).key == 60 && r.trail.newest(0).mode == TrailMode::Smart);
        CHECK(r.trail.newest(0).count == r.sentCount && !r.trail.newest(0).name.empty());
        for (uint8_t i = 0; i < r.sentCount; ++i) CHECK(r.trail.newest(0).notes[i] == r.sentNotes[i]);
        r.consume(pack(0x90, 60, 100), 0, s);
        r.consume(pack(0x80, 60, 0), 0, s);
        CHECK(r.trail.size == 1);
        r.consume(pack(0x90, 62, 100), 0, s);
        r.consume(pack(0x80, 62, 0), 0, s);
        CHECK(r.trail.size == 2 && r.trail.newest(0).key == 62 && r.trail.newest(1).key == 60);
        CHECK(countStatus(s.shortMsgs, 0x90) == countStatus(s.shortMsgs, 0x80));
    }

    // ---- CHORD SELECT on a relative (endless) encoder; the last value is kept, in OFF too ----
    for (int kind : {1, 2}) {
        ChordRouter r = appRouter();
        CHECK(loadIni("mode=free\ntonic=C\nscale=major\n", r) == 0);
        r.controls.knobs[0] = 16;
        r.shape = 1;
        Sink s;
        auto cc = [&](int v) { r.consume(pack(0xB0, 16, static_cast<uint8_t>(v)), 0, s); };
        const int up = kind == 1 ? 1 : 65, down = kind == 1 ? 127 : 63;
        cc(up);
        cc(up);  // the same value twice in a row: relative
        CHECK(r.knobRel[0] == kind && r.shape == 1);
        for (int i = 0; i < 4; ++i) cc(up);
        CHECK(r.shape == 3);
        for (int i = 0; i < 4; ++i) cc(down);
        CHECK(r.shape == 1 && r.learnedSeen[0] == down);
        if (kind == 1) {  // a faster turn sends larger values (3 = three clicks clockwise)
            cc(3);
            cc(3);
            CHECK(r.shape == 4);
        }
        CHECK(s.shortMsgs.empty());
        r.bypass = true;  // OFF: the control passes through, and the window still sees it
        cc(100);
        CHECK(r.learnedSeen[0] == 100 && s.shortMsgs.size() == 1 && r.shape == (kind == 1 ? 4u : 1u));
    }
    {   // An absolute knob is never taken as relative, and keeps its travel steps.
        ChordRouter r = appRouter();
        CHECK(loadIni("mode=free\ntonic=C\nscale=major\n", r) == 0);
        r.controls.knobs[0] = 16;
        r.shape = 0;
        Sink s;
        for (int v = 10; v <= 42; v += 2) r.consume(pack(0xB0, 16, static_cast<uint8_t>(v)), 0, s);
        CHECK(r.knobRel[0] == 0 && r.shape == 4 && r.learnedSeen[0] == 42);
    }

    // ---- Pins: a pinned key keeps its exact notes through voicing, key, BASS and CHORD SELECT ----
    for (const char* modeLine : {"mode=smart\n", "mode=free\n"}) {
        ChordRouter r = appRouter();
        CHECK(loadIni(std::string(modeLine) + "tonic=C\nscale=major\nbass=off\n", r) == 0);
        r.controls.knobs[0] = 16;  // CHORD SELECT on CC 16, channel 1
        std::vector<uint8_t> got;
        auto play = [&](uint8_t key) {
            Sink s;
            r.consume(pack(0x90, key, 100), 0, s);
            r.consume(pack(0x80, key, 0), 0, s);
            got.assign(r.sentNotes, r.sentNotes + r.sentCount);
            CHECK(countStatus(s.shortMsgs, 0x90) == countStatus(s.shortMsgs, 0x80));
        };
        play(60);
        const std::vector<uint8_t> kept = got;
        CHECK(!kept.empty() && !r.pins.pinned(60));
        r.pinNewest();  // PIN LAST
        CHECK(r.pins.pinned(60) && r.pins.holds(60, kept.data(), static_cast<uint8_t>(kept.size())));
        CHECK(r.pins.countPinned() == 1 && !r.pinLabel(60).empty());
        r.style = VoicingStyle::Wide;
        play(60);
        CHECK(got == kept);
        CHECK(loadIni("tonic=D\nscale=minor\nfamily=minor\nshape=2\n", r) == 0);
        play(60);
        CHECK(got == kept);
        r.bassNote = true;
        play(60);
        CHECK(got == kept);
        Sink k;  // CHORD SELECT moves with C4 the last key: it is pinned, so nothing changes
        for (int v : {20, 40, 60, 80, 100, 127}) r.consume(pack(0xB0, 16, static_cast<uint8_t>(v)), 0, k);
        play(60);
        CHECK(got == kept);
        r.chordStep(1);
        play(60);
        CHECK(got == kept);
        // The pinned chord is the same as the newest Trail entry, so it is not added again.
        CHECK(r.trail.newest(0).key == 60 && r.trail.size == 1);
        r.pins.unpin(60);
        play(62);
        r.pins.set(62, kept.data(), static_cast<uint8_t>(kept.size()), "");
        play(62);
        CHECK(r.trail.newest(0).mode == TrailMode::Pinned && r.trail.newest(0).key == 62 && got == kept);
        // Another key still follows the settings.
        play(64);
        CHECK(!r.pins.pinned(64) && r.trail.newest(0).key == 64);
    }

    // ---- Unpin and one level of undo ----
    {
        ChordRouter r = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\n", r) == 0);
        Sink s;
        r.consume(pack(0x90, 60, 100), 0, s);
        r.consume(pack(0x80, 60, 0), 0, s);
        const TrailEntry e = r.trail.newest(0);
        CHECK(!r.pins.canUndo[60]);
        CHECK(r.pinTrail(0) && r.pins.holds(60, e.notes, e.count) && r.pins.canUndo[60]);
        r.pinNewest();  // PIN LAST on an already-kept chord changes nothing
        CHECK(r.pins.holds(60, e.notes, e.count) && r.pins.canUndo[60]);
        CHECK(r.pinTrail(0) && !r.pins.pinned(60));  // a click on a pinned cell unpins
        r.undoNewest();                               // UNDO PIN: pinned again
        CHECK(r.pins.holds(60, e.notes, e.count) && !r.pins.canUndo[60]);
        CHECK(!r.pins.undo(60) && r.pins.pinned(60));  // one level only
        CHECK(!r.pinTrail(1) && !r.pinTrail(-1));      // no such cell
        r.pins.unpin(60);
        r.undoNewest();
        CHECK(r.pins.pinned(60));
        r.pins.set(61, e.notes, e.count, "x");
        CHECK(r.pins.countPinned() == 2);
        r.clearPins();
        CHECK(r.pins.countPinned() == 0 && !r.pins.canUndo[60] && !r.pins.canUndo[61]);
        ChordRouter empty = appRouter();
        empty.pinNewest();
        empty.undoNewest();
        CHECK(empty.pins.countPinned() == 0 && !empty.pinTrail(0));
    }

    // ---- Settings file: pins and the learned controls round trip; bad lines are ignored ----
    {
        ChordRouter r = appRouter();
        const uint8_t a[3] = {57, 60, 64}, b[4] = {48, 55, 64, 71};
        CHECK(r.pins.set(60, a, 3, "Am"));
        CHECK(r.pins.set(48, b, 4, ""));
        r.actions.keep.cc.cc = 64;
        r.actions.undo.cc.cc = 65;
        r.actions.undo.cc.channel = 1;
        const std::string text = saveIni(r);
        CHECK(text.find("pin=60:57,60,64\n") != std::string::npos && text.find("pinname=60:Am\n") != std::string::npos);
        CHECK(text.find("pin=48:48,55,64,71\n") != std::string::npos && text.find("pinname=48:") == std::string::npos);
        CHECK(text.find("keepcc=64,1\n") != std::string::npos && text.find("undocc=65,2\n") != std::string::npos);
        ChordRouter c = appRouter();
        CHECK(loadIni(text, c) == 0);
        CHECK(c.pins.holds(60, a, 3) && c.pins.holds(48, b, 4) && c.pins.countPinned() == 2);
        CHECK(c.pinLabel(60) == "Am" && !c.pins.canUndo[60]);
        CHECK(c.actions.keep.cc.is(0, 64) && c.actions.undo.cc.is(1, 65));
        CHECK(saveIni(c) == text);
        ChordRouter d = appRouter();
        CHECK(loadIni("pinname=62:Lonely\npin=200:1\npin=60:\npin=61:1,x\npin=63:-1\n"
                      "keepcc=130,1\nkeepcc=5,17\nundocc=lots\n",
                      d) == 7);
        CHECK(d.pins.countPinned() == 0 && d.pins.pin[62].name.empty());
        CHECK(!d.actions.keep.cc.valid() && !d.actions.undo.cc.valid());
        ChordRouter n = appRouter();  // a name may come before its pin
        CHECK(loadIni("pinname=60:My Chord\npin=60:60,64,67\nkeepcc=none\n", n) == 0);
        CHECK(n.pinLabel(60) == "My Chord" && !n.actions.keep.cc.valid());
        CHECK(saveIni(appRouter()).find("pin=") == std::string::npos);  // nothing pinned, no pin lines
    }

    // Context assignment is exact and silent, including edits while the trigger is held.
    {
        ChordRouter r=appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\n",r)==0);
        Sink s;
        const uint8_t a[]={55,58,62,65}, b[]={60,64,67}, six[]={48,52,55,59,62,65};
        CHECK(r.assignExact(61,a,4,"Gm7")&&s.shortMsgs.empty());
        CHECK(!r.assignExact(61,six,6,"Six")&&r.pins.holds(61,a,4));
        r.consume(pack(0x90,61,100),0,s);
        CHECK(r.sentCount==4&&std::equal(a,a+4,r.sentNotes));
        const size_t sounding=s.shortMsgs.size();
        CHECK(r.assignExact(61,b,3,"C")&&s.shortMsgs.size()==sounding);
        r.consume(pack(0x80,61,0),0,s);
        CHECK(countStatus(s.shortMsgs,0x90)==countStatus(s.shortMsgs,0x80));
        r.consume(pack(0x90,61,100),0,s);
        CHECK(r.sentCount==3&&std::equal(b,b+3,r.sentNotes));
        r.consume(pack(0x80,61,0),0,s);
        CHECK(r.pins.undo(61)&&r.pins.holds(61,a,4));
    }
    // ---- Learned PIN LAST and UNDO PIN: used, never passed on, except in OFF ----
    {
        ChordRouter r = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\n", r) == 0);
        r.actions.keep.cc.cc = 20;
        r.actions.undo.cc.cc = 21;
        Sink s;
        r.consume(pack(0x90, 62, 100), 0, s);
        r.consume(pack(0x80, 62, 0), 0, s);
        Sink k;
        r.consume(pack(0xB0, 20, 127), 0, k);
        CHECK(k.shortMsgs.empty() && r.pins.pinned(62));
        r.consume(pack(0xB0, 20, 100), 0, k);  // still down: no second press
        r.consume(pack(0xB0, 20, 0), 0, k);
        CHECK(k.shortMsgs.empty() && r.pins.pinned(62) && r.pins.canUndo[62]);
        r.consume(pack(0xB0, 21, 127), 0, k);
        r.consume(pack(0xB0, 21, 0), 0, k);
        CHECK(k.shortMsgs.empty() && !r.pins.pinned(62));
        CHECK(passesUnchanged(r, pack(0xB1, 20, 127)));  // the same CC on another channel is not it
        r.setBypass(true, s);
        CHECK(passesUnchanged(r, pack(0xB0, 20, 127)) && passesUnchanged(r, pack(0xB0, 21, 127)));
        CHECK(!r.pins.pinned(62));
    }

    // ---- Buttons learned from a key or pad; the saved-list buttons are counted for the app ----
    // (a lambda, so its routers live in their own stack frame, not main's)
    [] {
        ChordRouter r = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\n", r) == 0);
        r.actions.keep.cc = LearnedCc{36, 9, true};  // a pad on channel 10
        r.actions.store.cc = LearnedCc{20, 0, false};
        r.actions.next.cc = LearnedCc{48, 0, true};
        Sink s;
        r.consume(pack(0x90, 62, 100), 0, s);
        r.consume(pack(0x80, 62, 0), 0, s);
        Sink k;
        r.consume(pack(0x99, 36, 100), 0, k);
        r.consume(pack(0x89, 36, 0), 0, k);
        CHECK(k.shortMsgs.empty() && r.pins.pinned(62));
        r.consume(pack(0x99, 36, 90), 0, k);
        r.consume(pack(0x99, 36, 0), 0, k);  // note on at velocity 0 is the release
        CHECK(k.shortMsgs.empty() && r.takeListPresses(LearnTarget::Store) == 0);
        r.consume(pack(0xB0, 20, 127), 0, k);
        r.consume(pack(0xB0, 20, 0), 0, k);
        r.consume(pack(0xB0, 20, 127), 0, k);
        r.consume(pack(0x90, 48, 100), 0, k);
        CHECK(k.shortMsgs.empty() && r.actions.next.down);
        CHECK(r.takeListPresses(LearnTarget::Store) == 2 && r.takeListPresses(LearnTarget::Store) == 0);
        CHECK(r.takeListPresses(LearnTarget::Next) == 1 && r.takeListPresses(LearnTarget::Previous) == 0);
        r.consume(pack(0x80, 48, 0), 0, k);
        CHECK(k.shortMsgs.empty() && !r.actions.next.down);
        // A PC key or the play pad on note 48 plays it; only the keyboard input's notes are buttons.
        Sink p;
        r.consume(pack(0x90, 48, 100), 0, p, KeySource::Pc);
        r.consume(pack(0x80, 48, 0), 0, p, KeySource::Pc);
        CHECK(!p.shortMsgs.empty() && r.takeListPresses(LearnTarget::Next) == 0);
        // Settings file: n<note>,<channel> for a key or pad, an older file with only keepcc= still loads.
        const std::string text = saveIni(r);
        CHECK(text.find("keepcc=n36,10\n") != std::string::npos && text.find("storecc=20,1\n") != std::string::npos &&
              text.find("nextcc=n48,1\n") != std::string::npos && text.find("prevcc=") == std::string::npos);
        ChordRouter c = appRouter();
        CHECK(loadIni(text, c) == 0);
        CHECK(c.actions.keep.cc.isNote(9, 36) && c.actions.store.cc.is(0, 20) && c.actions.next.cc.isNote(0, 48));
        CHECK(saveIni(c) == text);
        ChordRouter o = appRouter();
        CHECK(loadIni("keepcc=64,1\n", o) == 0);
        CHECK(o.actions.keep.cc.is(0, 64) && !o.actions.store.cc.valid() && !o.actions.pageLeft.cc.valid());
        ChordRouter bad = appRouter();
        CHECK(loadIni("nextcc=n128,1\nprevcc=n,1\npageleftcc=nx5,1\n", bad) == 3);
        CHECK(!bad.actions.next.cc.valid() && !bad.actions.prev.cc.valid() && !bad.actions.pageLeft.cc.valid());
    }();

    // ---- CHORD SELECT from a switch pedal: one step per press; a knob value switches to travel ----
    {
        ChordRouter r = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\n", r) == 0);
        r.controls.knobs[0] = 64;
        Sink s;
        r.consume(pack(0x90, 62, 100), 0, s);
        r.consume(pack(0x80, 62, 0), 0, s);
        ChordRouter one = r;  // the same, stepped once by hand
        one.chordStep(1);
        ChordRouter two = one;
        two.chordStep(1);
        auto chordOf = [](ChordRouter& x) {
            Sink t;
            x.consume(pack(0x90, 62, 100), 0, t);
            x.consume(pack(0x80, 62, 0), 0, t);
            return std::vector<uint8_t>(x.sentNotes, x.sentNotes + x.sentCount);
        };
        Sink k;
        r.consume(pack(0xB0, 64, 127), 0, k);
        r.consume(pack(0xB0, 64, 0), 0, k);
        CHECK(k.shortMsgs.empty() && r.selectPedal.onlyEnds);
        CHECK(chordOf(r) == chordOf(one));
        r.consume(pack(0xB0, 64, 127), 0, k);
        r.consume(pack(0xB0, 64, 0), 0, k);
        CHECK(chordOf(r) == chordOf(two));
        r.consume(pack(0xB0, 64, 50), 0, k);  // a value between the ends: it is a knob after all
        CHECK(!r.selectPedal.onlyEnds);
        SwitchPedal ped;
        int step = 9;
        CHECK(ped.feed(0, step) && step == 0 && ped.feed(127, step) && step == 1 && ped.feed(127, step) && step == 0);
        CHECK(ped.feed(0, step) && step == 0 && !ped.feed(64, step) && !ped.feed(127, step));
        ped.reset();
        CHECK(ped.feed(127, step) && step == 1);
        MomentaryCc m;
        CHECK(m.press(127) && !m.press(100) && !m.press(64) && !m.press(63) && m.press(64));
    }

}

// STRUM release 1 (D:\000 software projects\MPK225 OpenKlave\.goal\strum-plan.md, "Release 1 router tests").
// Pinned keys play exactly their stored notes, so each strum's notes are known. Channel 1 throughout.
static unsigned countMsg(const std::vector<uint32_t>& m, uint8_t status, uint8_t note) {
    unsigned n = 0;
    for (uint32_t x : m) if ((x & 0xFFu) == status && ((x >> 8) & 0x7Fu) == note) ++n;
    return n;
}
static void pinNotes(ChordRouter& r, uint8_t key, std::initializer_list<uint8_t> notes) {
    std::vector<uint8_t> v(notes);
    (void)r.pins.set(key, v.data(), static_cast<uint8_t>(v.size()), "");
}
static bool nothingSounds(const ChordRouter& r) {
    for (bool b : r.sounding) if (b) return false;
    return !r.needsTick();
}

TEST_NOINLINE static void testStrumR1() {
    {   // The line-456 bug: A plays C E G with G waiting; B's chord has G; A is released before G plays.
        // G plays at B's time, not A's, and gets exactly one note-off, when B is released.
        auto rp = newRouter();
        ChordRouter& r = *rp;
        r.strum = true;
        pinNotes(r, 60, {60, 64, 67});
        pinNotes(r, 62, {62, 67, 71});
        Sink s;
        r.consume(pack(0x90, 60, 127), 1000, s);  // VELOCITY at 127: 5 ms apart
        CHECK(s.shortMsgs.size() == 1 && s.shortMsgs[0] == pack(0x90, 60, 127));
        r.tick(1005, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 64) == 1 && countMsg(s.shortMsgs, 0x90, 67) == 0);
        r.consume(pack(0x90, 62, 127), 1007, s);  // B: 62 now, 67 at 1012, 71 at 1017
        r.consume(pack(0x80, 60, 0), 1008, s);    // A up before its G
        CHECK(countMsg(s.shortMsgs, 0x90, 67) == 0);
        CHECK(countMsg(s.shortMsgs, 0x80, 60) == 1 && countMsg(s.shortMsgs, 0x80, 64) == 1);
        r.tick(1011, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 67) == 0);
        r.tick(1012, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 67) == 1);
        r.tick(1017, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 71) == 1 && !r.needsTick());
        r.tick(9000, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 67) == 1 && countMsg(s.shortMsgs, 0x80, 67) == 0);
        r.consume(pack(0x80, 62, 0), 9000, s);
        CHECK(countMsg(s.shortMsgs, 0x80, 67) == 1 && countMsg(s.shortMsgs, 0x80, 62) == 1 &&
              countMsg(s.shortMsgs, 0x80, 71) == 1);
        CHECK(nothingSounds(r));
    }
    {   // A new chord drops the old chord's waiting notes; the old chord's played notes ring until its
        // key is released.
        auto rp = newRouter();
        ChordRouter& r = *rp;
        r.strum = true;
        pinNotes(r, 60, {60, 64, 67});
        pinNotes(r, 70, {70, 74});
        Sink s;
        r.consume(pack(0x90, 60, 1), 1000, s);  // VELOCITY at 1: 24 ms apart
        r.consume(pack(0x90, 70, 127), 1010, s);
        r.tick(9000, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 64) == 0 && countMsg(s.shortMsgs, 0x90, 67) == 0);
        CHECK(countMsg(s.shortMsgs, 0x90, 70) == 1 && countMsg(s.shortMsgs, 0x90, 74) == 1);
        CHECK(r.sounding[60] && countMsg(s.shortMsgs, 0x80, 60) == 0);
        r.consume(pack(0x80, 60, 0), 9100, s);
        CHECK(countMsg(s.shortMsgs, 0x80, 60) == 1 && countMsg(s.shortMsgs, 0x80, 64) == 0 &&
              countMsg(s.shortMsgs, 0x80, 67) == 0);
        r.consume(pack(0x80, 70, 0), 9200, s);
        CHECK(nothingSounds(r));
    }
    {   // The trap: notes dropped from the old chord but still held by the engine sound in the new chord.
        auto rp = newRouter();
        ChordRouter& r = *rp;
        r.strum = true;
        pinNotes(r, 60, {60, 64, 67});
        pinNotes(r, 61, {64, 67, 72});
        Sink s;
        r.consume(pack(0x90, 60, 127), 1000, s);
        r.consume(pack(0x90, 61, 127), 1002, s);  // 64 now, 67 at 1007, 72 at 1012
        CHECK(countMsg(s.shortMsgs, 0x90, 64) == 1);
        r.tick(1006, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 67) == 0);
        r.tick(1012, s);
        static const uint8_t all[] = {60, 64, 67, 72};
        for (uint8_t n : all) CHECK(countMsg(s.shortMsgs, 0x90, n) == 1);
        r.consume(pack(0x80, 60, 0), 2000, s);  // 64 and 67 stay: the other key still uses them
        CHECK(countMsg(s.shortMsgs, 0x80, 60) == 1 && countMsg(s.shortMsgs, 0x80, 64) == 0);
        r.consume(pack(0x80, 61, 0), 2001, s);
        for (uint8_t n : all) CHECK(countMsg(s.shortMsgs, 0x80, n) == 1);
        CHECK(nothingSounds(r));
    }
    {   // A key released mid-strum: its waiting notes never sound, and nothing gets a stray note-off.
        auto rp = newRouter();
        ChordRouter& r = *rp;
        r.strum = true;
        pinNotes(r, 60, {60, 64, 67});
        Sink s;
        r.consume(pack(0x90, 60, 127), 1000, s);
        CHECK(r.needsTick());
        r.consume(pack(0x80, 60, 0), 1003, s);
        CHECK(!r.needsTick());
        r.tick(9000, s);
        CHECK(s.shortMsgs.size() == 2 && s.shortMsgs[1] == pack(0x80, 60, 0));
        CHECK(nothingSounds(r));
    }
    {   // The same for a latched chord ended by the next chord, and for a source going away.
        auto rp = newRouter();
        ChordRouter& r = *rp;
        r.strum = true;
        r.latch = true;
        pinNotes(r, 60, {60, 64, 67});
        pinNotes(r, 70, {70, 74});
        Sink s;
        r.consume(pack(0x90, 60, 127), 1000, s);
        r.consume(pack(0x80, 60, 0), 1001, s);  // latched: keeps strumming
        r.tick(1005, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 64) == 1 && r.needsTick());
        r.consume(pack(0x90, 70, 127), 1006, s);  // ends the latched chord: 67 never sounds
        r.tick(9000, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 67) == 0 && countMsg(s.shortMsgs, 0x80, 60) == 1 &&
              countMsg(s.shortMsgs, 0x80, 64) == 1);
        r.consume(pack(0x90, 60, 127), 9001, s, KeySource::Pc);
        r.releaseSource(KeySource::Pc, 9002, s);
        r.releaseSource(KeySource::Midi, 9003, s);
        r.tick(20000, s);
        CHECK(countMsg(s.shortMsgs, 0x90, 64) == 1 && countMsg(s.shortMsgs, 0x90, 67) == 0);
        CHECK(nothingSounds(r));
    }
    testStrumR1Settings();
    testStrumR2();
}

// The notes switched on, in the order they went out.
static std::vector<uint8_t> onsInOrder(const std::vector<uint32_t>& m) {
    std::vector<uint8_t> v;
    for (uint32_t x : m)
        if ((x & 0xF0u) == 0x90u && ((x >> 16) & 0x7Fu) != 0) v.push_back(static_cast<uint8_t>((x >> 8) & 0x7Fu));
    return v;
}
// One chord: key down at t, every note played, key up at t + 50.
static std::vector<uint8_t> strumOnce(ChordRouter& r, uint8_t key, uint64_t t) {
    Sink s;
    r.consume(pack(0x90, key, 100), t, s);
    r.tick(t + 49, s);
    r.consume(pack(0x80, key, 0), t + 50, s);
    return onsInOrder(s.shortMsgs);
}

// DIRECTION, ALTERNATE and its resets, NOTE LENGTH, setStrum, a passed-through ALL NOTES OFF, RATE.
TEST_NOINLINE static void testStrumR1Settings() {
    const std::vector<uint8_t> up{60, 64, 67}, down{67, 64, 60};
    auto fresh = [](StrumDirection d) {
        auto rp = newRouter();
        rp->strum = true;
        rp->strumMs = 10;
        rp->strumDir = d;
        pinNotes(*rp, 60, {60, 64, 67});
        pinNotes(*rp, 61, {61, 65, 68});
        return rp;
    };
    {   // UP and DOWN; RATE in exact ms.
        auto rp = fresh(StrumDirection::Up);
        ChordRouter& r = *rp;
        CHECK(strumOnce(r, 60, 1000) == up);
        r.strumDir = StrumDirection::Down;
        CHECK(strumOnce(r, 60, 2000) == down);
        r.strumMs = 300;
        Sink s;
        r.consume(pack(0x90, 60, 100), 3000, s);
        r.tick(3299, s);
        CHECK(onsInOrder(s.shortMsgs).size() == 1);
        r.tick(3300, s);
        CHECK(onsInOrder(s.shortMsgs).size() == 2);
        r.tick(3599, s);
        CHECK(onsInOrder(s.shortMsgs).size() == 2);
        r.tick(3600, s);
        CHECK(onsInOrder(s.shortMsgs) == down && !r.needsTick());
        r.consume(pack(0x80, 60, 0), 3700, s);
        CHECK(nothingSounds(r));
    }
    {   // VELOCITY: 5 ms hit hard, 14 ms at 64, 25 ms at the softest.
        CHECK(ChordRouter::strumGap(127) == 5 && ChordRouter::strumGap(64) == 14 && ChordRouter::strumGap(0) == 25);
        auto rp = fresh(StrumDirection::Up);
        ChordRouter& r = *rp;
        r.strumMs = kStrumVelocity;
        Sink s;
        r.consume(pack(0x90, 60, 64), 1000, s);
        r.tick(1013, s);
        CHECK(onsInOrder(s.shortMsgs).size() == 1);
        r.tick(1014, s);
        CHECK(onsInOrder(s.shortMsgs).size() == 2);
        r.tick(1028, s);
        CHECK(onsInOrder(s.shortMsgs).size() == 3);
        r.consume(pack(0x80, 60, 0), 1100, s);
        CHECK(nothingSounds(r));
    }
    {   // ALTERNATE over 4 chords, each new chord within 500 ms of the last key-up.
        auto rp = fresh(StrumDirection::Alternate);
        ChordRouter& r = *rp;
        CHECK(strumOnce(r, 60, 1000) == up);
        CHECK(strumOnce(r, 60, 1100) == down);
        CHECK(strumOnce(r, 60, 1200) == up);
        CHECK(strumOnce(r, 60, 1300) == down);
        // 500 ms with no chord key down: UP again (the last key-up was at 1350).
        CHECK(strumOnce(r, 60, 1850) == up);
        CHECK(strumOnce(r, 60, 1950) == down);
        CHECK(nothingSounds(r));
    }
    {   // A chord key still down counts as playing: no reset, however long ago the last key-up was.
        auto rp = fresh(StrumDirection::Alternate);
        ChordRouter& r = *rp;
        Sink s;
        r.consume(pack(0x90, 61, 100), 1000, s);  // UP
        r.tick(1100, s);
        CHECK(strumOnce(r, 60, 5000) == down);
        r.consume(pack(0x80, 61, 0), 5100, s);
        CHECK(nothingSounds(r));
    }
    {   // Both sources count: a PC key held keeps ALTERNATE going; LATCH does not count as a key down.
        auto rp = fresh(StrumDirection::Alternate);
        ChordRouter& r = *rp;
        Sink s;
        r.consume(pack(0x90, 61, 100), 1000, s, KeySource::Pc);  // UP
        r.tick(1100, s);
        CHECK(strumOnce(r, 60, 5000) == down);
        r.consume(pack(0x80, 61, 0), 5100, s, KeySource::Pc);
        r.latch = true;
        CHECK(strumOnce(r, 60, 5200) == up);   // within 500 ms: flips
        r.tick(9000, s);                        // 60 still latched and sounding, no key down
        Sink t;
        r.consume(pack(0x90, 61, 100), 9000, t);  // ends the latched chord; 3.75 s since a key-up: UP
        r.tick(9100, t);
        CHECK(onsInOrder(t.shortMsgs) == (std::vector<uint8_t>{61, 65, 68}));
        r.latch = false;
        r.consume(pack(0x80, 61, 0), 9200, t);
        CHECK(nothingSounds(r));
    }
    {   // Resets to UP: STRUM switched on, PANIC, a passed ALL NOTES OFF on the chord channel.
        auto rp = fresh(StrumDirection::Alternate);
        ChordRouter& r = *rp;
        Sink s;
        CHECK(strumOnce(r, 60, 1000) == up);
        r.setStrum(false, 1060, s);
        r.setStrum(true, 1070, s);
        CHECK(strumOnce(r, 60, 1100) == up);
        r.panic(s);
        CHECK(strumOnce(r, 60, 1200) == up);
        r.consume(pack(0xB0, 123, 0), 1260, s);
        CHECK(strumOnce(r, 60, 1300) == up);
        r.consume(pack(0xB1, 123, 0), 1360, s);  // another channel: no reset
        CHECK(strumOnce(r, 60, 1400) == down);
        CHECK(nothingSounds(r));
    }
    {   // No flip while STRUM is off; CHORD SELECT replaying a held chord keeps its direction.
        auto rp = fresh(StrumDirection::Alternate);
        ChordRouter& r = *rp;
        r.strum = false;
        Sink s;
        for (int i = 0; i < 3; ++i) {
            r.consume(pack(0x90, 60, 100), 1000 + 10 * i, s);
            r.consume(pack(0x80, 60, 0), 1005 + 10 * i, s);
        }
        CHECK(!r.altNextDown);
        r.strum = true;
        CHECK(strumOnce(r, 60, 1100) == up);
        CHECK(!r.lastStrumDown && r.altNextDown);
        CHECK(nothingSounds(r));
    }
    {   // ONE STEP: each note's off goes out just before the next note's on; the last ends at key-up.
        auto rp = fresh(StrumDirection::Up);
        ChordRouter& r = *rp;
        r.strumMs = 100;
        r.strumLength = StrumLength::OneStep;
        Sink s;
        r.consume(pack(0x90, 60, 100), 1000, s);
        r.tick(1100, s);
        r.tick(1200, s);
        const std::vector<uint32_t> want{pack(0x90, 60, 100), pack(0x80, 60, 0), pack(0x90, 64, 100),
                                         pack(0x80, 64, 0), pack(0x90, 67, 100)};
        CHECK(s.shortMsgs == want);
        r.consume(pack(0x80, 60, 0), 1300, s);
        CHECK(s.shortMsgs.size() == 6 && s.shortMsgs[5] == pack(0x80, 67, 0));
        CHECK(nothingSounds(r));
    }
    {   // ONE STEP: a note another held key also uses is not cut; every on still has exactly one off.
        auto rp = fresh(StrumDirection::Up);
        ChordRouter& r = *rp;
        r.strumLength = StrumLength::OneStep;
        pinNotes(r, 62, {64, 67, 72});
        Sink s;
        r.consume(pack(0x90, 60, 100), 1000, s);  // 60 now; the rest dropped by the next chord
        r.consume(pack(0x90, 62, 100), 1002, s);  // 64 now, 67 at 1012 (64 shared: not cut), 72 at 1022
        r.tick(9000, s);
        CHECK(countMsg(s.shortMsgs, 0x80, 64) == 0 && countMsg(s.shortMsgs, 0x80, 67) == 0);
        CHECK(countMsg(s.shortMsgs, 0x80, 60) == 0);  // 60 is not part of this strum
        r.consume(pack(0x80, 60, 0), 9100, s);
        r.consume(pack(0x80, 62, 0), 9200, s);
        static const uint8_t all[] = {60, 64, 67, 72};
        for (uint8_t n : all) CHECK(countMsg(s.shortMsgs, 0x90, n) == 1 && countMsg(s.shortMsgs, 0x80, n) == 1);
        CHECK(nothingSounds(r));
    }
    {   // STRUM switched off mid-strum: the waiting notes never sound, the played ones ring until key-up.
        auto rp = fresh(StrumDirection::Up);
        ChordRouter& r = *rp;
        Sink s;
        r.consume(pack(0x90, 60, 100), 1000, s);
        r.tick(1010, s);
        r.setStrum(false, 1015, s);
        CHECK(!r.strum && !r.needsTick());
        r.tick(9000, s);
        CHECK(onsInOrder(s.shortMsgs) == (std::vector<uint8_t>{60, 64}));
        r.consume(pack(0x80, 60, 0), 9100, s);
        CHECK(countMsg(s.shortMsgs, 0x80, 60) == 1 && countMsg(s.shortMsgs, 0x80, 64) == 1 &&
              countMsg(s.shortMsgs, 0x80, 67) == 0);
        CHECK(nothingSounds(r));
    }
    {   // ALL NOTES OFF, ALL SOUND OFF or SYSTEM RESET passed through mid-strum: the waiting notes are
        // dropped and nothing gets a second note-off at key-up. Another channel changes nothing.
        static const uint32_t clears[] = {pack(0xB0, 123, 0), pack(0xB0, 120, 0), pack(0xFF, 0, 0)};
        for (uint32_t c : clears) {
            auto rp = fresh(StrumDirection::Up);
            ChordRouter& r = *rp;
            Sink s;
            r.consume(pack(0x90, 60, 100), 1000, s);
            r.tick(1010, s);
            r.consume(c, 1015, s);
            CHECK(s.shortMsgs.back() == (c & 0xFFFFFFu) && !r.needsTick() && nothingSounds(r));
            const size_t n = s.shortMsgs.size();
            r.consume(pack(0x80, 60, 0), 1100, s);
            CHECK(s.shortMsgs.size() == n);
        }
        auto rp = fresh(StrumDirection::Up);
        ChordRouter& r = *rp;
        Sink s;
        r.consume(pack(0x90, 60, 100), 1000, s);
        r.consume(pack(0xB2, 123, 0), 1001, s);
        CHECK(r.needsTick());
        r.tick(1100, s);
        r.consume(pack(0x80, 60, 0), 1200, s);
        CHECK(countStatus(s.shortMsgs, 0x80) == 3 && nothingSounds(r));
    }
    {   // With STRUM off a passed ALL NOTES OFF changes nothing, as before: the key-up still sends its offs.
        auto rp = fresh(StrumDirection::Up);
        ChordRouter& r = *rp;
        r.strum = false;
        Sink s;
        r.consume(pack(0x90, 60, 100), 1000, s);
        r.consume(pack(0xB0, 123, 0), 1001, s);
        r.consume(pack(0x80, 60, 0), 1002, s);
        CHECK(countStatus(s.shortMsgs, 0x80) == 3 && nothingSounds(r));
    }
    {   // Settings file: every RATE, DIRECTION and LENGTH goes out and comes back.
        CHECK(saveIni(appRouter()).find("strumms=velocity\nstrumrate=1/128t\ntempo=120\nstrumsync=off\nstrumdirection=up\nstrumlength=ring\n") !=
              std::string::npos);
        for (unsigned i = 0; i <= kStrumRateCount; ++i)
            for (unsigned d = 0; d < static_cast<unsigned>(StrumDirection::Count); ++d)
                for (unsigned l = 0; l < static_cast<unsigned>(StrumLength::Count); ++l) {
                    ChordRouter a = appRouter();
                    a.strum = (i + d + l) & 1;
                    a.strumMs = i == kStrumRateCount ? kStrumVelocity : kStrumRates[i];
                    a.strumDir = static_cast<StrumDirection>(d);
                    a.strumLength = static_cast<StrumLength>(l);
                    const std::string text = saveIni(a);
                    ChordRouter b = appRouter();
                    CHECK(loadIni(text, b) == 0);
                    CHECK(b.strum == a.strum && b.strumMs == a.strumMs && b.strumDir == a.strumDir &&
                          b.strumLength == a.strumLength && saveIni(b) == text);
                }
        ChordRouter c = appRouter();
        CHECK(loadIni("strumms=2\nstrumms=2000\nstrumdirection=alternate\nstrumlength=onestep\n", c) == 0);
        CHECK(c.strumMs == 2000 && c.strumDir == StrumDirection::Alternate && c.strumLength == StrumLength::OneStep);
    }
    {   // A settings file from before STRUM release 1 (only strum=on) plays VELOCITY, UP, RING.
        ChordRouter r = appRouter();
        CHECK(loadIni("strum=on\n", r) == 0);
        CHECK(r.strum && r.strumMs == kStrumVelocity && r.strumDir == StrumDirection::Up &&
              r.strumLength == StrumLength::Ring);
    }
}

// A music program's clock for the router: true tick times in microseconds (from 1 s), each fed to clockByte
// at its own time, as the app's QPC stamp would be.
struct FakeClock {
    double t = 1e6;  // the next tick's true time
    std::vector<double> at;
    bool tick(ChordRouter& r, double bpm) {
        at.push_back(t);
        const bool moved = r.clockByte(0xF8, static_cast<int64_t>(std::llround(t)));
        t += usPerTickAtBpm(bpm);
        return moved;
    }
    void ticks(ChordRouter& r, int n, double bpm) { for (int i = 0; i < n; ++i) tick(r, bpm); }
    uint64_t lastMs() const { return static_cast<uint64_t>(std::ceil(at.back() / 1000.0)); }
};
static std::vector<uint64_t> duesOf(const ChordRouter& r) {
    std::vector<uint64_t> v;
    for (const PendingNote& p : r.pending) v.push_back(p.due);
    return v;
}
static bool within(uint64_t got, uint64_t want, uint64_t by) { return got + by >= want && got <= want + by; }

// STRUM release 2 (strum-plan.md 2.1-2.5): RATE as a note value, TEMPO, CLOCK IN placing notes in clock
// ticks, stop / continue / lost / port lost, ALTERNATE's one-beat pause, the settings file.
TEST_NOINLINE static void testStrumR2() {
    {   // The note values: 27, longest first, the default 1/128 TRIPLET; words in any case; lengths in ms.
        CHECK(kNoteValueCount == 27 && std::string(kNoteValues[kNoteValueDefault].word) == "1/128t");
        for (unsigned i = 1; i < kNoteValueCount; ++i) CHECK(kNoteValues[i].sixteenths < kNoteValues[i - 1].sixteenths);
        unsigned i = 99;
        CHECK(tryParseNoteValue("1/16T", i) && i == 15);
        CHECK(tryParseNoteValue("1/4d", i) && i == 5);
        CHECK(!tryParseNoteValue("1/3", i) && !tryParseNoteValue("", i) && i == 5);
        CHECK(std::fabs(noteValueMs(13, usPerTickAtBpm(120)) - 125.0) < 1e-9);
        CHECK(std::fabs(noteValueMs(7, usPerTickAtBpm(60)) - 1000.0) < 1e-9);
        CHECK(usPerTickAtBpm(0) == 0);
    }
    const std::vector<uint8_t> up{60, 64, 67}, down{67, 64, 60};
    auto fresh = [] {
        auto rp = newRouter();
        rp->strum = true;
        rp->strumMs = 10;
        pinNotes(*rp, 60, {60, 64, 67});
        return rp;
    };
    const uint32_t keyDown = pack(0x90, 60, 100), keyUp = pack(0x80, 60, 0);
    {   // SYNC off: RATE's 10 ms; SYNC on, TEMPO 120 at 1/16, 125 ms; the default 1/128 TRIPLET, 10.4 ms (M132).
        auto rp = fresh();
        ChordRouter& r = *rp;
        Sink s;
        CHECK(!r.noteValuesShown() && r.alternateResetMs(1000) == 500);
        r.consume(keyDown, 1000, s);
        CHECK(r.lastGapSource == StrumGapSource::Fixed && duesOf(r) == (std::vector<uint64_t>{1010, 1020}));
        r.consume(keyUp, 1500, s);
        r.tempo = 120;
        r.syncTempo = true;
        r.strumRate = 13;
        CHECK(r.noteValuesShown() && !r.clockTempo() && r.alternateResetMs(2000) == 500);
        r.consume(keyDown, 2000, s);
        CHECK(r.lastGapSource == StrumGapSource::Tempo && duesOf(r) == (std::vector<uint64_t>{2125, 2250}));
        r.consume(keyUp, 2500, s);
        r.strumRate = kNoteValueDefault;
        r.consume(keyDown, 3000, s);
        CHECK(r.lastGapSource == StrumGapSource::Tempo && duesOf(r) == (std::vector<uint64_t>{3010, 3021}));
        r.consume(keyUp, 3500, s);
        CHECK(nothingSounds(r));
    }
    {   // CLOCK IN running: 1/4 is placed in ticks, 500 ms apart at 120 BPM, and wins over TEMPO. With no
        // port chosen the clock's ticks are not used: TEMPO's 120 BPM is.
        auto rp = fresh();
        ChordRouter& r = *rp;
        r.strumRate = 7;
        r.syncTempo = true;
        FakeClock c;
        c.ticks(r, 48, 120.0);
        Sink s;
        const uint64_t now = c.lastMs();
        r.consume(keyDown, now, s);
        CHECK(r.lastGapSource == StrumGapSource::Tempo);
        r.consume(keyUp, now, s);
        r.clockPort = "Leia Clock";
        r.tempo = 90;
        CHECK(r.clockTempo() && r.alternateResetMs(now) == 500);
        r.consume(keyDown, now, s);
        CHECK(r.lastGapSource == StrumGapSource::Ticks && r.pending.size() == 2);
        if (r.pending.size() == 2) {
            CHECK(r.pending[0].tick > 0 && within(r.pending[0].due, now + 500, 1) && within(r.pending[1].due, now + 1000, 1));
            const std::vector<uint64_t> before = duesOf(r);
            for (int i = 0; i < 12; ++i) c.tick(r, 120.0);  // steady ticks: the times stay (to a ms)
            CHECK(within(r.pending[0].due, before[0], 1) && within(r.pending[1].due, before[1], 1));
        }
        r.consume(keyUp, c.lastMs(), s);
        CHECK(nothingSounds(r) && !r.needsTick());
    }
    {   // A tempo ramp, 120 to 132 BPM over 16 beats: notes 1/2 apart follow the host's ticks. The same strum
        // at the tempo known at the key-down (TEMPO's way) drifts. Both errors are printed.
        auto rp = newRouter();
        ChordRouter& r = *rp;
        r.strum = true;
        r.strumRate = 4;  // 1/2: 48 ticks
        r.syncTempo = true;
        r.clockPort = "Leia Clock";
        pinNotes(r, 60, {60, 62, 64, 65, 67});
        std::vector<double> at;
        double t = 1e6;
        for (int i = 0; i < 96; ++i) at.push_back(t), t += usPerTickAtBpm(120.0);
        const int n = 16 * midiclock::kTicksPerQuarter;
        for (int i = 0; i < n; ++i) at.push_back(t), t += usPerTickAtBpm(120.0 + 12.0 * i / n);
        for (int i = 0; i < 96; ++i) at.push_back(t), t += usPerTickAtBpm(132.0);
        size_t next = 0;
        auto feed = [&](uint64_t ms) {
            while (next < at.size() && std::llround(at[next]) <= static_cast<int64_t>(ms) * 1000)
                r.clockByte(0xF8, std::llround(at[next])), ++next;
        };
        Sink s;
        uint64_t ms = static_cast<uint64_t>(std::ceil(at[95] / 1000.0));
        feed(ms);  // ticks 0-95
        r.consume(keyDown, ms, s);
        CHECK(r.lastGapSource == StrumGapSource::Ticks && r.pending.size() == 4);
        const double startTick = r.pending.empty() ? 0.0 : r.pending[0].tick - 48.0;
        std::vector<uint64_t> played{ms};
        const uint64_t end = static_cast<uint64_t>(at.back() / 1000.0);
        for (++ms; ms < end && r.needsTick(); ++ms) {
            feed(ms);
            const size_t before = s.shortMsgs.size();
            r.tick(ms, s);
            if (s.shortMsgs.size() > before) played.push_back(ms);
        }
        auto trueMs = [&](double x) {
            const size_t k = static_cast<size_t>(std::floor(x));
            return (at[k] + (x - static_cast<double>(k)) * (at[k + 1] - at[k])) / 1000.0;
        };
        double worstTicks = 0, worstFixed = 0;
        for (size_t k = 1; k < played.size(); ++k) {
            const double want = trueMs(startTick + 48.0 * static_cast<double>(k));
            worstTicks = std::max(worstTicks, std::fabs(static_cast<double>(played[k]) - want));
            worstFixed = std::max(worstFixed, std::fabs(static_cast<double>(played[0]) + 1000.0 * static_cast<double>(k) - want));
        }
        printf("strum ramp 120 to 132 BPM, 1/2 notes: worst %.2f ms placed in ticks, %.2f ms at the key-down tempo\n",
               worstTicks, worstFixed);
        CHECK(played.size() == 5 && worstTicks <= 6.0 && worstFixed > 3.0 * worstTicks);
        r.consume(keyUp, ms, s);
        CHECK(nothingSounds(r));
    }
    {   // A stop mid-strum: the waiting notes keep their times (frozen). The next strum uses the kept tempo in
        // ms; continue plus one tick places notes in ticks again; ticks after that never move frozen notes.
        auto rp = fresh();
        ChordRouter& r = *rp;
        r.strumRate = 7;
        r.syncTempo = true;
        r.clockPort = "Leia Clock";
        FakeClock c;
        c.ticks(r, 48, 120.0);
        Sink s;
        const uint64_t now = c.lastMs();
        r.consume(keyDown, now, s);
        const std::vector<uint64_t> kept = duesOf(r);
        CHECK(r.lastGapSource == StrumGapSource::Ticks && kept.size() == 2);
        CHECK(!r.clockByte(0xFC, static_cast<int64_t>(now) * 1000 + 100));
        CHECK(r.clock.state() == midiclock::ClockState::Stopped && duesOf(r) == kept);
        for (const PendingNote& p : r.pending) CHECK(p.tick < 0);
        r.consume(keyUp, now + 1, s);
        r.consume(keyDown, now + 300, s);
        CHECK(r.lastGapSource == StrumGapSource::Tempo && duesOf(r) == (std::vector<uint64_t>{now + 800, now + 1300}));
        const std::vector<uint64_t> kept2 = duesOf(r);
        c.t = static_cast<double>(now + 400) * 1000.0;
        CHECK(!r.clockByte(0xFB, static_cast<int64_t>(c.t) - 1000));
        for (int i = 0; i < 30; ++i) CHECK(!c.tick(r, 90.0));
        CHECK(duesOf(r) == kept2);
        r.consume(keyUp, c.lastMs(), s);
        // Stop, continue, then one tick: in ticks at once, at the kept tempo.
        CHECK(!r.clockByte(0xFC, static_cast<int64_t>(c.t)) && !r.clockByte(0xFB, static_cast<int64_t>(c.t) + 1));
        c.t += 2e6;
        c.tick(r, 120.0);
        const uint64_t again = c.lastMs();
        r.consume(keyDown, again, s);
        CHECK(r.lastGapSource == StrumGapSource::Ticks);
        r.consume(keyUp, again + 1, s);
        CHECK(nothingSounds(r));
    }
    {   // Lost: 300 ms with no tick (and no stop byte): the kept tempo in ms. The port lost: TEMPO, which kept
        // the clock's 120 BPM (M134). A tick after a gap freezes a strum placed in ticks.
        auto rp = fresh();
        ChordRouter& r = *rp;
        r.strumRate = 7;
        r.syncTempo = true;
        r.clockPort = "Leia Clock";
        FakeClock c;
        c.ticks(r, 48, 120.0);
        Sink s;
        const uint64_t late = c.lastMs() + 300;
        r.consume(keyDown, late, s);
        CHECK(r.lastGapSource == StrumGapSource::Tempo && duesOf(r) == (std::vector<uint64_t>{late + 500, late + 1000}));
        r.consume(keyUp, late + 1, s);
        r.clockPortLost();
        CHECK(!r.clockTempo() && r.noteValuesShown() && r.clock.state() == midiclock::ClockState::None);
        r.consume(keyDown, late + 2, s);
        CHECK(r.tempo == 120 && r.lastGapSource == StrumGapSource::Tempo && duesOf(r) == (std::vector<uint64_t>{late + 502, late + 1002}));
        r.consume(keyUp, late + 3, s);
        c.t = static_cast<double>(late + 10) * 1000.0;
        c.ticks(r, 48, 120.0);
        const uint64_t now = c.lastMs();
        r.consume(keyDown, now, s);
        CHECK(r.lastGapSource == StrumGapSource::Ticks);
        const std::vector<uint64_t> kept = duesOf(r);
        c.t += 300000;  // a 300 ms gap, then ticks at 100 BPM
        CHECK(!c.tick(r, 100.0));
        for (const PendingNote& p : r.pending) CHECK(p.tick < 0);
        c.ticks(r, 24, 100.0);
        CHECK(duesOf(r) == kept);
        r.consume(keyUp, c.lastMs(), s);
        CHECK(nothingSounds(r));
    }
    {   // The default 1/128 TRIPLET is shorter than a tick: in ms from the clock's tempo, 10 and 21 ms. Bytes
        // other than clock and transport mean nothing.
        auto rp = fresh();
        ChordRouter& r = *rp;
        r.syncTempo = true;
        r.clockPort = "Leia Clock";
        FakeClock c;
        c.ticks(r, 48, 120.0);
        Sink s;
        const uint64_t now = c.lastMs();
        r.consume(keyDown, now, s);
        CHECK(r.lastGapSource == StrumGapSource::Tempo && duesOf(r) == (std::vector<uint64_t>{now + 10, now + 21}));
        CHECK(!r.clockByte(0xFE, 0) && !r.clockByte(0x90, 0) && !r.clockByte(0xF2, 0));
        CHECK(r.clock.ticks() == 48 && duesOf(r) == (std::vector<uint64_t>{now + 10, now + 21}));
        r.consume(keyUp, now + 50, s);
        CHECK(nothingSounds(r));
    }
    {   // ALTERNATE's pause is one beat with SYNC on: 1000 ms at TEMPO 60.
        auto rp = fresh();
        ChordRouter& r = *rp;
        r.strumDir = StrumDirection::Alternate;
        r.tempo = 60;
        r.syncTempo = true;
        CHECK(r.alternateResetMs(1000) == 1000);
        CHECK(strumOnce(r, 60, 1000) == up);
        CHECK(strumOnce(r, 60, 1800) == down);  // 750 ms after the key-up: still flips
        CHECK(strumOnce(r, 60, 1900) == up);
        CHECK(strumOnce(r, 60, 2950) == up);    // 1000 ms after the key-up: UP again
        CHECK(nothingSounds(r));
    }
    {   // Settings file: every RATE note value, CLOCK IN and TEMPO go out and come back.
        auto a = newRouter();
        auto b = newRouter();
        for (unsigned i = 0; i < kNoteValueCount; ++i) {
            resetRouter(*a);
            a->strumRate = i;
            a->tempo = i & 1 ? kTempoMin : kTempoMax;
            if (i % 3 == 0) a->clockPort = "Leia Clock";
            const std::string text = saveIni(*a);
            CHECK(text.find(std::string("strumrate=") + kNoteValues[i].word + "\n") != std::string::npos);
            CHECK((text.find("clockin=Leia Clock\n") != std::string::npos) == (i % 3 == 0));
            resetRouter(*b);
            CHECK(loadIni(text, *b) == 0 && b->strumRate == i && b->tempo == a->tempo && b->clockPort == a->clockPort &&
                  saveIni(*b) == text);
        }
        resetRouter(*b);
        b->clockPort = "x";
        b->tempo = 99;
        CHECK(loadIni("strumrate=1/16T\nclockin=\ntempo=off\n", *b) == 0 && b->strumRate == 15 && b->clockPort.empty() &&
              b->tempo == 120 && !b->syncTempo);
        // Older files (M132): strumms= is RATE's ms; tempo=off with a clock, or a BPM, means SYNC on.
        resetRouter(*b);
        CHECK(loadIni("strumms=20\nclockin=Leia Clock\ntempo=off\n", *b) == 0 && b->strumMs == 20 && b->tempo == 120 && b->syncTempo);
        resetRouter(*b);
        CHECK(loadIni("tempo=90\n", *b) == 0 && b->tempo == 90 && b->syncTempo);
        resetRouter(*b);
        CHECK(loadIni("tempo=90\nstrumsync=off\n", *b) == 0 && b->tempo == 90 && !b->syncTempo);
    }
}

// Two sources (MIDI keyboard, PC keyboard) on the same key. Kept out of main so
// its routers get their own stack frame.
TEST_NOINLINE static void testTwoSources() {
    {
        auto none = [](const ChordRouter& r) { for (bool b : r.sounding) if (b) return false; return true; };
        const KeySource pc = KeySource::Pc, midi = KeySource::Midi;
        {   // releasing one keeps the chord, releasing both ends it; the second press changes nothing
            auto rp = newRouter();
            ChordRouter& r = *rp;
            Sink s;
            r.consume(pack(0x90, 60, 100), 0, s, midi);
            const size_t ons = s.shortMsgs.size();
            CHECK(ons >= 3);
            const unsigned presses = r.keyPresses;
            const int trail = r.trail.size;
            r.consume(pack(0x90, 60, 90), 0, s, pc);
            CHECK(s.shortMsgs.size() == ons && r.keyPresses == presses && r.trail.size == trail);
            r.consume(pack(0x80, 60, 0), 0, s, midi);
            CHECK(s.shortMsgs.size() == ons && !none(r));
            r.consume(pack(0x80, 60, 0), 0, s, pc);
            CHECK(countStatus(s.shortMsgs, 0x80) == ons && none(r));
            r.consume(pack(0x90, 62, 100), 0, s, pc);          // either order
            r.consume(pack(0x90, 62, 100), 0, s, midi);
            r.consume(pack(0x80, 62, 0), 0, s, pc);
            CHECK(!none(r));
            r.consume(pack(0x80, 62, 0), 0, s, midi);
            CHECK(none(r));
        }
        {   // a duplicate MIDI note-on then one note-off leaves nothing stuck
            auto rp = newRouter();
            ChordRouter& r = *rp;
            Sink s;
            r.consume(pack(0x90, 60, 100), 0, s);
            r.consume(pack(0x90, 60, 100), 0, s);
            r.consume(pack(0x80, 60, 0), 0, s);
            CHECK(none(r) && r.heldBits[60] == 0);
        }
        {   // the second press does not release LATCH chords
            auto rp = newRouter();
            ChordRouter& r = *rp;
            r.latch = true;
            Sink s;
            r.consume(pack(0x90, 64, 100), 0, s, midi);
            r.consume(pack(0x80, 64, 0), 0, s, midi);         // latched
            r.consume(pack(0x90, 67, 100), 0, s, midi);        // releases 64's chord, plays 67's
            const size_t n = s.shortMsgs.size();
            r.consume(pack(0x90, 67, 100), 0, s, pc);
            CHECK(s.shortMsgs.size() == n);
            r.consume(pack(0x80, 67, 0), 0, s, pc);
            r.consume(pack(0x80, 67, 0), 0, s, midi);
            CHECK(s.shortMsgs.size() == n && r.latched.size() == 1 && !none(r));  // latched, still sounding
        }
        {   // panic and OFF clear both bits: the next press from the other source plays
            auto rp = newRouter();
            ChordRouter& r = *rp;
            Sink s;
            r.consume(pack(0x90, 60, 100), 0, s, midi);
            r.panic(s);
            CHECK(r.heldBits[60] == 0);
            Sink t;
            r.consume(pack(0x90, 60, 100), 0, t, pc);
            CHECK(countStatus(t.shortMsgs, 0x90) >= 3);
            r.consume(pack(0x80, 60, 0), 0, t, midi);         // the late MIDI release does not end the PC chord
            CHECK(!none(r));
            r.setBypass(true, t);
            CHECK(r.heldBits[60] == 0 && none(r));
        }
        {   // release one source: only its chords (latched too) and its raw notes end
            auto rp = newRouter();
            ChordRouter& r = *rp;
            r.latch = true;
            Sink s;
            r.consume(pack(0x90, 60, 100), 0, s, midi);        // MIDI holds 60
            r.consume(pack(0x90, 72, 100), 0, s, pc);          // releases nothing held; PC holds 72
            r.consume(pack(0x80, 72, 0), 0, s, pc);            // 72 latched, from the PC
            r.consume(pack(0x91, 50, 90), 0, s, midi);         // raw on channel 2
            CHECK(r.latched.size() == 1 && r.latchedFrom[72] == sourceBit(pc));
            Sink u;
            r.releaseSource(midi, 0, u);
            CHECK(countStatus(u.shortMsgs, 0x80) >= 3 && countStatus(u.shortMsgs, 0x81) == 1);
            CHECK(r.latched.size() == 1 && r.engine.isHeld(72) && !r.engine.isHeld(60) && !none(r));
            Sink v;
            r.releaseSource(pc, 0, v);                         // turning keyboard play off ends the latched chord
            CHECK(countStatus(v.shortMsgs, 0x80) >= 3 && r.latched.empty() && none(r));
            Sink w;
            r.releaseSource(pc, 0, w);
            r.releaseSource(midi, 0, w);
            CHECK(w.shortMsgs.empty());
        }
        {   // a key both hold, then one source released: the chord stays for the other
            auto rp = newRouter();
            ChordRouter& r = *rp;
            Sink s;
            r.consume(pack(0x90, 60, 100), 0, s, midi);
            r.consume(pack(0x90, 60, 100), 0, s, pc);
            Sink u;
            r.releaseSource(midi, 0, u);
            CHECK(u.shortMsgs.empty() && !none(r));
            r.consume(pack(0x80, 60, 0), 0, u, pc);
            CHECK(none(r));
        }
        {   // OFF: raw notes per source; one note both hold goes out once and ends with the last
            auto rp = newRouter();
            ChordRouter& r = *rp;
            Sink s;
            r.setBypass(true, s);
            CHECK(passesUnchanged(r, pack(0x90, 60, 100)));     // MIDI
            Sink t;
            r.consume(pack(0x90, 60, 90), 0, t, pc);
            r.consume(pack(0x80, 60, 0), 0, t, midi);
            CHECK(t.shortMsgs.empty() && r.rawDown(0, 60));
            r.consume(pack(0x80, 60, 0), 0, t, pc);
            CHECK(t.shortMsgs.size() == 1 && t.shortMsgs[0] == pack(0x80, 60, 0) && !r.rawDown(0, 60));
            r.consume(pack(0x90, 64, 90), 0, t, pc);           // a PC note alone passes as a plain note
            CHECK(t.shortMsgs.size() == 2 && t.shortMsgs[1] == pack(0x90, 64, 90));
            CHECK(passesUnchanged(r, pack(0x90, 67, 80)));     // MIDI
            Sink u;
            r.releaseSource(KeySource::Pc, 0, u);
            CHECK(u.shortMsgs.size() == 1 && u.shortMsgs[0] == pack(0x80, 64, 0) && r.rawDown(0, 67));
            Sink v;
            r.releaseSource(KeySource::Midi, 0, v);
            CHECK(v.shortMsgs.size() == 1 && v.shortMsgs[0] == pack(0x80, 67, 0));
        }
        {   // SMART, FREE and a pinned key from the PC source play exactly as from MIDI
            for (int m = 0; m < 3; ++m) {
                auto ap = newRouter(), bp = newRouter();
                ChordRouter& a = *ap;
                ChordRouter& b = *bp;
                if (m == 1) { a.mode = b.mode = ChordPlayMode::Free; }
                Sink sa, sb;
                if (m == 2) {
                    a.consume(pack(0x90, 62, 100), 0, sa, midi);
                    a.consume(pack(0x80, 62, 0), 0, sa, midi);
                    a.pinNewest();
                    b.consume(pack(0x90, 62, 100), 0, sb, pc);
                    b.consume(pack(0x80, 62, 0), 0, sb, pc);
                    b.pinNewest();
                    CHECK(a.pins.pinned(62) && b.pins.pinned(62));
                    sa.shortMsgs.clear();
                    sb.shortMsgs.clear();
                }
                a.consume(pack(0x90, 62, 100), 0, sa, midi);
                b.consume(pack(0x90, 62, 100), 0, sb, pc);
                a.consume(pack(0x80, 62, 0), 0, sa, midi);
                b.consume(pack(0x80, 62, 0), 0, sb, pc);
                CHECK(sa.shortMsgs == sb.shortMsgs && !sa.shortMsgs.empty());
            }
        }
        {   // CHORD SELECT and the list group from the play pad's arrow keys
            auto rp = newRouter();
            ChordRouter& r = *rp;
            Sink s;
            r.consume(pack(0x90, 60, 100), 0, s, pc);
            const size_t n = s.shortMsgs.size();
            const unsigned steps = r.chordSteps;
            r.selectStep(1, 0, s);                             // a held chord changes at once
            CHECK(r.chordSteps == steps + 1 && s.shortMsgs.size() > n);
            const ChordColour c = r.map.settings().colour;
            r.groupStep(1);
            CHECK(r.map.settings().colour != c);
            r.groupStep(-1);
            CHECK(r.map.settings().colour == c);
        }
    }
}

// Exact message count: status, first and second data byte.
static unsigned countMsg(const std::vector<uint32_t>& m, uint8_t status, uint8_t a, uint8_t b) {
    unsigned n = 0;
    for (uint32_t x : m) if (x == (static_cast<uint32_t>(status) | (static_cast<uint32_t>(a) << 8) | (static_cast<uint32_t>(b) << 16))) ++n;
    return n;
}
static unsigned countNote(const std::vector<uint32_t>& m, uint8_t status, uint8_t note) {
    unsigned n = 0;
    for (uint32_t x : m) if ((x & 0xFFu) == status && ((x >> 8) & 0x7Fu) == note) ++n;
    return n;
}

// Fixes from docs\AUDIT_2026-11-28.md (B1, B3, B4, B5, B9, B14, B15, C-pin order, D6). Its own frame.
TEST_NOINLINE static void testAuditFixes() {
    namespace fs = std::filesystem;
    const KeySource pc = KeySource::Pc, midi = KeySource::Midi;
    {   // B3: panic lifts the sustain pedal and ends notes on every channel, raw notes included
        auto rp = newRouter();
        ChordRouter& r = *rp;
        Sink s;
        r.consume(pack(0x90, 60, 100), 0, s, midi);
        r.consume(pack(0x92, 50, 90), 0, s, midi);  // raw on channel 3
        Sink p;
        r.panic(p);
        CHECK(countNote(p.shortMsgs, 0x82, 50) == 1);
        for (uint8_t c = 0; c < 16; ++c) {
            CHECK(countMsg(p.shortMsgs, static_cast<uint8_t>(0xB0 | c), 64, 0) == 1);
            CHECK(countMsg(p.shortMsgs, static_cast<uint8_t>(0xB0 | c), 123, 0) == 1);
        }
        for (bool b : r.sounding) CHECK(!b);
        Sink q;  // after panic the same raw note plays again
        r.consume(pack(0x92, 50, 90), 0, q, midi);
        CHECK(countNote(q.shortMsgs, 0x92, 50) == 1);
    }
    {   // B15: one output note shared by the chord, an audition and raw notes: one on, one off
        auto rp = newRouter();
        ChordRouter& r = *rp;
        Sink s;
        r.consume(pack(0x90, 60, 100), 0, s, midi);
        CHECK(r.sentCount >= 3);
        const uint8_t n = r.sentNotes[0];
        CHECK(countNote(s.shortMsgs, 0x90, n) == 1);
        r.auditionOn(makeMemoryNote(n, 90), s);
        CHECK(countNote(s.shortMsgs, 0x90, n) == 1);  // already sounding: not sent twice
        r.auditionOff(s);
        CHECK(countNote(s.shortMsgs, 0x80, n) == 0);  // the chord still holds it
        r.auditionOn(makeMemoryNote(n, 90), s);
        r.consume(pack(0x80, 60, 0), 0, s, midi);
        CHECK(countNote(s.shortMsgs, 0x80, n) == 0);  // the audition still holds it
        r.auditionOff(s);
        CHECK(countNote(s.shortMsgs, 0x80, n) == 1);
        // Raw notes from two sources on one channel.
        Sink t;
        r.consume(pack(0x93, 70, 90), 0, t, midi);
        r.consume(pack(0x93, 70, 90), 0, t, pc);
        CHECK(countNote(t.shortMsgs, 0x93, 70) == 1);
        r.consume(pack(0x83, 70, 0), 0, t, pc);
        CHECK(countNote(t.shortMsgs, 0x83, 70) == 0);
        r.consume(pack(0x83, 70, 0), 0, t, midi);
        CHECK(countNote(t.shortMsgs, 0x83, 70) == 1);
    }
    {   // B5: turning a source off returns the sustain pedal, mod wheel and pitch bend it moved
        auto rp = newRouter();
        ChordRouter& r = *rp;
        Sink s;
        r.consume(pack(0xB0, 64, 127), 0, s, midi);
        r.consume(pack(0xB1, 1, 90), 0, s, midi);
        r.consume(pack(0xE2, 0x7F, 0x7F), 0, s, midi);
        Sink u;
        r.releaseSource(midi, 0, u);
        CHECK(countMsg(u.shortMsgs, 0xB0, 64, 0) == 1);
        CHECK(countMsg(u.shortMsgs, 0xB1, 1, 0) == 1);
        CHECK(countMsg(u.shortMsgs, 0xE2, 0, 64) == 1);
        Sink w;
        r.releaseSource(midi, 0, w);
        CHECK(w.shortMsgs.empty());
        r.consume(pack(0xB0, 64, 127), 0, s, midi);
        r.consume(pack(0xB0, 64, 0), 0, s, midi);  // lifted again by the player: nothing to return
        Sink x;
        r.releaseSource(midi, 0, x);
        CHECK(x.shortMsgs.empty());
    }
    {   // B9: STORE keeps the name shown: the chord's name, or the pin's own name
        auto rp = newRouter();
        ChordRouter& r = *rp;
        Sink s;
        r.consume(pack(0x90, 60, 100), 0, s, midi);
        r.consume(pack(0x80, 60, 0), 0, s, midi);
        CHECK(!r.lastPlayed.name.empty());
        const uint8_t notes[3] = {60, 63, 67};
        CHECK(r.pins.set(62, notes, 3, "Lorelei"));
        r.consume(pack(0x90, 62, 100), 0, s, midi);
        r.consume(pack(0x80, 62, 0), 0, s, midi);
        CHECK(r.lastPlayed.name == "Lorelei" && r.lastPlayed.count == 3);
    }
    {   // B4: inputchosen= is kept; an older file that names an input counts as chosen
        auto rp = newRouter();
        ChordRouter& r = *rp;
        CHECK(!r.inputChosen);
        CHECK(loadIni("input=My Keys\n", r) == 0 && r.inputChosen);
        resetRouter(r);
        CHECK(loadIni("input=My Keys\ninputchosen=off\n", r) == 0 && !r.inputChosen && r.inputPort == "My Keys");
        const std::string text = saveIni(r);
        resetRouter(r);
        CHECK(loadIni(text, r) == 0 && !r.inputChosen && r.inputPort == "My Keys");
        resetRouter(r);
        CHECK(loadIni("inputchosen=on\n", r) == 0 && r.inputChosen && r.inputPort.empty());  // NONE
    }
    {   // Pins: a hand-edited line in any order or with a note twice plays low to high, each once
        auto rp = newRouter();
        ChordRouter& r = *rp;
        CHECK(loadIni("pin=60:67,60,64,60\n", r) == 0);
        const PinnedChord* p = r.pins.find(60);
        CHECK(p && p->count == 3 && p->notes[0] == 60 && p->notes[1] == 64 && p->notes[2] == 67);
        // C38, Q228 A: more than five notes keeps the lowest five, wherever they are on the line
        CHECK(loadIni("pin=61:80,1,2,3,4,5,6\n", r) == 0);
        const PinnedChord* q = r.pins.find(61);
        CHECK(q && q->count == 5 && q->notes[0] == 1 && q->notes[4] == 5);
        CHECK(loadIni("pin=62:6,5,4,3,2,1\n", r) == 0);
        const PinnedChord* q2 = r.pins.find(62);
        CHECK(q2 && q2->count == 5 && q2->notes[0] == 1 && q2->notes[4] == 5);
    }
    {   // Q228 A: a loaded six-note pin plays its lowest five notes, and saves them back as five
        ChordRouter r = appRouter();
        CHECK(loadIni("pin=60:72,48,55,64,67,60\n", r) == 0);
        const PinnedChord* p = r.pins.find(60);
        CHECK(p && p->count == 5);
        Sink s;
        r.consume(pack(0x90, 60, 100), 0, s);
        const std::vector<uint8_t> sounded(r.sentNotes, r.sentNotes + r.sentCount);
        r.consume(pack(0x80, 60, 0), 0, s);
        CHECK((sounded == std::vector<uint8_t>{48, 55, 60, 64, 67}));
        CHECK(countStatus(s.shortMsgs, 0x90) == 5 && countStatus(s.shortMsgs, 0x80) == 5);
        CHECK(r.trail.newest(0).mode == TrailMode::Pinned && r.trail.newest(0).count == 5);
        CHECK(saveIni(r).find("pin=60:48,55,60,64,67\n") != std::string::npos);
        // A six-note set() (from a six-note memory chord, say) keeps the lowest five too.
        const uint8_t six[6] = {79, 43, 50, 55, 59, 62};
        CHECK(r.pins.set(61, six, 6, ""));
        const PinnedChord* q = r.pins.find(61);
        CHECK(q && q->count == 5 && q->notes[0] == 43 && q->notes[4] == 62);
    }
    {   // B1, B14: a save goes through a temporary file, so a failed save leaves the old file whole;
        // a folder with letters outside English works
        std::error_code ec;
        const fs::path dir = fs::temp_directory_path() / "leia-test-audit";
        fs::remove_all(dir, ec);
        const fs::path uni = dir / fs::u8path("Zo\xC3\xAB");
        CHECK(fs::create_directories(uni, ec));
        const std::string file = (uni / "leia.ini").u8string();
        std::string back;
        CHECK(writeFile(file, "mode=smart\n") && readFile(file, back) && back == "mode=smart\n");
        CHECK(writeFile(file, "mode=free\n") && readFile(file, back) && back == "mode=free\n");
        CHECK(!fs::exists(fs::u8path(file + ".tmp")));
        CHECK(fs::create_directory(fs::u8path(file + ".tmp"), ec));  // blocks the temporary file
        CHECK(!writeFile(file, "mode=smart\n"));
        CHECK(readFile(file, back) && back == "mode=free\n");
        CHECK(fs::is_directory(fs::u8path(file + ".tmp")));  // not removed: it was not ours
        fs::remove_all(dir, ec);
    }
    {   // D6: an off-scale key keeps its own choice (In-key); old files sound as they did
        auto rp = newRouter();
        ChordRouter& r = *rp;
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\nrange=in-key\n", r) == 0);
        SmartChordMap::Selection c0, cs0, c1, cs1;
        CHECK(r.map.select(0, c0) && r.map.select(1, cs0));
        CHECK(chooseCandidate(r, 1, c0.count > 1 ? 1 : 0));    // a choice on C#
        CHECK(r.map.select(0, c1) && r.map.select(1, cs1));
        CHECK(c1.index == c0.index && !c1.custom);             // C unchanged
        CHECK(cs1.custom && r.map.choice(1).custom && !r.map.choice(0).custom);
        r.map.resetKey(1);                                     // RESET NOTE on C# resets only C#
        CHECK(!r.map.choice(1).custom);
        CHECK(chooseCandidate(r, 0, 1) && chooseCandidate(r, 1, 2));
        r.map.resetKey(1);
        CHECK(r.map.choice(0).custom && !r.map.choice(1).custom);
        // Round trip in the new form.
        CHECK(chooseCandidate(r, 1, 2));
        const std::string text = saveIni(r);
        CHECK(text.find("choicekeys=own\n") != std::string::npos);
        auto bp = newRouter();
        CHECK(loadIni(text, *bp) == 0 && bp->map.choice(0).type == r.map.choice(0).type &&
              bp->map.choice(1).type == r.map.choice(1).type && bp->map.choice(1).custom);
        // An older file: its C choice also played on C# (and on no other key), so C# gets a copy.
        auto op = newRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\nrange=in-key\nchoice0=maj7,0\n", *op) == 0);
        CHECK(op->map.choice(0).custom && op->map.choice(1).custom && op->map.choice(1).type == ChordType::Major7);
        CHECK(!op->map.choice(2).custom && !op->map.choice(3).custom);  // D is in the scale; D# borrows D
        SmartChordMap::Selection o1;
        CHECK(op->map.select(1, o1) && o1.chord.type == ChordType::Major7 && o1.chord.root == 0);
        // An older file in another range: nothing is copied.
        auto sp = newRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\nrange=spice\nchoice0=maj7,0\n", *sp) == 0);
        CHECK(sp->map.choice(0).custom && !sp->map.choice(1).custom);
        CHECK(loadIni("choicekeys=maybe\n", *sp) == 1);
    }
}

// Renamed words: files write the new ones; older files (colour=, lush, open, smooth, spice) still read.
TEST_NOINLINE static void testRenamedWords() {
    auto op = newRouter(), np = newRouter(), pp = newRouter();
    ChordRouter& o = *op;
    ChordRouter& n = *np;
    ChordRouter& p = *pp;
    CHECK(loadIni("colour=lush\nvoicing=smooth\nrange=spice\n", o) == 0);
    CHECK(o.map.settings().colour == ChordColour::Lush && o.style == VoicingStyle::Smooth &&
          o.map.settings().range == ChordRange::InKeyPlusSpice);
    const std::string text = saveIni(o);
    CHECK(text.find("\nextensions=11ths-13ths\n") != std::string::npos);
    CHECK(text.find("\nvoicing=voice-leading\n") != std::string::npos);
    CHECK(text.find("\nrange=chromatic\n") != std::string::npos);
    CHECK(text.find("colour=") == std::string::npos && text.find("lush") == std::string::npos &&
          text.find("smooth") == std::string::npos && text.find("spice") == std::string::npos);
    CHECK(loadIni(text, n) == 0 && saveIni(n) == text);
    CHECK(loadIni("color=9ths\nvoicing=open\n", p) == 0 && p.map.settings().colour == ChordColour::Ninths &&
          p.style == VoicingStyle::Open);
    CHECK(saveIni(p).find("\nvoicing=drop-2-and-4\n") != std::string::npos);
    CHECK(loadIni("extensions=7ths\nvoicing=Drop-2-and-4\nrange=Chromatic\n", p) == 0 &&
          p.map.settings().colour == ChordColour::Sevenths && p.style == VoicingStyle::Open);
    CHECK(loadIni("extensions=lusher\n", p) == 1 && p.map.settings().colour == ChordColour::Sevenths);
}
