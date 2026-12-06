#pragma once
// Lightweight MIDI chord voicing planner. No allocations or device I/O.
// Explores real note-number inversions and octaves; minimizes ordered semitone
// movement from a previous voiced chord, with a fixed cost for added/dropped voices.
#include "ChordEngine.h"
#include <stdint.h>

namespace mpk225 {

// New styles go before Count only: saved settings and the firmware store the number.
enum class VoicingStyle : uint8_t { Close, Open, Wide, Smooth, Drop2, Rootless, Original, Count };

struct VoicedChord {
    uint8_t notes[6]{};     // ascending MIDI note numbers
    uint8_t count = 0;
    uint8_t inversion = 0;  // number of lowest chord tones raised an octave
    uint16_t movement = 0;  // minimized semitone/voice-edit cost
};

class VoicingPlanner {
    static unsigned absDiff(unsigned a, unsigned b) { return a > b ? a-b : b-a; }

    // Monotonic voice matching avoids voice crossings. Each unmatched voice
    // costs 12 semitones. This is a specific, testable voicing heuristic.
    static uint16_t movementCost(const VoicedChord& previous, const VoicedChord& next) {
        uint16_t dp[7][7]{};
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
            previous.count > 6 || lowest >= highest || highest > 127) return false;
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
                    // Insert into ascending list, at most six elements.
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
    // On screen: CLOSE, DROP-2-AND-4 (Open), WIDE, VOICE LEADING (Smooth), DROP-2,
    // ROOTLESS; the names in this enum stay, as saved files store the number.
    // Close  = bass, then the other chord tones packed in the octave above it.
    // Open   = drop-2-and-4: from a close four-note shape, the 2nd and 4th notes
    //          from the top move down an octave. Four notes: the close chord
    //          with the bass at the bottom (bass a b c -> bass b a+12 c+12, e.g.
    //          Cmaj7 = C3 G3 E4 B4). If the tensions rule would turn that into
    //          Wide's or Drop2's notes (Cadd11, Csus4add9/F), another upper note
    //          stays in the low octave instead, smallest span first (Cadd11 =
    //          C3 E3 F4 G4). Three notes: the bass is doubled on top to
    //          make the four parts (C = C3 G3 E4 C5). Five notes: the bass stays
    //          and the four upper notes take the drop-2-and-4 shape that obeys the
    //          tensions rule, then the smallest span. Two notes: as Close.
    // Wide   = bass, then the Close upper part an octave higher.
    // Smooth = voice leading: bass fixed; the upper part's inversion/octave is
    //          chosen for the least movement from `previous` (then the smallest span).
    // Drop2  = bass, then the other notes as a drop-2 voicing (from a close
    //          four-note shape, the second note from the top moves down an
    //          octave). With three or four notes and the bass fixed there is only
    //          one such shape; five-note chords pick the drop-2 shape of the four
    //          upper notes that obeys the tensions rule, then the smallest span.
    // Rootless = the jazz piano left hand: no root. Form A stacks 3-5-7-9 and
    //          form B 7-9-3-5 upwards; a 13th in the chord takes the empty fifth
    //          slot, and on a dominant with a plain fifth the 13 replaces the 5
    //          (C9 -> E A Bb D or Bb D E A). The form and octave come from the
    //          least movement from `previous`, else the lowest note nearest
    //          bassTarget. A slash bass stays as the lowest note. Chords with
    //          fewer than three notes besides the root fall back to Close.
    // Tensions rule (Open, Drop2 and Rootless; Close, Wide and Smooth sound as before):
    //          a 9th, 11th or 13th sits at least a minor 7th above the bass.
    // bassPc = kNoBass means "root in the bass"; with Smooth it is exactly plan().
    // The bass lands in the octave nearest bassTarget (ties go lower) where the
    // whole voicing fits [lowest, highest]. Output is unchanged on failure.
    static constexpr uint8_t kNoBass = 0xFF;

