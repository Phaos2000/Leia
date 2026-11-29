// Tests for chord memory Stages 2-4: include\ChordMemory.h, include\ChordFit.h, include\MidiFileExport.h.
// Plain data only; nothing here sends MIDI or touches a file.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "MidiFileExport.h"

#ifdef _WIN32
#include <crtdbg.h>
#include <cstdlib>
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// No dialogs on screen: asserts and errors go to stderr, crashes end the run quietly.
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

using mpk225::ChordColour;
using mpk225::ScaleMode;

static MemoryItem chord(std::initializer_list<int> notes, int velocity, const char* name = "") {
    uint8_t n[6]{}, v[6]{};
    uint8_t c = 0;
    for (int x : notes) {
        n[c] = static_cast<uint8_t>(x);
        v[c] = static_cast<uint8_t>(velocity);
        ++c;
    }
    return makeMemoryItem(n, v, c, name);
}

// A list of n single notes: 40, 41, 42 ...
static void fill(ChordMemory& m, int n) {
    for (int i = 0; i < n; ++i) CHECK(m.store(makeMemoryNote(static_cast<uint8_t>(40 + i), 90)) == i);
}

static void testItems() {
    const MemoryItem c = chord({60, 64, 67}, 100, "C");
    CHECK(c.count == 3 && c.valid() && !c.isNote() && c.name == "C");
    const MemoryItem d = makeMemoryNote(62, 80);
    CHECK(d.count == 1 && d.isNote() && d.velocity[0] == 80 && d.name.empty());
    // Played order is kept (a strum from the top stays from the top).
    const MemoryItem down = chord({67, 64, 60}, 70);
    CHECK(down.notes[0] == 67 && down.notes[2] == 60);
    // Not valid: no notes, a note twice, velocity 0, note 128, seven notes.
    CHECK(chord({}, 100).count == 0);
    CHECK(chord({60, 60}, 100).count == 0);
    CHECK(chord({60}, 0).count == 0);
    CHECK(chord({128}, 100).count == 0);
    CHECK(chord({60, 61, 62, 63, 64, 65, 66}, 100).count == 0);
    // Names: '|' and control characters dropped, trimmed, at most 24 characters.
    CHECK(memoryName("  Lore|lei\t ") == "Lorelei");
    CHECK(memoryName(std::string(30, 'x')).size() == 24);
    // From the Trail: every note gets the velocity given.
    TrailEntry e;
    e.notes[0] = 57; e.notes[1] = 60; e.notes[2] = 64;
    e.count = 3;
    e.name = "Am";
    const MemoryItem t = memoryFromTrail(e, 96);
    CHECK(t.count == 3 && t.notes[0] == 57 && t.velocity[2] == 96 && t.name == "Am");
}

