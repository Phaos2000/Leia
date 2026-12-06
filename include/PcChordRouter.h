#pragma once
// Host-side chord router of the Leia Windows app (tools/leia_app_win.cpp). Not firmware; no
// device writes. It reads any MIDI input and assumes no particular keyboard.
//
// Pass-through rule: everything that is not a key on the keybed channel (or a control the
// user chose to give to the chord logic) leaves unchanged: pads, channel pressure, CCs,
// pitch bend, system common and real-time bytes, and whole SysEx messages.
#include "ChordEngine.h"
#include "ChordPins.h"
#include "ChordTrail.h"
#include "ChordFamilies.h"
#include "ChordMemory.h"
#include "MidiClockFollower.h"
#include "MidiLearn.h"
#include "SmartChordDisplay.h"
#include "DesktopSmartChordMap.h"
#include "SmartHarmony.h"
#include "Tuning.h"
#include "VoicingPlanner.h"
#include <algorithm>
#include <array>
#include <bitset>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#ifdef _MSC_VER
#include <io.h>  // _commit: flush a written file to the disk
#endif
#include <sstream>
#include <string>
#include <vector>

using namespace mpk225;  // the shared chord engine keeps its old namespace (see DESIGN.md)

inline uint32_t pack(uint8_t status, uint8_t key, uint8_t velocity) {
    return static_cast<uint32_t>(status) |
           (static_cast<uint32_t>(key) << 8) |
           (static_cast<uint32_t>(velocity) << 16);
}

inline std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

inline bool parseUnsigned(const std::string& text, unsigned max, unsigned& result) {
    if (text.empty() || text.size() > 6) return false;
    unsigned value = 0;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10u + static_cast<unsigned>(c - '0');
    }
    if (value > max) return false;
    result = value;
    return true;
}

inline std::vector<std::string> splitComma(const std::string& text) {
    std::vector<std::string> parts;
    std::string piece;
    std::istringstream in(text);
    while (std::getline(in, piece, ',')) {
        while (!piece.empty() && std::isspace(static_cast<unsigned char>(piece.back()))) piece.pop_back();
        size_t start = 0;
        while (start < piece.size() && std::isspace(static_cast<unsigned char>(piece[start]))) ++start;
        parts.push_back(piece.substr(start));
    }
    return parts;
}

// ---- name tables (enum order) ------------------------------------------------
inline constexpr const char* const kModeWords[] = {"fixed", "smart", "free", "sketch"};
inline constexpr const char* const kScaleWords[] = {
    "major", "dorian", "phrygian", "lydian", "mixolydian", "minor", "locrian",
    "harmonic-minor", "melodic-minor", "major-pentatonic", "minor-pentatonic", "chromatic",
    "locrian-natural-6",
    "ionian-sharp-5",
    "ukrainian-dorian",
    "phrygian-dominant",
    "lydian-sharp-2",
    "altered-diminished",
    "dorian-flat-2",
    "lydian-augmented",
    "lydian-dominant",
    "mixolydian-flat-6",
    "locrian-natural-2",
    "altered",
    "harmonic-major",
    "hungarian-minor",
    "double-harmonic",
    "okinawan",
    "blues",
    "whole-tone",
    "diminished-half-whole",
    "diminished-whole-half",
    "japanese-in",
    "japanese-yo",
    "hirajoshi",
    "slendro",
    "marwa",
    "purvi",
    "todi",
    "messiaen-3",
    "messiaen-4",
    "messiaen-5",
    "messiaen-6",
    "messiaen-7", "anchihoye"};
// File words. Older files used colour=, lush, open, smooth and spice: those still read (see the parsers).
inline constexpr const char* const kColourWords[] = {"triads", "7ths", "9ths", "11ths-13ths"};
inline constexpr const char* const kVoicingWords[] = {"close", "drop-2-and-4", "wide", "voice-leading", "drop2", "rootless", "original"};
inline constexpr const char* const kRangeWords[] = {"in-key", "chromatic", "anything"};
inline constexpr const char* const kLayoutWords[] = {"chromatic", "degrees"};
inline constexpr const char* const kFamilyWords[] = {
    "major", "minor", "dominant", "altered", "sus", "dim", "sixths", "quartal"};
inline constexpr const char* const kKnobNames[] = {"K1 CHORD", "K2 EXTENSIONS/FAMILY", "K3 VOICING", "K4 SCALE"};
static_assert(sizeof(kVoicingWords) / sizeof(kVoicingWords[0]) == static_cast<unsigned>(VoicingStyle::Count),
              "voicing words");
static_assert(sizeof(kScaleWords) / sizeof(kScaleWords[0]) ==
              static_cast<unsigned>(ScaleMode::Count), "scale words");
static_assert(sizeof(kFamilyWords) / sizeof(kFamilyWords[0]) ==
              static_cast<unsigned>(ChordFamily::Count), "family words");

template <size_t N>
inline bool findWord(const char* const (&table)[N], const std::string& text, unsigned& index) {
    const std::string wanted = lower(text);
    for (unsigned i = 0; i < N; ++i)
        if (wanted == table[i]) { index = i; return true; }
    return false;
}

// "maj7#11" is C E G B F# in every file, old or new (the old shape C E B D F# is maj9#11).
inline bool tryParseChord(const std::string& name, ChordType& out) {
    for (unsigned n = 0; n < static_cast<unsigned>(ChordType::Count); ++n)
        if (name == kChords[n].name) { out = static_cast<ChordType>(n); return true; }
    const std::string folded = lower(name);
    unsigned match = static_cast<unsigned>(ChordType::Count);
    for (unsigned n = 0; n < static_cast<unsigned>(ChordType::Count); ++n) {
        if (lower(kChords[n].name) != folded) continue;
        if (match != static_cast<unsigned>(ChordType::Count)) return false;
        match = n;
    }
    if (match == static_cast<unsigned>(ChordType::Count)) return false;
    out = static_cast<ChordType>(match);
    return true;
}
inline bool tryParseTonic(const std::string& name, uint8_t& out) {
    const char* notes[] = {"C","C#","Db","D","D#","Eb","E","F",
                           "F#","Gb","G","G#","Ab","A","A#","Bb","B"};
    const uint8_t values[] = {0,1,1,2,3,3,4,5,6,6,7,8,8,9,10,10,11};
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        if (lower(name) == lower(notes[i])) { out = values[i]; return true; }
    return false;
}
inline bool tryParseScale(const std::string& name, ScaleMode& out) {
    unsigned i = 0;
    if (lower(name) == "aeolian" || lower(name) == "natural-minor" || lower(name) == "natural minor") { out = ScaleMode::NaturalMinor; return true; }
    if (lower(name) == "messiaen-1") { out = ScaleMode::WholeTone; return true; }
    if (lower(name) == "messiaen-2") { out = ScaleMode::DiminishedHalfWhole; return true; }
    if (lower(name) == "bhairav") { out = ScaleMode::DoubleHarmonic; return true; }
    if (lower(name) == "dorian-sharp-4") { out = ScaleMode::UkrainianDorian; return true; }
    // Cultural aliases resolve to existing rooted pitch sets, never extra picker entries.
    const std::string alias = lower(name);
    struct Alias { const char* name; ScaleMode mode; };
    static constexpr Alias aliases[] = {
        {"tizita-major", ScaleMode::MajorPentatonic},
        {"tizita-minor", ScaleMode::Hirajoshi},
        {"bati-major", ScaleMode::Okinawan},
        {"bati-minor", ScaleMode::MinorPentatonic},
        {"ambassel", ScaleMode::JapaneseIn},
        {"ambassel-ii", ScaleMode::JapaneseYo}
    };
    for (const auto& a : aliases) {
        std::string spaced = a.name;
        std::replace(spaced.begin(), spaced.end(), '-', ' ');
        if (alias == a.name || alias == spaced) { out = a.mode; return true; }
    }
    if (!findWord(kScaleWords, name, i)) return false;
    out = static_cast<ScaleMode>(i);
    return true;
}
inline bool tryParseColour(const std::string& name, ChordColour& out) {
    unsigned i = 0;
    const std::string n = lower(name);
    if (n == "sevenths") i = 1;
    else if (n == "ninths") i = 2;
    else if (n == "lush") i = 3;  // older files
    else if (!findWord(kColourWords, n, i)) return false;
    out = static_cast<ChordColour>(i);
    return true;
}
inline bool tryParseVoicing(const std::string& name, VoicingStyle& out) {
    unsigned i = 0;
    const std::string n = lower(name);
    if (n == "drop-2") i = static_cast<unsigned>(VoicingStyle::Drop2);
    else if (n == "open") i = static_cast<unsigned>(VoicingStyle::Open);      // older files
    else if (n == "smooth") i = static_cast<unsigned>(VoicingStyle::Smooth);  // older files
    else if (!findWord(kVoicingWords, n, i)) return false;
    out = static_cast<VoicingStyle>(i);
    return true;
}
inline bool tryParseRange(const std::string& name, ChordRange& out) {
    unsigned i = 0;
    if (lower(name) == "spice") i = static_cast<unsigned>(ChordRange::InKeyPlusSpice);  // older files
    else if (!findWord(kRangeWords, name, i)) return false;
    out = static_cast<ChordRange>(i);
    return true;
}
inline bool tryParseLayout(const std::string& name, KeyLayout& out) {
    unsigned i = 0;
    if (!findWord(kLayoutWords, name, i)) return false;
    out = static_cast<KeyLayout>(i);
    return true;
}
inline bool tryParseFamily(const std::string& name, ChordFamily& out) {
    unsigned i = 0;
    if (!findWord(kFamilyWords, name, i) && !findWord(kChordFamilyShortNames, name, i)) return false;
    out = static_cast<ChordFamily>(i);
    return true;
}
inline bool tryParseMode(const std::string& name, ChordPlayMode& out) {
    unsigned i = 0;
    if (!findWord(kModeWords, name, i)) return false;
    out = static_cast<ChordPlayMode>(i);
    return true;
}
inline bool tryParseSwitch(const std::string& name, bool& out) {
    const std::string n = lower(name);
    if (n == "on" || n == "1" || n == "yes" || n == "true") { out = true; return true; }
    if (n == "off" || n == "0" || n == "no" || n == "false") { out = false; return true; }
    return false;
}

// Extra bass: one note an octave below the lowest note. A full 5-voice chord
// first drops the upper copy of the bass pitch class (else its top note).
inline void addBass(uint8_t* notes, uint8_t& count) {
    if (!count || notes[0] < 12) return;
    // Six voices: lower the bass without losing any harmonic pitch.
    if (count == 6) { notes[0] -= 12; return; }
    if (count >= 5) {
        unsigned drop = count - 1u;
        for (unsigned i = count - 1u; i > 0; --i)
            if (notes[i] % 12u == notes[0] % 12u) { drop = i; break; }
        for (unsigned i = drop; i + 1 < count; ++i) notes[i] = notes[i + 1];
        --count;
    }
    for (unsigned i = count; i > 0; --i) notes[i] = notes[i - 1];
    notes[0] = static_cast<uint8_t>(notes[1] - 12u);
    ++count;
}

// Extra bass under a rootless voicing: the chord root just below the lowest note
// (where the root would sit if it were played), so BASS supplies the missing root.
inline void addRootBass(uint8_t* notes, uint8_t& count, uint8_t rootPc, bool sixNoteShape = false) {
    if (!count || count >= (sixNoteShape ? 6 : 5) || rootPc >= 12) { addBass(notes, count); return; }
    int b = static_cast<int>(notes[0]) - 1;
    while (b >= 0 && static_cast<unsigned>(b) % 12u != rootPc) --b;
    if (b < 0) return;
    for (unsigned i = count; i > 0; --i) notes[i] = notes[i - 1];
    notes[0] = static_cast<uint8_t>(b);
    ++count;
}

// Note name with octave, e.g. "Bb3". middleC is the octave number shown for MIDI note 60: 3, 4 or 5
// (programs differ; some call note 60 C5). Saved as middlec=; anything else shows as 4.
// Every note name the app shows goes through here. Display only: the MIDI notes never change.
inline constexpr unsigned kMiddleCDefault = 4;
inline bool middleCOk(unsigned middleC) { return middleC >= 3 && middleC <= 5; }
// With a speller the letter follows the key (SmartChordDisplay.h) and the octave number follows the
// letter, so MIDI 59 spelled Cb is "Cb4" (Cb belongs to the octave of the C above it).
inline std::string noteNameOctave(uint8_t midi, unsigned middleC, const NoteSpeller& sp) {
    if (!middleCOk(middleC)) middleC = kMiddleCDefault;
    const SpelledNote n = sp.of(midi % 12u);
    const int natural = static_cast<int>(midi) - n.acc;
    const int octave = (natural >= 0 ? natural / 12 : (natural - 11) / 12) - 5 + static_cast<int>(middleC);
    return std::string(noteText(n).c_str()) + std::to_string(octave);
}
inline std::string noteNameOctave(uint8_t midi, unsigned middleC) {
    return noteNameOctave(midi, middleC, plainSpeller());
}
inline std::string noteNamesText(const uint8_t* notes, unsigned count, unsigned middleC, const NoteSpeller& sp) {
    std::string out;
    for (unsigned i = 0; i < count; ++i) {
        if (i) out += ' ';
        out += noteNameOctave(notes[i], middleC, sp);
    }
    return out;
}
inline std::string noteNamesText(const uint8_t* notes, unsigned count, unsigned middleC) {
    return noteNamesText(notes, count, middleC, plainSpeller());
}

// The chord knob (K1-K4, see kChordKnobCc) the user taught the chord logic. Pads are never
// taken: they always pass straight through to the music program.
struct Controls {
    uint8_t knobChannel = 0;                     // 0-based: MIDI channel 1
    int knobs[4] = {-1, -1, -1, -1};             // CC numbers; -1 = not learned
};

// One strummed note still to play: when, which key's chord it belongs to, the pitch and velocity. cut: the
// note before it in the strum, which ONE STEP ends as this one starts (0xFF: none). repeats is fixed at 1
// (play the chord once, a strum); a later arpeggiator can use it without changing the data.
struct PendingNote {
    uint64_t due;
    uint8_t key;
    uint8_t note;
    uint8_t velocity;
    uint8_t cut = 0xFF;
    uint8_t repeats = 1;
    // STRUM release 2: the clock tick this note is placed on (a strum in note values of one tick or longer,
    // while CLOCK IN runs); due then follows the clock's line as ticks arrive. -1: placed in ms, due is fixed.
    double tick = -1;
    bool bass = false, cutBass = false;
    bool sequence = false;
};

// STRUM's settings (strum-plan.md 1.1-1.3). RATE: the gap between notes in ms, or VELOCITY (0): 5 ms hit
// hard, 25 ms soft, as before. DIRECTION: which pitch goes first; ALTERNATE flips every new chord and goes
// back to UP after 500 ms with no chord key down. NOTE LENGTH: RING (every note sounds until its key is
// released) or ONE STEP (each note ends as the next starts; the last at key-up).
enum class StrumDirection : uint8_t { Up = 0, Down = 1, Alternate = 2, Count = 3 };
enum class StrumLength : uint8_t { Ring = 0, OneStep = 1, Count = 2 };
inline constexpr unsigned kStrumVelocity = 0;
inline constexpr unsigned kStrumRates[] = {2, 3, 5, 8, 10, 15, 20, 30, 40, 50, 75, 100,
                                           150, 200, 300, 500, 750, 1000, 1500, 2000};
