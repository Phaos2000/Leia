#pragma once
// SMART chord map: for each of the 12 pitch classes, an ordered list of
// chord candidates whose BASS is that key, plus a default and a stored
// per-key choice. No allocation, no library calls, bounded loops only.
//
// Musical honesty: the lists are RULE-BASED. A candidate on a scale key is
// any library chord whose voiced pitch classes fit the scale; "spice" on an
// off-scale key comes from a fixed table of standard moves (borrowed from the
// parallel major/minor, secondary dominants, Neapolitan, tritone substitute,
// diminished passing chords). Nothing here infers what the music is doing.
// With a lead-to target set, each key also lists the chords that lead into
// that scale degree (secondary dominant, tritone substitute, leading
// diminished seventh) when the key is their root or bass. Off by default.
#include "ChordEngine.h"
#include "SmartHarmony.h"
#include <stddef.h>
#include <stdint.h>

namespace mpk225 {

enum class ChordColour : uint8_t { Triads, Sevenths, Ninths, Lush, Count };
enum class ChordRange : uint8_t { InKey, InKeyPlusSpice, Anything, Count };
enum class KeyLayout : uint8_t { Chromatic, Degrees, Count };
enum class CandidateKind : uint8_t { Root, Slash, Spice, Other, Lead };
enum class SpiceTag : uint8_t {
    None, Borrowed, Secondary, Neapolitan, TritoneSub, Passing, Fallback
};

struct ChordCandidate {
    uint8_t root = 0;              // pitch class 0..11
    uint8_t bass = 0;              // pitch class 0..11 (equals root when not a slash chord)
    ChordType type = ChordType::Major;
    CandidateKind kind = CandidateKind::Root;
    SpiceTag tag = SpiceTag::None;
    uint16_t mask = 0;             // voiced pitch classes, cached for de-duplication
};

struct SmartChordSettings {
    uint8_t tonic = 0;
    ScaleMode scale = ScaleMode::Major;
    ChordColour colour = ChordColour::Sevenths;
    ChordRange range = ChordRange::InKeyPlusSpice;
    uint8_t target = 0xFF;         // lead-to scale degree 0..9 (I..X), 0xFF = off
};

inline constexpr uint8_t kNoLeadTarget = 0xFF;
inline constexpr unsigned kMaxLeadTarget = 10;  // degrees I..X

// Stored relative to the BASS, and indexed by scale degree (key - tonic), so a
// tonic change transposes every choice without touching it.
struct StoredChordChoice {
    bool custom = false;
    ChordType type = ChordType::Major;
    uint8_t rootOffset = 0;        // (root - bass) mod 12
};

// Root-position order on a scale key: triads -> 7ths -> 9ths -> 11/13 ->
// sus/quartal/power -> 6ths -> altered. Every shape exactly once.
inline constexpr ChordType kSmartRootOrder[] = {
    ChordType::Major, ChordType::Minor, ChordType::Diminished, ChordType::Augmented,
    ChordType::Major7, ChordType::Minor7, ChordType::Dominant7, ChordType::HalfDiminished7,
    ChordType::Diminished7, ChordType::MinorMajor7,
    ChordType::Major9, ChordType::Minor9, ChordType::Dominant9, ChordType::MajorAdd9,
    ChordType::MinorAdd9, ChordType::MinorMajor9, ChordType::Minor9Flat5,
    ChordType::MajorAdd11, ChordType::MinorAdd11, ChordType::Minor7Add11,
    ChordType::Minor11, ChordType::Major7Sharp11, ChordType::Major9Sharp11,
    ChordType::Dominant9Sharp11, ChordType::Dominant13, ChordType::Major13, ChordType::Minor13,
    ChordType::Minor9Sharp11, ChordType::Minor11Flat5, ChordType::Dominant7Sharp11,
    ChordType::Dominant13Sharp11,
    ChordType::Sus2, ChordType::Sus4, ChordType::Dominant7Sus4, ChordType::Dominant9Sus4,
    ChordType::Dominant13Sus4, ChordType::Sus4Add9, ChordType::Major7Sus2, ChordType::Major7Sus4,
    ChordType::Quartal, ChordType::Power5,
    ChordType::Major6, ChordType::Minor6, ChordType::MajorSixNine, ChordType::MinorSixNine,
    ChordType::MajorSixNineSharp11,
    ChordType::DominantFlat9, ChordType::DominantSharp9, ChordType::Minor7Flat9,
    ChordType::Dominant7Flat5, ChordType::Dominant7Sharp5, ChordType::Major7Flat5,
    ChordType::Major7Sharp5, ChordType::Dominant7Flat13, ChordType::Dominant13Flat9,
    ChordType::Dominant13Sharp9, ChordType::Dominant7Sharp9Flat13, ChordType::DiminishedMajor7,
    ChordType::Dominant7Flat9Sus4, ChordType::Dominant7Flat9Flat13, ChordType::Dominant7Flat9Sharp11,
    ChordType::Dominant9Sharp5,
    ChordType::MajorFlat5, ChordType::MajorAdd4No5,
    ChordType::Sus2Flat5, ChordType::Sus4Flat5,
    ChordType::KennyBarronMinor11, ChordType::Resonance,
    ChordType::Dominant13Add11, ChordType::SixNoteFourths,
    ChordType::SoWhat, ChordType::Major6Sharp11, ChordType::LauridsenAddedSecond,
};
static_assert(sizeof(kSmartRootOrder) / sizeof(kSmartRootOrder[0]) ==
              static_cast<unsigned>(ChordType::Count), "Root order must list every shape");

// Inversions / slash chords use common shapes only, to keep lists musical.
inline constexpr ChordType kSlashTypes[] = {
    ChordType::Major, ChordType::Minor, ChordType::Diminished, ChordType::Augmented,
    ChordType::Sus2, ChordType::Sus4, ChordType::Major7, ChordType::Minor7,
    ChordType::Dominant7, ChordType::HalfDiminished7, ChordType::Diminished7,
    ChordType::Major6, ChordType::Minor6, ChordType::MajorAdd9, ChordType::Major9,
    ChordType::Minor9, ChordType::Dominant9,
};

// EXTENSIONS levels (ChordColour in code). The default chord of a scale key is the first shape of the
// chosen level that fits the scale, falling back to lower levels.
inline constexpr uint8_t kColourStart[] = {0, 8, 16, 24, 32};
inline constexpr ChordType kColourTypes[] = {
    // Triads
    ChordType::Major, ChordType::Minor, ChordType::Diminished, ChordType::Augmented,
    ChordType::Sus4, ChordType::Sus2, ChordType::Power5, ChordType::Quartal,
    // 7ths
    ChordType::Major7, ChordType::Minor7, ChordType::Dominant7, ChordType::HalfDiminished7,
    ChordType::Diminished7, ChordType::MinorMajor7, ChordType::Major7Sharp5,
    ChordType::Dominant7Sus4,
    // 9ths
    ChordType::Major9, ChordType::Minor9, ChordType::Dominant9, ChordType::MinorMajor9,
    ChordType::Minor9Flat5, ChordType::DominantFlat9, ChordType::MajorAdd9,
    ChordType::MinorAdd9,
    // 11ths & 13ths (and 6-9)
    ChordType::Major9Sharp11, ChordType::Minor11, ChordType::Dominant13,
    ChordType::Dominant9Sharp11, ChordType::Minor13, ChordType::Minor9Sharp11,
    ChordType::MajorSixNine, ChordType::MinorSixNine,
};
static_assert(sizeof(kColourStart) == static_cast<unsigned>(ChordColour::Count) + 1,
              "Colour table mismatch");
static_assert(sizeof(kColourTypes) / sizeof(kColourTypes[0]) == 32, "Colour table size");

class SmartChordMap {
public:
    static constexpr size_t kMaxCandidates = 128;
    static constexpr size_t kMaxSpice = 40;

