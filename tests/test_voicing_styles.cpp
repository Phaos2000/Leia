#include "VoicingPlanner.h"
#include "SmartHarmony.h"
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
                        CHECK(v.count >= 3 && v.count <= 5);
                        for (unsigned i = 0; i < v.count; ++i) {
                            CHECK(v.notes[i] >= 36 && v.notes[i] <= 96);
                            if (i) CHECK(v.notes[i] > v.notes[i - 1]);              // strictly ascending
                            const unsigned pc = v.notes[i] % 12u;
                            CHECK(pc == bassPc || (mask & (1u << pc)));             // only chord tones + bass
                        }
                        if (style == VoicingStyle::Smooth && bass == VoicingPlanner::kNoBass) continue;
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

    // C/E close = E G C ; Open spreads; Wide lifts the upper part.
    {
        VoicedChord v{};
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major, 4, VoicingStyle::Close, 52, VoicedChord{}, 36, 96, v));
        CHECK(v.count == 3 && v.notes[0] == 52 && v.notes[1] == 55 && v.notes[2] == 60);
        VoicedChord o{};
        CHECK(VoicingPlanner::planStyled(0, ChordType::Major7, 0xFF, VoicingStyle::Open, 48, VoicedChord{}, 36, 96, o));
        CHECK(o.count == 4 && o.notes[0] == 48 && o.notes[1] == 55 && o.notes[2] == 59 && o.notes[3] == 64);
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
