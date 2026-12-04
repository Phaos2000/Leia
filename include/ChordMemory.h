// ChordMemory.h - the saved list (chord memory Stage 2): what the user keeps, in order, to play back.
//
// Each item is exactly what was played: one note or a chord, the MIDI note numbers in the order they
// were sent, the velocity of each, and the chord name the window showed (empty for a single note or a
// chord with no name). So a list can be a melody, a progression or a mix. Items never change when the
// KEY or SCALE changes; ChordFit.h tells how well an item fits the current key.
//
// The list has no fixed size (a safety stop at kMaxItems, 9999, so a cell number never needs more than
// four digits). The window shows it as one row of 8 cells, a "page"; page left and right move the
// row. Keys 1-8 play the 8 cells in view. Next and previous step through the whole list, one item per
// press, with the player's own timing; a step onto another page moves the view to it.
//
// At the ends, stepping WRAPS by default (next after the last item plays the first again), so a
// progression loops while the player jams over it. With wrap off, stepping stops at the ends: next on
// the last item plays the last item again, previous on the first plays the first again, so a press is
// never silent. Paging never wraps.
//
// Edits (store, insert, replace, remove, move, clear) can be undone and redone, up to kUndoDepth steps.
// A new edit drops whatever could have been redone.
//
// Settings file lines (same key=value text as leia.ini; never in presets):
//   memwrap=on|off
//   memitem=<note>:<velocity>,<note>:<velocity>,...|<name>
// One memitem= line per item, in list order. Notes 0-127, velocity 1-127, one to six notes, no note
// twice; "|<name>" is optional. loadText() reads a whole settings text: lines whose key does not start
// with "mem" are left to their own reader and not counted; a mem line that does not parse is skipped
// and counted as not understood.
#pragma once

#include <cctype>
#include <cstdint>
#include <string>
#include <vector>

#include "ChordTrail.h"

struct MemoryItem {
    static constexpr uint8_t kMaxNotes = 6;
    static constexpr size_t kNameMax = 24;

    uint8_t notes[kMaxNotes]{};
    uint8_t velocity[kMaxNotes]{};
    uint8_t count = 0;
    std::string name;  // as the window showed it, e.g. "Am7"; may be empty

    bool isNote() const { return count == 1; }
    bool valid() const {
        if (count == 0 || count > kMaxNotes || name.size() > kNameMax) return false;
        for (uint8_t i = 0; i < count; ++i) {
            if (notes[i] > 127 || velocity[i] == 0 || velocity[i] > 127) return false;
            for (uint8_t j = 0; j < i; ++j)
                if (notes[j] == notes[i]) return false;
        }
        for (char c : name)
            if (static_cast<unsigned char>(c) < 0x20 || c == '|' || c == 0x7F) return false;
        return true;
    }
    bool operator==(const MemoryItem& o) const {
        if (count != o.count || name != o.name) return false;
        for (uint8_t i = 0; i < count; ++i)
            if (notes[i] != o.notes[i] || velocity[i] != o.velocity[i]) return false;
        return true;
    }
    bool operator!=(const MemoryItem& o) const { return !(*this == o); }
};

// A name as it may be stored: control characters and '|' dropped, spaces trimmed, at most 24 characters.
inline std::string memoryName(const std::string& typed) {
    std::string s;
    for (char c : typed) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u >= 0x20 && u != 0x7F && c != '|') s += c;
    }
    size_t a = 0;
    while (a < s.size() && s[a] == ' ') ++a;
    s.erase(0, a);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    if (s.size() > MemoryItem::kNameMax) s.resize(MemoryItem::kNameMax);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

// One item from notes and their velocities. Returns an item with count 0 when the input is not valid.
inline MemoryItem makeMemoryItem(const uint8_t* notes, const uint8_t* velocities, uint8_t count,
                                 const std::string& name = std::string()) {
    MemoryItem m;
    if (!notes || !velocities || count == 0 || count > MemoryItem::kMaxNotes) return m;
    for (uint8_t i = 0; i < count; ++i) {
        m.notes[i] = notes[i];
        m.velocity[i] = velocities[i];
    }
    m.count = count;
    m.name = memoryName(name);
    if (!m.valid()) return MemoryItem{};
    return m;
}