    struct Selection {
        ChordCandidate chord{};
        uint8_t index = 0;          // 0-based position in the key's list
        uint8_t count = 0;          // list length
        uint8_t key = 0;            // pitch class whose list was used (after In-key snap)
        bool custom = false;        // a stored choice is in effect
        bool choiceMissing = false; // a stored choice exists but is not offered now
    };

    // ---- pure helpers -------------------------------------------------------
    static bool valid(const SmartChordSettings& s) {
        return s.tonic < 12 &&
               static_cast<unsigned>(s.scale) < static_cast<unsigned>(ScaleMode::Count) &&
               static_cast<unsigned>(s.colour) < static_cast<unsigned>(ChordColour::Count) &&
               static_cast<unsigned>(s.range) < static_cast<unsigned>(ChordRange::Count) &&
               (s.target == kNoLeadTarget || s.target < kMaxLeadTarget);
    }
    static uint16_t scaleMask(const SmartChordSettings& s) {
        return SmartHarmony::scaleMask(s.tonic, s.scale);
    }
    static bool fits(uint16_t chordMask, uint16_t scale) {
        return (chordMask & static_cast<uint16_t>(~scale) & 0xFFFu) == 0;
    }
    static uint8_t degreeOf(const SmartChordSettings& s, uint8_t keyPc) {
        return static_cast<uint8_t>((keyPc + 12u - s.tonic % 12u) % 12u);
    }

