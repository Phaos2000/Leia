// Tests for include\KeepChords.h (keep-chords build): ASSIGN TO KEY by pressing the key, the replace
// guard, one UNDO across assigned keys, SKETCH and list choices, freeing a key to SKETCH, the drop cell
// taken from the dragged box's centre, the two-press clears, and no PIN wording in the window's text.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "KeepChords.h"

#ifdef _WIN32
#include <crtdbg.h>
#include <cstdlib>
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static void quietFailures() {
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
}
#else
static void quietFailures() {}
#endif

static int failures = 0;
#define CHECK(x)                                                         \
    do {                                                                 \
        if (!(x)) {                                                      \
            ++failures;                                                  \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x);      \
        }                                                                \
    } while (0)

using mpk225::ChordType;
using mpk225::StoredChordChoice;

// A stand-in for SmartChordMap's choice store (the history needs only choice() and setChoice()).
struct Choices {
    StoredChordChoice c[12]{};
    StoredChordChoice choice(uint8_t d) const { return d < 12 ? c[d] : StoredChordChoice{}; }
    bool setChoice(uint8_t d, StoredChordChoice v) {
        if (d > 11) return false;
        c[d] = v;
        return true;
    }
};

static MemoryItem chord(std::initializer_list<int> notes, const char* name) {
    uint8_t n[6]{}, v[6]{};
    uint8_t k = 0;
    for (int x : notes) {
        n[k] = static_cast<uint8_t>(x);
        v[k] = 100;
        ++k;
    }
    return makeMemoryItem(n, v, k, name);
}

static void testArm() {
    ChordPins pins;
    AssignArm a;
    const MemoryItem em7 = chord({52, 55, 59, 62}, "Em7");
    CHECK(a.press(64, pins, 0) == AssignArm::Press::Ignored);  // not armed
    a.arm(em7, 64, 7, 1000);
    CHECK(a.armed && a.ownKey() == 64 && a.control == 7);
    CHECK(a.press(64, pins, 2000) == AssignArm::Press::Assigned && !a.armed);
    // a free key takes it at once
    a.arm(em7, -1, 7, 1000);
    CHECK(a.ownKey() == -1);
    CHECK(a.press(40, pins, 1500) == AssignArm::Press::Assigned);
    // cancel (Esc, focus loss)
    a.arm(em7, 64, 7, 1000);
    a.cancel();
    CHECK(!a.armed && a.press(64, pins, 1100) == AssignArm::Press::Ignored);
    // time-out: 10 s after arming
    a.arm(em7, 64, 7, 1000);
    CHECK(!a.tick(1000 + AssignArm::kTimeoutMs - 1) && a.armed);
    CHECK(a.tick(1000 + AssignArm::kTimeoutMs) && !a.armed);
    a.arm(em7, 64, 7, 1000);
    CHECK(a.press(64, pins, 1000 + AssignArm::kTimeoutMs + 5) == AssignArm::Press::Ignored && !a.armed);
    // a chord that does not fit an assignment does not arm
    a.arm(MemoryItem{}, 64, 7, 0);
    CHECK(!a.armed);
}

static void testReplaceGuard() {
    ChordPins pins;
    const MemoryItem em7 = chord({52, 55, 59, 62}, "Em7");
    const MemoryItem c = chord({48, 52, 55}, "C");
    CHECK(pins.set(64, c.notes, c.count, c.name));
    AssignArm a;
    a.arm(em7, -1, 7, 0);
    CHECK(a.press(64, pins, 100) == AssignArm::Press::NeedSecondPress && a.armed && a.pendingKey == 64);
    // another occupied key moves the pending key; it too needs its own second press
    CHECK(pins.set(65, c.notes, c.count, c.name));
    CHECK(a.press(65, pins, 200) == AssignArm::Press::NeedSecondPress && a.pendingKey == 65);
    CHECK(a.press(65, pins, 300) == AssignArm::Press::Assigned && !a.armed);
    // a key already holding exactly this chord: nothing to replace
    CHECK(pins.set(66, em7.notes, em7.count, em7.name));
    a.arm(em7, -1, 7, 0);
    CHECK(a.press(66, pins, 100) == AssignArm::Press::AlreadyThere && !a.armed);
    // the pending press restarts the time-out
    a.arm(em7, -1, 7, 0);
    CHECK(a.press(64, pins, 9000) == AssignArm::Press::NeedSecondPress);
    CHECK(!a.tick(9000 + AssignArm::kTimeoutMs - 1));
    CHECK(a.press(64, pins, 9000 + AssignArm::kTimeoutMs - 1) == AssignArm::Press::Assigned);
}

