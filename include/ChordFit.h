// ChordFit.h - what fits next (chord memory Stage 3).
//
// The user keeps a chord (or a note) in the memory list, changes KEY or SCALE, and asks what could
// come next. The saved item never changes; this file only reads it. It answers three things:
//   - which chord an item is (identifyChord), and a label for its cell (itemLabel);
//   - how many of its notes are outside the current KEY and SCALE (outsideCount), so the window can
//     mark cells that no longer fit after a KEY or SCALE change;
//   - a ranked short list of chords that could follow it (rankNext).
//
// The chords considered are the library shapes of the chosen colour and every simpler colour
// (TRIADS = the 8 triad shapes; SEVENTHS adds the 8 seventh shapes; and so on, as in SmartChordMap.h)
// on all 12 roots. By default only chords with every note in the scale are listed. Each gets a score:
//   100
//   - 30 per note outside the scale (only when outside notes are allowed)
//   +  6 per note it shares with the previous chord (pitch classes, octave ignored)
//   -  3 per semitone of motion (see below)
//   + 10 when its root is a fifth below the previous root (the strongest root move, e.g. G to C)
//   +  4 when its root is the KEY's home note
//   - 12 when it has the same root as the previous chord (a different colour of the same chord)
// The previous chord itself is never listed, and one set of notes is listed once, under its best
// placed name (Fsus2 and Csus4 are the same three notes). Motion adds, for each note of the previous chord, the
// distance in semitones (0-6, octave ignored) to the nearest note of the new chord, and the same the
// other way round, so a new chord that adds or drops a note is not free. Ties are listed by root,
// counted up from the KEY's home note, then in the library order of the shapes. The root terms are
// skipped when the previous item is a single note or a set of notes that is not a library chord.
// This is a fixed, reproducible rule set, not a claim about what the music needs.
//
// Each suggestion carries notes to play: every note of the new chord placed as close as possible to
// the previous chord's notes (smooth voice leading; a tie goes to the lower note), lowest first.
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>

#include "ChordFunctionLabel.h"
#include "ChordMemory.h"
#include "SmartChordDisplay.h"
#include "SmartChordMap.h"
#include "SmartHarmony.h"

// Pitch classes of a set of notes, as a 12-bit mask (bit 0 = C).
inline uint16_t pitchClassMask(const uint8_t* notes, uint8_t count) {
    uint16_t m = 0;
    for (uint8_t i = 0; i < count; ++i) m = static_cast<uint16_t>(m | (1u << (notes[i] % 12u)));
    return m;
}

struct ChordIdentity {
    bool found = false;
    uint8_t root = 0;  // pitch class
    mpk225::ChordType type = mpk225::ChordType::Major;
    uint8_t bass = 0;  // pitch class of the lowest note
};

// The library chord whose notes (octave ignored) are exactly these. When several match (C6 and Am7
// are the same notes), the one whose root is the lowest note wins, else the first in library order.
inline ChordIdentity identifyChord(const uint8_t* notes, uint8_t count) {
    ChordIdentity id;
    if (!notes || count == 0) return id;
    uint8_t low = notes[0];
    for (uint8_t i = 1; i < count; ++i) low = std::min(low, notes[i]);
    id.bass = static_cast<uint8_t>(low % 12u);
    const uint16_t mask = pitchClassMask(notes, count);
    for (unsigned t = 0; t < static_cast<unsigned>(mpk225::ChordType::Count); ++t)
        for (uint8_t root = 0; root < 12; ++root) {
            const mpk225::ChordType type = static_cast<mpk225::ChordType>(t);
            if (mpk225::SmartHarmony::voicingMask(root, type) != mask) continue;
            if (!id.found || (root == id.bass && id.root != id.bass)) {
                id.found = true;
                id.root = root;
                id.type = type;
            }
        }
    return id;
}
inline ChordIdentity identifyChord(const MemoryItem& m) { return identifyChord(m.notes, m.count); }

// Notes of the item (pitch classes, each counted once) outside the KEY and SCALE.
inline unsigned outsideCount(const MemoryItem& m, uint8_t tonic, mpk225::ScaleMode scale) {
    const uint16_t s = mpk225::SmartHarmony::scaleMask(tonic, scale);
    return mpk225::SmartHarmony::bitCount(static_cast<uint16_t>(pitchClassMask(m.notes, m.count) & ~s));
}