    // First shape of `colour` (then lower levels) built on root that fits.
    static bool diatonicType(uint16_t absoluteScale, uint8_t root, ChordColour colour,
                             ChordType& out) {
        if (root > 11) return false;
        unsigned level = static_cast<unsigned>(colour);
        if (level >= static_cast<unsigned>(ChordColour::Count)) return false;
        for (;;) {
            for (unsigned i = kColourStart[level]; i < kColourStart[level + 1]; ++i) {
                if (fits(SmartHarmony::voicingMask(root, kColourTypes[i]), absoluteScale)) {
                    out = kColourTypes[i];
                    return true;
                }
            }
            if (level == 0) {
                constexpr ChordType extra[] = {
                    ChordType::MajorFlat5, ChordType::MajorAdd4No5,
                    ChordType::Sus2Flat5, ChordType::Sus4Flat5
                };
                for (const ChordType t : extra) {
                    if (fits(SmartHarmony::voicingMask(root, t), absoluteScale)) {
                        out = t;
                        return true;
                    }
                }
                return false;
            }
            --level;
        }
    }

    // M75: stack thirds against the actual scale, preferring a perfect fifth.
    static uint16_t thirdStackMask(uint16_t scale, uint8_t root, unsigned count) {
        if (root > 11 || !(scale & (1u << root))) return 0;
        uint16_t mask = static_cast<uint16_t>(1u << root);
        unsigned prev = 0;
        for (unsigned voice = 1; voice < count; ++voice) {
            unsigned best = 0, cost = 999;
            if (voice == 2 && prev < 7 && (scale & (1u << ((root+7)%12)))) best = 7;
            else for (unsigned p = prev+1; p <= prev+12; ++p) {
                const unsigned bit = 1u << ((root+p)%12);
                if (!(scale & bit) || (mask & bit)) continue;
                const unsigned d = p-prev;
                const unsigned a = d > 3 ? d-3 : 3-d;
                const unsigned b = d > 4 ? d-4 : 4-d;
                const unsigned score = 16*(a < b ? a : b)+b;
                if (score < cost) { cost = score; best = p; }
            }
            if (!best) break;
            mask |= static_cast<uint16_t>(1u << ((root+best)%12));
            prev = best;
        }
        return mask;
    }

    static bool diatonicType(const SmartChordSettings& s, uint8_t root, ChordColour colour, ChordType& out) {
        const uint16_t scale = scaleMask(s);
        const unsigned size = SmartHarmony::bitCount(scale);
        if (static_cast<unsigned>(s.scale) < 12 || size == 7 || size == 12)
            return diatonicType(scale,root,colour,out);
        if (root > 11 || !(scale & (1u << root))) return false;
        const unsigned level = static_cast<unsigned>(colour);
        if (level >= static_cast<unsigned>(ChordColour::Count)) return false;
        const uint16_t core = thirdStackMask(scale,root,3);
        const uint16_t target = thirdStackMask(scale,root,level+3);
        const unsigned wanted = SmartHarmony::bitCount(target);
        unsigned best = 99999;
        bool found = false;
        for (const ChordType t : kSmartRootOrder) {
            const uint16_t m = SmartHarmony::voicingMask(root,t);
            const unsigned count = SmartHarmony::bitCount(m);
            if (!fits(m,scale) || count < 3 || count > wanted) continue;
            const unsigned score = 100u*SmartHarmony::bitCount(static_cast<uint16_t>(core & ~m))
                + 12u*SmartHarmony::bitCount(static_cast<uint16_t>(target & ~m))
                + 8u*SmartHarmony::bitCount(static_cast<uint16_t>(m & ~target));
            if (score < best) { best = score; out = t; found = true; }
            if (score == 0) break;
        }
        return found || diatonicType(scale,root,colour,out);
    }

