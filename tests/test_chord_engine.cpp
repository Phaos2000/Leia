#include "ChordEngine.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <string>

using namespace mpk225;

static std::vector<int> pitches(const MidiBatch& b, uint8_t status) {
    std::vector<int> out;
    for (unsigned i = 0; i < b.count; ++i) if (b.events[i].status == status) out.push_back(b.events[i].note);
    return out;
}

static void test_chord_vectors() {
    ChordEngine e;
    e.setChordType(ChordType::Major9);
    assert((pitches(e.noteOn(60, 90), 0x90) == std::vector<int>{60,64,67,71,74}));
    assert(pitches(e.noteOff(60), 0x80).size() == 5);
    e.setChordType(ChordType::Minor9);
    assert((pitches(e.noteOn(60, 90), 0x90) == std::vector<int>{60,63,67,70,74}));
    assert(pitches(e.noteOff(60), 0x80).size() == 5);
    e.setChordType(ChordType::Dominant13Flat9);
    assert((pitches(e.noteOn(60, 90), 0x90) == std::vector<int>{60,64,70,73,81}));
    assert(pitches(e.noteOff(60), 0x80).size() == 5);
}

static void test_change_type_during_hold() {
    ChordEngine e;
    e.setChordType(ChordType::Major9);
    e.noteOn(60, 70);
    e.setChordType(ChordType::Minor9);
    assert((pitches(e.noteOff(60), 0x80) == std::vector<int>{60,64,67,71,74}));
}

static void test_shared_notes() {
    ChordEngine e;
    e.setChordType(ChordType::Major9);
    auto a = e.noteOn(60, 90);   // C E G B D
    assert(a.count == 5);
    e.setChordType(ChordType::Minor9);
    auto b = e.noteOn(64, 90);   // E G B D F#
    assert((pitches(b, 0x90) == std::vector<int>{78}));
    auto c = e.noteOff(60);
    assert((pitches(c, 0x80) == std::vector<int>{60}));
    auto d = e.noteOff(64);
    assert((pitches(d, 0x80) == std::vector<int>{64,67,71,74,78}));
}

static void test_retrigger_and_zero_velocity() {
    ChordEngine e;
    auto first = e.noteOn(60, 80);
    assert(first.count == 5);
    auto second = e.noteOn(60, 90);
    assert(second.count == 10);
    for (unsigned i = 0; i < 5; ++i) {
        assert(second.events[i].status == 0x80);
        assert(second.events[i+5].status == 0x90);
    }
    assert(e.noteOn(60, 0).count == 5);
    assert(e.noteOff(60).count == 0);
}

static void test_panic_and_upper_bounds() {
    ChordEngine e;
    e.setChordType(ChordType::Dominant13Flat9);
    auto hi = e.noteOn(127, 200);
    assert(hi.count == 1 && hi.events[0].note == 127 && hi.events[0].velocity == 127);
    e.noteOn(60, 80);
    unsigned offs = 0;
    e.allNotesOff([&](MidiEvent m) { assert(m.status == 0x80); ++offs; });
    assert(offs == 6);
    assert(e.noteOff(60).count == 0);
    assert(e.noteOff(127).count == 0);
}

static void test_all_chord_definitions() {
    ChordEngine e;
    for (unsigned c = 0; c < static_cast<unsigned>(ChordType::Count); ++c) {
        e.setChordType(static_cast<ChordType>(c));
        const auto& def = kChords[c];
        assert(def.count >= 3 && def.count <= 6);
        for (unsigned j = 1; j < def.count; ++j) assert(def.semitone[j] > def.semitone[j-1]);
        const auto on = e.noteOn(48, 101);
        assert(on.count == def.count);
        for (unsigned j = 0; j < def.count; ++j) assert(on.events[j].note == 48 + def.semitone[j]);
        assert(e.noteOff(48).count == def.count);
    }
}