inline constexpr unsigned kStrumRateCount = sizeof(kStrumRates) / sizeof(kStrumRates[0]);
inline constexpr uint64_t kAlternateResetMs = 500;
inline constexpr const char* kStrumDirectionWords[] = {"up", "down", "alternate"};   // settings file
inline constexpr const char* kStrumLengthWords[] = {"ring", "onestep"};
inline bool strumRateValid(unsigned ms) {
    if (ms == kStrumVelocity) return true;
    for (unsigned r : kStrumRates) if (r == ms) return true;
    return false;
}

// STRUM release 2 (strum-plan.md 2.4): RATE as a note value, used while SYNC TO TEMPO is on (M132/M134);
// with it off RATE is the ms list above. 27 values, longest first. Lengths are in sixteenths of a
// clock tick (24 ticks to the quarter note), so every value is a whole number: 1/n is 1536/n, TRIPLET two
// thirds of that, DOTTED one and a half times. box: the short form (Q221); list: the full words; word: the
// settings file's strumrate= (any letter case).
struct NoteValue {
    unsigned sixteenths;
    const char* box;
    const char* list;
    const char* word;
};
inline constexpr NoteValue kNoteValues[] = {
    {2304, "1/1D", "1/1 DOTTED", "1/1d"},      {1536, "1/1", "1/1", "1/1"},         {1152, "1/2D", "1/2 DOTTED", "1/2d"},
    {1024, "1/1T", "1/1 TRIPLET", "1/1t"},     {768, "1/2", "1/2", "1/2"},          {576, "1/4D", "1/4 DOTTED", "1/4d"},
    {512, "1/2T", "1/2 TRIPLET", "1/2t"},      {384, "1/4", "1/4", "1/4"},          {288, "1/8D", "1/8 DOTTED", "1/8d"},
    {256, "1/4T", "1/4 TRIPLET", "1/4t"},      {192, "1/8", "1/8", "1/8"},          {144, "1/16D", "1/16 DOTTED", "1/16d"},
    {128, "1/8T", "1/8 TRIPLET", "1/8t"},      {96, "1/16", "1/16", "1/16"},        {72, "1/32D", "1/32 DOTTED", "1/32d"},
    {64, "1/16T", "1/16 TRIPLET", "1/16t"},    {48, "1/32", "1/32", "1/32"},        {36, "1/64D", "1/64 DOTTED", "1/64d"},
    {32, "1/32T", "1/32 TRIPLET", "1/32t"},    {24, "1/64", "1/64", "1/64"},        {18, "1/128D", "1/128 DOTTED", "1/128d"},
    {16, "1/64T", "1/64 TRIPLET", "1/64t"},    {12, "1/128", "1/128", "1/128"},     {9, "1/256D", "1/256 DOTTED", "1/256d"},
    {8, "1/128T", "1/128 TRIPLET", "1/128t"},  {6, "1/256", "1/256", "1/256"},      {4, "1/256T", "1/256 TRIPLET", "1/256t"},
};
inline constexpr unsigned kNoteValueCount = sizeof(kNoteValues) / sizeof(kNoteValues[0]);
inline constexpr unsigned kNoteValueDefault = 24;      // 1/128 TRIPLET, about 10 ms at 120 BPM
inline constexpr unsigned kTickSixteenths = 16;        // values this long or longer are placed in clock ticks
inline constexpr unsigned kTempoMin = 20, kTempoMax = 300, kTempoDefault = 120;
// A note value's length in ms at a tick length in microseconds.
inline double noteValueMs(unsigned index, double usPerTick) {
    return kNoteValues[index < kNoteValueCount ? index : kNoteValueDefault].sixteenths / 16.0 * usPerTick / 1000.0;
}
inline double usPerTickAtBpm(double bpm) { return bpm > 0 ? 60e6 / (midiclock::kTicksPerQuarter * bpm) : 0.0; }
inline bool tryParseNoteValue(const std::string& value, unsigned& index) {
    std::string v;
    for (char c : value) v += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    for (unsigned i = 0; i < kNoteValueCount; ++i)
        if (v == kNoteValues[i].word) { index = i; return true; }
    return false;
}
// Which gap a strum uses (it keeps it to its last note): a note value placed in clock ticks, a note value in
// ms from a tempo (the running clock's or TEMPO's), or RATE's ms while SYNC TO TEMPO is off.
enum class StrumGapSource : uint8_t { Fixed = 0, Tempo = 1, Ticks = 2 };

// Where a note came from: the MIDI keyboard, or the PC keyboard through the play pad (QwertyKeys.h).
enum class KeySource : uint8_t { Midi = 0, Pc = 1 };
inline constexpr uint8_t sourceBit(KeySource s) { return static_cast<uint8_t>(1u << static_cast<unsigned>(s)); }

struct ChordRouter {
    ChordEngine engine;
    ChordEngine bassEngine;
    // KEYBOARD CHANNEL: the channel whose notes make chords (0 = MIDI channel 1, where most keyboards
    // send their keys; kAnyChannel: every channel). SEND CHANNEL: where chords go out (kSameChannel: the
    // keyboard channel, channel 1 with ANY). Notes on other channels pass through unchanged.
    static constexpr uint8_t kAnyChannel = 16, kSameChannel = 16;
    uint8_t inputChannel = 0;
    uint8_t sendChannel = kSameChannel;
    uint8_t bassChannel = kSameChannel;
    bool chordInput(uint8_t channel) const { return inputChannel == kAnyChannel || channel == inputChannel; }
    // The channel the play pad's keys arrive on (the keyboard channel; channel 1 with ANY).
    uint8_t keysChannel() const { return inputChannel < 16 ? inputChannel : 0; }
    // A chord key held raw (in OFF) on the keyboard channel, or on any channel with ANY.
    bool rawKeyDown(unsigned note) const {
        if (inputChannel < 16) return rawDown(inputChannel, note);
        for (unsigned c = 0; c < 16; ++c)
            if (rawDown(c, note)) return true;
        return false;
    }
    uint32_t emitted = 0;
    ChordPlayMode mode = ChordPlayMode::Fixed;  // main() starts in SMART
    DesktopSmartChordMap map;
    VoicingStyle style = VoicingStyle::Close;  // CLOSE by default; a settings file keeps its own voicing=
    ChordFamily family = ChordFamily::Major;
    unsigned shape = 0;
    bool snap = false;
    KeyLayout layout = KeyLayout::Chromatic;
    bool bassNote = false, latch = false, strum = false;
    bool humanize = false;
    uint32_t humanSeed = 0xA341316Cu;
    unsigned humanRandom(unsigned limit) {
        humanSeed ^= humanSeed << 13; humanSeed ^= humanSeed >> 17; humanSeed ^= humanSeed << 5;
        return humanSeed % limit;
    }
    uint8_t humanVelocity(uint8_t velocity, bool top) {
        if (!humanize) return velocity;
        const int change = top ? 6 + static_cast<int>(humanRandom(5)) : static_cast<int>(humanRandom(11)) - 5;
        return static_cast<uint8_t>(std::clamp(static_cast<int>(velocity) + change, 1, 127));
    }
    unsigned strumMs = kStrumVelocity;              // RATE with SYNC TO TEMPO off: a kStrumRates value, or VELOCITY
    StrumDirection strumDir = StrumDirection::Up;   // DIRECTION
    StrumLength strumLength = StrumLength::Ring;    // NOTE LENGTH
    // STRUM release 2 (strum-plan.md 2.1-2.7, M132/M134). syncTempo: SYNC TO TEMPO, RATE's unit (on: the
    // note value strumRate, at the running clock's tempo or else TEMPO's; off: strumMs). clock: the
    // follower fed from CLOCK IN (clockByte); clockPort: CLOCK IN's port name (empty: NONE). tempo: TEMPO in
    // BPM, always set; greyed in MENU while CLOCK IN is a port (M136); while the clock runs its tempo is used, and when the clock
    // stops or is lost TEMPO keeps the clock's last tempo (keepClockTempo). Nothing from CLOCK IN is passed on.
    bool syncTempo = false;
    unsigned strumRate = kNoteValueDefault;
    midiclock::MidiClockFollower clock;
    std::string clockPort;
    unsigned tempo = kTempoDefault;
    StrumGapSource lastGapSource = StrumGapSource::Fixed;  // the last strum's (tests and the status line)
    // The tuning table: cents per key from a tuned preset or LOAD .SCL, which SAVE .SCL writes for the
    // instrument to load. Nothing is sent to a device; the chords follow SCALE either way (Tuning.h).
    tuning::TuningTable tuning;
    // ALTERNATE: the next new chord goes DOWN; lastStrumDown: the last strum went down (a CHORD SELECT
    // replay keeps it); lastKeyUp: when the last chord key went up (both sources; LATCH does not count).
    bool altNextDown = false, lastStrumDown = false;
    uint64_t lastKeyUp = 0;
    Controls controls;
    unsigned middleC = kMiddleCDefault;  // octave number shown for MIDI note 60 (C3, C4 or C5); display only
    // OFF: everything passes through unchanged, keys included. rawHeld[source][channel][note] marks
    // notes whose note-on went out raw (in OFF, or passed through on another channel), so their
    // note-off also goes out raw after leaving OFF, and releaseSource() / releaseRawHeld() can end
    // them if the input goes away. Kept per source (MIDI keyboard, PC keyboard): a note both hold
    // goes out once and ends when the last of them lets go.
    bool bypass = false;
    std::bitset<128> rawHeld[2][16]{};  // bits, not bools: keeps the router small enough to copy on the stack
    bool rawDown(unsigned channel, unsigned note) const {
        return rawHeld[0][channel & 15u][note & 127u] || rawHeld[1][channel & 15u][note & 127u];
    }
    // Chord keys (on inputChannel) from two sources: bit 1 << source per key, never a count, so a
    // duplicate note-on or a lost note-off cannot leave a chord stuck. The chord ends when both bits
    // are clear. pressBits gathers every source that held the key during one press; a key that goes
    // into LATCH keeps them in latchedFrom, so releasing one source also ends its latched chords.
    uint8_t heldBits[128]{};
    uint8_t pressBits[128]{};
    uint8_t latchedFrom[128]{};
    uint32_t sysexForwarded = 0;
    std::string inputPort;                      // matched by exact name, then by prefix; empty = none chosen
    // The user picked inputPort (inputchosen=on; an empty inputPort then means NONE, play pad only).
    // Off: the app picks an input by itself each time the port list changes and shows it as (AUTO),
    // so a keyboard plugged in later is still found.
    bool inputChosen = false;
    bool protectInput = true;                   // never open an output named like the input (protectinput=)
    std::string outputPort = "loopMIDI Port";  // the virtual port the music program opens
    // The user picked outputPort (outputchosen=on). Off: the app follows defaultOutputPort(), so the
    // Leia port is used when its driver is installed and "loopMIDI Port" otherwise.
    bool outputChosen = false;
    VoicedChord previous{};
    unsigned fallbacks = 0;
    int lastKey = -1;
    unsigned keyPresses = 0;  // counts every chord key press, so a view can tell a repeat of the same key
    unsigned chordSteps = 0;  // counts chord-knob steps, so the view can show the key being changed
    uint8_t lastVelocity = 100;
    // The notes of the last chord sent (BASS note included, strummed notes too), low to high.
    uint8_t sentNotes[6]{};
    uint8_t sentCount = 0;
    int sentKey = -1;  // the physical key that played it
    NoteSpeller sentSpeller = plainSpeller();  // how those notes are spelled on screen
    // The key's own spelling (C major's in FIXED mode): E major shows G#, not Ab.
    // Router and view run on the desktop owner thread. Spelling is independent
    // of other settings and of the user's stored chord choices.
    mutable NoteSpeller cachedKeySpeller_{};
    mutable uint8_t cachedSpellerTonic_ = 0xFF;
    mutable ScaleMode cachedSpellerScale_ = ScaleMode::Count;
    NoteSpeller keySpeller() const {
        if (mode == ChordPlayMode::Fixed) return plainSpeller();
        const auto& s = map.settings();
        if (s.tonic != cachedSpellerTonic_ || s.scale != cachedSpellerScale_) {
            cachedKeySpeller_ = makeSpeller(s.tonic, s.scale);
            cachedSpellerTonic_ = s.tonic;
            cachedSpellerScale_ = s.scale;
        }
        return cachedKeySpeller_;
    }
    // Chord memory (docs\CHORD_MEMORY_STAGES_2_4.md): what was played last, exactly (a chord, a single-note
    // fallback, or one note sent raw on the chord channel), so STORE saves it; lastPlayedCount counts them.
    // Eight consecutive white keys, starting at an assignable natural MIDI note.
    // The eighth is a real, distinct trigger one octave above the first.
    unsigned sketchStart = 60;
    static bool validSketchStart(unsigned n) {
        return n <= 115 && whiteSketchKey(n);
    }
    static bool whiteSketchKey(unsigned n) {
        constexpr unsigned mask = (1u<<0)|(1u<<2)|(1u<<4)|(1u<<5)|(1u<<7)|(1u<<9)|(1u<<11);
        return n <= 127 && (mask & (1u << (n % 12u)));
    }
    int sketchCell(unsigned n) const {
        if (!validSketchStart(sketchStart) || n < sketchStart || n > sketchStart + 12 || !whiteSketchKey(n)) return -1;
        int c = 0;
        for (unsigned k = sketchStart; k < n; ++k) if (whiteSketchKey(k)) ++c;
        return c;
    }
    static std::vector<unsigned> sketchStarts() {
        std::vector<unsigned> keys;
        for (unsigned n = 0; n <= 115; ++n) if (validSketchStart(n)) keys.push_back(n);
        return keys;
    }
    // Distinct physical keys use the chord engine's existing pitch reference counts.
    // Identical triggers from different MIDI channels/PC are jointly held, never replayed
    // or released until the last source lets go. Each hold keeps an immutable item copy.
    struct SketchHold {
        uint32_t owners = 0;  // MIDI ch 0..15, PC bit 16
        uint64_t serial = 0;
        int index = -1;
        MemoryItem item{};
    };
    SketchHold sketchHolds[128]{};
    uint64_t sketchSerial = 0;
    uint16_t sketchSustain = 0;
    const SketchHold* latestSketchHold() const {
        const SketchHold* latest = nullptr;
        for (const auto& h : sketchHolds)
            if (h.owners && (!latest || h.serial > latest->serial)) latest = &h;
        return latest;
    }
    bool sketchCellPlaying(int index, const MemoryItem& item) const {
        for (const auto& h : sketchHolds)
            if (h.owners && h.index == index && h.item == item) return true;
        return false;
    }
    void clearSketchHolds() {
        for (auto& h : sketchHolds) h = SketchHold{};
    }
    MemoryItem lastPlayed{};
    unsigned lastPlayedCount = 0;
    // lastHeard: the last played was only heard (auditionOn: a sketch cell or a FITS NEXT suggestion held),
    // so FITS NEXT does not rank from it and does not re-rank under the pointer on release (bug 2).
    bool lastHeard = false;
    // The audition voice: the notes a memory cell or a WHAT FITS cell is sounding, on the chord channel.
    uint8_t auditionNotes[MemoryItem::kMaxNotes]{};
    uint8_t auditionCount = 0;
    std::bitset<128> sequenceHeld;
    uint8_t sequenceChannel=0;
    bool sequenceDown=false,sequenceOneStep=false;
    uint64_t sequencePanicEpoch=0;
    std::vector<std::string> log;
    bool dirty = true;
    std::vector<PendingNote> pending;
    bool sounding[128]{};
    bool bassSounding[128]{};
    std::vector<uint8_t> latched;
    int knobLast[4] = {-1, -1, -1, -1};
    int knobTravel[4] = {0, 0, 0, 0};       // knob values moved since the last step
    static constexpr int kKnobStepSize = 8;  // knob values per step (about 16 steps per full turn)
    // Relative (endless) encoders send a direction, not a position. 0: absolute; 1: two's complement
    // (1-63 = clockwise, 65-127 = counter-clockwise, as 1 / 127); 2: offset 64 (65 = clockwise,
    // 63 = counter-clockwise). Found from the values: an absolute knob never sends the same value twice
    // in a row except at its ends (0, 127), so a repeated 1-15 means two's complement and a repeated
    // 49-79 (not 64) means offset 64. Relearning or CLEAR starts again as absolute.
    int knobRel[4] = {0, 0, 0, 0};
    static constexpr int kRelStepSize = 2;  // relative clicks per step
    // The last value from each learned control (indexed by LearnTarget; a key or pad shows its velocity,
    // 0 on release), kept in OFF too, so the window can show the control arriving. -1 = nothing since it
    // was learned.
    int learnedSeen[kLearnTargets] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
    // Presses of the learned saved-list buttons (STORE, NEXT, PREVIOUS, PAGE <, PAGE >) not yet run: one
    // count per LearnTarget. The router does not own the saved list; the app takes them after each
    // message (takeListPresses) and runs them in order of LearnTarget.
    uint8_t listPresses[kLearnTargets]{};
    // The presses waiting for target t, cleared.
    unsigned takeListPresses(LearnTarget t) {
        const unsigned n = listPresses[static_cast<int>(t)];
        listPresses[static_cast<int>(t)] = 0;
        return n;
    }
    // Chord memory (ChordTrail.h, ChordPins.h) and the learned PIN LAST / UNDO PIN controls.
    ChordTrail trail;
    ChordPins pins;
    MidiActions actions;
    SwitchPedal selectPedal;  // CHORD SELECT: tells a 0/127 switch pedal from a knob (MidiLearn.h)