    // Preserve the written intervals, moving the entire chord by octaves only.
    static bool planWritten(uint8_t root, ChordType type, uint8_t target,
                            uint8_t lowest, uint8_t highest, VoicedChord& out) {
        if (root >= 12 || static_cast<unsigned>(type) >= static_cast<unsigned>(ChordType::Count)
            || target > 127 || lowest >= highest || highest > 127) return false;
        const auto& d = kChords[static_cast<unsigned>(type)];
        if (!d.count || d.count > 6 || d.semitone[0] != 0) return false;
        for (unsigned i=1; i<d.count; ++i)
            if (d.semitone[i] <= d.semitone[i-1]) return false;
        unsigned bestDistance=256;
        VoicedChord best{};
        for (unsigned b=root; b<=127; b+=12) {
            if (b < lowest || b+d.semitone[d.count-1] > highest) continue;
            const unsigned distance=absDiff(b,target);
            if (distance >= bestDistance) continue;
            bestDistance=distance;
            best.count=d.count;
            for (unsigned i=0; i<d.count; ++i) best.notes[i]=static_cast<uint8_t>(b+d.semitone[i]);
        }
        if (!best.count) return false;
        out=best;
        return true;
    }

    static bool planStyled(uint8_t rootPitchClass, ChordType type, uint8_t bassPc, VoicingStyle style,
                           uint8_t bassTarget, const VoicedChord& previous,
                           uint8_t lowest, uint8_t highest, VoicedChord& output) {
        if (static_cast<unsigned>(style) >= static_cast<unsigned>(VoicingStyle::Count)) return false;
        if (bassPc == kNoBass && style == VoicingStyle::Smooth)
            return plan(rootPitchClass, type, previous, lowest, highest, output);
        if (rootPitchClass >= 12 ||
            static_cast<unsigned>(type) >= static_cast<unsigned>(ChordType::Count) ||
            (bassPc != kNoBass && bassPc >= 12) || bassTarget > 127 ||
            previous.count > 6 || lowest >= highest || highest > 127) return false;
        for (unsigned i=0; i<previous.count; ++i)
            if (previous.notes[i] > 127 || (i && previous.notes[i] <= previous.notes[i-1])) return false;
        const uint8_t bass = bassPc == kNoBass ? rootPitchClass : bassPc;
        if (style == VoicingStyle::Original) {
            if (bass == rootPitchClass) {
                VoicedChord written{};
                if (!planWritten(rootPitchClass,type,bassTarget,lowest,highest,written)) return false;
                written.movement = previous.count ? movementCost(previous,written) : 0;
                output = written;
                return true;
            }
            // A slash chord must keep its requested bass. Use the existing close inversion.
            style = VoicingStyle::Close;
        }
        if (style == VoicingStyle::Rootless) {
            const int r = planRootless(rootPitchClass, type, bassPc, bassTarget, previous, lowest, highest, output);
            if (r >= 0) return r == 1;
            style = VoicingStyle::Close;     // too few notes without the root
        }

        // Upper pitch classes (distinct, chord order) without the bass tone.
        const auto& def = kChords[static_cast<unsigned>(type)];
        uint8_t upper[6]{};
        uint8_t semis[6]{};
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
        if (!bassIsChordTone && (n == 6 || (n == 5 && def.count <= 5))) {   // 5 tones + foreign bass: drop the fifth, else the top
            unsigned drop = n - 1;
            for (unsigned j=0; j<n; ++j) if (semis[j] == 7) { drop = j; break; }
            for (unsigned j=drop; j+1<n; ++j) { upper[j] = upper[j+1]; semis[j] = semis[j+1]; }
            --n;
        }
        uint16_t tensions = 0;                   // pitch classes of the 9ths, 11ths and 13ths
        for (unsigned j=0; j<n; ++j) if (semis[j] >= 12) tensions = static_cast<uint16_t>(tensions | (1u << upper[j]));

        // Nearest valid bass wins; ties go lower, as in the ascending scan.
        // Try candidates in exactly that priority order and stop at success.
        const int first = bass + (lowest > bass ? ((lowest - bass + 11) / 12) * 12 : 0);
        if (first > highest) return false;
        const int last = first + ((highest - first) / 12) * 12;
        int down = first - 12;
        if (bassTarget >= first) {
            down = first + ((bassTarget - first) / 12) * 12;
            if (down > last) down = last;
        }
        int up = down + 12;
        while (down >= first || up <= last) {
            int b;
            if (down >= first && (up > last || bassTarget - down <= up - bassTarget)) {
                b = down;
                down -= 12;
            } else {
                b = up;
                up += 12;
            }
            VoicedChord v{};
            if (arrange(static_cast<uint8_t>(b), upper, n, tensions, style, previous, lowest, highest, v)) {
                output = v;
                return true;
            }
        }
        return false;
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
        if (count > 6) return false;
        for (unsigned i=0; i<count; ++i) {
            if (notes[i] < lowest || notes[i] > highest || notes[i] > 127) return false;
            if (i && notes[i] <= notes[i-1]) return false;
        }
        v = VoicedChord{};
        v.count = static_cast<uint8_t>(count);
        for (unsigned i=0; i<count; ++i) v.notes[i] = static_cast<uint8_t>(notes[i]);
        return true;
    }

