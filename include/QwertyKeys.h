// QwertyKeys.h - playing Leia from the PC keyboard: the pure core (no Windows headers, no I/O).
//
// Design: docs\QWERTY_MODE_DESIGN.md (Step 1, the play pad). Keys count only while Leia's play pad
// window is in front; nothing here listens system-wide. The window feeds every key-down and key-up
// (scan code, extended flag, virtual-key code, repeat flag, Shift) to QwertyKeys::onKey(); out come
// ordinary note-ons and note-offs, which the window sends into the chord router as the PC source on
// the router's input channel, so every chord feature works exactly as from the MIDI keyboard.
//
// Two piano rows by physical position (scan codes, so AZERTY and QWERTZ give the same notes):
//
//   upper octave   2 3   5 6 7   9 0   =        black keys
//                 Q W E R T Y U I O P [ ]       white keys  C D E F G A B C D E F G
//   lower octave   S D   G H J   L ;            black keys
//                 Z X C V B N M , . /           white keys  C D E F G A B C D E
//
// The lower row's C is base(), set by the octave (0-8, default 3 = MIDI note 48). The two rows
// overlap by five notes (lower , . / and L ; equal upper Q W E and 2 3), so one note can be held
// by two keys at once: the note-on goes out with the first and the note-off with the last.
#pragma once

#include <cstdint>
#include <cstring>
#include <string>

