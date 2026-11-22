#pragma once
// Host-side chord router shared by the command-line tool (tools/mpk225_live_chords_win.cpp)
// and the Windows app (tools/mpk225_chords_app_win.cpp). Not firmware; no device writes.
//
// Pass-through rule: everything that is not a key on the keybed channel (or a control the
// user chose to give to the chord logic) leaves unchanged: pads, channel pressure, CCs,
// pitch bend, system common and real-time bytes, and whole SysEx messages.
#include "ChordEngine.h"
#include "ChordFamilies.h"
#include "SmartChordDisplay.h"
#include "SmartChordMap.h"
#include "SmartHarmony.h"
#include "VoicingPlanner.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace mpk225;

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
inline constexpr const char* const kModeWords[] = {"fixed", "smart", "free"};
inline constexpr const char* const kScaleWords[] = {
    "major", "dorian", "phrygian", "lydian", "mixolydian", "minor", "locrian",
    "harmonic-minor", "melodic-minor", "major-pentatonic", "minor-pentatonic", "chromatic"};
inline constexpr const char* const kColourWords[] = {"triads", "7ths", "9ths", "lush"};
inline constexpr const char* const kVoicingWords[] = {"close", "open", "wide", "smooth", "drop2", "rootless"};
inline constexpr const char* const kRangeWords[] = {"in-key", "spice", "anything"};
inline constexpr const char* const kLayoutWords[] = {"chromatic", "degrees"};
inline constexpr const char* const kFamilyWords[] = {
    "major", "minor", "dominant", "altered", "sus", "dim", "sixths", "quartal"};
inline constexpr const char* const kPadNames[] = {
    "SMART", "FREE", "KEY", "RESET", "BASS", "LATCH", "STRUM", "PANIC"};