    // In-key range: an off-scale key uses the nearest scale key's list (ties down).
    static uint8_t effectiveKey(const SmartChordSettings& s, uint8_t keyPc) {
        keyPc = static_cast<uint8_t>(keyPc % 12u);
        if (s.range != ChordRange::InKey) return keyPc;
        const uint16_t scale = scaleMask(s);
        if (!scale || (scale & (1u << keyPc))) return keyPc;
        for (unsigned d = 1; d <= 6; ++d) {
            const unsigned down = (keyPc + 12u - d) % 12u, up = (keyPc + d) % 12u;
            if (scale & (1u << down)) return static_cast<uint8_t>(down);
            if (scale & (1u << up)) return static_cast<uint8_t>(up);
        }
        return keyPc;
    }

    // The whole spice table for a context, in order: borrowed, secondary
    // dominants, Neapolitan / tritone substitute, diminished passing chords.
    static size_t spiceTable(const SmartChordSettings& s, ChordCandidate* out, size_t capacity) {
        if (!valid(s) || !out || s.scale == ScaleMode::Chromatic) return 0;
        Builder b{out, capacity, 0};
        const uint16_t scale = scaleMask(s);
        const bool majorLike = (kScaleMasks[static_cast<unsigned>(s.scale)] & (1u << 4)) != 0;
        const uint16_t parallel = SmartHarmony::scaleMask(
            s.tonic, majorLike ? ScaleMode::NaturalMinor : ScaleMode::Major);
        for (unsigned d = 0; d < 12; ++d) {           // borrowed
            const uint8_t p = static_cast<uint8_t>((s.tonic + d) % 12u);
            ChordType t = ChordType::Major;
            if (!(parallel & (1u << p)) || !diatonicType(parallel, p, s.colour, t)) continue;
            if (!fits(SmartHarmony::voicingMask(p, t), scale))
                b.add(p, p, t, CandidateKind::Spice, SpiceTag::Borrowed);
        }
        for (unsigned d = 0; d < 12; ++d) {           // secondary dominants
            const uint8_t x = static_cast<uint8_t>((s.tonic + d) % 12u);
            if (!resolvesTo(s, x)) continue;
            const uint8_t r = static_cast<uint8_t>((x + 7u) % 12u);
            if (fits(SmartHarmony::voicingMask(r, ChordType::Dominant7), scale)) continue;
            b.add(r, r, ChordType::Dominant7, CandidateKind::Spice, SpiceTag::Secondary);
            b.add(r, static_cast<uint8_t>((r + 4u) % 12u), ChordType::Dominant7,
                  CandidateKind::Spice, SpiceTag::Secondary);
        }
        const uint8_t n = static_cast<uint8_t>((s.tonic + 1u) % 12u);
        const ChordType neapolitan =
            s.colour == ChordColour::Triads ? ChordType::Major : ChordType::Major7;
        if (!fits(SmartHarmony::voicingMask(n, neapolitan), scale))
            b.add(n, n, neapolitan, CandidateKind::Spice, SpiceTag::Neapolitan);
        if (!fits(SmartHarmony::voicingMask(n, ChordType::Dominant7), scale))
            b.add(n, n, ChordType::Dominant7, CandidateKind::Spice, SpiceTag::TritoneSub);
        for (unsigned d = 0; d < 12; ++d) {           // diminished passing chords
            const uint8_t x = static_cast<uint8_t>((s.tonic + d) % 12u);
            if (!resolvesTo(s, x)) continue;
            const uint8_t r = static_cast<uint8_t>((x + 11u) % 12u);
            if (!fits(SmartHarmony::voicingMask(r, ChordType::Diminished7), scale))
                b.add(r, r, ChordType::Diminished7, CandidateKind::Spice, SpiceTag::Passing);
        }
        return b.n;
    }