static void testPaging() {
    // 0 items: one empty page.
    ChordMemory m;
    CHECK(m.pageCount() == 1 && m.page() == 0);
    for (int c = 0; c < 8; ++c) CHECK(m.cell(c) == nullptr && m.cellIndex(c) == -1);
    for (int k = 1; k <= 8; ++k) CHECK(m.playKey(k) == nullptr);
    CHECK(!m.pageLeft() && !m.pageRight());
    CHECK(m.next() == nullptr && m.previous() == nullptr && m.cursor() == -1);

    // 1 item.
    fill(m, 1);
    CHECK(m.pageCount() == 1);
    CHECK(m.cellIndex(0) == 0 && m.cellIndex(1) == -1);
    CHECK(m.playKey(1) && m.playKey(1)->notes[0] == 40 && m.cursor() == 0);
    CHECK(m.playKey(2) == nullptr && m.cursor() == 0);
    CHECK(m.playKey(0) == nullptr && m.playKey(9) == nullptr);
    CHECK(!m.pageRight());

    // 8 items: still one page, all keys play.
    ChordMemory m8;
    fill(m8, 8);
    CHECK(m8.pageCount() == 1 && m8.page() == 0);
    for (int k = 1; k <= 8; ++k) CHECK(m8.playKey(k) && m8.playKey(k)->notes[0] == 39 + k);
    CHECK(!m8.pageRight());

    // 9 items: the ninth is on page 2, cell 1. STORE makes it current but keeps the view on the page
    // being played, so keys 1-8 keep their meaning (D2).
    ChordMemory m9;
    fill(m9, 9);
    CHECK(m9.pageCount() == 2 && m9.page() == 0 && m9.cursor() == 8);
    CHECK(m9.playKey(8) && m9.playKey(8)->notes[0] == 47 && m9.page() == 0);
    CHECK(m9.pageRight() && m9.page() == 1);
    CHECK(m9.cellIndex(0) == 8 && m9.cellIndex(1) == -1);
    CHECK(m9.playKey(1) && m9.playKey(1)->notes[0] == 48 && m9.cursor() == 8);
    CHECK(m9.playKey(2) == nullptr);
    CHECK(!m9.pageRight());
    CHECK(m9.pageLeft() && m9.page() == 0 && !m9.pageLeft());
    CHECK(m9.playKey(8) && m9.playKey(8)->notes[0] == 47);

    // Many items (20): three pages; keys 1-8 on each page play that page's cells.
    ChordMemory mm;
    fill(mm, 20);
    CHECK(mm.pageCount() == 3);
    CHECK(mm.setPage(0) && !mm.setPage(3) && !mm.setPage(-1));
    for (int p = 0; p < 3; ++p) {
        CHECK(mm.page() == p);
        for (int k = 1; k <= 8; ++k) {
            const int i = p * 8 + k - 1;
            const MemoryItem* it = mm.playKey(k);
            if (i < 20) CHECK(it && it->notes[0] == 40 + i && mm.cursor() == i);
            else CHECK(it == nullptr && mm.cursor() == 19);
        }
        CHECK(mm.page() == p);  // a key never moves the view
        if (p < 2) CHECK(mm.pageRight());
    }
    CHECK(!mm.pageRight() && mm.page() == 2);
    CHECK(mm.select(3) && mm.page() == 0 && mm.cursor() == 3 && !mm.select(20));
}

static void testStepping() {
    // Wrap (the default).
    ChordMemory m;
    fill(m, 3);
    CHECK(m.wrap());
    CHECK(m.next()->notes[0] == 40);
    CHECK(m.next()->notes[0] == 41);
    CHECK(m.next()->notes[0] == 42);
    CHECK(m.next()->notes[0] == 40);
    CHECK(m.previous()->notes[0] == 42);
    m.rewind();
    CHECK(m.cursor() == -1 && m.previous()->notes[0] == 42);

    // Stop at the ends: the end item plays again.
    m.setWrap(false);
    m.rewind();
    CHECK(m.previous()->notes[0] == 40);
    CHECK(m.previous()->notes[0] == 40 && m.cursor() == 0);
    m.next();
    m.next();
    CHECK(m.cursor() == 2 && m.next()->notes[0] == 42 && m.cursor() == 2);

    // Stepping moves the view across pages.
    ChordMemory big;
    fill(big, 20);
    big.rewind();
    for (int i = 0; i < 9; ++i) big.next();
    CHECK(big.cursor() == 8 && big.page() == 1);
    big.rewind();
    CHECK(big.next()->notes[0] == 40 && big.page() == 0);
    CHECK(big.previous()->notes[0] == 59 && big.cursor() == 19 && big.page() == 2);
    // Keys after a step play the page now in view.
    CHECK(big.playKey(1)->notes[0] == 56);
    CHECK(big.next()->notes[0] == 57);
}

