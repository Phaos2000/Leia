// MidiLearn.h - the MIDI controls the user teaches the chord app, besides the keys.
//
// Three controls can be learned, each from any knob, slider, lever, wheel or pedal that sends a
// control change (CC):
//   CHORD SELECT  steps the last key's chord through its list (the old "chord knob")
//   KEEP LAST     pins the newest chord in the Trail to its key (ChordPins.h)
//   UNDO PIN      undoes the last pin change on the newest chord's key
// Learn takes the next CC that moves. A learned CC is used by the app and never passed on to the
// music program (except in OFF, where everything passes unchanged). CC 120-127 are channel-mode
// messages (all notes off and the like) and cannot be learned.
//
// KEEP LAST and UNDO PIN are momentary: a value above 63 is a press, and the control must go back to
// 63 or below before the next press counts. A sustain pedal, a button sending CC or a knob turned past
// half way all work.
//
// CHORD SELECT and a switch pedal: an ordinary knob or slider steps one chord per eight values of
// travel (ChordRouter::handleKnob). A switch pedal sends only 0 (up) and 127 (down); stepping by travel
// would jump fifteen chords at once. So while a control has sent nothing but 0 and 127, each press
// (127) is one step forward and the release (0) does nothing. The first value between 1 and 126 shows
// it is a knob, and from then on it steps by travel. A knob that sits at an end and is first turned
// from there counts as a switch for that one value, then as a knob.
//
// Settings file lines (never in presets): keepcc=<cc>,<channel 1-16> and undocc=<cc>,<channel 1-16>,
// or =none. CHORD SELECT keeps its existing knobs= and knobchannel= lines.
#pragma once

#include <cstdint>
#include <string>

enum class LearnTarget : uint8_t { ChordSelect, KeepLast, UndoPin, Count };

inline const char* learnTargetName(LearnTarget t) {
    switch (t) {
        case LearnTarget::ChordSelect: return "CHORD SELECT";
        case LearnTarget::KeepLast: return "KEEP LAST";
        case LearnTarget::UndoPin: return "UNDO PIN";
        default: return "";
    }
}

inline bool learnableCc(int cc) { return cc >= 0 && cc < 120; }

struct LearnedCc {
    int cc = -1;          // -1 = not learned
    uint8_t channel = 0;  // 0-based
    bool valid() const { return learnableCc(cc) && channel < 16; }
    bool is(uint8_t ch, uint8_t number) const { return valid() && channel == ch && cc == number; }
    void clear() { cc = -1; channel = 0; }
    // "CC 64 ch 1", or "None".
    std::string text() const {
        return valid() ? "CC " + std::to_string(cc) + " ch " + std::to_string(channel + 1u) : "None";
    }
    std::string iniValue() const {
        return valid() ? std::to_string(cc) + "," + std::to_string(channel + 1u) : "none";
    }
    // "<cc>,<channel 1-16>" or "none".
    bool parse(const std::string& v) {
        if (v == "none") { clear(); return true; }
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
        if (!learnableCc(n) || ch < 1 || ch > 16) return false;
        cc = n;
        channel = static_cast<uint8_t>(ch - 1);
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

// KEEP LAST and UNDO PIN, as learned.
struct MidiActions {
    MomentaryCc keep, undo;
    LearnedCc& of(LearnTarget t) { return t == LearnTarget::KeepLast ? keep.cc : undo.cc; }
    const LearnedCc& of(LearnTarget t) const { return t == LearnTarget::KeepLast ? keep.cc : undo.cc; }
};