    // Pitch class of scale degree `degree` (0 = the tonic), or 0xFF when the scale has
    // no such degree. The chromatic scale has no degrees.
    static uint8_t degreePc(const SmartChordSettings& s, unsigned degree) {
        if (!valid(s) || s.scale == ScaleMode::Chromatic) return 0xFF;
        const uint16_t scale = scaleMask(s);
        unsigned seen = 0;
        for (unsigned d = 0; d < 12; ++d) {
            const uint8_t pc = static_cast<uint8_t>((s.tonic + d) % 12u);
            if (!(scale & (1u << pc))) continue;
            if (seen == degree) return pc;
            ++seen;
        }
        return 0xFF;
    }
    static uint8_t leadTargetPc(const SmartChordSettings& s) {
        return s.target == kNoLeadTarget ? 0xFF : degreePc(s, s.target);
    }
    // Whether LEAD TO offers this degree: only a step whose own triad is major or minor can be led
    // into (a diminished, augmented, sus or quartal chord is not a target), the rule the spice table uses.
    static bool leadTargetOffered(const SmartChordSettings& s, unsigned degree) {
        const uint8_t pc = degreePc(s, degree);
        return pc <= 11 && resolvesTo(s, pc);
    }

    // Chords that lead into the target and have their root or bass on keyPc, in a fixed
    // order: V7/x, V9/x (V7b9/x for a minor or diminished target), subV7/x, vii°7/x.
    // Bass may be any tone of the four-note core (root, 3rd, 5th, 7th). None when off.
    static size_t leadChords(const SmartChordSettings& s, uint8_t keyPc, ChordCandidate* out, size_t capacity) {
        const uint8_t x = leadTargetPc(s);
        if (x > 11 || keyPc > 11 || !out) return 0;
        ChordType triad = ChordType::Major;
        const bool darkTarget = diatonicType(s, x, ChordColour::Triads, triad) &&
                                triad != ChordType::Major && triad != ChordType::Augmented;
        struct Lead { uint8_t up; ChordType type; ChordType core; SpiceTag tag; };
        const Lead leads[] = {
            {7, ChordType::Dominant7, ChordType::Dominant7, SpiceTag::Secondary},
            {7, darkTarget ? ChordType::DominantFlat9 : ChordType::Dominant9, ChordType::Dominant7, SpiceTag::Secondary},
            {1, ChordType::Dominant7, ChordType::Dominant7, SpiceTag::TritoneSub},
            {11, ChordType::Diminished7, ChordType::Diminished7, SpiceTag::Passing},
        };
        Builder b{out, capacity, 0};
        for (const Lead& l : leads) {
            const uint8_t r = static_cast<uint8_t>((x + l.up) % 12u);
            if (SmartHarmony::voicingMask(r, l.core) & (1u << keyPc))
                b.add(r, keyPc, l.type, CandidateKind::Lead, l.tag);
        }
        return b.n;
    }