static void testEdits() {
    ChordMemory m;
    CHECK(!m.canUndo() && !m.undo() && !m.redo());
    CHECK(m.store(MemoryItem{}) == -1 && m.empty());  // not valid: nothing stored, nothing to undo
    CHECK(!m.canUndo());
    fill(m, 4);  // 40 41 42 43
    CHECK(m.size() == 4 && m.canUndo());

    // Insert before the cursor: the cursor stays on its item.
    m.playKey(2);  // 41
    CHECK(m.insert(0, makeMemoryNote(70, 90)) && m.cursor() == 2 && m.current()->notes[0] == 41);
    CHECK(!m.insert(6, makeMemoryNote(71, 90)) && !m.insert(-1, makeMemoryNote(71, 90)));
    CHECK(m.undo() && m.size() == 4 && m.cursor() == 1 && m.current()->notes[0] == 41);
    CHECK(m.redo() && m.size() == 5 && m.at(0)->notes[0] == 70);
    CHECK(m.undo());

    // Move: the cursor follows its item.
    CHECK(m.move(0, 3));  // 41 42 43 40
    CHECK(m.at(0)->notes[0] == 41 && m.at(3)->notes[0] == 40 && m.cursor() == 0);
    CHECK(m.move(3, 0));  // 40 41 42 43
    CHECK(m.at(0)->notes[0] == 40 && m.cursor() == 1);
    CHECK(m.move(1, 2) && m.cursor() == 2 && m.current()->notes[0] == 41);  // 40 42 41 43
    CHECK(m.undo() && m.at(1)->notes[0] == 41 && m.cursor() == 1);
    CHECK(!m.move(0, 0) && !m.move(0, 4));

    // Remove: the cursor's item gone, the cursor goes to the one before.
    m.playKey(3);  // 42
    CHECK(m.remove(2) && m.size() == 3 && m.cursor() == 1 && m.current()->notes[0] == 41);
    CHECK(m.remove(2) && m.cursor() == 1);  // after the cursor: unchanged
    CHECK(m.remove(0) && m.cursor() == 0 && m.current()->notes[0] == 41);
    CHECK(m.remove(0) && m.cursor() == -1 && m.empty());
    CHECK(!m.remove(0));
    for (int i = 0; i < 4; ++i) CHECK(m.undo());
    CHECK(m.size() == 4 && m.at(2)->notes[0] == 42 && m.cursor() == 2);

    // Replace, and a new edit drops the redo.
    CHECK(m.replace(0, chord({60, 63, 67}, 88, "Cm")) && m.at(0)->name == "Cm");
    CHECK(!m.replace(0, chord({60, 63, 67}, 88, "Cm")));  // same item: no edit
    CHECK(m.undo() && m.canRedo());
    CHECK(m.store(makeMemoryNote(50, 90)) == 4 && !m.canRedo());

    // Clear, undo.
    CHECK(m.clear() && m.empty() && m.cursor() == -1 && !m.clear());
    CHECK(m.undo() && m.size() == 5);

    // Removing from the last page moves the view back when the page goes away.
    ChordMemory p;
    fill(p, 9);
    CHECK(p.page() == 0 && p.pageRight() && p.page() == 1);  // STORE keeps the view (D2)
    CHECK(p.remove(8) && p.page() == 0 && p.pageCount() == 1);
    CHECK(p.undo() && p.size() == 9);

    // Undo keeps at most 64 steps.
    ChordMemory deep;
    fill(deep, 70);
    int undone = 0;
    while (deep.undo()) ++undone;
    CHECK(undone == ChordMemory::kUndoDepth && deep.size() == 6);
    int redone = 0;
    while (deep.redo()) ++redone;
    CHECK(redone == 64 && deep.size() == 70);
}

static void testMelody() {
    // A melody: single notes, each with its own velocity, mixed with a chord.
    ChordMemory m;
    m.store(makeMemoryNote(72, 100));
    m.store(makeMemoryNote(74, 64));
    m.store(chord({60, 64, 67}, 90));
    m.store(makeMemoryNote(71, 30));
    m.rewind();
    const MemoryItem* a = m.next();
    CHECK(a->isNote() && a->notes[0] == 72 && a->velocity[0] == 100);
    CHECK(m.next()->velocity[0] == 64);
    CHECK(!m.next()->isNote());
    CHECK(m.next()->velocity[0] == 30);
    CHECK(itemLabel(*m.at(0)) == "C5" && itemLabel(*m.at(0), 3) == "C4");
    CHECK(itemLabel(*m.at(3)) == "B4");
}

static void testLabels() {
    CHECK(itemLabel(chord({60, 64, 67}, 90)) == "C");
    CHECK(itemLabel(chord({57, 60, 64}, 90)) == "Am");
    CHECK(itemLabel(chord({64, 67, 72}, 90)) == "C/E");          // first inversion
    CHECK(itemLabel(chord({60, 64, 67, 69}, 90)) == "C6");       // C6 = Am7's notes: the bass names it
    CHECK(itemLabel(chord({57, 60, 64, 67}, 90)) == "Am7");
    CHECK(itemLabel(chord({60, 65, 67}, 90)) == "Csus4");       // = Fsus2: the bass names it
    CHECK(itemLabel(chord({60, 61, 62}, 90)) == "?");
    CHECK(itemLabel(chord({60, 64, 67}, 90, "Lorelei")) == "Lorelei");
    const ChordIdentity id = identifyChord(chord({55, 60, 64}, 90));
    CHECK(id.found && id.root == 0 && id.type == mpk225::ChordType::Major && id.bass == 7);
}

