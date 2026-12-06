// MidiLearn.h - the MIDI controls the user teaches the chord app, besides the keys.
//
// Nine jobs can be learned, CHORD SELECT from any knob, slider, lever, wheel or pedal that sends a
// control change (CC), the eight buttons from a CC or from a key or pad (note on):
//   CHORD SELECT  steps the last key's chord through its list (the old "chord knob")
//   PIN LAST      pins the newest chord in the Trail to its key (ChordPins.h); keepcc= in the settings
//   UNDO PIN      undoes the last pin change on the newest chord's key
//   STORE         saves what was played last at the end of the saved list (the window's STORE)
//   NEXT, PREVIOUS  play the saved chord after / before the current one
//   PAGE <, PAGE >  show the saved list's page before / after the one in view
//   CHORDS ON/OFF  toggles generation, including while OFF
// Learn takes the next CC that moves (or, for a button, the next key or pad pressed). A learned control
// is used by the app and never passed on to the output (except in OFF, where everything passes
// unchanged except the CHORDS ON/OFF toggle). CC 120-127 are channel-mode messages (all notes off and the like) and cannot be learned.
// The app sends CC = 0 once for a CC it has just learned, so a pedal that was down when it was taken
// does not leave the receiving program's sustain (or whatever that CC does there) on.
//
// The buttons are momentary: a value above 63 is a press, and the control must go back to 63 or below
// before the next press counts. A note on is a press, its note off (or note on at velocity 0) the
// release. A sustain pedal, a button sending CC, a pad or a knob turned past half way all work.
//
// CHORD SELECT and a switch pedal: an ordinary knob or slider steps one chord per eight values of
// travel (ChordRouter::handleKnob). A switch pedal sends only 0 (up) and 127 (down); stepping by travel
// would jump fifteen chords at once. So while a control has sent nothing but 0 and 127, each press
// (127) is one step forward and the release (0) does nothing. The first value between 1 and 126 shows
// it is a knob, and from then on it steps by travel. A knob that sits at an end and is first turned
// from there counts as a switch for that one value, then as a knob.
//
// Settings file lines (never in presets): keepcc=, undocc=, storecc=, nextcc=, prevcc=, pageleftcc= and
// pagerightcc=, each <cc>,<channel 1-16>, n<note>,<channel 1-16> for a key or pad, or none. A missing line
// means not learned, so an older settings file loads as before. CHORD SELECT keeps its existing knobs=
// and knobchannel= lines.
#pragma once

#include <cstdint>
#include <string>

enum class LearnTarget : uint8_t { ChordSelect, KeepLast, UndoPin, Store, Next, Previous, PageLeft, PageRight, ChordToggle, Count };
inline constexpr int kLearnTargets = static_cast<int>(LearnTarget::Count);
inline constexpr int kLearnButtons = kLearnTargets - 1;  // all but CHORD SELECT

inline const char* learnTargetName(LearnTarget t) {
    switch (t) {
        case LearnTarget::ChordSelect: return "CHORD SELECT";
        case LearnTarget::KeepLast: return "ASSIGN TO KEY";
        case LearnTarget::UndoPin: return "UNDO";
        case LearnTarget::Store: return "ADD TO SKETCH";
        case LearnTarget::Next: return "PLAY NEXT";
        case LearnTarget::Previous: return "PLAY PREVIOUS";
        case LearnTarget::PageLeft: return "PAGE <";
        case LearnTarget::PageRight: return "PAGE >";
        case LearnTarget::ChordToggle: return "CHORDS ON/OFF";
        default: return "";
    }
}
// The settings file key of a button target ("keepcc" ...), "" for CHORD SELECT.
inline const char* learnTargetKey(LearnTarget t) {
    switch (t) {
        case LearnTarget::KeepLast: return "keepcc";
        case LearnTarget::UndoPin: return "undocc";
        case LearnTarget::Store: return "storecc";
        case LearnTarget::Next: return "nextcc";
        case LearnTarget::Previous: return "prevcc";
        case LearnTarget::PageLeft: return "pageleftcc";
        case LearnTarget::PageRight: return "pagerightcc";
        case LearnTarget::ChordToggle: return "chordtogglecc";
        default: return "";
    }
}

inline bool learnableCc(int cc) { return cc >= 0 && cc < 120; }

