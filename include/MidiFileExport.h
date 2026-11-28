// MidiFileExport.h - the memory list as a standard MIDI file and as a chord sheet (chord memory Stage 4).
//
// midiFileBytes() gives the bytes of a .mid file: one item per step, every step the same length, in
// list order. All notes of an item start together at the start of its step, in the order they were
// played, with the velocities they were played with, and stop after the gate (the whole step unless a
// shorter gate is chosen). A chord step also gets a marker with its label, so the chord names show in
// any program that reads markers. Format 0 puts everything in one track; format 1 puts tempo, metre
// and markers in track 0 and the notes in track 1. 4/4, no key signature (a list may change key).
// No running status, so every event is written in full.
//
// chordSheet() gives a plain text sheet: a title, the tempo and step length, the progression as one
// line of labels (8 to a line), then one numbered line per step with its label and its notes.
//
// Neither touches files: the window saves the bytes or the text, or hands them to a drag-out.
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "ChordFit.h"
#include "ChordMemory.h"

struct MidiExportOptions {
    uint16_t ppq = 480;         // ticks per quarter note, 24-960
    unsigned bpm = 120;         // 20-300
    unsigned stepTicks = 1920;  // one step; 1920 = one 4/4 bar at 480; 1 to 16 quarter notes' worth
    unsigned gateTicks = 0;     // how long notes sound in a step; 0 = the whole step
    uint8_t channel = 0;        // 0-15 (channel 1-16)
    int format = 0;             // 0 or 1
    std::string trackName = "Chord memory";  // printable text, at most 64 characters
    bool markers = true;        // a marker with the label on every chord step
    unsigned middleC = 4;       // note names in the sheet and in markers: 60 is "C4" (or "C3" with 3)
};

namespace midi_export_detail {

inline void vlq(std::vector<uint8_t>& o, uint32_t v) {
    uint8_t buf[5];
    int n = 0;
    buf[n++] = static_cast<uint8_t>(v & 0x7F);
    while (v >>= 7) buf[n++] = static_cast<uint8_t>(0x80 | (v & 0x7F));
    while (n) o.push_back(buf[--n]);
}

inline void meta(std::vector<uint8_t>& o, uint32_t delta, uint8_t type, const std::string& data) {
    vlq(o, delta);
    o.push_back(0xFF);
    o.push_back(type);
    vlq(o, static_cast<uint32_t>(data.size()));
    o.insert(o.end(), data.begin(), data.end());
}

inline void be32(std::vector<uint8_t>& o, uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) o.push_back(static_cast<uint8_t>(v >> s));
}

inline void chunk(std::vector<uint8_t>& o, const std::vector<uint8_t>& track) {
    o.insert(o.end(), {'M', 'T', 'r', 'k'});
    be32(o, static_cast<uint32_t>(track.size()));
    o.insert(o.end(), track.begin(), track.end());
}

inline bool printable(const std::string& s, size_t max) {
    if (s.size() > max) return false;
    for (char c : s)
        if (c < 0x20 || c > 0x7E) return false;
    return true;
}

inline std::string tempoData(unsigned bpm) {
    const uint32_t us = (60000000u + bpm / 2u) / bpm;
    return std::string{static_cast<char>(us >> 16), static_cast<char>((us >> 8) & 0xFF), static_cast<char>(us & 0xFF)};
}

inline std::string timeSignatureData() { return std::string{4, 2, 24, 8}; }  // 4/4, 24 clocks, 8 32nds

inline std::string markerText(const MemoryItem& m, unsigned middleC) {
    std::string t = itemLabel(m, middleC);
    for (char& c : t)
        if (c < 0x20 || c > 0x7E) c = '?';
    return t;
}

}  // namespace midi_export_detail

inline bool midiExportOptionsOk(const MidiExportOptions& o) {
    return o.ppq >= 24 && o.ppq <= 960 && o.bpm >= 20 && o.bpm <= 300 && o.stepTicks >= 1 &&
           o.stepTicks <= 16u * o.ppq && o.gateTicks <= o.stepTicks && o.channel < 16 &&
           (o.format == 0 || o.format == 1) && midi_export_detail::printable(o.trackName, 64) &&
           (o.middleC == 3 || o.middleC == 4 || o.middleC == 5);
}

