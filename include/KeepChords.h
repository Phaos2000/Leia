// KeepChords.h - keeping chords: one UNDO history, press-a-key ASSIGN, two-press clears, drops.
//
// The keep-chords build (docs/KEEP_CHORDS_BUILD_01.md) puts the places that keep a chord behind one
// set of rules:
//  - KeepHistory: one UNDO / REDO for assigned keys, SKETCH and the list choices (YOUR CHOICE). Each
//    step has a name the button shows ("UNDO: ASSIGN E4"). It is not tied to the newest chord.
//  - AssignArm: ASSIGN <chord> TO KEY arms; the next piano key pressed takes the chord. A key that
//    already holds another chord needs a second press. Esc, focus loss or 10 s cancel.
//  - TwoPressConfirm: UNASSIGN ALL KEYS and CLEAR SKETCH act on a second press, not the second half of
//    a double click, and the armed state lapses after 4 s.
//  - dropCellAt / dropLanding: the dragged box is centred on the pointer; the whole strip takes the
//    drop, at the cell under the box's centre, and the highlight is where the chord will land.
//  - freeKey: a freed key's chord goes to the end of SKETCH unless SKETCH holds it already.
// Pure code (no window, no MIDI), so tests/test_keep_chords.cpp checks it directly.
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "ChordMemory.h"
#include "ChordPins.h"
#include "SmartChordMap.h"

// ---- one snapshot of everything UNDO covers ------------------------------------------------------
struct KeepSnapshot {
    PinnedChord pins[128];
    std::vector<MemoryItem> sketch;
    int cursor = -1;
    mpk225::StoredChordChoice choices[12]{};
};

inline bool samePin(const PinnedChord& a, const PinnedChord& b) {
    if (a.set != b.set) return false;
    if (!a.set) return true;
    if (a.count != b.count || a.name != b.name) return false;
    for (uint8_t i = 0; i < a.count; ++i)
        if (a.notes[i] != b.notes[i]) return false;
    return true;
}
inline bool sameChoice(const mpk225::StoredChordChoice& a, const mpk225::StoredChordChoice& b) {
    if (a.custom != b.custom) return false;
    return !a.custom || (a.type == b.type && a.rootOffset == b.rootOffset);
}
// The cursor alone (a chord played from SKETCH) is not an edit: it is left out on purpose.
inline bool sameKeep(const KeepSnapshot& a, const KeepSnapshot& b) {
    for (int k = 0; k < 128; ++k)
        if (!samePin(a.pins[k], b.pins[k])) return false;
    if (a.sketch.size() != b.sketch.size()) return false;
    for (size_t i = 0; i < a.sketch.size(); ++i)
        if (a.sketch[i] != b.sketch[i]) return false;
    for (int d = 0; d < 12; ++d)
        if (!sameChoice(a.choices[d], b.choices[d])) return false;
    return true;
}

template <class Map>
KeepSnapshot captureKeep(const ChordPins& pins, const ChordMemory& memory, const Map& map) {
    KeepSnapshot s;
    for (int k = 0; k < 128; ++k) s.pins[k] = pins.pin[k];
    s.sketch = memory.items();
    s.cursor = memory.cursor();
    for (uint8_t d = 0; d < 12; ++d) s.choices[d] = map.choice(d);
    return s;
}
// Puts a snapshot back. The keys' own one-level undo is cleared: the shared history replaces it.
template <class Map>
void applyKeep(const KeepSnapshot& s, ChordPins& pins, ChordMemory& memory, Map& map) {
    for (int k = 0; k < 128; ++k) {
        pins.pin[k] = s.pins[k];
        pins.before[k] = PinnedChord{};
        pins.canUndo[k] = false;
    }
    memory.restore(s.sketch, s.cursor);
    for (uint8_t d = 0; d < 12; ++d) map.setChoice(d, s.choices[d]);
}

// ---- the history ----------------------------------------------------------------------------------
class KeepHistory {
public:
    static constexpr int kDepth = 64;

    // An edit named name took the state from before to after. Kept only when something changed.
    bool record(const std::string& name, const KeepSnapshot& before, const KeepSnapshot& after) {
        if (sameKeep(before, after)) return false;
        undo_.push_back(Step{name, before});
        if (static_cast<int>(undo_.size()) > kDepth) undo_.erase(undo_.begin());
        redo_.clear();
        return true;
    }
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    const std::string& undoName() const { return canUndo() ? undo_.back().name : empty_; }
    const std::string& redoName() const { return canRedo() ? redo_.back().name : empty_; }
    // Swaps current with the state before the newest step. Returns the step's name ("" = nothing).
    std::string undo(KeepSnapshot& current) { return swap(undo_, redo_, current); }
    std::string redo(KeepSnapshot& current) { return swap(redo_, undo_, current); }
    void clear() { undo_.clear(); redo_.clear(); }
    int depth() const { return static_cast<int>(undo_.size()); }

private:
    struct Step {
        std::string name;
        KeepSnapshot state;
    };
    static std::string swap(std::vector<Step>& from, std::vector<Step>& to, KeepSnapshot& current) {
        if (from.empty()) return std::string();
        Step s = std::move(from.back());
        from.pop_back();
        to.push_back(Step{s.name, current});
        current = std::move(s.state);
        return s.name;
    }
    std::vector<Step> undo_, redo_;
    std::string empty_;
};

// ---- ASSIGN <chord> TO KEY: press the key --------------------------------------------------------
struct AssignArm {
    static constexpr uint64_t kTimeoutMs = 10000;

    enum class Press { Ignored, Assigned, AlreadyThere, NeedSecondPress };