namespace mpk225 {

// Virtual-key codes used here (the values of winuser.h's VK_*, kept here so this stays pure).
namespace vk {
inline constexpr uint8_t kBack = 0x08, kReturn = 0x0D, kShift = 0x10, kPause = 0x13, kEscape = 0x1B,
                         kPrior = 0x21, kNext = 0x22, kEnd = 0x23, kHome = 0x24, kLeft = 0x25, kUp = 0x26,
                         kRight = 0x27, kDown = 0x28, kInsert = 0x2D, kDelete = 0x2E, kMultiply = 0x6A,
                         kAdd = 0x6B, kSubtract = 0x6D, kDivide = 0x6F, kF1 = 0x70, kF8 = 0x77, kF9 = 0x78, kF10 = 0x79, kF12 = 0x7B,
                         kScroll = 0x91;
}

// One mapped key: set-1 scan code (none of the mapped keys is extended), the label printed on
// the pad, and the note above base().
struct QwertyKeyCap {
    uint8_t scan;
    char label;
    uint8_t offset;
};

// Lower row (white then black keys), upper row likewise; the pad draws them in this order.
inline constexpr QwertyKeyCap kLowerWhite[] = {{0x2C, 'Z', 0},  {0x2D, 'X', 2},  {0x2E, 'C', 4},  {0x2F, 'V', 5},
                                               {0x30, 'B', 7},  {0x31, 'N', 9},  {0x32, 'M', 11}, {0x33, ',', 12},
                                               {0x34, '.', 14}, {0x35, '/', 16}};
inline constexpr QwertyKeyCap kLowerBlack[] = {{0x1F, 'S', 1},  {0x20, 'D', 3},  {0x22, 'G', 6}, {0x23, 'H', 8},
                                               {0x24, 'J', 10}, {0x26, 'L', 13}, {0x27, ';', 15}};
inline constexpr QwertyKeyCap kUpperWhite[] = {{0x10, 'Q', 12}, {0x11, 'W', 14}, {0x12, 'E', 16}, {0x13, 'R', 17},
                                               {0x14, 'T', 19}, {0x15, 'Y', 21}, {0x16, 'U', 23}, {0x17, 'I', 24},
                                               {0x18, 'O', 26}, {0x19, 'P', 28}, {0x1A, '[', 29}, {0x1B, ']', 31}};
inline constexpr QwertyKeyCap kUpperBlack[] = {{0x03, '2', 13}, {0x04, '3', 15}, {0x06, '5', 18}, {0x07, '6', 20},
                                               {0x08, '7', 22}, {0x0A, '9', 25}, {0x0B, '0', 27}, {0x0D, '=', 30}};

// The panic keys can be renamed in leia.ini (keyspanic=, keyspanic2=). Only keys the pad does not
// use otherwise are offered; "none" (code 0) switches the second one off.
struct QwertyKeyName {
    const char* name;
    uint8_t vk;
};
inline constexpr QwertyKeyName kPanicKeyNames[] = {
    {"none", 0},          {"pause", vk::kPause},   {"escape", vk::kEscape},  // never Scroll Lock (bug 10)
    {"insert", vk::kInsert}, {"delete", vk::kDelete}, {"home", vk::kHome},        {"end", vk::kEnd},
    {"pageup", vk::kPrior}, {"pagedown", vk::kNext}, {"f1", 0x70},              {"f2", 0x71},
    {"f3", 0x72},         {"f4", 0x73},            {"f5", 0x74},                {"f6", 0x75},
    {"f7", 0x76},         {"f8", 0x77},            {"f9", 0x78},                {"f10", 0x79},
    {"f11", 0x7A},        {"f12", 0x7B}};
// Name -> code; false if the name is not offered (code untouched).
inline bool panicKeyFromName(const std::string& name, uint8_t& code) {
    for (const QwertyKeyName& k : kPanicKeyNames)
        if (name == k.name) { code = k.vk; return true; }
    return false;
}
inline const char* panicKeyName(uint8_t code) {
    for (const QwertyKeyName& k : kPanicKeyNames)
        if (k.vk == code) return k.name;
    return "none";
}

// What a key did, so the window knows what to refresh and whether to keep the key from Windows.
enum class QwertyAction : uint8_t {
    None,        // not a pad key: let Windows have it
    Handled,     // a pad key with nothing more to do (a repeat, or a key-up that ended nothing)
    Note,        // one or more note messages went out
    Octave,      // numpad - or +, Page Down or Page Up changed the octave
    Velocity,    // numpad / or * changed the velocity
    SelectDown,  // Down arrow: CHORD SELECT one step back (as turning the learned knob left)
    SelectUp,    // Up arrow: CHORD SELECT one step on
    GroupLeft,   // Left arrow: the list group before (SMART colour, FREE family)
    GroupRight,  // Right arrow: the list group after
    KeepLast,    // Enter
    UndoPin,     // Backspace
    Store,       // Insert (or numpad 0 with Num Lock off): STORE the last chord in the saved list
    UndoList,    // Ctrl+Z: UNDO LIST
    RedoList,    // Ctrl+Y: REDO LIST
    Panic,       // the panic key: all notes off
    ToggleChords, // F10: chords on/off
};

struct QwertyKeyEvent {
    uint8_t scan = 0;     // lParam bits 16-23
    bool extended = false;  // lParam bit 24
    uint8_t vkey = 0;     // wParam
    bool down = true;     // WM_KEYDOWN / WM_SYSKEYDOWN, or a key-up
    bool repeat = false;  // lParam bit 30 on a key-down: Windows already saw the key down
    bool shift = false;   // Shift held: accent velocity
    bool alt = false;     // Alt held (lParam bit 29, not the message type: F10 comes as WM_SYSKEYDOWN too)
    bool ctrl = false;    // Ctrl held: note keys stay silent, so Ctrl+Z is UNDO LIST and never a C
};

struct QwertyKeys {
    static constexpr int kOctaveMin = 0, kOctaveMax = 8, kOctaveDefault = 3;
    static constexpr uint8_t kVelocityDefault = 100, kAccentDefault = 127;
    int octave = kOctaveDefault;
    uint8_t velocity = kVelocityDefault;  // 1-127
    uint8_t accent = kAccentDefault;      // 1-127 with Shift held; 0 = off (Shift plays the normal velocity)
    uint8_t panicKey = vk::kPause;        // virtual-key code; 0 = none
    uint8_t panicKey2 = vk::kEscape;  // a second panic key; Escape is on every laptop
    static constexpr int kVelocityStep = 10;
    // Notes sounding: for each physical key (index = scan | extended << 7) the note it played, or -1.
    // Storing the note means an octave change while a key is down still ends the right note.
    int16_t playing[256];
    uint8_t holders[128]{};  // how many keys hold each note (the rows overlap)
    int lastOffset = -1;     // the last key's offset, for the pad display (-1 = none yet)
    uint8_t lastNote = 0;