    std::string keyName(uint8_t key) const { return noteNameOctave(key, middleC, keySpeller()); }
    std::string pinLabel(uint8_t key) const {
        const PinnedChord* p = pins.find(key);
        if (!p) return "";
        return p->name.empty() ? noteNamesText(p->notes, p->count, middleC) : p->name;
    }
    // A click on Trail cell i (0 = newest): unpins the key if it holds exactly that chord, else pins it.
    bool pinTrail(int i) {
        if (mode == ChordPlayMode::Sketch && !bypass) return false;
        if (i < 0 || i >= trail.size) return false;
        const TrailEntry e = trail.newest(i);
        if (pins.holds(e.key, e.notes, e.count)) {
            pins.unpin(e.key);
            note("UNPIN: " + keyName(e.key) + " follows the chord settings again");
        } else {
            pins.set(e.key, e.notes, e.count, e.name);
            note("PIN: " + keyName(e.key) + " now always plays " + e.name + " (" +
                 noteNamesText(e.notes, e.count, middleC) + ")");
        }
        return true;
    }
    // PIN LAST: pins the newest Trail chord to its key (never unpins).
    void pinNewest() {
        if (mode == ChordPlayMode::Sketch && !bypass) return;
        if (trail.empty()) { note("PIN LAST: play a chord first"); return; }
        const TrailEntry& e = trail.newest(0);
        if (pins.holds(e.key, e.notes, e.count)) {
            note("PIN LAST: " + keyName(e.key) + " already keeps " + e.name);
            return;
        }
        (void)pinTrail(0);
    }
    // UNDO PIN: the newest Trail chord's key goes back to what it had before its last pin change.
    void undoNewest() {
        if (mode == ChordPlayMode::Sketch && !bypass) return;
        if (trail.empty()) { note("UNDO PIN: play a chord first"); return; }
        const uint8_t key = trail.newest(0).key;
        if (!pins.undo(key)) { note("UNDO PIN: " + keyName(key) + " has no pin change to undo"); return; }
        note("UNDO PIN: " + keyName(key) +
             (pins.pinned(key) ? " plays " + pinLabel(key) + " again" : " is not pinned any more"));
    }
    void clearPins() {
        if (mode == ChordPlayMode::Sketch && !bypass) return;
        pins.clearAll();
        note("CLEAR PINS: no key is pinned");
    }

    void note(const std::string& line) {
        log.push_back(line);
        if (log.size() > 64) log.erase(log.begin());
        dirty = true;
    }
    uint8_t targetKey(uint8_t key) const {
        return mode == ChordPlayMode::Fixed ? key : SmartChordMap::layoutKey(map.settings(), layout, key);
    }
    uint8_t freeKey(uint8_t target) const {
        return snap ? ChordFamilies::snapToScale(target, SmartChordMap::scaleMask(map.settings())) : target;
    }

    template <typename Send>
    void out(Send& send, uint8_t status, uint8_t a, uint8_t b) {
        send(pack(status, a, b));
        ++emitted;
    }

    // One note at the output can be held by up to four holders at once: the chord engine (sounding[],
    // on the chord channel), the audition voice (on the chord channel) and the raw notes of each source
    // (rawHeld). The output sees one note-on when the first holder takes it and one note-off when the
    // last lets go, so overlapping sources never cut each other or send a second note-on.
    uint8_t chordChannel() const { return sendChannel < 16 ? sendChannel : keysChannel(); }
    uint8_t bassOutputChannel() const { return bassChannel < 16 ? bassChannel : chordChannel(); }
    uint8_t voiceChannel(bool bass) const { return bass ? bassOutputChannel() : chordChannel(); }
    bool& voiceSounding(bool bass, uint8_t n) { return bass ? bassSounding[n] : sounding[n]; }
    bool voiceSounding(bool bass, uint8_t n) const { return bass ? bassSounding[n] : sounding[n]; }
    unsigned voiceReferences(bool bass, uint8_t n) const { return bass ? bassEngine.noteReferences(n) : engine.noteReferences(n); }
    template <typename Send>
    void setBassChannel(uint8_t channel, Send&& send) {
        if (channel > kSameChannel || channel == bassChannel) return;
        stop(send); bassChannel = channel; dirty = true;
    }
    // A new KEYBOARD CHANNEL or SEND CHANNEL (0-15, or 16 for ANY / SAME): sounding chords end first,
    // on the channel they went out on.
    template <typename Send>
    void setChannels(uint8_t keyboard, uint8_t sendTo, Send&& send) {
        if (keyboard > kAnyChannel) keyboard = 0;
        if (sendTo > kSameChannel) sendTo = kSameChannel;
        if (keyboard == inputChannel && sendTo == sendChannel) return;
        stop(send);
        inputChannel = keyboard;
        sendChannel = sendTo;
    }
    bool auditioning(uint8_t n) const {
        for (uint8_t i = 0; i < auditionCount; ++i)
            if (auditionNotes[i] == n) return true;
        return false;
    }
    bool manualOutOn(unsigned channel,uint8_t n) const {
        channel &= 15u;n &= 0x7Fu;
        return rawHeld[0][channel][n]||rawHeld[1][channel][n]||(channel==chordChannel()&&(sounding[n]||auditioning(n)))||(channel==bassOutputChannel()&&bassSounding[n]);
    }
    bool outOn(unsigned channel, uint8_t n) const {
        return (sequenceChannel==(channel&15u)&&sequenceHeld[n&127u])||manualOutOn(channel,n);
    }
    void cancelManualPending(){pending.erase(std::remove_if(pending.begin(),pending.end(),[](const PendingNote& p){return !p.sequence;}),pending.end());}
    void cancelSequencePending(){pending.erase(std::remove_if(pending.begin(),pending.end(),[](const PendingNote& p){return p.sequence;}),pending.end());}
    // The chord engine takes or lets go of note n (on the chord channel).
    template <typename Send>
    void chordNoteOn(Send& send, uint8_t n, uint8_t velocity, bool bass = false) {
        const auto c = voiceChannel(bass);
        const bool was = outOn(c, n);
        voiceSounding(bass, n) = true;
        if (!was) out(send, static_cast<uint8_t>(0x90 | c), n, velocity);
    }
    template <typename Send>
    void chordNoteOff(Send& send, uint8_t n, bool bass = false) {
        if (!voiceSounding(bass, n)) return;
        voiceSounding(bass, n) = false;
        const auto c = voiceChannel(bass);
        if (!outOn(c, n)) out(send, static_cast<uint8_t>(0x80 | c), n, 0);
    }

    // Waiting strum notes for one key dropped (a release: its notes never sound).
    void dropPendingKey(uint8_t key) {
        pending.erase(std::remove_if(pending.begin(), pending.end(),
                                     [&](const PendingNote& p) { return !p.sequence && p.key == key && p.cut != 0xFF; }),
                      pending.end());
    }
    // Every waiting copy of pitch n dropped (the engine let go of it: no held key uses it any more).
    void dropPendingNote(uint8_t n, bool bass = false) {
        pending.erase(std::remove_if(pending.begin(), pending.end(),
                                     [&](const PendingNote& p) { return !p.sequence && p.note == n && p.bass == bass; }),
                      pending.end());
    }

    // The engine's note changes. A note-off drops any waiting copy of that pitch and then ends the
    // note if it sounds. Note-ons go out at once; with STRUM on, play() builds the strum itself and
    // sends only this batch's note-offs here.
    template <typename Send>
    void emitBatch(const MidiBatch& batch, uint64_t now, Send& send, bool bass = false) {
        (void)now;
        for (uint8_t i = 0; i < batch.count; ++i) {
            const MidiEvent& e = batch.events[i];
            if (e.status == 0x80) {
                dropPendingNote(e.note, bass);
                chordNoteOff(send, e.note, bass);
            } else {
                chordNoteOn(send, e.note, e.velocity, bass);
            }
        }
    }
    template <typename Send>
    void emitOffs(const MidiBatch& batch, Send& send, bool bass = false) {
        for (uint8_t i = 0; i < batch.count; ++i)
            if (batch.events[i].status == 0x80) {
                dropPendingNote(batch.events[i].note, bass);
                chordNoteOff(send, batch.events[i].note, bass);
            }
    }
    // Humanized simultaneous chords: a delayed pitch belongs to all its engine references,
    // not just the first physical key. The final reference release cancels its pending note.
    template <typename Send>
    void emitHumanizedBatch(const MidiBatch& batch, uint8_t key, const VoicedChord& v, const uint8_t* vels, uint64_t now, Send& send, bool bass, bool& first) {

        for (uint8_t i = 0; i < batch.count; ++i) {
            const MidiEvent& e = batch.events[i];
            if (e.status != 0x90) continue;
            uint8_t vel = e.velocity;
            for (uint8_t j = 0; j < v.count; ++j) if (v.notes[j] == e.note) { vel = vels[j]; break; }
            if (first) chordNoteOn(send, e.note, vel, bass);
            else { pending.push_back(PendingNote{now + 1u + humanRandom(6), key, e.note, vel, 0xFF}); pending.back().bass = bass; }
            first = false;
        }
        std::stable_sort(pending.begin(), pending.end(), [](const PendingNote& a, const PendingNote& b) { return a.due < b.due; });
    }
    // The gap between strummed notes, in ms: today's VELOCITY rule (5 ms hit hard, 25 ms soft).
    static uint64_t strumGap(uint8_t velocity) {
        return 5u + 20u * (127u - (velocity > 127 ? 127u : velocity)) / 127u;
    }
    // ALTERNATE starts again at UP (STRUM switched on, ALL NOTES OFF, PANIC, a preset load).
    void resetAlternate() { altNextDown = false; lastStrumDown = false; }
    bool otherChordKeyDown(uint8_t key) const {
        for (unsigned k = 0; k < 128; ++k)
            if (k != key && heldBits[k]) return true;
        return false;
    }
    // STRUM on: key's chord, as the engine now holds it (BASS included, the lowest), spread over time.
    // Every other waiting note is dropped first; a note already sounding is skipped; a held note not
    // sounding (one dropped from the chord before) is queued like the rest. The first goes out at once.
    // replay: CHORD SELECT changed the held chord; it keeps the last direction and ALTERNATE does not flip.
    template <typename Send>
    void strumChord(uint8_t key, uint8_t velocity, uint64_t now, Send& send, bool replay, const uint8_t* vels) {
        cancelManualPending();
        bool down = strumDir == StrumDirection::Down;
        if (strumDir == StrumDirection::Alternate) {
            if (replay) {
                down = lastStrumDown;
            } else {
                if (!otherChordKeyDown(key) && now >= lastKeyUp + alternateResetMs(now)) altNextDown = false;
                down = altNextDown;
                altNextDown = !altNextDown;
            }
        }
        lastStrumDown = down;
        uint8_t held[ChordEngine::kVoicesPerKey];
        uint8_t count = engine.heldNotes(key, held);
        uint8_t bassHeld[ChordEngine::kVoicesPerKey]{};
        const bool hasBass = bassEngine.heldNotes(key, bassHeld) == 1;
        if (hasBass && count < ChordEngine::kVoicesPerKey) {
            for (unsigned i = count; i > 0; --i) held[i] = held[i - 1];
            held[0] = bassHeld[0]; ++count;
        }
        if (down) std::reverse(held, held + count);
        // The gap (strum-plan.md 2.4, M132): with SYNC TO TEMPO on, a note value placed in clock ticks while
        // the clock runs and the value is one tick or longer, else a note value in ms from the running clock's
        // tempo or TEMPO's; with it off, RATE's ms (or VELOCITY). The strum keeps this choice to its last note.
        const int64_t nowUs = static_cast<int64_t>(now) * 1000;
        const unsigned rate = strumRate < kNoteValueCount ? strumRate : kNoteValueDefault;
        const unsigned sixteenths = kNoteValues[rate].sixteenths;
        StrumGapSource source = StrumGapSource::Fixed;
        double gapMs = static_cast<double>(strumMs != kStrumVelocity ? strumMs : strumGap(velocity));
        double startTick = 0;
        if (!syncTempo) {
        } else if (clockLive(nowUs) && sixteenths >= kTickSixteenths && clock.canPlaceInTicks(nowUs)) {
            source = StrumGapSource::Ticks;
            startTick = clock.tickAtUs(nowUs);
        } else if (const double u = usPerTickNow(nowUs); u > 0) {
            source = StrumGapSource::Tempo;
            gapMs = noteValueMs(rate, u);
        }
        lastGapSource = source;
        unsigned step = 0;
        uint8_t prev = 0xFF;
        bool prevBass = false;
        for (uint8_t i = 0; i < count; ++i) {
            const uint8_t n = held[i];
            const uint8_t noteVelocity = vels[down ? count - 1u - i : i];
            const bool bass = hasBass && n == bassHeld[0];
            if (voiceSounding(bass, n)) continue;
            if (step == 0) {
                chordNoteOn(send, n, noteVelocity, bass);
            } else if (source == StrumGapSource::Ticks) {
                PendingNote p{0, key, n, noteVelocity, prev};
                p.tick = startTick + step * (sixteenths / 16.0);
                p.due = dueOfTick(p.tick, now);
                pending.push_back(p);
            } else {
                const unsigned spread = static_cast<unsigned>(std::clamp(gapMs / 2.0, 0.0, 6.0));
                const unsigned jitter = humanize ? humanRandom(spread + 1u) : 0u;
                pending.push_back(PendingNote{now + static_cast<uint64_t>(std::llround(gapMs * step)) + jitter, key, n, noteVelocity, prev});
            }
            if (step != 0) { pending.back().bass = bass; pending.back().cutBass = prevBass; }
            prev = n; prevBass = bass;
            ++step;
        }
        std::stable_sort(pending.begin(),pending.end(),[](const PendingNote& a,const PendingNote& b){return a.due<b.due;});
    }
    // A tick-placed note's due in ms: the clock line's time for its tick, never before now.
    uint64_t dueOfTick(double tick, uint64_t now) const {
        const int64_t ms = (clock.timeOfTickUs(tick) + 500) / 1000;
        return ms > static_cast<int64_t>(now) ? static_cast<uint64_t>(ms) : now;
    }
    // One strummed note plays. ONE STEP first ends the note before it, unless another held key still
    // uses that pitch (the engine's count is then above 1): the off goes out, then this note's on.
    // stepFor says what playing p would do, changing nothing: the pitch ONE STEP ends (cut, 0xFF: none), the
    // pitch that starts, and the 0-2 messages that go out (the off first). takeStep then makes it so without
    // sending: the app's note sender (strum-plan.md 1.7) sends the bytes from its timer and records here
    // exactly what went out, so sounding[] always matches what the synth heard.
    struct StrumStep {
        uint8_t cut = 0xFF, note = 0, count = 0;
        uint32_t msgs[2]{};
        bool bass = false, cutBass = false;
        bool sequence = false;
    };
    bool otherHolder(uint8_t n, bool bass = false) const {
        const unsigned c = voiceChannel(bass);
        return rawHeld[0][c][n] || rawHeld[1][c][n] || (sequenceChannel==c&&sequenceHeld[n]) || (c == chordChannel() && auditioning(n));
    }
    StrumStep stepFor(const PendingNote& p) const {
        StrumStep s;
        s.note = p.note; s.bass = p.bass; s.cutBass = p.cutBass; s.sequence=p.sequence;
        if(p.sequence){
            if(sequenceOneStep&&p.cut<128&&sequenceHeld[p.cut]){s.cut=p.cut;if(!manualOutOn(sequenceChannel,p.cut))s.msgs[s.count++]=pack(uint8_t(0x80|sequenceChannel),p.cut,0);}
            if(!outOn(sequenceChannel,p.note))s.msgs[s.count++]=pack(uint8_t(0x90|sequenceChannel),p.note,p.velocity);
            return s;
        }
        const uint8_t c = voiceChannel(p.bass);
        if (strumLength == StrumLength::OneStep && p.cut < 128 && voiceReferences(p.cutBass, p.cut) == 1 &&
            voiceSounding(p.cutBass, p.cut)) {
            s.cut = p.cut;
            if (!otherHolder(p.cut, p.cutBass)) s.msgs[s.count++] = pack(static_cast<uint8_t>(0x80 | voiceChannel(p.cutBass)), p.cut, 0);
        }
        const bool was = p.note == s.cut && p.bass == s.cutBass ? otherHolder(p.note, p.bass) : outOn(c, p.note);
        if (!was) s.msgs[s.count++] = pack(static_cast<uint8_t>(0x90 | c), p.note, p.velocity);
        return s;
    }
    void takeStep(const StrumStep& s) {
        if(s.sequence){if(s.cut<128)sequenceHeld.reset(s.cut);sequenceHeld.set(s.note);emitted+=s.count;return;}
        if (s.cut < 128) voiceSounding(s.cutBass, s.cut) = false;
        voiceSounding(s.bass, s.note & 0x7F) = true;
        emitted += s.count;
    }
    template <typename Send>
    void playPending(const PendingNote& p, Send& send) {
        const StrumStep s = stepFor(p);
        takeStep(s);
        for (uint8_t i = 0; i < s.count; ++i) send(s.msgs[i]);
    }