// One note.
inline MemoryItem makeMemoryNote(uint8_t note, uint8_t velocity) {
    return makeMemoryItem(&note, &velocity, 1);
}

// A Trail entry: exact captured velocities when available, fallback only for old fixtures.
inline MemoryItem memoryFromTrail(const TrailEntry& e, uint8_t velocity) {
    uint8_t v[MemoryItem::kMaxNotes];
    for (unsigned i=0;i<MemoryItem::kMaxNotes;++i) v[i]=e.velocity[i]?e.velocity[i]:velocity;
    return makeMemoryItem(e.notes, v, e.count > MemoryItem::kMaxNotes ? 0 : e.count, e.name);
}

class ChordMemory {
public:
    static constexpr int kCells = 8;
    static constexpr int kMaxItems = 9999;
    static constexpr int kUndoDepth = 64;

    // ---- the list ---------------------------------------------------------------------------------
    int size() const { return static_cast<int>(items_.size()); }
    bool empty() const { return items_.empty(); }
    const MemoryItem* at(int i) const { return i >= 0 && i < size() ? &items_[static_cast<size_t>(i)] : nullptr; }
    const std::vector<MemoryItem>& items() const { return items_; }

    // ---- wrap at the ends ---------------------------------------------------------------------------
    bool wrap() const { return wrap_; }
    void setWrap(bool on) { wrap_ = on; }

    // ---- the view of 8 cells --------------------------------------------------------------------------
    // There is always at least one page, also when the list is empty.
    int pageCount() const { return size() == 0 ? 1 : (size() + kCells - 1) / kCells; }
    int page() const { return page_; }
    bool pageLeft() {
        if (page_ == 0) return false;
        --page_;
        return true;
    }
    bool pageRight() {
        if (page_ + 1 >= pageCount()) return false;
        ++page_;
        return true;
    }
    bool setPage(int p) {
        if (p < 0 || p >= pageCount()) return false;
        page_ = p;
        return true;
    }
    // The list index shown in cell c (0-7) of the current page, or -1 when that cell is empty.
    int cellIndex(int c) const {
        if (c < 0 || c >= kCells) return -1;
        const int i = page_ * kCells + c;
        return i < size() ? i : -1;
    }
    const MemoryItem* cell(int c) const { return at(cellIndex(c)); }

    // ---- playing ----------------------------------------------------------------------------------------
    // The item last played (by a key 1-8 or a step), or -1 before anything is played. Fit ranking
    // (ChordFit.h) works from this item.
    int cursor() const { return cursor_; }
    const MemoryItem* current() const { return at(cursor_); }
    // Selects an item without playing it (a click on a cell). Moves the view to it.
    bool select(int i) {
        if (!at(i)) return false;
        cursor_ = i;
        follow();
        return true;
    }

    // Key 1-8: the item in that cell of the current page, or nullptr for an empty cell (or a key
    // outside 1-8). The played item becomes the cursor; the view stays where it is.
    const MemoryItem* playKey(int key) {
        const int i = cellIndex(key - 1);
        if (i < 0) return nullptr;
        cursor_ = i;
        return at(i);
    }
    // Next item. Before anything is played: the first. nullptr only when the list is empty.
    const MemoryItem* next() {
        if (empty()) return nullptr;
        if (cursor_ < 0) cursor_ = 0;
        else if (cursor_ + 1 < size()) ++cursor_;
        else if (wrap_) cursor_ = 0;
        follow();
        return at(cursor_);
    }
    // Previous item. Before anything is played: the last when wrapping, else the first.
    const MemoryItem* previous() {
        if (empty()) return nullptr;
        if (cursor_ < 0) cursor_ = wrap_ ? size() - 1 : 0;
        else if (cursor_ > 0) --cursor_;
        else if (wrap_) cursor_ = size() - 1;
        follow();
        return at(cursor_);
    }
    // Back to "nothing played yet": the next step plays the first item.
    void rewind() {
        cursor_ = -1;
        page_ = 0;
    }