// A learned control: a CC (0-119) or, with note set, a key or pad (note 0-127).
struct LearnedCc {
    int cc = -1;          // -1 = not learned; the CC number, or the note number when note is set
    uint8_t channel = 0;  // 0-based
    bool note = false;
    bool valid() const { return (note ? cc >= 0 && cc < 128 : learnableCc(cc)) && channel < 16; }
    bool is(uint8_t ch, uint8_t number) const { return valid() && !note && channel == ch && cc == number; }
    bool isNote(uint8_t ch, uint8_t number) const { return valid() && note && channel == ch && cc == number; }
    void clear() { cc = -1; channel = 0; note = false; }
    // "CC 64 ch 1", "Note 36 ch 10", or "None".
    std::string text() const {
        if (!valid()) return "None";
        return std::string(note ? "Note " : "CC ") + std::to_string(cc) + " ch " + std::to_string(channel + 1u);
    }
    std::string iniValue() const {
        return valid() ? (note ? "n" : "") + std::to_string(cc) + "," + std::to_string(channel + 1u) : "none";
    }
    // "<cc>,<channel 1-16>", "n<note>,<channel 1-16>" or "none".
    bool parse(const std::string& value) {
        if (value == "none") { clear(); return true; }
        const bool isN = !value.empty() && value[0] == 'n';
        const std::string v = isN ? value.substr(1) : value;
        const size_t comma = v.find(',');
        if (comma == std::string::npos || comma == 0 || comma + 1 >= v.size() || comma > 3 || v.size() - comma > 3)
            return false;
        int n = 0, ch = 0;
        for (size_t i = 0; i < comma; ++i) {
            if (v[i] < '0' || v[i] > '9') return false;
            n = n * 10 + (v[i] - '0');
        }
        for (size_t i = comma + 1; i < v.size(); ++i) {
            if (v[i] < '0' || v[i] > '9') return false;
            ch = ch * 10 + (v[i] - '0');
        }
        if ((isN ? n > 127 : !learnableCc(n)) || ch < 1 || ch > 16) return false;
        cc = n;
        channel = static_cast<uint8_t>(ch - 1);
        note = isN;
        return true;
    }
};

// A learned control used as a button.
struct MomentaryCc {
    LearnedCc cc;
    bool down = false;
    // True once per press: the value went above 63 after being 63 or below (or after nothing).
    bool press(uint8_t value) {
        const bool was = down;
        down = value > 63;
        return down && !was;
    }
};

// Tells a switch pedal (only 0 and 127) from a knob, for CHORD SELECT.
struct SwitchPedal {
    bool onlyEnds = true;  // nothing but 0 and 127 seen so far
    bool down = false;
    // Returns true if the value was handled as a switch; step is then +1 (press) or 0 (release).
    // Returns false once the control has shown it is a knob: the caller steps by travel.
    bool feed(uint8_t value, int& step) {
        step = 0;
        if (!onlyEnds) return false;
        if (value != 0 && value != 127) {
            onlyEnds = false;
            return false;
        }
        const bool was = down;
        down = value == 127;
        if (down && !was) step = 1;
        return true;
    }
    void reset() { onlyEnds = true; down = false; }
};

// The eight buttons, as learned. PIN LAST and UNDO PIN run in the router; the other five are the saved
// list's, which the app runs (ChordRouter::takeListPresses).
struct MidiActions {
    MomentaryCc keep, undo, store, next, prev, pageLeft, pageRight, chordToggle;
    MomentaryCc& button(LearnTarget t) {
        switch (t) {
            case LearnTarget::UndoPin: return undo;
            case LearnTarget::Store: return store;
            case LearnTarget::Next: return next;
            case LearnTarget::Previous: return prev;
            case LearnTarget::PageLeft: return pageLeft;
            case LearnTarget::PageRight: return pageRight;
            case LearnTarget::ChordToggle: return chordToggle;
            default: return keep;
        }
    }
    const MomentaryCc& button(LearnTarget t) const { return const_cast<MidiActions*>(this)->button(t); }
    LearnedCc& of(LearnTarget t) { return button(t).cc; }
    const LearnedCc& of(LearnTarget t) const { return button(t).cc; }
    static LearnTarget target(int i) { return static_cast<LearnTarget>(i + 1); }  // i = 0 .. kLearnButtons-1
    // The button target a CC (note false) or a key (note true) is learned for, or ChordSelect for none.
    LearnTarget find(uint8_t ch, uint8_t number, bool isNote) const {
        for (int i = 0; i < kLearnButtons; ++i) {
            const LearnedCc& c = of(target(i));
            if (isNote ? c.isNote(ch, number) : c.is(ch, number)) return target(i);
        }
        return LearnTarget::ChordSelect;
    }
    void releaseAll() {
        for (int i = 0; i < kLearnButtons; ++i) button(target(i)).down = false;
    }
};