static bool listHas(const FitSuggestion* s, unsigned n, const char* name) {
    for (unsigned i = 0; i < n; ++i)
        if (s[i].name == name) return true;
    return false;
}
static const FitSuggestion* find(const FitSuggestion* s, unsigned n, const char* name) {
    for (unsigned i = 0; i < n; ++i)
        if (s[i].name == name) return &s[i];
    return nullptr;
}

static void testFit() {
    // Hand-checked: C major, triad shapes, after C (C4 E4 G4).
    // Fsus2 (F G C): shares G, C (+12); motion E->F 1, F->E 1 (-6); root F is a fifth below C (+10) = 116.
    // Em (E G B): shares E, G (+12); motion C->B 1, B->C 1 (-6) = 106.
    // F5 (F C): shares C (+6); motion E->F 1, G->F 2, F->E 1 (-12); a fifth below (+10) = 104.
    // Dquartal (D G C F): shares G, C (+12); motion E->F 1, D 2, F 1 (-12) = 100; Gsus4 (G C D) and
    // Am (A C E) are 100 too, listed by root counted up from C: D, G, A.
    // Csus4 (C F G) is Fsus2's notes: listed once, as Fsus2.
    FitContext ctx;
    ctx.tonic = 0;
    ctx.scale = ScaleMode::Major;
    ctx.colour = ChordColour::Triads;
    const MemoryItem c = chord({60, 64, 67}, 100, "C");
    static FitSuggestion s[200];
    const unsigned n = rankNext(ctx, c, s, 64);
    CHECK(n >= 6);
    const char* top[] = {"Fsus2", "Em", "F5", "Dquartal", "Gsus4", "Am"};
    const int scores[] = {116, 106, 104, 100, 100, 100};
    for (unsigned i = 0; i < 6 && i < n; ++i) {
        CHECK(s[i].name == top[i]);
        CHECK(s[i].score == scores[i]);
    }
    if (n >= 7) CHECK(s[6].name == "F" && s[6].score == 98);
    CHECK(s[0].shared == 2 && s[0].motion == 2 && s[0].outside == 0);
    CHECK(!listHas(s, n, "C") && !listHas(s, n, "Csus4") && !listHas(s, n, "Csus2"));
    CHECK(!listHas(s, n, "Bb") && !listHas(s, n, "D"));  // outside the scale
    // Voice leading: each new note next to an old one.
    CHECK(s[0].count == 3 && s[0].notes[0] == 60 && s[0].notes[1] == 65 && s[0].notes[2] == 67);
    CHECK(s[1].count == 3 && s[1].notes[0] == 59 && s[1].notes[1] == 64 && s[1].notes[2] == 67);
    CHECK(s[2].count == 2 && s[2].notes[0] == 60 && s[2].notes[1] == 65);
    const FitSuggestion* am = find(s, n, "Am");
    CHECK(am && !am->numeral.empty());
    const FitSuggestion* dm = find(s, n, "Dm");
    CHECK(dm && dm->score == 70);
    const FitSuggestion* bdim = find(s, n, "Bdim");
    CHECK(bdim && bdim->score == 76);
    // A suggestion can be stored as it is.
    const MemoryItem next = s[0].item(90);
    CHECK(next.count == 3 && next.name == "Fsus2" && next.velocity[1] == 90);

    // A KEY change keeps the saved chord and changes what fits: in F major B is out, Bb is in.
    ChordMemory mem;
    mem.store(c);
    const MemoryItem before = *mem.at(0);
    ctx.tonic = 5;
    const unsigned nf = rankNext(ctx, *mem.at(0), s, 64);
    CHECK(*mem.at(0) == before && mem.at(0)->name == "C");
    CHECK(!listHas(s, nf, "Em") && !listHas(s, nf, "G") && listHas(s, nf, "Bb"));
    CHECK(nf > 0 && s[0].name == "Fsus2" && s[0].score == 120);  // F is now home (+4)
    CHECK(outsideCount(*mem.at(0), 5, ScaleMode::Major) == 0);
    CHECK(outsideCount(*mem.at(0), 9, ScaleMode::Major) == 2);  // A major: C and G are out
    CHECK(outsideCount(*mem.at(0), 0, ScaleMode::Chromatic) == 0);

    // Outside notes allowed: they are listed, 30 lower per note.
    ctx.tonic = 0;
    ctx.allowOutside = true;
    const unsigned no = rankNext(ctx, c, s, 200);
    const FitSuggestion* d = find(s, no, "D");
    CHECK(no > n && d && d->outside == 1);
    ctx.allowOutside = false;

    // Sevenths add the seventh shapes.
    ctx.colour = ChordColour::Sevenths;
    const unsigned n7 = rankNext(ctx, c, s, 200);
    CHECK(n7 > n && listHas(s, n7, "G7") && listHas(s, n7, "Am7"));

    // After a single note: no root terms, still a list.
    const unsigned n1 = rankNext(ctx, makeMemoryNote(60, 90), s, 8);
    CHECK(n1 == 8);
    // Nothing before, or no room: nothing.
    CHECK(rankNext(ctx, MemoryItem{}, s, 8) == 0);
    CHECK(rankNext(ctx, c, s, 0) == 0);
    ctx.tonic = 12;
    CHECK(rankNext(ctx, c, s, 8) == 0);
}