static void testOneUndo() {
    ChordPins pins;
    ChordMemory memory;
    Choices map;
    KeepHistory h;
    const MemoryItem em7 = chord({52, 55, 59, 62}, "Em7");
    const MemoryItem c = chord({48, 52, 55}, "C");
    auto edit = [&](const char* name, auto fn) {
        const KeepSnapshot before = captureKeep(pins, memory, map);
        fn();
        return h.record(name, before, captureKeep(pins, memory, map));
    };
    CHECK(edit("ASSIGN E4", [&] { pins.set(64, em7.notes, em7.count, em7.name); }));
    CHECK(edit("ADD C", [&] { memory.store(c); }));
    StoredChordChoice yours;
    yours.custom = true;
    yours.type = ChordType::Minor7;
    CHECK(edit("LIST CHOICES", [&] { map.setChoice(4, yours); }));
    CHECK(!edit("NOTHING", [] {}));                   // no change, no step
    CHECK(!edit("PLAY", [&] { memory.select(0); }));  // the cursor alone is not an edit
    CHECK(h.depth() == 3 && h.undoName() == "LIST CHOICES");

    KeepSnapshot now = captureKeep(pins, memory, map);
    CHECK(h.undo(now) == "LIST CHOICES");
    applyKeep(now, pins, memory, map);
    CHECK(!map.c[4].custom && memory.size() == 1 && pins.pinned(64));
    CHECK(h.undoName() == "ADD C" && h.redoName() == "LIST CHOICES");
    CHECK(h.undo(now) == "ADD C");
    applyKeep(now, pins, memory, map);
    CHECK(memory.size() == 0 && pins.pinned(64));
    CHECK(h.undo(now) == "ASSIGN E4");
    applyKeep(now, pins, memory, map);
    CHECK(!pins.pinned(64) && !h.canUndo() && h.undo(now).empty());
    // redo all three, in order
    CHECK(h.redo(now) == "ASSIGN E4" && h.redo(now) == "ADD C" && h.redo(now) == "LIST CHOICES");
    applyKeep(now, pins, memory, map);
    CHECK(pins.holds(64, em7.notes, em7.count) && memory.size() == 1 && map.c[4].custom &&
          map.c[4].type == ChordType::Minor7);
    // UNASSIGN ALL KEYS, CLEAR SKETCH and RESET LIST CHOICES are steps too
    CHECK(edit("UNASSIGN ALL", [&] { pins.clearAll(); }));
    CHECK(edit("CLEAR SKETCH", [&] { memory.clear(); }));
    CHECK(edit("RESET LIST CHOICES", [&] { map.c[4] = StoredChordChoice{}; }));
    CHECK(h.undo(now) == "RESET LIST CHOICES" && h.undo(now) == "CLEAR SKETCH" && h.undo(now) == "UNASSIGN ALL");
    applyKeep(now, pins, memory, map);
    CHECK(pins.pinned(64) && memory.size() == 1 && map.c[4].custom);
    // a new edit drops the redo steps
    CHECK(h.canRedo());
    CHECK(edit("ASSIGN C4", [&] { pins.set(60, c.notes, c.count, c.name); }));
    CHECK(!h.canRedo());
    // the depth is bounded
    for (int i = 0; i < KeepHistory::kDepth + 10; ++i)
        edit("ADD", [&] { memory.store(chord({40 + i % 60}, "")); });
    CHECK(h.depth() == KeepHistory::kDepth);
    // a six-note chord can be assigned whole
    const MemoryItem six = chord({36, 43, 48, 52, 55, 62}, "C add9");
    CHECK(pins.set(30, six.notes, six.count, six.name) && pins.find(30)->count == 6);
}

static void testFreeToSketch() {
    ChordPins pins;
    ChordMemory memory;
    const MemoryItem em7 = chord({52, 55, 59, 62}, "Em7");
    const MemoryItem c = chord({48, 52, 55}, "C");
    CHECK(freeKey(pins, memory, 64, 90) == FreeResult::NotAssigned);
    CHECK(pins.set(64, em7.notes, em7.count, em7.name));
    CHECK(freeKey(pins, memory, 64, 90) == FreeResult::FreedToSketch);
    CHECK(!pins.pinned(64) && memory.size() == 1 && memory.at(0)->name == "Em7" && memory.at(0)->velocity[0] == 90);
    // already in SKETCH (same notes): freed, not added twice
    CHECK(pins.set(64, em7.notes, em7.count, "other name"));
    CHECK(freeKey(pins, memory, 64, 90) == FreeResult::Freed && memory.size() == 1);
    // added at the end; the page shown does not jump
    for (int i = 0; i < 9; ++i) memory.store(chord({30 + i}, ""));
    memory.setPage(0);
    CHECK(pins.set(60, c.notes, c.count, c.name));
    CHECK(freeKey(pins, memory, 60, 0) == FreeResult::FreedToSketch);
    CHECK(memory.size() == 11 && memory.at(10)->name == "C" && memory.page() == 0 && memory.at(10)->velocity[0] == 100);
    // the keys holding a chord, low to high (the note box's key-name bar)
    CHECK(pins.set(52, em7.notes, em7.count, em7.name) && pins.set(64, em7.notes, em7.count, em7.name));
    CHECK((keysHolding(pins, em7.notes, em7.count) == std::vector<uint8_t>{52, 64}));
}