    // SKETCH trigger routing. No pointer into the mutable list survives this call.
    // Stored pitches are exact; the trigger's attack velocity is used for live performance.
    // Generation modifiers (BASS, LATCH, STRUM, HUMANIZE) never alter sketch playback.
    template <typename Send>
    void sketchNote(uint8_t key, uint8_t velocity, uint8_t channel, bool on,
                    KeySource src, ChordMemory* memory, uint64_t now, Send& send) {
        auto& h = sketchHolds[key];
        const uint32_t bit = 1u << (src == KeySource::Pc ? 16u : channel);
        if (!on) {
            if (!(h.owners & bit)) return;
            h.owners &= ~bit;
            if (!h.owners) {
                emitBatch(engine.noteOff(key), now, send);
                h = SketchHold{};
            }
            dirty = true;
            return;
        }
        if (h.owners) { h.owners |= bit; return; }
        const int cell = sketchCell(key);
        if (cell < 0 || !memory) return;
        const MemoryItem* item = memory->playKey(cell + 1);
        if (!item || !item->valid()) return;
        h.item = *item;
        h.index = memory->cursor();
        h.owners = bit;
        h.serial = ++sketchSerial;
        uint8_t pitches[MemoryItem::kMaxNotes]{};
        std::copy(h.item.notes, h.item.notes + h.item.count, pitches);
        std::sort(pitches, pitches + h.item.count);
        emitBatch(engine.noteOnVoicing(key, velocity, pitches, h.item.count), now, send);
        lastPlayed = h.item;
        for (uint8_t i = 0; i < lastPlayed.count; ++i) lastPlayed.velocity[i] = velocity;
        ++lastPlayedCount;
        lastHeard = false;
        lastVelocity = velocity;
        sentCount = h.item.count;
        std::copy(pitches, pitches + sentCount, sentNotes);
        sentKey = key;
        sentSpeller = plainSpeller();
        note("SKETCH: " + noteNameOctave(key, middleC) + " plays cell " +
             std::to_string(cell + 1) + ": " +
             (h.item.name.empty() ? noteNamesText(pitches, sentCount, middleC) : h.item.name));
    }

    template <typename Send>
    void releaseSketchSource(KeySource src, uint64_t now, Send& send) {
        const uint32_t mask = src == KeySource::Midi ? 0xFFFFu : (1u << 16);
        for (unsigned k = 0; k < 128; ++k) {
            auto& h = sketchHolds[k];
            if (!(h.owners & mask)) continue;
            h.owners &= ~mask;
            if (!h.owners) {
                emitBatch(engine.noteOff(static_cast<uint8_t>(k)), now, send);
                h = SketchHold{};
            }
        }
        if (src == KeySource::Midi) releaseSketchSustain(send);
        dirty = true;
    }
    template <typename Send>
    void releaseSketchSustain(Send& send) {
        if (!sketchSustain) return;
        sketchSustain = 0;
        out(send, static_cast<uint8_t>(0xB0 | chordChannel()), 64, 0);
        ctlSustain[chordChannel()] = false;
    }
    template <typename Send>
    void sketchPedal(uint8_t channel, uint8_t value, Send& send) {
        const bool was = sketchSustain != 0;
        const uint16_t bit = static_cast<uint16_t>(1u << channel);
        if (value >= 64) sketchSustain |= bit;
        else sketchSustain &= static_cast<uint16_t>(~bit);
        const bool down = sketchSustain != 0;
        const uint8_t to = chordChannel();
        // Preserve raw controller traffic on a distinct input channel (including old raw notes).
        if (channel != to) {
            trackPassed(0xB0, channel, 64, value);
            out(send, static_cast<uint8_t>(0xB0 | channel), 64, value);
        }
        if (was != down || (!down && channel == to)) {
            trackPassed(0xB0, to, 64, down ? value : 0);
            out(send, static_cast<uint8_t>(0xB0 | to), 64, down ? value : 0);
        }
    }
    template <typename Send>
    void setSketchStart(unsigned start, Send&& send) {
        if (!validSketchStart(start) || sketchStart == start) return;
        // Keep existing holds until their original key-up; the new mapping applies to new presses.
        (void)send;
        sketchStart = start;
        dirty = true;
    }

    // Build and play the chord for one physical key.
    template <typename Send>
    void play(uint8_t key, uint8_t velocity, uint64_t now, Send& send, bool replay = false) {
        VoicedChord v{};
        char name[48] = "";
        unsigned index = 0, count = 0;
        bool missing = false, fallback = false;
        uint8_t rootlessRoot = 0xFF;     // set when a rootless voicing left the root out
        TrailEntry entry;
        entry.key = key;
        NoteSpeller chordSp = keySpeller();  // how this chord's notes are spelled (shown text only)
        const PinnedChord* pinned = mode == ChordPlayMode::Sketch ? nullptr : pins.find(key);
        if (pinned) {
            // A pinned key sends exactly its stored notes: no voicing, no BASS note, no chord settings.
            // ChordPins keeps at most kMaxNotes, which fits the played chord (Q228).
            static_assert(sizeof(VoicedChord::notes) >= ChordPins::kMaxNotes, "a pin must fit a played chord");
            v.count = pinned->count;
            for (uint8_t i = 0; i < v.count; ++i) v.notes[i] = pinned->notes[i];
            std::snprintf(name, sizeof(name), "%s", pinLabel(key).c_str());
            entry.mode = TrailMode::Pinned;
            previous = v;  // the next unpinned chord leads on from what actually sounded
        } else if (mode == ChordPlayMode::Fixed) {
            entry.mode = TrailMode::Fixed;
            entry.type = static_cast<int>(engine.chordType());
            const ChordDefinition& c = kChords[static_cast<unsigned>(engine.chordType())];
            for (uint8_t i = 0; i < c.count; ++i) {
                const unsigned pitch = static_cast<unsigned>(key) + c.semitone[i];
                if (pitch <= 127) v.notes[v.count++] = static_cast<uint8_t>(pitch);
            }
            std::sort(v.notes, v.notes + v.count);
            chordSp = chordSpeller(plainSpeller(), plainSpelling(key % 12u), engine.chordType());
            formatChordName(name, sizeof(name), static_cast<uint8_t>(key % 12u), engine.chordType(),
                            static_cast<uint8_t>(key % 12u), chordSp);
        } else {
            const uint8_t t = mode == ChordPlayMode::Free ? freeKey(targetKey(key)) : targetKey(key);
            const uint8_t low = style == VoicingStyle::Original ? 0 : (t > 12 ? static_cast<uint8_t>(t - 12u) : 0);
            const uint8_t high = style == VoicingStyle::Original ? 127 : (t < 99 ? static_cast<uint8_t>(t + 28u) : 127);
            bool ok = false;
            if (mode == ChordPlayMode::Smart || mode == ChordPlayMode::Sketch) {
                SmartChordMap::Selection sel;
                if (map.select(static_cast<uint8_t>(t % 12u), sel)) {
                    ok = VoicingPlanner::planStyled(sel.chord.root, sel.chord.type, sel.chord.bass,
                                                    style, t, previous, low, high, v);
                    chordSp = candidateSpeller(chordSp, map.settings().scale, sel.chord);
                    formatChordName(name, sizeof(name), sel.chord.root, sel.chord.type, sel.chord.bass, chordSp);
                    if (ok && sel.chord.bass == sel.chord.root) rootlessRoot = sel.chord.root;
                    index = sel.index;
                    count = sel.count;
                    missing = sel.choiceMissing;
                    entry.mode = TrailMode::Smart;
                    entry.degree = SmartChordMap::degreeOf(map.settings(), static_cast<uint8_t>(t % 12u));
                    entry.type = static_cast<int>(sel.chord.type);
                }
            } else {
                const ChordType type = ChordFamilies::shape(family, shape);
                const uint8_t root = static_cast<uint8_t>(t % 12u);
                ok = VoicingPlanner::planStyled(root, type, VoicingPlanner::kNoBass, style, t,
                                                previous, low, high, v);
                chordSp = chordSpeller(chordSp, chordSp.of(root), type);
                formatChordName(name, sizeof(name), root, type, root, chordSp);
                if (ok) rootlessRoot = root;
                index = shape;
                count = ChordFamilies::size(family);
                entry.mode = TrailMode::Free;
                entry.type = static_cast<int>(type);
            }
            if (ok) {
                previous = v;
            } else {
                v = VoicedChord{};
                v.count = 1;
                v.notes[0] = t;
                ++fallbacks;
                fallback = true;
                previous = VoicedChord{};
            }
        }
        const uint8_t originalLowest = v.count ? v.notes[0] : 0;
        if (bassNote && !pinned) {
            if (style == VoicingStyle::Rootless && rootlessRoot < 12 && v.count && v.notes[0] % 12u != rootlessRoot)
                addRootBass(v.notes, v.count, rootlessRoot, entry.type == static_cast<int>(ChordType::KennyBarronMinor11) || entry.type == static_cast<int>(ChordType::Resonance) || entry.type == static_cast<int>(ChordType::Dominant13Add11) || entry.type == static_cast<int>(ChordType::SixNoteFourths));
            else
                addBass(v.notes, v.count);
        }
        sentCount = v.count;
        for (uint8_t i = 0; i < v.count; ++i) sentNotes[i] = v.notes[i];
        sentKey = key;
        sentSpeller = chordSp;
        uint8_t vels[MemoryItem::kMaxNotes];
        for (uint8_t& x : vels) x = velocity;
        for (uint8_t i = 0; i < v.count; ++i) vels[i] = humanVelocity(velocity, i + 1u == v.count);
        {
            // The name shown now is the name STORE keeps (a pin keeps its own name, possibly none).
            lastPlayed = makeMemoryItem(v.notes, vels, v.count,
                                        pinned ? pinned->name : fallback ? std::string() : std::string(name));
            ++lastPlayedCount;
            lastHeard = false;
        }
        if (!fallback) {
            entry.count = v.count;
            for (uint8_t i = 0; i < v.count; ++i) {entry.notes[i] = v.notes[i];entry.velocity[i]=vels[i];}
            entry.name = name;
            entry.spell = chordSp;
            (void)trail.push(entry);
        }
        bool accepted = v.count > 0 && v.count <= ChordEngine::kVoicesPerKey;  // what noteOnVoicing takes
        for (uint8_t i = 0; accepted && i < v.count; ++i)
            accepted = v.notes[i] <= 127 && (i == 0 || v.notes[i] > v.notes[i - 1]);
        const bool split = accepted && v.count > 1 && v.notes[0] < originalLowest && bassOutputChannel() != chordChannel();
        MidiBatch bassBatch{};
        if (accepted) bassBatch = split ? bassEngine.noteOnVoicing(key, velocity, v.notes, 1) : bassEngine.noteOff(key);
        const MidiBatch batch = engine.noteOnVoicing(key, velocity, v.notes + (split ? 1 : 0), v.count - (split ? 1 : 0));
        if (strum && accepted) {
            emitOffs(bassBatch, send, true); emitOffs(batch, send);
            strumChord(key, velocity, now, send, replay, vels);
        } else if (humanize && accepted) {
            emitOffs(bassBatch, send, true); emitOffs(batch, send);
            bool first = true;
            emitHumanizedBatch(bassBatch, key, v, vels, now, send, true, first);
            emitHumanizedBatch(batch, key, v, vels, now, send, false, first);
        } else {
            emitOffs(bassBatch, send, true); emitOffs(batch, send);
            for (uint8_t i = 0; i < bassBatch.count; ++i) if (bassBatch.events[i].status == 0x90) chordNoteOn(send, bassBatch.events[i].note, bassBatch.events[i].velocity, true);
            for (uint8_t i = 0; i < batch.count; ++i) if (batch.events[i].status == 0x90) chordNoteOn(send, batch.events[i].note, batch.events[i].velocity);
        }
        // "SMART: A4 plays Am7 (2 of 26), 4 notes: A4 C5 E5 G5", note names from the Middle C setting.
        const std::string who = std::string(pinned ? "PINNED" : kPlayModeNames[static_cast<unsigned>(mode)]) +
                                ": " + keyName(key) + " plays ";
        const std::string notesText = noteNamesText(v.notes, v.count, middleC, chordSp);
        std::string line;
        if (fallback) {
            line = who + "ONE NOTE (NO VOICING FITS): " + notesText;
        } else {
            line = who + (name[0] ? std::string(name) : notesText);
            if (count) line += " (" + std::to_string(index + 1u) + " of " + std::to_string(count) + ")";
            line += ", " + std::to_string(v.count) + (v.count == 1 ? " note: " : " notes: ") + notesText;
            if (missing) line += " - saved chord not in this scale, default used";
        }
        note(line);
    }