static std::vector<uint8_t> bytes(std::initializer_list<int> b) {
    std::vector<uint8_t> v;
    for (int x : b) v.push_back(static_cast<uint8_t>(x));
    return v;
}
static void append(std::vector<uint8_t>& a, const std::vector<uint8_t>& b) { a.insert(a.end(), b.begin(), b.end()); }

static void testMidiFile() {
    const std::vector<MemoryItem> list = {chord({60, 64, 67}, 100, "C"), makeMemoryNote(62, 80)};
    MidiExportOptions o;
    o.trackName = "Lorelei";
    o.stepTicks = 480;
    std::vector<uint8_t> want = bytes({'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0,
                                       'M', 'T', 'r', 'k', 0, 0, 0, 69});
    append(want, bytes({0x00, 0xFF, 0x03, 7, 'L', 'o', 'r', 'e', 'l', 'e', 'i',
                        0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20,
                        0x00, 0xFF, 0x58, 0x04, 0x04, 0x02, 0x18, 0x08,
                        0x00, 0xFF, 0x06, 0x01, 'C',
                        0x00, 0x90, 0x3C, 0x64, 0x00, 0x90, 0x40, 0x64, 0x00, 0x90, 0x43, 0x64,
                        0x83, 0x60, 0x80, 0x3C, 0x40, 0x00, 0x80, 0x40, 0x40, 0x00, 0x80, 0x43, 0x40,
                        0x00, 0x90, 0x3E, 0x50,
                        0x83, 0x60, 0x80, 0x3E, 0x40,
                        0x00, 0xFF, 0x2F, 0x00}));
    const std::vector<uint8_t> got = midiFileBytes(list, o);
    CHECK(got == want);
    if (got != want) {
        std::printf("  got %u bytes:", static_cast<unsigned>(got.size()));
        for (uint8_t b : got) std::printf(" %02X", b);
        std::printf("\n");
    }

    // Format 1: tempo, metre and markers in track 0 (ends at 960 = 87 40), notes in track 1.
    o.format = 1;
    const std::vector<uint8_t> f1 = midiFileBytes(list, o);
    CHECK(f1.size() == 14 + 8 + 36 + 8 + 49);
    if (f1.size() == 14 + 8 + 36 + 8 + 49) {
        CHECK(f1[9] == 1 && f1[11] == 2);
        CHECK(f1[21] == 36 && f1[14 + 8 + 36 + 7] == 49);
        const std::vector<uint8_t> end0 = bytes({0x00, 0xFF, 0x06, 0x01, 'C', 0x87, 0x40, 0xFF, 0x2F, 0x00});
        CHECK(std::equal(end0.begin(), end0.end(), f1.begin() + 14 + 8 + 36 - 10));
    }

    // A shorter gate: the note stops after 240 (81 70), the step ends 240 later.
    o.format = 0;
    o.gateTicks = 240;
    o.markers = false;
    const std::vector<uint8_t> g = midiFileBytes({makeMemoryNote(62, 80)}, o);
    const std::vector<uint8_t> tail = bytes({0x00, 0x90, 0x3E, 0x50, 0x81, 0x70, 0x80, 0x3E, 0x40, 0x81, 0x70, 0xFF, 0x2F, 0x00});
    CHECK(g.size() == 14 + 8 + 26 + 14 && std::equal(tail.begin(), tail.end(), g.end() - 14));

    // An empty list is a valid file with no notes.
    o.gateTicks = 0;
    const std::vector<uint8_t> e = midiFileBytes({}, o);
    CHECK(e.size() == 14 + 8 + 26 + 4 && e[e.size() - 3] == 0xFF && e[e.size() - 2] == 0x2F);

    // Bad options or a bad item: no bytes.
    MidiExportOptions bad = o;
    bad.bpm = 10;
    CHECK(midiFileBytes(list, bad).empty());
    bad = o; bad.stepTicks = 0;
    CHECK(midiFileBytes(list, bad).empty());
    bad = o; bad.stepTicks = 480 * 17;
    CHECK(midiFileBytes(list, bad).empty());
    bad = o; bad.gateTicks = 481; bad.stepTicks = 480;
    CHECK(midiFileBytes(list, bad).empty());
    bad = o; bad.channel = 16;
    CHECK(midiFileBytes(list, bad).empty());
    bad = o; bad.format = 2;
    CHECK(midiFileBytes(list, bad).empty());
    bad = o; bad.trackName = "Tab\there";
    CHECK(midiFileBytes(list, bad).empty());
    bad = o; bad.ppq = 0;
    CHECK(midiFileBytes(list, bad).empty());
    CHECK(midiFileBytes({MemoryItem{}}, o).empty());

    // Channel 10 (9) and tempo 90 (666667 us = 0A 2C 2B).
    o.channel = 9;
    o.bpm = 90;
    const std::vector<uint8_t> ch = midiFileBytes({makeMemoryNote(36, 127)}, o);
    CHECK(ch.size() > 40 && ch[22 + 11 + 4] == 0x0A && ch[22 + 11 + 5] == 0x2C && ch[22 + 11 + 6] == 0x2B);
    CHECK(ch[22 + 26 + 1] == 0x99);
}