// "C4" for note 60 when middle C is called C4; "C3" when it is called C3 (as the window's middle-C
// setting says).
inline std::string memoryNoteName(uint8_t note, unsigned middleC = 4) {
    return std::string(mpk225::kTonicNames[note % 12u]) +
           std::to_string(static_cast<int>(note / 12u) - 5 + static_cast<int>(middleC));
}

// The text for a cell, a chord sheet or a marker: the saved name; else, for one note, its name
// ("D4"); else the library chord the notes are ("Am7", "C/E"); else "?".
inline std::string itemLabel(const MemoryItem& m, unsigned middleC = 4) {
    if (!m.name.empty()) return m.name;
    if (m.count == 1) return memoryNoteName(m.notes[0], middleC);
    const ChordIdentity id = identifyChord(m);
    if (!id.found) return "?";
    char buf[32];
    mpk225::formatChordName(buf, sizeof(buf), id.root, id.type, id.bass);
    return buf;
}

struct FitContext {
    uint8_t tonic = 0;
    mpk225::ScaleMode scale = mpk225::ScaleMode::Major;
    mpk225::ChordColour colour = mpk225::ChordColour::Sevenths;
    bool allowOutside = false;
};

struct FitSuggestion {
    uint8_t root = 0;
    mpk225::ChordType type = mpk225::ChordType::Major;
    uint8_t notes[MemoryItem::kMaxNotes]{};
    uint8_t count = 0;
    unsigned outside = 0;  // notes outside the scale
    unsigned shared = 0;   // notes in common with the previous chord
    unsigned motion = 0;   // semitones of motion, both ways
    int score = 0;
    std::string name;     // "Fsus2"
    std::string numeral;  // "IV" and the like (ChordFunctionLabel.h)
    std::string purpose;  // "subdominant" and the like; may be empty

    // As a memory item, to store it (velocity for every note).
    MemoryItem item(uint8_t velocity) const {
        uint8_t v[MemoryItem::kMaxNotes];
        for (uint8_t& x : v) x = velocity;
        return makeMemoryItem(notes, v, count, name);
    }
};

namespace fit_detail {

inline unsigned pcDistance(unsigned a, unsigned b) {
    const unsigned d = a > b ? a - b : b - a;
    return std::min(d, 12u - d);
}

// For each pitch class in from, the distance to the nearest pitch class in to.
inline unsigned oneWayMotion(uint16_t from, uint16_t to) {
    unsigned total = 0;
    for (unsigned a = 0; a < 12; ++a) {
        if (!(from & (1u << a))) continue;
        unsigned best = 6;
        for (unsigned b = 0; b < 12; ++b)
            if (to & (1u << b)) best = std::min(best, pcDistance(a, b));
        total += best;
    }
    return total;
}

// The MIDI note of pitch class pc nearest any of the previous notes; a tie goes to the lower note.
inline int nearestNote(unsigned pc, const uint8_t* prev, uint8_t count) {
    int best = -1, bestDist = 1000;
    for (uint8_t i = 0; i < count; ++i) {
        const int n = prev[i];
        for (int d = -6; d <= 6; ++d) {
            const int c = n + d;
            if (c < 0 || c > 127 || static_cast<unsigned>(c) % 12u != pc) continue;
            const int dist = d < 0 ? -d : d;
            if (dist < bestDist || (dist == bestDist && c < best)) {
                best = c;
                bestDist = dist;
            }
        }
    }
    return best;
}

}  // namespace fit_detail