    template <typename Send>
    void releaseGeneratedKey(uint8_t key, uint64_t now, Send& send) {
        emitBatch(bassEngine.noteOff(key), now, send, true);
        emitBatch(engine.noteOff(key), now, send);
    }
    template <typename Send>
    void releaseLatched(uint64_t now, Send& send, int except) {
        for (uint8_t k : latched) {
            if (static_cast<int>(k) == except) continue;
            dropPendingKey(k);
            releaseGeneratedKey(k, now, send);
            latchedFrom[k] = 0;
        }
        latched.clear();
    }

    template <typename Send>
    void keyOn(uint8_t key, uint8_t velocity, uint64_t now, Send& send, KeySource src = KeySource::Midi) {
        const uint8_t bit = sourceBit(src);
        // The other source already holds this key: its chord is sounding. Nothing is replayed, counted,
        // added to the Trail or released from LATCH; the key just stays down until both let go.
        if (heldBits[key] & ~bit) { heldBits[key] |= bit; pressBits[key] |= bit; return; }
        heldBits[key] |= bit;
        pressBits[key] = bit;
        if (latch) releaseLatched(now, send, key);
        lastKey = key;
        ++keyPresses;
        lastVelocity = velocity;
        play(key, velocity, now, send);
    }

    template <typename Send>
    void keyOff(uint8_t key, uint64_t now, Send& send, KeySource src = KeySource::Midi) {
        heldBits[key] &= static_cast<uint8_t>(~sourceBit(src));
        if (heldBits[key]) return;  // the other source still holds it
        lastKeyUp = now;  // ALTERNATE's 500 ms count starts (a latched chord still sounding does not count)
        if (latch && engine.isHeld(key)) {
            if (std::find(latched.begin(), latched.end(), key) == latched.end()) latched.push_back(key);
            latchedFrom[key] = static_cast<uint8_t>(latchedFrom[key] | pressBits[key] | sourceBit(src));
            pressBits[key] = 0;
            return;
        }
        pressBits[key] = 0;
        dropPendingKey(key);  // a key released mid-strum: its waiting notes never sound
        releaseGeneratedKey(key, now, send);
    }
    void clearHeldBits() {
        std::memset(heldBits, 0, sizeof(heldBits));
        std::memset(pressBits, 0, sizeof(pressBits));
        std::memset(latchedFrom, 0, sizeof(latchedFrom));
    }