    bool armed = false;
    MemoryItem item;       // the chord being assigned
    int originKey = -1;    // the key the chord came from (its own key), or -1
    int control = -1;      // the control that armed it (pressed again: the chord's own key)
    int pendingKey = -1;   // an occupied key pressed once, waiting for its second press
    uint64_t since = 0;    // last arming or pending press (the time-out runs from here)

    void arm(const MemoryItem& m, int origin, int ctl, uint64_t now) {
        armed = m.valid() && m.count <= ChordPins::kMaxNotes;
        item = armed ? m : MemoryItem{};
        originKey = armed ? origin : -1;
        control = armed ? ctl : -1;
        pendingKey = -1;
        since = now;
    }
    void cancel() { *this = AssignArm{}; }
    bool expired(uint64_t now) const { return armed && now - since >= kTimeoutMs; }
    // Called from a timer: cancels after the time-out. Returns whether it did.
    bool tick(uint64_t now) {
        if (!expired(now)) return false;
        cancel();
        return true;
    }
    // A piano key pressed while armed. Assigned and AlreadyThere end the armed state; the caller then
    // assigns item to key (Assigned) or only says so (AlreadyThere).
    Press press(uint8_t key, const ChordPins& pins, uint64_t now) {
        if (!armed || key > 127) return Press::Ignored;
        if (tick(now)) return Press::Ignored;
        if (pins.holds(key, item.notes, item.count)) {
            armed = false;
            return Press::AlreadyThere;
        }
        if (pins.pinned(key) && pendingKey != key) {
            pendingKey = key;
            since = now;
            return Press::NeedSecondPress;
        }
        armed = false;
        return Press::Assigned;
    }
    // The arming control pressed again: the chord's own key, or -1 (no own key: stays armed).
    int ownKey() const { return armed ? originKey : -1; }
};

// ---- UNASSIGN ALL KEYS and CLEAR SKETCH: a second press ------------------------------------------
struct TwoPressConfirm {
    static constexpr uint64_t kMinMs = 500;     // closer than this: a double click's second half
    static constexpr uint64_t kLapseMs = 4000;  // longer than this: the first press lapses

    bool armed = false;
    uint64_t at = 0;

    bool isArmed(uint64_t now) const { return armed && now - at < kLapseMs; }
    // Returns true when this press confirms (acts). A first press, or one after the lapse, arms.
    bool press(uint64_t now) {
        if (isArmed(now)) {
            if (now - at < kMinMs) return false;
            armed = false;
            return true;
        }
        armed = true;
        at = now;
        return false;
    }
    void cancel() { armed = false; }
};

// ---- drops on the SKETCH strip --------------------------------------------------------------------
// The strip: the rectangle that takes a drop, and its cells (left edge of cell 0, pitch, count).
struct DropStrip {
    int x = 0, y = 0, w = 0, h = 0;
    int cellX0 = 0, pitch = 1, cells = 8;
};
// The cell under the dragged box's centre (cx, cy), or -1 when the centre is off the strip. Anywhere on
// the strip counts: left of the first cell is cell 0, right of the last is the last.
inline int dropCellAt(const DropStrip& s, int cx, int cy) {
    if (cx < s.x || cx >= s.x + s.w || cy < s.y || cy >= s.y + s.h || s.pitch <= 0 || s.cells <= 0) return -1;
    const int d = cx - s.cellX0;
    const int c = d < 0 ? 0 : d / s.pitch;
    return std::min(c, s.cells - 1);
}
// The list index a drop on cell lands at: never past the end (a moved chord: past its own last place).
inline int dropLanding(int page, int cells, int cell, int size, bool moving) {
    if (cell < 0) return -1;
    const int end = moving ? size - 1 : size;
    if (end < 0) return -1;
    return std::min(page * cells + cell, end);
}

// ---- freeing a key (D4 b) -------------------------------------------------------------------------
inline bool sketchHolds(const ChordMemory& memory, const uint8_t* notes, uint8_t count) {
    for (const MemoryItem& m : memory.items()) {
        if (m.count != count) continue;
        if (std::equal(notes, notes + count, m.notes)) return true;
    }
    return false;
}
enum class FreeResult { NotAssigned, Freed, FreedToSketch };
// Unassigns key; its chord goes to the end of SKETCH unless SKETCH holds those notes already (or is full).
inline FreeResult freeKey(ChordPins& pins, ChordMemory& memory, uint8_t key, uint8_t velocity) {
    const PinnedChord* p = pins.find(key);
    if (!p) return FreeResult::NotAssigned;
    const PinnedChord was = *p;
    pins.unpin(key);
    if (sketchHolds(memory, was.notes, was.count)) return FreeResult::Freed;
    uint8_t v[MemoryItem::kMaxNotes];
    for (uint8_t& x : v) x = velocity ? velocity : 100;
    const MemoryItem m = makeMemoryItem(was.notes, v, was.count, was.name);
    if (!m.valid()) return FreeResult::Freed;
    const int page = memory.page();
    if (memory.store(m) < 0) return FreeResult::Freed;
    memory.setPage(page);
    return FreeResult::FreedToSketch;
}

// The keys that hold an item's exact notes, low to high (D1 a: the note box lists them, "E3 E4").
inline std::vector<uint8_t> keysHolding(const ChordPins& pins, const uint8_t* notes, uint8_t count) {
    std::vector<uint8_t> keys;
    for (int k = 0; k < 128; ++k)
        if (pins.holds(static_cast<uint8_t>(k), notes, count)) keys.push_back(static_cast<uint8_t>(k));
    return keys;
}
