// PlayAnywhere.h - PLAY ANYWHERE: the play pad's two note rows play while another window has the
// keyboard. The pure core (no Windows headers, no I/O): what the low-level keyboard hook keeps from
// Windows, what it hands to Leia, and how Leia notices that Windows has taken the hook away.
//
// Design: docs\QWERTY_MODE_DESIGN.md (the play pad) and docs\PC_CHORDS_GUIDE.md (PLAY ANYWHERE).
//
// While PLAY ANYWHERE is on, Leia installs a WH_KEYBOARD_LL hook. For every key the hook asks
// PlayAnywhere::decide() and does what it says:
//   swallow  keep the key from the window in front (the note rows and numpad - / +, nothing else);
//   post     hand the key to Leia's window, which plays it through QwertyKeys like the pad does.
// Everything else passes untouched: Escape, the arrows, Enter, Ctrl/Alt/Windows combinations, the
// toggle key, keys typed by software (injected), every key while one of Leia's own windows is in front
// (the pad plays them itself, the main window types preset names), and every key while PLAY ANYWHERE
// is off (then there is no hook at all). The panic keys pass to the window in front and are also handed to Leia, so
// Pause or Escape stops every note wherever the keyboard is.
//
// Stuck notes: a swallowed key-down always has its key-up swallowed and handed over too, even if a
// modifier went down in between, so a note never outlives its key. Turning PLAY ANYWHERE off, losing
// the hook or closing Leia sends a note-off for every note still sounding (the window's job).
//
// Losing the hook: Windows silently removes a low-level hook that answers too slowly. HookWitness
// compares what the hook saw with what raw input saw: a note-row key-down that raw input reports but
// the hook never did means the hook is gone.
#pragma once

#include <cstdint>
#include <cstring>
#include <string>

#include "QwertyKeys.h"

namespace mpk225 {

// The key that turns PLAY ANYWHERE on and off from any window (leia.ini keysarm=). Scroll Lock is the
// default because no program needs it and its lamp can show the state. F8 and F9 for keyboards
// without Scroll Lock; NONE leaves only MENU, the tray and the pad.
struct AnywhereToggleName {
    const char* name;   // leia.ini
    const char* label;  // MENU
    uint8_t vk;
};
inline constexpr AnywhereToggleName kAnywhereToggles[] = {
    {"scrolllock", "SCROLL LOCK", vk::kScroll}, {"f8", "F8", 0x77}, {"f9", "F9", 0x78}, {"none", "NONE", 0}};
inline constexpr int kAnywhereToggleCount = 4;
inline int anywhereToggleIndex(uint8_t code) {
    for (int i = 0; i < kAnywhereToggleCount; ++i)
        if (kAnywhereToggles[i].vk == code) return i;
    return 0;
}
// Name -> code; false (code untouched) if the name is not offered.
inline bool anywhereToggleFromName(const std::string& name, uint8_t& code) {
    for (const AnywhereToggleName& t : kAnywhereToggles)
        if (name == t.name) { code = t.vk; return true; }
    return false;
}

// What the pad does while PLAY ANYWHERE is on (leia.ini keysanywhere=): shrink to a thin strip
// (on/off, octave, chord) or hide until it is off again.
enum class AnywhereForm : uint8_t { Strip, Hide };
inline const char* anywhereFormName(AnywhereForm f) { return f == AnywhereForm::Hide ? "hide" : "strip"; }
inline const char* anywhereFormLabel(AnywhereForm f) { return f == AnywhereForm::Hide ? "HIDE" : "STRIP"; }
inline bool anywhereFormFromName(const std::string& name, AnywhereForm& f) {
    if (name == "strip") { f = AnywhereForm::Strip; return true; }
    if (name == "hide") { f = AnywhereForm::Hide; return true; }
    return false;
}

// One key as the hook sees it (KBDLLHOOKSTRUCT plus the modifier state).
struct AnywhereKey {
    uint8_t vkey = 0;
    uint8_t scan = 0;
    bool extended = false;  // LLKHF_EXTENDED
    bool up = false;        // LLKHF_UP
    bool injected = false;  // LLKHF_INJECTED: typed by software, never Leia's
    bool mods = false;      // Ctrl, Alt or a Windows key held (Shift is the accent, not a modifier here)
    bool own = false;       // one of Leia's windows is in front: it takes its keys itself (the pad plays them)
};

struct AnywhereVerdict {
    bool swallow = false;  // keep the key from the window in front
    bool post = false;     // hand it to Leia
};

inline int anywhereIndex(uint8_t scan, bool extended) { return (scan & 0x7F) | (extended ? 0x80 : 0); }

// A key the hook may keep: a note-row key or numpad - / + (the octave).
inline bool anywhereCandidate(uint8_t vkey, uint8_t scan, bool extended) {
    return QwertyKeys::offsetOf(scan, extended) >= 0 || vkey == vk::kSubtract || vkey == vk::kAdd;
}

struct PlayAnywhere {
    bool armed = false;
    uint8_t toggleKey = vk::kScroll;  // never kept, never handed over
    uint8_t panicKey = vk::kPause;    // copies of QwertyKeys' panic keys
    uint8_t panicKey2 = vk::kEscape;
    enum : uint8_t { kFree = 0, kKept = 1, kPanicDown = 2 };
    uint8_t state[256]{};  // per physical key (anywhereIndex): kept down, or a panic key down

