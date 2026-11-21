#pragma once
// Lightweight MIDI chord voicing planner. No allocations or device I/O.
// Explores real note-number inversions and octaves; minimizes ordered semitone
// movement from a previous voiced chord, with a fixed cost for added/dropped voices.
#include "ChordEngine.h"
#include <stdint.h>

namespace mpk225 {

enum class VoicingStyle : uint8_t { Close, Open, Wide, Smooth, Count };

struct VoicedChord {
    uint8_t notes[5]{};     // ascending MIDI note numbers
    uint8_t count = 0;
    uint8_t inversion = 0;  // number of lowest chord tones raised an octave
    uint16_t movement = 0;  // minimized semitone/voice-edit cost
};

class VoicingPlanner {
    static unsigned absDiff(unsigned a, unsigned b) { return a > b ? a-b : b-a; }

    // Monotonic voice matching avoids voice crossings. Each unmatched voice
    // costs 12 semitones. This is a specific, testable voicing heuristic.
    static uint16_t movementCost(const VoicedChord& previous, const VoicedChord& next) {
        uint16_t dp[6][6]{};
        for (unsigned i=0; i<=previous.count; ++i) dp[i][0] = static_cast<uint16_t>(i*12);
        for (unsigned j=0; j<=next.count; ++j) dp[0][j] = static_cast<uint16_t>(j*12);
        for (unsigned i=1; i<=previous.count; ++i)
            for (unsigned j=1; j<=next.count; ++j) {
                const unsigned match = dp[i-1][j-1] + absDiff(previous.notes[i-1],next.notes[j-1]);
                const unsigned remove = dp[i-1][j] + 12;
                const unsigned insert = dp[i][j-1] + 12;
                unsigned minimum = match < remove ? match : remove;
                if (insert < minimum) minimum = insert;
                dp[i][j] = static_cast<uint16_t>(minimum);
            }
        return dp[previous.count][next.count];
    }

    static uint16_t centerCost(const VoicedChord& v) {
        return static_cast<uint16_t>(absDiff((static_cast<unsigned>(v.notes[0])+v.notes[v.count-1])/2, 60));
    }

public:
    static bool plan(uint8_t rootPitchClass, ChordType type, const VoicedChord& previous,
                     uint8_t lowest, uint8_t highest, VoicedChord& output) {
        if (rootPitchClass >= 12 ||
            static_cast<unsigned>(type) >= static_cast<unsigned>(ChordType::Count) ||
            previous.count > 5 || lowest >= highest || highest > 127) return false;
        for (unsigned i=0; i<previous.count; ++i) {
            if (previous.notes[i] > 127 || (i && previous.notes[i] <= previous.notes[i-1]))
                return false;
        }
        const auto& definition = kChords[static_cast<unsigned>(type)];
        bool found = false;
        uint16_t bestMovement = 0xFFFFu;
        uint16_t bestCenter = 0xFFFFu;
        VoicedChord best{};
        for (unsigned base=rootPitchClass; base<=127; base+=12) {
            for (unsigned inv=0; inv<definition.count; ++inv) {
                VoicedChord v{};
                v.count = definition.count;
                v.inversion = static_cast<uint8_t>(inv);
                bool within = true;
                for (unsigned i=0; i<v.count; ++i) {
                    const unsigned midi = base + definition.semitone[i] + (i<inv ? 12u : 0u);
                    if (midi < lowest || midi > highest || midi > 127) { within=false; break; }
                    // Insert into ascending list, at most five elements.
                    unsigned j=i;
                    while (j>0 && v.notes[j-1]>midi) { v.notes[j]=v.notes[j-1]; --j; }
                    v.notes[j]=static_cast<uint8_t>(midi);
                }
                if (!within) continue;
                bool duplicates = false;
                for (unsigned i=1; i<v.count; ++i) if (v.notes[i] == v.notes[i-1]) duplicates=true;
                if (duplicates) continue;
                const uint16_t movement = previous.count ? movementCost(previous,v) : 0;
                const uint16_t center = centerCost(v);
                if (!found || movement<bestMovement ||
                    (movement==bestMovement && center<bestCenter)) {
                    found=true;
                    v.movement=movement;
                    best=v;
                    bestMovement=movement;
                    bestCenter=center;
                }
            }
        }
        if (!found) return false;
        output=best;
        return true;
    }

