// What the Leia window shows, worked out from the chord router (no Windows code).
// Used by tools/leia_app_win.cpp and checked by tests/test_chords_gui.cpp.
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "ChordFunctionLabel.h"
#include "PcChordRouter.h"

namespace chordsgui {

using namespace mpk225;  // the shared chord engine keeps its old namespace (see DESIGN.md)

// One of the twelve note tiles. Strings are UTF-8.
struct Tile {
    std::string note, chord, numeral;
    bool inScale = false, custom = false;
    bool operator==(const Tile& o) const {
        return note == o.note && chord == o.chord && numeral == o.numeral && inScale == o.inScale &&
               custom == o.custom;
    }
    bool operator!=(const Tile& o) const { return !(*this == o); }
};

// One line of the chord list.
struct Row {
    bool header = false;
    std::string name, numeral, purpose, tag;
    int value = -1;  // SMART: list index; FREE: family * 64 + shape; header: -1
    bool current = false;
    std::string tones;
    bool isDefault = false;
};

inline std::string shortNumeral(const std::string& numeral) {
    const size_t comma = numeral.find(',');
    return comma == std::string::npos ? numeral : numeral.substr(0, comma);
}

// A pitch class spelled in the router's key (E major: G#, not Ab).
inline std::string pcName(const ChordRouter& r, unsigned pc) { return r.keySpeller().text(pc).c_str(); }

// Chord that note `pc` plays in the current mode.
inline Tile computeTile(ChordRouter& r, uint8_t pc) {
    Tile t;
    const SmartChordSettings& s = r.map.settings();
    t.inScale = ((SmartChordMap::scaleMask(s) >> pc) & 1u) != 0;
    std::string note = pcName(r, pc);
    char name[48] = "";
    if (r.mode == ChordPlayMode::Free) {
        const uint8_t root = static_cast<uint8_t>(r.freeKey(static_cast<uint8_t>(60u + pc)) % 12u);
        const ChordType type = ChordFamilies::shape(r.family, r.shape);
        formatChordName(name, sizeof(name), root, type, root, r.keySpeller());
        t.numeral = function_detail::chordNumeral(s, root, type);
        if (root != pc) note += std::string(" > ") + pcName(r, root);
    } else {
        SmartChordMap::Selection sel;
        if (r.map.select(pc, sel)) {
            formatCandidateName(name, sizeof(name), s.tonic, s.scale, sel.chord);
            t.numeral = shortNumeral(describeFunction(s, sel.chord).numeral);
            t.custom = sel.custom;
            if (sel.key != pc) note += std::string(" > ") + pcName(r, sel.key);
        } else {
            std::snprintf(name, sizeof(name), "-");
        }
    }
    t.note = note;
    t.chord = std::string(name) + (t.custom ? " *" : "");
    return t;
}

// Pitch classes from Leia's actual compact chord definition, in bass-first order.
// Keep the chord's enharmonic spelling; octave doubling is shown in the live
// output, not repeated in the pitch-class list.
inline std::string chordToneText(uint8_t root, uint8_t bass, ChordType type, const NoteSpeller& sp) {
    std::string out;
    uint16_t seen=0;
    auto add=[&](unsigned p){
        p%=12;
        if(seen&(1u<<p))return;
        seen|=static_cast<uint16_t>(1u<<p);
        if(!out.empty())out+=' ';
        out+=sp.text(p).c_str();
    };
    if(bass!=root)add(bass);
    const auto& def=kChords[static_cast<unsigned>(type)];
    for(unsigned i=0;i<def.count;++i)add(root+def.semitone[i]);
    return out;
}
// The list of chords note `pc` can play, grouped, with its configured choice marked.
inline std::vector<Row> computeRows(ChordRouter& r, uint8_t pc, std::string& title) {
    std::vector<Row> rows;
    const SmartChordSettings& s = r.map.settings();
    const std::string note = pcName(r, pc);
    char name[48];
    if (r.mode == ChordPlayMode::Free) {
        const uint8_t root = static_cast<uint8_t>(r.freeKey(static_cast<uint8_t>(60u + pc)) % 12u);
        title = "FREE: every key plays the shape picked here, built on its own note (shown on " +
                pcName(r, root) + "). Click a shape to use it.";
        for (unsigned f = 0; f < static_cast<unsigned>(ChordFamily::Count); ++f) {
            Row h;
            h.header = true;
            h.name = kChordFamilyNames[f];
            rows.push_back(h);
            const unsigned n = ChordFamilies::size(static_cast<ChordFamily>(f));
            for (unsigned i = 0; i < n; ++i) {
                const ChordType type = ChordFamilies::shape(static_cast<ChordFamily>(f), i);
                Row row;
                formatChordName(name, sizeof(name), root, type, root, r.keySpeller());
                row.name = name;
                row.tones = chordToneText(root,root,type,chordSpeller(r.keySpeller(),r.keySpeller().of(root),type));
                row.numeral = function_detail::chordNumeral(s, root, type);
                row.value = static_cast<int>(f * 64u + i);
                row.current = static_cast<unsigned>(r.family) == f && r.shape == i;
                if (row.current) row.tag = r.bypass ? "configured" : "playing";
                rows.push_back(row);
            }
        }
        return rows;
    }
    SmartChordMap::Selection sel;
    if (!r.map.select(pc, sel)) {
        title = "No chords for " + note + " in this scale.";
        return rows;
    }
    const size_t n = r.map.listSize();
    const std::vector<ChordCandidate> list(r.map.list(), r.map.list() + n);
    const size_t def = SmartChordMap::defaultIndex(s, sel.key, list.data(), n);
    std::string t = "Chords for " + note;
    if (sel.key != pc) t += std::string(" (outside the scale, so it plays ") + pcName(r, sel.key) + "'s list)";
    t += r.mode == ChordPlayMode::Sketch && !r.bypass ? ": choose or drag a chord into SKETCH." : ": click one to make it " + note + "'s chord.";
    title = t;
    static const CandidateKind kOrder[] = {CandidateKind::Root, CandidateKind::Slash, CandidateKind::Lead,
                                           CandidateKind::Spice, CandidateKind::Other};
    static const char* const kHeaders[] = {"Main: chords built on this note",
                                           "Bass: other chords with this note in the bass", "",
                                           "Outside chords", "Other: outside the key"};
    auto addRow = [&](size_t i, const ChordFunctionText& f) {
        Row row;
        formatCandidateName(name, sizeof(name), s.tonic, s.scale, list[i]);
        row.name = name;
        row.numeral = f.numeral;
        row.purpose = f.purpose;
        row.value = static_cast<int>(i);
        row.tones = chordToneText(list[i].root,list[i].bass,list[i].type,candidateSpeller(r.keySpeller(),s.scale,list[i]));
        row.isDefault = i == def;
        row.current = i == sel.index;
        if (row.current && i == def) row.tag = r.bypass ? "configured (default)" : r.mode == ChordPlayMode::Sketch ? "selected (default)" : "playing (default)";
        else if (row.current) row.tag = r.bypass ? "configured" : r.mode == ChordPlayMode::Sketch ? "selected" : "playing";
        else if (i == def) row.tag = "default";
        rows.push_back(row);
    };
    for (unsigned g = 0; g < 5; ++g) {
        if (kOrder[g] == CandidateKind::Lead) {
            // Lead chords keep their own labels even when the same chord already sits in
            // another group (the list holds each chord once).
            ChordCandidate lead[8];
            const size_t nl = SmartChordMap::leadChords(s, sel.key, lead, 8);
            bool anyLead = false;
            for (size_t k = 0; k < nl; ++k) {
                const uint16_t m = SmartHarmony::voicingMask(lead[k].root, lead[k].type);
                for (size_t i = 0; i < n; ++i) {
                    if (list[i].bass != lead[k].bass || SmartHarmony::voicingMask(list[i].root, list[i].type) != m)
                        continue;
                    if (!anyLead) {
                        const uint8_t x = SmartChordMap::leadTargetPc(s);
                        Row h;
                        h.header = true;
                        h.name = "Lead to " + function_detail::targetNumeral(s, x) + " (" +
                                 function_detail::targetChordName(s, x) + "): its secondary dominants and approach chords";
                        rows.push_back(h);
                        anyLead = true;
                    }
                    addRow(i, describeFunction(s, lead[k]));
                    break;
                }
            }
            continue;
        }
        bool any = false;
        for (size_t i = 0; i < n; ++i) {
            if (listedKind(s, list[i]) != kOrder[g]) continue;
            if (!any) {
                Row h;
                h.header = true;
                h.name = kHeaders[g];
                rows.push_back(h);
                any = true;
            }
            addRow(i, describeFunction(s, list[i]));
        }
    }
    return rows;
}

// Apply a list click. Returns false for a header or a stale value.
inline bool applyRow(ChordRouter& r, uint8_t pc, const Row& row) {
    if (row.header || row.value < 0) return false;
    if (r.mode == ChordPlayMode::Free) {
        const unsigned f = static_cast<unsigned>(row.value) / 64u, i = static_cast<unsigned>(row.value) % 64u;
        if (f >= static_cast<unsigned>(ChordFamily::Count) || i >= ChordFamilies::size(static_cast<ChordFamily>(f)))
            return false;
        r.family = static_cast<ChordFamily>(f);
        r.shape = i;
        r.previous = VoicedChord{};
        r.note(std::string("FREE shape: ") + row.name);
        return true;
    }
    if (!chooseCandidate(r, pc, static_cast<size_t>(row.value))) return false;
    // A pinned key keeps its pin: the list choice reaches only the keys of this note that are not pinned.
    std::string kept;
    for (unsigned key = 0; key < 128; ++key)
        if (r.pins.pinned(static_cast<uint8_t>(key)) && r.targetKey(static_cast<uint8_t>(key)) % 12u == pc) kept += (kept.empty() ? "" : ", ") + r.keyName(static_cast<uint8_t>(key));
    r.note(pcName(r, pc) + " now plays " + row.name + (kept.empty() ? "" : " (pinned, unchanged: " + kept + ")"));
    return true;
}

// 0 = OFF, 1 = SMART, 2 = FREE (also the icon index).
inline int modeIndex(const ChordRouter& r) { return r.bypass ? 0 : r.mode == ChordPlayMode::Sketch ? 3 : r.mode == ChordPlayMode::Free ? 2 : 1; }

inline const char* modeText(const ChordRouter& r) {
    static const char* const kNames[] = {"OFF", "SMART", "FREE", "SKETCH"};
    return kNames[modeIndex(r)];
}

// The play pad's mode readout, e.g. "SMART C MAJOR" (OFF and FREE name only the mode: no key applies).
inline std::string modeReadout(const ChordRouter& r) {
    std::string s = modeText(r);
    if (modeIndex(r) != 1) return s;
    std::string scale = kScaleLongNames[static_cast<unsigned>(r.map.settings().scale)];
    for (char& ch : scale) if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    return s + " " + pcName(r, r.map.settings().tonic) + " " + scale;  // the tonic keeps its case: Bb, not BB
}

inline std::string trayTip(const ChordRouter& r, bool inputOk, bool outputOk) {
    std::string t = std::string("Leia: ") + modeText(r) + ", " + pcName(r, r.map.settings().tonic) + " " +
                    kScaleLongNames[static_cast<unsigned>(r.map.settings().scale)];
    if (!inputOk) t += " (keyboard not connected)";
    else if (!outputOk) t += " (output port missing)";
    return t.size() > 120 ? t.substr(0, 120) : t;
}

// ---- MIDI learn: CHORD SELECT and the seven buttons -----------------------------
// The router holds what is learned: CHORD SELECT is controls.knobs[0] (CC number, -1 = none) and
// controls.knobChannel; the buttons (PIN LAST, UNDO PIN, STORE, NEXT, PREVIOUS, PAGE <, PAGE >) are
// actions (MidiLearn.h). The window adds the learn step, the choice of which one LEARN and CLEAR act on
// (PEDAL OR KNOB FOR), and a name.
//   learning: LEARN was pressed, so the next control that moves (any CC 0-119, any channel; for a
//             button also a key or pad pressed) is taken for the chosen target.
//   awaitK5:  the default for CHORD SELECT. The user wants K5, whose CC is not known, so the first move
//             of a knob that is not K1-K4, the mod wheel, sustain or another standard controller is
//             taken as K5. Only while the keyboard input is an MPK225 (k5Port): on any other keyboard
//             nothing is taken unless the user presses LEARN.
struct KnobLearn {
    bool learning = false;
    bool awaitK5 = true;
    bool k5Port = true;  // the open keyboard input is an MPK225 (set by the app on each rescan; not saved)
    std::string name;  // "K5" once learned through awaitK5; empty otherwise
    LearnTarget target = LearnTarget::ChordSelect;  // what LEARN and CLEAR act on (not saved)
};

// K1-K4: the CCs of the chord knob's K1-K4 choices (kChordKnobCc), CC 7, 8, 14 and 15 on channel 1.
inline constexpr int kStockKnobCc[4] = {7, 8, 14, 15};

inline bool knobWanted(const ChordRouter& r, const KnobLearn& k) {
    return k.learning || (k.awaitK5 && k.k5Port && r.controls.knobs[0] < 0);
}

// CCs never taken as K5 while waiting: K1-K4, bank select, mod wheel, data entry, volume/pan family,
// sustain and pedals, (N)RPN, channel mode messages.
inline bool k5Candidate(uint8_t channel, uint8_t cc) {
    if (channel == 0)
        for (int s : kStockKnobCc)
            if (cc == s) return false;
    static const uint8_t kNever[] = {0, 1, 2, 4, 6, 7, 10, 11, 32, 38, 64, 65, 66, 67, 68, 69, 96, 97, 98, 99, 100, 101};
    for (uint8_t n : kNever)
        if (cc == n) return false;
    return cc < 120;
}

inline bool isActionCc(const ChordRouter& r, uint8_t channel, uint8_t cc) {
    return r.actions.find(channel, cc, false) != LearnTarget::ChordSelect;
}
// Gives a button target its control (a CC, or a key / pad when note is set). One control does one job:
// any other button that had it loses it, and so does CHORD SELECT.
inline void learnButton(ChordRouter& r, KnobLearn& k, uint8_t channel, uint8_t number, bool note) {
    for (int i = 0; i < kLearnButtons; ++i) {
        LearnedCc& c = r.actions.of(MidiActions::target(i));
        if (note ? c.isNote(channel, number) : c.is(channel, number)) c.clear();
    }
    LearnedCc& mine = r.actions.of(k.target);
    mine.cc = number;
    mine.channel = channel;
    mine.note = note;
    r.learnedSeen[static_cast<int>(k.target)] = -1;
    if (!note && r.controls.knobs[0] == number && r.controls.knobChannel == channel) {
        for (int& n : r.controls.knobs) n = -1;
        k.name.clear();
        k.awaitK5 = false;
    }
    r.actions.releaseAll();
    k.learning = false;
}
// Offer a note on (channel 0-15, velocity above 0) to the learn step: taken only while LEARN waits for
// one of the buttons. CHORD SELECT steps by travel, so it learns only a CC.
inline bool knobLearnNote(ChordRouter& r, KnobLearn& k, uint8_t channel, uint8_t note) {
    if (!k.learning || k.target == LearnTarget::ChordSelect || channel > 15 || note > 127) return false;
    learnButton(r, k, channel, note, true);
    return true;
}
// CHORD SELECT starts again from nothing: a new control may be a knob or a switch pedal.
inline void resetSelectTravel(ChordRouter& r) {
    r.selectPedal.reset();
    r.knobLast[0] = -1;
    r.knobTravel[0] = 0;
    r.knobRel[0] = 0;
    r.learnedSeen[0] = -1;
}

// Offer a CC message (channel 0-15) to the learn step. Returns true when it was taken. One control
// does one job: learning it for one target removes it from the other two.
inline bool knobLearnCc(ChordRouter& r, KnobLearn& k, uint8_t channel, uint8_t cc) {
    if (!knobWanted(r, k) || channel > 15 || cc > 127) return false;
    if (k.learning) {
        if (!learnableCc(cc)) return false;
        if (k.target != LearnTarget::ChordSelect) {
            learnButton(r, k, channel, cc, false);
            return true;
        }
        k.name.clear();
    } else {
        if (!k5Candidate(channel, cc) || isActionCc(r, channel, cc)) return false;
        k.name = "K5";
    }
    for (int i = 0; i < kLearnButtons; ++i)
        if (r.actions.of(MidiActions::target(i)).is(channel, cc)) r.actions.of(MidiActions::target(i)).clear();
    for (int& n : r.controls.knobs) n = -1;
    r.controls.knobs[0] = cc;
    r.controls.knobChannel = channel;
    resetSelectTravel(r);
    k.learning = false;
    k.awaitK5 = false;
    return true;
}

inline void knobStartLearn(KnobLearn& k) { k.learning = true; }

inline void knobClear(ChordRouter& r, KnobLearn& k) {
    for (int& n : r.controls.knobs) n = -1;
    r.controls.knobChannel = 0;
    resetSelectTravel(r);
    k.learning = false;
    k.awaitK5 = false;
    k.name.clear();
}
// CLEAR for the chosen target.
inline void learnClear(ChordRouter& r, KnobLearn& k) {
    if (k.target == LearnTarget::ChordSelect) return knobClear(r, k);
    r.actions.of(k.target).clear();
    k.learning = false;
}

// Plain text for CHORD SELECT: "K5 (CC 16, ch 1)", "CC 16 ch 1", "K5: turn it once to learn", "None".
inline std::string knobText(const ChordRouter& r, const KnobLearn& k) {
    if (k.learning && k.target == LearnTarget::ChordSelect) return "Learning: move a control";
    const int cc = r.controls.knobs[0];
    if (cc < 0) return k.awaitK5 && k.k5Port ? "K5: turn it once to learn" : "None";
    const unsigned ch = r.controls.knobChannel + 1u;
    std::string name = k.name;
    if (name.empty() && r.controls.knobChannel == 0)
        for (int i = 0; i < 4; ++i)
            if (kStockKnobCc[i] == cc) name = "K" + std::to_string(i + 1);
    if (name.empty()) return "CC " + std::to_string(cc) + " ch " + std::to_string(ch);
    return name + " (CC " + std::to_string(cc) + ", ch " + std::to_string(ch) + ")";
}

// Short form of CHORD SELECT for the one-cell MIDI readout (at most 12 characters, before the value):
// "K5", "CC 16 CH 1", "TURN K5", "LEARNING", "NONE".
inline std::string knobShortText(const ChordRouter& r, const KnobLearn& k) {
    if (k.learning && k.target == LearnTarget::ChordSelect) return "LEARNING";
    const int cc = r.controls.knobs[0];
    if (cc < 0) return k.awaitK5 && k.k5Port ? "TURN K5" : "NONE";
    std::string name = k.name;
    if (name.empty() && r.controls.knobChannel == 0)
        for (int i = 0; i < 4; ++i)
            if (kStockKnobCc[i] == cc) name = "K" + std::to_string(i + 1);
    if (name.empty()) return "CC " + std::to_string(cc) + " CH " + std::to_string(r.controls.knobChannel + 1u);
    for (char& ch : name)
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    return name;
}

// Whether the chosen target has a control and is not learning one.
inline bool learnHasControl(const ChordRouter& r, const KnobLearn& k) {
    if (k.learning) return false;
    if (k.target == LearnTarget::ChordSelect) return r.controls.knobs[0] >= 0;
    return r.actions.of(k.target).valid();
}
// The same two texts for the chosen target: "CHORD SELECT: K5 (CC 16, ch 1), last value 100" for the
// FOCUS line, the short form ("CC 64 CH 1 =127", "LEARNING", "NONE", "OFF: PASSES") for the readout.
// The last value shows the control arriving. In OFF every control passes through to the output,
// except CHORDS ON/OFF, which remains active; both texts distinguish it.
inline std::string learnText(const ChordRouter& r, const KnobLearn& k) {
    const std::string t = learnTargetName(k.target);
    std::string s = k.target == LearnTarget::ChordSelect
                        ? knobText(r, k)
                        : (k.learning ? std::string("Learning: move a control or press a pad or key")
                                      : r.actions.of(k.target).text());
    if (learnHasControl(r, k)) {
        const int seen = r.learnedSeen[static_cast<int>(k.target)];
        if (r.bypass) s += k.target == LearnTarget::ChordToggle
            ? ". Chords are OFF; this control still toggles chords"
            : ". Chords are OFF, so this control goes straight to the output";
        else if (seen >= 0) s += ", last value " + std::to_string(seen);
    }
    return t + ": " + s;
}
inline std::string learnShortText(const ChordRouter& r, const KnobLearn& k) {
    std::string s;
    if (k.target == LearnTarget::ChordSelect) s = knobShortText(r, k);
    else if (k.learning) s = "LEARNING";
    else {
        const LearnedCc& c = r.actions.of(k.target);
        s = c.valid() ? std::string(c.note ? "NOTE " : "CC ") + std::to_string(c.cc) + " CH " + std::to_string(c.channel + 1u)
                      : std::string("NONE");
    }
    if (learnHasControl(r, k)) {
        const int seen = r.learnedSeen[static_cast<int>(k.target)];
        if (r.bypass) return k.target == LearnTarget::ChordToggle ? "OFF: TOGGLES" : "OFF: PASSES";
        if (seen >= 0) s += " =" + std::to_string(seen);
    }
    return s;
}

inline constexpr const char* kLayoutNames[] = {"All keys play their own note", "White keys play the scale"};
inline constexpr const char* kLayoutShort[] = {"ALL KEYS", "WHITE KEYS"};

}  // namespace chordsgui
