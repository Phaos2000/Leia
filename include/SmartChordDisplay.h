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
    "HMIN","MMIN","PMAJ","PMIN","CHR"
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
enum class ChordPlayMode : uint8_t { Fixed, Smart, Free, Count };

inline constexpr const char* kPlayModeNames[] = {"FIXED", "SMART", "FREE"};
inline constexpr const char* kPlayModeTinyNames[] = {"FX", "SM", "FR"};
inline constexpr const char* kScaleLongNames[] = {
    "Major", "Dorian", "Phrygian", "Lydian", "Mixolydian", "Minor", "Locrian",
    "Harmonic minor", "Melodic minor", "Major pentatonic", "Minor pentatonic", "Chromatic"
};
// On screen the colour is EXTENSIONS and Lush is "11ths & 13ths"; the voicing Open is drop-2-and-4 and
// Smooth is voice leading; the range "In key + spice" is "In key + chromatic". The enum names stay.
inline constexpr const char* kColourNames[] = {"Triads", "7ths", "9ths", "11ths & 13ths"};
inline constexpr const char* kColourShortNames[] = {"TRI", "7th", "9th", "11/13"};
inline constexpr const char* kVoicingNames[] = {"Close", "Drop-2-and-4", "Wide", "Voice leading", "Drop-2", "Rootless"};
inline constexpr const char* kRangeNames[] = {"In key", "In key + chromatic", "Anything"};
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
    uint8_t index = 0;          // 0-based position in the list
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

// "Em9", "C", "Cm", "Cmaj7/E", "D7/F#". Returns the length written.
inline size_t formatChordName(char* out, size_t cap, uint8_t root, ChordType type, uint8_t bass) {
    display_detail::Text t(out, cap);
    if (root > 11 || static_cast<unsigned>(type) >= static_cast<unsigned>(ChordType::Count)) {
        t.str("?");
        return t.n;
    }
    t.str(kTonicNames[root]);
    if (type == ChordType::Minor) t.put('m');
    else if (type != ChordType::Major) t.str(kChords[static_cast<unsigned>(type)].name);
    if (bass < 12 && bass != root) { t.put('/'); t.str(kTonicNames[bass]); }
    return t.n;
}

// Console line, e.g.
// "SMART  C Major  7ths  In key + chromatic  Voice leading   E: Em9 (3/14)  [BASS]  [LATCH]"
inline size_t formatChordStatusLine(char* out, size_t cap, const ChordDisplayState& s) {
    using namespace display_detail;
    Text t(out, cap);
    t.str(pick(kPlayModeNames, static_cast<unsigned>(s.mode)));
    t.spaces(2);
    if (s.mode == ChordPlayMode::Fixed) {
        t.str(typeName(s.fixedType));
    } else {
        t.str(tonicName(s.tonic));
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
        t.str(tonicName(s.keyPc));
        t.str(": ");
        char name[24];
        formatChordName(name, sizeof(name), s.root, s.type, s.bass);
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
        if (s.hasChord) formatChordName(name, sizeof(name), s.root, s.type, s.bass);
        else { name[0] = '-'; name[1] = '-'; name[2] = 0; }
        Text t(line1, 17);
        if (s.hasChord) { t.str(tonicName(s.keyPc)); while (t.n < 3) t.put(' '); }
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
                l.str(tonicName(s.tonic));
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