    void arm() { armed = true; }
    // Off: the hook goes, so nothing here is waiting for a key-up any more (the window ends the notes).
    void disarm() {
        armed = false;
        std::memset(state, 0, sizeof(state));
    }
    unsigned keptCount() const {
        unsigned c = 0;
        for (uint8_t s : state) c += s == kKept;
        return c;
    }

    AnywhereVerdict decide(const AnywhereKey& k) {
        AnywhereVerdict v;
        uint8_t& s = state[anywhereIndex(k.scan, k.extended)];
        if (k.up) {
            // The key-up of a kept key-down is kept and handed over whatever happened since.
            if (s == kKept) { v.swallow = true; v.post = true; }
            s = kFree;
            return v;
        }
        if (s == kKept) { v.swallow = true; return v; }  // autorepeat: kept, nothing new for Leia
        if (!armed || k.injected || k.own || k.vkey == 0 || k.vkey == toggleKey) return v;
        if (k.vkey == panicKey || k.vkey == panicKey2) {  // passes, and stops the notes once per press
            if (s != kPanicDown) { s = kPanicDown; v.post = true; }
            return v;
        }
        if (k.mods || !anywhereCandidate(k.vkey, k.scan, k.extended)) return v;
        s = kKept;
        v.swallow = true;
        v.post = true;
        return v;
    }
};

// Notices that Windows removed the hook. The hook counts every real (not injected) key-down of a
// candidate key it sees, kept or not; raw input counts the same keys. While the hook lives it sees at
// least what raw input sees (Windows may or may not show raw input the keys the hook keeps). Once the
// hook is gone raw input runs ahead: a key whose raw count stays ahead for kGraceMs is the sign.
struct HookWitness {
    static constexpr uint32_t kGraceMs = 200;
    uint32_t hook[256]{}, raw[256]{};
    uint32_t last[256]{};  // time of the last event for the key, either side

    void reset() {
        std::memset(hook, 0, sizeof(hook));
        std::memset(raw, 0, sizeof(raw));
        std::memset(last, 0, sizeof(last));
    }
    void onHook(int i, uint32_t ms) { ++hook[i & 0xFF]; last[i & 0xFF] = ms; }
    void onRaw(int i, uint32_t ms) { ++raw[i & 0xFF]; last[i & 0xFF] = ms; }
    // Called from a timer. True: the hook is gone. A key quiet for the grace time with the hook ahead
    // is levelled, so the count starts fresh if raw input does not see kept keys.
    bool lost(uint32_t ms) {
        for (int i = 0; i < 256; ++i) {
            if (ms - last[i] < kGraceMs) continue;
            if (raw[i] > hook[i]) return true;
            raw[i] = hook[i];
        }
        return false;
    }
};

}  // namespace mpk225