    // ---- styled voicing with an optional forced bass (slash chords) --------
    // Close  = bass, then the other chord tones packed in the octave above it.
    // Open   = Close with its lowest upper voice raised an octave (spread).
    // Wide   = bass, then the Close upper part an octave higher.
    // Smooth = bass fixed; the upper part's inversion/octave is chosen for the
    //          least movement from `previous` (then the smallest span).
    // bassPc = kNoBass means "root in the bass"; with Smooth it is exactly plan().
    // The bass lands in the octave nearest bassTarget (ties go lower) where the
    // whole voicing fits [lowest, highest]. Output is unchanged on failure.
    static constexpr uint8_t kNoBass = 0xFF;

    static bool planStyled(uint8_t rootPitchClass, ChordType type, uint8_t bassPc, VoicingStyle style,
                           uint8_t bassTarget, const VoicedChord& previous,
                           uint8_t lowest, uint8_t highest, VoicedChord& output) {
        if (static_cast<unsigned>(style) >= static_cast<unsigned>(VoicingStyle::Count)) return false;
        if (bassPc == kNoBass && style == VoicingStyle::Smooth)
            return plan(rootPitchClass, type, previous, lowest, highest, output);
        if (rootPitchClass >= 12 ||
            static_cast<unsigned>(type) >= static_cast<unsigned>(ChordType::Count) ||
            (bassPc != kNoBass && bassPc >= 12) || bassTarget > 127 ||
            previous.count > 5 || lowest >= highest || highest > 127) return false;
        for (unsigned i=0; i<previous.count; ++i)
            if (previous.notes[i] > 127 || (i && previous.notes[i] <= previous.notes[i-1])) return false;
        const uint8_t bass = bassPc == kNoBass ? rootPitchClass : bassPc;

        // Upper pitch classes (distinct, chord order) without the bass tone.
        const auto& def = kChords[static_cast<unsigned>(type)];
        uint8_t upper[5]{};
        uint8_t semis[5]{};
        unsigned n = 0;
        bool bassIsChordTone = false;
        for (unsigned i=0; i<def.count; ++i) {
            const uint8_t pc = static_cast<uint8_t>((rootPitchClass + def.semitone[i]) % 12u);
            if (pc == bass && !bassIsChordTone) { bassIsChordTone = true; continue; }
            bool dup = pc == bass;
            for (unsigned j=0; j<n; ++j) if (upper[j] == pc) dup = true;
            if (dup) continue;
            upper[n] = pc;
            semis[n] = def.semitone[i];
            ++n;
        }
        if (!bassIsChordTone && n == 5) {   // 5 tones + foreign bass: drop the fifth, else the top
            unsigned drop = 4;
            for (unsigned j=0; j<n; ++j) if (semis[j] == 7) { drop = j; break; }
            for (unsigned j=drop; j+1<n; ++j) { upper[j] = upper[j+1]; semis[j] = semis[j+1]; }
            --n;
        }

        bool found = false;
        unsigned bestDistance = 0xFFFFu;
        VoicedChord best{};
        for (unsigned b = bass; b <= 127; b += 12) {
            if (b < lowest || b > highest) continue;
            VoicedChord v{};
            if (!arrange(static_cast<uint8_t>(b), upper, n, style, previous, lowest, highest, v)) continue;
            const unsigned distance = absDiff(b, bassTarget);
            if (!found || distance < bestDistance) {
                found = true;
                bestDistance = distance;
                best = v;
            }
        }
        if (!found) return false;
        output = best;
        return true;
    }

private:
    // Close upper part: each pitch class at the lowest note above the bass.
    static unsigned closeUpper(uint8_t bass, const uint8_t* upper, unsigned n, unsigned* out) {
        for (unsigned i=0; i<n; ++i) {
            unsigned up = (upper[i] + 12u - bass % 12u) % 12u;
            if (up == 0) up = 12;
            unsigned note = bass + up, j = i;
            while (j > 0 && out[j-1] > note) { out[j] = out[j-1]; --j; }
            out[j] = note;
        }
        return n;
    }