static void testChordSheet() {
    const std::vector<MemoryItem> list = {chord({60, 64, 67}, 100, "C"), makeMemoryNote(62, 80)};
    MidiExportOptions o;
    o.trackName = "Lorelei";
    o.stepTicks = 480;
    const std::string want =
        "Lorelei\n"
        "120 BPM, 4/4, 2 steps of 1 beat each\n"
        "\n"
        "C  D4\n"
        "\n"
        "1  C   C4 E4 G4\n"
        "2  D4  D4\n";
    const std::string got = chordSheet(list, o);
    CHECK(got == want);
    if (got != want) std::printf("  got:\n%s", got.c_str());
    CHECK(chordSheet({}, o) == "Lorelei\n120 BPM, 4/4, no steps\n");

    // Step lengths.
    o.stepTicks = 1920; CHECK(stepLengthText(o) == "1 bar");
    o.stepTicks = 3840; CHECK(stepLengthText(o) == "2 bars");
    o.stepTicks = 960;  CHECK(stepLengthText(o) == "2 beats");
    o.stepTicks = 240;  CHECK(stepLengthText(o) == "240 ticks");

    // Ten steps: 8 labels to a line, numbers right-aligned to two places.
    std::vector<MemoryItem> ten;
    for (int i = 0; i < 10; ++i) ten.push_back(makeMemoryNote(static_cast<uint8_t>(60 + i), 90));
    o.stepTicks = 1920;
    const std::string sheet = chordSheet(ten, o);
    CHECK(sheet.find("10 steps of 1 bar each\n\nC4  C#4  D4  Eb4  E4  F4  F#4  G4\nAb4  A4\n\n") != std::string::npos);
    CHECK(sheet.find("\n 1  C4   C4\n") != std::string::npos);
    CHECK(sheet.find("\n10  A4   A4\n") != std::string::npos);
    CHECK(sheet.find(" \n") == std::string::npos);  // no trailing spaces
    MidiExportOptions bad = o;
    bad.bpm = 0;
    CHECK(chordSheet(list, bad).empty());
}