    static bool sameNotes(const VoicedChord& a, const VoicedChord& b) {
        if (a.count != b.count) return false;
        for (unsigned i=0; i<a.count; ++i) if (a.notes[i] != b.notes[i]) return false;
        return true;
    }

    // Tensions rule: count the 9ths/11ths/13ths closer than a minor 7th above the bass.
    static unsigned lowTensions(unsigned bass, const unsigned* upper, unsigned n, uint16_t tensions) {
        unsigned count = 0;
        for (unsigned i=0; i<n; ++i)
            if (((tensions >> (upper[i] % 12u)) & 1u) && upper[i] < bass + 10u) ++count;
        return count;
    }
    // Lift each low tension by octaves until it obeys the rule (finish() re-sorts).
    static void liftTensions(unsigned bass, unsigned* upper, unsigned n, uint16_t tensions) {
        for (unsigned i=0; i<n; ++i)
            if ((tensions >> (upper[i] % 12u)) & 1u)
                while (upper[i] < bass + 10u) upper[i] += 12u;
    }

    static bool arrange(uint8_t bass, const uint8_t* upperPc, unsigned n, uint16_t tensions, VoicingStyle style,
                        const VoicedChord& previous, uint8_t lowest, uint8_t highest, VoicedChord& out) {
        unsigned close[5]{};
        closeUpper(bass, upperPc, n, close);
        unsigned work[5]{};
        for (unsigned i=0; i<n; ++i) work[i] = close[i];
        if (style == VoicingStyle::Close || (style == VoicingStyle::Smooth && previous.count == 0)) {
            if (!finish(bass, work, n, lowest, highest, out)) return false;
        } else if (style == VoicingStyle::Drop2) {
            if (n < 4) {
                if (n >= 2) work[0] += 12u;          // the one drop-2 shape that keeps the bass lowest
                liftTensions(bass, work, n, tensions);
                if (!finish(bass, work, n, lowest, highest, out)) return false;
            } else {
                // Four upper notes: every rotation of the close shape at three
                // octaves, second note from the top dropped an octave.
                bool found = false;
                unsigned bestScore = 0xFFFFu;
                for (unsigned shift=0; shift<3; ++shift)
                    for (unsigned rot=0; rot<n; ++rot) {
                        unsigned shape[5]{};
                        for (unsigned i=0; i<n; ++i) {
                            unsigned note = close[i] + 12u*shift + (i < rot ? 12u : 0u), j = i;
                            while (j > 0 && shape[j-1] > note) { shape[j] = shape[j-1]; --j; }
                            shape[j] = note;
                        }
                        if (shape[n-2] < 12u || shape[n-2] - 12u <= bass) continue;
                        shape[n-2] -= 12u;
                        VoicedChord v{};
                        if (!finish(bass, shape, n, lowest, highest, v)) continue;
                        const unsigned score = lowTensions(bass, shape, n, tensions) * 1000u +
                                               (static_cast<unsigned>(v.notes[v.count-1]) - v.notes[0]);
                        if (!found || score < bestScore) {
                            found = true;
                            bestScore = score;
                            for (unsigned i=0; i<n; ++i) work[i] = shape[i];
                        }
                    }
                if (!found) return false;
                liftTensions(bass, work, n, tensions);
                if (!finish(bass, work, n, lowest, highest, out)) return false;
            }
        } else if (style == VoicingStyle::Open) {
            unsigned m = n;
            if (n == 2) {                            // four-part triad: the bass doubled on top
                work[0] = close[1];
                work[1] = close[0] + 12u;
                work[2] = bass + 24u;
                m = 3;
            } else if (n == 3) {
                // bass a b c -> bass b a+12 c+12. When the tensions rule lifts b, that
                // shape is Wide's (or Drop2's) notes, so keep another upper note in the
                // low octave instead: a then c, whichever gives the smaller span first.
                VoicedChord wide{}, drop2{};
                const bool haveWide = arrange(bass, upperPc, n, tensions, VoicingStyle::Wide, previous, lowest, highest, wide);
                const bool haveDrop2 = arrange(bass, upperPc, n, tensions, VoicingStyle::Drop2, previous, lowest, highest, drop2);
                unsigned order[3] = {1, 0, 2};
                const unsigned spanA = close[2] + 12u, spanC = close[1] + 12u;   // top note with a, or c, kept low
                if (spanC < spanA) { order[1] = 2; order[2] = 0; }
                bool chosen = false;
                for (unsigned k=0; k<3 && !chosen; ++k) {
                    unsigned cand[5]{};
                    for (unsigned i=0; i<3; ++i) cand[i] = close[i] + (i == order[k] ? 0u : 12u);
                    liftTensions(bass, cand, 3, tensions);
                    VoicedChord v{};
                    if (!finish(bass, cand, 3, lowest, highest, v)) continue;
                    if ((haveWide && sameNotes(v, wide)) || (haveDrop2 && sameNotes(v, drop2))) continue;
                    for (unsigned i=0; i<3; ++i) work[i] = cand[i];
                    chosen = true;
                }
                if (!chosen) { work[0] = close[1]; work[1] = close[0] + 12u; work[2] = close[2] + 12u; }
            } else if (n == 4 || n == 5) {
                // Four upper notes: every rotation of the close shape at three
                // octaves, the 2nd and 4th notes from the top dropped an octave.
                bool found = false;
                unsigned bestScore = 0xFFFFu;
                for (unsigned shift=0; shift<3; ++shift)
                    for (unsigned rot=0; rot<n; ++rot) {
                        unsigned shape[5]{};
                        for (unsigned i=0; i<n; ++i) {
                            unsigned note = close[i] + 12u*shift + (i < rot ? 12u : 0u), j = i;
                            while (j > 0 && shape[j-1] > note) { shape[j] = shape[j-1]; --j; }
                            shape[j] = note;
                        }
                        if (shape[n-4] < 12u || shape[n-4] - 12u <= bass) continue;
                        shape[n-4] -= 12u;
                        shape[n-2] -= 12u;
                        VoicedChord v{};
                        if (!finish(bass, shape, n, lowest, highest, v)) continue;
                        const unsigned score = lowTensions(bass, shape, n, tensions) * 1000u +
                                               (static_cast<unsigned>(v.notes[v.count-1]) - v.notes[0]);
                        if (!found || score < bestScore) {
                            found = true;
                            bestScore = score;
                            for (unsigned i=0; i<n; ++i) work[i] = shape[i];
                        }
                    }
                if (!found) return false;
            }
            liftTensions(bass, work, m, tensions);
            if (!finish(bass, work, m, lowest, highest, out)) return false;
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

    // Rootless A/B forms. Returns 1 = voiced, 0 = no fit in range, -1 = fewer
    // than three notes without the root (the caller uses Close instead).
    static int planRootless(uint8_t root, ChordType type, uint8_t bassPc, uint8_t bassTarget,
                            const VoicedChord& previous, uint8_t lowest, uint8_t highest, VoicedChord& output) {
        const auto& def = kChords[static_cast<unsigned>(type)];
        const bool slash = bassPc != kNoBass && bassPc != root;
        auto has = [&](unsigned s) {
            for (unsigned i=0; i<def.count; ++i) if (def.semitone[i] == s) return true;
            return false;
        };
        bool fifth = false;
        for (unsigned i=0; i<def.count; ++i)
            if (def.semitone[i] >= 6 && def.semitone[i] <= 8) fifth = true;
        const bool thirteenFor5 = has(4) && has(10) && has(7) && !has(8) && !has(20) && !has(21);
        uint8_t pcs[5]{};
        unsigned keys[5]{};                       // sort key: slot * 32 + semitone
        unsigned tensionMask = 0;
        unsigned m = 0;
        for (unsigned i=0; i<def.count && m<(def.count == 6 ? 5u : 4u); ++i) {
            unsigned s = def.semitone[i];
            if (s == 7 && thirteenFor5) s = 21;
            const uint8_t pc = static_cast<uint8_t>((root + s) % 12u);
            if (pc == root || (slash && pc == bassPc)) continue;
            bool dup = false;
            for (unsigned j=0; j<m; ++j) if (pcs[j] == pc) dup = true;
            if (dup) continue;
            unsigned slot = s <= 5 ? 0u : s <= 8 ? 1u : s <= 11 ? 2u : 3u;   // 3rd, 5th, 7th, tension
            if (s == 21 && thirteenFor5) slot = 1;
            if ((s == 20 || s == 21) && !fifth) slot = 1;                   // the 13th fills the fifth's place
            if (s >= 12) tensionMask |= 1u << pc;
            unsigned j = m++;
            const unsigned key = slot * 32u + s;
            while (j > 0 && keys[j-1] > key) { keys[j] = keys[j-1]; pcs[j] = pcs[j-1]; --j; }
            keys[j] = key;
            pcs[j] = pc;
        }
        if (m < 3) return -1;
        // Form B starts at the 7th (first note in slot 2 or later).
        unsigned bStart = 1;
        for (unsigned i=0; i<m; ++i) if (keys[i] >= 64u) { bStart = i; break; }
        bool found = false;
        unsigned bestBassDistance = 0xFFFFu, bestLow = 0xFFFFu, bestPrimary = 0xFFFFu;
        VoicedChord best{};
        for (unsigned b = slash ? bassPc : 0u; b <= (slash ? 127u : 0u); b += 12u) {
            if (slash && (b < lowest || b > highest)) continue;
            const unsigned bassDistance = slash ? absDiff(b, bassTarget) : 0u;
            for (unsigned form=0; form<2; ++form)
                for (unsigned start = pcs[form ? bStart : 0]; start <= 127u; start += 12u) {
                    unsigned notes[6]{};
                    unsigned count = 0;
                    if (slash) {
                        if (start <= b || start > b + 12u) continue;
                        notes[count++] = b;
                    }
                    bool fits = true;
                    for (unsigned k=0; k<m; ++k) {
                        const uint8_t pc = pcs[(k + (form ? bStart : 0u)) % m];
                        unsigned note = start;
                        if (k) {
                            note = notes[count-1] + 1u;
                            while (note % 12u != pc) ++note;
                        }
                        if (note < lowest || note > highest || note > 127u) { fits = false; break; }
                        notes[count++] = note;
                    }
                    if (!fits) continue;
                    VoicedChord v{};
                    v.count = static_cast<uint8_t>(count);
                    v.inversion = static_cast<uint8_t>(form);
                    for (unsigned i=0; i<count; ++i) v.notes[i] = static_cast<uint8_t>(notes[i]);
                    unsigned low = 0;                     // tensions rule (slash bass only)
                    if (slash)
                        for (unsigned i=1; i<count; ++i)
                            if (((tensionMask >> (notes[i] % 12u)) & 1u) && notes[i] < b + 10u) ++low;
                    const unsigned primary = previous.count ? movementCost(previous, v)
                                                            : absDiff(slash ? notes[1] : notes[0], slash ? b : bassTarget);
                    const unsigned secondary = slash ? 0u : absDiff(notes[0], bassTarget);
                    const unsigned score = primary * 256u + secondary;
                    if (!found || bassDistance < bestBassDistance ||
                        (bassDistance == bestBassDistance && (low < bestLow || (low == bestLow && score < bestPrimary)))) {
                        found = true;
                        bestBassDistance = bassDistance;
                        bestLow = low;
                        bestPrimary = score;
                        best = v;
                    }
                }
        }
        if (!found) return 0;
        best.movement = previous.count ? movementCost(previous, best) : 0;
        output = best;
        return 1;
    }
};

} // namespace mpk225