    // Candidate list for one key (pass effectiveKey() for In-key snapping).
    static size_t build(const SmartChordSettings& s, uint8_t keyPc,
                        ChordCandidate* out, size_t capacity) {
        if (!valid(s) || !out || capacity == 0 || keyPc > 11) return 0;
        Builder b{out, capacity, 0};
        const uint16_t scale = scaleMask(s);
        const bool inScale = (scale & (1u << keyPc)) != 0;
        if (inScale) {
            for (const ChordType t : kSmartRootOrder)
                if (fits(SmartHarmony::voicingMask(keyPc, t), scale))
                    b.add(keyPc, keyPc, t, CandidateKind::Root, SpiceTag::None);
            // Inversions and slash chords: bass is a chord tone but not the
            // root. Ordered by the bass's role: third, fifth, sixth/seventh,
            // then other tones; inside a role by root (from the tonic) and shape.
            if (s.scale != ScaleMode::Chromatic) {
                for (unsigned role = 0; role < 4; ++role)
                    for (unsigned d = 0; d < 12; ++d) {
                        const uint8_t root = static_cast<uint8_t>((s.tonic + d) % 12u);
                        if (root == keyPc || !(scale & (1u << root)) ||
                            bassRole(root, keyPc) != role) continue;
                        for (const ChordType t : kSlashTypes) {
                            const uint16_t m = SmartHarmony::voicingMask(root, t);
                            if ((m & (1u << keyPc)) && fits(m, scale))
                                b.add(root, keyPc, t, CandidateKind::Slash, SpiceTag::None);
                        }
                    }
            }
        }
        {
            ChordCandidate lead[8];
            const size_t nl = leadChords(s, keyPc, lead, 8);
            for (size_t i = 0; i < nl; ++i) b.add(lead[i]);
        }
        if (s.range != ChordRange::InKey) {
            ChordCandidate spice[kMaxSpice];
            const size_t ns = spiceTable(s, spice, kMaxSpice);
            const size_t before = b.n;
            for (size_t i = 0; i < ns; ++i)
                if (spice[i].bass == keyPc) b.add(spice[i]);
            if (!inScale && b.n == before) {
                b.add(keyPc, keyPc, ChordType::Diminished7, CandidateKind::Spice, SpiceTag::Fallback);
                b.add(keyPc, keyPc, ChordType::Dominant7, CandidateKind::Spice, SpiceTag::Fallback);
            }
        }
        if (s.range == ChordRange::Anything)
            for (const ChordType t : kSmartRootOrder)
                b.add(keyPc, keyPc, t, CandidateKind::Other, SpiceTag::None);
        // Offer the chromatic major-seventh bass of the minor line cliche.
        // Append after existing choices to preserve their order and defaults.
        if (s.range == ChordRange::Anything && s.scale == ScaleMode::NaturalMinor &&
            (keyPc + 12u - s.tonic) % 12u == 11u)
            b.add(s.tonic, keyPc, ChordType::MinorMajor7, CandidateKind::Other, SpiceTag::None);
        if (b.n == 0) // never silent
            b.add(keyPc, keyPc, ChordType::Power5, CandidateKind::Other, SpiceTag::None);
        return b.n;
    }

    // Default position in a list built for keyPc.
    static size_t defaultIndex(const SmartChordSettings& s, uint8_t keyPc,
                               const ChordCandidate* list, size_t n) {
        if (!list || n == 0) return 0;
        ChordType t = ChordType::Major;
        if (diatonicType(s, keyPc, s.colour, t))
            for (size_t i = 0; i < n; ++i)
                if (list[i].root == keyPc && list[i].bass == keyPc && list[i].type == t)
                    return i;
        return 0;
    }

