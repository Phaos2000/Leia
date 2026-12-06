#include "VoicingPlanner.h"
#include "SmartHarmony.h"
#include <initializer_list>
#include <stdio.h>
using namespace mpk225;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static bool same(const VoicedChord& a, const VoicedChord& b) {
    if (a.count != b.count) return false;
    for (unsigned i = 0; i < a.count; ++i) if (a.notes[i] != b.notes[i]) return false;
    return true;
}

static unsigned span(const VoicedChord& v) { return static_cast<unsigned>(v.notes[v.count - 1]) - v.notes[0]; }

int main() {
    const unsigned kTypes = static_cast<unsigned>(ChordType::Count);
    const unsigned kStyles = static_cast<unsigned>(VoicingStyle::Count);
    unsigned checked = 0;
    VoicedChord prev{};
    prev.count = 4;
    prev.notes[0] = 48; prev.notes[1] = 64; prev.notes[2] = 67; prev.notes[3] = 71;

    for (unsigned root = 0; root < 12; ++root)
        for (unsigned t = 0; t < kTypes; ++t) {
            const ChordType type = static_cast<ChordType>(t);
            const uint16_t mask = SmartHarmony::voicingMask(static_cast<uint8_t>(root), type);
            for (unsigned b = 0; b <= 12; ++b) {
                const uint8_t bass = b == 12 ? VoicingPlanner::kNoBass : static_cast<uint8_t>(b);
                const uint8_t bassPc = b == 12 ? static_cast<uint8_t>(root) : static_cast<uint8_t>(b);
                for (unsigned st = 0; st < kStyles; ++st)
                    for (unsigned withPrev = 0; withPrev < 2; ++withPrev) {
                        const VoicingStyle style = static_cast<VoicingStyle>(st);
                        const VoicedChord& p = withPrev ? prev : VoicedChord{};
                        VoicedChord v{};
                        const bool ok = VoicingPlanner::planStyled(static_cast<uint8_t>(root), type, bass, style,
                                                                   48, p, 36, 96, v);
                        if (!ok) printf("no voicing root=%u type=%u bass=%u style=%u prev=%u\n", root, t, b, st, withPrev);
                        CHECK(ok);
                        if (!ok) continue;
                        ++checked;
                        CHECK(v.count >= 3 && v.count <= 6);
                        for (unsigned i = 0; i < v.count; ++i) {
                            CHECK(v.notes[i] >= 36 && v.notes[i] <= 96);
                            if (i) CHECK(v.notes[i] > v.notes[i - 1]);              // strictly ascending
                            const unsigned pc = v.notes[i] % 12u;
                            const bool added13 = style == VoicingStyle::Rootless && pc == (root + 9u) % 12u;
                            CHECK(pc == bassPc || (mask & (1u << pc)) || added13);  // only chord tones + bass
                        }
                        if (style == VoicingStyle::Smooth && bass == VoicingPlanner::kNoBass) continue;
                        if (style == VoicingStyle::Rootless && bassPc == root) {           // no slash bass
                            if (kChords[t].count >= 4)                                // the root is left out
                                for (unsigned i = 0; i < v.count; ++i) CHECK(v.notes[i] % 12u != root);
                            if (!withPrev) CHECK(v.notes[0] >= 42 && v.notes[0] <= 54);
                            continue;
                        }
                        CHECK(v.notes[0] % 12u == bassPc);                          // forced bass is lowest
                        CHECK(v.notes[0] >= 42 && v.notes[0] <= 54);                // nearest octave to 48
                        if (style == VoicingStyle::Close) CHECK(span(v) <= 12);
                        if (style == VoicingStyle::Wide) CHECK(v.notes[1] >= v.notes[0] + 12);
                    }
            }
        }
    printf("voicing styles: %u voicings checked\n", checked);

    // Smooth with the root in the bass is exactly the original planner.
    for (unsigned t = 0; t < kTypes; ++t) {
        VoicedChord a{}, b{};
        const bool okA = VoicingPlanner::plan(5, static_cast<ChordType>(t), prev, 48, 96, a);
        const bool okB = VoicingPlanner::planStyled(5, static_cast<ChordType>(t), VoicingPlanner::kNoBass,
                                                    VoicingStyle::Smooth, 60, prev, 48, 96, b);
        CHECK(okA == okB && same(a, b));
    }

    // C/E close = E G C ; Open is drop-2-and-4; Wide lifts the upper part.
    {
        VoicedChord v{};
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major, 4, VoicingStyle::Close, 52, VoicedChord{}, 36, 96, v));
        CHECK(v.count == 3 && v.notes[0] == 52 && v.notes[1] == 55 && v.notes[2] == 60);
        VoicedChord o{};
        // Cmaj7 close C E G B: the 2nd (G) and 4th (C) from the top drop an octave = C3 G3 E4 B4.
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major7, 0xFF, VoicingStyle::Open, 48, VoicedChord{}, 36, 96, o));
        CHECK(o.count == 4 && o.notes[0] == 48 && o.notes[1] == 55 && o.notes[2] == 64 && o.notes[3] == 71);
        // C major in four parts, C doubled on top: C3 G3 E4 C5.
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major, 0xFF, VoicingStyle::Open, 48, VoicedChord{}, 36, 96, o));
        CHECK(o.count == 4 && o.notes[0] == 48 && o.notes[1] == 55 && o.notes[2] == 64 && o.notes[3] == 72);
        // C7/E: E3 Bb3 G4 C5 (the bass is the 4th note from the top of E G Bb C).
        CHECK(VoicingPlanner::planStyled(0, ChordType::Dominant7, 4, VoicingStyle::Open, 52, VoicedChord{}, 36, 96, o));
        CHECK(o.count == 4 && o.notes[0] == 52 && o.notes[1] == 58 && o.notes[2] == 67 && o.notes[3] == 72);
        // C9: C3 under E G Bb D dropped 2 and 4 = C3 E3 Bb3 G4 D5 (the 9th well above the bass).
        CHECK(VoicingPlanner::planStyled(0, ChordType::Dominant9, 0xFF, VoicingStyle::Open, 48, VoicedChord{}, 36, 96, o));
        CHECK(o.count == 5 && o.notes[0] == 48 && o.notes[1] == 52 && o.notes[2] == 58 && o.notes[3] == 67 &&
              o.notes[4] == 74);
        // Cadd11: C3 F3 E4 G4 breaks the tensions rule and, lifted, is Wide's C3 E4 F4 G4;
        // C3 G3 E4 F4 is Drop-2's, so Open keeps E low: C3 E3 F4 G4.
        CHECK(VoicingPlanner::planStyled(0, ChordType::MajorAdd11, 0xFF, VoicingStyle::Open, 48, VoicedChord{}, 36, 96, o));
        CHECK(o.count == 4 && o.notes[0] == 48 && o.notes[1] == 52 && o.notes[2] == 65 && o.notes[3] == 67);
        VoicedChord w{};
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major7, 0xFF, VoicingStyle::Wide, 48, VoicedChord{}, 36, 96, w));
        CHECK(w.count == 4 && w.notes[0] == 48 && w.notes[1] == 64 && w.notes[2] == 67 && w.notes[3] == 71);
    }

    // D7/F#: bass F# nearest the target; a tie goes to the lower octave.
    {
        VoicedChord v{};
        CHECK(VoicingPlanner::planStyled(2, ChordType::Dominant7, 6, VoicingStyle::Close, 60, VoicedChord{}, 36, 96, v));
        CHECK(v.notes[0] == 54);
        CHECK(VoicingPlanner::planStyled(2, ChordType::Dominant7, 6, VoicingStyle::Close, 63, VoicedChord{}, 36, 96, v));
        CHECK(v.notes[0] == 66);
    }

    // Foreign bass under a five-note chord drops the fifth: C9/F# = F# C E Bb D.
    {
        VoicedChord v{};
        CHECK(VoicingPlanner::planStyled(0, ChordType::Dominant9, 6, VoicingStyle::Close, 54, VoicedChord{}, 36, 96, v));
        CHECK(v.count == 5 && v.notes[0] == 54);
        for (unsigned i = 0; i < v.count; ++i) CHECK(v.notes[i] % 12u != 7u);
    }

    // Smooth keeps the bass and moves the upper voices less than Close does.
    {
        VoicedChord from{};
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major7, 0, VoicingStyle::Smooth, 48, VoicedChord{}, 36, 96, from));
        unsigned smoothTotal = 0, closeTotal = 0;
        for (unsigned root = 0; root < 12; ++root) {
            VoicedChord s{}, c{};
            CHECK(VoicingPlanner::planStyled(static_cast<uint8_t>(root), ChordType::Minor7,
                                             static_cast<uint8_t>(root), VoicingStyle::Smooth, 48, from, 36, 96, s));
            CHECK(VoicingPlanner::planStyled(static_cast<uint8_t>(root), ChordType::Minor7,
                                             static_cast<uint8_t>(root), VoicingStyle::Close, 48, from, 36, 96, c));
            CHECK(s.notes[0] == c.notes[0]);
            CHECK(s.movement <= c.movement);
            smoothTotal += s.movement;
            closeTotal += c.movement;
        }
        CHECK(smoothTotal < closeTotal);
    }

    // Exact notes for the new styles (bass target C3 = 48 unless noted).
    auto notesAre = [](const VoicedChord& v, std::initializer_list<unsigned> want) {
        if (v.count != want.size()) return false;
        unsigned i = 0;
        for (unsigned n : want) if (v.notes[i++] != n) return false;
        return true;
    };
    {
        const VoicedChord none{};
        VoicedChord v{};
        // Drop-2: Cmaj7 = C3 G3 B3 E4.
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major7, 0xFF, VoicingStyle::Drop2, 48, none, 36, 96, v));
        CHECK(notesAre(v, {48, 55, 59, 64}));
        // Drop-2: C9 = C3 E3 Bb3 D4 G4 (drop-2 of Bb D E G; the 9th a 9th above the bass).
        CHECK(VoicingPlanner::planStyled(0, ChordType::Dominant9, 0xFF, VoicingStyle::Drop2, 48, none, 36, 96, v));
        CHECK(notesAre(v, {48, 52, 58, 62, 67}));
        // Drop-2: G13 = G2 B2 F3 A3 E4.
        CHECK(VoicingPlanner::planStyled(7, ChordType::Dominant13, 0xFF, VoicingStyle::Drop2, 48, none, 36, 96, v));
        CHECK(notesAre(v, {43, 47, 53, 57, 64}));
        // Drop-2 lifts a low tension: Cmadd11 = C3 G3 Eb4 F4, not C3 F3 G3 Eb4.
        CHECK(VoicingPlanner::planStyled(0, ChordType::MinorAdd11, 0xFF, VoicingStyle::Drop2, 48, none, 36, 96, v));
        CHECK(notesAre(v, {48, 55, 63, 65}));

        // Rootless C9: form B Bb2 D3 E3 A3 near C3; form A E3 A3 Bb3 D4 near G3 (13 replaces the 5).
        CHECK(VoicingPlanner::planStyled(0, ChordType::Dominant9, 0xFF, VoicingStyle::Rootless, 48, none, 36, 96, v));
        CHECK(notesAre(v, {46, 50, 52, 57}) && v.inversion == 1);
        CHECK(VoicingPlanner::planStyled(0, ChordType::Dominant9, 0xFF, VoicingStyle::Rootless, 55, none, 36, 96, v));
        CHECK(notesAre(v, {52, 57, 58, 62}) && v.inversion == 0);
        // Rootless Cmaj7: B2 E3 G3 near C3, E3 G3 B3 near G3.
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major7, 0xFF, VoicingStyle::Rootless, 48, none, 36, 96, v));
        CHECK(notesAre(v, {47, 52, 55}));
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major7, 0xFF, VoicingStyle::Rootless, 55, none, 36, 96, v));
        CHECK(notesAre(v, {52, 55, 59}));
        // Rootless G13: A form B2 E3 F3 A3 near C3, B form F3 A3 B3 E4 near G3.
        CHECK(VoicingPlanner::planStyled(7, ChordType::Dominant13, 0xFF, VoicingStyle::Rootless, 48, none, 36, 96, v));
        CHECK(notesAre(v, {47, 52, 53, 57}) && v.inversion == 0);
        CHECK(VoicingPlanner::planStyled(7, ChordType::Dominant13, 0xFF, VoicingStyle::Rootless, 55, none, 36, 96, v));
        CHECK(notesAre(v, {53, 57, 59, 64}) && v.inversion == 1);
        // ii-V-I with voice leading: Dm9 (B) -> G13 (A) -> Cmaj9 (B), small steps.
        VoicedChord a{}, b{}, c{};
        CHECK(VoicingPlanner::planStyled(2, ChordType::Minor9, 0xFF, VoicingStyle::Rootless, 50, none, 36, 96, a));
        CHECK(notesAre(a, {48, 52, 53, 57}));
        CHECK(VoicingPlanner::planStyled(7, ChordType::Dominant13, 0xFF, VoicingStyle::Rootless, 55, a, 36, 96, b));
        CHECK(notesAre(b, {47, 52, 53, 57}) && b.movement == 1);
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major9, 0xFF, VoicingStyle::Rootless, 48, b, 36, 96, c));
        CHECK(notesAre(c, {47, 50, 52, 55}) && c.movement == 5);
        // Rootless with a slash bass keeps the bass: C9/E = E3 under A Bb D, no C.
        CHECK(VoicingPlanner::planStyled(0, ChordType::Dominant9, 4, VoicingStyle::Rootless, 52, none, 36, 96, v));
        CHECK(v.notes[0] == 52);
        for (unsigned i = 0; i < v.count; ++i) CHECK(v.notes[i] % 12u != 0u);
        // A triad has too few notes without its root: Rootless falls back to Close.
        VoicedChord close{};
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major, 0xFF, VoicingStyle::Rootless, 48, none, 36, 96, v));
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major, 0xFF, VoicingStyle::Close, 48, none, 36, 96, close));
        CHECK(same(v, close));
        // Close is unchanged by the tensions rule: C9 close = C3 D3 E3 G3 Bb3.
        CHECK(VoicingPlanner::planStyled(0, ChordType::Dominant9, 0xFF, VoicingStyle::Close, 48, none, 36, 96, v));
        CHECK(notesAre(v, {48, 50, 52, 55, 58}));
    }

    // Q203: on every four-note chord the five fixed shapes (Close, Open, Wide, Drop2,
    // Rootless) give five different sets of notes, root in the bass and a slash bass
    // alike, with and without a chord before. Two exceptions, by design: Rootless on a
    // slash chord keeps only two notes besides root and bass, so it is Close; and voice
    // leading (Smooth) follows the chord before, so it may land on a fixed shape's notes
    // (counted and printed, not a failure).
    {
        unsigned fourNote = 0, smoothSame = 0;
        for (unsigned t = 0; t < kTypes; ++t) {
            if (kChords[t].count != 4) continue;
            for (unsigned root = 0; root < 12; ++root)
                for (unsigned b = 0; b < 2; ++b)
                    for (unsigned withPrev = 0; withPrev < 2; ++withPrev) {
                        const uint8_t bass = b ? static_cast<uint8_t>((root + kChords[t].semitone[1]) % 12u)
                                               : VoicingPlanner::kNoBass;
                        const VoicedChord& p = withPrev ? prev : VoicedChord{};
                        VoicedChord v[kStyles]{};
                        for (unsigned st = 0; st < kStyles; ++st)
                            CHECK(VoicingPlanner::planStyled(static_cast<uint8_t>(root), static_cast<ChordType>(t), bass,
                                                             static_cast<VoicingStyle>(st), 48, p, 36, 96, v[st]));
                        const unsigned original = static_cast<unsigned>(VoicingStyle::Original);
                        if (b) CHECK(same(v[0], v[original]));
                        else {
                            CHECK(v[original].count == kChords[t].count);
                            CHECK(v[original].notes[0] % 12u == root);
                            for (unsigned i = 0; i < v[original].count; ++i)
                                CHECK(v[original].notes[i] == v[original].notes[0] + kChords[t].semitone[i]);
                        }
                        for (unsigned x = 0; x < original; ++x)
                            for (unsigned y = x + 1; y < original; ++y) {
                                const unsigned smooth = static_cast<unsigned>(VoicingStyle::Smooth);
                                const unsigned rootless = static_cast<unsigned>(VoicingStyle::Rootless);
                                if (x == smooth || y == smooth) {
                                    if (same(v[x], v[y])) ++smoothSame;
                                    continue;
                                }
                                if (b && y == rootless) {          // falls back to Close
                                    CHECK(same(v[0], v[rootless]));
                                    continue;
                                }
                                if (same(v[x], v[y]))
                                    printf("same notes type=%s root=%u slash=%u prev=%u styles %u %u\n", kChords[t].name,
                                           root, b, withPrev, x, y);
                                CHECK(!same(v[x], v[y]));
                            }
                        ++fourNote;
                    }
        }
        CHECK(fourNote > 0);
        printf("voicing styles: %u four-note cases, fixed shapes all different; voice leading matched a fixed shape %u times\n",
               fourNote, smoothSame);
    }

    // ORIGINAL: every defined chord, every root and every MIDI target.
    {
        unsigned originalChecks = 0;
        for (unsigned t = 0; t < kTypes; ++t)
            for (unsigned root = 0; root < 12; ++root)
                for (unsigned target = 0; target < 128; ++target) {
                    VoicedChord v{};
                    const auto& d = kChords[t];
                    CHECK(VoicingPlanner::planStyled(root, static_cast<ChordType>(t), VoicingPlanner::kNoBass, VoicingStyle::Original, target, VoicedChord{}, 0, 127, v));
                    CHECK(v.count == d.count && v.notes[0] % 12u == root);
                    for (unsigned i = 0; i < v.count && i < d.count; ++i)
                        CHECK(v.notes[i] == v.notes[0] + d.semitone[i] && v.notes[i] <= 127);
                    ++originalChecks;
                }
        printf("ORIGINAL: %u exact interval cases\n", originalChecks);
    }

    // Invalid input and impossible ranges leave the output untouched.
    {
        VoicedChord v{};
        v.count = 1;
        v.notes[0] = 99;
        CHECK(!VoicingPlanner::planStyled(12, ChordType::Major, 0, VoicingStyle::Close, 60, VoicedChord{}, 36, 96, v));
        CHECK(!VoicingPlanner::planStyled(0, ChordType::Count, 0, VoicingStyle::Close, 60, VoicedChord{}, 36, 96, v));
        CHECK(!VoicingPlanner::planStyled(0, ChordType::Major, 12, VoicingStyle::Close, 60, VoicedChord{}, 36, 96, v));
        CHECK(!VoicingPlanner::planStyled(0, ChordType::Major, 0, VoicingStyle::Count, 60, VoicedChord{}, 36, 96, v));
        CHECK(!VoicingPlanner::planStyled(0, ChordType::Major, 0, VoicingStyle::Close, 60, VoicedChord{}, 96, 36, v));
        CHECK(!VoicingPlanner::planStyled(0, ChordType::Major9, 0, VoicingStyle::Wide, 60, VoicedChord{}, 60, 70, v));
        CHECK(v.count == 1 && v.notes[0] == 99);
    }

    if (failures) { printf("voicing styles: %d failures\n", failures); return 1; }
    printf("voicing styles: ok\n");
    return 0;
}