// Ranks the chords that could follow prev (its notes as played). Writes at most cap suggestions to out,
// best first, and returns how many. Returns 0 when there is no previous item.
inline unsigned rankNext(const FitContext& ctx, const uint8_t* prev, uint8_t prevCount, FitSuggestion* out,
                         unsigned cap) {
    using namespace mpk225;
    if (!prev || prevCount == 0 || !out || cap == 0 || ctx.tonic > 11 ||
        static_cast<unsigned>(ctx.scale) >= static_cast<unsigned>(ScaleMode::Count) ||
        static_cast<unsigned>(ctx.colour) >= static_cast<unsigned>(ChordColour::Count))
        return 0;
    const uint16_t scale = SmartHarmony::scaleMask(ctx.tonic, ctx.scale);
    const uint16_t prevMask = pitchClassMask(prev, prevCount);
    const ChordIdentity prevId = identifyChord(prev, prevCount);
    const unsigned typeEnd = kColourStart[static_cast<unsigned>(ctx.colour) + 1];

    struct Scored {
        uint8_t root;
        ChordType type;
        uint16_t mask;
        unsigned outside, shared, motion;
        int score;
        unsigned order;
        int typeIndex;
    };
    Scored all[12 * 32];
    unsigned n = 0;
    for (unsigned ti = 0; ti < typeEnd; ++ti) {
        const ChordType type = kColourTypes[ti];
        for (uint8_t root = 0; root < 12; ++root) {
            const uint16_t mask = SmartHarmony::voicingMask(root, type);
            if (mask == 0 || mask == prevMask) continue;
            const unsigned outside = SmartHarmony::bitCount(static_cast<uint16_t>(mask & ~scale));
            if (outside && !ctx.allowOutside) continue;
            Scored s{};
            s.root = root;
            s.type = type;
            s.mask = mask;
            s.outside = outside;
            s.shared = SmartHarmony::bitCount(static_cast<uint16_t>(mask & prevMask));
            s.motion = fit_detail::oneWayMotion(prevMask, mask) + fit_detail::oneWayMotion(mask, prevMask);
            s.score = 100 - 30 * static_cast<int>(outside) + 6 * static_cast<int>(s.shared) -
                      3 * static_cast<int>(s.motion);
            if (prevId.found) {
                if (root == (prevId.root + 5u) % 12u) s.score += 10;
                if (root == prevId.root) s.score -= 12;
            }
            if (root == ctx.tonic) s.score += 4;
            s.order = (root + 12u - ctx.tonic) % 12u;
            s.typeIndex = static_cast<int>(ti);
            all[n++] = s;
        }
    }
    std::sort(all, all + n, [](const Scored& a, const Scored& b) {
        if (a.score != b.score) return a.score > b.score;
        if (a.order != b.order) return a.order < b.order;
        return a.typeIndex < b.typeIndex;
    });
    // One set of notes can have two names (Fsus2 and Csus4 are F, G and C). Only the better placed
    // name is kept, so the short list never shows the same notes twice.
    unsigned kept = 0;
    for (unsigned i = 0; i < n; ++i) {
        bool seen = false;
        for (unsigned k = 0; k < kept && !seen; ++k) seen = all[k].mask == all[i].mask;
        if (!seen) all[kept++] = all[i];
    }
    n = kept;

    SmartChordSettings settings;
    settings.tonic = ctx.tonic;
    settings.scale = ctx.scale;
    settings.colour = ctx.colour;
    const unsigned count = std::min(n, cap);
    for (unsigned i = 0; i < count; ++i) {
        const Scored& s = all[i];
        FitSuggestion& f = out[i];
        f = FitSuggestion{};
        f.root = s.root;
        f.type = s.type;
        f.outside = s.outside;
        f.shared = s.shared;
        f.motion = s.motion;
        f.score = s.score;
        int voiced[12];
        unsigned v = 0;
        for (unsigned pc = 0; pc < 12; ++pc) {
            if (!(s.mask & (1u << pc))) continue;
            const int note = fit_detail::nearestNote(pc, prev, prevCount);
            if (note >= 0) voiced[v++] = note;
        }
        std::sort(voiced, voiced + v);
        for (unsigned k = 0; k < v && f.count < MemoryItem::kMaxNotes; ++k)
            f.notes[f.count++] = static_cast<uint8_t>(voiced[k]);
        char buf[32];
        formatChordName(buf, sizeof(buf), s.root, s.type, s.root);
        f.name = buf;
        ChordCandidate c;
        c.root = s.root;
        c.bass = s.root;
        c.type = s.type;
        c.kind = CandidateKind::Root;
        c.mask = s.mask;
        const ChordFunctionText text = describeFunction(settings, c);
        f.numeral = text.numeral;
        f.purpose = text.purpose;
    }
    return count;
}

inline unsigned rankNext(const FitContext& ctx, const MemoryItem& prev, FitSuggestion* out, unsigned cap) {
    return rankNext(ctx, prev.notes, prev.count, out, cap);
}
