// ChordTrail.h - the last 64 chords the app sent, newest first, in memory only.
//
// Every chord a key plays (SMART, FREE or a pinned key) is added here with the exact notes that went
// out, the chord name as the window showed it, the key that played it and how it was made. Nothing is
// saved: the Trail starts empty each time the app starts. The window shows the newest six; a click on
// one pins that chord to its key (ChordPins.h).
//
// A key played again with exactly the same notes does not add a second entry, so playing one chord
// over and over does not push everything else out of the Trail.
//
// Later stages can copy an entry into a numbered slot; TrailEntry is the one chord record they share.
#pragma once

#include "SmartChordDisplay.h"
#include <cstdint>
#include <string>

enum class TrailMode : uint8_t { Smart, Free, Fixed, Pinned };

struct TrailEntry {
    uint8_t notes[6]{};
    uint8_t velocity[6]{}; // exact most recent played velocities, zero only for old test fixtures
    uint8_t count = 0;
    std::string name;       // chord name as shown, e.g. "Am7"
    uint8_t key = 0;        // MIDI note number of the key that played it
    TrailMode mode = TrailMode::Smart;
    uint8_t degree = 0xFF;  // SMART: semitones of the chord's key above the home note (0-11); 0xFF otherwise
    int type = -1;          // SMART and FREE: the ChordType index; -1 for a pinned chord
    mpk225::NoteSpeller spell = mpk225::plainSpeller();  // how its notes are spelled on screen
};

inline bool sameNotes(const uint8_t* a, uint8_t na, const uint8_t* b, uint8_t nb) {
    if (na != nb) return false;
    for (uint8_t i = 0; i < na; ++i)
        if (a[i] != b[i]) return false;
    return true;
}

struct ChordTrail {
    static constexpr int kCapacity = 64;

    TrailEntry items[kCapacity];
    int head = 0;  // where the next entry goes
    int size = 0;

    // Adds e as the newest entry, unless it repeats the newest entry exactly (same key, same notes).
    // Returns whether it was added.
    bool push(const TrailEntry& e) {
        if (e.count == 0 || e.count > 6) return false;
        if (size > 0) {
            const TrailEntry& n = newest(0);
            if (n.key == e.key && sameNotes(n.notes, n.count, e.notes, e.count)) {
                items[(head+kCapacity-1)%kCapacity]=e;return false;
            }
        }
        items[head] = e;
        head = (head + 1) % kCapacity;
        if (size < kCapacity) ++size;
        return true;
    }
    // i = 0 is the newest entry, i = size - 1 the oldest. i must be below size.
    const TrailEntry& newest(int i) const {
        return items[((head - 1 - i) % kCapacity + kCapacity) % kCapacity];
    }
    bool empty() const { return size == 0; }
    void clear() {
        head = 0;
        size = 0;
    }
};