    QwertyKeys() { std::memset(playing, 0xFF, sizeof(playing)); }

    int base() const { return 12 * (octave + 1); }
    // The note offset of a physical key, or -1 if the key is not mapped. Numpad / shares scan code
    // 0x35 with / but comes extended: it is not mapped.
    static int offsetOf(uint8_t scan, bool extended) {
        if (extended) return -1;
        for (const QwertyKeyCap& k : kLowerWhite) if (k.scan == scan) return k.offset;
        for (const QwertyKeyCap& k : kLowerBlack) if (k.scan == scan) return k.offset;
        for (const QwertyKeyCap& k : kUpperWhite) if (k.scan == scan) return k.offset;
        for (const QwertyKeyCap& k : kUpperBlack) if (k.scan == scan) return k.offset;
        return -1;
    }
    // The note a key plays now, or -1 (unmapped, or above note 127 in the top octaves).
    int noteOf(uint8_t scan, bool extended) const {
        const int off = offsetOf(scan, extended);
        if (off < 0) return -1;
        const int n = base() + off;
        return n <= 127 ? n : -1;
    }
    bool sounding(uint8_t scan, bool extended) const { return playing[index(scan, extended)] >= 0; }
    unsigned soundingCount() const {
        unsigned c = 0;
        for (int16_t p : playing) c += p >= 0;
        return c;
    }
    bool noteHeld(uint8_t note) const { return note < 128 && holders[note] > 0; }
    bool setOctave(int o) {
        if (o < kOctaveMin) o = kOctaveMin;
        if (o > kOctaveMax) o = kOctaveMax;
        const bool changed = o != octave;
        octave = o;
        return changed;
    }