    // One source has gone away (MIDI keyboard unplugged, PC keyboard play switched off): its chord
    // keys end even with LATCH on, its latched chords end, and so do its raw notes. The other
    // source's keys, chords and raw notes stay exactly as they are.
    template <typename Send>
    void releaseSource(KeySource src, uint64_t now, Send&& send) {
        releaseSketchSource(src, now, send);
        const uint8_t bit = sourceBit(src);
        for (unsigned k = 0; k < 128; ++k) {
            if (!(heldBits[k] & bit)) continue;
            heldBits[k] &= static_cast<uint8_t>(~bit);
            if (heldBits[k]) continue;
            pressBits[k] = 0;
            lastKeyUp = now;
            dropPendingKey(static_cast<uint8_t>(k));
            releaseGeneratedKey(static_cast<uint8_t>(k), now, send);
        }
        for (size_t i = 0; i < latched.size();) {
            const uint8_t k = latched[i];
            if (latchedFrom[k] & bit) {
                dropPendingKey(k);
                releaseGeneratedKey(k, now, send);
                latchedFrom[k] = 0;
                latched.erase(latched.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
        const unsigned s = static_cast<unsigned>(src);
        for (unsigned c = 0; c < 16; ++c)
            for (unsigned k = 0; k < 128; ++k) {
                if (!rawHeld[s][c][k]) continue;
                rawHeld[s][c][k] = false;
                if (!outOn(c, static_cast<uint8_t>(k))) out(send, static_cast<uint8_t>(0x80 | c), static_cast<uint8_t>(k), 0);
            }
        if (src == KeySource::Midi) resetPassedControls(send);
    }

    // Sustain pedal, mod wheel and pitch bend passed through from the MIDI keyboard, per channel, so a
    // keyboard that goes away (or PANIC) does not leave them stuck in the music program.
    bool ctlSustain[16]{}, ctlMod[16]{}, ctlBend[16]{};
    void trackPassed(uint8_t type, uint8_t channel, uint8_t a, uint8_t b) {
        if (type == 0xB0 && a == 64) ctlSustain[channel] = b >= 64;
        else if (type == 0xB0 && a == 1) ctlMod[channel] = b != 0;
        else if (type == 0xE0) ctlBend[channel] = !(a == 0 && b == 64);
    }
    template <typename Send>
    void resetPassedControls(Send& send) {
        for (unsigned c = 0; c < 16; ++c) {
            if (ctlSustain[c]) out(send, static_cast<uint8_t>(0xB0 | c), 64, 0);
            if (ctlMod[c]) out(send, static_cast<uint8_t>(0xB0 | c), 1, 0);
            if (ctlBend[c]) out(send, static_cast<uint8_t>(0xE0 | c), 0, 64);
            ctlSustain[c] = ctlMod[c] = ctlBend[c] = false;
        }
    }
    // A control just learned for the chord logic (CHORD SELECT, PIN LAST, ...): it went to the music
    // program until now, so one value 0 ends whatever it left on there (a sustain pedal held while learning).
    template <typename Send>
    void endLearnedControl(uint8_t channel, uint8_t cc, Send&& send) {
        channel &= 15u;
        out(send, static_cast<uint8_t>(0xB0 | channel), static_cast<uint8_t>(cc & 0x7Fu), 0);
        if (cc == 64) ctlSustain[channel] = false;
        if (cc == 1) ctlMod[channel] = false;
    }

    void resetTap() {
        if (mode == ChordPlayMode::Smart && lastKey >= 0) {
            const uint8_t pc = static_cast<uint8_t>(targetKey(static_cast<uint8_t>(lastKey)) % 12u);
            map.resetKey(pc);
            note(std::string("RESET: ") + kTonicNames[pc] + " plays its default chord again");
        } else if (mode == ChordPlayMode::Free) {
            shape = 0;
            note("RESET: shape back to the first in the family");
        }
    }
    void resetAll() {
        if (mode == ChordPlayMode::Sketch && !bypass) {
            map.resetAll();
            note("RESET ALL: chord palette defaults restored; sketch unchanged");
            return;
        }
        if (mode == ChordPlayMode::Smart) {
            map.resetAll();
            note("RESET ALL: every key plays its default chord");
        } else if (mode == ChordPlayMode::Free) {
            family = ChordFamily::Major;
            shape = 0;
            note("RESET ALL: family Major, first shape");
        }
    }

    // Every note Leia sent that is still on (chords, audition, raw notes of both sources, any channel)
    // gets its note-off; then on all 16 channels the sustain pedal is lifted (CC 64 = 0), All Notes Off
    // (CC 123) and All Sound Off (CC 120) go out, and mod wheel and pitch bend return to rest where the
    // keyboard had moved them. Every hold is forgotten: keys still down start nothing until pressed again.
    template <typename Send>
    void panic(Send& send) {
        ++sequencePanicEpoch;
        sequenceDown=false;
        pending.clear();
        resetAlternate();
        latched.clear();
        clearHeldBits();
        for (unsigned c = 0; c < 16; ++c)
            for (unsigned k = 0; k < 128; ++k)
                if (outOn(c, static_cast<uint8_t>(k))) out(send, static_cast<uint8_t>(0x80 | c), static_cast<uint8_t>(k), 0);
        engine.allNotesOff([](MidiEvent) {});
        clearSketchHolds();
        sketchSustain = 0;
        bassEngine.allNotesOff([](MidiEvent) {});
        for (bool& s : bassSounding) s = false;
        for (bool& s : sounding) s = false;
        auditionCount = 0;
        sequenceHeld.reset();
        for (auto& source : rawHeld)
            for (auto& bits : source) bits.reset();
        for (unsigned c = 0; c < 16; ++c) {
            out(send, static_cast<uint8_t>(0xB0 | c), 64, 0);
            out(send, static_cast<uint8_t>(0xB0 | c), 123, 0);
            out(send, static_cast<uint8_t>(0xB0 | c), 120, 0);
            if (ctlMod[c]) out(send, static_cast<uint8_t>(0xB0 | c), 1, 0);
            if (ctlBend[c]) out(send, static_cast<uint8_t>(0xE0 | c), 0, 64);
            ctlSustain[c] = ctlMod[c] = ctlBend[c] = false;
        }
        note("PANIC: every note and the sustain pedal off on all 16 channels");
    }

    // Sequencer owns exact captured pitches independently of live chords and
    // audition. Its original output channel survives a channel-setting edit.
    template<class Send> void sequenceOff(Send& send){
        cancelSequencePending();
        for(unsigned n=0;n<128;++n)if(sequenceHeld[n]){
            sequenceHeld.reset(n);if(!outOn(sequenceChannel,uint8_t(n)))out(send,uint8_t(0x80|sequenceChannel),uint8_t(n),0);
        }
    }
    template<class Send> void sequenceOn(const uint8_t* notes,const uint8_t* velocities,unsigned count,Send& send,uint64_t now=0,double bpm=0,double gateMs=0){
        sequenceOff(send);sequenceChannel=chordChannel();sequenceOneStep=strumLength==StrumLength::OneStep;
        std::array<unsigned,6> order{};count=std::min(count,6u);for(unsigned i=0;i<count;++i)order[i]=i;
        const bool spread=strum&&bpm>0&&gateMs>0;
        if(spread){
            const bool down=strumDir==StrumDirection::Down||(strumDir==StrumDirection::Alternate&&sequenceDown);
            if(strumDir==StrumDirection::Alternate)sequenceDown=!sequenceDown;
            std::sort(order.begin(),order.begin()+count,[&](unsigned a,unsigned b){return down?notes[a]>notes[b]:notes[a]<notes[b];});
        }
        unsigned peak=0;for(unsigned i=0;i<count;++i)peak=std::max(peak,unsigned(velocities[i]));
        const double gap=syncTempo&&bpm>0?noteValueMs(strumRate<kNoteValueCount?strumRate:kNoteValueDefault,60000000./(24.*bpm)):double(strumMs!=kStrumVelocity?strumMs:strumGap(uint8_t(peak)));
        for(unsigned i=0;i<count;++i){
            auto j=order[i],n=unsigned(notes[j]);if(!spread||!i){bool was=outOn(sequenceChannel,uint8_t(n));sequenceHeld.set(n);if(!was)out(send,uint8_t(0x90|sequenceChannel),uint8_t(n),velocities[j]);}
            else {
                auto delay=uint64_t(std::llround(gap*i));if(double(delay)+1>=gateMs)break;
                PendingNote p{now+delay,0,uint8_t(n),velocities[j],notes[order[i-1]]};p.sequence=true;pending.push_back(p);
            }
        }
        if(spread)std::stable_sort(pending.begin(),pending.end(),[](const PendingNote& a,const PendingNote& b){return a.due<b.due;});
    }
    // Sounds a saved chord (or a WHAT FITS suggestion) on the chord channel until auditionOff, and makes it
    // the last played, so STORE saves it. A note another holder is sounding is not sent twice.
    template <typename Send>
    void auditionOn(const MemoryItem& m, Send& send) {
        auditionOff(send);
        if (!m.valid()) return;
        for (uint8_t i = 0; i < m.count; ++i) {
            const uint8_t n = static_cast<uint8_t>(m.notes[i] & 0x7Fu);
            const uint8_t vel = m.velocity[i] ? m.velocity[i] : lastVelocity;
            const bool was = outOn(chordChannel(), n);
            auditionNotes[auditionCount++] = n;
            if (!was) out(send, static_cast<uint8_t>(0x90 | chordChannel()), n, vel);
        }
        lastPlayed = m;
        ++lastPlayedCount;
        lastHeard = true;
    }
    template <typename Send>
    void auditionOff(Send& send) {
        uint8_t notes[MemoryItem::kMaxNotes];
        const uint8_t n = auditionCount;
        for (uint8_t i = 0; i < n; ++i) notes[i] = auditionNotes[i];
        auditionCount = 0;
        for (uint8_t i = 0; i < n; ++i)
            if (!outOn(chordChannel(), notes[i])) out(send, static_cast<uint8_t>(0x80 | chordChannel()), notes[i], 0);
    }

    void chordStep(int delta) {
        if (mode == ChordPlayMode::Smart) {
            if (lastKey < 0) { note("Touch a key first, then move CHORD SELECT"); return; }
            if (pins.pinned(static_cast<uint8_t>(lastKey))) {
                note(keyName(static_cast<uint8_t>(lastKey)) + " is pinned: unpin it to change its chord");
                return;
            }
            SmartChordMap::Selection sel;
            (void)map.step(static_cast<uint8_t>(targetKey(static_cast<uint8_t>(lastKey)) % 12u), delta, sel);
            ++chordSteps;
        } else if (mode == ChordPlayMode::Free) {
            const int n = ChordFamilies::size(family);
            int s = static_cast<int>(shape) + delta;
            if (s < 0) s = 0;
            if (s >= n) s = n - 1;
            shape = static_cast<unsigned>(s);
        } else {
            int t = static_cast<int>(engine.chordType()) + delta;
            const int n = static_cast<int>(ChordType::Count);
            if (t < 0) t = 0;
            if (t >= n) t = n - 1;
            engine.setChordType(static_cast<ChordType>(t));
        }
    }

    // CHORD SELECT one or more steps (the learned knob, or the play pad's Up / Down): a held chord
    // changes at once.
    template <typename Send>
    void selectStep(int delta, uint64_t now, Send& send) {
        if (!delta || (mode == ChordPlayMode::Sketch && !bypass)) return;
        dirty = true;
        chordStep(delta);
        if (lastKey >= 0 && engine.isHeld(static_cast<uint8_t>(lastKey)))
            play(static_cast<uint8_t>(lastKey), lastVelocity, now, send, true);
    }
    // The list group (SMART: colour; FREE: family) one or more steps (knob 2, or Left / Right).
    void groupStep(int delta) {
        if (!delta) return;
        dirty = true;
        auto clampStep = [&](unsigned current, unsigned count) {
            int next = static_cast<int>(current) + delta;
            if (next < 0) next = 0;
            if (next >= static_cast<int>(count)) next = static_cast<int>(count) - 1;
            return static_cast<unsigned>(next);
        };
        if (mode == ChordPlayMode::Smart)
            (void)map.setColour(static_cast<ChordColour>(clampStep(
                static_cast<unsigned>(map.settings().colour), static_cast<unsigned>(ChordColour::Count))));
        else if (mode == ChordPlayMode::Free) {
            family = static_cast<ChordFamily>(clampStep(
                static_cast<unsigned>(family), static_cast<unsigned>(ChordFamily::Count)));
            shape = 0;
        }
    }

    template <typename Send>
    void handleKnob(unsigned k, uint8_t value, uint64_t now, Send& send) {
        // Absolute knob: one step per kKnobStepSize values of travel, so a small turn (which sends
        // many messages) moves one chord, not several. Turning back starts the count again. At the
        // ends of travel (0 or 127, where the knob sends no further change) one message is one step.
        // CHORD SELECT from a switch pedal (only 0 and 127): one step per press, nothing on release.
        int delta = 0;
        const int v = value;
        int pedalStep = 0;
        if (!knobRel[k] && v == knobLast[k] && v != 0 && v != 127 && v != 64) {
            knobRel[k] = v <= 15 ? 1 : (v >= 49 && v <= 79 ? 2 : 0);
            knobTravel[k] = 0;
        }
        if (knobRel[k]) {
            const int m = knobRel[k] == 1 ? (v < 64 ? v : v - 128) : v - 64;
            if (m != 0 && knobTravel[k] != 0 && (m > 0) != (knobTravel[k] > 0)) knobTravel[k] = 0;
            knobTravel[k] += m;
            delta = knobTravel[k] / kRelStepSize;
            knobTravel[k] -= delta * kRelStepSize;
        } else if (k == 0 && selectPedal.feed(value, pedalStep)) {
            delta = pedalStep;
            knobTravel[k] = 0;
        } else if (knobLast[k] < 0 || v == knobLast[k]) {
            delta = v == 0 ? -1 : (v == 127 ? 1 : 0);
            knobTravel[k] = 0;
        } else {
            const int moved = v - knobLast[k];
            if ((moved > 0) != (knobTravel[k] > 0) && knobTravel[k] != 0) knobTravel[k] = 0;
            knobTravel[k] += moved;
            delta = knobTravel[k] / kKnobStepSize;
            knobTravel[k] -= delta * kKnobStepSize;
            if (!delta && (v == 0 || v == 127)) {
                delta = v == 0 ? -1 : 1;
                knobTravel[k] = 0;
            }
        }
        knobLast[k] = v;
        if (!delta) return;
        dirty = true;
        auto clampStep = [&](unsigned current, unsigned count) {
            int next = static_cast<int>(current) + delta;
            if (next < 0) next = 0;
            if (next >= static_cast<int>(count)) next = static_cast<int>(count) - 1;
            return static_cast<unsigned>(next);
        };
        switch (k) {
            case 0: selectStep(delta, now, send); break;
            case 1: groupStep(delta); break;
            case 2:
                style = static_cast<VoicingStyle>(clampStep(
                    static_cast<unsigned>(style), static_cast<unsigned>(VoicingStyle::Count)));
                break;
            case 3: {
                const unsigned missing = map.setScale(static_cast<ScaleMode>(clampStep(
                    static_cast<unsigned>(map.settings().scale), static_cast<unsigned>(ScaleMode::Count))));
                previous = VoicedChord{};
                if (missing) {
                    char line[120];
                    std::snprintf(line, sizeof(line),
                                  "%u saved chords not offered in %s; those keys play their default",
                                  missing, kScaleLongNames[static_cast<unsigned>(map.settings().scale)]);
                    note(line);
                }
                break;
            }
            default: break;
        }
    }

    // A note going out raw (OFF, or passed through on another channel), per source: a note-on the
    // other source already holds raw is only marked; a note-off waits while the other still holds it.
    // The raw bytes go out unchanged (release velocity kept) when this changes what the output hears:
    // a note-on only if nothing held the note, a note-off only once nothing holds it any more.
    template <typename Send>
    void rawNote(uint32_t raw, unsigned s, uint8_t channel, uint8_t key, bool on, Send& send) {
        const bool was = outOn(channel, key);
        rawHeld[s][channel][key] = on;
        if (on && chordInput(channel)) {  // a key passed through on the keyboard channel: STORE saves it
            lastPlayed = makeMemoryNote(key, static_cast<uint8_t>((raw >> 16) & 0x7Fu));
            ++lastPlayedCount;
            lastHeard = false;
        }
        if (on ? was : outOn(channel, key)) return;  // another holder keeps the note as it is
        send(raw & 0x00FFFFFFu);
        ++emitted;
    }

    template <typename Send>
    void consume(uint32_t raw, uint64_t now, Send&& send, KeySource src = KeySource::Midi, ChordMemory* sketch = nullptr) {
        const unsigned s = static_cast<unsigned>(src);
        const uint8_t status = static_cast<uint8_t>(raw & 0xFF);
        const uint8_t key = static_cast<uint8_t>((raw >> 8) & 0x7F);
        const uint8_t velocity = static_cast<uint8_t>((raw >> 16) & 0x7F);
        const uint8_t type = static_cast<uint8_t>(status & 0xF0);
        const uint8_t channel = static_cast<uint8_t>(status & 0x0F);
        if (status < 0x80) return;
        if (status >= 0xF0) {
            // SysEx arrives whole through consumeSysex(); a stray short F0/F7 is dropped.
            // Clock, start/stop/continue, song position, MTC and the rest pass unchanged.
            if (status == 0xF0 || status == 0xF7) return;
            if (status == 0xFF) strumCleared(-1);
            send(raw & 0x00FFFFFFu);
            ++emitted;
            return;
        }
        const bool noteMsg = type == 0x90 || type == 0x80;
        const bool on = type == 0x90 && velocity != 0;
        // A learned key or pad is the keyboard's; the PC keys and the play pad play notes as usual.
        const bool learnable = type == 0xB0 || (noteMsg && src == KeySource::Midi);
        const LearnTarget button = learnable ? actions.find(channel, key, noteMsg) : LearnTarget::ChordSelect;
        if (button != LearnTarget::ChordSelect) learnedSeen[static_cast<int>(button)] = on || type == 0xB0 ? velocity : 0;
        else if (type == 0xB0 && channel == controls.knobChannel && controls.knobs[0] == static_cast<int>(key))
            learnedSeen[0] = velocity;
        // The performance toggle remains live in OFF, so the same CC or pad re-enables chords.
        if (button == LearnTarget::ChordToggle) {
            if (noteMsg && !on && rawHeld[s][channel][key])
                rawNote(raw, s, channel, key, false, send);
            const uint8_t value = type == 0xB0 ? velocity : (on ? 127 : 0);
            if (actions.button(button).press(value)) {
                setBypass(!bypass, send);
                dirty = true;
            }
            return;
        }
        if (bypass) {
            if (noteMsg) { rawNote(raw, s, channel, key, on, send); return; }
            if (src == KeySource::Midi) trackPassed(type, channel, key, velocity);
            send(raw & 0x00FFFFFFu);
            ++emitted;
            return;
        }
        if (noteMsg && !on && rawHeld[s][channel][key]) {  // went out raw: release it the way it went out
            rawNote(raw, s, channel, key, false, send);
            return;
        }
        // Learned buttons: used here (PIN LAST, UNDO PIN) or by the app (the saved list's), never passed on.
        if (button != LearnTarget::ChordSelect) {
            const uint8_t value = type == 0xB0 ? velocity : (on ? 127 : 0);
            if (actions.button(button).press(value)) {
                if (button == LearnTarget::KeepLast) pinNewest();
                else if (button == LearnTarget::UndoPin) undoNewest();
                else if (listPresses[static_cast<int>(button)] < 255) ++listPresses[static_cast<int>(button)];
            }
            return;
        }
        if (type == 0xB0 && channel == controls.knobChannel) {
            for (unsigned k = 0; k < 4; ++k)
                if (controls.knobs[k] == static_cast<int>(key)) { handleKnob(k, velocity, now, send); return; }
        }
        if (mode == ChordPlayMode::Sketch && chordInput(channel)) {
            if (noteMsg) { sketchNote(key, velocity, channel, on, src, sketch, now, send); return; }
            if (src == KeySource::Midi && type == 0xB0 && key == 64) {
                sketchPedal(channel, velocity, send); return;
            }
            if (src == KeySource::Midi && type == 0xB0 && (key == 120 || key == 123)) {
                stop(send);
                if (channel != chordChannel()) out(send, static_cast<uint8_t>(0xB0 | chordChannel()), key, velocity);
            }
        }
        if (noteMsg && chordInput(channel)) {
            if (on) keyOn(key, velocity, now, send, src);
            else keyOff(key, now, send, src);
            return;
        }
        if (noteMsg) { rawNote(raw, s, channel, key, on, send); return; }  // notes on other channels
        if (src == KeySource::Midi) trackPassed(type, channel, key, velocity);
        if (type == 0xB0 && (key == 123 || key == 120)) strumCleared(channel);
        send(raw & 0x00FFFFFFu); // pass through CC, pitch wheel
        ++emitted;
    }
    // A passed-through All Notes Off / All Sound Off on the chord channel, or a System Reset (channel -1):
    // the music program has silenced the chord notes itself. With STRUM on, the waiting notes are dropped,
    // the chord notes are marked as not sounding (no second note-off later) and ALTERNATE starts at UP.
    // With STRUM off nothing changes, so Leia sends exactly what it sent before STRUM release 1.
    void strumCleared(int channel) {
        if(channel<0||unsigned(channel)==sequenceChannel){sequenceHeld.reset();cancelSequencePending();}
        const bool clearBass = channel < 0 || static_cast<unsigned>(channel) == bassOutputChannel();
        const bool clearChord = channel < 0 || static_cast<unsigned>(channel) == chordChannel();
        if (clearBass) {
            for (bool& s : bassSounding) s = false;
            pending.erase(std::remove_if(pending.begin(), pending.end(), [](const PendingNote& p) { return !p.sequence&&p.bass; }), pending.end());
        }
        if (clearChord && mode == ChordPlayMode::Sketch && !bypass) {
            engine.allNotesOff([](MidiEvent) {});
            clearSketchHolds();
            for (bool& s : sounding) s = false;
            if (channel < 0) sketchSustain = 0;
            dirty = true;
        }
        if (!clearChord || (!strum && !humanize && pending.empty())) return;
        pending.erase(std::remove_if(pending.begin(), pending.end(), [](const PendingNote& p) { return !p.sequence&&!p.bass; }), pending.end());
        for (bool& s : sounding) s = false;
        resetAlternate();
    }
    // STRUM switched by its button, pad 7 or a setting. Off: waiting notes never sound (the notes already
    // sounding ring until their keys go up). On: ALTERNATE starts at UP.
    template <typename Send>
    void setStrum(bool on, uint64_t now, Send& send) {
        (void)now;
        (void)send;
        if (on == strum) return;
        strum = on;
        cancelManualPending();
        resetAlternate();
        dirty = true;
    }
    template <typename Send>
    void consume(uint32_t raw, Send&& send) { consume(raw, 0, send); }

    // Whole SysEx message (F0 ... F7) from the input: forwarded unchanged to the output.
    template <typename SendLong>
    void consumeSysex(const uint8_t* data, size_t size, SendLong&& sendLong) {
        if (!data || size < 2 || data[0] != 0xF0 || data[size - 1] != 0xF7) return;
        sendLong(data, size);
        ++sysexForwarded;
    }

    // OFF on: generated chord notes are released first, then everything passes raw.
    template <typename Send>
    void setBypass(bool on, Send&& send) {
        if (on == bypass) return;
        if (on) stop(send);
        clearHeldBits();
        bypass = on;
        previous = VoicedChord{};
        note(on ? "OFF: everything passes through unchanged"
                : std::string("Chords on: ") + kPlayModeNames[static_cast<unsigned>(mode)]);
    }

    template <typename Send>
    void tick(uint64_t now, Send&& send) {
        // Due notes in strum order (the queue is kept in time order).
        while (!pending.empty() && pending.front().due <= now) {
            const PendingNote p = pending.front();
            pending.erase(pending.begin());
            playPending(p, send);
        }
    }
    bool needsTick() const { return !pending.empty(); }

    // ---- STRUM release 2: CLOCK IN and TEMPO (strum-plan.md 2.1-2.5) ----
    // A tempo from CLOCK IN: a port is chosen and the follower has one (kept while stopped or lost).
    bool clockTempo() const { return !clockPort.empty() && clock.hasTempo(); }
    // CLOCK IN's clock is running now: TEMPO shows the clock's tempo (greyed, like TAP, for any CLOCK IN port).
    bool clockLive(int64_t nowUs) const {
        return !clockPort.empty() && clock.show(nowUs) == midiclock::ClockShow::Tempo;
    }
    // RATE lists note values while SYNC TO TEMPO is on, else the ms list.
    bool noteValuesShown() const { return syncTempo; }
    // The clock's tempo to the whole BPM (20-300), or TEMPO's while no clock tempo is known.
    unsigned clockBpmWhole() const {
        if (!clockTempo()) return tempo;
        const long b = std::lround(clock.bpm());
        return static_cast<unsigned>(std::clamp(b, static_cast<long>(kTempoMin), static_cast<long>(kTempoMax)));
    }
    // The clock stopped, was lost or its port went away: TEMPO takes its last tempo and is live again.
    void keepClockTempo() { if (clockTempo()) tempo = clockBpmWhole(); }
    // Microseconds per clock tick from the running clock, else from TEMPO.
    double usPerTickNow(int64_t nowUs) const {
        if (clockLive(nowUs)) return clock.usPerTick();
        return usPerTickAtBpm(tempo ? tempo : kTempoDefault);
    }
    // ALTERNATE's pause that starts again at UP: one beat with SYNC TO TEMPO on, else 500 ms.
    uint64_t alternateResetMs(uint64_t nowMs) const {
        if (!syncTempo) return kAlternateResetMs;
        const double u = usPerTickNow(static_cast<int64_t>(nowMs) * 1000);
        return u > 0 ? static_cast<uint64_t>(std::llround(u * midiclock::kTicksPerQuarter / 1000.0)) : kAlternateResetMs;
    }
    // Tick-placed notes become fixed times (their due as it stands): on start, continue, stop, reset, a gap
    // in the clock and a lost port, so time the host spends stopped never moves them.
    void freezeStrum() { for (PendingNote& p : pending) p.tick = -1; }
    // Tick-placed notes follow the clock's line as it is now. True: a due changed (the app re-arms its timer).
    bool retimeStrum(int64_t nowUs) {
        if (!clock.canPlaceInTicks(nowUs)) return false;
        const uint64_t now = static_cast<uint64_t>(nowUs / 1000);
        bool changed = false;
        for (PendingNote& p : pending)
            if (p.tick >= 0) {
                const uint64_t d = dueOfTick(p.tick, now);
                if (d != p.due) p.due = d, changed = true;
            }
        return changed;
    }
    // One byte read on CLOCK IN at `us` (the app's QPC microseconds, on the same base as its ms clock).
    // lostBefore: clock ticks the app's ring dropped just before this one. Only 0xF8, 0xFA, 0xFB, 0xFC and
    // 0xFF mean anything; nothing is passed on. True: a waiting note's due changed.
    bool clockByte(uint8_t b, int64_t us, uint32_t lostBefore = 0) {
        switch (b) {
        case 0xF8:
            if (lostBefore || clock.isLost(us)) freezeStrum();
            clock.tick(us, lostBefore);
            return retimeStrum(us);
        case 0xFA: freezeStrum(); clock.start(); break;
        case 0xFB: freezeStrum(); clock.cont(); break;
        case 0xFC: freezeStrum(); keepClockTempo(); clock.stop(); break;
        case 0xFF: freezeStrum(); keepClockTempo(); clock.reset(); break;
        default: return false;
        }
        dirty = true;
        return false;
    }
    // CLOCK IN's port went away, was reopened or changed: the clock and its kept tempo are forgotten.
    void clockPortLost() {
        freezeStrum();
        keepClockTempo();
        clock.reset();
        dirty = true;
    }
    // The app's note sender: the first waiting note's step, and that note taken off the queue as played.
    StrumStep nextStep() const { return pending.empty() ? StrumStep{} : stepFor(pending.front()); }
    bool takeNextStep(const StrumStep& s) {  // false: the queue no longer starts with that note (nothing taken)
        if (pending.empty() || pending.front().note != s.note || pending.front().bass != s.bass || pending.front().sequence != s.sequence) return false;
        pending.erase(pending.begin());
        takeStep(s);
        return true;
    }

    template <typename Send>
    void stop(Send&& send) {
        auditionOff(send);
        cancelManualPending();
        latched.clear();
        clearHeldBits();
        engine.allNotesOff([&](MidiEvent e) { chordNoteOff(send, e.note); });
        bassEngine.allNotesOff([&](MidiEvent e) { chordNoteOff(send, e.note, true); });
        clearSketchHolds();
        releaseSketchSustain(send);
    }

    // Every note that went out raw, from both sources (keys pressed while OFF, notes passed through
    // on any channel), released now: one note-off each. Not part of stop(), because a mode change
    // must keep them held. An input going away uses releaseSource(), which ends only its own.
    template <typename Send>
    void releaseRawHeld(Send&& send) {
        for (unsigned c = 0; c < 16; ++c)
            for (unsigned k = 0; k < 128; ++k) {
                if (!rawHeld[0][c][k] && !rawHeld[1][c][k]) continue;
                rawHeld[0][c][k] = rawHeld[1][c][k] = false;
                if (!outOn(c, static_cast<uint8_t>(k))) out(send, static_cast<uint8_t>(0x80 | c), static_cast<uint8_t>(k), 0);
            }
    }

    ChordDisplayState displayState() {
        ChordDisplayState s{};
        const SmartChordSettings& set = map.settings();
        s.mode = mode;
        s.tonic = set.tonic;
        s.scale = set.scale;
        s.colour = set.colour;
        s.range = set.range;
        s.family = family;
        s.voicing = style;
        s.fixedType = engine.chordType();
        s.extraBass = bassNote;
        s.latch = latch;
        s.strum = strum;
        s.snap = snap;
        if (lastKey < 0) return s;
        const uint8_t t = targetKey(static_cast<uint8_t>(lastKey));
        s.hasChord = true;
        s.keyPc = static_cast<uint8_t>(t % 12u);
        if (mode == ChordPlayMode::Smart) {
            SmartChordMap::Selection sel;
            if (!map.select(s.keyPc, sel)) { s.hasChord = false; return s; }
            s.root = sel.chord.root;
            s.type = sel.chord.type;
            s.bass = sel.chord.bass;
            s.tag = sel.chord.tag;
            s.index = sel.index;
            s.count = sel.count;
            s.choiceMissing = sel.choiceMissing;
        } else if (mode == ChordPlayMode::Free) {
            s.root = static_cast<uint8_t>(freeKey(t) % 12u);
            s.bass = s.root;
            s.type = ChordFamilies::shape(family, shape);
            s.index = static_cast<uint8_t>(shape);
            s.count = ChordFamilies::size(family);
        } else {
            s.root = s.bass = s.keyPc;
            s.type = engine.chordType();
        }
        return s;
    }
};

// ---- settings file (leia.ini: plain key=value text) -------------------------
inline std::string saveIni(const ChordRouter& r) {
    const SmartChordSettings& s = r.map.settings();
    auto sw = [](bool b) { return b ? "on" : "off"; };
    std::ostringstream o;
    o << "# Leia settings. Plain text; edit freely. Lines starting with # are ignored.\n";
    o << "chordnames=2\n";
    if (!r.inputPort.empty()) o << "input=" << r.inputPort << "\n";
    o << "inputchosen=" << sw(r.inputChosen) << "\n";
    o << "output=" << r.outputPort << "\n";
    o << "outputchosen=" << sw(r.outputChosen) << "\n";
    o << "protectinput=" << sw(r.protectInput) << "\n";
    o << "keyboardchannel=" << (r.inputChannel < 16 ? std::to_string(r.inputChannel + 1u) : std::string("any")) << "\n";
    o << "sendchannel=" << (r.sendChannel < 16 ? std::to_string(r.sendChannel + 1u) : std::string("same")) << "\n";
    if (r.bassChannel < 16) o << "basschannel=" << std::to_string(r.bassChannel + 1u) << "\n";
    o << "mode=" << kModeWords[static_cast<unsigned>(r.mode)] << "\n";
    o << "bypass=" << sw(r.bypass) << "\n";
    if (r.sketchStart != 60) o << "sketchstart=" << r.sketchStart << "\n";
    o << "chord=" << kChords[static_cast<unsigned>(r.engine.chordType())].name << "\n";
    o << "tonic=" << kTonicNames[s.tonic] << "\n";
    o << "scale=" << kScaleWords[static_cast<unsigned>(s.scale)] << "\n";
    o << "extensions=" << kColourWords[static_cast<unsigned>(s.colour)] << "\n";
    o << "voicing=" << kVoicingWords[static_cast<unsigned>(r.style)] << "\n";
    o << "range=" << kRangeWords[static_cast<unsigned>(s.range)] << "\n";
    if (s.target == kNoLeadTarget) o << "target=off\n";
    else o << "target=" << (s.target + 1u) << "\n";
    o << "family=" << kFamilyWords[static_cast<unsigned>(r.family)] << "\n";
    o << "shape=" << r.shape << "\n";
    o << "snap=" << sw(r.snap) << "\n";
    o << "layout=" << kLayoutWords[static_cast<unsigned>(r.layout)] << "\n";
    o << "bass=" << sw(r.bassNote) << "\n";
    o << "latch=" << sw(r.latch) << "\n";
    o << "strum=" << sw(r.strum) << "\n";
    if (r.strumMs == kStrumVelocity) o << "strumms=velocity\n";
    else o << "strumms=" << r.strumMs << "\n";
    o << "strumrate=" << kNoteValues[r.strumRate < kNoteValueCount ? r.strumRate : kNoteValueDefault].word << "\n";
    if (!r.clockPort.empty()) o << "clockin=" << r.clockPort << "\n";
    o << "tempo=" << (r.tempo ? r.tempo : kTempoDefault) << "\n";
    o << "strumsync=" << sw(r.syncTempo) << "\n";  // after clockin= and tempo=, which set it in older files
    o << "strumdirection=" << kStrumDirectionWords[static_cast<unsigned>(r.strumDir)] << "\n";
    o << "strumlength=" << kStrumLengthWords[static_cast<unsigned>(r.strumLength)] << "\n";
    if (r.humanize) o << "humanize=on\n";
    if (r.tuning.any()) {  // untuned settings and presets keep their text as before
        o << "tuningname=" << r.tuning.name << "\n";
        o << "tuningkeys=" << tuning::tuningKeysText(r.tuning) << "\n";
    }
    o << "middlec=" << (middleCOk(r.middleC) ? r.middleC : kMiddleCDefault) << "\n";
    o << "# choiceN = saved chord for scale degree N (semitones above the tonic): type,root offset above the bass\n";
    o << "# choicekeys=own: every key keeps its own choice (files without it are read the old way)\n";
    o << "choicekeys=own\n";
    for (uint8_t d = 0; d < 12; ++d) {
        const StoredChordChoice c = r.map.choice(d);
        if (c.custom)
            o << "choice" << static_cast<unsigned>(d) << "=" << kChords[static_cast<unsigned>(c.type)].name
              << "," << static_cast<unsigned>(c.rootOffset) << "\n";
    }
    o << "knobchannel=" << static_cast<unsigned>(r.controls.knobChannel) + 1u << "\n";
    o << "knobs=";
    for (unsigned k = 0; k < 4; ++k) {
        o << (k ? "," : "");
        if (r.controls.knobs[k] < 0) o << "off";
        else o << r.controls.knobs[k];
    }
    o << "\n";
    for (int i = 0; i < kLearnButtons; ++i) {
        const LearnTarget t = MidiActions::target(i);
        if (r.actions.of(t).valid()) o << learnTargetKey(t) << "=" << r.actions.of(t).iniValue() << "\n";
    }
    if (r.pins.countPinned()) {
        o << "# Pinned keys: key:notes (MIDI note numbers); that key always plays exactly these notes\n";
        o << r.pins.saveLines();
    }
    return o.str();
}

inline bool applySetting(ChordRouter& r, const std::string& key, const std::string& value) {
    unsigned n = 0;
    if (key == "chordnames") return value == "1" || value == "2";
    if (key == "mode") return tryParseMode(value, r.mode);
    if (key == "bypass") return tryParseSwitch(value, r.bypass);
    if (key == "sketchstart") {
        if (!parseUnsigned(value, 115, n) || !ChordRouter::validSketchStart(n)) return false;
        r.sketchStart = n;
        return true;
    }
    if (key == "protectinput") {  // on or off; anything else keeps the protection on (and counts as not understood)
        if (tryParseSwitch(value, r.protectInput)) return true;
        r.protectInput = true;
        return false;
    }
    // keyboardchannel=1-16|any (1), sendchannel=1-16|same (same); anything else keeps the default.
    if (key == "keyboardchannel" || key == "sendchannel" || key == "basschannel") {
        const bool in = key == "keyboardchannel";
        uint8_t& ch = in ? r.inputChannel : key == "basschannel" ? r.bassChannel : r.sendChannel;
        int v = 0;
        for (char c : value) v = (c >= '0' && c <= '9' && v < 100) ? v * 10 + (c - '0') : 1000;
        if (value == (in ? "any" : "same")) ch = 16;
        else if (!value.empty() && v >= 1 && v <= 16) ch = static_cast<uint8_t>(v - 1);
        else { ch = in ? 0 : ChordRouter::kSameChannel; return false; }
        return true;
    }
    // Pad lines from older versions (pads used to be chord buttons): understood and ignored.
    if (key == "padcontrols" || key == "pads" || key == "padchannel") return true;
    if (key == "middlec") {  // 3, 4 or 5; anything else falls back to 4 (and counts as not understood)
        const bool ok = value == "3" || value == "4" || value == "5";
        r.middleC = ok ? static_cast<unsigned>(value[0] - '0') : kMiddleCDefault;
        return ok;
    }
    if (key == "input" || key == "output") {
        if (value.empty() || value.size() > 64) return false;
        (key == "input" ? r.inputPort : r.outputPort) = value;
        // Files without outputchosen= (older versions) always wrote the old default "loopMIDI Port":
        // that one follows the default again; any other name was picked by the user and is kept.
        if (key == "output") r.outputChosen = lower(value) != "loopmidi port";
        // Older files have no inputchosen=: an input they name counts as chosen.
        if (key == "input") r.inputChosen = true;
        return true;
    }
    if (key == "inputchosen") return tryParseSwitch(value, r.inputChosen);  // written after input=, so it wins
    if (key == "outputchosen") return tryParseSwitch(value, r.outputChosen);  // written after output=, so it wins
    if (key == "chord") {
        ChordType t;
        if (!tryParseChord(value, t)) return false;
        r.engine.setChordType(t);
        return true;
    }
    if (key == "tonic") { uint8_t t; return tryParseTonic(value, t) && r.map.setTonic(t); }
    if (key == "scale") {
        ScaleMode m;
        if (!tryParseScale(value, m)) return false;
        (void)r.map.setScale(m);
        return true;
    }
    // colour= and color=: older files.
    if (key == "extensions" || key == "colour" || key == "color") { ChordColour c; return tryParseColour(value, c) && r.map.setColour(c); }
    if (key == "voicing") return tryParseVoicing(value, r.style);
    if (key == "range") {
        ChordRange g;
        if (!tryParseRange(value, g)) return false;
        (void)r.map.setRange(g);
        return true;
    }
    if (key == "target") {  // lead-to target: off, or scale degree 1..10
        if (value == "off") return r.map.setTarget(kNoLeadTarget);
        if (!parseUnsigned(value, kMaxLeadTarget, n) || n == 0) return false;
        return r.map.setTarget(static_cast<uint8_t>(n - 1));
    }
    if (key == "family") return tryParseFamily(value, r.family);
    if (key == "shape") { if (!parseUnsigned(value, 63, n)) return false; r.shape = n; return true; }
    if (key == "snap") return tryParseSwitch(value, r.snap);
    if (key == "layout") return tryParseLayout(value, r.layout);
    if (key == "bass") return tryParseSwitch(value, r.bassNote);
    if (key == "latch") return tryParseSwitch(value, r.latch);
    if (key == "strum") return tryParseSwitch(value, r.strum);
    if (key == "humanize") return tryParseSwitch(value, r.humanize);
    // strumms=velocity or one of RATE's listed ms values; strumdirection=up|down|alternate;
    // strumlength=ring|onestep. Anything else is not understood and changes nothing.
    if (key == "strumms") {
        if (value == "velocity") { r.strumMs = kStrumVelocity; return true; }
        if (!parseUnsigned(value, 2000, n) || n == kStrumVelocity || !strumRateValid(n)) return false;
        r.strumMs = n;
        return true;
    }
    // strumrate=a note value (1/16, 1/8t, 1/4d ...; any letter case); clockin=a port name (empty: NONE);
    // tempo=20-300; strumsync=on|off. Anything else is not understood and changes nothing. Files from before
    // SYNC TO TEMPO (M132) have no strumsync=: RATE was a note value there while CLOCK IN or TEMPO was set,
    // so clockin=<a port> and tempo=<BPM> switch it on, and tempo=off loads as 120 BPM with it off unless a
    // clockin= port came first. Newer files write strumsync= after both, so their own value wins.
    if (key == "strumrate") return tryParseNoteValue(value, r.strumRate);
    if (key == "clockin") {
        if (value.size() > 64) return false;
        r.clockPort = value;
        if (!value.empty()) r.syncTempo = true;
        return true;
    }
    if (key == "tempo") {
        if (value == "off") { r.tempo = kTempoDefault; r.syncTempo = !r.clockPort.empty(); return true; }
        if (!parseUnsigned(value, kTempoMax, n) || n < kTempoMin) return false;
        r.tempo = n;
        r.syncTempo = true;
        return true;
    }
    if (key == "strumsync") return tryParseSwitch(value, r.syncTempo);
    if (key == "strumdirection") {
        for (unsigned i = 0; i < static_cast<unsigned>(StrumDirection::Count); ++i)
            if (value == kStrumDirectionWords[i]) { r.strumDir = static_cast<StrumDirection>(i); return true; }
        return false;
    }
    if (key == "strumlength") {
        for (unsigned i = 0; i < static_cast<unsigned>(StrumLength::Count); ++i)
            if (value == kStrumLengthWords[i]) { r.strumLength = static_cast<StrumLength>(i); return true; }
        return false;
    }
    if (key.compare(0, 6, "choice") == 0) {
        if (!parseUnsigned(key.substr(6), 11, n)) return false;
        const auto parts = splitComma(value);
        StoredChordChoice c;
        unsigned offset = 0;
        if (parts.size() != 2 || !tryParseChord(parts[0], c.type) || !parseUnsigned(parts[1], 11, offset))
            return false;
        c.custom = true;
        c.rootOffset = static_cast<uint8_t>(offset);
        return r.map.setChoice(static_cast<uint8_t>(n), c);
    }
    if (key == "knobchannel") {
        if (!parseUnsigned(value, 16, n) || n < 1) return false;
        r.controls.knobChannel = static_cast<uint8_t>(n - 1u);
        return true;
    }
    if (key == "knobs") {
        const auto parts = splitComma(value);
        if (parts.size() != 4) return false;
        Controls c = r.controls;
        for (unsigned k = 0; k < 4; ++k) {
            if (lower(parts[k]) == "off") c.knobs[k] = -1;
            else if (parseUnsigned(parts[k], 127, n)) c.knobs[k] = static_cast<int>(n);
            else return false;
        }
        r.controls = c;
        return true;
    }
    for (int i = 0; i < kLearnButtons; ++i)
        if (key == learnTargetKey(MidiActions::target(i))) return r.actions.of(MidiActions::target(i)).parse(lower(value));
    if (key == "pin") return r.pins.parsePin(value);
    if (key == "pinname") return r.pins.parseName(value);
    if (key == "tuning") return true;  // TUNING OFF / SYNTH, removed (Q252): older files still load
    if (key == "tuningname") { r.tuning.name = tuning::sanitizeTuningName(value); return true; }
    if (key == "tuningkeys") return tuning::parseTuningKeys(value, r.tuning);
    return false;
}

// Returns how many lines were not understood (they are skipped).
inline unsigned loadIni(const std::string& text, ChordRouter& r, std::string* firstError = nullptr, unsigned* understood = nullptr) {
    std::istringstream in(text);
    std::string line;
    unsigned bad = 0, lineNo = 0;
    if (firstError) firstError->clear();
    if (understood) *understood = 0;
    const auto fail = [&](const std::string& what) {
        ++bad;
        if (firstError && firstError->empty()) *firstError = "Line " + std::to_string(lineNo) + ": " + what;
    };
    bool ownChoiceKeys = false, anyChoice = false;
    while (std::getline(in, line)) {
        ++lineNo;
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
        size_t start = 0;
        while (start < line.size() && std::isspace(static_cast<unsigned char>(line[start]))) ++start;
        line = line.substr(start);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) { fail("expected key=value"); continue; }
        std::string key = lower(line.substr(0, eq)), value = line.substr(eq + 1);
        while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.pop_back();
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value[0]))) value.erase(0, 1);
        if (key == "choicekeys") {
            if (lower(value) == "own") { ownChoiceKeys = true; if (understood) ++*understood; }
            else fail("invalid choicekeys value");
            continue;
        }
        if (key.compare(0, 6, "choice") == 0) anyChoice = true;
        if (!applySetting(r, key, value)) fail("unknown or invalid " + key.substr(0, 40) + "=" + value.substr(0, 80)); else if (understood) ++*understood;
    }
    // An older file or preset: off-scale keys (In-key) used to borrow the scale key's choice.
    if (anyChoice && !ownChoiceKeys) r.map.adoptBorrowedChoices();
    const unsigned n = ChordFamilies::size(r.family);
    if (n && r.shape >= n) r.shape = n - 1u;
    r.pins.finishLoad();
    if (!r.tuning.any()) r.tuning.name.clear();  // a name without its table means nothing
    return bad;
}