static void testSaveLoad() {
    ChordMemory m;
    m.store(chord({60, 64, 67}, 100, "C"));
    m.store(makeMemoryNote(62, 80));
    m.store(chord({69, 72, 76, 79}, 55));
    m.store(chord({55, 62, 67, 71, 74, 78}, 127, "Lorelei"));
    m.setWrap(false);
    const std::string text = m.saveLines();
    CHECK(text.find("memwrap=off\n") != std::string::npos);
    CHECK(text.find("memitem=60:100,64:100,67:100|C\n") != std::string::npos);
    CHECK(text.find("memitem=62:80\n") != std::string::npos);
    CHECK(text.find("memitem=69:55,72:55,76:55,79:55\n") != std::string::npos);

    ChordMemory back;
    back.store(makeMemoryNote(1, 1));
    CHECK(back.loadText(text) == 0);
    CHECK(back.items() == m.items() && !back.wrap() && !back.canUndo() && back.cursor() == -1);
    CHECK(back.saveLines() == text);

    // Inside a whole settings file: other lines left alone, mem lines read in order, Windows line ends,
    // spaces and upper case in keys as the settings reader allows.
    const std::string ini =
        "# Leia settings\r\n"
        "tonic=C\r\n"
        "pin=60:60,64,67\r\n"
        "  MemItem = 62:80\r\n"
        "memitem=60:100,64:100,67:100|C\r\n"
        "MEMWRAP=ON\r\n";
    CHECK(back.loadText(ini) == 0);
    CHECK(back.size() == 2 && back.at(0)->notes[0] == 62 && back.at(1)->name == "C" && back.wrap());

    // Bad lines are skipped and counted; good ones still load.
    const std::string broken =
        "memitem=60:100,60:90\n"       // a note twice
        "memitem=128:1\n"              // note out of range
        "memitem=60:0\n"               // velocity 0
        "memitem=60:128\n"             // velocity out of range
        "memitem=60\n"                 // no velocity
        "memitem=\n"                   // nothing
        "memitem=60:100|\n"            // empty name
        "memitem=60:100|a|b\n"         // '|' in the name
        "memitem=60:1,61:1,62:1,63:1,64:1,65:1,66:1\n"  // seven notes
        "memitem=60:100,,62:100\n"     // empty part
        "memitem=x:100\n"
        "memitem=0060:100\n"           // four digits
        "memwrap=maybe\n"
        "memfoo=1\n"
        "memitem\n"                    // no '='
        "memitem=61:99|Lorelei\n";
    ChordMemory b;
    CHECK(b.loadText(broken) == 15);
    CHECK(b.size() == 1 && b.at(0)->notes[0] == 61 && b.at(0)->name == "Lorelei");

    // Line by line through applyLine (how the settings reader will call it).
    ChordMemory l;
    l.store(makeMemoryNote(5, 5));
    l.beginLoad();
    CHECK(l.empty() && !l.canUndo());
    CHECK(l.applyLine("memitem", "64:70|E"));
    CHECK(l.applyLine("memwrap", "off") && !l.wrap());
    CHECK(!l.applyLine("tonic", "C"));
    CHECK(l.size() == 1 && l.at(0)->name == "E");
}

int main() {
    quietFailures();
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    void (*const tests[])() = {testItems, testPaging,  testStepping,   testEdits,   testMelody,
                               testLabels, testFit,    testMidiFile,   testChordSheet, testSaveLoad};
    const char* names[] = {"items", "paging", "stepping", "edits", "melody",
                           "labels", "fit", "midi file", "chord sheet", "save and load"};
    for (unsigned i = 0; i < sizeof(tests) / sizeof(tests[0]); ++i) {
        std::printf("%s\n", names[i]);
        tests[i]();
    }
    if (failures == 0) std::printf("test_chord_memory: all passed\n");
    return failures;
}
