// ChordPins.h - chords pinned to keys.
//
// A pin ties one chord (its exact notes) to one key, by the key's MIDI note number. While a key is
// pinned it always sends exactly those notes, in SMART and FREE alike, whatever the voicing, colour,
// key, scale, CHORD SELECT position or the key played before. Each key keeps one level of undo: the
// pin it had before the last change (or "no pin").
//
// Settings file lines (pins are saved there, never in presets):
//   pin=<key>:<n1>,<n2>,...   key and notes are MIDI note numbers 0-127, one to five notes
//   pinname=<key>:<name>      the chord name the window shows for that pin (optional)
// A line that does not parse is ignored (and counted as not understood).
// A played chord holds at most five notes (VoicedChord), so a pin keeps at most five (Q228 A): a line
// (or a set() call) with six or more notes keeps its lowest five.
//
// Later stages (numbered slots) reuse PinnedChord as their chord record.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>

struct PinnedChord {
    bool set = false;
    uint8_t notes[6]{};
    uint8_t count = 0;
    std::string name;  // may be empty (an old or hand-written pin= line without pinname=)
};

struct ChordPins {
    static constexpr uint8_t kMaxNotes = 5;  // the most notes a played chord holds (VoicedChord::notes)

    PinnedChord pin[128];
    PinnedChord before[128];  // the undo level: what pin[k] was before its last change
    bool canUndo[128]{};

    const PinnedChord* find(uint8_t key) const { return key < 128 && pin[key].set ? &pin[key] : nullptr; }
    bool pinned(uint8_t key) const { return find(key) != nullptr; }
    bool holds(uint8_t key, const uint8_t* notes, uint8_t count) const {
        const PinnedChord* p = find(key);
        if (!p || p->count != count) return false;
        for (uint8_t i = 0; i < count; ++i)
            if (p->notes[i] != notes[i]) return false;
        return true;
    }
    unsigned countPinned() const {
        unsigned n = 0;
        for (const PinnedChord& p : pin) n += p.set ? 1u : 0u;
        return n;
    }

    // Pins notes to key; the key's previous pin (or none) becomes its undo level. Up to five notes are
    // kept as given; six keeps the lowest five, each once.
    bool set(uint8_t key, const uint8_t* notes, uint8_t count, const std::string& name) {
        if (key >= 128 || count == 0 || count > 6) return false;
        for (uint8_t i = 0; i < count; ++i)
            if (notes[i] > 127) return false;
        uint8_t kept[6]{};
        for (uint8_t i = 0; i < count; ++i) kept[i] = notes[i];
        if (count > kMaxNotes) {
            std::sort(kept, kept + count);
            count = static_cast<uint8_t>(std::unique(kept, kept + count) - kept);
            if (count > kMaxNotes) count = kMaxNotes;
        }
        before[key] = pin[key];
        canUndo[key] = true;
        PinnedChord& p = pin[key];
        p.set = true;
        p.count = count;
        for (uint8_t i = 0; i < 6; ++i) p.notes[i] = i < count ? kept[i] : 0;
        p.name = name.substr(0, 24);
        return true;
    }
    // Removes the key's pin; the pin becomes its undo level.
    bool unpin(uint8_t key) {
        if (!pinned(key)) return false;
        before[key] = pin[key];
        canUndo[key] = true;
        pin[key] = PinnedChord{};
        return true;
    }
    // Puts back what the key had before its last pin or unpin. One level only: a second undo does
    // nothing until the key is pinned or unpinned again.
    bool undo(uint8_t key) {
        if (key >= 128 || !canUndo[key]) return false;
        pin[key] = before[key];
        before[key] = PinnedChord{};
        canUndo[key] = false;
        return true;
    }
    void clearAll() {
        for (int k = 0; k < 128; ++k) {
            pin[k] = PinnedChord{};
            before[k] = PinnedChord{};
            canUndo[k] = false;
        }
    }

    // Settings file text: one pin= line (and a pinname= line when there is a name) per pinned key.
    std::string saveLines() const {
        std::string o;
        for (int k = 0; k < 128; ++k) {
            const PinnedChord& p = pin[k];
            if (!p.set) continue;
            o += "pin=" + std::to_string(k) + ":";
            for (uint8_t i = 0; i < p.count; ++i) o += (i ? "," : "") + std::to_string(p.notes[i]);
            o += "\n";
            if (!p.name.empty()) o += "pinname=" + std::to_string(k) + ":" + p.name + "\n";
        }
        return o;
    }

    // A whole number 0-127 with nothing else in it.
    static bool parseNote(const std::string& s, uint8_t& out) {
        if (s.empty() || s.size() > 3) return false;
        unsigned v = 0;
        for (char c : s) {
            if (c < '0' || c > '9') return false;
            v = v * 10u + static_cast<unsigned>(c - '0');
        }
        if (v > 127) return false;
        out = static_cast<uint8_t>(v);
        return true;
    }
    // The value of a pin= line. A loaded pin has no undo level.
    bool parsePin(const std::string& value) {
        const size_t colon = value.find(':');
        uint8_t key = 0;
        if (colon == std::string::npos || !parseNote(value.substr(0, colon), key)) return false;
        bool listed[128]{};
        size_t start = colon + 1;
        for (;;) {
            const size_t comma = value.find(',', start);
            const std::string part = value.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
            uint8_t n = 0;
            if (!parseNote(part, n)) return false;
            listed[n] = true;
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
        // A hand-edited line may list notes in any order or twice: sounded low to high, each once.
        // A line with more than five notes keeps the lowest five (Q228 A).
        uint8_t notes[kMaxNotes]{}, count = 0;
        for (unsigned n = 0; n < 128 && count < kMaxNotes; ++n)
            if (listed[n]) notes[count++] = static_cast<uint8_t>(n);
        const std::string name = pin[key].name;  // a pinname= line may come first
        if (!set(key, notes, count, name)) return false;
        before[key] = PinnedChord{};
        canUndo[key] = false;
        return true;
    }
    // The value of a pinname= line; the pin= line for that key may come before or after it.
    bool parseName(const std::string& value) {
        const size_t colon = value.find(':');
        uint8_t key = 0;
        if (colon == std::string::npos || !parseNote(value.substr(0, colon), key)) return false;
        const std::string name = value.substr(colon + 1);
        if (name.empty() || name.size() > 24) return false;
        pin[key].name = name;
        return true;
    }
    // Drops names that came without a pin= line (called after the whole file is read).
    void finishLoad() {
        for (PinnedChord& p : pin)
            if (!p.set) p.name.clear();
    }
};