// The .mid bytes, or an empty vector when the options or an item are not valid. An empty list gives
// a valid file with no notes.
inline std::vector<uint8_t> midiFileBytes(const std::vector<MemoryItem>& items, const MidiExportOptions& opt) {
    using namespace midi_export_detail;
    std::vector<uint8_t> file;
    if (!midiExportOptionsOk(opt)) return file;
    for (const MemoryItem& m : items)
        if (!m.valid()) return file;
    const unsigned gate = opt.gateTicks ? opt.gateTicks : opt.stepTicks;
    const bool one = opt.format == 0;

    std::vector<uint8_t> conductor, notes;
    std::vector<uint8_t>& head = one ? notes : conductor;
    meta(head, 0, 0x03, opt.trackName);
    meta(head, 0, 0x51, tempoData(opt.bpm));
    meta(head, 0, 0x58, timeSignatureData());
    if (!one) meta(notes, 0, 0x03, opt.trackName);

    // Markers (format 1: track 0 on its own clock).
    uint32_t markerClock = 0, noteClock = 0;
    const uint32_t total = static_cast<uint32_t>(items.size()) * opt.stepTicks;
    for (size_t s = 0; s < items.size(); ++s) {
        const MemoryItem& m = items[s];
        const uint32_t start = static_cast<uint32_t>(s) * opt.stepTicks;
        if (opt.markers && m.count > 1) {
            uint32_t& clock = one ? noteClock : markerClock;
            meta(head, start - clock, 0x06, markerText(m, opt.middleC));
            clock = start;
        }
        for (uint8_t i = 0; i < m.count; ++i) {
            vlq(notes, i == 0 ? start - noteClock : 0);
            notes.push_back(static_cast<uint8_t>(0x90 | opt.channel));
            notes.push_back(m.notes[i]);
            notes.push_back(m.velocity[i]);
        }
        noteClock = start;
        for (uint8_t i = 0; i < m.count; ++i) {
            vlq(notes, i == 0 ? gate : 0);
            notes.push_back(static_cast<uint8_t>(0x80 | opt.channel));
            notes.push_back(m.notes[i]);
            notes.push_back(0x40);
        }
        noteClock = start + gate;
    }
    meta(notes, total - noteClock, 0x2F, std::string());
    if (!one) meta(conductor, total - markerClock, 0x2F, std::string());

    file.insert(file.end(), {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, static_cast<uint8_t>(opt.format), 0,
                             static_cast<uint8_t>(one ? 1 : 2), static_cast<uint8_t>(opt.ppq >> 8),
                             static_cast<uint8_t>(opt.ppq & 0xFF)});
    if (!one) chunk(file, conductor);
    chunk(file, notes);
    return file;
}

// "1 beat", "2 beats", "1 bar", "3 bars" (4/4), or "240 ticks" when not a whole number of beats.
inline std::string stepLengthText(const MidiExportOptions& opt) {
    if (opt.ppq == 0 || opt.stepTicks % opt.ppq != 0) return std::to_string(opt.stepTicks) + " ticks";
    const unsigned beats = opt.stepTicks / opt.ppq;
    if (beats % 4 == 0) return std::to_string(beats / 4) + (beats == 4 ? " bar" : " bars");
    return std::to_string(beats) + (beats == 1 ? " beat" : " beats");
}

// The chord sheet, lines ending in "\n". Empty when the options are not valid.
inline std::string chordSheet(const std::vector<MemoryItem>& items, const MidiExportOptions& opt) {
    if (!midiExportOptionsOk(opt)) return std::string();
    std::vector<std::string> labels;
    size_t width = 0;
    for (const MemoryItem& m : items) {
        labels.push_back(itemLabel(m, opt.middleC));
        width = std::max(width, labels.back().size());
    }
    std::string o = opt.trackName + "\n";
    o += std::to_string(opt.bpm) + " BPM, 4/4, ";
    if (items.empty()) return o + "no steps\n";
    o += std::to_string(items.size()) + (items.size() == 1 ? " step of " : " steps of ") + stepLengthText(opt) +
         " each\n\n";
    for (size_t i = 0; i < labels.size(); ++i) {
        o += labels[i];
        o += (i + 1 == labels.size() || (i + 1) % 8 == 0) ? "\n" : "  ";
    }
    o += "\n";
    const size_t numWidth = std::to_string(items.size()).size();
    for (size_t i = 0; i < items.size(); ++i) {
        std::string num = std::to_string(i + 1);
        o += std::string(numWidth - num.size(), ' ') + num + "  " + labels[i] +
             std::string(width + 2 - labels[i].size(), ' ');
        for (uint8_t k = 0; k < items[i].count; ++k)
            o += (k ? " " : "") + memoryNoteName(items[i].notes[k], opt.middleC);
        o += "\n";
    }
    return o;
}