    // Optional "degrees" layout: white keys play scale degrees in order
    // (C = I ... B = VII, wrapping by octave for 5-note scales), black keys
    // play the off-scale pitch classes in order. Returns a MIDI note.
    static uint8_t layoutKey(const SmartChordSettings& s, KeyLayout layout, uint8_t key) {
        if (layout != KeyLayout::Degrees || key > 127 || !valid(s) ||
            s.scale == ScaleMode::Chromatic) return key;
        static constexpr int8_t kWhite[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
        static constexpr int8_t kBlack[12] = {-1, 0, -1, 1, -1, -1, 2, -1, 3, -1, 4, -1};
        const uint16_t rel = kScaleMasks[static_cast<unsigned>(s.scale)];
        uint8_t inside[12]{}, outside[12]{};
        int ni = 0, no = 0;
        for (unsigned i = 0; i < 12; ++i) {
            if (rel & (1u << i)) inside[ni++] = static_cast<uint8_t>(i);
            else outside[no++] = static_cast<uint8_t>(i);
        }
        const int pc = key % 12, octave = key / 12 - 5;
        const int base = 60 + (s.tonic <= 6 ? s.tonic : s.tonic - 12);
        int note;
        if (kWhite[pc] >= 0) {
            const int w = octave * 7 + kWhite[pc];
            note = base + inside[floorMod(w, ni)] + 12 * floorDiv(w, ni);
        } else {
            if (no == 0) return key;
            const int k = octave * 5 + kBlack[pc];
            note = base + outside[floorMod(k, no)] + 12 * floorDiv(k, no);
        }
        while (note > 127) note -= 12;
        while (note < 0) note += 12;
        return static_cast<uint8_t>(note);
    }

    // ---- per-key state -------------------------------------------------------
    const SmartChordSettings& settings() const { return settings_; }
    bool setTonic(uint8_t tonic) {
        if (tonic > 11) return false;
        settings_.tonic = tonic;
        return true;
    }
    // Non-destructive: returns how many stored choices are not offered in the
    // new scale; those keys play their default until the scale allows them.
    unsigned setScale(ScaleMode scale) {
        if (static_cast<unsigned>(scale) >= static_cast<unsigned>(ScaleMode::Count)) return 0;
        settings_.scale = scale;
        if (settings_.target != kNoLeadTarget && settings_.target >= 7 && degreePc(settings_, settings_.target) == 0xFF)
            settings_.target = kNoLeadTarget;
        return unavailableChoices();
    }
    // Lead-to target: scale degree 0..9 (I..X) or kNoLeadTarget. A choice of a lead chord
    // plays only while its target is set; otherwise that key plays its default.
    bool setTarget(uint8_t degree) {
        if (degree != kNoLeadTarget && degree >= kMaxLeadTarget) return false;
        if (degree != kNoLeadTarget && degree >= 7 && degreePc(settings_, degree) == 0xFF) return false;
        settings_.target = degree;
        return true;
    }
    bool setColour(ChordColour colour) {
        if (static_cast<unsigned>(colour) >= static_cast<unsigned>(ChordColour::Count)) return false;
        settings_.colour = colour;
        return true;
    }
    unsigned setRange(ChordRange range) {
        if (static_cast<unsigned>(range) >= static_cast<unsigned>(ChordRange::Count)) return 0;
        settings_.range = range;
        return unavailableChoices();
    }
    bool setSettings(const SmartChordSettings& s) {
        if (!valid(s)) return false;
        settings_ = s;
        return true;
    }

    unsigned unavailableChoices() {
        unsigned missing = 0;
        for (uint8_t d = 0; d < 12; ++d) {
            if (!choices_[d].custom) continue;
            const uint8_t key = static_cast<uint8_t>((settings_.tonic + d) % 12u);
            Selection sel;
            if (!select(key, sel) || sel.choiceMissing)
                ++missing;
        }
        return missing;
    }

    bool select(uint8_t keyPc, Selection& out) {
        if (keyPc > 11 || !valid(settings_)) return false;
        const uint8_t key = effectiveKey(settings_, keyPc);
        built_ = build(settings_, key, buffer_, kMaxCandidates);
        if (built_ == 0) return false;
        return finishSelection(keyPc, key, defaultIndex(settings_, key, buffer_, built_), out);
    }

protected:
    // The desktop-only cache can supply an exact ordered list. No cache
    // storage or allocation is added to the embedded SmartChordMap.
    bool selectPrepared(uint8_t keyPc, uint8_t key, const ChordCandidate* list,
                        size_t n, size_t def, Selection& out) {
        built_ = n;
        if (!n) return false;
        for (size_t i = 0; i < n; ++i) buffer_[i] = list[i];
        return finishSelection(keyPc, key, def, out);
    }
private:
    bool finishSelection(uint8_t keyPc, uint8_t key, size_t index, Selection& out) {
        // Each key keeps its own choice, also an off-scale key that borrows a scale key's list
        // (In-key): choosing on C# never changes C.
        const StoredChordChoice& c = choices_[degreeOf(settings_, keyPc)];
        bool missing = false;
        if (c.custom) {
            missing = true;
            for (size_t i = 0; i < built_; ++i)
                if (buffer_[i].type == c.type &&
                    (buffer_[i].root + 12u - buffer_[i].bass) % 12u == c.rootOffset) {
                    index = i;
                    missing = false;
                    break;
                }
        }
        out.chord = buffer_[index];
        out.index = static_cast<uint8_t>(index);
        out.count = static_cast<uint8_t>(built_);
        out.key = key;
        out.custom = c.custom && !missing;
        out.choiceMissing = missing;
        return true;
    }

public:
    // Knob step for one key. Clamped at both ends (never wraps), so the
    // direction of turning always means plainer / richer.
    bool step(uint8_t keyPc, int delta, Selection& out) {
        Selection now;
        if (!select(keyPc, now)) return false;
        long target = static_cast<long>(now.index) + delta;
        if (target < 0) target = 0;
        if (target >= static_cast<long>(now.count)) target = static_cast<long>(now.count) - 1;
        const ChordCandidate& c = buffer_[static_cast<size_t>(target)];
        StoredChordChoice& stored = choices_[degreeOf(settings_, keyPc)];
        stored.custom = true;
        stored.type = c.type;
        stored.rootOffset = static_cast<uint8_t>((c.root + 12u - c.bass) % 12u);
        return select(keyPc, out);
    }

    void resetKey(uint8_t keyPc) {
        if (keyPc > 11) return;
        choices_[degreeOf(settings_, keyPc)] = StoredChordChoice{};
    }
    // Settings written before each key kept its own choice: in In-key range an off-scale key played
    // the choice of the scale key it borrows from. Copies that choice into each off-scale key that
    // has none, so an old file or preset sounds as it did. Returns how many were copied.
    unsigned adoptBorrowedChoices() {
        if (settings_.range != ChordRange::InKey || !valid(settings_)) return 0;
        unsigned copied = 0;
        for (uint8_t pc = 0; pc < 12; ++pc) {
            const uint8_t from = effectiveKey(settings_, pc);
            if (from == pc) continue;
            StoredChordChoice& own = choices_[degreeOf(settings_, pc)];
            const StoredChordChoice& src = choices_[degreeOf(settings_, from)];
            if (own.custom || !src.custom) continue;
            own = src;
            ++copied;
        }
        return copied;
    }
    void resetAll() {
        for (auto& c : choices_) c = StoredChordChoice{};
    }
    StoredChordChoice choice(uint8_t degree) const {
        return degree < 12 ? choices_[degree] : StoredChordChoice{};
    }
    bool setChoice(uint8_t degree, StoredChordChoice c) {
        if (degree > 11 || c.rootOffset > 11 ||
            static_cast<unsigned>(c.type) >= static_cast<unsigned>(ChordType::Count)) return false;
        choices_[degree] = c;
        return true;
    }
    // Last list built by select()/step().
    const ChordCandidate* list() const { return buffer_; }
    size_t listSize() const { return built_; }

private:
    struct Builder {
        ChordCandidate* out;
        size_t capacity;
        size_t n;
        bool add(const ChordCandidate& c) {
            for (size_t i = 0; i < n; ++i)
                if (out[i].mask == c.mask && out[i].bass == c.bass) return false;
            if (n >= capacity) return false;
            out[n++] = c;
            return true;
        }
        bool add(uint8_t root, uint8_t bass, ChordType t, CandidateKind kind, SpiceTag tag) {
            ChordCandidate c;
            c.root = root;
            c.bass = bass;
            c.type = t;
            c.kind = kind;
            c.tag = tag;
            c.mask = SmartHarmony::voicingMask(root, t);
            return add(c);
        }
    };

    // Secondary dominants and passing chords target scale degrees whose
    // diatonic triad is major or minor (not diminished/sus/other).
    static bool resolvesTo(const SmartChordSettings& s, uint8_t x) {
        const uint16_t scale = scaleMask(s);
        if (!(scale & (1u << x))) return false;
        ChordType t = ChordType::Major;
        return diatonicType(s, x, ChordColour::Triads, t) &&
               (t == ChordType::Major || t == ChordType::Minor);
    }

    // 0 = bass is the third, 1 = the fifth, 2 = sixth/seventh, 3 = other tone.
    static unsigned bassRole(uint8_t root, uint8_t bass) {
        const unsigned i = (bass + 12u - root) % 12u;
        if (i == 3 || i == 4) return 0;
        if (i >= 6 && i <= 8) return 1;
        if (i >= 9) return 2;
        return 3;
    }

    static int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
    static int floorMod(int a, int b) { return a - b * floorDiv(a, b); }

    SmartChordSettings settings_{};
    StoredChordChoice choices_[12]{};
    ChordCandidate buffer_[kMaxCandidates]{};
    size_t built_ = 0;
};

} // namespace mpk225