static void test_jazz_shapes() {
    // Exact notes of the 2026-11-21 jazz shapes, and every chord name is unique.
    struct Want { ChordType t; const char* name; uint8_t n; uint8_t s[5]; };
    const Want want[] = {
        {ChordType::Dominant13Sus4, "13sus4", 5, {0,5,10,14,21}},
        {ChordType::Dominant7Flat9Sus4, "7b9sus4", 5, {0,5,7,10,13}},
        {ChordType::Dominant7Flat9Flat13, "7b9b13", 5, {0,4,10,13,20}},
        {ChordType::Dominant7Flat9Sharp11, "7b9#11", 5, {0,4,6,10,13}},
        {ChordType::Dominant9Sharp5, "9#5", 5, {0,4,8,10,14}},
        {ChordType::Dominant13Sharp11, "13#11", 5, {0,4,10,18,21}},
        {ChordType::Major13, "maj13", 5, {0,4,11,14,21}},
        {ChordType::Minor11Flat5, "m11b5", 5, {0,3,6,10,17}},
        {ChordType::MajorSixNineSharp11, "6/9#11", 5, {0,4,9,14,18}},
        {ChordType::Minor7Add11, "m7add11", 5, {0,3,7,10,17}},
        {ChordType::MajorAdd11, "add11", 4, {0,4,7,17,0}},
        {ChordType::MinorAdd11, "madd11", 4, {0,3,7,17,0}},
        {ChordType::Major7Sharp11, "maj7#11", 5, {0,4,7,11,18}},
        {ChordType::Major9Sharp11, "maj9#11", 5, {0,4,11,14,18}},
    };
    for (const Want& w : want) {
        const auto& d = kChords[static_cast<unsigned>(w.t)];
        assert(std::string(d.name) == w.name);
        assert(d.count == w.n);
        for (unsigned j = 0; j < w.n; ++j) assert(d.semitone[j] == w.s[j]);
    }
    for (unsigned a = 0; a < static_cast<unsigned>(ChordType::Count); ++a)
        for (unsigned b = a + 1; b < static_cast<unsigned>(ChordType::Count); ++b)
            assert(std::string(kChords[a].name) != kChords[b].name);
}

static uint32_t seed = 0xF00D1234u;
static uint32_t rand32() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }

static void test_randomized_note_consistency() {
    // Independent host-side state model compares every emitted MIDI message.
    // This guards against hanging notes and premature releases, not just crashes.
    ChordEngine engine;
    std::array<std::vector<uint8_t>,128> active{};
    std::array<unsigned,128> refs{};
    ChordType type = ChordType::Major9;

    auto release = [&](uint8_t key, std::vector<MidiEvent>& expected) {
        for (const auto note : active[key]) {
            assert(refs[note] >= 1);
            if (--refs[note] == 0) expected.push_back({0x80, note, 0});
        }
        active[key].clear();
    };

    for (unsigned it = 0; it < 200000; ++it) {
        uint8_t key = static_cast<uint8_t>(rand32() % 128);
        unsigned operation = rand32() % 32;
        if (operation == 0) {
            type = static_cast<ChordType>(rand32() % static_cast<unsigned>(ChordType::Count));
            engine.setChordType(type);
            continue;
        }
        if (operation == 1) {
            std::vector<MidiEvent> expected;
            for (uint16_t n = 0; n < 128; ++n) {
                if (refs[n]) expected.push_back({0x80, static_cast<uint8_t>(n), 0});
                refs[n] = 0;
            }
            for (auto& k : active) k.clear();
            std::vector<MidiEvent> got;
            engine.allNotesOff([&](MidiEvent m) { got.push_back(m); });
            assert(got.size() == expected.size());
            for (unsigned j = 0; j < got.size(); ++j) {
                assert(got[j].status == expected[j].status);
                assert(got[j].note == expected[j].note);
            }
            continue;
        }
        bool noteOn = ((operation & 1) != 0);
        auto velocity = static_cast<uint8_t>((rand32() % 127) + 1);
        std::vector<MidiEvent> expected;
        release(key, expected);
        if (noteOn) {
            const auto& def = kChords[static_cast<unsigned>(type)];
            for (uint8_t i = 0; i < def.count; ++i) {
                unsigned note = static_cast<unsigned>(key) + def.semitone[i];
                if (note > 127) continue;
                active[key].push_back(static_cast<uint8_t>(note));
                if (refs[note]++ == 0) expected.push_back({0x90, static_cast<uint8_t>(note), velocity});
            }
        }
        const MidiBatch got = noteOn ? engine.noteOn(key, velocity) : engine.noteOff(key);
        assert(got.count == expected.size());
        for (unsigned j = 0; j < got.count; ++j) {
            assert(got.events[j].status == expected[j].status);
            assert(got.events[j].note == expected[j].note);
            assert(got.events[j].velocity == expected[j].velocity);
        }
        for (unsigned n = 0; n < 128; ++n) {
            assert(engine.noteReferences(static_cast<uint8_t>(n)) == refs[n]);
        }
    }
    engine.allNotesOff([](MidiEvent){});
    for (unsigned n = 0; n < 128; ++n) assert(engine.noteReferences(static_cast<uint8_t>(n)) == 0);
}

int main() {
    test_chord_vectors();
    test_change_type_during_hold();
    test_shared_notes();
    test_retrigger_and_zero_velocity();
    test_panic_and_upper_bounds();
    test_all_chord_definitions();
    test_jazz_shapes();
    test_randomized_note_consistency();
    std::printf("PASS: 8 suites, 200,000 deterministic stress operations; engine %zu bytes; %u chords\n",
                sizeof(ChordEngine), static_cast<unsigned>(ChordType::Count));
    return 0;
}