// File paths are UTF-8 text and opened as wide (Unicode) paths, so a folder with letters outside
// English (a user name like "Zoë") works.
inline bool utf8Path(const std::string& path, std::filesystem::path& out) {
    try {
        out = std::filesystem::u8path(path);
        return !out.empty();
    } catch (...) {
        return false;
    }
}
inline bool readFile(const std::string& path, std::string& text) {
    std::filesystem::path p;
    if (!utf8Path(path, p)) return false;
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    std::ostringstream s;
    s << in.rdbuf();
    text = s.str();
    return true;
}
// Never rewrites the file in place: the text goes to "<path>.tmp", is flushed to the disk and closed
// with every step checked, and only then replaces the old file in one rename. A crash, power cut or
// full disk leaves the old file whole. Returns false (old file untouched) when any step fails.
inline bool writeFile(const std::string& path, const std::string& text) {
    namespace fs = std::filesystem;
    fs::path target;
    if (!utf8Path(path, target)) return false;
    fs::path tmp = target;
    tmp += ".tmp";
    bool ok = false, created = false;
#ifdef _MSC_VER
    FILE* f = nullptr;
    if (_wfopen_s(&f, tmp.c_str(), L"wb") == 0 && f) {
        created = true;
        ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
        ok = std::fflush(f) == 0 && ok;
        ok = _commit(_fileno(f)) == 0 && ok;
        ok = std::fclose(f) == 0 && ok;
    }
#else
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        if (o) {
            created = true;
            o << text;
            o.flush();
            ok = static_cast<bool>(o);
            o.close();
            ok = ok && !o.fail();
        }
    }