    // One key event. emit(note, velocity, on) sends a note message (velocity is 0 for note-offs).
    template <typename Emit> QwertyAction onKey(const QwertyKeyEvent& e, Emit&& emit) {
        const int idx = index(e.scan, e.extended);
        if (!e.down) {  // key-up (Alt held or not): ends what this key started, whatever has changed since
            const int16_t n = playing[idx];
            if (n < 0) return offsetOf(e.scan, e.extended) >= 0 ? QwertyAction::Handled : QwertyAction::None;
            playing[idx] = -1;
            if (holders[n] && --holders[n] == 0) emit(static_cast<uint8_t>(n), static_cast<uint8_t>(0), false);
            return QwertyAction::Note;
        }
        // The panic keys come first: they work with Alt or Ctrl held, and F10 (which Windows sends as a
        // system key) is never lost.
        if (e.vkey != 0 && (e.vkey == panicKey || e.vkey == panicKey2))
            return e.repeat ? QwertyAction::Handled : QwertyAction::Panic;
        const int off = offsetOf(e.scan, e.extended);
        if (e.ctrl && !e.alt) {  // Ctrl+Z / Ctrl+Y are the saved list's; every other Ctrl key is Windows' own
            if (e.vkey == 'Z') return e.repeat ? QwertyAction::Handled : QwertyAction::UndoList;
            if (e.vkey == 'Y') return e.repeat ? QwertyAction::Handled : QwertyAction::RedoList;
            return off >= 0 ? QwertyAction::Handled : QwertyAction::None;
        }
        if (off >= 0) {
            // Autorepeat, an Alt combination, or a second key-down with no key-up between: nothing new.
            if (e.repeat || e.alt || playing[idx] >= 0) return QwertyAction::Handled;
            const int n = base() + off;
            if (n > 127) return QwertyAction::Handled;
            playing[idx] = static_cast<int16_t>(n);
            lastOffset = off;
            lastNote = static_cast<uint8_t>(n);
            if (holders[n]++ == 0) emit(static_cast<uint8_t>(n), velocityFor(e.shift), true);
            return QwertyAction::Note;
        }
        if (e.alt) return QwertyAction::None;  // Alt+F4 and the like stay Windows' own
        if (e.vkey == 0) return QwertyAction::None;
        switch (e.vkey) {
            case vk::kSubtract: if (!e.repeat) (void)setOctave(octave - 1); return QwertyAction::Octave;
            case vk::kAdd: if (!e.repeat) (void)setOctave(octave + 1); return QwertyAction::Octave;
            case vk::kNext:  // the Page Down key only: numpad 3 with Num Lock off is a saved-list key
                if (!e.extended) return QwertyAction::None;
                if (!e.repeat) (void)setOctave(octave - 1);
                return QwertyAction::Octave;
            case vk::kPrior:
                if (!e.extended) return QwertyAction::None;
                if (!e.repeat) (void)setOctave(octave + 1);
                return QwertyAction::Octave;
            case vk::kDivide: if (!e.repeat) setVelocity(velocity - kVelocityStep); return QwertyAction::Velocity;
            case vk::kMultiply: if (!e.repeat) setVelocity(velocity + kVelocityStep); return QwertyAction::Velocity;
            case vk::kF10: return e.repeat ? QwertyAction::Handled : QwertyAction::ToggleChords;
            case vk::kInsert: return e.repeat ? QwertyAction::Handled : QwertyAction::Store;
            case vk::kUp: return QwertyAction::SelectUp;     // repeats step on, like turning the knob
            case vk::kDown: return QwertyAction::SelectDown;
            case vk::kLeft: return QwertyAction::GroupLeft;
            case vk::kRight: return QwertyAction::GroupRight;
            case vk::kReturn: return e.repeat ? QwertyAction::Handled : QwertyAction::KeepLast;
            case vk::kBack: return e.repeat ? QwertyAction::Handled : QwertyAction::UndoPin;
            default: return QwertyAction::None;
        }
    }

    void setVelocity(int v) { velocity = static_cast<uint8_t>(v < 1 ? 1 : (v > 127 ? 127 : v)); }

    // Focus lost, PLAY KEYS off, or panic: a note-off for every note sounding, and the set emptied.
    // A later key-up for one of those keys sends nothing; an autorepeat key-down after focus
    // returns comes with the repeat flag and does not retrigger.
    template <typename Emit> unsigned releaseAll(Emit&& emit) {
        unsigned sent = 0;
        for (int i = 0; i < 128; ++i) {
            if (!holders[i]) continue;
            holders[i] = 0;
            emit(static_cast<uint8_t>(i), static_cast<uint8_t>(0), false);
            ++sent;
        }
        std::memset(playing, 0xFF, sizeof(playing));
        return sent;
    }

  private:
    static int index(uint8_t scan, bool extended) { return (scan & 0x7F) | (extended ? 0x80 : 0); }
    uint8_t velocityFor(bool shift) const {
        const uint8_t v = shift && accent ? accent : velocity;
        return v < 1 ? 1 : (v > 127 ? 127 : v);
    }
};

// Number pad 1-8 (by scan code, so Num Lock on or off is the same): the saved-list cell 1-8 of the
// page in view, sounding while held. 0 = not one of those keys. The pad's numpad - and + stay octave keys.
inline int numpadMemoryKey(uint8_t scan, bool extended) {
    if (extended) return 0;
    switch (scan) {
        case 0x4F: return 1;
        case 0x50: return 2;
        case 0x51: return 3;
        case 0x4B: return 4;
        case 0x4C: return 5;
        case 0x4D: return 6;
        case 0x47: return 7;
        case 0x48: return 8;
        default: return 0;
    }
}

}  // namespace mpk225