inline constexpr const char* const kKnobNames[] = {"K1 CHORD", "K2 COLOUR/FAMILY", "K3 VOICING", "K4 SCALE"};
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
    return false;
}
inline bool tryParseTonic(const std::string& name, uint8_t& out) {
    const char* notes[] = {"C","C#","Db","D","D#","Eb","E","F",
                           "F#","Gb","G","G#","Ab","A","A#","Bb","B"};
    const uint8_t values[] = {0,1,1,2,3,3,4,5,6,6,7,8,8,9,10,10,11};
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        if (name == notes[i]) { out = values[i]; return true; }
    return false;
}
inline bool tryParseScale(const std::string& name, ScaleMode& out) {
    unsigned i = 0;
    if (!findWord(kScaleWords, name, i)) return false;
    out = static_cast<ScaleMode>(i);
    return true;
}
inline bool tryParseColour(const std::string& name, ChordColour& out) {
    unsigned i = 0;
    const std::string n = lower(name);
    if (n == "sevenths") i = 1;
    else if (n == "ninths") i = 2;
    else if (!findWord(kColourWords, n, i)) return false;
    out = static_cast<ChordColour>(i);
    return true;
}
inline bool tryParseVoicing(const std::string& name, VoicingStyle& out) {
    unsigned i = 0;
    if (!findWord(kVoicingWords, name, i)) {
        if (lower(name) != "drop-2") return false;
        i = static_cast<unsigned>(VoicingStyle::Drop2);
    }
    out = static_cast<VoicingStyle>(i);
    return true;
}
inline bool tryParseRange(const std::string& name, ChordRange& out) {
    unsigned i = 0;
    if (!findWord(kRangeWords, name, i)) return false;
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
    if (count == 5) {
        unsigned drop = 4;
        for (unsigned i = 4; i > 0; --i)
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
inline void addRootBass(uint8_t* notes, uint8_t& count, uint8_t rootPc) {
    if (!count || count >= 5 || rootPc >= 12) { addBass(notes, count); return; }
    int b = static_cast<int>(notes[0]) - 1;
    while (b >= 0 && static_cast<unsigned>(b) % 12u != rootPc) --b;
    if (b < 0) return;
    for (unsigned i = count; i > 0; --i) notes[i] = notes[i - 1];
    notes[0] = static_cast<uint8_t>(b);
    ++count;
}

// Note name with octave, e.g. "Bb3". middleC is the octave number shown for MIDI note 60: 3, 4 or 5
// (programs differ; Renoise calls note 60 C5). Saved as middlec=; anything else shows as 4.
// Every note name the app shows goes through here. Display only: the MIDI notes never change.
inline constexpr unsigned kMiddleCDefault = 4;
inline bool middleCOk(unsigned middleC) { return middleC >= 3 && middleC <= 5; }
inline std::string noteNameOctave(uint8_t midi, unsigned middleC) {
    if (!middleCOk(middleC)) middleC = kMiddleCDefault;
    return std::string(kTonicNames[midi % 12u]) +
           std::to_string(static_cast<int>(midi / 12u) - 5 + static_cast<int>(middleC));
}
inline std::string noteNamesText(const uint8_t* notes, unsigned count, unsigned middleC) {
    std::string out;
    for (unsigned i = 0; i < count; ++i) {
        if (i) out += ' ';
        out += noteNameOctave(notes[i], middleC);
    }
    return out;
}

enum PadRole : unsigned { PadSmart, PadFree, PadKey, PadReset, PadBass, PadLatch, PadStrum, PadPanic, PadCount };

struct Controls {
    uint8_t padChannel = 9;                      // 0-based: MIDI channel 10
    uint8_t pads[PadCount] = {36, 37, 38, 39, 40, 41, 42, 43};
    uint8_t knobChannel = 0;                     // 0-based: MIDI channel 1
    int knobs[4] = {-1, -1, -1, -1};             // CC numbers; -1 = not learned
};

struct PendingNote { uint64_t due; uint8_t note; uint8_t velocity; };

struct ChordRouter {
    ChordEngine engine;
    uint8_t inputChannel = 0; // 0=channel 1, default factory keybed MIDI ch
    uint32_t emitted = 0;
    ChordPlayMode mode = ChordPlayMode::Fixed;  // main() starts in SMART
    SmartChordMap map;
    VoicingStyle style = VoicingStyle::Smooth;
    ChordFamily family = ChordFamily::Major;
    unsigned shape = 0;
    bool snap = false;
    KeyLayout layout = KeyLayout::Chromatic;
    bool bassNote = false, latch = false, strum = false;
    Controls controls;
    bool padsEnabled = true;
    unsigned middleC = kMiddleCDefault;  // octave number shown for MIDI note 60 (C3, C4 or C5); display only
    // OFF: everything passes through unchanged, keys included. rawHeld[channel][note] marks notes
    // whose note-on went out raw (in OFF, or passed through on another channel), so their note-off
    // also goes out raw after leaving OFF, and releaseRawHeld() can end them if the input goes away.
    bool bypass = false;
    bool rawHeld[16][128]{};
    uint32_t sysexForwarded = 0;
    std::string inputPort = "MPK225";          // matched by exact name, then by prefix
    std::string outputPort = "loopMIDI Port";  // the virtual port the music program opens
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
    std::vector<std::string> log;
    bool dirty = true;
    std::vector<PendingNote> pending;
    bool sounding[128]{};
    std::vector<uint8_t> latched;
    bool keyPadHeld = false;
    bool swallow[128]{};
    bool resetHeld = false, resetFired = false;
    uint64_t resetAt = 0;
    int knobLast[4] = {-1, -1, -1, -1};
    int knobTravel[4] = {0, 0, 0, 0};       // knob values moved since the last step
    static constexpr int kKnobStepSize = 8;  // knob values per step (about 16 steps per full turn)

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

    // Offs first: a note still waiting in the strum queue is simply dropped.
    template <typename Send>
    void emitBatch(const MidiBatch& batch, uint64_t now, Send& send) {
        unsigned onIndex = 0;
        for (uint8_t i = 0; i < batch.count; ++i) {
            const MidiEvent& e = batch.events[i];
            if (e.status == 0x80) {
                auto it = std::find_if(pending.begin(), pending.end(),
                                       [&](const PendingNote& p) { return p.note == e.note; });
                if (it != pending.end()) { pending.erase(it); continue; }
                if (sounding[e.note]) {
                    out(send, static_cast<uint8_t>(0x80 | inputChannel), e.note, 0);
                    sounding[e.note] = false;
                }
            } else {
                if (strum && onIndex > 0) {
                    const uint64_t gap = 5u + 20u * (127u - e.velocity) / 127u;
                    pending.push_back(PendingNote{now + gap * onIndex, e.note, e.velocity});
                } else {
                    out(send, static_cast<uint8_t>(0x90 | inputChannel), e.note, e.velocity);
                    sounding[e.note] = true;
                }
                ++onIndex;
            }
        }
    }

    // Build and play the chord for one physical key.
    template <typename Send>
    void play(uint8_t key, uint8_t velocity, uint64_t now, Send& send) {
        VoicedChord v{};
        char name[48] = "";
        unsigned index = 0, count = 0;
        bool missing = false, fallback = false;
        uint8_t rootlessRoot = 0xFF;     // set when a rootless voicing left the root out
        if (mode == ChordPlayMode::Fixed) {
            const ChordDefinition& c = kChords[static_cast<unsigned>(engine.chordType())];
            for (uint8_t i = 0; i < c.count; ++i) {
                const unsigned pitch = static_cast<unsigned>(key) + c.semitone[i];
                if (pitch <= 127) v.notes[v.count++] = static_cast<uint8_t>(pitch);
            }
            std::sort(v.notes, v.notes + v.count);
            formatChordName(name, sizeof(name), static_cast<uint8_t>(key % 12u), engine.chordType(),
                            static_cast<uint8_t>(key % 12u));
        } else {
            const uint8_t t = mode == ChordPlayMode::Free ? freeKey(targetKey(key)) : targetKey(key);
            const uint8_t low = t > 12 ? static_cast<uint8_t>(t - 12u) : 0;
            const uint8_t high = t < 99 ? static_cast<uint8_t>(t + 28u) : 127;
            bool ok = false;
            if (mode == ChordPlayMode::Smart) {
                SmartChordMap::Selection sel;
                if (map.select(static_cast<uint8_t>(t % 12u), sel)) {
                    ok = VoicingPlanner::planStyled(sel.chord.root, sel.chord.type, sel.chord.bass,
                                                    style, t, previous, low, high, v);
                    formatChordName(name, sizeof(name), sel.chord.root, sel.chord.type, sel.chord.bass);
                    if (ok && sel.chord.bass == sel.chord.root) rootlessRoot = sel.chord.root;
                    index = sel.index;
                    count = sel.count;
                    missing = sel.choiceMissing;
                }
            } else {
                const ChordType type = ChordFamilies::shape(family, shape);
                const uint8_t root = static_cast<uint8_t>(t % 12u);
                ok = VoicingPlanner::planStyled(root, type, VoicingPlanner::kNoBass, style, t,
                                                previous, low, high, v);
                formatChordName(name, sizeof(name), root, type, root);
                if (ok) rootlessRoot = root;
                index = shape;
                count = ChordFamilies::size(family);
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
        if (bassNote) {
            if (style == VoicingStyle::Rootless && rootlessRoot < 12 && v.count && v.notes[0] % 12u != rootlessRoot)
                addRootBass(v.notes, v.count, rootlessRoot);
            else
                addBass(v.notes, v.count);
        }
        sentCount = v.count;
        for (uint8_t i = 0; i < v.count; ++i) sentNotes[i] = v.notes[i];
        sentKey = key;
        const MidiBatch batch = engine.noteOnVoicing(key, velocity, v.notes, v.count);
        emitBatch(batch, now, send);
        char line[160];
        if (fallback)
            std::snprintf(line, sizeof(line), "%s key=%u chord=single note (no voicing fits) voices=1",
                          kPlayModeNames[static_cast<unsigned>(mode)], static_cast<unsigned>(key));
        else if (count)
            std::snprintf(line, sizeof(line), "%s key=%u chord=%s (%u/%u) voices=%u%s",
                          kPlayModeNames[static_cast<unsigned>(mode)], static_cast<unsigned>(key), name,
                          index + 1u, count, static_cast<unsigned>(v.count),
                          missing ? " [saved chord not in this scale, default used]" : "");
        else
            std::snprintf(line, sizeof(line), "%s key=%u chord=%s voices=%u",
                          kPlayModeNames[static_cast<unsigned>(mode)], static_cast<unsigned>(key), name,
                          static_cast<unsigned>(v.count));
        note(std::string(line) + " notes=" + noteNamesText(v.notes, v.count, middleC));
    }

    template <typename Send>
    void releaseLatched(uint64_t now, Send& send, int except) {
        for (uint8_t k : latched)
            if (static_cast<int>(k) != except) emitBatch(engine.noteOff(k), now, send);
        latched.clear();
    }

    template <typename Send>
    void keyOn(uint8_t key, uint8_t velocity, uint64_t now, Send& send) {
        if (keyPadHeld) {
            (void)map.setTonic(static_cast<uint8_t>(key % 12u));
            previous = VoicedChord{};
            swallow[key] = true;
            note(std::string("KEY: tonic is now ") + kTonicNames[key % 12u]);
            return;
        }
        swallow[key] = false;
        if (latch) releaseLatched(now, send, key);
        lastKey = key;
        ++keyPresses;
        lastVelocity = velocity;
        play(key, velocity, now, send);
    }

    template <typename Send>
    void keyOff(uint8_t key, uint64_t now, Send& send) {
        if (swallow[key]) { swallow[key] = false; return; }
        if (latch && engine.isHeld(key)) {
            if (std::find(latched.begin(), latched.end(), key) == latched.end()) latched.push_back(key);
            return;
        }
        emitBatch(engine.noteOff(key), now, send);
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
        if (mode == ChordPlayMode::Smart) {
            map.resetAll();
            note("RESET ALL: every key plays its default chord");
        } else if (mode == ChordPlayMode::Free) {
            family = ChordFamily::Major;
            shape = 0;
            note("RESET ALL: family Major, first shape");
        }
    }

    template <typename Send>
    void panic(Send& send) {
        pending.clear();
        latched.clear();
        engine.allNotesOff([&](MidiEvent e) {
            out(send, static_cast<uint8_t>(0x80 | inputChannel), e.note, 0);
        });
        for (bool& s : sounding) s = false;
        out(send, static_cast<uint8_t>(0xB0 | inputChannel), 120, 0);
        out(send, static_cast<uint8_t>(0xB0 | inputChannel), 123, 0);
        note("PANIC: all notes off");
    }

    template <typename Send>
    void handlePad(unsigned pad, bool on, uint64_t now, Send& send) {
        dirty = true;
        switch (pad) {
            case PadSmart:
            case PadFree:
                if (on) {
                    mode = pad == PadSmart ? ChordPlayMode::Smart : ChordPlayMode::Free;
                    previous = VoicedChord{};
                    note(std::string("Mode ") + kPlayModeNames[static_cast<unsigned>(mode)]);
                }
                break;
            case PadKey:
                keyPadHeld = on;
                if (on) note("KEY held: press a key to set the tonic");
                break;
            case PadReset:
                if (on) { resetHeld = true; resetFired = false; resetAt = now; }
                else if (resetHeld) { resetHeld = false; if (!resetFired) resetTap(); }
                break;
            case PadBass:
                if (on) { bassNote = !bassNote; note(bassNote ? "BASS on" : "BASS off"); }
                break;
            case PadLatch:
                if (on) {
                    latch = !latch;
                    if (!latch) releaseLatched(now, send, -1);
                    note(latch ? "LATCH on" : "LATCH off");
                }
                break;
            case PadStrum:
                if (on) { strum = !strum; note(strum ? "STRUM on" : "STRUM off"); }
                break;
            case PadPanic:
                if (on) panic(send);
                break;
            default: break;
        }
    }

    void chordStep(int delta) {
        if (mode == ChordPlayMode::Smart) {
            if (lastKey < 0) { note("Touch a key first, then turn the chord knob"); return; }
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

    template <typename Send>
    void handleKnob(unsigned k, uint8_t value, uint64_t now, Send& send) {
        // Absolute knob: one step per kKnobStepSize values of travel, so a small turn (which sends
        // many messages) moves one chord, not several. Turning back starts the count again. At the
        // ends of travel (0 or 127, where the knob sends no further change) one message is one step.
        int delta = 0;
        const int v = value;
        if (knobLast[k] < 0 || v == knobLast[k]) {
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
            case 0:
                chordStep(delta);
                if (lastKey >= 0 && engine.isHeld(static_cast<uint8_t>(lastKey)))
                    play(static_cast<uint8_t>(lastKey), lastVelocity, now, send);
                break;
            case 1:
                if (mode == ChordPlayMode::Smart)
                    (void)map.setColour(static_cast<ChordColour>(clampStep(
                        static_cast<unsigned>(map.settings().colour), static_cast<unsigned>(ChordColour::Count))));
                else if (mode == ChordPlayMode::Free) {
                    family = static_cast<ChordFamily>(clampStep(
                        static_cast<unsigned>(family), static_cast<unsigned>(ChordFamily::Count)));
                    shape = 0;
                }
                break;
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

    template <typename Send>
    void consume(uint32_t raw, uint64_t now, Send&& send) {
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
            send(raw & 0x00FFFFFFu);
            ++emitted;
            return;
        }
        const bool noteMsg = type == 0x90 || type == 0x80;
        const bool on = type == 0x90 && velocity != 0;
        if (bypass) {
            if (noteMsg) rawHeld[channel][key] = on;
            send(raw & 0x00FFFFFFu);
            ++emitted;
            return;
        }
        if (noteMsg && !on && rawHeld[channel][key]) {
            rawHeld[channel][key] = false;  // went out raw: release it the way it went out
            send(raw & 0x00FFFFFFu);
            ++emitted;
            return;
        }
        if (padsEnabled && noteMsg && channel == controls.padChannel) {
            for (unsigned p = 0; p < PadCount; ++p)
                if (controls.pads[p] == key) { handlePad(p, on, now, send); return; }
            if (controls.padChannel != inputChannel) {
                rawHeld[channel][key] = on;
                out(send, status, key, velocity);
                return;
            }
        }
        if (type == 0xB0 && channel == controls.knobChannel) {
            for (unsigned k = 0; k < 4; ++k)
                if (controls.knobs[k] == static_cast<int>(key)) { handleKnob(k, velocity, now, send); return; }
        }
        if (noteMsg && channel == inputChannel) {
            if (on) keyOn(key, velocity, now, send);
            else keyOff(key, now, send);
            return;
        }
        if (noteMsg) rawHeld[channel][key] = on;
        send(raw & 0x00FFFFFFu); // pass through CC, pitch wheel, other channels
        ++emitted;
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
        bypass = on;
        previous = VoicedChord{};
        keyPadHeld = false;
        resetHeld = false;
        note(on ? "OFF: everything passes through unchanged"
                : std::string("Chords on: ") + kPlayModeNames[static_cast<unsigned>(mode)]);
    }

    template <typename Send>
    void tick(uint64_t now, Send&& send) {
        for (size_t i = 0; i < pending.size();) {
            if (pending[i].due <= now) {
                out(send, static_cast<uint8_t>(0x90 | inputChannel), pending[i].note, pending[i].velocity);
                sounding[pending[i].note] = true;
                pending.erase(pending.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
        if (resetHeld && !resetFired && now - resetAt >= 1000) {
            resetFired = true;
            resetAll();
        }
    }
    bool needsTick() const { return !pending.empty() || (resetHeld && !resetFired); }

    template <typename Send>
    void stop(Send&& send) {
        pending.clear();
        latched.clear();
        engine.allNotesOff([&](MidiEvent e) {
            if (!sounding[e.note]) return;
            sounding[e.note] = false;
            out(send, static_cast<uint8_t>(0x80 | inputChannel), e.note, 0);
        });
    }

    // The keyboard input is gone (unplugged, closed): notes that went out raw (keys pressed while
    // OFF, notes passed through on any channel) will never get their note-off, so send it now.
    // Not part of stop(), because a mode change must keep them held.
    template <typename Send>
    void releaseRawHeld(Send&& send) {
        for (unsigned c = 0; c < 16; ++c)
            for (unsigned k = 0; k < 128; ++k) {
                if (!rawHeld[c][k]) continue;
                rawHeld[c][k] = false;
                out(send, static_cast<uint8_t>(0x80 | c), static_cast<uint8_t>(k), 0);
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

// ---- settings file (mpk225-chords.ini: plain key=value text) ----------------
inline std::string saveIni(const ChordRouter& r) {
    const SmartChordSettings& s = r.map.settings();
    auto sw = [](bool b) { return b ? "on" : "off"; };
    std::ostringstream o;
    o << "# MPK225 Live Chords settings. Plain text; edit freely. Lines starting with # are ignored.\n";
    o << "chordnames=2\n";
    o << "input=" << r.inputPort << "\n";
    o << "output=" << r.outputPort << "\n";
    o << "mode=" << kModeWords[static_cast<unsigned>(r.mode)] << "\n";
    o << "bypass=" << sw(r.bypass) << "\n";
    o << "chord=" << kChords[static_cast<unsigned>(r.engine.chordType())].name << "\n";
    o << "tonic=" << kTonicNames[s.tonic] << "\n";
    o << "scale=" << kScaleWords[static_cast<unsigned>(s.scale)] << "\n";
    o << "colour=" << kColourWords[static_cast<unsigned>(s.colour)] << "\n";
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
    o << "middlec=" << (middleCOk(r.middleC) ? r.middleC : kMiddleCDefault) << "\n";
    o << "padcontrols=" << sw(r.padsEnabled) << "\n";
    o << "# choiceN = saved chord for scale degree N (semitones above the tonic): type,root offset above the bass\n";
    for (uint8_t d = 0; d < 12; ++d) {
        const StoredChordChoice c = r.map.choice(d);
        if (c.custom)
            o << "choice" << static_cast<unsigned>(d) << "=" << kChords[static_cast<unsigned>(c.type)].name
              << "," << static_cast<unsigned>(c.rootOffset) << "\n";
    }
    o << "padchannel=" << static_cast<unsigned>(r.controls.padChannel) + 1u << "\n";
    o << "pads=";
    for (unsigned p = 0; p < PadCount; ++p) o << (p ? "," : "") << static_cast<unsigned>(r.controls.pads[p]);
    o << "\nknobchannel=" << static_cast<unsigned>(r.controls.knobChannel) + 1u << "\n";
    o << "knobs=";
    for (unsigned k = 0; k < 4; ++k) {
        o << (k ? "," : "");
        if (r.controls.knobs[k] < 0) o << "off";
        else o << r.controls.knobs[k];
    }
    o << "\n";
    return o.str();
}

inline bool applySetting(ChordRouter& r, const std::string& key, const std::string& value) {
    unsigned n = 0;
    if (key == "chordnames") return value == "1" || value == "2";
    if (key == "mode") return tryParseMode(value, r.mode);
    if (key == "bypass") return tryParseSwitch(value, r.bypass);
    if (key == "padcontrols") return tryParseSwitch(value, r.padsEnabled);
    if (key == "middlec") {  // 3, 4 or 5; anything else falls back to 4 (and counts as not understood)
        const bool ok = value == "3" || value == "4" || value == "5";
        r.middleC = ok ? static_cast<unsigned>(value[0] - '0') : kMiddleCDefault;
        return ok;
    }
    if (key == "input" || key == "output") {
        if (value.empty() || value.size() > 64) return false;
        (key == "input" ? r.inputPort : r.outputPort) = value;
        return true;
    }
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
    if (key == "colour" || key == "color") { ChordColour c; return tryParseColour(value, c) && r.map.setColour(c); }
    if (key == "voicing") return tryParseVoicing(value, r.style);
    if (key == "range") {
        ChordRange g;
        if (!tryParseRange(value, g)) return false;
        (void)r.map.setRange(g);
        return true;
    }
    if (key == "target") {  // lead-to target: off, or scale degree 1..7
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
    if (key == "padchannel" || key == "knobchannel") {
        if (!parseUnsigned(value, 16, n) || n < 1) return false;
        (key == "padchannel" ? r.controls.padChannel : r.controls.knobChannel) = static_cast<uint8_t>(n - 1u);
        return true;
    }
    if (key == "pads") {
        const auto parts = splitComma(value);
        if (parts.size() != PadCount) return false;
        Controls c = r.controls;
        for (unsigned p = 0; p < PadCount; ++p) {
            if (!parseUnsigned(parts[p], 127, n)) return false;
            c.pads[p] = static_cast<uint8_t>(n);
        }
        r.controls = c;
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
    return false;
}

// Returns how many lines were not understood (they are skipped).
inline unsigned loadIni(const std::string& text, ChordRouter& r) {
    std::istringstream in(text);
    std::string line;
    unsigned bad = 0;
    while (std::getline(in, line)) {
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
        size_t start = 0;
        while (start < line.size() && std::isspace(static_cast<unsigned char>(line[start]))) ++start;
        line = line.substr(start);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) { ++bad; continue; }
        std::string key = lower(line.substr(0, eq)), value = line.substr(eq + 1);
        while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.pop_back();
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value[0]))) value.erase(0, 1);
        if (!applySetting(r, key, value)) ++bad;
    }
    const unsigned n = ChordFamilies::size(r.family);
    if (n && r.shape >= n) r.shape = n - 1u;
    return bad;
}

inline bool readFile(const std::string& path, std::string& text) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream s;
    s << in.rdbuf();
    text = s.str();
    return true;
}
inline bool writeFile(const std::string& path, const std::string& text) {
    std::ofstream o(path, std::ios::binary | std::ios::trunc);
    if (!o) return false;
    o << text;
    return static_cast<bool>(o);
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
// One-line description, e.g. "Akai MPK225, command 0x10, \"Generic \" (byte 7 = 25)".
// Byte 7 is NOT simply the preset number: LiveLite (preset 1) arrived with 1,
// Hybrid 3 (preset 3) with 2. The name is the reliable label.
inline std::string describeSysex(const std::vector<uint8_t>& m) {
    char buf[160];
    std::string head;
    for (size_t i = 0; i < m.size() && i < 8; ++i) {
        std::snprintf(buf, sizeof(buf), "%s%02X", i ? " " : "", m[i]); head += buf;
    }
    if (m.size() < 9 || m[1] != 0x47) return head + (m.size() > 1 && m[1] != 0x47 ? "  (not Akai)" : "");
    const char* model = m[3] == 0x23 ? "MPK225" : m[3] == 0x24 ? "MPK249" : m[3] == 0x25 ? "MPK261" : "unknown model";
    std::snprintf(buf, sizeof(buf), "  Akai %s, command 0x%02X", model, m[4]); head += buf;
    if (m.size() >= 17) {
        std::string name;
        for (size_t i = 8; i < 16; ++i) name += (m[i] >= 0x20 && m[i] < 0x7F) ? static_cast<char>(m[i]) : '.';
        std::snprintf(buf, sizeof(buf), ", \"%s\" (byte 7 = %u)", name.c_str(), m[7]); head += buf;
    }
    return head;
}
// File name "mpk-sysex-YYYYMMDD-HHMMSS-NN[-MPK225-Name].syx".
inline std::string sysexFileName(unsigned y, unsigned mo, unsigned d, unsigned h, unsigned mi, unsigned s,
                                 unsigned seq, const std::vector<uint8_t>& m) {
    char buf[96];
    std::snprintf(buf, sizeof(buf), "mpk-sysex-%04u%02u%02u-%02u%02u%02u-%02u", y, mo, d, h, mi, s, seq % 100u);
    std::string name(buf);
    if (m.size() >= 17 && m[1] == 0x47 && m[3] == 0x23) {
        name += "-MPK225-";
        for (size_t i = 8; i < 16; ++i) {
            const char c = static_cast<char>(m[i]);
            if (std::isalnum(static_cast<unsigned char>(c))) name += c;
        }
    }
    return name + ".syx";
}

// ---- Windows app helpers (pure logic, tested on the host) --------------------
// The MPK225's K1-K4 send CC 7, 8, 14 and 15 on channel 1 in its factory preset.
inline constexpr int kMpkKnobCc[4] = {7, 8, 14, 15};

// App start state: chords on in SMART, and no control taken from the DAW. Pads and
// knobs pass through untouched until the user gives one to the chord logic.
inline void applyAppDefaults(ChordRouter& r) {
    r.mode = ChordPlayMode::Smart;
    r.padsEnabled = false;
    r.controls.knobChannel = 0;
    for (int& k : r.controls.knobs) k = -1;
}

// 0 = no knob, 1..4 = K1..K4 steps the last-touched key's chord.
inline void setChordKnob(ChordRouter& r, int option) {
    for (int& k : r.controls.knobs) k = -1;
    r.controls.knobChannel = 0;
    if (option >= 1 && option <= 4) r.controls.knobs[0] = kMpkKnobCc[option - 1];
}
inline int chordKnobOption(const ChordRouter& r) {
    for (int i = 0; i < 4; ++i)
        if (r.controls.knobs[0] == kMpkKnobCc[i] && r.controls.knobChannel == 0) return i + 1;
    return 0;
}

inline bool isMpk225PortName(const std::string& name) {
    return lower(name).find("mpk225") != std::string::npos;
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
    return r.map.setChoice(SmartChordMap::degreeOf(r.map.settings(), sel.key), choice);
}
