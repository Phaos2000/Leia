// Stock-MPK225 host-side MIDI proof, not firmware. No SysEx/update/USB writes.
// Windows uses built-in WinMM. This program NEVER opens an MPK225 MIDI output.
//
// Modes: SMART (each key plays a chord that fits the scale; K1 changes the
// last-touched key's chord), FREE (same chord shape on every key), FIXED
// (the original --chord mode). Chord choices are rule-based: scale fit plus
// a curated table. They are not context-aware or "intelligent".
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

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include <conio.h>
#pragma comment(lib, "winmm.lib")
#endif

using namespace mpk225;

static uint32_t pack(uint8_t status, uint8_t key, uint8_t velocity) {
    return static_cast<uint32_t>(status) |
           (static_cast<uint32_t>(key) << 8) |
           (static_cast<uint32_t>(velocity) << 16);
}

static std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static bool parseUnsigned(const std::string& text, unsigned max, unsigned& result) {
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

static std::vector<std::string> splitComma(const std::string& text) {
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
static const char* const kModeWords[] = {"fixed", "smart", "free"};
static const char* const kScaleWords[] = {
    "major", "dorian", "phrygian", "lydian", "mixolydian", "minor", "locrian",
    "harmonic-minor", "melodic-minor", "major-pentatonic", "minor-pentatonic", "chromatic"};
static const char* const kColourWords[] = {"triads", "7ths", "9ths", "lush"};
static const char* const kVoicingWords[] = {"close", "open", "wide", "smooth"};
static const char* const kRangeWords[] = {"in-key", "spice", "anything"};
static const char* const kLayoutWords[] = {"chromatic", "degrees"};
static const char* const kFamilyWords[] = {
    "major", "minor", "dominant", "altered", "sus", "dim", "sixths", "quartal"};
static const char* const kPadNames[] = {
    "SMART", "FREE", "KEY", "RESET", "BASS", "LATCH", "STRUM", "PANIC"};
static const char* const kKnobNames[] = {"K1 CHORD", "K2 COLOUR/FAMILY", "K3 VOICING", "K4 SCALE"};
static_assert(sizeof(kScaleWords) / sizeof(kScaleWords[0]) ==
              static_cast<unsigned>(ScaleMode::Count), "scale words");
static_assert(sizeof(kFamilyWords) / sizeof(kFamilyWords[0]) ==
              static_cast<unsigned>(ChordFamily::Count), "family words");

template <size_t N>
static bool findWord(const char* const (&table)[N], const std::string& text, unsigned& index) {
    const std::string wanted = lower(text);
    for (unsigned i = 0; i < N; ++i)
        if (wanted == table[i]) { index = i; return true; }
    return false;
}

static bool tryParseChord(const std::string& name, ChordType& out) {
    for (unsigned n = 0; n < static_cast<unsigned>(ChordType::Count); ++n)
        if (name == kChords[n].name) { out = static_cast<ChordType>(n); return true; }
    return false;
}
static bool tryParseTonic(const std::string& name, uint8_t& out) {
    const char* notes[] = {"C","C#","Db","D","D#","Eb","E","F",
                           "F#","Gb","G","G#","Ab","A","A#","Bb","B"};
    const uint8_t values[] = {0,1,1,2,3,3,4,5,6,6,7,8,8,9,10,10,11};
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i)
        if (name == notes[i]) { out = values[i]; return true; }
    return false;
}
static bool tryParseScale(const std::string& name, ScaleMode& out) {
    unsigned i = 0;
    if (!findWord(kScaleWords, name, i)) return false;
    out = static_cast<ScaleMode>(i);
    return true;
}
static bool tryParseColour(const std::string& name, ChordColour& out) {
    unsigned i = 0;
    const std::string n = lower(name);
    if (n == "sevenths") i = 1;
    else if (n == "ninths") i = 2;
    else if (!findWord(kColourWords, n, i)) return false;
    out = static_cast<ChordColour>(i);
    return true;
}
static bool tryParseVoicing(const std::string& name, VoicingStyle& out) {
    unsigned i = 0;
    if (!findWord(kVoicingWords, name, i)) return false;
    out = static_cast<VoicingStyle>(i);
    return true;
}
static bool tryParseRange(const std::string& name, ChordRange& out) {
    unsigned i = 0;
    if (!findWord(kRangeWords, name, i)) return false;
    out = static_cast<ChordRange>(i);
    return true;
}
static bool tryParseLayout(const std::string& name, KeyLayout& out) {
    unsigned i = 0;
    if (!findWord(kLayoutWords, name, i)) return false;
    out = static_cast<KeyLayout>(i);
    return true;
}
static bool tryParseFamily(const std::string& name, ChordFamily& out) {
    unsigned i = 0;
    if (!findWord(kFamilyWords, name, i) && !findWord(kChordFamilyShortNames, name, i)) return false;
    out = static_cast<ChordFamily>(i);
    return true;
}
static bool tryParseMode(const std::string& name, ChordPlayMode& out) {
    unsigned i = 0;
    if (!findWord(kModeWords, name, i)) return false;
    out = static_cast<ChordPlayMode>(i);
    return true;
}
static bool tryParseSwitch(const std::string& name, bool& out) {
    const std::string n = lower(name);
    if (n == "on" || n == "1" || n == "yes" || n == "true") { out = true; return true; }
    if (n == "off" || n == "0" || n == "no" || n == "false") { out = false; return true; }
    return false;
}

// Extra bass: one note an octave below the lowest note. A full 5-voice chord
// first drops the upper copy of the bass pitch class (else its top note).
static void addBass(uint8_t* notes, uint8_t& count) {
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
    VoicedChord previous{};
    unsigned fallbacks = 0;
    int lastKey = -1;
    uint8_t lastVelocity = 100;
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
        if (bassNote) addBass(v.notes, v.count);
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
        note(line);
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
            if (lastKey < 0) { note("Touch a key first, then turn K1"); return; }
            SmartChordMap::Selection sel;
            (void)map.step(static_cast<uint8_t>(targetKey(static_cast<uint8_t>(lastKey)) % 12u), delta, sel);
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
        // Absolute knob: one step per message, direction from the last value.
        int delta = 0;
        const int v = value;
        if (knobLast[k] < 0 || v == knobLast[k]) delta = v == 0 ? -1 : (v == 127 ? 1 : 0);
        else delta = v > knobLast[k] ? 1 : -1;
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
        if (status < 0x80 || status >= 0xF0) return; // never forward SysEx/system data
        const bool noteMsg = type == 0x90 || type == 0x80;
        const bool on = type == 0x90 && velocity != 0;
        if (padsEnabled && noteMsg && channel == controls.padChannel) {
            for (unsigned p = 0; p < PadCount; ++p)
                if (controls.pads[p] == key) { handlePad(p, on, now, send); return; }
            if (controls.padChannel != inputChannel) { out(send, status, key, velocity); return; }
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
        send(raw & 0x00FFFFFFu); // pass through CC, pitch wheel, other channels
        ++emitted;
    }
    template <typename Send>
    void consume(uint32_t raw, Send&& send) { consume(raw, 0, send); }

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
static std::string saveIni(const ChordRouter& r) {
    const SmartChordSettings& s = r.map.settings();
    auto sw = [](bool b) { return b ? "on" : "off"; };
    std::ostringstream o;
    o << "# MPK225 Live Chords settings. Plain text; edit freely. Lines starting with # are ignored.\n";
    o << "mode=" << kModeWords[static_cast<unsigned>(r.mode)] << "\n";
    o << "chord=" << kChords[static_cast<unsigned>(r.engine.chordType())].name << "\n";
    o << "tonic=" << kTonicNames[s.tonic] << "\n";
    o << "scale=" << kScaleWords[static_cast<unsigned>(s.scale)] << "\n";
    o << "colour=" << kColourWords[static_cast<unsigned>(s.colour)] << "\n";
    o << "voicing=" << kVoicingWords[static_cast<unsigned>(r.style)] << "\n";
    o << "range=" << kRangeWords[static_cast<unsigned>(s.range)] << "\n";
    o << "family=" << kFamilyWords[static_cast<unsigned>(r.family)] << "\n";
    o << "shape=" << r.shape << "\n";
    o << "snap=" << sw(r.snap) << "\n";
    o << "layout=" << kLayoutWords[static_cast<unsigned>(r.layout)] << "\n";
    o << "bass=" << sw(r.bassNote) << "\n";
    o << "latch=" << sw(r.latch) << "\n";
    o << "strum=" << sw(r.strum) << "\n";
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

static bool applySetting(ChordRouter& r, const std::string& key, const std::string& value) {
    unsigned n = 0;
    if (key == "mode") return tryParseMode(value, r.mode);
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
static unsigned loadIni(const std::string& text, ChordRouter& r) {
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

[[maybe_unused]] static bool readFile(const std::string& path, std::string& text) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::ostringstream s;
    s << in.rdbuf();
    text = s.str();
    return true;
}
[[maybe_unused]] static bool writeFile(const std::string& path, const std::string& text) {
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
static std::string describeSysex(const std::vector<uint8_t>& m) {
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
static std::string sysexFileName(unsigned y, unsigned mo, unsigned d, unsigned h, unsigned mi, unsigned s,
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

// ---- CLI wrappers (exit with a list of valid words) -------------------------
template <typename T, typename F>
static T cliParse(F parser, const char* value, const char* what, const char* allowed) {
    T out{};
    if (parser(std::string(value), out)) return out;
    std::fprintf(stderr, "Unknown %s '%s'. Use: %s\n", what, value, allowed);
    std::exit(2);
}

[[maybe_unused]] static ChordType parseChord(const char* name) {
    ChordType t;
    if (tryParseChord(name, t)) return t;
    std::fprintf(stderr, "Unknown chord '%s'. Available:\n", name);
    for (unsigned n = 0; n < static_cast<unsigned>(ChordType::Count); ++n)
        std::fprintf(stderr, "%s%s", kChords[n].name, n % 12 == 11 ? "\n" : " ");
    std::fprintf(stderr, "\n");
    std::exit(2);
}

[[maybe_unused]] static uint8_t parseTonic(const char* name) {
    uint8_t t = 0;
    if (tryParseTonic(name, t)) return t;
    std::fprintf(stderr, "Unknown tonic '%s' (examples: C, F#, Bb)\n", name);
    std::exit(2);
}

[[maybe_unused]] static ScaleMode parseScale(const char* name) {
    ScaleMode m;
    if (tryParseScale(name, m)) return m;
    std::fprintf(stderr, "Unknown scale '%s'. Try major, minor, dorian, harmonic-minor, chromatic.\n", name);
    std::exit(2);
}

[[maybe_unused]] static HarmonyFilter parseFilter(const char* name) {
    const std::string filter(name);
    if (filter == "strict") return HarmonyFilter::Strict;
    if (filter == "borrowed") return HarmonyFilter::Borrowed;
    if (filter == "any") return HarmonyFilter::Any;
    std::fprintf(stderr, "Unknown filter '%s' (strict / borrowed / any)\n", name);
    std::exit(2);
}

// List every compatible type (all roots or one chosen root). Source of truth
// is the same no-allocation SmartHarmony evaluation used by the firmware model.
[[maybe_unused]] static size_t showSuggestions(const HarmonyContext& context,
                                                const char* rootArg) {
    const bool allRoots = std::string(rootArg) == "all";
    const uint8_t filterRoot = allRoots ? 0 : parseTonic(rootArg);
    std::array<HarmonySuggestion, SmartHarmony::kPossibilities> found{};
    size_t n = 0;
    SmartHarmony::forEach(context, [&](HarmonySuggestion item) {
        if (allRoots || item.root == filterRoot) found[n++] = item;
    });
    // Stable ties retain enumeration order; score is a heuristic.
    std::stable_sort(found.begin(), found.begin() + n,
        [](const HarmonySuggestion& a, const HarmonySuggestion& b) {
            return a.score > b.score;
        });
    const char* pitches[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    std::printf("%zu compatible voiced chord types; rank is heuristic only:\n", n);
    for (size_t i=0;i<n;++i) {
        const auto& choice=found[i];
        std::printf("%3zu  %-2s %-11s score=%d  non-scale=%u  shared=%u  motion=%u\n",
                    i+1,pitches[choice.root],
                    kChords[static_cast<unsigned>(choice.type)].name,
                    static_cast<int>(choice.score),
                    static_cast<unsigned>(choice.nonScaleTones),
                    static_cast<unsigned>(choice.sharedTones),
                    static_cast<unsigned>(choice.motion));
    }
    if (n==0) std::puts("No matches. Try --filter borrowed or --filter any.");
    return n;
}

// Read-only: the SMART list for one key under the current settings.
[[maybe_unused]] static int showCandidates(ChordRouter& r, const char* keyArg) {
    uint8_t pc = 0;
    if (!tryParseTonic(keyArg, pc)) {
        std::fprintf(stderr, "Unknown key '%s' (examples: C, F#, Bb)\n", keyArg);
        return 2;
    }
    const SmartChordSettings& s = r.map.settings();
    SmartChordMap::Selection sel;
    if (!r.map.select(pc, sel)) { std::puts("No chords for that key."); return 0; }
    const size_t def = SmartChordMap::defaultIndex(s, sel.key, r.map.list(), r.map.listSize());
    std::printf("SMART chords for %s in %s %s, colour %s, range %s",
                kTonicNames[pc], kTonicNames[s.tonic], kScaleLongNames[static_cast<unsigned>(s.scale)],
                kColourNames[static_cast<unsigned>(s.colour)], kRangeNames[static_cast<unsigned>(s.range)]);
    if (sel.key != pc) std::printf(" (off-scale key: uses the list of %s)", kTonicNames[sel.key]);
    std::printf(":\n");
    std::puts("Rule-based: scale fit plus a curated table. Not context-aware.");
    const char* kinds[] = {"root position", "slash chord", "spice", "other"};
    const char* tags[] = {"", "borrowed", "secondary dominant", "Neapolitan", "tritone sub",
                          "passing diminished", "fallback"};
    for (size_t i = 0; i < r.map.listSize(); ++i) {
        const ChordCandidate& c = r.map.list()[i];
        char name[32];
        formatChordName(name, sizeof(name), c.root, c.type, c.bass);
        const unsigned tag = static_cast<unsigned>(c.tag);
        std::printf("%3zu  %-12s %-13s %-19s%s%s\n", i + 1, name, kinds[static_cast<unsigned>(c.kind)],
                    tag < 7 ? tags[tag] : "", i == def ? " [default]" : "",
                    i == sel.index ? " [current]" : "");
    }
    return 0;
}

static bool refsZero(const ChordEngine& e) {
    for (unsigned n = 0; n < 128; ++n)
        if (e.noteReferences(static_cast<uint8_t>(n))) return false;
    return true;
}
static unsigned noteOf(uint32_t m) { return (m >> 8) & 0x7Fu; }
static unsigned statusOf(uint32_t m) { return m & 0xFFu; }

static int selfTest() {
    ChordRouter router;
    router.engine.setChordType(ChordType::Major7);
    std::vector<uint32_t> messages;
    auto send = [&](uint32_t data) { messages.push_back(data); };
    router.consume(pack(0x90,60,90),send); // C E G B
    if (messages.size()!=4) return 1;
    if (((messages[3]>>8)&0x7F)!=71) return 2;
    router.consume(pack(0x90,64,90),send); // E G# B D#, B/E shared
    if (messages.size()!=6) return 3; // 2 new, 2 shared (E and B)
    router.consume(pack(0x80,60,0),send); // C and G release; E/B shared
    if (messages.size()!=8) return 4;
    router.consume(pack(0x90,64,0),send); // note-on velocity 0 = off
    if (messages.size()!=12) return 5;
    router.consume(pack(0xB0,1,72),send); // modwheel passthrough
    if (messages.back()!=pack(0xB0,1,72)) return 6;
    router.consume(pack(0xF0,0,0),send); // outgoing system/SysEx forbidden
    if (messages.size()!=13) return 7;
    router.consume(pack(0x90,60,70),send);
    router.stop(send);                    // all released safely
    if (messages.size()!=21) return 8;   // 4 more on + 4 off
    if (!refsZero(router.engine)) return 9;
    // Enumeration covers all 49 types at each of 12 roots.
    HarmonyContext listContext{};
    if (SmartHarmony::forEach(listContext, [](HarmonySuggestion){}) != 73) return 20;
    listContext.filter=HarmonyFilter::Any;
    if (SmartHarmony::forEach(listContext, [](HarmonySuggestion){}) !=
        SmartHarmony::kPossibilities) return 21;

    const uint16_t scale = SmartHarmony::scaleMask(0, ScaleMode::Major);
    std::vector<uint32_t> result;
    auto track = [&](uint32_t msg) { result.push_back(msg); };
    {   // SMART: C key gives a 3-5 note chord, all in C major.
        ChordRouter smart;
        smart.mode = ChordPlayMode::Smart;
        smart.consume(pack(0x90,60,91),track);
        if (result.size()<3 || result.size()>5) return 10;
        for (auto msg : result) {
            if (statusOf(msg)!=0x90u) return 11;
            if (!(scale & (1u<<(noteOf(msg)%12)))) return 12;
        }
        const size_t generated = result.size();
        smart.consume(pack(0x90,60,0),track); // velocity-zero note off
        if (result.size()!=generated*2) return 13;
        if (!refsZero(smart.engine)) return 14;
        // Off-scale C#: a spice chord with C# in the bass, not a single note.
        result.clear();
        smart.consume(pack(0x90,61,88),track);
        if (result.size()<3 || result.size()>5 || smart.fallbacks!=0) return 15;
        unsigned lowest = 127;
        for (auto msg : result) lowest = (std::min)(lowest, noteOf(msg));
        if (lowest!=61) return 15;
        const size_t spice = result.size();
        smart.consume(pack(0x80,61,0),track);
        if (result.size()!=spice*2) return 16;
        result.clear();
        smart.consume(pack(0x90,67,95),track); // G follows the previous chord
        if (result.empty() || result.size()>5) return 17;
        for (auto msg : result)
            if (!(scale & (1u<<(noteOf(msg)%12)))) return 18;
        smart.stop(track);
        if (!refsZero(smart.engine)) return 19;
    }
    {   // FREE: Minor family, Close voicing: the same shape on every key.
        ChordRouter fr;
        fr.mode = ChordPlayMode::Free;
        fr.family = ChordFamily::Minor;
        fr.style = VoicingStyle::Close;
        result.clear();
        fr.consume(pack(0x90,62,90),track);
        if (result.size()!=3 || noteOf(result[0])!=62 || noteOf(result[1])!=65 || noteOf(result[2])!=69) return 22;
        fr.consume(pack(0x80,62,0),track);
        result.clear();
        fr.consume(pack(0x90,64,90),track);
        if (result.size()!=3 || noteOf(result[0])!=64 || noteOf(result[1])!=67 || noteOf(result[2])!=71) return 23;
        fr.consume(pack(0x80,64,0),track);
        // K1 learned as CC21: first message only sets the reference value.
        fr.controls.knobs[0] = 21;
        fr.consume(pack(0xB0,21,64),track);
        fr.consume(pack(0xB0,21,65),track);
        if (fr.shape!=1 || !refsZero(fr.engine)) return 24;
    }
    {   // Pads on channel 10 never become chords; other ch10 notes pass through.
        ChordRouter p;
        result.clear();
        p.consume(pack(0x99,36,100),track);
        p.consume(pack(0x89,36,0),track);
        if (p.mode!=ChordPlayMode::Smart || !result.empty()) return 25;
        p.consume(pack(0x99,50,100),track);
        if (result.size()!=1 || result[0]!=pack(0x99,50,100)) return 25;
        // KEY held + key G: tonic G, silent, and the key's release is swallowed.
        result.clear();
        p.consume(pack(0x99,38,100),track);
        p.consume(pack(0x90,67,100),track);
        p.consume(pack(0x89,38,0),track);
        p.consume(pack(0x80,67,0),track);
        if (p.map.settings().tonic!=7 || !result.empty() || p.swallow[67]) return 26;
    }
    {   // STRUM: first voice now, the rest 5 ms apart at full velocity.
        ChordRouter s;
        s.mode = ChordPlayMode::Smart;
        result.clear();
        s.consume(pack(0x99,42,100),1000,track);
        s.consume(pack(0x90,60,127),1000,track);
        const size_t queued = s.pending.size();
        if (!s.strum || result.size()!=1 || queued<2 || !s.needsTick()) return 27;
        s.tick(1004,track);
        if (result.size()!=1) return 27;
        s.tick(1005,track);
        if (result.size()!=2) return 27;
        s.tick(1000 + 5*queued,track);
        if (result.size()!=1+queued || s.needsTick()) return 27;
        s.consume(pack(0x80,60,0),2000,track);
        if (!refsZero(s.engine)) return 27;
        // Release before the queue empties: unsent notes are dropped, one off.
        result.clear();
        s.consume(pack(0x90,62,127),3000,track);
        s.consume(pack(0x80,62,0),3001,track);
        if (result.size()!=2 || statusOf(result[1])!=0x80u || !s.pending.empty() || !refsZero(s.engine)) return 28;
    }
    {   // LATCH: release keeps sounding; LATCH off releases.
        ChordRouter l;
        l.mode = ChordPlayMode::Smart;
        result.clear();
        l.consume(pack(0x99,41,100),track);
        l.consume(pack(0x90,60,90),track);
        const size_t ons = result.size();
        l.consume(pack(0x80,60,0),track);
        if (result.size()!=ons || !l.engine.isHeld(60)) return 29;
        l.consume(pack(0x99,41,100),track);
        if (l.latch || result.size()!=ons*2 || !refsZero(l.engine)) return 29;
    }
    {   // BASS: extra note an octave below the chord.
        ChordRouter b;
        b.mode = ChordPlayMode::Free;
        b.family = ChordFamily::Minor;
        b.style = VoicingStyle::Close;
        result.clear();
        b.consume(pack(0x99,40,100),track);
        b.consume(pack(0x90,62,90),track);
        if (result.size()!=4 || noteOf(result[0])!=50 || noteOf(result[1])!=62 ||
            noteOf(result[2])!=65 || noteOf(result[3])!=69) return 30;
        b.stop(track);
        if (!refsZero(b.engine)) return 30;
    }
    {   // K1 in SMART: changes the held key's chord, re-sounds it, is saved.
        ChordRouter k;
        k.mode = ChordPlayMode::Smart;
        k.controls.knobs[0] = 21;
        result.clear();
        k.consume(pack(0x90,64,90),track);
        const size_t first = result.size();
        const ChordDisplayState before = k.displayState();
        k.consume(pack(0xB0,21,127),track);
        const ChordDisplayState after = k.displayState();
        if (result.size()<=first || !k.map.choice(4).custom || after.index!=before.index+1) return 31;
        char line[200];
        formatChordStatusLine(line, sizeof(line), after);
        char name[32], pos[16];
        formatChordName(name, sizeof(name), after.root, after.type, after.bass);
        std::snprintf(pos, sizeof(pos), "(%u/%u)", after.index+1u, static_cast<unsigned>(after.count));
        if (!std::strstr(line, name) || !std::strstr(line, pos)) return 31;
        // RESET tap: back to the default for that key.
        k.consume(pack(0x99,39,100),5000,track);
        k.consume(pack(0x89,39,0),5100,track);
        if (k.map.choice(4).custom) return 32;
        // RESET hold: all keys back to default after one second.
        k.consume(pack(0xB0,21,127),track);
        if (!k.map.choice(4).custom) return 33;
        k.consume(pack(0x99,39,100),6000,track);
        k.tick(6999,track);
        if (!k.map.choice(4).custom) return 33;
        k.tick(7000,track);
        k.consume(pack(0x89,39,0),7100,track);
        if (k.map.choice(4).custom) return 33;
        k.stop(track);
        if (!refsZero(k.engine)) return 33;
    }
    {   // Settings file round trip; bad lines are counted and skipped.
        ChordRouter a;
        a.mode = ChordPlayMode::Free;
        (void)a.map.setTonic(7);
        (void)a.map.setScale(ScaleMode::Dorian);
        (void)a.map.setColour(ChordColour::Ninths);
        (void)a.map.setRange(ChordRange::Anything);
        a.style = VoicingStyle::Wide;
        a.family = ChordFamily::Sus;
        a.shape = 2;
        a.snap = true;
        a.layout = KeyLayout::Degrees;
        a.bassNote = true;
        a.strum = true;
        a.engine.setChordType(ChordType::Minor9);
        StoredChordChoice c;
        c.custom = true;
        c.type = ChordType::Minor9;
        (void)a.map.setChoice(4, c);
        a.controls.pads[0] = 44;
        a.controls.knobs[0] = 21;
        a.controls.knobs[1] = 22;
        const std::string text = saveIni(a);
        ChordRouter b;
        if (loadIni(text, b)!=0 || saveIni(b)!=text) return 34;
        if (b.mode!=ChordPlayMode::Free || b.map.settings().tonic!=7 || b.controls.knobs[1]!=22 ||
            b.controls.pads[0]!=44 || !b.map.choice(4).custom || b.map.choice(4).type!=ChordType::Minor9 ||
            b.layout!=KeyLayout::Degrees || b.shape!=2) return 34;
        if (loadIni("bogus\nmode=what\n# note\n\nstrum=on\n", b)!=2 || !b.strum) return 34;
    }
    {   // PANIC: everything off plus All Sound Off / All Notes Off.
        ChordRouter p;
        p.mode = ChordPlayMode::Smart;
        result.clear();
        p.consume(pack(0x90,60,90),track);
        p.consume(pack(0x99,43,100),track);
        if (!refsZero(p.engine) || result.back()!=pack(0xB0,123,0)) return 35;
    }
    {   // Degree layout: in G, middle C plays the tonic chord with G in the bass.
        ChordRouter d;
        d.mode = ChordPlayMode::Smart;
        d.layout = KeyLayout::Degrees;
        (void)d.map.setTonic(7);
        result.clear();
        d.consume(pack(0x90,60,90),track);
        if (result.empty() || noteOf(result[0])!=55) return 36;
        d.consume(pack(0x80,60,0),track);
        if (!refsZero(d.engine)) return 36;
    }
    {   // 16x2 LCD text for the last key.
        ChordRouter c;
        c.mode = ChordPlayMode::Smart;
        c.consume(pack(0x90,64,90),track);
        char l1[17], l2[17];
        formatChordLcd(l1, l2, c.displayState());
        if (std::strcmp(l2, "C MAJ SMART  7th")!=0 || std::strncmp(l1, "E  Em7", 6)!=0) return 37;
    }
    {   // SysEx capture: split chunks, real-time bytes inside, junk and aborted messages.
        std::vector<uint8_t> dump = {0xF0,0x47,0x00,0x23,0x10,0x06,0x0A,0x18};
        const char* nm = "Generic ";
        for (int i = 0; i < 8; ++i) dump.push_back(static_cast<uint8_t>(nm[i]));
        for (int i = 0; i < 1538; ++i) dump.push_back(static_cast<uint8_t>(i & 0x7F));
        dump.push_back(0xF7);
        std::vector<uint8_t> stream = {0x05,0x90,0x3C};         // junk before F0
        stream.insert(stream.end(), {0xF0,0x47,0x01,0x90});     // aborted by a status byte
        stream.insert(stream.end(), dump.begin(), dump.begin() + 100);
        stream.push_back(0xF8);                                  // clock inside SysEx: skipped
        stream.insert(stream.end(), dump.begin() + 100, dump.end());
        SysexAssembler sx;
        std::vector<std::vector<uint8_t>> got;
        for (size_t i = 0; i < stream.size(); i += 4096 / 7) // odd chunk size splits the message
            sx.feed(stream.data() + i, std::min<size_t>(4096 / 7, stream.size() - i),
                    [&](const std::vector<uint8_t>& m) { got.push_back(m); });
        if (got.size() != 1 || got[0] != dump || sx.dropped != 1) return 38;
        const std::string d = describeSysex(got[0]);
        if (d.find("Akai MPK225") == std::string::npos || d.find("\"Generic \" (byte 7 = 24)") == std::string::npos) return 39;
        if (sysexFileName(2026,11,21,9,5,7,3,got[0]) != "mpk-sysex-20261121-090507-03-MPK225-Generic.syx") return 40;
        if (describeSysex({0xF0,0x7E,0x7F,0x06,0x02,0xF7}).find("not Akai") == std::string::npos) return 41;
    }
    std::printf("PASS: fixed/SMART/FREE MIDI, spice keys, pads, knobs, strum, latch, bass, reset, panic, settings file, SysEx capture\n");
    return 0;
}

#ifdef _WIN32
static DWORD mainThread = 0;
static BOOL WINAPI ctrlHandler(DWORD event) {
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT ||
        event == CTRL_CLOSE_EVENT) {
        PostThreadMessage(mainThread, WM_QUIT, 0, 0);
        return TRUE;
    }
    return FALSE;
}
static void listPorts() {
    std::puts("MIDI input devices:");
    for (UINT i=0;i<midiInGetNumDevs();++i) {
        MIDIINCAPSA c{};
        if (midiInGetDevCapsA(i,&c,sizeof(c)) == MMSYSERR_NOERROR)
            std::printf("  Input %u: %s\n",i,c.szPname);
    }
    std::puts("MIDI output devices:");
    for (UINT i=0;i<midiOutGetNumDevs();++i) {
        MIDIOUTCAPSA c{};
        if (midiOutGetDevCapsA(i,&c,sizeof(c)) == MMSYSERR_NOERROR)
            std::printf("  Output %u: %s\n",i,c.szPname);
    }
}

static bool numberArg(const char* arg, unsigned& result) {
    char* end=nullptr;
    const unsigned long value=std::strtoul(arg,&end,10);
    if (!*arg || !end || *end || value>65535) return false;
    result=static_cast<unsigned>(value);
    return true;
}
static uint64_t nowMs() {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return static_cast<uint64_t>(c.QuadPart / (f.QuadPart / 1000));
}
static std::string iniBesideExe() {
    char path[MAX_PATH] = "";
    const DWORD n = GetModuleFileNameA(nullptr, path, MAX_PATH);
    std::string p(path, n);
    const size_t slash = p.find_last_of("\\/");
    return (slash == std::string::npos ? std::string() : p.substr(0, slash + 1)) + "mpk225-chords.ini";
}

// Read-only keybed/pad/encoder observation with the STOCK MPK225 firmware.
// This function does not open any MIDI output or transmit a single byte.
static int monitorOnly(unsigned index) {
    if (index >= midiInGetNumDevs()) {
        std::puts("Invalid MIDI input number; use --list."); return 2;
    }
    MIDIINCAPSA info{};
    if (midiInGetDevCapsA(index,&info,sizeof(info)) != MMSYSERR_NOERROR) return 2;
    HMIDIIN input=nullptr;
    mainThread=GetCurrentThreadId();
    MSG msg{};
    PeekMessage(&msg,nullptr,WM_USER,WM_USER,PM_NOREMOVE);
    const MMRESULT opened=midiInOpen(&input,index,mainThread,0,CALLBACK_THREAD);
    if (opened!=MMSYSERR_NOERROR) {
        std::printf("Cannot open input %u (error=%u)\n",index,opened);
        return 2;
    }
    if (midiInStart(input)!=MMSYSERR_NOERROR) {
        midiInClose(input); std::puts("Cannot start input monitoring"); return 2;
    }
    SetConsoleCtrlHandler(ctrlHandler,TRUE);
    std::printf("READ-ONLY MONITOR: %s. Press keys/pads/controls; Ctrl+C stops.\n",
                info.szPname);
    std::puts("No MIDI output is opened. No SysEx, update commands or firmware changes.");
    const ULONGLONG began=GetTickCount64();
    unsigned seen=0,presses=0,releases=0,errors=0;
    while (GetMessage(&msg,nullptr,0,0)>0) {
        if (msg.message==MM_MIM_ERROR || msg.message==MM_MIM_LONGERROR) {
            ++errors;
            std::puts("MIDI input driver reported malformed data");
            continue;
        }
        if (msg.message!=MM_MIM_DATA) continue;
        const uint32_t d=static_cast<uint32_t>(msg.lParam);
        const unsigned st=d&0xFFu;
        const unsigned a=(d>>8)&0x7Fu;
        const unsigned b=(d>>16)&0x7Fu;
        if(st<0x80u || st>=0xF0u) continue; // MIDI channel voice only
        const unsigned ch=(st&0xFu)+1u;
        const unsigned type=st&0xF0u;
        const bool noteOff=(type==0x80u || (type==0x90u && b==0));
        const char* kind = noteOff ? "NOTE OFF" :
                           type==0x90u ? "NOTE ON" :
                           type==0xA0u ? "POLY PRESSURE" :
                           type==0xB0u ? "CC" :
                           type==0xC0u ? "PROGRAM" :
                           type==0xD0u ? "CHANNEL PRESSURE" :
                           type==0xE0u ? "PITCH BEND" : "OTHER";
        if (type==0x90u && !noteOff) ++presses;
        if (noteOff) ++releases;
        ++seen;
        std::printf("%7llu ms   ch=%2u   %-16s  data1=%3u data2=%3u\n",
                    static_cast<unsigned long long>(GetTickCount64()-began),
                    ch,kind,a,b);
        std::fflush(stdout);
    }
    midiInStop(input);
    midiInReset(input);
    midiInClose(input);
    SetConsoleCtrlHandler(ctrlHandler,FALSE);
    std::printf("MONITOR STOPPED: messages=%u note-ons=%u note-offs=%u errors=%u\n",
                seen,presses,releases,errors);
    return errors ? 1 : 0;
}

// Listen-only SysEx capture. Opens ONE MIDI input and no output, so nothing
// can be sent to the keyboard. Each received F0..F7 message goes to its own
// timestamped .syx file in outDir. Start a dump on the keyboard itself
// (Global > SysEx > Send program); never use any "send to keyboard" tool.
static int captureSysex(unsigned index, const std::string& outDir) {
    if (index >= midiInGetNumDevs()) { std::puts("Invalid MIDI input number; use --list."); return 2; }
    MIDIINCAPSA info{};
    if (midiInGetDevCapsA(index,&info,sizeof(info)) != MMSYSERR_NOERROR) return 2;
    if (!CreateDirectoryA(outDir.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        std::printf("Cannot create folder %s\n", outDir.c_str()); return 2;
    }
    HMIDIIN input=nullptr;
    mainThread=GetCurrentThreadId();
    MSG msg{};
    PeekMessage(&msg,nullptr,WM_USER,WM_USER,PM_NOREMOVE);
    const MMRESULT opened=midiInOpen(&input,index,mainThread,0,CALLBACK_THREAD);
    if (opened!=MMSYSERR_NOERROR) { std::printf("Cannot open input %u (error=%u)\n",index,opened); return 2; }
    constexpr unsigned kBufs = 8, kBufSize = 4096;
    static char storage[kBufs][kBufSize];
    MIDIHDR hdr[kBufs]{};
    unsigned prepared = 0;
    for (; prepared < kBufs; ++prepared) {
        hdr[prepared].lpData = storage[prepared];
        hdr[prepared].dwBufferLength = kBufSize;
        if (midiInPrepareHeader(input,&hdr[prepared],sizeof(MIDIHDR)) != MMSYSERR_NOERROR) break;
        if (midiInAddBuffer(input,&hdr[prepared],sizeof(MIDIHDR)) != MMSYSERR_NOERROR) { ++prepared; break; }
    }
    bool ok = prepared == kBufs && midiInStart(input) == MMSYSERR_NOERROR;
    if (!ok) std::puts("Cannot start SysEx input buffers");
    SysexAssembler sx;
    unsigned saved = 0, shortMsgs = 0, errors = 0;
    bool stopping = false;
    auto save = [&](const std::vector<uint8_t>& m) {
        SYSTEMTIME t{}; GetLocalTime(&t);
        const std::string path = outDir + "\\" + sysexFileName(t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,saved+1u,m);
        const bool w = writeFile(path, std::string(m.begin(), m.end()));
        std::printf("SYSEX %zu bytes  %s\n  %s %s\n", m.size(), describeSysex(m).c_str(), w ? "saved" : "COULD NOT SAVE", path.c_str());
        std::fflush(stdout);
        if (w) ++saved; else ++errors;
    };
    if (ok) {
        SetConsoleCtrlHandler(ctrlHandler,TRUE);
        std::printf("LISTEN-ONLY SYSEX CAPTURE: %s -> %s\n", info.szPname, outDir.c_str());
        std::puts("No MIDI output is opened; nothing is sent to the keyboard.");
        std::puts("On the keyboard: Global > SysEx > Send program > choose the preset > press Enter.");
        std::puts("Waiting... Ctrl+C stops.");
        std::fflush(stdout);
        while (GetMessage(&msg,nullptr,0,0)>0) {
            if (msg.message==MM_MIM_DATA) { ++shortMsgs; continue; }
            if (msg.message==MM_MIM_ERROR || msg.message==MM_MIM_LONGERROR) { ++errors; std::puts("Driver reported malformed data"); }
            if (msg.message!=MM_MIM_LONGDATA && msg.message!=MM_MIM_LONGERROR) continue;
            MIDIHDR* h = reinterpret_cast<MIDIHDR*>(msg.lParam);
            if (msg.message==MM_MIM_LONGDATA && h->dwBytesRecorded)
                sx.feed(reinterpret_cast<const uint8_t*>(h->lpData), h->dwBytesRecorded, save);
            h->dwBytesRecorded = 0;
            if (!stopping) (void)midiInAddBuffer(input,h,sizeof(MIDIHDR));
        }
        stopping = true;
        SetConsoleCtrlHandler(ctrlHandler,FALSE);
    }
    midiInStop(input);
    midiInReset(input);   // returns every queued buffer
    for (unsigned i = 0; i < prepared; ++i) midiInUnprepareHeader(input,&hdr[i],sizeof(MIDIHDR));
    midiInClose(input);
    if (sx.inMsg) std::printf("An unfinished SysEx message (%zu bytes) was discarded.\n", sx.cur.size());
    std::printf("CAPTURE STOPPED: saved=%u  dropped=%u  other MIDI messages ignored=%u  errors=%u\n",
                saved, sx.dropped, shortMsgs, errors);
    return ok && !errors ? 0 : 1;
}

// Wait for one pad hit (note-on) or knob move (CC). 1 = captured,
// 0 = skipped with Enter, -1 = Ctrl+C.
static int captureControl(bool wantNote, uint8_t& channel, uint8_t& number) {
    for (;;) {
        MSG msg{};
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) return -1;
            if (msg.message != MM_MIM_DATA) continue;
            const uint32_t d = static_cast<uint32_t>(msg.lParam);
            const unsigned st = d & 0xFFu, type = st & 0xF0u;
            if (st < 0x80u || st >= 0xF0u) continue;
            const bool hit = wantNote ? (type == 0x90u && ((d >> 16) & 0x7Fu) != 0) : type == 0xB0u;
            if (!hit) continue;
            channel = static_cast<uint8_t>(st & 0x0Fu);
            number = static_cast<uint8_t>((d >> 8) & 0x7Fu);
            return 1;
        }
        if (_kbhit()) {
            const int c = _getch();
            if (c == '\r' || c == '\n') return 0;
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
    }
}
static void drainInput(DWORD ms) {
    const ULONGLONG until = GetTickCount64() + ms;
    MSG msg{};
    while (GetTickCount64() < until) {
        while (PeekMessage(&msg, nullptr, MM_MIM_OPEN, MM_MIM_MOREDATA, PM_REMOVE)) {}
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 10, QS_ALLINPUT);
    }
}

// Interactive: press each pad, turn each knob. Read-only MIDI input.
static int learnControls(HMIDIIN input, ChordRouter& r) {
    std::puts("LEARN: press each pad / turn each knob when asked. Press Enter to skip one (keeps its current setting).");
    Controls c = r.controls;
    bool padChannelSet = false;
    for (unsigned p = 0; p < PadCount; ++p) {
        for (;;) {
            std::printf("  Pad %u (%s): ", p + 1, kPadNames[p]);
            std::fflush(stdout);
            uint8_t ch = 0, num = 0;
            const int got = captureControl(true, ch, num);
            if (got < 0) return 1;
            if (got == 0) { std::printf("skipped (note %u)\n", static_cast<unsigned>(c.pads[p])); break; }
            bool used = false;
            for (unsigned q = 0; q < p; ++q) used = used || c.pads[q] == num;
            if (padChannelSet && ch != c.padChannel) {
                std::printf("channel %u, but the other pads are on channel %u; use the same pad bank\n",
                            ch + 1u, c.padChannel + 1u);
                continue;
            }
            if (used) { std::printf("note %u is already used by another pad; try again\n", num); continue; }
            c.padChannel = ch;
            padChannelSet = true;
            c.pads[p] = num;
            std::printf("note %u on channel %u\n", static_cast<unsigned>(num), ch + 1u);
            drainInput(150);
            break;
        }
    }
    bool knobChannelSet = false;
    for (unsigned k = 0; k < 4; ++k) {
        for (;;) {
            std::printf("  Knob %s: ", kKnobNames[k]);
            std::fflush(stdout);
            uint8_t ch = 0, num = 0;
            const int got = captureControl(false, ch, num);
            if (got < 0) return 1;
            if (got == 0) { std::puts("skipped"); break; }
            bool used = false;
            for (unsigned q = 0; q < k; ++q) used = used || c.knobs[q] == static_cast<int>(num);
            if (used || (knobChannelSet && ch != c.knobChannel)) {
                drainInput(300);
                continue;   // still the previous knob's messages
            }
            c.knobChannel = ch;
            knobChannelSet = true;
            c.knobs[k] = num;
            std::printf("CC %u on channel %u\n", static_cast<unsigned>(num), ch + 1u);
            drainInput(600);
            break;
        }
    }
    r.controls = c;
    (void)input;
    return 0;
}

static void printHelp() {
    std::puts("MPK225 Live Chords - safe host-side MIDI test (NOT firmware; nothing is flashed).");
    std::puts("Usage: MPK225-Live-Chords.exe --list");
    std::puts("       MPK225-Live-Chords.exe --monitor --input N        (read-only MIDI traffic)");
    std::puts("       MPK225-Live-Chords.exe --capture-sysex --input N [--out DIR]  (listen-only preset dump)");
    std::puts("       MPK225-Live-Chords.exe --input N --output M      (SMART mode, the default)");
    std::puts("       MPK225-Live-Chords.exe --input N --output M --free [--family minor]");
    std::puts("       MPK225-Live-Chords.exe --input N --output M --chord maj7   (one fixed chord type)");
    std::puts("       MPK225-Live-Chords.exe --input N --learn          (teach it your pads and knobs)");
    std::puts("       MPK225-Live-Chords.exe --candidates E [--tonic C --scale major]  (list SMART chords)");
    std::puts("       MPK225-Live-Chords.exe --suggest G --tonic C --scale major [--filter strict]");
    std::puts("Settings: --tonic C  --scale major|minor|dorian|phrygian|lydian|mixolydian|locrian|");
    std::puts("            harmonic-minor|melodic-minor|major-pentatonic|minor-pentatonic|chromatic");
    std::puts("          --colour triads|7ths|9ths|lush   --voicing close|open|wide|smooth");
    std::puts("          --range in-key|spice|anything    --filter strict|borrowed|any (same as range)");
    std::puts("          --family major|minor|dominant|altered|sus|dim|sixths|quartal   --snap");
    std::puts("          --layout chromatic|degrees       --channel 1 (keys)");
    std::puts("Controls: --pad-channel 10  --pad-notes 36,37,38,39,40,41,42,43  --no-pads");
    std::puts("          --knob-channel 1  --knob-cc 21,22,23,24  (knobs are off until set or learned)");
    std::puts("Pads: 1 SMART  2 FREE  3 KEY (hold + key = tonic)  4 RESET (tap = last key, hold 1 s = all)");
    std::puts("      5 BASS  6 LATCH  7 STRUM  8 PANIC.  Knobs: K1 chord  K2 colour/family  K3 voicing  K4 scale");
    std::puts("Settings are saved to mpk225-chords.ini beside the exe (--ini PATH, --no-ini).");
    std::puts("SMART chords are rule-based (scale fit plus a curated table), not context-aware.");
    std::puts("Output must be a separate virtual MIDI or synth port; MPK225 outputs are refused.");
    std::puts("Press Ctrl+C to stop and release generated notes. No SysEx, no flashing.");
}

int main(int argc, char** argv) {
    // Explorer double-click: show the ports and keep the window visible. No
    // MIDI output port is opened, no SysEx is sent, the keyboard is untouched.
    if (argc == 1) {
        std::puts("MPK225 Live Chords - safe MIDI test (NOT firmware)");
        listPorts();
        std::puts("\nFor a read-only test, launch from Command Prompt:");
        std::puts("  MPK225-Live-Chords.exe --monitor --input N");
        std::puts("Use --help for chord modes. No firmware is modified.");
        std::puts("\nPress Enter to close this window...");
        (void)std::getchar();
        return 0;
    }
    std::string iniPath = iniBesideExe();
    bool useIni = true;
    for (int a = 1; a < argc; ++a) {
        const std::string opt(argv[a]);
        if (opt == "--selftest") return selfTest();
        if (opt == "--help") { printHelp(); return 0; }
        if (opt == "--no-ini") useIni = false;
        if (opt == "--ini" && a + 1 < argc) iniPath = argv[a + 1];
    }
    ChordRouter router;
    router.mode = ChordPlayMode::Smart;
    if (useIni) {
        std::string text;
        if (readFile(iniPath, text)) {
            const unsigned bad = loadIni(text, router);
            std::printf("Loaded settings from %s", iniPath.c_str());
            if (bad) std::printf(" (%u lines not understood and skipped)", bad);
            std::printf("\n");
        }
    }
    unsigned in=0, out=0, channel=router.inputChannel + 1u;
    HarmonyContext harmony{};   // --suggest uses command-line values only
    bool inputChosen=false, outputChosen=false, listed=false, monitor=false, learn=false, capture=false;
    std::string outDir;
    bool sawChord=false;
    int sawMode=-1;
    std::string suggestRoot, candidatesKey;
    for (int a=1;a<argc;++a) {
        const std::string opt(argv[a]);
        if (opt=="--list") { listed=true; continue; }
        if (opt=="--monitor") { monitor=true; continue; }
        if (opt=="--capture-sysex") { capture=true; continue; }
        if (opt=="--smart") { sawMode=1; continue; }
        if (opt=="--free") { sawMode=2; continue; }
        if (opt=="--learn") { learn=true; continue; }
        if (opt=="--no-ini") continue;
        if (opt=="--no-pads") { router.padsEnabled=false; continue; }
        if (opt=="--snap") { router.snap=true; continue; }
        static const char* const valueFlags[] = {
            "--ini","--input","--output","--channel","--chord","--tonic","--scale","--filter",
            "--range","--colour","--color","--voicing","--layout","--family","--suggest",
            "--candidates","--pad-channel","--knob-channel","--pad-notes","--knob-cc","--out"};
        bool takesValue = false;
        for (const char* f : valueFlags) takesValue = takesValue || opt == f;
        if (!takesValue) { std::fprintf(stderr,"Unknown option: %s (see --help)\n",opt.c_str()); return 2; }
        if (a+1>=argc) { std::fprintf(stderr,"Missing value for %s\n",argv[a]); return 2; }
        const char* value=argv[++a];
        unsigned n=0;
        if (opt=="--ini") {}
        else if (opt=="--out") outDir=value;
        else if (opt=="--input") { if (!numberArg(value,in)) return 2; inputChosen=true; }
        else if (opt=="--output") { if(!numberArg(value,out))return 2; outputChosen=true; }
        else if (opt=="--channel") { if(!numberArg(value,channel)||channel<1||channel>16)return 2; }
        else if (opt=="--chord") { router.engine.setChordType(parseChord(value)); sawChord=true; }
        else if (opt=="--tonic") { harmony.tonic=parseTonic(value); (void)router.map.setTonic(harmony.tonic); }
        else if (opt=="--scale") { harmony.scale=parseScale(value); (void)router.map.setScale(harmony.scale); }
        else if (opt=="--filter") {
            harmony.filter=parseFilter(value);
            (void)router.map.setRange(static_cast<ChordRange>(static_cast<unsigned>(harmony.filter)));
        }
        else if (opt=="--range") (void)router.map.setRange(cliParse<ChordRange>(tryParseRange,value,"range","in-key, spice, anything"));
        else if (opt=="--colour" || opt=="--color") (void)router.map.setColour(cliParse<ChordColour>(tryParseColour,value,"colour","triads, 7ths, 9ths, lush"));
        else if (opt=="--voicing") router.style=cliParse<VoicingStyle>(tryParseVoicing,value,"voicing","close, open, wide, smooth");
        else if (opt=="--layout") router.layout=cliParse<KeyLayout>(tryParseLayout,value,"layout","chromatic, degrees");
        else if (opt=="--family") { router.family=cliParse<ChordFamily>(tryParseFamily,value,"family","major, minor, dominant, altered, sus, dim, sixths, quartal"); router.shape=0; }
        else if (opt=="--suggest") suggestRoot=value;
        else if (opt=="--candidates") candidatesKey=value;
        else if (opt=="--pad-channel" || opt=="--knob-channel") {
            if (!numberArg(value,n) || n<1 || n>16) { std::fprintf(stderr,"%s needs 1-16\n",opt.c_str()); return 2; }
            (opt=="--pad-channel" ? router.controls.padChannel : router.controls.knobChannel)=static_cast<uint8_t>(n-1);
        }
        else if (opt=="--pad-notes") {
            if (!applySetting(router,"pads",value)) { std::fprintf(stderr,"--pad-notes needs 8 note numbers 0-127, e.g. 36,37,38,39,40,41,42,43\n"); return 2; }
        }
        else if (opt=="--knob-cc") {
            if (!applySetting(router,"knobs",value)) { std::fprintf(stderr,"--knob-cc needs 4 values (0-127 or off), e.g. 21,22,23,24\n"); return 2; }
        }
        else { std::fprintf(stderr,"Unknown option: %s\n",opt.c_str()); return 2; }
    }
    if (sawMode>=0) router.mode=static_cast<ChordPlayMode>(sawMode);
    else if (sawChord) router.mode=ChordPlayMode::Fixed;
    router.inputChannel=static_cast<uint8_t>(channel-1);
    if (!suggestRoot.empty()) {
        showSuggestions(harmony,suggestRoot.c_str());
        return 0;
    }
    if (!candidatesKey.empty()) return showCandidates(router,candidatesKey.c_str());
    if (listed) { listPorts(); return 0; }
    if (capture) {
        if (!inputChosen) { std::puts("Specify --input N; use --list (MIDIIN4 (MPK225) carries SysEx)."); return 2; }
        if (outDir.empty()) { outDir = iniBesideExe(); outDir = outDir.substr(0, outDir.find_last_of("\\/") + 1) + "device-backup"; }
        return captureSysex(in, outDir);
    }
    if (monitor) {
        if (!inputChosen) { std::puts("Specify --input N; use --list to find MPK225."); return 2; }
        return monitorOnly(in);
    }
    if (!inputChosen || (!outputChosen && !learn)) { std::puts("Choose ports with --list and --input N --output M"); return 2; }
    if (in>=midiInGetNumDevs() || (!learn && out>=midiOutGetNumDevs())) {
        std::puts("Invalid port number. Run --list."); return 2;
    }
    MIDIINCAPSA cin{}; MIDIOUTCAPSA cout{};
    if (midiInGetDevCapsA(in,&cin,sizeof(cin)) != MMSYSERR_NOERROR) return 2;
    if (!learn) {
        if (midiOutGetDevCapsA(out,&cout,sizeof(cout)) != MMSYSERR_NOERROR) return 2;
        if (lower(cout.szPname).find("mpk225") != std::string::npos) {
            std::puts("REFUSED: output port belongs to MPK225. Select a virtual MIDI or synth destination.");
            return 2;
        }
    }
    if (lower(cin.szPname).find("mpk225") == std::string::npos)
        std::printf("Warning: input '%s' does not mention MPK225.\n",cin.szPname);
    mainThread=GetCurrentThreadId();
    MSG msg{}; PeekMessage(&msg,nullptr,WM_USER,WM_USER,PM_NOREMOVE);
    HMIDIIN min=nullptr;
    MMRESULT result=midiInOpen(&min,in,mainThread,0,CALLBACK_THREAD);
    if (result!=MMSYSERR_NOERROR) { std::printf("Cannot open MPK225 input (%u)\n",result); return 2; }
    if (midiInStart(min)!=MMSYSERR_NOERROR) {
        midiInClose(min); std::puts("Could not start MIDI input"); return 2;
    }
    SetConsoleCtrlHandler(ctrlHandler,TRUE);
    if (learn) {
        const int r = learnControls(min, router);
        midiInStop(min); midiInReset(min); midiInClose(min);
        SetConsoleCtrlHandler(ctrlHandler,FALSE);
        if (r) { std::puts("Learn cancelled; nothing saved."); return 1; }
        if (!useIni) { std::puts("Learned (not saved: --no-ini)."); return 0; }
        if (!writeFile(iniPath, saveIni(router))) { std::printf("Could not write %s\n", iniPath.c_str()); return 1; }
        std::printf("Saved pads and knobs to %s\n", iniPath.c_str());
        return 0;
    }
    HMIDIOUT mout=nullptr;
    result=midiOutOpen(&mout,out,0,0,CALLBACK_NULL);
    if (result!=MMSYSERR_NOERROR) {
        std::printf("Cannot open output (%u)\n",result);
        midiInStop(min); midiInClose(min); return 2;
    }
    std::printf("ACTIVE: %s -> %s; mode=%s; key channel=%u.\n",
                cin.szPname,cout.szPname,kPlayModeNames[static_cast<unsigned>(router.mode)],channel);
    if (router.padsEnabled && router.controls.padChannel==router.inputChannel)
        std::puts("Warning: pads and keys share a channel; pad notes act as pads, not keys.");
    if (router.controls.knobs[0]<0)
        std::puts("Knobs are off until learned: run once with --learn, or pass --knob-cc.");
    std::puts("SMART chords are rule-based (scale fit plus a curated table), not context-aware.");
    std::puts("Read MIDI from keyboard; send channel voice to selected output. Press Ctrl+C to stop.");
    auto send=[&](uint32_t data) {
        MMRESULT e=midiOutShortMsg(mout,data);
        if (e!=MMSYSERR_NOERROR) std::printf("MIDI OUT error: %u\n",e);
    };
    HANDLE con = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD conMode = 0;
    const bool console = GetConsoleMode(con, &conMode) != 0;
    std::string lastStatus;
    timeBeginPeriod(1);
    bool running = true;
    while (running) {
        MsgWaitForMultipleObjects(0, nullptr, FALSE, router.needsTick() ? 1 : INFINITE, QS_ALLINPUT);
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { running = false; break; }
            if (msg.message == MM_MIM_DATA) router.consume(static_cast<uint32_t>(msg.lParam), nowMs(), send);
        }
        router.tick(nowMs(), send);
        if (!router.dirty) continue;
        router.dirty = false;
        unsigned width = 120;
        CONSOLE_SCREEN_BUFFER_INFO info{};
        if (console && GetConsoleScreenBufferInfo(con, &info))
            width = static_cast<unsigned>(info.srWindow.Right - info.srWindow.Left + 1);
        if (width < 20) width = 20;
        for (const std::string& line : router.log) {
            if (console) std::printf("\r%*s\r", static_cast<int>(width - 1), "");
            std::printf("%s\n", line.c_str());
        }
        router.log.clear();
        char status[256];
        formatChordStatusLine(status, sizeof(status), router.displayState());
        std::string s(status);
        if (s.size() > width - 1) s.resize(width - 1);
        if (console) std::printf("\r%-*s", static_cast<int>(width - 1), s.c_str());
        else if (s != lastStatus) std::printf("%s\n", s.c_str());
        lastStatus = s;
        std::fflush(stdout);
    }
    timeEndPeriod(1);
    midiInStop(min); midiInReset(min); midiInClose(min);
    router.stop(send);
    midiOutClose(mout);
    SetConsoleCtrlHandler(ctrlHandler,FALSE);
    std::printf("\nStopped; sent %u MIDI messages, all generated notes released.\n",router.emitted);
    if (useIni) {
        if (writeFile(iniPath, saveIni(router))) std::printf("Saved settings to %s\n", iniPath.c_str());
        else std::printf("Could not save settings to %s\n", iniPath.c_str());
    }
    return 0;
}
#else
int main(int argc, char** argv) {
    if (argc==2 && std::string(argv[1])=="--selftest") return selfTest();
    std::puts("Windows WinMM app. Run this source's --selftest on non-Windows.");
    return 2;
}
#endif