static void testDrop() {
    // 8 cells of 40 with a 10 gap from x 100; the strip is wider than the cells
    DropStrip s;
    s.x = 20; s.y = 200; s.w = 600; s.h = 60;
    s.cellX0 = 100; s.pitch = 50; s.cells = 8;
    CHECK(dropCellAt(s, 100, 220) == 0);
    CHECK(dropCellAt(s, 149, 220) == 0);  // the gap after a cell belongs to it
    CHECK(dropCellAt(s, 150, 220) == 1);
    CHECK(dropCellAt(s, 30, 220) == 0);   // left of the first cell, still on the strip
    CHECK(dropCellAt(s, 610, 220) == 7);  // right of the last
    CHECK(dropCellAt(s, 300, 199) == -1 && dropCellAt(s, 300, 260) == -1 && dropCellAt(s, 620, 220) == -1);
    // The box is centred on the pointer: its centre is the pointer, so the cell under the pointer is the
    // target even where the box's top-left corner is on another cell.
    const int px = 260, py = 230, boxW = 40, boxH = 24;
    const int left = px - boxW / 2, top = py - boxH / 2;
    CHECK(dropCellAt(s, left + boxW / 2, top + boxH / 2) == 3 && dropCellAt(s, left, top) == 2);
    // the landing never passes the end of the list
    CHECK(dropLanding(0, 8, 5, 3, false) == 3);  // insert: after the last
    CHECK(dropLanding(0, 8, 5, 3, true) == 2);   // move: onto the last place
    CHECK(dropLanding(1, 8, 2, 30, false) == 10);
    CHECK(dropLanding(0, 8, -1, 3, false) == -1 && dropLanding(0, 8, 0, 0, true) == -1);
}

static void testTwoPress() {
    TwoPressConfirm t;
    CHECK(!t.press(1000) && t.isArmed(1000));
    CHECK(!t.press(1200) && t.isArmed(1200));  // a double click's second half does not confirm
    CHECK(t.press(1700) && !t.isArmed(1700));
    CHECK(!t.press(5000));
    CHECK(!t.isArmed(5000 + TwoPressConfirm::kLapseMs));  // lapsed
    CHECK(!t.press(5000 + TwoPressConfirm::kLapseMs) && t.isArmed(5000 + TwoPressConfirm::kLapseMs));
    t.cancel();
    CHECK(!t.isArmed(0));
}

// No PIN wording in what the window shows: the quoted strings of the window's code. Settings-file keys
// (pin=, pinname=, keepcc, undocc) and code names are not shown, so only quoted text counts.
static std::string readAll(const char* path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}
static void testNoPinWords() {
    const char* files[] = {"include/ChordsGui.h", "include/ChordsGuiModel.h", "include/PcChordRouter.h",
                           "include/MidiLearn.h", "include/QwertyKeys.h", "include/PopupMenuGui.h",
                           "include/PlayPadGui.h", "tools/leia_app_win.cpp"};
    const std::regex quoted("\"((?:[^\"\\\\\\n]|\\\\.)*)\"");
    const std::regex pinWord("\\b(PIN|PINS|PINNED|UNPIN|UNPINNED|PINNING|Pin|Pins|Pinned|Unpin|pinned)\\b");
    for (const char* path : files) {
        const std::string text = readAll(path);
        CHECK(!text.empty());
        std::istringstream lines(text);
        std::string line;
        int n = 0;
        while (std::getline(lines, line)) {
            ++n;
            const size_t comment = line.find("//");
            const std::string code = line.substr(0, comment);
            for (auto it = std::sregex_iterator(code.begin(), code.end(), quoted); it != std::sregex_iterator(); ++it) {
                const std::string s = (*it)[1].str();
                if (std::regex_search(s, pinWord)) {
                    ++failures;
                    std::printf("FAIL PIN wording %s:%d \"%s\"\n", path, n, s.c_str());
                }
            }
        }
    }
}

int main() {
    quietFailures();
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    void (*const tests[])() = {testArm, testReplaceGuard, testOneUndo, testFreeToSketch, testDrop, testTwoPress,
                               testNoPinWords};
    const char* names[] = {"arm, capture, cancel, time-out", "replace guard", "one undo", "free to sketch",
                           "drop from the box centre", "two-press clears", "no PIN wording"};
    for (unsigned i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        std::printf("%s\n", names[i]);
        tests[i]();
    }
    if (failures == 0) std::printf("test_keep_chords: all passed\n");
    return failures;
}
