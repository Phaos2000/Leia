#pragma once
// Compact 16-column display status for experimental MPK225 chord UI.
// No allocation, library formatting or hardware calls. The real MPK225 LCD
// bus has not yet been verified against the MPK249-derived OpenKlave driver.
#include "SmartHarmony.h"
#include "SmartChordMap.h"
#include "ChordFamilies.h"
#include "VoicingPlanner.h"
#include <stddef.h>
#include <stdint.h>

namespace mpk225 {
inline constexpr const char* kTonicNames[12] = {
    "C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"
};
inline constexpr const char* kModeShortNames[] = {
    "MAJ","DOR","PHR","LYD","MIX","MIN","LOC",
    "HMIN","MMIN","PMAJ","PMIN","CHR",
    "LOC6",
    "ION5",
    "UKRD",
    "PHRD",
    "LYD2",
    "ALTD",
    "DOR2",
    "LYDA",
    "LYDD",
    "MIX6",
    "LOC2",
    "ALT",
    "HMAJ",
    "HUNG",
    "DHAR",
    "OKIN",
    "BLU",
    "WT",
    "DHW",
    "DWH",
    "JIN",
    "JYO",
    "HIR",
    "SLEN",
    "MARW",
    "PURV",
    "TODI",
    "MES3",
    "MES4",
    "MES5",
    "MES6",
    "MES7", "ANCH"
};
inline constexpr const char* kFilterShortNames[] = {
    "IN","BOR","ALL"
};
static_assert(sizeof(kModeShortNames)/sizeof(kModeShortNames[0]) ==
    static_cast<unsigned>(ScaleMode::Count), "Mode display table mismatch");

inline void formatSmartChordStatus(char out[17], uint8_t tonic,
                                   ScaleMode mode, HarmonyFilter filter) {
    const unsigned m=static_cast<unsigned>(mode);
    const unsigned f=static_cast<unsigned>(filter);
    const char* pieces[3] = {
        tonic < 12 ? kTonicNames[tonic] : "?",
        m < static_cast<unsigned>(ScaleMode::Count) ? kModeShortNames[m] : "?",
        f < 3 ? kFilterShortNames[f] : "?"
    };
    unsigned n=0;
    for (unsigned p=0;p<3;++p) {
        if (p && n<16) out[n++]=' ';
        for (const char* c=pieces[p]; *c && n<16;++c) out[n++]=*c;
    }
    out[n]=0;
}

// ---- SMART / FREE chord status (console line and 16x2 LCD) ---------------
// One formatter for the Windows bridge and later firmware. No allocation,
// no printf; every write is bounded by the caller's buffer size.
enum class ChordPlayMode : uint8_t { Fixed, Smart, Free, Sketch, Count };

inline constexpr const char* kPlayModeNames[] = {"FIXED", "SMART", "FREE", "SKETCH"};
inline constexpr const char* kPlayModeTinyNames[] = {"FX", "SM", "FR", "SK"};
struct ScaleMenuGroup { const char* name; unsigned first; unsigned count; };
inline constexpr ScaleMode kScaleMenuOrder[] = {
    ScaleMode::Major, ScaleMode::Dorian, ScaleMode::Phrygian, ScaleMode::Lydian, ScaleMode::Mixolydian, ScaleMode::NaturalMinor, ScaleMode::Locrian,
    ScaleMode::HarmonicMinor, ScaleMode::MelodicMinor,
    ScaleMode::LocrianNatural6, ScaleMode::IonianSharp5, ScaleMode::UkrainianDorian, ScaleMode::PhrygianDominant, ScaleMode::LydianSharp2, ScaleMode::AlteredDiminished,
    ScaleMode::DorianFlat2, ScaleMode::LydianAugmented, ScaleMode::LydianDominant, ScaleMode::MixolydianFlat6, ScaleMode::LocrianNatural2, ScaleMode::Altered,
    ScaleMode::MajorPentatonic, ScaleMode::MinorPentatonic, ScaleMode::Blues, ScaleMode::Anchihoye,
    ScaleMode::WholeTone, ScaleMode::DiminishedHalfWhole, ScaleMode::DiminishedWholeHalf, ScaleMode::Chromatic,
    ScaleMode::HarmonicMajor, ScaleMode::HungarianMinor, ScaleMode::DoubleHarmonic, ScaleMode::Okinawan, ScaleMode::JapaneseIn, ScaleMode::JapaneseYo, ScaleMode::Hirajoshi, ScaleMode::Slendro, ScaleMode::Marwa, ScaleMode::Purvi, ScaleMode::Todi,
    ScaleMode::Messiaen3, ScaleMode::Messiaen4, ScaleMode::Messiaen5, ScaleMode::Messiaen6, ScaleMode::Messiaen7
};
inline constexpr ScaleMenuGroup kScaleMenuGroups[] = {
    {"CHURCH MODES",0,7}, {"MINOR",7,2},
    {"HARMONIC MINOR MODES",9,6}, {"MELODIC MINOR MODES",15,6},
    {"PENTATONIC AND BLUES",21,4}, {"SYMMETRIC",25,4},
    {"OTHER",29,11}, {"MESSIAEN",40,5}
};
inline constexpr bool scaleMenuValid() {
    constexpr unsigned n = static_cast<unsigned>(ScaleMode::Count);
    if (sizeof(kScaleMenuOrder)/sizeof(kScaleMenuOrder[0]) != n) return false;
    bool seen[n]{}; unsigned next=0;
    for (const auto& g : kScaleMenuGroups) {
        if (g.first != next || !g.count || g.first+g.count > n) return false;
        for (unsigned i=g.first; i<g.first+g.count; ++i) {
            const unsigned mode=static_cast<unsigned>(kScaleMenuOrder[i]);
            if (mode>=n || seen[mode]) return false; seen[mode]=true;
        }
        next+=g.count;
    }
    return next==n;
}
static_assert(scaleMenuValid(),"Every scale must appear exactly once in the grouped menu");

inline constexpr const char* kScaleLongNames[] = {
    "Major", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Minor", "Locrian",
    "Harmonic minor", "Melodic minor", "Major pentatonic", "Minor pentatonic", "Chromatic",
    "Locrian natural 6",
    "Ionian sharp 5",
    "Ukrainian Dorian (Dorian sharp 4)",
    "Phrygian dominant",
    "Lydian sharp 2",
    "Altered diminished",
    "Dorian flat 2",
    "Lydian augmented",
    "Lydian dominant",
    "Mixolydian flat 6",
    "Locrian natural 2",
    "Altered",
    "Harmonic major",
    "Hungarian minor",
    "Double harmonic",
    "Okinawan",
    "Blues",
    "Whole tone (Messiaen 1)",
    "Diminished, half-whole (Messiaen 2)",
    "Diminished, whole-half",
    "Japanese In",
    "Japanese Yo",
    "Hirajoshi",
    "Slendro (approx.)",
    "Marwa",
    "Purvi",
    "Todi",
    "Messiaen 3",
    "Messiaen 4",
    "Messiaen 5",
    "Messiaen 6",
    "Messiaen 7",
    "Anchihoye"
};
// On screen the colour is EXTENSIONS and Lush is "11ths & 13ths"; the voicing Open is drop-2-and-4 and
// Smooth is voice leading; the range "In key + spice" is "In key + outside" (not "chromatic": that word is
// the SCALE Chromatic only, scale audit 04). The enum names and the file words stay.
inline constexpr const char* kColourNames[] = {"Triads", "7ths", "9ths", "11ths & 13ths"};
inline constexpr const char* kColourShortNames[] = {"TRI", "7th", "9th", "11/13"};
inline constexpr const char* kVoicingNames[] = {"Close", "Drop-2-and-4", "Wide", "Voice leading", "Drop-2", "Rootless", "Original"};
inline constexpr const char* kRangeNames[] = {"In key", "In key + outside", "Anything"};
static_assert(sizeof(kScaleLongNames) / sizeof(kScaleLongNames[0]) ==
              static_cast<unsigned>(ScaleMode::Count), "Scale name table mismatch");
static_assert(sizeof(kColourNames) / sizeof(kColourNames[0]) ==
              static_cast<unsigned>(ChordColour::Count), "Colour name table mismatch");
static_assert(sizeof(kColourShortNames) / sizeof(kColourShortNames[0]) ==
              static_cast<unsigned>(ChordColour::Count), "Colour short name table mismatch");
static_assert(sizeof(kVoicingNames) / sizeof(kVoicingNames[0]) ==
              static_cast<unsigned>(VoicingStyle::Count), "Voicing name table mismatch");
static_assert(sizeof(kRangeNames) / sizeof(kRangeNames[0]) ==
              static_cast<unsigned>(ChordRange::Count), "Range name table mismatch");

struct ChordDisplayState {
    ChordPlayMode mode = ChordPlayMode::Smart;
    uint8_t tonic = 0;
    ScaleMode scale = ScaleMode::Major;
    ChordColour colour = ChordColour::Sevenths;
    ChordRange range = ChordRange::InKeyPlusSpice;
    ChordFamily family = ChordFamily::Major;
    VoicingStyle voicing = VoicingStyle::Smooth;
    ChordType fixedType = ChordType::Major7;  // FIXED mode shape
    bool hasChord = false;      // a key has been touched
    uint8_t keyPc = 0;          // pitch class of the last-touched key
    uint8_t root = 0;           // chord root pitch class
    ChordType type = ChordType::Major;
    uint8_t bass = 0;           // bass pitch class (slash chord when != root)
    SpiceTag tag = SpiceTag::None;  // SMART: how the chord was found (it decides the root's spelling)
    uint8_t index = 0;         // 0-based position in the list
    uint8_t count = 0;          // list length; 0 = no position shown
    bool extraBass = false;
    bool latch = false;
    bool strum = false;
    bool snap = false;
    bool choiceMissing = false; // saved chord not offered now (default played)
};

namespace display_detail {
struct Text {
    char* out;
    size_t cap;   // including the terminating zero
    size_t n;
    Text(char* o, size_t c) : out(o), cap(c), n(0) { if (cap) out[0] = 0; }
    void put(char c) { if (n + 1 < cap) { out[n++] = c; out[n] = 0; } }
    void str(const char* s) { for (; s && *s; ++s) put(*s); }
    void num(unsigned v) {
        char d[10]{};
        unsigned k = 0;
        do { d[k++] = static_cast<char>('0' + v % 10u); v /= 10u; } while (v && k < 10);
        while (k) put(d[--k]);
    }
    void spaces(unsigned count) { for (unsigned i = 0; i < count; ++i) put(' '); }
};
inline size_t length(const char* s) { size_t n = 0; while (s && s[n]) ++n; return n; }
template <size_t N>
inline const char* pick(const char* const (&table)[N], unsigned i) { return i < N ? table[i] : "?"; }
inline const char* tonicName(unsigned pc) { return pc < 12 ? kTonicNames[pc] : "?"; }
inline const char* typeName(ChordType t) {
    const unsigned i = static_cast<unsigned>(t);
    return i < static_cast<unsigned>(ChordType::Count) ? kChords[i].name : "?";
}
} // namespace display_detail

// ---- Note spelling (DESIGN.md "Note names") --------------------------------
// Shown text only: the MIDI notes never change. Every note is spelled by its step in the key, one letter
// per step, so E major reads E F# G# A B C# D# and its chords G#m, D#dim, E7/G#. kTonicNames stays the
// fixed list for saved files (tonic=) and the KEY list.
//   Tonic letter: of the two letters a key can be written on, the one whose key signature has fewer
//   sharps or flats (Db major, not C# major; G# minor, not Ab minor); a tie keeps kTonicNames (F#, Eb).
//   The signature is the scale itself for Major to Locrian; Harmonic minor, Melodic minor and Minor
//   pentatonic use the natural minor; Major pentatonic and Chromatic use the major.
//   Steps: the 7-note scale gives degree i the letter tonic + i. Pentatonics and Chromatic spell their
//   notes as that signature scale does (C minor pentatonic: C Eb F G Bb).
//   Other notes: a white key is spelled natural; a black key follows the signature: a sharp key gives
//   the lower letter's sharp, a flat key the upper letter's flat, C major / A minor gives kTonicNames.
//   Chords: the root of a secondary dominant, tritone substitute, passing diminished or Neapolitan is
//   spelled from the chord it leads to; a borrowed chord from the parallel scale; every chord tone
//   (the slash bass too) from the root by its interval (G#dim7 = G# B D F).
struct SpelledNote {
    uint8_t letter = 0;  // 0..6 = C D E F G A B
    int8_t acc = 0;      // -2 (bb) .. +2 (x)
};
inline constexpr uint8_t kLetterPc[7] = {0, 2, 4, 5, 7, 9, 11};
inline constexpr char kLetterChar[7] = {'C', 'D', 'E', 'F', 'G', 'A', 'B'};

inline constexpr SpelledNote spellOnLetter(unsigned pc, unsigned letter) {
    letter %= 7u;
    int a = static_cast<int>(pc % 12u) - kLetterPc[letter];
    while (a > 6) a -= 12;
    while (a < -6) a += 12;
    SpelledNote n{};
    n.letter = static_cast<uint8_t>(letter);
    n.acc = static_cast<int8_t>(a);
    return n;
}
// The kTonicNames spelling of a pitch class (C C# D Eb E F F# G Ab A Bb B).
inline constexpr SpelledNote plainSpelling(unsigned pc) {
    constexpr uint8_t kPlainLetter[12] = {0, 0, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6};
    return spellOnLetter(pc, kPlainLetter[pc % 12u]);
}
inline unsigned spelledPc(SpelledNote n) {
    return static_cast<unsigned>((kLetterPc[n.letter % 7u] + n.acc + 24) % 12);
}

// Up to "Gbb" plus the zero.
struct NoteText {
    char s[6]{};
    const char* c_str() const { return s; }
};
inline NoteText noteText(SpelledNote n) {
    NoteText t;
    unsigned k = 0;
    t.s[k++] = kLetterChar[n.letter % 7u];
    if (n.acc == 2) t.s[k++] = 'x';
    else if (n.acc > 0) for (int i = 0; i < n.acc && k < 5; ++i) t.s[k++] = '#';
    else for (int i = 0; i < -n.acc && k < 5; ++i) t.s[k++] = 'b';
    t.s[k] = 0;
    return t;
}

struct NoteSpeller {
    SpelledNote pc[12];
    uint8_t tonic = 0;
    uint8_t tonicLetter = 0;
    SpelledNote of(unsigned p) const { return pc[p % 12u]; }
    NoteText text(unsigned p) const { return noteText(of(p)); }
};

namespace spell_detail {
inline constexpr ScaleMode signatureScale(ScaleMode s) {
    switch (s) {
    case ScaleMode::HarmonicMinor: case ScaleMode::MelodicMinor: case ScaleMode::MinorPentatonic:
        return ScaleMode::NaturalMinor;
    case ScaleMode::MajorPentatonic: case ScaleMode::Chromatic:
        return ScaleMode::Major;
    default:
        return s;
    }
}
inline constexpr ScaleMode spellingScale(ScaleMode s) {
    if (s == ScaleMode::MajorPentatonic || s == ScaleMode::Chromatic) return ScaleMode::Major;
    if (s == ScaleMode::MinorPentatonic) return ScaleMode::NaturalMinor;
    return s;
}
// The seven steps of a 7-note scale from tonic, as pitch classes. False if it is not 7 notes.
inline constexpr bool sevenSteps(uint8_t tonic, ScaleMode s, uint8_t out[7]) {
    const unsigned m = static_cast<unsigned>(s);
    if (m >= static_cast<unsigned>(ScaleMode::Count)) return false;
    const uint16_t rel = kScaleMasks[m];
    unsigned n = 0;
    for (unsigned d = 0; d < 12; ++d)
        if (rel & (1u << d)) {
            if (n == 7) return false;
            out[n++] = static_cast<uint8_t>((tonic + d) % 12u);
        }
    return n == 7;
}
// Sharps or flats in the signature written from letter: sum of |accidental|, and the side (+1/-1/0).
inline constexpr unsigned signatureCost(uint8_t tonic, unsigned letter, ScaleMode sig, int& side) {
    uint8_t st[7]{};
    side = 0;
    if (!sevenSteps(tonic, sig, st)) return 1000;
    unsigned cost = 0;
    for (unsigned i = 0; i < 7; ++i) {
        const SpelledNote n = spellOnLetter(st[i], letter + i);
        cost += static_cast<unsigned>(n.acc < 0 ? -n.acc : n.acc) * (n.acc > 1 || n.acc < -1 ? 4u : 1u);
        if (n.acc > 0) side = 1;
        else if (n.acc < 0) side = -1;
    }
    return cost;
}
} // namespace spell_detail

// Spells a key from a given tonic letter (used directly for the parallel scale of a borrowed chord).
inline constexpr NoteSpeller makeSpellerOnLetter(uint8_t tonic, unsigned tonicLetter, ScaleMode scale) {
    using namespace spell_detail;
    NoteSpeller sp{};
    tonic %= 12u;
    sp.tonic = tonic;
    sp.tonicLetter = static_cast<uint8_t>(tonicLetter % 7u);
    int side = 0;
    (void)signatureCost(tonic, sp.tonicLetter, signatureScale(scale), side);
    bool set[12]{};
    uint8_t st[7]{};
    if (sevenSteps(tonic, spellingScale(scale), st))
        for (unsigned i = 0; i < 7; ++i) {
            sp.pc[st[i]] = spellOnLetter(st[i], sp.tonicLetter + i);
            set[st[i]] = true;
        }
    for (unsigned p = 0; p < 12; ++p) {
        if (set[p]) continue;
        const bool white = p == 0 || p == 2 || p == 4 || p == 5 || p == 7 || p == 9 || p == 11;
        if (white || side == 0) sp.pc[p] = plainSpelling(p);
        else if (side > 0) sp.pc[p] = spellOnLetter(p, plainSpelling((p + 11u) % 12u).letter);
        else sp.pc[p] = spellOnLetter(p, plainSpelling((p + 1u) % 12u).letter);
    }
    return sp;
}
inline constexpr NoteSpeller makeSpeller(uint8_t tonic, ScaleMode scale) {
    using namespace spell_detail;
    tonic %= 12u;
    const SpelledNote plain = plainSpelling(tonic);
    unsigned best = plain.letter;
    int side = 0;
    unsigned bestCost = signatureCost(tonic, best, signatureScale(scale), side);
    for (unsigned l = 0; l < 7; ++l) {
        const SpelledNote n = spellOnLetter(tonic, l);
        if (l == plain.letter || n.acc > 1 || n.acc < -1) continue;
        const unsigned c = signatureCost(tonic, l, signatureScale(scale), side);
        if (c < bestCost) { bestCost = c; best = l; }
    }
    return makeSpellerOnLetter(tonic, best, scale);
}
// The fixed spelling of kTonicNames: C major. Used where no key is known (FIXED mode, old callers).
inline constexpr NoteSpeller kPlainSpeller = makeSpeller(0, ScaleMode::Major);
inline constexpr NoteSpeller plainSpeller() { return kPlainSpeller; }

// Letter steps above the root for each interval of a chord type (0 = unison ... 6 = 7th).
inline unsigned chordToneSteps(ChordType type, unsigned interval) {
    // A sharp ninth is a second by letter, unlike compound minor thirds.
    if (interval == 15u && (type == ChordType::DominantSharp9 ||
                            type == ChordType::Dominant13Sharp9 ||
                            type == ChordType::Dominant7Sharp9Flat13)) return 1;
    interval %= 12u;
    switch (interval) {
    case 0: return 0;
    case 1: case 2: return 1;
    case 3: case 4: return 2;
    case 5: return 3;
    case 6: return type == ChordType::Dominant7Flat9Sharp11 || type == ChordType::Dominant9Sharp11 ||
                   type == ChordType::Dominant7Sharp11 || type == ChordType::Major9Sharp11 ||
                   type == ChordType::Minor9Sharp11 || type == ChordType::Dominant13Sharp11 ||
                   type == ChordType::MajorSixNineSharp11 || type == ChordType::Major7Sharp11 ? 3 : 4;
    case 7: return 4;
    case 8: {
        const unsigned i = static_cast<unsigned>(type);
        if (i >= static_cast<unsigned>(ChordType::Count)) return 4;
        const ChordDefinition& d = kChords[i];
        for (unsigned k = 0; k < d.count; ++k) if (d.semitone[k] == 20) return 5;  // b13
        return 4;                                                                  // #5
    }
    case 9: return type == ChordType::Diminished7 ? 6 : 5;
    default: return 6;
    }
}

// A key speller with the chord's own tones spelled from its root (root, bass and every other tone).
inline NoteSpeller chordSpeller(const NoteSpeller& key, SpelledNote root, ChordType type) {
    NoteSpeller sp = key;
    const unsigned rootPc = spelledPc(root);
    const unsigned i = static_cast<unsigned>(type);
    sp.pc[rootPc] = root;
    if (i >= static_cast<unsigned>(ChordType::Count)) return sp;
    const ChordDefinition& d = kChords[i];
    for (unsigned k = 0; k < d.count; ++k) {
        const unsigned iv = d.semitone[k] % 12u;
        const unsigned p = (rootPc + iv) % 12u;
        sp.pc[p] = spellOnLetter(p, root.letter + chordToneSteps(type, d.semitone[k]));
    }
    return sp;
}

// The spelling of a SMART candidate's root (see the rule above).
inline SpelledNote candidateRoot(const NoteSpeller& key, ScaleMode scale, const ChordCandidate& c) {
    const unsigned r = c.root % 12u;
    switch (c.tag) {
    case SpiceTag::Secondary:   // V of the chord a 4th above: letter 4 steps above that target
        return spellOnLetter(r, key.of(r + 5u).letter + 4u);
    case SpiceTag::TritoneSub:  // a half step above its target, on the next letter
        return spellOnLetter(r, key.of(r + 11u).letter + 1u);
    case SpiceTag::Passing:     // a half step below its target, on the letter below
        return spellOnLetter(r, key.of(r + 1u).letter + 6u);
    case SpiceTag::Neapolitan:  // the flat 2nd
        return spellOnLetter(r, key.tonicLetter + 1u);
    case SpiceTag::Borrowed: {
        const bool majorLike = (kScaleMasks[static_cast<unsigned>(scale) % static_cast<unsigned>(ScaleMode::Count)] &
                                (1u << 4)) != 0;
        return makeSpellerOnLetter(key.tonic, key.tonicLetter,
                                   majorLike ? ScaleMode::NaturalMinor : ScaleMode::Major).of(r);
    }
    default:
        return key.of(r);
    }
}
inline NoteSpeller candidateSpeller(const NoteSpeller& key, ScaleMode scale, const ChordCandidate& c) {
    return chordSpeller(key, candidateRoot(key, scale, c), c.type);
}

// "Em9", "C", "Cm", "Cmaj7/E", "D7/F#", spelled by sp (a chordSpeller for the chord, or a key speller).
inline size_t formatChordName(char* out, size_t cap, uint8_t root, ChordType type, uint8_t bass,
                              const NoteSpeller& sp) {
    display_detail::Text t(out, cap);
    if (root > 11 || static_cast<unsigned>(type) >= static_cast<unsigned>(ChordType::Count)) {
        t.str("?");
        return t.n;
    }
    const NoteSpeller cs = chordSpeller(sp, sp.of(root), type);
    t.str(cs.text(root).c_str());
    if (type == ChordType::Minor) t.put('m');
    else if (type != ChordType::Major) t.str(kChords[static_cast<unsigned>(type)].name);
    if (bass < 12 && bass != root) { t.put('/'); t.str(cs.text(bass).c_str()); }
    return t.n;
}
// The same in the fixed kTonicNames spelling (C major).
inline size_t formatChordName(char* out, size_t cap, uint8_t root, ChordType type, uint8_t bass) {
    return formatChordName(out, cap, root, type, bass, plainSpeller());
}
// A SMART candidate's name in key (tonic, scale): E major's vii is "D#dim", C major's V/vi "E7/G#".
inline size_t formatCandidateName(char* out, size_t cap, const NoteSpeller& key, ScaleMode scale, const ChordCandidate& c) {
    return formatChordName(out, cap, c.root, c.type, c.bass, candidateSpeller(key, scale, c));
}
inline size_t formatCandidateName(char* out, size_t cap, uint8_t tonic, ScaleMode scale, const ChordCandidate& c) {
    return formatCandidateName(out, cap, makeSpeller(tonic, scale), scale, c);
}

// The key speller of a display state (C major spelling in FIXED mode) and its chord's name.
inline NoteSpeller displaySpeller(const ChordDisplayState& s) {
    return s.mode == ChordPlayMode::Fixed ? plainSpeller() : makeSpeller(s.tonic, s.scale);
}
inline size_t formatDisplayChord(char* out, size_t cap, const ChordDisplayState& s) {
    if (s.mode != ChordPlayMode::Smart) return formatChordName(out, cap, s.root, s.type, s.bass, displaySpeller(s));
    ChordCandidate c;
    c.root = s.root;
    c.bass = s.bass;
    c.type = s.type;
    c.tag = s.tag;
    return formatCandidateName(out, cap, s.tonic, s.scale, c);
}

// Console line, e.g.
// "SMART  C Major  7ths  In key + outside  Voice leading   E: Em9 (3/14)  [BASS]  [LATCH]"
inline size_t formatChordStatusLine(char* out, size_t cap, const ChordDisplayState& s) {
    using namespace display_detail;
    Text t(out, cap);
    t.str(pick(kPlayModeNames, static_cast<unsigned>(s.mode)));
    t.spaces(2);
    if (s.mode == ChordPlayMode::Fixed) {
        t.str(typeName(s.fixedType));
    } else {
        t.str(s.tonic < 12 ? displaySpeller(s).text(s.tonic).c_str() : "?");
        t.put(' ');
        t.str(pick(kScaleLongNames, static_cast<unsigned>(s.scale)));
        t.spaces(2);
        if (s.mode == ChordPlayMode::Smart) {
            t.str(pick(kColourNames, static_cast<unsigned>(s.colour)));
            t.spaces(2);
            t.str(pick(kRangeNames, static_cast<unsigned>(s.range)));
        } else {
            t.str(pick(kChordFamilyNames, static_cast<unsigned>(s.family)));
        }
        t.spaces(2);
        t.str(pick(kVoicingNames, static_cast<unsigned>(s.voicing)));
    }
    t.spaces(3);
    if (!s.hasChord) {
        t.str("(touch a key)");
    } else {
        t.str(s.keyPc < 12 ? displaySpeller(s).text(s.keyPc).c_str() : "?");
        t.str(": ");
        char name[24];
        formatDisplayChord(name, sizeof(name), s);
        t.str(name);
        if (s.count) {
            t.str(" (");
            t.num(s.index + 1u);
            t.put('/');
            t.num(s.count);
            t.put(')');
        }
        if (s.choiceMissing) t.str(" [saved chord not in this scale, default used]");
    }
    if (s.extraBass) t.str("  [BASS]");
    if (s.latch) t.str("  [LATCH]");
    if (s.strum) t.str("  [STRUM]");
    if (s.snap && s.mode == ChordPlayMode::Free) t.str("  [SNAP]");
    return t.n;
}

// 16x2 LCD: line 1 "E  Em9      3/14", line 2 "C MAJ SMART  7th".
inline void formatChordLcd(char line1[17], char line2[17], const ChordDisplayState& s) {
    using namespace display_detail;
    {   // Line 1: key name in 3 columns, chord name, position right-aligned.
        char pos[12];
        Text p(pos, sizeof(pos));
        if (s.hasChord && s.count) { p.num(s.index + 1u); p.put('/'); p.num(s.count); }
        char name[24];
        if (s.hasChord) formatDisplayChord(name, sizeof(name), s);
        else { name[0] = '-'; name[1] = '-'; name[2] = 0; }
        Text t(line1, 17);
        if (s.hasChord) {
            t.str(s.keyPc < 12 ? displaySpeller(s).text(s.keyPc).c_str() : "?");
            while (t.n < 3) t.put(' ');
        }
        const size_t room = 16u - t.n - (p.n ? p.n + 1u : 0u);
        for (size_t i = 0; name[i] && i < room; ++i) t.put(name[i]);
        if (p.n) { while (t.n + p.n < 16u) t.put(' '); t.str(pos); }
    }
    {   // Line 2: tonic, scale and mode on the left; colour/family/shape right.
        const unsigned mode = static_cast<unsigned>(s.mode);
        const char* right =
            s.mode == ChordPlayMode::Smart ? pick(kColourShortNames, static_cast<unsigned>(s.colour)) :
            s.mode == ChordPlayMode::Free ? pick(kChordFamilyShortNames, static_cast<unsigned>(s.family)) :
            typeName(s.fixedType);
        const size_t rn = length(right);
        char left[24];
        for (unsigned attempt = 0; attempt < 2; ++attempt) {
            Text l(left, sizeof(left));
            if (s.mode != ChordPlayMode::Fixed) {
                l.str(s.tonic < 12 ? displaySpeller(s).text(s.tonic).c_str() : "?");
                l.put(' ');
                l.str(pick(kModeShortNames, static_cast<unsigned>(s.scale)));
                l.put(' ');
            }
            l.str(attempt ? pick(kPlayModeTinyNames, mode) : pick(kPlayModeNames, mode));
            if (l.n + 1u + rn <= 16u) break;
        }
        Text t(line2, 17);
        for (size_t i = 0; left[i] && t.n + 1u + rn <= 16u; ++i) t.put(left[i]);
        while (t.n + rn < 16u) t.put(' ');
        t.str(right);
    }
}
} // namespace mpk225