    // ---- edits (each can be undone) ------------------------------------------------------------------
    // STORE: adds an item at the end and makes it the current one (WHAT FITS NEXT ranks from it). The
    // view stays on the page being played, so keys 1-8 keep their meaning mid-play. Returns its index,
    // or -1 (item not valid, or list full).
    int store(const MemoryItem& m) {
        const int page = page_;
        if (!insert(size(), m)) return -1;
        page_ = page;
        cursor_ = size() - 1;
        return cursor_;
    }
    // Puts an item before index i (i = size() adds at the end) and shows it.
    bool insert(int i, const MemoryItem& m) {
        if (i < 0 || i > size() || size() >= kMaxItems || !m.valid()) return false;
        remember();
        items_.insert(items_.begin() + i, m);
        if (cursor_ >= i) ++cursor_;
        page_ = i / kCells;
        return true;
    }
    bool replace(int i, const MemoryItem& m) {
        if (!at(i) || !m.valid()) return false;
        if (items_[static_cast<size_t>(i)] == m) return false;
        remember();
        items_[static_cast<size_t>(i)] = m;
        return true;
    }
    // Removes item i. The cursor stays on the same item; if that was the one removed, it goes to the
    // item before (or to "nothing played yet" when the first was removed).
    bool remove(int i) {
        if (!at(i)) return false;
        remember();
        items_.erase(items_.begin() + i);
        if (cursor_ >= i) --cursor_;
        clampPage();
        return true;
    }
    // Moves item from so that it ends up at index to. The cursor follows the item it was on.
    bool move(int from, int to) {
        if (!at(from) || !at(to) || from == to) return false;
        remember();
        const MemoryItem m = items_[static_cast<size_t>(from)];
        items_.erase(items_.begin() + from);
        items_.insert(items_.begin() + to, m);
        if (cursor_ == from) cursor_ = to;
        else if (from < to && cursor_ > from && cursor_ <= to) --cursor_;
        else if (to < from && cursor_ >= to && cursor_ < from) ++cursor_;
        page_ = to / kCells;
        return true;
    }
    bool clear() {
        if (empty()) return false;
        remember();
        items_.clear();
        cursor_ = -1;
        page_ = 0;
        return true;
    }

    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    bool undo() { return swapWith(undo_, redo_); }
    bool redo() { return swapWith(redo_, undo_); }

    // Bank-owned routing projection: install already validated exact snapshots
    // without serializing through settings text or creating a second undo stack.
    bool loadProjection(std::vector<MemoryItem> next) {
        if(next.size()>size_t(kMaxItems))return false;
        for(const auto& item:next)if(!item.valid())return false;
        items_=std::move(next);undo_.clear();redo_.clear();clampPage();return true;
    }

    // ---- settings text -----------------------------------------------------------------------------------
    static std::string itemValue(const MemoryItem& m) {
        std::string o;
        for (uint8_t i = 0; i < m.count; ++i)
            o += (i ? "," : "") + std::to_string(m.notes[i]) + ":" + std::to_string(m.velocity[i]);
        if (!m.name.empty()) o += "|" + m.name;
        return o;
    }
    std::string saveLines() const {
        std::string o = "# Chord memory: memitem=note:velocity,... then |name (optional), played in this order\n";
        o += std::string("memwrap=") + (wrap_ ? "on" : "off") + "\n";
        for (const MemoryItem& m : items_) o += "memitem=" + itemValue(m) + "\n";
        return o;
    }