#endif
    std::error_code ec;
    if (ok) {
        fs::rename(tmp, target, ec);  // replaces the old file
        ok = !ec;
    }
    if (!ok && created) fs::remove(tmp, ec);
    return ok;
}

// ---- Listen-only SysEx capture (receives; never transmits) -------------------
// Joins the byte chunks the driver delivers into whole F0..F7 messages.
// Bytes before F0 are ignored; real-time bytes (F8-FF) inside a message are
// skipped; any other status byte, or a message over kMax bytes, drops it.
struct SysexAssembler {
    static constexpr size_t kMax = 65536;
    std::vector<uint8_t> cur;
    bool inMsg = false;
    unsigned dropped = 0;
    template <class F> void feed(const uint8_t* p, size_t n, F&& done) {
        for (size_t i = 0; i < n; ++i) {
            const uint8_t b = p[i];
            if (b == 0xF0) {
                if (inMsg) ++dropped;
                cur.assign(1, b); inMsg = true; continue;
            }
            if (!inMsg) continue;
            if (b >= 0xF8) continue;
            if (b == 0xF7) { cur.push_back(b); done(cur); cur.clear(); inMsg = false; continue; }
            if (b & 0x80) { ++dropped; cur.clear(); inMsg = false; continue; }
            if (cur.size() >= kMax) { ++dropped; cur.clear(); inMsg = false; continue; }
            cur.push_back(b);
        }
    }
};

// ---- Windows app helpers (pure logic, tested on the host) --------------------
// The CC numbers the K1-K4 choices stand for, on MIDI channel 1 (CC 7, 8, 14 and 15).
inline constexpr int kChordKnobCc[4] = {7, 8, 14, 15};

// App start state: chords on in SMART, and no control taken from the DAW. Pads always pass
// through untouched; the knobs do until the user gives one to the chord logic.
inline void applyAppDefaults(ChordRouter& r) {
    r.mode = ChordPlayMode::Smart;
    r.controls.knobChannel = 0;
    for (int& k : r.controls.knobs) k = -1;
}

// 0 = no knob, 1..4 = K1..K4 steps the last-touched key's chord.
inline void setChordKnob(ChordRouter& r, int option) {
    for (int& k : r.controls.knobs) k = -1;
    r.controls.knobChannel = 0;
    if (option >= 1 && option <= 4) r.controls.knobs[0] = kChordKnobCc[option - 1];
}
inline int chordKnobOption(const ChordRouter& r) {
    for (int i = 0; i < 4; ++i)
        if (r.controls.knobs[0] == kChordKnobCc[i] && r.controls.knobChannel == 0) return i + 1;
    return 0;
}

// Windows numbers a second device of the same name "2- Name"; drop that prefix.
inline std::string basePortName(const std::string& name) {
    size_t i = 0;
    while (i < name.size() && name[i] >= '0' && name[i] <= '9') ++i;
    if (i > 0 && i + 1 < name.size() && name[i] == '-' && name[i + 1] == ' ') return name.substr(i + 2);
    return name;
}

// Exact name first (ignoring case), then the same name with a "N- " prefix. -1 = absent.
inline int findPortByName(const std::vector<std::string>& names, const std::string& wanted) {
    const std::string w = lower(wanted);
    if (w.empty()) return -1;
    for (size_t i = 0; i < names.size(); ++i)
        if (lower(names[i]) == w) return static_cast<int>(i);
    for (size_t i = 0; i < names.size(); ++i)
        if (lower(basePortName(names[i])) == w) return static_cast<int>(i);
    return -1;
}

// Same port by the matching rule above: equal names ignoring case and any "N- " prefix.
inline bool samePortName(const std::string& a, const std::string& b) {
    const std::string x = lower(basePortName(a)), y = lower(basePortName(b));
    return !x.empty() && x == y;
}

// NEVER SEND TO THE INPUT KEYBOARD: with the protection on, an output named like the chosen
// input is refused, so chords never go back into the keyboard they came from.
inline bool outputBlocked(bool protect, const std::string& inputPort, const std::string& outName) {
    return protect && samePortName(inputPort, outName);
}

// The ports made by the Leia MIDI driver (tools\leia_midi_driver): one output and one input, both "Leia".
inline constexpr const char* kLeiaPort = "Leia";
inline constexpr const char* kLoopMidiPort = "loopMIDI Port";

// The Leia port carries Leia's own chords: never a keyboard input (reading it back would loop).
inline bool isLeiaPort(const std::string& name) { return samePortName(name, kLeiaPort); }

// The output used while the user has not picked one: the Leia port when its driver is installed
// (an output named "Leia" is listed), otherwise "loopMIDI Port".
inline std::string defaultOutputPort(const std::vector<std::string>& outs) {
    return findPortByName(outs, kLeiaPort) >= 0 ? std::string(kLeiaPort) : std::string(kLoopMidiPort);
}

// The output to use: the user's pick when there is one, else the default above.
inline std::string chooseOutputPort(const std::vector<std::string>& outs, const std::string& saved, bool chosen) {
    return chosen && !saved.empty() ? saved : defaultOutputPort(outs);
}

// The input used when none was chosen yet: the first one that is not the output port, not a
// loopMIDI port and not the Leia port (those carry the app's own chords). -1 = none suitable.
inline int pickDefaultInput(const std::vector<std::string>& ins, const std::string& outputPort) {
    for (size_t i = 0; i < ins.size(); ++i) {
        if (samePortName(ins[i], outputPort)) continue;
        if (lower(ins[i]).find("loopmidi") != std::string::npos) continue;
        if (isLeiaPort(ins[i])) continue;
        return static_cast<int>(i);
    }
    return -1;
}

// Whether a port name is an MPK225 (Windows names it "MPK225", "MPK225 Port A", "2- MPK225" and so on).
inline bool isMpk225Port(const std::string& name) { return lower(name).find("mpk225") != std::string::npos; }

// KEYBOARD IN while the user has not picked one: an MPK225 if one is plugged in, else the first keyboard
// (pickDefaultInput). -1 when there is none.
inline int pickAutoInput(const std::vector<std::string>& ins, const std::string& outputPort) {
    for (size_t i = 0; i < ins.size(); ++i)
        if (isMpk225Port(ins[i]) && !samePortName(ins[i], outputPort) && !isLeiaPort(ins[i])) return static_cast<int>(i);
    return pickDefaultInput(ins, outputPort);
}

// Reads the settings file; when it is missing, reads the file the app used under its old name
// once (fromOld = true), so the caller can save it under the new name. The old file is kept.
inline bool readSettingsWithFallback(const std::string& newPath, const std::string& oldPath,
                                     std::string& text, bool& fromOld) {
    fromOld = false;
    if (readFile(newPath, text)) return true;
    if (oldPath.empty() || !readFile(oldPath, text)) return false;
    fromOld = true;
    return true;
}

// Make list entry `index` of key `keyPc` that key's chord (SMART). Returns false when
// the key has no list or the index is past its end.
inline bool chooseCandidate(ChordRouter& r, uint8_t keyPc, size_t index) {
    SmartChordMap::Selection sel;
    if (!r.map.select(keyPc, sel) || index >= r.map.listSize()) return false;
    const ChordCandidate& c = r.map.list()[index];
    StoredChordChoice choice;
    choice.custom = true;
    choice.type = c.type;
    choice.rootOffset = static_cast<uint8_t>((c.root + 12u - c.bass) % 12u);
    r.dirty = true;
    return r.map.setChoice(SmartChordMap::degreeOf(r.map.settings(), keyPc), choice);
}