    static bool finish(uint8_t bass, const unsigned* upper, unsigned n, uint8_t lowest, uint8_t highest,
                       VoicedChord& v) {
        unsigned notes[6]{};
        notes[0] = bass;
        unsigned count = 1;
        for (unsigned i=0; i<n; ++i) {
            unsigned j = count;
            while (j > 0 && notes[j-1] > upper[i]) { notes[j] = notes[j-1]; --j; }
            notes[j] = upper[i];
            ++count;
        }
        if (count < 3) {                             // never fewer than three voices
            unsigned j = count++;
            while (j > 0 && notes[j-1] > bass + 12u) { notes[j] = notes[j-1]; --j; }
            notes[j] = bass + 12u;
        }
        if (count > 5) return false;
        for (unsigned i=0; i<count; ++i) {
            if (notes[i] < lowest || notes[i] > highest || notes[i] > 127) return false;
            if (i && notes[i] <= notes[i-1]) return false;
        }
        v = VoicedChord{};
        v.count = static_cast<uint8_t>(count);
        for (unsigned i=0; i<count; ++i) v.notes[i] = static_cast<uint8_t>(notes[i]);
        return true;
    }

    static bool arrange(uint8_t bass, const uint8_t* upperPc, unsigned n, VoicingStyle style,
                        const VoicedChord& previous, uint8_t lowest, uint8_t highest, VoicedChord& out) {
        unsigned close[5]{};
        closeUpper(bass, upperPc, n, close);
        unsigned work[5]{};
        for (unsigned i=0; i<n; ++i) work[i] = close[i];
        if (style == VoicingStyle::Close || (style == VoicingStyle::Smooth && previous.count == 0)) {
            if (!finish(bass, work, n, lowest, highest, out)) return false;
        } else if (style == VoicingStyle::Open) {
            if (n >= 2) work[0] += 12u;
            if (!finish(bass, work, n, lowest, highest, out)) return false;
        } else if (style == VoicingStyle::Wide) {
            for (unsigned i=0; i<n; ++i) work[i] += 12u;
            if (!finish(bass, work, n, lowest, highest, out)) return false;
        } else {
            // Smooth: try every rotation of the close upper part at three octaves.
            bool found = false;
            uint16_t bestMove = 0xFFFFu;
            unsigned bestSpan = 0xFFFFu;
            for (unsigned shift=0; shift<3; ++shift)
                for (unsigned rot=0; rot<(n ? n : 1); ++rot) {
                    for (unsigned i=0; i<n; ++i) work[i] = close[i] + 12u*shift + (i < rot ? 12u : 0u);
                    VoicedChord v{};
                    if (!finish(bass, work, n, lowest, highest, v)) continue;
                    const uint16_t move = movementCost(previous, v);
                    const unsigned span = static_cast<unsigned>(v.notes[v.count-1]) - v.notes[0];
                    if (!found || move < bestMove || (move == bestMove && span < bestSpan)) {
                        found = true;
                        bestMove = move;
                        bestSpan = span;
                        v.inversion = static_cast<uint8_t>(rot);
                        out = v;
                    }
                }
            if (!found) return false;
        }
        out.movement = previous.count ? movementCost(previous, out) : 0;
        return true;
    }
};

} // namespace mpk225