    // The value of a memitem= line.
    static bool parseItem(const std::string& value, MemoryItem& out) {
        const size_t bar = value.find('|');
        const std::string list = value.substr(0, bar);
        std::string name;
        if (bar != std::string::npos) {
            name = value.substr(bar + 1);
            if (name.empty() || memoryName(name) != name) return false;
        }
        uint8_t notes[MemoryItem::kMaxNotes]{}, vel[MemoryItem::kMaxNotes]{}, count = 0;
        size_t start = 0;
        for (;;) {
            const size_t comma = list.find(',', start);
            const std::string part = list.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
            const size_t colon = part.find(':');
            if (count >= MemoryItem::kMaxNotes || colon == std::string::npos ||
                !parseNumber(part.substr(0, colon), 127, notes[count]) ||
                !parseNumber(part.substr(colon + 1), 127, vel[count]) || vel[count] == 0)
                return false;
            ++count;
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
        out = makeMemoryItem(notes, vel, count, name);
        return out.count != 0;
    }

    // Before a load that goes line by line through applyLine(): empties the list and the undo history.
    void beginLoad() {
        items_.clear();
        undo_.clear();
        redo_.clear();
        cursor_ = -1;
        page_ = 0;
        wrap_ = true;
    }
    // One settings line, key already lower case and trimmed (as loadIni gives it). Returns whether it
    // was understood. A line that is not a mem line returns false; the caller decides what that means.
    bool applyLine(const std::string& key, const std::string& value) {
        if (key == "memwrap") {
            if (value == "on") wrap_ = true;
            else if (value == "off") wrap_ = false;
            else return false;
            return true;
        }
        if (key == "memitem") {
            MemoryItem m;
            if (size() >= kMaxItems || !parseItem(value, m)) return false;
            items_.push_back(m);
            return true;
        }
        return false;
    }
    // Reads a whole settings text (only its mem lines). Replaces the list; no undo history.
    // Returns how many mem lines were not understood.
    unsigned loadText(const std::string& text) {
        beginLoad();
        unsigned bad = 0;
        size_t start = 0;
        while (start < text.size()) {
            size_t end = text.find('\n', start);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(start, end - start);
            start = end + 1;
            while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
            size_t a = 0;
            while (a < line.size() && std::isspace(static_cast<unsigned char>(line[a]))) ++a;
            line.erase(0, a);
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;
            const size_t eq = line.find('=');
            std::string key = line.substr(0, eq == std::string::npos ? line.size() : eq);
            while (!key.empty() && std::isspace(static_cast<unsigned char>(key.back()))) key.pop_back();
            for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (key.compare(0, 3, "mem") != 0) continue;
            if (eq == std::string::npos) { ++bad; continue; }
            std::string value = line.substr(eq + 1);
            a = 0;
            while (a < value.size() && std::isspace(static_cast<unsigned char>(value[a]))) ++a;
            value.erase(0, a);
            if (key == "memwrap")
                for (char& c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (!applyLine(key, value)) ++bad;
        }
        return bad;
    }

private:
    struct Snapshot {
        std::vector<MemoryItem> items;
        int cursor = -1;
    };

    static bool parseNumber(const std::string& s, unsigned max, uint8_t& out) {
        if (s.empty() || s.size() > 3) return false;
        unsigned v = 0;
        for (char c : s) {
            if (c < '0' || c > '9') return false;
            v = v * 10u + static_cast<unsigned>(c - '0');
        }
        if (v > max) return false;
        out = static_cast<uint8_t>(v);
        return true;
    }

    void follow() {
        if (cursor_ >= 0) page_ = cursor_ / kCells;
    }
    void clampPage() {
        if (page_ >= pageCount()) page_ = pageCount() - 1;
        if (cursor_ >= size()) cursor_ = size() - 1;
    }
    void remember() {
        undo_.push_back(Snapshot{items_, cursor_});
        if (static_cast<int>(undo_.size()) > kUndoDepth) undo_.erase(undo_.begin());
        redo_.clear();
    }
    bool swapWith(std::vector<Snapshot>& from, std::vector<Snapshot>& to) {
        if (from.empty()) return false;
        to.push_back(Snapshot{items_, cursor_});
        items_ = std::move(from.back().items);
        cursor_ = from.back().cursor;
        from.pop_back();
        clampPage();
        follow();
        return true;
    }

    std::vector<MemoryItem> items_;
    std::vector<Snapshot> undo_, redo_;
    int cursor_ = -1;
    int page_ = 0;
    bool wrap_ = true;
};
