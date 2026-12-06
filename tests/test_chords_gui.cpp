// Host tests for the Leia window (include/ChordsGui.h): font, palettes, layout, keyboard focus,
// chord knob learn, window settings in the .ini, presets (include/ChordPresets.h), PNG output and the
// demo states.
// With a folder argument it also writes the mockups there:
//   test_chords_gui design/chords-gui/mockups
// With --write-presets <file> it only writes the built-in preset table (include\BuiltinPresets.h).
#include "ChordPresets.h"
#include "PlayPadGui.h"
#include "PresetMenu.h"
#include "PopupMenuGui.h"
#include "../tools/presets/BuiltinPresetGenerator.h"
#include <stdio.h>
#include <string.h>
#include <optional>
#include <set>
#ifdef _WIN32
#include <process.h>
#define test_getpid _getpid
#else
#include <unistd.h>
#define test_getpid getpid
#endif
using namespace chordsgui;
using namespace leiahelp;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static ChordRouter appRouter() {
    ChordRouter r;
    applyAppDefaults(r);
    return r;
}

struct Sink {
    std::vector<uint32_t> msgs;
    void operator()(uint32_t m) { msgs.push_back(m); }
};

static uint32_t cc(uint8_t ch, uint8_t num, uint8_t val) {
    return static_cast<uint32_t>(0xB0u | ch) | (static_cast<uint32_t>(num) << 8) | (static_cast<uint32_t>(val) << 16);
}

static void testFont() {
    CHECK(textW("") == 0);
    CHECK(textW("A") == 5);
    CHECK(textW("ABC") == 17);
    CHECK(textW("AB", 2) == 22);
    // UTF-8: degree, o-stroke, triangles, check mark each take one cell.
    CHECK(glyphs("C\xC2\xB0").size() == 2 && glyphs("C\xC2\xB0")[1] == kGlyphDegree);
    CHECK(glyphs("\xC3\xB8")[0] == kGlyphHalfDim);
    CHECK(glyphs("\xE2\x96\xB2")[0] == kGlyphUp);
    CHECK(glyphs("\xE2\x96\xBC")[0] == kGlyphDown);
    CHECK(glyphs("\xE2\x9C\x93")[0] == kGlyphCheck);
    CHECK(glyphs("\xE2\x99\xAD")[0] == 'b');
    CHECK(glyphs("\xE2\x86\x92")[0] == '>');
    CHECK(glyphs("\xE4\xB8\xAD")[0] == '?');
    CHECK(glyphs("\xC2").size() == 1);  // cut-off sequence does not run past the end
    // Fitting.
    CHECK(fitGlyphs(glyphs("HELLO"), 29).size() == 5);
    const std::vector<int> cut = fitGlyphs(glyphs("HELLO WORLD"), 40);
    CHECK(glyphsW(cut.size()) <= 40 && cut.back() == '.');
    CHECK(fitText("HELLO WORLD", 40).find("...") != std::string::npos);
    // Every chord type's name, on the longest root names, fits a 55 px note tile (squeezed if needed),
    // and fits the list's 74 px name column at normal spacing.
    for (unsigned t = 0; t < static_cast<unsigned>(ChordType::Count); ++t)
        for (int root : {1, 3, 6, 8, 10}) {
            char name[48];
            formatChordName(name, sizeof(name), static_cast<uint8_t>(root), static_cast<ChordType>(t), static_cast<uint8_t>(root));
            const size_t n = glyphs(name).size();
            if (squeezedW(glyphs(compactTileChordName(name)).size()) > 51) printf("LONG CHORD: type=%u name=%s width=%d\n",t,name,static_cast<int>(squeezedW(n)));
            CHECK(squeezedW(glyphs(compactTileChordName(name)).size()) <= 55 - 4);
            CHECK(glyphsW(n) <= 74);
        }
    // Every glyph of every font stays inside its columns.
    for (const FontData* f : {&kFont5x9, &kFont6x10, &kFont7x13})
        for (int i = 0; i < (kFontLast - kFontFirst + 1) * f->h; ++i) CHECK((f->rows[i] & ~((1u << f->w) - 1u)) == 0);
    // The same letter shape at every drawn size. A capital H fills the font's width and capital height, and
    // its width to height stays within 0.05 of the 5 : 7 of 1X (0.71; 6 : 8 is 0.75, 7 : 10 is 0.70). A
    // lowercase x is the same share of a capital, again within 0.05 of 5 : 7. Strokes stay 1 px (the stem
    // of L), and the letter box has room below the baseline.
    for (const Metrics& m : kMetrics) {
        const FontData* f = m.font;
        const auto row = [f](char ch, int y) { return static_cast<unsigned>(f->rows[(ch - kFontFirst) * f->h + y]); };
        const auto inkRows = [&](char ch) {
            int n = 0;
            for (int y = 0; y < f->h; ++y) n += row(ch, y) != 0;
            return n;
        };
        unsigned across = 0;
        for (int y = 0; y < f->h; ++y) across |= row('H', y);
        const int capW = across == (1u << f->w) - 1u ? f->w : 0, capH = inkRows('H'), xH = inkRows('x');
        CHECK(capW == f->w && capH == f->cap && f->h > f->cap);
        CHECK(20 * std::abs(7 * capW - 5 * capH) <= 7 * capH);  // |width / height - 5 / 7| <= 0.05
        CHECK(20 * std::abs(7 * xH - 5 * capH) <= 7 * capH);    // |x height / capital height - 5 / 7| <= 0.05
        for (int y = 0; y < f->cap - 1; ++y) CHECK(row('L', y) == 1u << (f->w - 1));
        if (m.id == 0) CHECK(capW == 5 && capH == 7 && xH == 5);
    }
    // A drawn letter lands where expected and in the right colour.
    Canvas c(20, 12, R_BG);
    drawText(c, 1, 1, "I", R_TEXT);
    int lit = 0;
    for (uint8_t p : c.px) lit += p == R_TEXT;
    CHECK(lit > 4);
    CHECK(c.at(0, 0) == R_BG && c.at(19, 11) == R_BG);
}

static void testPalettes() {
    for (int t = 0; t < 2; ++t) {
        const uint32_t* p = palette(t == 1);
        std::set<uint32_t> seen(p, p + 16);
        CHECK(seen.size() == 16);
        for (int i = 0; i < 16; ++i) CHECK(p[i] <= 0xFFFFFFu);
    }
    // Readable: text vs face and lit display vs display background differ strongly in brightness.
    auto luma = [](uint32_t c) { return ((c >> 16) & 255u) * 299u + ((c >> 8) & 255u) * 587u + (c & 255u) * 114u; };
    for (int t = 0; t < 2; ++t) {
        const uint32_t* p = palette(t == 1);
        const long a = static_cast<long>(luma(p[R_TEXT])), b = static_cast<long>(luma(p[R_FACE]));
        const long d = static_cast<long>(luma(p[R_DISP_ON])), e = static_cast<long>(luma(p[R_DISP_BG]));
        CHECK(labs(a - b) > 90000);
        CHECK(labs(d - e) > 90000);
    }
}

static void testLayout() {
    for (int d = 0; d < 2; ++d) {
        View v;
        v.labelsInside = d != 0;
        const int H = layout(v).h;
        const std::vector<Control> cs = controls(v);
        CHECK(static_cast<int>(cs.size()) == C_COUNT);
        for (int i = 0; i < C_COUNT; ++i) {
            const Control& c = cs[static_cast<size_t>(i)];
            CHECK(c.id == i);
            if (!c.visible) continue;
            CHECK(c.r.w > 0 && c.r.h > 0);
            CHECK(c.r.x >= 0 && c.r.y >= 0 && c.r.x + c.r.w <= kW && c.r.y + c.r.h <= H);
            if (c.kind != Kind::Tile && c.kind != Kind::List && c.kind != Kind::Logo)
                CHECK(c.kind == Kind::Picker || c.kind == Kind::Edit || textW(c.label) <= c.r.w - 6);
        }
        // No two controls overlap (the focus ring needs 2 px around each, so check with a 1 px margin).
        for (int i = 0; i < C_COUNT; ++i)
            for (int j = i + 1; j < C_COUNT; ++j) {
                if (!cs[static_cast<size_t>(i)].visible || !cs[static_cast<size_t>(j)].visible) continue;
                const Rect a = cs[static_cast<size_t>(i)].r, b = cs[static_cast<size_t>(j)].r;
                const bool overlap = a.x < b.x + b.w + 1 && b.x < a.x + a.w + 1 && a.y < b.y + b.h + 1 && b.y < a.y + a.h + 1;
                if (overlap) printf("overlap %d %d\n", i, j);
                CHECK(!overlap);
            }
    }
    View v;
    const std::vector<Control> cs = controls(v);
    CHECK(hitTest(cs, cellX(3) + 8, kRowKey + 4) == C_OFF);
    CHECK(hitTest(cs, colX(3) + 5, kTileY + 10) == C_TILE0 + 3);
    CHECK(hitTest(cs, kW / 2, kListY + 40) == C_LIST);
    CHECK(hitTest(cs, kTitleX + 20, 10) == C_LOGO);
    CHECK(hitTest(cs, kW / 2, kVfdY + 20) == -1);      // the display is not a control
    {
        View fv;
        fv.labelsInside = false;
        CHECK(hitTest(controls(fv), kMargin + 2, layout(false).rowKey - kPitch + 5) == -1);  // nor is a label row (variant F)
    }
    CHECK(hitTest(cs, cellX(4) + 20, kRowPorts + 5) == C_NEVER_SEND);  // the NEVER SEND tick box is a control
    CHECK(hitTest(cs, cellX(0) + 20, kRowActions + 5) == C_KEEP);
    CHECK(hitTest(cs, cellX(0) + 20, kRowTrail + 5) == -1);  // nor the LAST PLAYED label
    CHECK(hitTest(cs, cellX(2) + 20, kRowTrail + 5) == C_TRAIL0 + 1);  // the five cells start in cell 1
    // FREE disables colour and range, enables family and snap.
    v.mode = 2;
    const std::vector<Control> fs = controls(v);
    CHECK(!fs[C_COLOUR].enabled && !fs[C_RANGE].enabled && fs[C_FAMILY].enabled && fs[C_SNAP].enabled);
    v.mode = 1;
    const std::vector<Control> ss = controls(v);
    CHECK(ss[C_COLOUR].enabled && !ss[C_FAMILY].enabled && !ss[C_SNAP].enabled);
}

// The grid (design/chords-gui/DESIGN.md, "Grid"): at 1X twelve 55 px columns on a 59 px pitch from x 8,
// paired into six 114 px cells; rows on a 19 px pitch from y 29. Checked for both layouts, for every
// drawn size (1X, 1.2X, 1.5X: main runs this under each) and every whole-number enlargement of it
// (t = the multiplier in tenths, mapped like the app: x * t / 10); each canvas pixel becomes a k by k
// block there, so the scaled edges stay exact.
static bool onColumnLeft(int x) { return x >= kMargin && (x - kMargin) % kColPitch == 0 && x <= colX(11); }
static bool onColumnRight(int x) { return onColumnLeft(x - kColW); }
static bool onRow(int y) { return y >= rowY(0) && (y - rowY(0)) % kPitch == 0; }

static void checkGrid(bool inside, int t) {
    auto sc = [t](int v) { return v * t / 10; };
    const Layout& lay = layout(inside);
    View v;
    v.labelsInside = inside;
    v.protectInput = true;
    const std::vector<Control> cs = controls(v);
    // Every box starts on a column's left edge and ends on a column's right edge (scaled, the same
    // scaled edges), and every box below the title bar starts on a row. Hidden (off-canvas) boxes
    // are not drawn and take no room.
    std::vector<Rect> boxes;
    for (const Control& c : cs) {
        CHECK(c.visible == !offCanvas(c.id));
        if (c.kind != Kind::Logo && c.visible) boxes.push_back(c.r);
    }
    boxes.push_back(lay.vfd);
    // Exception: the approved four-mode region divides the existing right three cells into
    // four equal radios. Check all internal boundaries, gaps, widths and the outer grid.
    const int modeX = cellX(3), modeW = cellsW(3), radioW = modeW - 3*kGap;
    for (int i = 0; i < 4; ++i) {
        const Rect q = lay.r[C_OFF+i];
        const int left = modeX + (radioW*i)/4 + i*kGap;
        const int right = modeX + (radioW*(i+1))/4 + i*kGap;
        CHECK(q.x == left && q.x+q.w == right && q.y == lay.rowKey && q.h == kCtlH);
        CHECK(sc(q.x) == sc(left) && sc(q.x+q.w) == sc(right));
        CHECK(q.w >= radioW/4 && q.w <= (radioW+3)/4);
        if (i) CHECK(q.x == lay.r[C_OFF+i-1].x+lay.r[C_OFF+i-1].w+kGap);
    }
    CHECK(lay.r[C_OFF].x == modeX && lay.r[C_SKETCH_MODE].x+lay.r[C_SKETCH_MODE].w == modeX+modeW);
    for (const Rect& r : boxes) {
        if (r.y == lay.rowKey && r.x >= modeX) {
            bool exact = false;
            for (int i = C_OFF; i <= C_SKETCH_MODE; ++i)
                if (r.x==lay.r[i].x && r.w==lay.r[i].w && r.h==lay.r[i].h) exact=true;
            CHECK(exact && onRow(r.y));
            continue;
        }
        if (!onColumnLeft(r.x) || !onColumnRight(r.x + r.w)) printf("off grid x: %d..%d\n", r.x, r.x + r.w);
        CHECK(onColumnLeft(r.x) && onColumnRight(r.x + r.w));
        const int k0 = (r.x - kMargin) / kColPitch, k1 = (r.x + r.w - kColW - kMargin) / kColPitch;
        CHECK(sc(r.x) == sc(colX(k0)) && sc(r.x + r.w) == sc(colX(k1) + kColW));
        if (r.y > kHeadH) CHECK(onRow(r.y));
    }
    // One size for each kind: controls one height (15 px at 1X); buttons, tick boxes and radio buttons one cell;
    // pickers one or two cells (exception 7); the name field two cells; tiles one column. The NEVER SEND
    // tick box is two cells (exception 6).
    for (const Control& c : cs) {
        CHECK(c.r.x == lay.r[c.id].x && c.r.y == lay.r[c.id].y && c.r.w == lay.r[c.id].w && c.r.h == lay.r[c.id].h);
        if (!c.visible) continue;
        switch (c.kind) {
            case Kind::Button:
            case Kind::Toggle:
                // Exception 18: the sketch header is two cells of text (Q230 A).
                if (c.id == C_SKETCH) {
                    CHECK(c.r.w == cellsW(2) && c.r.h == kCtlH && c.r.x == kMargin && c.r.y == lay.rowMemActions);
                    break;
                }
                if (c.id == C_NEVER_SEND) {
                    CHECK(c.r.w == cellsW(2) && c.r.h == kCtlH && c.r.x == cellX(4));
                    break;
                }
                // Exception 15: the eight sketch cells are one column wide (keep-chords: PAGE < and > are cells 4-5
                // of the sketch header row).
                if (c.id >= C_MEM0 && c.id < C_MEM0 + kMemCells) {
                    CHECK(c.r.w == kTileW && c.r.h == kCtlH && c.r.x == colX(c.id - C_MEM0) && c.r.y == lay.rowMem);
                    break;
                }
                [[fallthrough]];
            case Kind::Radio:
                if (c.id >= C_OFF && c.id <= C_SKETCH_MODE) {
                    CHECK(c.r.w >= radioW/4 && c.r.w <= (radioW+3)/4 && c.r.h == kCtlH);
                    CHECK(c.kind == Kind::Radio && c.r.y == lay.rowKey);
                } else CHECK(c.r.w == cellsW(1) && c.r.h == kCtlH && (c.r.x - kMargin) % (2 * kColPitch) == 0);
                break;
            // Pickers are one or two cells (the PRESET picker in the title bar is two).
            case Kind::Picker:
                CHECK((c.r.w == cellsW(1) || c.r.w == cellsW(2) || ((c.id == C_VOICING || c.id == C_LAYOUT) && c.r.w == cellsW(3))) && c.r.h == kCtlH);
                break;
            case Kind::Edit: CHECK(c.r.w == cellsW(2) && c.r.h == kCtlH); break;
            case Kind::Tile: CHECK(c.r.w == kTileW && c.r.h == kTileH); break;
            default: break;
        }
    }
    // Exception 6: the planned never-send tick box is the only two-cell toggle.
    CHECK(lay.r[C_NEVER_SEND].w == cellsW(2) && lay.r[C_NEVER_SEND].x == cellX(4) && lay.r[C_NEVER_SEND].y == lay.rowPorts);
    // Exception 1: the one title-bar button, MENU, is one cell in cell 5, centred in the bar (at 1X 4 px from
    // the top of the 24 px bar; a spare pixel goes below), and ends on the right margin like every row below
    // it. Nothing else is in the bar but the logo.
    CHECK(lay.r[C_MENU].y == (kHeadH - kCtlH) / 2 && lay.r[C_MENU].h == kCtlH);
    if (gM.id == 0) CHECK(lay.r[C_MENU].y == 4 && kHeadH == 24);
    CHECK(lay.r[C_MENU].x == cellX(5) && lay.r[C_MENU].w == cellsW(1) && lay.r[C_MENU].x + lay.r[C_MENU].w == kMargin + kContentW);
    for (int c = 0; c < C_COUNT; ++c)
        if (c != C_LOGO && c != C_PRESET && c != C_MENU && c != C_PANIC && !offCanvas(c)) CHECK(lay.r[c].y >= kHeadH);
    CHECK(lay.r[C_LOGO].x + lay.r[C_LOGO].w <= cellX(2));
    // Every row of boxes fills all six cells, from the left margin to the right margin, with kGap between.
    std::vector<int> rowTops = {lay.rowPorts, lay.rowKey,  lay.rowPlay,    lay.rowMode,  lay.rowFree, lay.rowStrum,
                                lay.rowActions, lay.rowTrail, lay.rowMemActions, lay.rowMem, lay.rowFit};
    for (int y : rowTops) {
        std::vector<Rect> row;
        for (const Rect& r : boxes)
            if (r.y == y && r.h == kCtlH) row.push_back(r);
        std::sort(row.begin(), row.end(), [](const Rect& a, const Rect& b) { return a.x < b.x; });
        const bool labelled = y == lay.rowTrail || y == lay.rowFit;  // label in cell 0, boxes in 1-5
        if (y == lay.rowMem) {  // keep-chords: the eight sketch cells, columns 0-7; columns 8-11 are empty
            CHECK(row.size() == 8 && row.front().x == kMargin && row.back().x + row.back().w == colX(7) + kTileW);
            continue;
        }
        // Exception 21: the SMART row ends with LEAD TO in cell 4; its cell 5 is empty (STRUM has its own row).
        const int rightEdge = kW - kMargin;
        CHECK(!row.empty() && row.front().x == (labelled ? cellX(1) : kMargin) && row.back().x + row.back().w == rightEdge);
        int cells = 0;
        for (size_t i = 0; i < row.size(); ++i) {
            cells += row[i].w == kTileW ? 0 : (row[i].w + kGap) / (cellsW(1) + kGap);
            if (i) CHECK(row[i].x - (row[i - 1].x + row[i - 1].w) == kGap);
        }
        if (y == lay.rowKey) {
            CHECK(row.size() == 6);
            if (row.size() == 6) {
                CHECK(row[0].w == cellsW(1) && row[1].w == cellsW(2));
                CHECK(row[2].x == modeX && row[5].x+row[5].w == modeX+modeW);
                CHECK(row[2].w+row[3].w+row[4].w+row[5].w == radioW);
            }
            continue;
        }
        const int want = y == lay.rowMem ? 1 : labelled ? 5 : 6;  // the memory row: ten one-column boxes and STORE
        if (y == lay.rowMem) CHECK(row.size() == 11);
        if (cells != want) printf("row y=%d fills %d cells\n", y, cells);
        CHECK(cells == want);
    }
    // The tiles fill the content width, one per column.
    for (int i = 0; i < 12; ++i) CHECK(lay.r[C_TILE0 + i].x == colX(i) && lay.r[C_TILE0 + i].y == lay.rowTiles);
    // Full-width blocks share the margins.
    for (const Rect& r : {lay.vfd, lay.list}) CHECK(sc(r.x) == sc(kMargin) && sc(r.x + r.w) == sc(kW - kMargin));
    // Rows: every row top on the pitch, in order, one pitch apart except where a block spans rows; a
    // block's height is whole rows less one gap.
    CHECK(!lay.rows.empty() && lay.rows.front() == rowY(0));
    for (size_t i = 0; i < lay.rows.size(); ++i) {
        CHECK(onRow(lay.rows[i]));
        if (i) CHECK(lay.rows[i] > lay.rows[i - 1]);
    }
    CHECK((kVfdH + kGap) % kPitch == 0 && (kTileH + kGap) % kPitch == 0 && (kListH + kGap) % kPitch == 0);
    CHECK(lay.vfd.y == lay.rowPorts + kPitch);
    CHECK(lay.rowKey == lay.vfd.y + kVfdH + kGap + (inside ? 0 : kPitch));
    // Candidate E: stable row pitch, input mapping first, whole-cell controls only.
    CHECK(lay.rowFree == lay.rowMode + (inside ? 1 : 2) * kPitch && lay.rowStrum == lay.rowFree + (inside ? 1 : 2) * kPitch);
    CHECK(lay.rowCaption == lay.rowStrum + kPitch);
    CHECK(lay.r[C_LAYOUT].x == cellX(0) && lay.r[C_LAYOUT].w == cellsW(3) && lay.r[C_LAYOUT].y == lay.rowPlay);
    CHECK(lay.r[C_VOICING].x == cellX(0) && lay.r[C_VOICING].w == cellsW(3) && lay.r[C_VOICING].y == lay.rowFree);
    CHECK(lay.r[C_STRUM].x == cellX(0) && lay.r[C_STRUM].w == cellsW(1) && lay.r[C_STRUM].y == lay.rowStrum);
    CHECK(lay.r[C_STRUM_RATE].x == cellX(1) && lay.r[C_STRUM_RATE].w == cellsW(1) && lay.r[C_STRUM_RATE].y == lay.rowStrum);
    CHECK(lay.r[C_SYNC].x == cellX(2) && lay.r[C_SYNC].w == cellsW(1) && lay.r[C_SYNC].y == lay.rowStrum);
    CHECK(lay.r[C_STRUM_DIR].x == cellX(3) && lay.r[C_STRUM_DIR].w == cellsW(2) && lay.r[C_STRUM_DIR].y == lay.rowStrum);
    CHECK(lay.r[C_STRUM_LENGTH].x == cellX(5) && lay.r[C_STRUM_LENGTH].w == cellsW(1) && lay.r[C_STRUM_LENGTH].y == lay.rowStrum);
    CHECK(lay.r[C_STRUM_RATE].x + lay.r[C_STRUM_RATE].w + kGap == lay.r[C_SYNC].x);
    // strum-plan.md 2.5: the CLOCK readout, under FREE, fits to the display's right text edge.
    {
        const int xc = cellX(4) + kPanelTextDx + 2 * kColPitch, x1 = lay.vfd.x + lay.vfd.w - kPanelTextDx;
        for (const char* s : {"CLOCK 300.0 BPM", "CLOCK STOPPED", "CLOCK --", "CLOCK X"}) CHECK(textW(s) <= x1 - xc);
    }
    if (inside) CHECK(lay.rowStrum == kRowStrum && kRowStrum == (gM.id == 0 ? 200 : gM.id == 1 ? 231 : 304));
    CHECK(lay.r[C_FAMILY].x == cellX(3) && lay.r[C_FAMILY].w == cellsW(2) && lay.r[C_FAMILY].y == lay.rowPlay);
    CHECK(lay.r[C_SNAP].x == cellX(5) && lay.r[C_SNAP].w == cellsW(1) && lay.r[C_SNAP].y == lay.rowPlay);
    for (int c : {C_COLOUR, C_RANGE, C_TARGET}) CHECK(lay.r[c].w == cellsW(2));
    CHECK(lay.r[C_VOICING].w == cellsW(3) && lay.r[C_LAYOUT].w == cellsW(3));
    for (int i=0; i<3; ++i) { const int id = C_BASS+i; CHECK(lay.r[id].x == cellX(3+i) && lay.r[id].y == lay.rowFree && lay.r[id].w == cellsW(1)); }
    CHECK(lay.rowTiles == lay.rowCaption + kPitch && lay.rowFit == lay.rowTiles + kTileH + kGap && lay.rowListTitle == lay.rowFit + kPitch);
    CHECK(lay.list.y == lay.rowListTitle + kPitch && lay.rowActions == lay.list.y + kListH + kGap);
    CHECK(lay.rowTrail == lay.rowActions + kPitch && lay.rowMemActions == lay.rowTrail + kPitch);
    CHECK(lay.rowMem == lay.rowMemActions + kPitch);
    CHECK(lay.foot == lay.rowMem + kPitch);
    // Labels sit flush with the left edge of the box one row below them, and fit inside it.
    CHECK(inside ? lay.labels.empty() : lay.labels.size() == 14);
    for (const LayoutLabel& l : lay.labels) {
        bool found = false;
        for (const Rect& r : boxes)
            if (r.x == l.x && r.y == l.y - kTextDy + kPitch && textW(l.text) <= r.w) found = true;
        if (!found) printf("label %s has no box below it\n", l.text);
        CHECK(found);
    }
    // Row tops match the named constants (the app's layout D, names inside) or the review's figures
    // (variant F, names above).
    if (inside) {
        CHECK(lay.rowPorts == kRowPorts && lay.vfd.y == kVfdY && lay.rowKey == kRowKey);
        CHECK(lay.rowPlay == kRowPlay && lay.rowMode == kRowMode && lay.rowFree == kRowFree && lay.rowCaption == kRowCaption &&
              lay.rowTiles == kTileY);
        CHECK(lay.rowListTitle == kRowListTitle && lay.list.y == kListY && lay.rowActions == kRowActions);
        CHECK(lay.rowTrail == kRowTrail);
        CHECK(lay.rowMemActions == kRowMemActions && lay.rowMem == kRowMem && lay.rowFit == kRowFit);
        const int wantH[kMetricsCount] = {590, 683, 899};
        CHECK(lay.foot == kFootY && lay.h == kH && lay.h == wantH[gM.id]);
        CHECK(lay.listRow0 == kListRow0 && lay.list.h == kListRect.h && lay.vfd.h == kVfdRect.h);
        CHECK(lay.list.y == kListRect.y && lay.vfd.y == kVfdRect.y);
    } else if (gM.id == 0) {
        // Variant F at 1X: the lower rows follow one pitch apart, as in layout B.
        CHECK(lay.rowTrail == lay.rowActions + kPitch && lay.rowMemActions == lay.rowTrail + kPitch);
        CHECK(lay.rowMem == lay.rowMemActions + kPitch && lay.foot == lay.rowMem + kPitch);
        CHECK(lay.h == kHAbove && lay.h == 704);
    } else {
        CHECK(lay.h == kHAbove && lay.h == kH + 6 * kPitch);  // six label rows: ports, key, play, mode, FREE, STRUM
    }
    // The bottom margin equals the side margins (exception 4: the footer has its own pitch, 12 px at 1X).
    CHECK(sc(lay.h) - sc(lay.foot + (kFootLines - 1) * kFootPitch + kFontH) == sc(kMargin));
    // Exception 9: 13 list rows (11 px each at 1X) fill the eight-row list box.
    CHECK(kListRows == 13 && kListPadTop + kListRows * kListRowH + gM.listPadBottom == lay.list.h);
}

// SKETCH is always shown (Q230 A): every sketch control is visible and has its room; the header in cells
// 0-1 is text, not a button: never focused (Tab and the arrows pass it by), its label is the sketch's
// state. One window height (no shut size).
static void testSketchAlwaysShown() {
    for (bool inside : {false, true}) {
        View v;
        v.labelsInside = inside;
        v.memCanStep = v.memCanUndo = v.memCanRedo = true;  // a list with something in it
        const std::vector<Control> cs = controls(v);
        const Layout& lay = layout(inside);
        CHECK(cs[C_SKETCH].visible && !canFocus(cs[C_SKETCH]) && !cs[C_SKETCH].on);
        CHECK(lay.r[C_SKETCH].x == cellX(0) && lay.r[C_SKETCH].w == cellsW(2) && lay.r[C_SKETCH].y == lay.rowMemActions);
        for (int id = C_STORE; id < C_COUNT; ++id) {
            const Control& k = cs[static_cast<size_t>(id)];
            CHECK(k.visible == !offCanvas(id));
            if (!k.visible) continue;
            if (id == C_STORE || id == C_MEM_REDO || id == C_CLEAR_SKETCH) CHECK(lay.r[id].y == lay.rowActions);  // keep-chords: the actions row
            else CHECK(id >= C_FIT0 ? lay.r[id].y == lay.rowFit : lay.r[id].y >= lay.rowMemActions && lay.r[id].y <= lay.rowMem);
            CHECK(hitTest(cs, k.r.x + k.r.w / 2, k.r.y + k.r.h / 2) == id);
        }
        CHECK(lay.rowMem == lay.rowMemActions + kPitch && lay.rowFit + kPitch == lay.rowListTitle && lay.foot == lay.rowMem + kPitch);
        int f = C_STORE;
        for (int step = 0; step < C_COUNT * 2; ++step) {
            f = tabNext(cs, f, step % 3 == 0);
            CHECK(f != C_SKETCH);
        }
        for (int from : std::initializer_list<int>{C_TRAIL0, C_TRAIL0 + 2, C_MEM0, C_MEM0 + 1, C_STORE})
            for (int dy : {1, -1}) CHECK(arrowNext(cs, from, 0, dy) != C_SKETCH);
        Canvas c(kW, layout(v).h);
        render(v, c);
        CHECK(c.h == lay.h);
    }
    View d;
    buildDemo(9, false, d);
    CHECK(d.memState.find(", PAGE ") != std::string::npos);
    CHECK(controls(d)[C_SKETCH].label == d.memState);
    // The header text fits its two cells at 1X with a short chord name (nothing cut).
    CHECK(textW(d.memState.c_str(), 1) + 2 * kFontAdvance + gM.boxTextDx + gM.centrePad <= cellsW(2));
    ChordRouter r;
    applyAppDefaults(r);
    ChordMemory m;
    View e;
    fillMemory(e, m, r);
    CHECK(e.memState == "SKETCH EMPTY: PLAY, THEN ADD");
    CHECK(controls(e)[C_SKETCH].label == e.memState);
}

// Every piece of left-aligned text starts on the text grid: a column edge, the box text inset (4 px at 1X)
// into a box, or kPanelTextDx into a display panel, or a whole number of characters after one of those (a
// name and its value, "MIDI  K5"), or the lamp-to-word step (9 px at 1X) after a lamp that sits there. The
// rest are the listed exceptions.
static void testTextGrid() {
    for (int d = 0; d < 2; ++d)
        for (int s = 0; s < kDemoCount; ++s) {
            View v;
            buildDemo(s, false, v);
            v.labelsInside = d == 1;
            std::vector<TextMark> marks;
            Canvas c(kW, layout(v).h);
            c.marks = &marks;
            render(v, c);
            const std::vector<Control> cs = controls(v);
            CHECK(!marks.empty());
            for (const TextMark& m : marks) {
                if (m.centred) continue;  // centred text is checked by testCentred
                bool inGroup = false;  // radio buttons and tick boxes centre the lamp or box and the word together
                for (const Control& k : cs)
                    if ((k.kind == Kind::Radio || k.kind == Kind::Toggle) && k.r.contains(m.x, m.y)) inGroup = true;
                if (inGroup) continue;
                bool ok = m.x == kTitleX                                   // exception 2
                          || (m.x == kMargin + gM.listMarkDx && m.s == ">");  // exception 8: the current-row mark
                for (int k = 0; k < 12 && !ok; ++k)
                    for (int base : {0, gM.boxTextDx, kPanelTextDx}) {
                        const int dx = m.x - colX(k) - base;
                        if (dx >= 0 && dx < cellsW(2) && (dx % kFontAdvance == 0 || (base == kPanelTextDx && dx == gM.modeTextDx)))
                            ok = true;
                    }
                if (!ok) printf("text off the grid (state %d%s): x=%d \"%s\"\n", s, d ? " D" : "", m.x, m.s.c_str());
                CHECK(ok);
            }
        }
}

// Text and marks are centred: inside each enabled button (less its 2 px bevel) the drawn pixels have
// equal space above and below, and equal space left and right; in an even-width box the spare pixel
// goes to the right (exception 5), and where the room above and below is an odd number of pixels
// (1.5X: 23 px controls, 10 px capitals) the spare pixel goes below.
static void testPerformanceTickGrid() {
    const int ids[] = {C_SNAP, C_BASS, C_LATCH, C_HUMANIZE, C_SYNC, C_STRUM};
    for (bool light : {false, true}) for (int mode : {0, 1, 2}) for (bool on : {false, true}) {
        View v{}; v.light=light; v.mode=mode;
        v.snap=v.bass=v.latch=v.humanize=v.syncTempo=v.strum=on;
        const auto cs=controls(v);
        const int dx=(cs[C_SNAP].r.w-gM.tickTextDx-labelW("SNAP TO KEY"))/2;
        Canvas c(kW, layout(v).h); std::vector<TextMark> marks; c.marks=&marks; render(v,c);
        for(int id:ids) {
            const auto& k=cs[id]; const int x=k.r.x+dx, y=k.r.y+gM.tickDy;
            CHECK(k.alignedTick && k.kind==Kind::Toggle && k.r.w==cs[C_SNAP].r.w);
            CHECK(dx>=2 && dx+gM.tickTextDx+labelW(k.label)<=k.r.w-gM.centrePad);
            for(int i=0;i<gM.tickS;++i) {
                CHECK(c.at(x+i,y)==R_LINE && c.at(x+i,y+gM.tickS-1)==R_LINE);
                CHECK(c.at(x,y+i)==R_LINE && c.at(x+gM.tickS-1,y+i)==R_LINE);
            }
            bool label=false;
            for(const auto& m:marks) if(m.s==k.label && k.r.contains(m.x,m.y)) {
                CHECK(m.x==x+gM.tickTextDx); label=true;
            }
            CHECK(label);
        }
    }
}
static void testCentred() {
    for (int d = 0; d < 2; ++d)
        for (int mode : {1, 2}) {
            View v;
            v.mode = mode;
            v.labelsInside = d == 1;
            v.presetNameOk = v.presetExists = true;
            v.focus = C_LIST;
            Canvas c(kW, layout(v).h);
            render(v, c);
            for (const Control& k : controls(v)) {
                if (!k.visible || !k.enabled || (k.kind == Kind::Button && k.on) || k.id == C_SKETCH) continue;  // the header is left-aligned text
                Rect in;
                if (k.kind == Kind::Button || k.kind == Kind::Toggle || k.kind == Kind::Radio) in = inset(k.r, 2);
                else if (k.kind == Kind::Picker) in = inset(Rect{k.r.x + k.r.w - gM.arrowW, k.r.y, gM.arrowW, k.r.h}, 2);
                else continue;
                int x0 = 1 << 20, y0 = 1 << 20, x1 = -1, y1 = -1;
                for (int y = in.y; y < in.y + in.h; ++y)
                    for (int x = in.x; x < in.x + in.w; ++x)
                        if (c.at(x, y) != R_FACE) {
                            x0 = std::min(x0, x); x1 = std::max(x1, x);
                            y0 = std::min(y0, y); y1 = std::max(y1, y);
                        }
                const int l = x0 - in.x, r = in.x + in.w - 1 - x1, u = y0 - in.y, dn = in.y + in.h - 1 - y1;
                const int spare = (l + r) % 2, spareV = (u + dn) % 2;
                if (gM.id == 0) CHECK(spareV == 0);
                if (x1 < 0 || (!k.alignedTick && r != l + spare) || dn != u + spareV)
                    printf("off centre: control %d (%s) l%d r%d u%d d%d\n", k.id, k.label.c_str(), l, r, u, dn);
                CHECK(x1 >= 0 && (k.alignedTick ? l >= 0 && r >= 0 : r == l + spare) && dn == u + spareV);
                if (!k.alignedTick && in.w % 2 == 0 && (x1 - x0 + 1) % 2 == 1) CHECK(r == l + 1);  // exception 5
            }
        }
}

// Every value of every picker with a fixed list is shown whole, over every key and scale, in the app's
// layout D ("NAME: value" in the box, with the short forms of exception 14) and in variant F (the value
// alone). The port and preset pickers hold names the user's system or the user chose, so no width is
// promised for them.
// ---- the pop-ups Leia draws itself (PopupMenuGui.h) -----------------------------------------------
// Each cell's label fits the room drawControl gives it, every word is in capitals (the flat sign in a
// key name, Db, is the one lowercase letter), the mouse hits exactly the drawn cell (its corner pixels
// hit, the pixel past each edge does not), and the cells sit on the window's column and row grid.
static void checkPopupCells(const Popup& p, const char* what) {
    const int before = failures;
    for (size_t i = 0; i < p.cells.size(); ++i) {
        const Control& k = p.cells[i];
        CHECK(k.id == static_cast<int>(i));
        for (char ch : k.label) CHECK(!(ch >= 'a' && ch <= 'z') || (ch == 'b' && k.label.size() == 2));
        if (k.kind == Kind::Radio && !p.info[i].row) {
            if (!(labelW(k.label) <= k.r.w - gM.radioPad && gM.lampTextDx + labelW(k.label) <= k.r.w - 2))
                printf("LONG RADIO: %s label=%s width=%d room=%d\n",what,k.label.c_str(),labelW(k.label),k.r.w-gM.radioPad);
            CHECK(labelW(k.label) <= k.r.w - gM.radioPad && gM.lampTextDx + labelW(k.label) <= k.r.w - 2);
        }
        if (k.kind == Kind::Toggle) CHECK(labelW(k.label) <= k.r.w - gM.togglePad);
        if (k.kind == Kind::Button) CHECK(textW(k.label) <= k.r.w - 2 * gM.boxTextDx);
        const Rect r = k.r;
        CHECK(hitTest(p.cells, r.x, r.y) == k.id && hitTest(p.cells, r.x + r.w - 1, r.y + r.h - 1) == k.id);
        CHECK(hitTest(p.cells, r.x - 1, r.y) != k.id && hitTest(p.cells, r.x + r.w, r.y) != k.id);
        CHECK(hitTest(p.cells, r.x, r.y - 1) != k.id && hitTest(p.cells, r.x, r.y + r.h) != k.id);
        CHECK(r.h == kCtlH && p.inside(r.x, r.y) && p.inside(r.x + r.w - 1, r.y + r.h - 1));
    }
    for (const PopText& t : p.texts)
        for (char ch : t.s) CHECK(!(ch >= 'a' && ch <= 'z'));
    if (failures != before) printf("... in %s\n", what);
}
static void testPopups() {
    View v;
    v.light = true;
    v.zoom = 1;
    // EXPORT: in MENU's place, every cell on the grid, the step a radio, the channel greyed for the sheet,
    // the options kept open and clamped.
    for (bool sheet : {false, true}) {
        ExportPrefs e;
        const Popup p = exportPopup(e, sheet);
        checkPopupCells(p, "EXPORT");
        CHECK(p.cells.size() == EX_COUNT && p.panels.size() == 1);
        for (int i = 0; i < EX_COUNT; ++i) CHECK(p.info[static_cast<size_t>(i)].cmd == i);
        for (const Control& k : p.cells) CHECK(onColumnLeft(k.r.x) && onColumnRight(k.r.x + k.r.w) && onRow(k.r.y));
        for (const PopText& t : p.texts) CHECK(onColumnLeft(t.x) && onRow(t.y));
        CHECK(p.panels[0].y == kHeadH && p.panels[0].x + p.panels[0].w == kW && p.panels[0].x == colX(6) - kMargin);
        CHECK(p.panels[0].y + p.panels[0].h == p.cells[EX_SAVE].r.y + kCtlH + kMargin && p.panels[0].y + p.panels[0].h <= kH);
        CHECK(p.texts[0].s == (sheet ? "EXPORT SKETCH SHEET" : "EXPORT SKETCH .MID") && p.cells[EX_SAVE].label == "SAVE AS...");
        CHECK(p.cells[EX_SAVE].r.y == p.cells[EX_CANCEL].r.y && p.cells[EX_CANCEL].r.x == colX(9));
        CHECK(p.cells[EX_BPM_DOWN10].r.y == p.cells[EX_BPM_UP10].r.y && p.cells[EX_BPM_UP10].r.x == colX(11));
        for (int i = 0; i < kExportSteps; ++i)
            CHECK(p.cells[static_cast<size_t>(EX_STEP0 + i)].kind == Kind::Radio &&
                  p.cells[static_cast<size_t>(EX_STEP0 + i)].on == (kExportStepBeats[i] == 4));
        CHECK(p.cells[EX_CH_DOWN].enabled == false && p.cells[EX_CH_UP].enabled == !sheet);
        bool found = false;
        for (const PopText& t : p.texts) found = found || t.s == (sheet ? "NOT IN A SHEET" : "CHANNEL 1") || t.s == "120 BPM";
        CHECK(found);
    }
    {
        ExportPrefs e;
        CHECK(exportKeeps(EX_BPM_UP) && exportKeeps(EX_STEP0) && exportKeeps(EX_CH_UP) && !exportKeeps(EX_SAVE) &&
              !exportKeeps(EX_CANCEL) && !exportKeeps(-1));
        CHECK(applyExportCmd(e, EX_BPM_UP10) && e.bpm == 130 && applyExportCmd(e, EX_BPM_DOWN) && e.bpm == 129);
        for (int i = 0; i < 40; ++i) applyExportCmd(e, EX_BPM_UP10);
        CHECK(e.bpm == 300 && !applyExportCmd(e, EX_BPM_UP));
        for (int i = 0; i < 40; ++i) applyExportCmd(e, EX_BPM_DOWN10);
        CHECK(e.bpm == 20 && !applyExportCmd(e, EX_BPM_DOWN) && !exportPopup(e, false).cells[EX_BPM_DOWN].enabled);
        CHECK(applyExportCmd(e, EX_STEP0) && e.beats == 1 && !applyExportCmd(e, EX_STEP0));
        CHECK(!applyExportCmd(e, EX_CH_DOWN) && e.channel == 0);
        for (int i = 0; i < 20; ++i) applyExportCmd(e, EX_CH_UP);
        CHECK(e.channel == 15 && !applyExportCmd(e, EX_SAVE));
    }
    // MENU: VIEW (DARK, LIGHT, the six sizes), TOOLS (PLAY PAD, SWITCH KEY), SKETCH (WRAP AT THE ENDS, CLEAR SKETCH,
    // EXPORT .MID, EXPORT SHEET, OPEN EXPORTS FOLDER), MIDI (the two channel drop-downs, LOAD .SCL... | SAVE .SCL), MIDI CC
    // (CONTROL, SET TO, LEARN, CLEAR), APP (REMEMBER SETTINGS, X HIDES TO TRAY, OPEN LEIA ON STARTUP), then
    // HELP | QUIT, the closing row with no group label of its own (Q236).
    {
        const Popup p = titleMenuPopup(v);
        checkPopupCells(p, "MENU");
        CHECK(p.cells.size() == MC_COUNT && p.info.size() == MC_COUNT && p.panels.size() == 1);
        const char* const labels[MC_COUNT] = {"DARK", "LIGHT", "1X", "1.2X", "1.5X", "2X", "3X", "4X",
                                              "COLOUR-CODED CONTROLS", "PLAY PAD", "SWITCH KEY", "WRAP AT THE ENDS", "CLEAR SKETCH", "EXPORT SKETCH .MID",
                                              "EXPORT SKETCH SHEET", "OPEN EXPORTS FOLDER", "INPUT CH", "SEND CH", "BASS CH",
                                              "CLOCK IN", "TEMPO", "TAP", "LOAD .SCL...", "SAVE .SCL", "CONTROL", "LEARN", "CLEAR", "REMEMBER SETTINGS", "X HIDES TO TRAY",
                                              "OPEN LEIA ON STARTUP", "HELP", "QUIT"};
        for (int i = 0; i < MC_COUNT; ++i)
            CHECK(p.cells[static_cast<size_t>(i)].label == labels[i] && p.info[static_cast<size_t>(i)].cmd == i);
        // Every group has its dim label and rule; SET TO is the one boxed readout.
        CHECK(p.texts.size() == 7);
        const char* const groups[] = {"VIEW", "TOOLS", "SKETCH", "MIDI", "MIDI CC", "APP"};
        size_t g = 0;
        for (const PopText& t : p.texts) {
            if (t.box) {
                CHECK(t.s == "SET TO" && t.x == colX(9) && t.w == colsW(3) && t.y == p.cells[MC_LEARN_FOR].r.y);
                continue;
            }
            CHECK(t.rule && !t.value && g < 6 && t.s == groups[g] && t.x == colX(6) && t.w == colsW(6));
            // M106: "---- VIEW ----", the word centred between two equal rules of at least a gap each.
            const LabelSpans ls = labelSpans(t);
            const int tw = popTextW(t);
            CHECK(ls.centred && ls.leftEnd >= kGap && ls.textX == ls.leftEnd + kLabelGap && t.w - ls.rightFrom == ls.leftEnd &&
                  ls.textX + tw + kLabelGap <= ls.rightFrom && ls.rightFrom - (ls.textX + tw) - kLabelGap <= 1);
            ++g;
        }
        CHECK(g == 6);
        // Q236: HELP | QUIT, half the row each, the very last row, directly under OPEN LEIA ON STARTUP; no HELP label.
        CHECK(p.cells[MC_HELP].r.x == colX(6) && p.cells[MC_HELP].r.w == colsW(3) && p.cells[MC_HELP].kind == Kind::Button &&
              p.cells[MC_QUIT].r.x == colX(9) && p.cells[MC_QUIT].r.w == colsW(3) && p.cells[MC_QUIT].kind == Kind::Button &&
              p.cells[MC_QUIT].r.y == p.cells[MC_HELP].r.y && p.cells[MC_HELP].r.y == p.cells[MC_STARTUP].r.y + kPitch &&
              p.texts.back().s == "APP");
        for (const Control& k : p.cells)
            if (k.id != MC_HELP && k.id != MC_QUIT) CHECK(k.r.y < p.cells[MC_HELP].r.y);
        // MIDI and MIDI CC: the main window's drop-downs, LABEL: VALUE, half the row each.
        for (int c : {MC_KEYS_CH, MC_SEND_CH, MC_BASS_CH, MC_LEARN_FOR}) {
            const Control& k = p.cells[static_cast<size_t>(c)];
            CHECK(k.kind == Kind::Picker && titleMenuDropDown(c) && k.r.w == colsW(c == MC_LEARN_FOR ? 3 : 2));
        }
        CHECK(p.cells[MC_KEYS_CH].value == "1" && p.cells[MC_SEND_CH].value == "SAME" && p.cells[MC_BASS_CH].value == "SAME" && p.cells[MC_LEARN_FOR].value == "CHORD SELECT");
        CHECK(p.cells[MC_KEYS_CH].r.x == colX(6) && p.cells[MC_SEND_CH].r.x == colX(8) && p.cells[MC_BASS_CH].r.x == colX(10) && p.cells[MC_LEARN_FOR].r.x == colX(6));
        CHECK(!titleMenuDropDown(MC_LEARN) && !titleMenuDropDown(MC_QUIT) && !titleMenuDropDown(MC_PLAY_PAD));
        // MIDI (Q252): LOAD .SCL... | SAVE .SCL under TEMPO | TAP; SAVE .SCL greyed while there is no tuning table.
        {
            const Control& lo = p.cells[MC_LOAD_SCL];
            const Control& sa = p.cells[MC_SAVE_SCL];
            CHECK(lo.kind == Kind::Button && sa.kind == Kind::Button && lo.r.x == colX(6) && sa.r.x == colX(9) &&
                  lo.r.w == colsW(3) && sa.r.w == colsW(3) && lo.r.y == p.cells[MC_TAP].r.y + kPitch && sa.r.y == lo.r.y);
            CHECK(lo.enabled && !sa.enabled && !titleMenuDropDown(MC_LOAD_SCL) && !titleMenuDropDown(MC_SAVE_SCL));
            View tv = v;
            tv.tuningAny = true;
            const Popup tp = titleMenuPopup(tv);
            CHECK(tp.cells[MC_LOAD_SCL].enabled && tp.cells[MC_SAVE_SCL].enabled);
        }
        // M132, M134: CLOCK IN | TEMPO | TAP in one row under the channels; WITHOUT CLOCK is gone. While
        // CLOCK IN is a port, TEMPO and TAP are greyed (M136).
        {
            const Control& ci = p.cells[MC_CLOCK_IN];
            const Control& te = p.cells[MC_TEMPO];
            const Control& ta = p.cells[MC_TAP];
            CHECK(ci.kind == Kind::Picker && te.kind == Kind::Picker && ta.kind == Kind::Button);
            CHECK(titleMenuDropDown(MC_CLOCK_IN) && titleMenuDropDown(MC_TEMPO) && !titleMenuDropDown(MC_TAP));
            CHECK(ci.r.x == colX(6) && te.r.x == colX(9) && ta.r.x == colX(11) && ci.r.w == colsW(3) &&
                  te.r.w == colsW(2) && ta.r.w == colsW(1));
            CHECK(ci.r.y == p.cells[MC_KEYS_CH].r.y + kPitch && te.r.y == ci.r.y && ta.r.y == ci.r.y);
            CHECK(ci.value == "NONE" && te.value == "120 BPM" && te.enabled && ta.enabled);
            // M136: any CLOCK IN port greys them, running or not; only NONE leaves them live.
            for (int running = 0; running < 2; ++running) {
                View cv = v;
                cv.clockIn = "LOOPMIDI PORT";
                cv.clockRunning = running != 0;
                const Popup cp = titleMenuPopup(cv);
                CHECK(cp.cells[MC_CLOCK_IN].enabled && !cp.cells[MC_TEMPO].enabled && !cp.cells[MC_TAP].enabled);
            }
            // The longest values fit their boxes, as drawn (NAME:, the gap, the value, the arrow), at every size.
            for (int z = 0; z < kZoomCount; ++z) {
                const UseSize use(kZoomMetrics[z]);
                CHECK(gM.boxTextDx + textW("TEMPO:") + gM.nameGap + textW("300 BPM") + gM.pickerPad <= colsW(2));
                CHECK(gM.boxTextDx + textW("CLOCK IN:") + gM.nameGap + textW("LEIA CLOCK") + gM.pickerPad <= colsW(3));
            }
            const std::vector<std::string> tc = tempoChoices();
            CHECK(tc.size() == 57 && tc[0] == "20 BPM" && tc.back() == "300 BPM");
            CHECK(tempoAt(0) == 20 && tempoAt(20) == 120 && tempoChoice(120) == 20 && tempoChoice(0) == 0 &&
                  tempoChoice(122) == 20 && tempoChoice(123) == 21 && tempoAt(tempoChoice(300)) == 300);
            TapTempo tap;
            CHECK(tap.tap(1000) == 0 && tap.tap(1500) == 0 && tap.tap(2000) == 0 && tap.tap(2500) == 120);
            CHECK(tap.tap(3000) == 120 && tap.tap(9000) == 0);  // a gap over 2 s starts again
            CHECK(tap.tap(9100) == 0 && tap.tap(9200) == 0 && tap.tap(9300) == 300);  // clamped to 300
            // RATE (M132): the ms list with SYNC TO TEMPO off, the note values (full words) with it on, whatever
            // CLOCK IN is; the box shows the short form (Q221). The readout and status words follow the port and the clock.
            static ChordRouter rr;  // this block runs once per size: start from no clock each time
            rr.clockPort.clear();
            rr.syncTempo = false;
            rr.tempo = 120;
            rr.clock.reset();
            rr.strumMs = 20;
            CHECK(choicesFor(C_STRUM_RATE, &rr) == choicesFor(C_STRUM_RATE) && currentChoice(C_STRUM_RATE, rr) == strumRateChoice(20));
            bool run = true;
            CHECK(clockReadout(rr, 0, false, run).empty() && !run && clockStatusText(rr, 0, false) == "CLOCK IN: NONE");
            {
                View rv;
                fillFromRouter(rv, rr, 0, KnobLearn{});
                CHECK(rv.strumRate == "20 MS" && !rv.syncTempo && rv.tempo == "120 BPM" && rv.clockIn == "NONE");
            }
            rr.syncTempo = true;
            const std::vector<std::string> nv = choicesFor(C_STRUM_RATE, &rr);
            CHECK(nv.size() == kNoteValueCount && nv[0] == "1/1 DOTTED" && nv[24] == "1/128 TRIPLET" &&
                  currentChoice(C_STRUM_RATE, rr) == static_cast<int>(kNoteValueDefault));
            {
                View rv;
                fillFromRouter(rv, rr, 0, KnobLearn{});
                CHECK(rv.strumRate == "1/128T" && rv.syncTempo && rv.tempo == "120 BPM" && rv.clockIn == "NONE");
            }
            rr.clockPort = "Leia Clock";
            rr.syncTempo = false;
            CHECK(choicesFor(C_STRUM_RATE, &rr) == choicesFor(C_STRUM_RATE));  // a clock alone does not change RATE's unit
            rr.syncTempo = true;
            CHECK(choicesFor(C_STRUM_RATE, &rr).size() == kNoteValueCount);
            CHECK(clockReadout(rr, 0, false, run) == "CLOCK X" && !run && clockReadout(rr, 0, true, run) == "CLOCK --" && !run);
            CHECK(clockStatusText(rr, 0, true) == "CLOCK IN: Leia Clock, NO TEMPO YET");
            int64_t us = 1000000;
            rr.clockByte(0xFA, us);
            for (int i = 0; i < 96; ++i, us += 20833) rr.clockByte(0xF8, us);  // 120 BPM
            CHECK(clockReadout(rr, us, true, run) == "CLOCK 120.0 BPM" && run);
            CHECK(clockStatusText(rr, us, true) == "CLOCK IN: Leia Clock, 120.0 BPM, RUNNING");
            rr.clockByte(0xFC, us);
            CHECK(clockReadout(rr, us, true, run) == "CLOCK STOPPED" && !run);
            CHECK(clockStatusText(rr, us, true) == "CLOCK IN: Leia Clock, 120.0 BPM, STOPPED");
            CHECK(clockReadout(rr, us + 5000000, true, run) == "CLOCK STOPPED");  // Q219: the last tempo is kept
        }
        // TOOLS: PLAY PAD | SWITCH KEY on one row; the longest value fits its box.
        {
            const Control& k = p.cells[MC_ANYWHERE_KEY];
            CHECK(k.kind == Kind::Picker && titleMenuDropDown(MC_ANYWHERE_KEY) && k.r.w == colsW(3));
            CHECK(p.cells[MC_PLAY_PAD].r.w == colsW(3) && k.r.x == p.cells[MC_PLAY_PAD].r.x + kColPitch * 3 &&
                  k.r.y == p.cells[MC_PLAY_PAD].r.y && p.cells[MC_PLAY_PAD].kind == Kind::Toggle);
            CHECK(k.value == "F9");
            // as drawn: NAME:, the gap, the longest value, the arrow
            CHECK(gM.boxTextDx + textW(k.label + ":") + gM.nameGap + textW("SCROLL LOCK") + gM.pickerPad <= colsW(3));
        }
        CHECK(anywhereKeyChoices() == (std::vector<std::string>{"F9", "F8", "SCROLL LOCK", "NONE"}));
        {
            View av = v;
            av.anywhereKey = 2;
            const Popup ap = titleMenuPopup(av);
            CHECK(ap.cells[MC_ANYWHERE_KEY].value == "SCROLL LOCK");
        }
        // APP: OPEN LEIA ON STARTUP the full width, then the HELP | QUIT row.
        CHECK(p.cells[MC_STARTUP].r.w == colsW(6) && p.cells[MC_STARTUP].r.x == colX(6) &&
              p.cells[MC_QUIT].r.y == p.cells[MC_STARTUP].r.y + kPitch);
        CHECK(keysChannelText(15) == "KEYBOARD CHANNEL 16" && keysChannelText(16) == "KEYBOARD CHANNEL ANY" &&
              sendChannelText(0) == "SEND CHANNEL 1");
        {
            const std::vector<std::string> kc = channelChoices(false), sc = channelChoices(true);
            CHECK(kc.size() == 17 && kc[0] == "1" && kc[15] == "16" && kc[16] == "ANY" && sc[16] == "SAME" && sc[3] == "4");
            const std::vector<std::string> lc = learnChoices();
            CHECK(static_cast<int>(lc.size()) == kLearnTargets && lc[0] == "CHORD SELECT" && lc == choicesFor(C_LEARN_FOR));
        }
        // No half-empty rows: each row's cells and readouts fill the six columns (3 + 3 or 6), none overlap.
        {
            std::vector<int> rows;
            for (const Control& k : p.cells)
                if (std::find(rows.begin(), rows.end(), k.r.y) == rows.end()) rows.push_back(k.r.y);
            for (int y : rows) {
                int cols = 0, right = colX(6) - kGap;
                std::vector<std::pair<int, int>> spans;
                for (const Control& k : p.cells)
                    if (k.r.y == y) spans.push_back({k.r.x, k.r.w});
                for (const PopText& t : p.texts)
                    if (t.box && t.y == y) spans.push_back({t.x, t.w});
                std::sort(spans.begin(), spans.end());
                for (const auto& s : spans) {
                    CHECK(s.first == right + kGap);
                    right = s.first + s.second;
                    cols += (s.second + kGap) / kColPitch;
                }
                const bool sizes = y == p.cells[MC_ZOOM0].r.y;
                const bool channels = y == p.cells[MC_KEYS_CH].r.y; const bool midi = y == p.cells[MC_CLOCK_IN].r.y;  // CLOCK IN 3 | TEMPO 2 | TAP 1 (M134)
                CHECK(cols == 6 && right == colX(6) + colsW(6) && (sizes || midi || channels || spans.size() <= 2));
                for (const auto& s : spans) CHECK(channels ? s.second == colsW(2) : sizes || midi || s.second == colsW(3) || s.second == colsW(6));
                if (channels) CHECK(spans.size() == 3); if (midi)
                    CHECK(spans.size() == 3 && spans[0].second == colsW(3) && spans[1].second == colsW(2) &&
                          spans[2].second == colsW(1));
            }
        }
        // LEARN reads CANCEL (pressed in) while it waits; SET TO shows the readout in capitals.
        {
            View w = v;
            w.learning = true;
            w.knobShort = "cc 64 ch 1";
            const Popup q = titleMenuPopup(w);
            CHECK(q.cells[MC_LEARN].label == "CANCEL" && q.cells[MC_LEARN].on && p.cells[MC_LEARN].label == "LEARN");
            bool boxed = false;
            for (const PopText& t : q.texts) boxed = boxed || (t.box && t.val == "CC 64 CH 1");
            CHECK(boxed);
        }
        // MEMORY: WRAP ticked while on; the other three greyed while the memory is empty.
        CHECK(p.cells[MC_MEM_WRAP].on == v.memWrap && p.cells[MC_MEM_WRAP].enabled);
        for (int c : {MC_MEM_CLEAR, MC_EXPORT_MID, MC_EXPORT_SHEET}) CHECK(p.cells[static_cast<size_t>(c)].enabled == v.memAny);
        // The ticks: the theme and size in use, PLAY PAD while open, the two options while on.
        CHECK(!p.cells[MC_DARK].on && p.cells[MC_LIGHT].on && p.cells[MC_ZOOM0 + 1].on && !p.cells[MC_ZOOM0].on);
        CHECK(!p.cells[MC_PLAY_PAD].on && p.cells[MC_REMEMBER].on && !p.cells[MC_TRAY_ON_CLOSE].on && !p.cells[MC_STARTUP].on);
        View w = v;
        w.light = false;
        w.zoom = -1;  // unset: the default size
        w.playPad = true;
        w.remember = false;
        w.trayOnClose = true;
        w.startup = true;
        w.keysChannel = 16;
        w.sendChannel = 0;
        w.learnTarget = 2;
        const Popup q = titleMenuPopup(w);
        CHECK(q.cells[MC_STARTUP].on && q.cells[MC_KEYS_CH].value == "ANY" && q.cells[MC_SEND_CH].value == "1");
        CHECK(q.cells[MC_LEARN_FOR].value == learnChoices()[2]);
        CHECK(q.cells[MC_DARK].on && !q.cells[MC_LIGHT].on && q.cells[MC_ZOOM0 + kZoomDefault].on);
        CHECK(q.cells[MC_PLAY_PAD].on && !q.cells[MC_REMEMBER].on && q.cells[MC_TRAY_ON_CLOSE].on);
        // On the grid: the window's last six columns and its rows, the frame sharing the title bar's
        // bottom line and the window's right edge.
        for (const Control& k : p.cells) CHECK(onColumnLeft(k.r.x) && onColumnRight(k.r.x + k.r.w) && onRow(k.r.y));
        for (const PopText& t : p.texts) CHECK(onColumnLeft(t.x) && onRow(t.y));
        CHECK(p.cells[MC_DARK].r.x == colX(6) && p.cells[MC_LIGHT].r.x == colX(9) && p.cells[MC_ZOOM0 + 5].r.x == colX(11));
        CHECK(p.panels[0].y == kHeadH && p.panels[0].x + p.panels[0].w == kW && p.panels[0].x == colX(6) - kMargin);
        CHECK(p.panels[0].y + p.panels[0].h == p.cells[MC_QUIT].r.y + kCtlH + kMargin);
        CHECK(p.cells[MC_QUIT].r.y > p.cells[MC_STARTUP].r.y && p.cells[MC_STARTUP].r.y > p.cells[MC_TRAY_ON_CLOSE].r.y);
        // Every size can be picked, even one larger than the screen.
        const bool fits[kZoomCount] = {true, false, false, false, false, false};
        PopupMenu m = PopupMenu::flat(titleMenuPopup(v, fits));
        for (int z = 0; z < kZoomCount; ++z) CHECK(m.p.cells[static_cast<size_t>(MC_ZOOM0 + z)].enabled);
        // Keys: the first arrow lights DARK, Right LIGHT, Enter picks it; Esc closes.
        CHECK(m.key(PK_RIGHT) == kPopNone && m.p.cursor == MC_DARK);
        CHECK(m.key(PK_RIGHT) == kPopNone && m.p.cursor == MC_LIGHT && m.key(PK_ENTER) == MC_LIGHT);
        // Down from LIGHT: a size under it.
        {
            const Rect li = m.p.cells[MC_LIGHT].r;
            CHECK(m.key(PK_DOWN) == kPopNone && m.p.cursor > MC_LIGHT);
            const Control& d = m.p.cells[static_cast<size_t>(m.p.cursor)];
            CHECK(d.enabled && d.r.y > li.y && d.r.x < li.x + li.w && d.r.x + d.r.w > li.x);
            CHECK(m.key(PK_UP) == kPopNone && m.p.cursor == MC_LIGHT);
        }
        CHECK(m.key(PK_LEFT) == kPopNone && m.key(PK_DOWN) == kPopNone && m.p.cursor == MC_ZOOM0 + 1);  // under DARK's centre
        for (int step = 0; step < 6; ++step) {
            m.key(PK_RIGHT);
            CHECK(m.p.cells[static_cast<size_t>(m.p.cursor)].enabled);
        }
        CHECK(m.key(PK_ESC) == kPopClose);
        // Mouse: hover lights the cell (and unlights off a cell), a click picks it, a greyed cell or the
        // frame between cells does nothing, a click outside closes.
        const Rect pp = m.p.cells[MC_PLAY_PAD].r, z3 = m.p.cells[MC_ZOOM0 + 3].r, f = m.p.panels[0];
        // M76: hover lights only the cell under the pointer (p.hot), never the keys' cursor; it clears the
        // moment the pointer is off the cell, off the frame, or out of the window.
        const int cursorWas = m.p.cursor;
        m.hover(pp.x, pp.y);
        CHECK(m.p.hot == MC_PLAY_PAD && m.p.cursor == cursorWas);
        m.hover(pp.x + pp.w, pp.y);
        CHECK(m.p.hot == -1 && m.p.cursor == cursorWas);
        m.hover(pp.x, pp.y);
        m.hover(-50, -50);
        CHECK(m.p.hot == -1 && m.p.cursor == cursorWas);
        m.hover(pp.x, pp.y);
        m.leave();
        CHECK(m.p.hot == -1 && m.p.cursor == cursorWas);
        CHECK(m.click(pp.x + pp.w - 1, pp.y + pp.h - 1) == MC_PLAY_PAD);
        CHECK(m.click(z3.x, z3.y) == MC_ZOOM0 + 3 && m.click(f.x + 1, f.y + 1) == kPopNone);
        CHECK(m.click(f.x - 1, f.y + 1) == kPopClose && m.click(f.x + f.w, f.y + 1) == kPopClose);
    }
    // Tray: MODE (with what OFF does), MUSIC (KEY, SCALE, MIDDLE C NAME), TOOLS, APP; built at (0, 0).
    {
        TrayState ts;
        ts.mode = 2;
        ts.tonic = 3;
        ts.scale = 1;
        ts.middleC = 3;
        ts.playPad = true;
        const Popup p = trayPopup(ts);
        checkPopupCells(p, "the tray menu");
        CHECK(p.cells.size() == T_COUNT && p.panels.size() == 1 && p.panels[0].x == 0 && p.panels[0].y == 0);
        CHECK(p.panels[0].w == colsW(6) + 2 * kMargin);
        for (size_t i = 0; i < p.cells.size(); ++i) CHECK(p.info[i].cmd == static_cast<int>(i));
        std::vector<std::string> rules, captions;
        for (const PopText& t : p.texts) (t.rule ? rules : captions).push_back(t.s);
        CHECK(rules == (std::vector<std::string>{"MODE", "MUSIC", "TOOLS", "APP"}));
        CHECK(captions == (std::vector<std::string>{"OFF PASSES NOTES STRAIGHT THROUGH", "KEY", "SCALE", "MIDDLE C NAME"}));
        CHECK(p.cells[T_MODE0].label == "OFF" && p.cells[T_MODE0 + 2].on && !p.cells[T_MODE0 + 1].on);
        CHECK(p.cells[T_KEY0 + 3].on && p.cells[T_KEY0 + 3].label == kTonicNames[3] && p.cells[T_SCALE0 + 1].on);
        CHECK(p.cells[T_MIDDLEC0].label == "C3" && p.cells[T_MIDDLEC0].on && p.cells[T_PLAY_PAD].on);
        CHECK(p.cells[T_ANYWHERE].label == "KEYS: ALL WINDOWS" && p.cells[T_ANYWHERE].kind == Kind::Toggle && !p.cells[T_ANYWHERE].on &&
              p.cells[T_ANYWHERE].r.y == p.cells[T_PLAY_PAD].r.y && p.cells[T_PANIC].r.y == p.cells[T_PLAY_PAD].r.y + kPitch &&
              p.cells[T_PANIC].r.w == colsW(6));
        CHECK(p.cells[T_PANIC].label == "ALL NOTES OFF" && p.cells[T_SHOW].label == "SHOW WINDOW" && p.cells[T_QUIT].label == "QUIT");
        // APP: SHOW WINDOW | HELP | QUIT, a third of the row each.
        CHECK(p.cells[T_HELP].label == "HELP" && p.cells[T_HELP].r.y == p.cells[T_SHOW].r.y && p.cells[T_QUIT].r.y == p.cells[T_SHOW].r.y &&
              p.cells[T_HELP].r.x == p.cells[T_SHOW].r.x + 2 * kColPitch && p.cells[T_QUIT].r.x == p.cells[T_HELP].r.x + 2 * kColPitch &&
              p.cells[T_HELP].r.w == colsW(2));
        for (const Control& k : p.cells)
            CHECK((k.r.x - kMargin) % kColPitch == 0 && (k.r.x + k.r.w + kGap - kMargin) % kColPitch == 0 &&
                  (k.r.y - kMargin) % kPitch == 0);
        CHECK(p.panels[0].h == p.cells[T_QUIT].r.y + kCtlH + kMargin);
        PopupMenu m = PopupMenu::flat(p);
        CHECK(m.key(PK_DOWN) == kPopNone && m.p.cursor == T_MODE0);
        const Rect q = p.cells[T_QUIT].r;
        CHECK(m.click(q.x, q.y) == T_QUIT && m.click(-1, 0) == kPopClose);
    }
    // PRESET: one fixed panel in MENU's place (the last six columns, from the title-bar line): NAME | SAVE,
    // UNDO | DELETE, then GROUPS (USER and the 17 built-in groups, counts at the right) and PRESETS IN
    // <group>, one scrolling list with dim rule rows for the sub-types.
    {
        const PresetMenu pm = presetMenu({"My song", "Verse ideas"}, "Verse ideas");
        const Rect area{-4000, -4000, 8000, 8000};
        PopupMenu m = PopupMenu::presetPanel(pm, area);
        checkPopupCells(m.p, "PRESET");
        const Popup mp = titleMenuPopup(v);
        CHECK(m.p.panels.size() == 1 && m.p.panels[0].x == mp.panels[0].x && m.p.panels[0].y == mp.panels[0].y &&
              m.p.panels[0].w == mp.panels[0].w);
        CHECK(m.panelRows() == kPresetPanelRows && m.p.panels[0].h == presetPanelHeight(kPresetPanelRows) &&
              presetPanelRows(Rect{0, 0, 800, 8000}) == kPresetPanelRows);
        // Approved compact geometry: only the middle action row changes.
        const char* const acts[] = {"NAME", "SAVE PRESET", "UNDO PRESET LOAD", "DELETE PRESET", "COPY AS TEXT", "PASTE PRESET", "INIT PRESET"};
        const int cols[] = {6,9,8,10,6,9,6}, widths[] = {3,3,2,2,3,3,2};
        for (int k = 0; k < 7; ++k) {
            const int c = m.find(PZ_ACTS, k);
            CHECK(c >= 0 && m.p.cells[static_cast<size_t>(c)].label == acts[k] && m.p.cells[static_cast<size_t>(c)].r.w == colsW(widths[k]) &&
                  m.p.cells[static_cast<size_t>(c)].r.x == colX(cols[k]));
            if(c>=0 && k!=0) CHECK(labelW(acts[k]) <= m.p.cells[static_cast<size_t>(c)].r.w-gM.centrePad);
        }
        const int init=m.find(PZ_ACTS,6);
        CHECK(init>=0 && m.p.cells[init].enabled && m.p.info[init].cmd==PA_INIT && isPresetAct(PA_INIT));
        CHECK(!m.p.cells[static_cast<size_t>(m.find(PZ_ACTS, 1))].enabled && !m.p.cells[static_cast<size_t>(m.find(PZ_ACTS, 2))].enabled &&
              m.p.cells[static_cast<size_t>(m.find(PZ_ACTS, 3))].enabled);  // no name, nothing to undo, a saved preset lit
        std::vector<std::string> labels;
        for (const PopText& t : m.p.texts) labels.push_back(t.s);
        CHECK(std::count(labels.begin(), labels.end(), "GROUPS") == 1 && std::count(labels.begin(), labels.end(), "PRESETS IN USER") == 1);
        // The groups: every one shows, counts at the right; USER is chosen and lit (the current preset is in it).
        for (int gi = 0; gi < 11; ++gi) {
            const int c = m.find(PZ_GROUPS, gi);
            CHECK(c >= 0 && m.p.cells[static_cast<size_t>(c)].r.x == colX(6) && m.p.cells[static_cast<size_t>(c)].r.w == colsW(2) + kGap);  // M72: a tab out to the pane
        }
        const int user = m.find(PZ_GROUPS, 0), jazz = m.find(PZ_GROUPS, 1);
        CHECK(m.p.cells[static_cast<size_t>(user)].label == "USER" && m.p.cells[static_cast<size_t>(user)].value == "2" &&
              m.p.cells[static_cast<size_t>(user)].on && m.p.info[static_cast<size_t>(user)].open);
        CHECK(m.p.cells[static_cast<size_t>(jazz)].label == "JAZZ" && m.p.cells[static_cast<size_t>(jazz)].value == "20" &&
              !m.p.cells[static_cast<size_t>(jazz)].on);
        // It opens with the loaded preset lit and the cursor on it; the HINT line names it in full.
        const int verse = m.find(PZ_ROWS, 1);
        CHECK(verse >= 0 && m.p.cursor == verse && m.p.cells[static_cast<size_t>(verse)].label == "VERSE IDEAS" &&
              m.p.cells[static_cast<size_t>(verse)].on && m.p.cells[static_cast<size_t>(verse)].r.x == colX(8) + kGap &&
              m.p.cells[static_cast<size_t>(verse)].r.w == presetRowW());  // one gap inside the screen, as every row
        CHECK(m.panelHint().rfind("Verse ideas: ", 0) == 0);
        const int frameW = m.p.panels[0].w, frameH = m.p.panels[0].h;
        // Hover only lights a group; a click chooses it, picks nothing and keeps the frame's size.
        const Rect jr = m.p.cells[static_cast<size_t>(jazz)].r;
        const int cursorWas = m.p.cursor;
        m.hover(jr.x + 1, jr.y + 1);
        CHECK(m.pv.group == 0 && m.p.hot == jazz && m.p.cursor == cursorWas);
        m.leave();
        CHECK(m.pv.group == 0 && m.p.hot == -1 && m.p.cursor == cursorWas);
        CHECK(m.click(jr.x + 1, jr.y + 1) == kPopNone && m.pv.group == 1 && m.pv.sel < 0);
        CHECK(m.p.panels.size() == 1 && m.p.panels[0].w == frameW && m.p.panels[0].h == frameH);
        labels.clear();
        for (const PopText& t : m.p.texts) labels.push_back(t.s);
        CHECK(std::count(labels.begin(), labels.end(), "PRESETS IN JAZZ") == 1 && std::count(labels.begin(), labels.end(), "MAJOR") == 1);
        CHECK(m.p.listTotal == 29 && m.p.listShown == kPresetPanelRows && m.p.listFirst == 0 && m.p.track.h > 0);
        CHECK(!m.p.cells[static_cast<size_t>(m.find(PZ_ACTS, 3))].enabled);  // nothing lit: DELETE greyed
        // Keys: Right goes to the first preset (past the MAJOR rule), Down the next, End the last, Home back.
        CHECK(m.key(PK_RIGHT) == kPopNone && m.pv.sel == 1 && m.p.cursor == m.find(PZ_ROWS, 1));
        CHECK(m.key(PK_DOWN) == kPopNone && m.pv.sel == 2);
        CHECK(m.key(PK_END) == kPopNone && m.pv.sel == 29 - 1 && m.p.listFirst == 29 - kPresetPanelRows);
        CHECK(m.key(PK_HOME) == kPopNone && m.pv.sel == 1 && m.p.listFirst == 0);  // its rule row shows too
        CHECK(m.key(PK_PGDN) == kPopNone && m.pv.sel > 1 && m.leafRow(m.pv.sel));
        CHECK(m.panelHint().find(": ") != std::string::npos && m.panelHint().find(kBuiltinPresets[0].name) == std::string::npos);
        // A letter jumps to the next preset starting with it.
        m.letter('m');
        CHECK(m.leafRow(m.pv.sel) && m.pv.group == 1 && m.menu.groups[1].rows[static_cast<size_t>(m.pv.sel)].label[0] == 'M');
        // The wheel scrolls the presets, the lit one stays lit.
        const int lit = m.pv.sel;
        m.key(PK_HOME);
        m.wheel(3);
        CHECK(m.p.listFirst == 3 && m.pv.sel == 1);
        m.wheel(-3);
        CHECK(m.p.listFirst == 0);
        (void)lit;
        // A press on the scroll bar below its thumb: a page down; its release and click pick nothing (Q190).
        {
            const Rect th = listThumb(m.p);
            CHECK(m.barPress(m.p.track.x, th.y + th.h + 1) && m.p.listFirst == std::min(static_cast<int>(kPresetPanelRows), 29 - static_cast<int>(kPresetPanelRows)) && m.pv.sel == 1);
            m.barRelease(m.p.track.x, th.y + th.h + 1);
            CHECK(m.click(m.p.track.x, th.y + th.h + 1) == kPopNone && m.p.listFirst == std::min(static_cast<int>(kPresetPanelRows), 29 - static_cast<int>(kPresetPanelRows)));
            m.wheel(-100);
        }
        // A click on a preset loads it and the panel stays open; Enter loads it and says to close.
        const int row2 = m.find(PZ_ROWS, 2);
        const Rect r2 = m.p.cells[static_cast<size_t>(row2)].r;
        const int cmd2 = m.p.info[static_cast<size_t>(row2)].cmd;
        CHECK(cmd2 >= 0 && m.menu.order[static_cast<size_t>(cmd2)].builtin);
        CHECK(m.click(r2.x + r2.w - 1, r2.y + r2.h - 1) == cmd2 && !m.pickedByKey && m.pv.sel == 2);
        CHECK(m.key(PK_DOWN) == kPopNone && m.pv.sel == 3 && m.key(PK_ENTER) == m.menu.groups[1].rows[3].leaf && m.pickedByKey);
        // Left goes back to the groups; Up from the first group to UNDO, then NAME; Right SAVE; Down DELETE.
        CHECK(m.key(PK_LEFT) == kPopNone && m.p.cursor == m.find(PZ_GROUPS, 1));
        CHECK(m.key(PK_UP) == kPopNone && m.p.cursor == m.find(PZ_GROUPS, 0));
        CHECK(m.key(PK_UP) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 4));
        CHECK(m.key(PK_ENTER) == PA_COPY_TEXT);
        CHECK(m.key(PK_UP) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 6));
        CHECK(m.key(PK_ENTER) == PA_INIT);
        CHECK(m.key(PK_RIGHT) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 2));
        CHECK(m.key(PK_LEFT) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 6));
        CHECK(m.key(PK_UP) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 0));
        CHECK(m.key(PK_RIGHT) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 1));
        CHECK(m.key(PK_DOWN) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 3));
        CHECK(m.key(PK_DOWN) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 5));
        CHECK(m.key(PK_ENTER) == PA_PASTE_TEXT);
        CHECK(m.key(PK_LEFT) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 4));
        CHECK(m.key(PK_RIGHT) == kPopNone && m.p.cursor == m.find(PZ_ACTS, 5));
        CHECK(m.key(PK_DOWN) == kPopNone && m.p.cursor == m.find(PZ_ROWS, m.pv.sel));
        // Esc closes; so does a click outside; a click on the frame between cells does nothing.
        CHECK(m.click(m.p.panels[0].x + 1, m.p.panels[0].y + m.p.panels[0].h - 2) == kPopNone);
        CHECK(m.click(m.p.bounds().x - 1, jr.y) == kPopClose);
        CHECK(m.key(PK_ESC) == kPopClose);
    }
    // No saved presets: USER says so, DELETE is greyed.
    {
        PopupMenu e = PopupMenu::presetPanel(presetMenu({}, ""), Rect{-4000, -4000, 8000, 8000});
        bool none = false;
        for (const PopText& t : e.p.texts) none = none || t.s == "NO SAVED PRESETS YET";
        CHECK(none && e.find(PZ_ROWS, 0) < 0 && !e.p.cells[static_cast<size_t>(e.find(PZ_ACTS, 3))].enabled);
        CHECK(e.p.cursor == e.find(PZ_GROUPS, 0));
    }
    // A short work area: fewer rows, the frame still inside it.
    {
        const Rect shortArea{0, 0, 800, kHeadH + presetPanelHeight(8)};
        PopupMenu s = PopupMenu::presetPanel(presetMenu({}, "Minor 9ths, rootless"), shortArea);
        CHECK(s.panelRows() == 8 && s.p.panels[0].y + s.p.panels[0].h <= shortArea.y + shortArea.h);
        CHECK(s.pv.group == 1 && s.find(PZ_ROWS, s.pv.sel) >= 0);  // the loaded preset is in view
    }
}

static void testPickerFit() {
    {
        const auto items=scaleMenuItems();
        CHECK(items.size()==static_cast<unsigned>(ScaleMode::Count)+8);
        auto m=PopupMenu::dropDown(items,scaleMenuRow(0),Rect{0,0,300,kCtlH},Rect{0,0,1024,768});
        unsigned headings=0, entries=0;
        for (int i=0; i<static_cast<int>(items.size()); ++i) {
            if (listHeading(items[i])) { ++headings; CHECK(!m.usable(i) && scaleMenuModeAt(i)==-1); }
            else { ++entries; CHECK(m.usable(i)); CHECK(scaleMenuRow(scaleMenuModeAt(i))==i); }
        }
        CHECK(headings==8 && entries==static_cast<unsigned>(ScaleMode::Count));
        CHECK(scaleMenuModeAt(m.step(-1,1))==static_cast<int>(ScaleMode::Major));
        CHECK(scaleMenuModeAt(static_cast<int>(items.size())-1)==static_cast<int>(ScaleMode::Messiaen7));
        CHECK(scaleMenuModeAt(-1)==-1);
        for (int i=0; i<static_cast<int>(items.size()); ++i) if(m.usable(i)) {
            m.light(i); CHECK(m.lit==i);
            for(const auto& info : m.p.info) CHECK(m.usable(info.cmd));
        }
    }
    const int pickers[] = {C_KEY,    C_SCALE,  C_LAYOUT,     C_COLOUR,    C_RANGE,       C_VOICING,
                           C_FAMILY, C_TARGET, C_STRUM_RATE, C_STRUM_DIR, C_STRUM_LENGTH};
    size_t longest = 0;
    std::string longestText;
    for (int d = 0; d < 2; ++d) {
        View v;
        v.labelsInside = d == 1;
        const std::vector<Control> cs = controls(v);
        for (unsigned sc = 0; sc < static_cast<unsigned>(ScaleMode::Count); ++sc)
            for (uint8_t tonic = 0; tonic < 12; ++tonic) {
                ChordRouter r = appRouter();
                (void)r.map.setScale(static_cast<ScaleMode>(sc));
                CHECK(r.map.setTonic(tonic));
                for (int ctl : pickers) {
                    Control k = cs[static_cast<size_t>(ctl)];
                    const int pre = v.labelsInside ? textW(std::string(boxName(k)) + ":") + gM.nameGap : 0;
                    const int room = k.r.w - gM.pickerPad - pre;
                    for (const std::string& s : choicesFor(ctl, &r)) {
                        k.value = s;
                        const std::string shown = choiceCaps(ctl, boxText(k, v.labelsInside));  // as drawn (Q159)
                        if (textW(shown) > room)
                            printf("%s: %s \"%s\" does not fit %d px\n", d ? "D" : "F", k.label.c_str(), shown.c_str(), room);
                        CHECK(textW(shown) <= room);
                        if (d && glyphs(shown).size() > longest) { longest = glyphs(shown).size(); longestText = shown; }
                    }
                }
            }
    }
    printf("longest picker value in layout D: \"%s\" (%d characters)\n", longestText.c_str(), static_cast<int>(longest));
    // Exception 14: the three short forms, and the menus keep the full text.
    View v;
    std::vector<Control> cs = controls(v);
    Control range = cs[C_RANGE], target = cs[C_TARGET];
    range.value = "In key + outside";
    target.value = "III (F#quartal)";
    CHECK(boxText(range, true) == "+ Outside" && boxText(range, false) == "In key + outside");
    CHECK(boxText(target, true) == "III" && boxText(target, false) == "III (F#quartal)");
    CHECK(std::string(boxName(cs[C_VOICING])) == "VOICING" && std::string(boxName(cs[C_COLOUR])) == "EXTENSIONS");
    const std::vector<std::string> ranges = choicesFor(C_RANGE);
    CHECK(std::find(ranges.begin(), ranges.end(), "In key + outside") != ranges.end());
    // Scale audit 04: under SCALE Chromatic, RANGE, LEAD TO and KEYS are grey and the hint says why.
    {
        View ch;
        ch.mode = 1;
        ch.chromaticScale = true;
        const std::vector<Control> cc = controls(ch);
        CHECK(!cc[C_RANGE].enabled && !cc[C_TARGET].enabled && !cc[C_LAYOUT].enabled && cc[C_SCALE].enabled);
        CHECK(greyReason(ch, C_RANGE) == "RANGE: SCALE CHROMATIC HOLDS EVERY NOTE, SO NO CHORD IS OUTSIDE IT");
        CHECK(greyReason(ch, C_TARGET) == "LEAD TO: SCALE CHROMATIC HAS NO STEPS TO LEAD INTO");
        CHECK(greyReason(ch, C_LAYOUT) == "KEYS: SCALE CHROMATIC USES EVERY KEY AS IT IS");
        View major;
        major.mode = 1;
        const std::vector<Control> cm = controls(major);
        CHECK(cm[C_RANGE].enabled && cm[C_TARGET].enabled && cm[C_LAYOUT].enabled);
    }
    // Scale audit 06: LEAD TO offers only steps whose chord can be led into (major or minor), so C major has
    // no vii (B dim); SCALE Chromatic offers none. Choice 0 is Off; choice i is the (i-1)th offered step.
    {
        SmartChordSettings cmaj;
        const std::vector<unsigned> ds = leadTargetDegrees(cmaj);
        CHECK(ds.size() == 6 && std::find(ds.begin(), ds.end(), 6u) == ds.end());
        CHECK(leadTargetAt(cmaj, 0) == kNoLeadTarget && leadTargetAt(cmaj, 1) == ds[0] && leadTargetAt(cmaj, 6) == ds[5]);
        CHECK(leadTargetAt(cmaj, 7) == kNoLeadTarget);
        SmartChordSettings chs;
        chs.scale = ScaleMode::Chromatic;
        CHECK(leadTargetDegrees(chs).empty() && leadTargetAt(chs, 1) == kNoLeadTarget);
    }
    // Q221 A: LENGTH shows STEP in the box and ONE STEP in its list; the other STRUM values show whole.
    Control length = cs[C_STRUM_LENGTH], rate = cs[C_STRUM_RATE], dir = cs[C_STRUM_DIR];
    length.value = "ONE STEP";
    CHECK(boxText(length, true) == "STEP" && boxText(length, false) == "ONE STEP");
    length.value = "RING";
    CHECK(boxText(length, true) == "RING");
    rate.value = "2000 MS";
    dir.value = "DOWN: HIGH TO LOW";
    CHECK(boxText(rate, true) == "2000 MS" && boxText(dir, true) == "DOWN: HIGH TO LOW");
    CHECK(std::string(boxName(rate)) == "RATE" && std::string(boxName(dir)) == "DIRECTION" &&
          std::string(boxName(length)) == "LENGTH");
    // The STRUM lists (strum-plan.md 1.9): RATE is VELOCITY then the 20 gaps; each list marks the router value.
    const std::vector<std::string> rates = choicesFor(C_STRUM_RATE);
    CHECK(rates.size() == 21 && rates.front() == "VELOCITY" && rates[1] == "2 MS" && rates.back() == "2000 MS");
    CHECK(choicesFor(C_STRUM_DIR) == (std::vector<std::string>{"UP: LOW TO HIGH", "DOWN: HIGH TO LOW", "ALTERNATE"}));
    CHECK(choicesFor(C_STRUM_LENGTH) == (std::vector<std::string>{"RING", "ONE STEP"}));
    ChordRouter r = appRouter();
    CHECK(currentChoice(C_STRUM_RATE, r) == 0 && currentChoice(C_STRUM_DIR, r) == 0 &&
          currentChoice(C_STRUM_LENGTH, r) == 0);
    for (unsigned i = 0; i < kStrumRateCount; ++i) {
        r.strumMs = kStrumRates[i];
        const int at = currentChoice(C_STRUM_RATE, r);
        CHECK(at == static_cast<int>(i) + 1 && strumRateAt(at) == r.strumMs);
        CHECK(rates[static_cast<size_t>(at)] == strumRateName(r.strumMs));
    }
    r.strumDir = StrumDirection::Alternate;
    r.strumLength = StrumLength::OneStep;
    CHECK(currentChoice(C_STRUM_DIR, r) == 2 && currentChoice(C_STRUM_LENGTH, r) == 1);
    View fv;
    KnobLearn kl;
    fillFromRouter(fv, r, 0, kl);
    CHECK(fv.strumRate == "2000 MS" && fv.strumDir == "ALTERNATE" && fv.strumLength == "ONE STEP");
    CHECK(controls(fv)[C_STRUM_LENGTH].value == "ONE STEP");
}

// Q159 A: every drop-down value in capitals, in the box and in its list; chord and note names keep their
// case; device names all capitals.
static void testChoiceCaps() {
    CHECK(choiceCaps(C_SCALE, "Major") == "MAJOR" && choiceCaps(C_RANGE, "In key + outside") == "IN KEY + OUTSIDE");
    CHECK(choiceCaps(C_TARGET, "Off") == "OFF" && choiceCaps(C_TARGET, "III (F#quartal)") == "III (F#quartal)");
    CHECK(choiceCaps(C_TARGET, "vi (Am7)") == "VI (Am7)" && choiceCaps(C_KEY, "Db") == "Db");
    CHECK(choiceCaps(C_INPUT, "MPK225 Port A") == "MPK225 PORT A" && choiceCaps(C_OUTPUT, "Am Synth") == "AM SYNTH");
    // Every list's words are capitals; the chord inside LEAD TO's brackets is as the chord map names it.
    for (unsigned sc = 0; sc < static_cast<unsigned>(ScaleMode::Count); ++sc)
        for (uint8_t tonic = 0; tonic < 12; ++tonic) {
            ChordRouter r = appRouter();
            (void)r.map.setScale(static_cast<ScaleMode>(sc));
            CHECK(r.map.setTonic(tonic));
            for (int ctl : {C_KEY, C_SCALE, C_LAYOUT, C_COLOUR, C_RANGE, C_VOICING, C_FAMILY, C_TARGET, C_LEARN_FOR,
                            C_STRUM_RATE, C_STRUM_DIR, C_STRUM_LENGTH})
                for (const std::string& s : choicesFor(ctl, &r)) {
                    const std::string c = choiceCaps(ctl, s);
                    const size_t open = s.find('(');
                    const std::string words = open == std::string::npos ? c : c.substr(0, open);
                    if (ctl != C_KEY) CHECK(words == upper(words));
                    if (ctl == C_TARGET && open != std::string::npos) {
                        if (c.substr(open) != s.substr(open)) printf("LEAD TO \"%s\" shows as \"%s\"\n", s.c_str(), c.c_str());
                        CHECK(c.substr(open) == s.substr(open));
                    }
                    if (ctl == C_KEY) CHECK(c == s);  // note names as they are
                }
        }
}

// M81: HELP's text can be selected and copied as plain text, and its web addresses are links that open in
// the browser, only the addresses HelpText.h itself writes. A fake clipboard and a fake browser (helpIo).
static void testHelpCopyLinks() {
    const HelpIo saved = helpIo();
    std::vector<std::string> clip, opened;
    helpIo().copy = [&](const std::string& s) { clip.push_back(s); };
    helpIo().open = [&](const std::string& s) { opened.push_back(s); };
    const std::string loop = "https://www.tobias-erichsen.de/software/loopmidi.html";
    const std::string be1 = "https://www.nerds.de/en/loopbe1.html";
    // The text is plain ASCII, so a letter is a byte (the selection's columns are both).
    for (int s = 0; s < H_COUNT; ++s)
        for (const char* q = kHelpSections[s].text; *q; ++q) CHECK(static_cast<unsigned char>(*q) < 0x80);
    // Finding the addresses: in full from "https://", the sentence's full stop, comma or bracket left out.
    {
        const std::vector<HelpSpan> sp = helpLinkSpans("See https://a.example/x. Or (https://b.example/y), http://c.example and https:// alone");
        CHECK(sp.size() == 2 && sp[0].url == "https://a.example/x" && sp[1].url == "https://b.example/y");
        CHECK(sp[0].from == 4 && sp[0].to == 4 + static_cast<int>(sp[0].url.size()));
    }
    const std::vector<std::string>& adr = helpAddresses();
    CHECK(std::find(adr.begin(), adr.end(), loop) != adr.end() && std::find(adr.begin(), adr.end(), be1) != adr.end());
    for (const std::string& a : adr) CHECK(a.rfind("https://", 0) == 0 && helpAllowed(a));
    // Only HelpText.h's own https addresses open; anything else is refused before the browser is asked.
    CHECK(!openHelpLink("https://example.com/") && !openHelpLink("http://www.tobias-erichsen.de/software/loopmidi.html") &&
          !openHelpLink(loop + "?x") && !openHelpLink("") && opened.empty());
    CHECK(openHelpLink(be1) && opened.size() == 1 && opened[0] == be1);
    opened.clear();
    // Every address in the text is a link at every size, on a full screen and a small one: on one line, or,
    // where it is longer than a line, in pieces on the lines that follow, which read as the whole address;
    // a wrapped address is copied whole (no line break in it).
    bool wrapped = false;
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        for (const Rect wa : {Rect{0, 0, 1024, 728}, Rect{0, 0, 800, 560}}) {
            for (int s = 0; s < H_COUNT; ++s) {
                const std::vector<HelpLine> ls = helpLines(s, helpTextW(wa));
                const std::vector<PopLink> lk = helpLinksOf(ls);
                const std::vector<HelpSpan> want = helpLinkSpans(kHelpSections[s].text);
                CHECK(helpLinkCount(lk) == static_cast<int>(want.size()));
                for (size_t i = 0; i < want.size(); ++i) {
                    std::string read;
                    int last = -1;
                    for (const PopLink& l : lk) {
                        if (l.index != static_cast<int>(i)) continue;
                        CHECK(l.url == want[i].url && (last < 0 || (l.line == last + 1 && l.from == 0)));
                        read += ls[static_cast<size_t>(l.line)].s.substr(static_cast<size_t>(l.from), static_cast<size_t>(l.to - l.from));
                        wrapped = wrapped || last >= 0;
                        last = l.line;
                    }
                    CHECK(read == want[i].url);
                }
                if (s != H_CONNECT) continue;
                PopupMenu m = PopupMenu::helpWindow(s, wa);
                m.helpSelectAll();
                const std::string all = m.helpCopyText();
                for (const HelpSpan& h : want) CHECK(all.find(h.url) != std::string::npos);
            }
        }
    }
    CHECK(wrapped);  // the loopMIDI address is longer than a line at 1.5X on an 800-pixel screen
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        const Rect wa{0, 0, 1024, 728};
        PopupMenu m = PopupMenu::helpWindow(H_CONNECT, wa);
        const std::vector<HelpLine>& ls = m.hlines;
        CHECK(!ls.empty() && m.hlinks.size() >= 2 && m.hlinks[0].url == loop);
        // The links shown: under the letters of their address, drawn in the link colour and underlined; the
        // hand over them, the text beam over the rest of the text, the arrow on the parts and CLOSE.
        m.helpTab(false);  // brings the first link into view
        m.helpTab(true);
        CHECK(m.helpLink < 0 && !m.p.links.empty());
        {
            Canvas c(wa.w, wa.h, R_BG);
            drawPopup(c, m.p);
            for (const PopLink& l : m.p.links) {
                CHECK(m.helpLinkAt(l.r.x + l.r.w / 2, l.r.y + l.r.h / 2) == l.index && l.r.h == kFontH + kGap);
                CHECK(m.helpCursorAt(l.r.x + l.r.w / 2, l.r.y + l.r.h / 2) == 2);
                const PopText* t = nullptr;
                for (const PopText& x : m.p.texts)
                    if (x.body && x.line == l.line) t = &x;
                CHECK(t != nullptr);
                if (!t) continue;
                const int adv = helpAdvance(t->bold), x0 = t->x + l.from * adv, x1 = t->x + l.to * adv - kFontSpace();
                CHECK(l.r.x <= x0 && l.r.x + l.r.w >= x1);
                int ink = 0, under = 0;
                const int gy = t->y + kTextDy;
                for (int x = x0; x < x1; ++x) {
                    for (int y = gy; y < gy + kFontH; ++y) ink += c.at(x, y) == R_DISP_MID;
                    under += c.at(x, gy + kFontH) == R_DISP_MID;
                }
                CHECK(ink > 0 && under >= (x1 - x0) * 3 / 4);
            }
        }
        const Rect part = m.p.cells[1 + H_START].r;
        CHECK(m.helpCursorAt(part.x + 1, part.y + 1) == 0 && m.helpCursorAt(m.p.cells[0].r.x + 1, m.p.cells[0].r.y + 1) == 0);
        // A text line beside the links, and a point on its second letter.
        // (a copy: a press rebuilds the window's texts)
        std::optional<PopText> t0;
        for (const PopText& t : m.p.texts)
            if (t.body && t.line >= 0 && t.s.size() > 3 && t.s[1] != ' ' && helpLinkSpans(t.s).empty()) {
                t0 = t;
                break;
            }
        CHECK(t0.has_value());
        if (!t0) continue;
        const int line0 = t0->line, adv0 = helpAdvance(t0->bold);
        const int wx = t0->x + adv0 + 1, wy = t0->y + kTextDy + kFontH / 2;
        CHECK(m.helpCursorAt(wx, wy) == 1 && m.helpLinkAt(wx, wy) < 0);
        // A double click selects the word; Shift+click grows the selection from where it started.
        CHECK(m.helpPress(wx, wy, false, 2) && !m.helpRelease(wx, wy) && m.hasSel());
        {
            const std::string w = m.helpCopyText(), &s = ls[static_cast<size_t>(line0)].s;
            CHECK(!w.empty() && w.find(' ') == std::string::npos && s.rfind(w, 0) == 0 && (w.size() == s.size() || s[w.size()] == ' '));
        }
        CHECK(m.helpPress(wx, wy, false, 1) && !m.helpRelease(wx, wy) && !m.hasSel());
        const int ex = t0->x + 3 * adv0 + 1;
        CHECK(m.helpPress(ex, wy, true, 1) && !m.helpRelease(ex, wy) && m.hasSel());
        CHECK(m.helpCopyText() == ls[static_cast<size_t>(line0)].s.substr(1, 2));
        // A drag selects (and opens nothing, even from a link); press and release on a link opens it.
        const PopLink lk = m.p.links[0];
        const int lx = lk.r.x + lk.r.w / 2, ly = lk.r.y + lk.r.h / 2;
        CHECK(m.helpPress(lx, ly, false, 1) && m.helpDrag(wx, wy) && !m.helpRelease(wx, wy) && m.hasSel() && opened.empty());
        CHECK(m.helpPress(lx, ly, false, 1) && m.helpRelease(lx, ly) && opened.size() == 1 && opened[0] == lk.url && !m.hasSel());
        opened.clear();
        // Not on the text: the press is not the text's (the parts and CLOSE take it as before).
        CHECK(!m.helpPress(part.x + 1, part.y + 1, false, 1) && !m.textHeld);
        // The selection is drawn on the theme's head band, its letters in the head's text colour.
        m.helpSelectAll();
        {
            Canvas c(wa.w, wa.h, R_BG);
            drawPopup(c, m.p);
            int band = 0, letters = 0;
            const Rect ta = m.p.textArea;
            for (int y = ta.y; y < ta.y + ta.h; ++y)
                for (int x = ta.x; x < ta.x + ta.w; ++x) band += c.at(x, y) == R_HEAD, letters += c.at(x, y) == R_HEAD_TEXT;
            CHECK(band > 0 && letters > 0);
        }
        // SELECT ALL then copy: plain text with Windows line breaks as the lines show, an empty line above a
        // heading, the steps' numbers kept and their wrapped lines hanging under the words.
        const std::string all = m.helpCopyText();
        CHECK(m.helpCopy() && clip.size() == 1 && clip[0] == all);
        clip.clear();
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i] == '\n') CHECK(i > 0 && all[i - 1] == '\r');
        CHECK(all.find("\r\n1. Download") != std::string::npos && all.find("\r\n2. ") != std::string::npos);
        CHECK(all.find(loop) != std::string::npos && all.find(be1) != std::string::npos);
        for (size_t i = 0; i < ls.size(); ++i) {
            if (ls[i].s.rfind("1. Download", 0) == 0 && i + 1 < ls.size()) {
                m.selAnchor = PopupMenu::HelpPos{static_cast<int>(i), 0};
                m.selCaret = PopupMenu::HelpPos{static_cast<int>(i) + 1, m.lineLen(static_cast<int>(i) + 1)};
                CHECK(m.helpCopyText() == ls[i].s + "\r\n" + std::string(static_cast<size_t>(ls[i + 1].indent), ' ') + ls[i + 1].s);
            }
            if (i > 0 && ls[i].head) {
                m.selAnchor = PopupMenu::HelpPos{static_cast<int>(i) - 1, 0};
                m.selCaret = PopupMenu::HelpPos{static_cast<int>(i), m.lineLen(static_cast<int>(i))};
                CHECK(m.helpCopyText() == ls[i - 1].s + "\r\n\r\n" + ls[i].s);
            }
        }
        // Nothing selected: Ctrl+C copies nothing.
        m.selAnchor = m.selCaret = PopupMenu::HelpPos{};
        CHECK(!m.helpCopy() && clip.empty());
        // Tab from the part's row: each link in reading order, then CLOSE, then the row again; Shift+Tab back.
        PopupMenu k = PopupMenu::helpWindow(H_CONNECT, wa);
        const int n = static_cast<int>(k.hlinks.size());
        for (int i = 0; i < n; ++i) {
            k.helpTab(false);
            CHECK(k.helpLink == i && k.p.linkFocus == i && k.p.cursor < 0);
            bool shown = false;
            for (const PopLink& l : k.p.links) shown = shown || l.index == i;
            CHECK(shown);
        }
        k.helpTab(false);
        CHECK(k.helpLink < 0 && k.p.info[static_cast<size_t>(k.p.cursor)].list == HZ_CLOSE);
        k.helpTab(false);
        CHECK(k.helpLink < 0 && k.p.info[static_cast<size_t>(k.p.cursor)].list == HZ_PARTS);
        k.helpTab(true);
        CHECK(k.p.info[static_cast<size_t>(k.p.cursor)].list == HZ_CLOSE);
        k.helpTab(true);
        CHECK(k.helpLink == n - 1);
        // M102: from the keys the link's frame shows; a press in the text hides it, and Tab shows it again.
        {
            PopupMenu q = k;
            const Rect ta = q.p.textArea;
            CHECK(q.byKeys && q.p.keys && q.p.linkFocus == n - 1);
            (void)q.helpPress(ta.x + 1, ta.y + 1, false, 1);
            (void)q.helpRelease(ta.x + 1, ta.y + 1);
            CHECK(!q.byKeys && !q.p.keys);
            q.helpTab(false);
            CHECK(q.byKeys && q.p.keys);
        }
        // On a link: Enter opens it; an arrow leaves it for the part's row without moving; Esc closes.
        CHECK(k.key(PK_ENTER) == kPopNone && opened.size() == 1 && opened[0] == k.hlinks[static_cast<size_t>(n - 1)].url);
        opened.clear();
        CHECK(k.key(PK_DOWN) == kPopNone && k.helpLink < 0 && k.helpSection == H_CONNECT &&
              k.p.info[static_cast<size_t>(k.p.cursor)].list == HZ_PARTS);
        k.helpTab(false);
        CHECK(k.key(PK_ESC) == kPopClose);
        // The right-click menu: COPY (grey with nothing selected) and SELECT ALL on the text, OPEN LINK and
        // COPY LINK on a link; framed buttons three columns wide, on the columns.
        for (int on = 0; on < 2; ++on)
            for (int sel = 0; sel < 2; ++sel) {
                const Popup q = PopupMenu::helpContextPopup(on != 0, sel != 0);
                CHECK(q.cells.size() == 2 && q.panels.size() == 1);
                CHECK(q.cells[0].label == (on ? "OPEN LINK" : "COPY") && q.cells[1].label == (on ? "COPY LINK" : "SELECT ALL"));
                CHECK(q.cells[0].enabled == (on || sel) && q.cells[1].enabled);
                for (const Control& c : q.cells)
                    CHECK(c.kind == Kind::Button && c.r.x == kMargin && c.r.w == colsW(3) && textW(c.label) + 2 * gM.boxTextDx <= c.r.w);
                CHECK(q.cells[1].r.y == q.cells[0].r.y + kPitch && q.panels[0].w == colsW(3) + 2 * kMargin);
            }
        PopupMenu d = PopupMenu::helpWindow(H_CONNECT, wa);
        d.helpDo(PopupMenu::HC_COPY_LINK, loop);
        d.helpDo(PopupMenu::HC_COPY_LINK, "https://example.com/");
        d.helpDo(PopupMenu::HC_OPEN_LINK, "https://example.com/");
        CHECK(clip.size() == 1 && clip[0] == loop && opened.empty());
        d.helpDo(PopupMenu::HC_OPEN_LINK, loop);
        d.helpDo(PopupMenu::HC_SELECT_ALL, "");
        d.helpDo(PopupMenu::HC_COPY, "");
        CHECK(opened.size() == 1 && clip.size() == 2 && clip[1] == d.helpCopyText() && d.hasSel());
        clip.clear(), opened.clear();
        // Another part: nothing selected, no link lit.
        d.helpTab(false);
        d.pickHelp(H_START);
        CHECK(!d.hasSel() && d.helpLink < 0);
    }
    helpIo() = saved;
}

// Q147: MENU > HELP opens a help window Leia draws (helpPopup / PopupMenu::helpWindow): the parts on the
// left, the text on the right, at every size on a 1024 x 768 screen (work area 728 high), on the grid.
static void testHelpWindow() {
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        const Rect wa{0, 0, 1024, 728};
        for (int s = 0; s < leiahelp::H_COUNT; ++s) {
            const PopupMenu m = PopupMenu::helpWindow(s, wa);
            const Popup& p = m.p;
            CHECK(m.help && m.helpSection == s && p.panels.size() == 1);
            const Rect f = p.panels[0];
            CHECK(f.x >= wa.x && f.y >= wa.y && f.x + f.w <= wa.x + wa.w && f.y + f.h <= wa.y + wa.h);
            CHECK(f.w == colsW(helpCols(wa)) + 2 * kMargin);
            CHECK(p.cells.size() == static_cast<size_t>(leiahelp::H_COUNT + 1) && p.cells[0].label == "CLOSE");
            CHECK(p.listFirst == 0 && p.listShown >= 1 && p.listShown <= p.listTotal && f.h == helpHeight(helpRows(wa)));
            CHECK(p.cursor >= 0 && p.info[static_cast<size_t>(p.cursor)].list == HZ_PARTS && p.info[static_cast<size_t>(p.cursor)].kid == s);
            const int dx = f.x - (colX(0) - kMargin);
            for (size_t i = 0; i < p.cells.size(); ++i) {
                const Control& k = p.cells[i];
                // CLOSE on the columns; the parts one gap inside their screen, which is on the columns (Q175).
                const int kx = i > 0 ? k.r.x - kGap : k.r.x, kr = i > 0 ? k.r.x + k.r.w + kGap : k.r.x + k.r.w;
                CHECK(onColumnLeft(kx - dx) && onColumnRight(kr - dx) && k.r.y + k.r.h <= f.y + f.h);
                if (i > 0) CHECK(p.info[i].plain && p.info[i].open == (static_cast<int>(i) - 1 == s));
                if (i > 0) CHECK(k.label == leiahelp::kHelpSections[i - 1].title && k.on == (static_cast<int>(i) - 1 == s) &&
                                 textW(k.label) + 2 * gM.boxTextDx <= k.r.w);
            }
            // Every row fits its slot and lies in the frame; the part's title and its text start on one left
            // edge, one panel text inset inside the text's column (Q182, M85).
            const int bx = colX(helpTextCol()) + dx, tx = bx + helpTextDx(), tw = helpTextW(wa);
            int titles = 0, flush = 0;
            for (const PopText& t : p.texts) {
                CHECK(popTextW(t) <= t.w && t.y >= f.y && t.y + kCtlH <= f.y + f.h);
                if (t.body) CHECK(t.x >= tx && t.x + t.w == tx + tw && (t.x - tx) % kFontAdvance == 0);
                if (t.body && t.x == tx) ++flush;
                if (!t.body && t.s == leiahelp::kHelpSections[s].title) titles += t.x == tx;
            }
            CHECK(titles == 1 && flush > 0 && helpTextDx() == kPanelTextDx);
            // M85, in pixels: the title's and the text's ink starts exactly the inset after the text box's
            // left edge (a gutter after the parts' screen) and ends at least the inset before the scroll bar.
            {
                Canvas hc(wa.w, wa.h, R_BG);
                drawPopup(hc, p);
                const Rect hb0 = helpTextBox(bx, p.screens[0].y + kGap, helpCols(wa), helpRows(wa));
                int lo = hc.w, hi = -1;
                for (int y = f.y; y < hb0.y + hb0.h; ++y)
                    for (int x = hb0.x; x < p.track.x; ++x)
                        if (hc.at(x, y) == R_TEXT && !p.cells[0].r.contains(x, y)) lo = std::min(lo, x), hi = std::max(hi, x);
                CHECK(lo == hb0.x + helpTextDx() && hi >= lo && p.track.x - 1 - hi >= helpTextDx());
            }
            // The one scroll bar, always there, down the text box's right side (sunk in the face), past the
            // text by a gap; the text box as tall as the parts' screen, its right edge on the last column.
            const int ncols = helpCols(wa), nparts = helpPartCols();
            CHECK(p.screens.size() == 1 && !p.trackOnScreen);
            const Rect hb = helpTextBox(bx, p.screens[0].y + kGap, ncols, helpRows(wa)), ht = scrollTrack(hb);
            CHECK(p.track.x == ht.x && p.track.y == ht.y && p.track.w == ht.w && p.track.h == ht.h && hb.h == p.screens[0].h);
            CHECK(p.track.w == scrollBarW() && p.track.x + p.track.w + scrollGap() + 1 == bx + colsW(ncols - helpTextCol()) &&
                  (p.track.x == tx + tw + helpTextDx() ||
                   (p.track.x > tx + tw + helpTextDx() && (tw + kFontSpace()) / kFontAdvance == kHelpMaxLetters)));
            // Q176: the parts' screen is the fewest columns that hold the longest name (three at every size);
            // Q182: one gutter after it, as PRESET's presets after its groups, then the text's eight columns.
            const Rect ps = p.screens[0];
            int longest = 0;
            for (int i = 0; i < leiahelp::H_COUNT; ++i) longest = std::max(longest, textW(leiahelp::kHelpSections[i].title));
            CHECK(nparts == 3 && helpTextCol() == 3 && ncols == 11 && ps.w == colsW(nparts));
            CHECK(kPanelTextDx + longest + gM.boxTextDx <= ps.w - 2 * kGap);
            CHECK(kPanelTextDx + longest + gM.boxTextDx > colsW(nparts - 1) - 2 * kGap);
            CHECK(onColumnLeft(ps.x - dx) && onColumnRight(ps.x + ps.w - dx) && hb.x - (ps.x + ps.w) == kGap);
            for (size_t i = 1; i < p.cells.size(); ++i)
                CHECK(p.cells[i].r.x + p.cells[i].r.w == ps.x + ps.w - kGap &&
                      kPanelTextDx + textW(p.cells[i].label) + gM.boxTextDx <= p.cells[i].r.w);
        }
        // Too small a screen: the fewest rows, still on it.
        {
            const Rect small{0, 0, 800, kHeadH + helpHeight(kHelpMinRows) - 40};
            const PopupMenu m = PopupMenu::helpWindow(H_START, small);
            CHECK(m.p.panels[0].h == helpHeight(kHelpMinRows) && m.p.panels[0].y >= small.y && m.p.panels[0].x >= 0);
        }
        // Keys: Down and Up pick the next part from its top; PgDn, End and Home scroll; Right lights CLOSE and
        // Enter there closes; Esc closes.
        PopupMenu m = PopupMenu::helpWindow(H_START, wa);
        CHECK(m.key(PK_DOWN) == kPopNone && m.helpSection == H_CONNECT && m.p.listFirst == 0);
        const int total = m.p.listTotal, shown = m.p.listShown;
        const int onScreen = static_cast<int>(std::count_if(m.p.texts.begin(), m.p.texts.end(), [](const PopText& t) { return t.body; }));
        CHECK(m.key(PK_PGDN) == kPopNone && m.p.listFirst == std::min(std::max(1, onScreen - 1), total - shown));
        CHECK(m.key(PK_END) == kPopNone && m.p.listFirst == std::max(0, total - shown));
        CHECK(m.key(PK_HOME) == kPopNone && m.p.listFirst == 0);
        CHECK(m.key(PK_UP) == kPopNone && m.helpSection == H_START && m.key(PK_UP) == kPopNone && m.helpSection == H_START);
        CHECK(m.key(PK_RIGHT) == kPopNone && m.p.info[static_cast<size_t>(m.p.cursor)].list == HZ_CLOSE);
        CHECK(m.key(PK_DOWN) == kPopNone && m.helpSection == H_START);  // on CLOSE, Down keeps the part
        CHECK(m.key(PK_LEFT) == kPopNone && m.p.info[static_cast<size_t>(m.p.cursor)].list == HZ_PARTS);
        CHECK(m.key(PK_ENTER) == kPopNone && m.helpSection == H_START);
        CHECK(m.key(PK_ESC) == kPopClose);
        {
            PopupMenu e = PopupMenu::helpWindow(H_MESSAGES, wa);
            CHECK(e.key(PK_DOWN) == kPopNone && e.helpSection == H_MESSAGES);  // the last part stays
            e.key(PK_RIGHT);
            CHECK(e.key(PK_ENTER) == kPopClose);
        }
        // The wheel: three rows a notch, never past the end; a click on a part shows it from its top.
        PopupMenu w = PopupMenu::helpWindow(H_SKETCH, wa);
        if (w.p.listTotal > w.p.listShown + 3) {
            w.wheel(3);
            CHECK(w.p.listFirst == 3);
        }
        w.wheel(1000);
        CHECK(w.p.listFirst == std::max(0, w.p.listTotal - w.p.listShown));
        w.wheel(-1000);
        CHECK(w.p.listFirst == 0);
        const Rect pk = w.p.cells[1 + H_PAD].r, cl = w.p.cells[0].r, wf = w.p.panels[0];
        // M76: hovering a part only lights it while the pointer is there; it does not open it.
        const int wcur = w.p.cursor;
        w.hover(pk.x + 1, pk.y + 1);
        CHECK(w.p.hot == 1 + H_PAD && w.helpSection == H_SKETCH && w.p.cursor == wcur);
        w.hover(wf.x - 10, wf.y - 10);
        CHECK(w.p.hot == -1 && w.helpSection == H_SKETCH && w.p.cursor == wcur && !w.p.keys);
        CHECK(w.click(pk.x + 1, pk.y + 1) == kPopNone && w.helpSection == H_PAD && w.p.listFirst == 0);
        CHECK(w.click(wf.x + 1, wf.y + wf.h - 2) == kPopNone && w.help);
        CHECK(w.click(cl.x + 1, cl.y + 1) == kPopClose);
        CHECK(w.click(wf.x + wf.w + 1, wf.y + 1) == kPopClose);
    }
    // The text (M74): drawn as written, in sentence case; no line past its slot when wrapped, no word cut.
    for (int s = 0; s < leiahelp::H_COUNT; ++s) {
        const std::vector<HelpLine> ls = helpLines(s, colsW(4));
        CHECK(!ls.empty());
        for (const HelpLine& l : ls) CHECK(l.indent * kFontAdvance + (l.head ? boldW(l.s) : textW(l.s)) <= colsW(4));
    }
    std::string sketch;
    for (const HelpLine& l : helpLines(H_SKETCH, colsW(8))) sketch += l.s + " ";
    CHECK(sketch.find("Dm7 ii.") != std::string::npos && sketch.find("ADD TO SKETCH") != std::string::npos);
    const std::string presetHelp=leiahelp::kHelpSections[H_PRESETS].text;
    const std::string sketchHelp=leiahelp::kHelpSections[H_SKETCH].text;
    CHECK(presetHelp.find("INIT PRESET")!=std::string::npos &&
          presetHelp.find("PIN versus SKETCH")!=std::string::npos &&
          presetHelp.find("pin editing is disabled")!=std::string::npos);
    CHECK(sketchHelp.find("C4 D4 E4 F4 G4 A4 B4 C5")!=std::string::npos &&
          sketchHelp.find("SKETCH KEYS")!=std::string::npos &&
          sketchHelp.find("The lifted chord follows the")!=std::string::npos);
    // The readability audit (M74), at 1X, 1.2X and 1.5X on a 1024-wide screen: 60 to 75 letters to a line;
    // a paragraph's lines 1.3 to 1.5 times the letter height apart, paragraphs a row apart, two rows above a
    // heading; headings bold, nothing dim; the part names in sentence case; no word cut, the web address
    // broken only after a '/', '-' or '.'; the loopMIDI steps numbered, their wrapped lines hanging.
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        const Rect wa{0, 0, 1024, 728};
        const int tw = helpTextW(wa), per = (tw + kFontSpace()) / kFontAdvance;
        CHECK(per >= 60 && per <= 75);
        CHECK(10 * helpLineH() >= 13 * kFontH && 10 * helpLineH() <= 15 * kFontH);
        for (int s = 0; s < leiahelp::H_COUNT; ++s) {
            const std::string title = leiahelp::kHelpSections[s].title;
            CHECK((title.size() > 2 && title[1] >= 'a' && title[1] <= 'z') || title.rfind("PC ", 0) == 0 || title == "MIDI CC");
            const std::vector<HelpLine> ls = helpLines(s, tw);
            for (size_t i = 0; i < ls.size(); ++i) {
                const HelpLine& l = ls[i];
                CHECK(!l.cut && !l.s.empty() && l.s.back() != ' ' && l.s[0] != ' ');
                CHECK(l.indent * kFontAdvance + (l.head ? boldW(l.s) : textW(l.s)) <= tw);
                if (i == 0) { CHECK(l.y == 0); continue; }
                const int gap = l.y - ls[i - 1].y;
                CHECK(l.head ? gap == 2 * kPitch : gap == helpLineH() || gap == kPitch);
                if (l.indent > 0) CHECK(gap == helpLineH() && !l.head);
            }
            const PopupMenu m = PopupMenu::helpWindow(s, wa);
            for (const PopText& t : m.p.texts)
                if (t.body) CHECK(!t.rule && (t.bold || !t.s.empty()));
            CHECK(m.p.texts.size() > 1 && m.p.texts[1].bold && m.p.texts[1].s == title);
        }
        const std::vector<HelpLine> con = helpLines(H_CONNECT, tw);
        bool step1 = false, url = false;
        for (size_t i = 0; i < con.size(); ++i) {
            if (con[i].s.rfind("1. Download", 0) == 0) {
                step1 = true;
                CHECK(i + 1 < con.size() && con[i + 1].indent == 3);
            }
            if (con[i].s.find("loopmidi.html") != std::string::npos) url = true;
        }
        CHECK(step1 && url);
    }
    // A word longer than the line breaks after '/', never in the middle of a word.
    {
        bool cut = false;
        CHECK(helpLongBreak("tobias-erichsen.de/software/loopmidi.html", 20, cut) == 19 && !cut);
        CHECK(helpLongBreak("abcdefghijklmnopqrstuvwxyz", 10, cut) == 10 && cut);
    }
}

// Q175: PRESET is a list you pick from, drawn as CHORDS FOR: the presets on a screen, the sub-type headings
// CHORDS FOR's bands (never cells) at the rows' one left edge, the chosen group a tab in the screen's colour
// opening into it, the lit preset a bright band; Leia's one scroll bar (scrollT wide, centred between the
// rows and the screen's right frame line, a flat thumb of the face's colour at least two controls long,
// one pixel inside the track) on PRESET, the drop-down lists and HELP.
static void testPresetHeadingsAndScrollBars() {
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        CHECK(scrollBarW() == gM.scrollT && kGap + scrollBarRoom() == scrollRoom() && thumbMinH() == 2 * kCtlH);
        const Rect area{0, 0, kW, 4000};
        PopupMenu m = PopupMenu::presetPanel(presetMenu({}, "Minor 9ths, rootless"), area);
        CHECK(m.pv.group == 1 && m.leafRow(m.pv.sel));
        const PresetGroup& g = m.menu.groups[1];
        const int n = static_cast<int>(g.rows.size());
        const int x2 = colX(8), px = x2 + kGap, pw = presetRowW();
        // The screen: four columns from the pane's column, one gap outside the rows.
        CHECK(m.p.screens.size() == 1);
        const Rect sc = m.p.screens[0];
        CHECK(sc.x == x2 && sc.w == colsW(4) && sc.h == m.p.listShown * kPitch + kGap);
        // The bar: centred between the rows and the screen's right frame line (M78).
        const Rect t = m.p.track, st = scrollTrack(sc);
        CHECK(t.x == st.x && t.y == st.y && t.w == st.w && t.h == st.h && m.p.trackOnScreen);
        CHECK(t.w == scrollBarW() && t.x + t.w + scrollGap() + 1 == sc.x + sc.w && t.x == px + pw + scrollGap());
        const Rect th = listThumb(m.p);
        CHECK(th.x == t.x + 1 && th.w == t.w - 2 && th.h >= std::min(thumbMinH(), t.h) && th.y >= t.y + 1 &&
              th.y + th.h <= t.y + t.h - 1);
        // Headings: bands, not cells, at the one left edge the rows' width; the rows the same.
        int bands = 0;
        for (const PopText& pt : m.p.texts)
            if (pt.band) {
                ++bands;
                CHECK(pt.screen && pt.x == px && pt.w == pw && !pt.rule && !pt.body && textW(pt.s) + kPanelTextDx + gM.boxTextDx <= pt.w);
                CHECK(hitTest(m.p.cells, pt.x + 1, pt.y + 1) < 0 && hitTest(m.p.cells, pt.x + pt.w - 1, pt.y + kCtlH - 1) < 0);
            }
        CHECK(bands >= 1);
        for (size_t i = 0; i < m.p.cells.size(); ++i) {
            const PopInfo& in = m.p.info[i];
            if (in.list != PZ_ROWS) continue;
            const Control& k = m.p.cells[i];
            CHECK(!g.rows[static_cast<size_t>(in.kid)].heading && in.plain);
            CHECK(k.r.x == px && k.r.w == pw);  // no indent under a heading: one left edge
        }
        // Drawn: the screen, the bands in R_DISP_OFF, the track on the screen in R_DISP_OFF with a raised
        // R_FACE thumb; the chosen group (JAZZ) a tab in the screen's colour joined to it; the other groups
        // text on the panel; the lit preset (under the keys' cursor) a bright band with the focus ring; the
        // other presets screen text.
        {
            // M76: just opened, no key used yet: no focus ring. The ring appears once the keys are used.
            CHECK(m.p.cursor >= 0 && m.p.info[static_cast<size_t>(m.p.cursor)].list == PZ_ROWS && !m.p.keys);
            m.useKeys(true);
            CHECK(m.p.keys && m.byKeys);
            const Rect f = m.p.bounds();
            Canvas c(kW, f.y + f.h + 4, R_BG);
            drawPopup(c, m.p);
            CHECK(c.at(sc.x, sc.y + sc.h - 1) == R_LINE && c.at(sc.x + sc.w - 1, sc.y) == R_LINE);
            for (const PopText& pt : m.p.texts)
                if (pt.band) CHECK(c.at(pt.x + 1, pt.y + kCtlH / 2) == R_DISP_OFF && c.at(pt.x + pt.w - 1, pt.y) == R_DISP_OFF);
            const Rect tb = listThumb(m.p);
            CHECK(c.at(tb.x + tb.w / 2, tb.y + 3) == R_FACE && c.at(tb.x + tb.w / 2, tb.y + 3) != R_ACCENT);
            CHECK(c.at(t.x, tb.y + tb.h / 2) == R_DISP_OFF);
            const int below = tb.y + tb.h + 2, above = tb.y - 2;
            if (below < t.y + t.h - 1) CHECK(c.at(t.x + t.w / 2, below) == R_DISP_OFF);
            else if (above > t.y) CHECK(c.at(t.x + t.w / 2, above) == R_DISP_OFF);
            const Rect jz = m.p.cells[static_cast<size_t>(m.find(PZ_GROUPS, 1))].r;
            const Rect us = m.p.cells[static_cast<size_t>(m.find(PZ_GROUPS, 0))].r;
            CHECK(jz.x + jz.w == x2 && c.at(jz.x, jz.y) == R_LINE && c.at(jz.x + 2, jz.y + 2) == R_DISP_BG);
            CHECK(c.at(x2, jz.y + jz.h / 2) == R_DISP_BG);  // the tab opens into the screen: no frame line there
            CHECK(c.at(us.x, us.y) == R_FACE && c.at(us.x + us.w - 1, us.y + us.h - 1) == R_FACE);
            const Rect lit = m.p.cells[static_cast<size_t>(m.p.cursor)].r;
            CHECK(c.at(lit.x + 1, lit.y + 1) == R_DISP_MID && c.at(lit.x + lit.w - 2, lit.y + lit.h - 2) == R_DISP_MID);
            CHECK(c.at(lit.x - gM.focusOut, lit.y - gM.focusOut) == R_TEXT);  // the keys' cursor: the focus ring
            int plainRows = 0;
            for (size_t i = 0; i < m.p.cells.size(); ++i) {
                const PopInfo& in = m.p.info[i];
                if (in.list != PZ_ROWS || static_cast<int>(i) == m.p.cursor) continue;
                const Rect k = m.p.cells[i].r;
                CHECK(in.plain && !in.open);
                CHECK(c.at(k.x, k.y) == R_DISP_BG && c.at(k.x + k.w - 1, k.y + k.h - 1) == R_DISP_BG && c.at(k.x + 1, k.y + k.h - 1) == R_DISP_BG);
                ++plainRows;
            }
            CHECK(plainRows >= 3);
            // The pointer's cursor looks different: no ring, a one-pixel outline in the band's ground.
            Popup hp = m.p;
            hp.keys = false;
            hp.hot = hp.cursor;
            Canvas hc(kW, f.y + f.h + 4, R_BG);
            drawPopup(hc, hp);
            CHECK(hc.at(lit.x - gM.focusOut, lit.y - gM.focusOut) != R_TEXT && hc.at(lit.x + 1, lit.y + lit.h / 2) == R_DISP_BG);
            // Before any key and with the pointer elsewhere: no ring and no outline, the chosen preset's band only.
            hp.hot = -1;
            Canvas nc(kW, f.y + f.h + 4, R_BG);
            drawPopup(nc, hp);
            CHECK(nc.at(lit.x - gM.focusOut, lit.y - gM.focusOut) != R_TEXT && nc.at(lit.x + 1, lit.y + lit.h / 2) == R_DISP_MID);
            // M76: hover a row, then move off: every pixel as before, the cursor, the chosen preset and group kept.
            PopupMenu mm = m;
            int other = -1;
            for (size_t i = 0; i < m.p.cells.size() && other < 0; ++i)
                if (m.p.info[i].list == PZ_ROWS && static_cast<int>(i) != m.p.cursor) other = static_cast<int>(i);
            CHECK(other >= 0);
            const Rect orr = mm.p.cells[static_cast<size_t>(other)].r;
            const int cur = mm.p.cursor, sel = mm.pv.sel, grp = mm.pv.group;
            mm.hover(orr.x + 1, orr.y + 1);
            CHECK(mm.p.hot == other);
            Canvas oc(kW, f.y + f.h + 4, R_BG);
            drawPopup(oc, mm.p);
            CHECK(oc.at(orr.x, orr.y) != R_DISP_BG || oc.at(orr.x + 1, orr.y + 1) != R_DISP_BG);  // lit while there
            mm.hover(f.x + f.w + 20, f.y + f.h + 20);
            CHECK(mm.p.hot == -1 && mm.p.cursor == cur && mm.pv.sel == sel && mm.pv.group == grp);
            Canvas ac(kW, f.y + f.h + 4, R_BG);
            drawPopup(ac, mm.p);
            bool same = true;
            for (int y = 0; y < f.y + f.h + 4 && same; ++y)
                for (int x = 0; x < kW; ++x)
                    if (ac.at(x, y) != c.at(x, y)) { same = false; break; }
            CHECK(same);
        }
        // Up and Down never stop on a heading, and step from the preset before one to the preset after it.
        int crossed = 0;
        m.key(PK_HOME);
        CHECK(m.pv.sel == 1);
        for (int k = 0; k < n; ++k) {
            const int prev = m.pv.sel;
            m.key(PK_DOWN);
            CHECK(m.leafRow(m.pv.sel) && m.p.cursor >= 0 && m.p.cursor == m.find(PZ_ROWS, m.pv.sel));  // never under the sticky heading
            if (m.pv.sel == prev + 2) {
                CHECK(g.rows[static_cast<size_t>(prev + 1)].heading);
                ++crossed;
            } else CHECK(m.pv.sel == prev || m.pv.sel == prev + 1);
        }
        CHECK(crossed >= 1 && m.pv.sel == n - 1);
        for (int k = 0; k < n; ++k) {
            m.key(PK_UP);
            CHECK(m.leafRow(m.pv.sel) && (m.pv.sel == 1 || m.p.cursor == m.find(PZ_ROWS, m.pv.sel)));  // never under the sticky heading (Up from the first goes to the actions)
        }
        CHECK(m.pv.sel == 1);
        // A click on a heading picks nothing.
        for (const PopText& pt : m.p.texts)
            if (pt.band) {
                const int sel = m.pv.sel;
                CHECK(m.click(pt.x + 1, pt.y + 1) == kPopNone && m.pv.sel == sel);
                break;
            }
        // A long drop-down list: the bar centred between the rows and the frame's right line (M78).
        std::vector<std::string> items;
        for (int i = 0; i < 40; ++i) items.push_back("ROW " + std::to_string(i));
        const Rect anchor{colX(2), 100, colsW(2), kCtlH};
        const Popup lp = listPopup(items, 0, {}, anchor, Rect{0, 0, kW, anchor.y + kCtlH + 10 * kPitch}, 0);
        const Rect f = lp.panels[0], lt = lp.track;
        CHECK(lp.listShown < lp.listTotal && lt.w == scrollBarW() && lt.x + lt.w + scrollGap() + 1 == f.x + f.w);
        for (const Control& k : lp.cells) CHECK(k.r.x + k.r.w + scrollGap() == lt.x);
        const Rect lth = listThumb(lp);
        CHECK(lth.h >= std::min(thumbMinH(), lt.h));
        PopupMenu dm = PopupMenu::dropDown(items, 0, anchor, Rect{0, 0, kW, anchor.y + kCtlH + 10 * kPitch});
        CHECK(dm.barPress(dm.p.track.x + dm.p.track.w - 1, dm.p.track.y + dm.p.track.h - 1) && dm.first > 0);
    }
}

// M65: every drop-down opens a Leia-drawn list (listPopup / PopupMenu::dropDown).
static void testDropDowns() {
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        View v;
        const std::vector<Control> cs = controls(v);
        const Rect area{0, 0, kW, 4000};
        // Every main-window list at every size: under its drop-down sharing its bottom line, flush with it, at
        // least its width, inside the screen, every choice fitting its row, the current one lit.
        for (int ctl : {C_KEY, C_SCALE, C_LAYOUT, C_COLOUR, C_RANGE, C_VOICING, C_FAMILY, C_TARGET}) {
            ChordRouter r = appRouter();
            std::vector<std::string> items;
            for (const std::string& s : choicesFor(ctl, &r)) items.push_back(choiceCaps(ctl, s));
            const Rect a = cs[static_cast<size_t>(ctl)].r;
            const bool grouped = ctl == C_SCALE;
            if (grouped) items = scaleMenuItems();
            const int cur = grouped ? scaleMenuRow(currentChoice(ctl, r)) : currentChoice(ctl, r);
            const Popup p = listPopup(items, cur, {}, a, area, 0);
            CHECK(p.panels.size() == 1 && p.listTotal == static_cast<int>(items.size()) && (grouped ? p.listShown > 0 && p.listShown <= p.listTotal : p.listShown == p.listTotal));
            const Rect f = p.panels[0];
            CHECK(f.y == a.y + kCtlH - 1 && f.x >= area.x && f.x + f.w <= area.x + area.w && f.y + f.h <= area.y + area.h);
            // Q161: exactly as wide as the drop-down, same left and right edge.
            if (f.x != a.x || f.w != a.w)
                printf("size %d: control %d list at x %d w %d, drop-down x %d w %d\n", size, ctl, f.x, f.w, a.x, a.w);
            CHECK(grouped ? (f.w >= a.w && f.x >= area.x && f.x + f.w <= area.x + area.w) : (f.x == a.x && f.w == a.w));
            if (p.track.h > 0) CHECK(p.track.x + p.track.w <= f.x + f.w);
            int lit = 0;
            for (size_t i = 0; i < p.cells.size(); ++i) {
                const Control& k = p.cells[i];
                CHECK(k.r.w == f.w - 2 * kGap - (p.listShown < p.listTotal ? scrollBarRoom() : 0) && k.r.x == f.x + kGap && p.info[i].row && k.enabled);
                CHECK(k.r.y >= f.y + 1 + kGap && k.r.y + kCtlH + kGap <= f.y + f.h);  // one gap inside all round
                const int room = k.r.w - 2 * gM.boxTextDx - gM.lampTextDx;
                if (textW(k.label) > room) printf("size %d: list row \"%s\" is cut to %d px\n", size, k.label.c_str(), room);
                CHECK(textW(k.label) <= room);  // every choice fits its row uncut
                CHECK(k.label == items[static_cast<size_t>(p.info[i].cmd)]);
                if (k.on) { ++lit; CHECK(p.info[i].cmd == cur); }
            }
            CHECK(lit == 1);
        }
        // SET TO's longest readout fits its box at every size.
        {
            const int room = colsW(3) - 2 * gM.boxTextDx - textW("SET TO:") - gM.nameGap;
            for (const char* s : {"NOTE 127 CH 16 =127", "CC 127 CH 16 =127", "OFF: PASSES", "LEARNING"}) {
                if (textW(s) > room) printf("size %d: SET TO \"%s\" does not fit %d px\n", size, s, room);
                CHECK(textW(s) <= room);
            }
        }
        // MENU's drop-downs open the same list, flush under the cell, inside the window's right edge.
        {
            const Popup tm = titleMenuPopup(v);
            for (int c : {MC_KEYS_CH, MC_SEND_CH, MC_BASS_CH, MC_LEARN_FOR}) {
                const Rect a = tm.cells[static_cast<size_t>(c)].r;
                const std::vector<std::string> items =
                    c == MC_LEARN_FOR ? learnChoices() : channelChoices(c != MC_KEYS_CH);
                const Popup p = listPopup(items, 0, {}, a, Rect{0, 0, kW, 4000}, 0);
                CHECK(p.panels[0].y == a.y + kCtlH - 1 && p.panels[0].x + p.panels[0].w <= kW && p.cells.size() == items.size());
                CHECK(p.panels[0].x == a.x && p.panels[0].w == a.w && p.cells[0].on);
            }
        }
    }
    const Rect anchor{colX(2), 100, colsW(2), kCtlH};
    const Rect big{0, 0, kW, 4000};
    // Separators are thin rules (no cell); an empty list shows one greyed (NONE FOUND) row.
    {
        const Popup p = listPopup({"ONE", "", "TWO"}, 2, {}, anchor, big, 0);
        CHECK(p.cells.size() == 2 && p.texts.size() == 1 && p.texts[0].screen && !p.texts[0].rule && p.texts[0].s.empty());
        CHECK(p.texts[0].y == p.cells[0].r.y + kPitch && p.cells[1].r.y == p.cells[0].r.y + 2 * kPitch && p.cells[1].on);
        CHECK(p.info[1].cmd == 2);
        const Popup e = listPopup({}, -1, {}, anchor, big, 0);
        CHECK(e.cells.size() == 1 && e.cells[0].label == kNoneFound && !e.cells[0].enabled && e.info[0].cmd == -1);
        PopupMenu m = PopupMenu::dropDown({}, -1, anchor, big);
        CHECK(m.key(PK_DOWN) == kPopNone && m.key(PK_ENTER) == kPopNone && m.key(PK_ESC) == kPopClose);
        const Rect r = m.p.cells[0].r;
        CHECK(m.click(r.x + 1, r.y + 1) == kPopNone && m.click(r.x - kMargin - 1, r.y) == kPopClose);
        // The keys step over a separator.
        PopupMenu s = PopupMenu::dropDown({"ONE", "", "TWO"}, 0, anchor, big);
        CHECK(s.lit == 0 && s.key(PK_DOWN) == kPopNone && s.lit == 2 && s.key(PK_DOWN) == kPopNone && s.lit == 2);
        CHECK(s.key(PK_UP) == kPopNone && s.lit == 0 && s.key(PK_ENTER) == 0);
    }
    // Ticks light more lamps; a wide choice keeps the list at the drop-down's width (the row's text is cut).
    {
        const Popup p = listPopup({"A", "B", "C"}, 0, {false, false, true}, anchor, big, 0);
        CHECK(p.cells[0].on && !p.cells[1].on && p.cells[2].on);
        const std::string wide = "A CHOICE MUCH WIDER THAN TWO COLUMNS OF THE WINDOW";
        const Popup w = listPopup({wide}, 0, {}, anchor, big, 0);
        CHECK(w.panels[0].x == anchor.x && w.panels[0].w == anchor.w && w.cells[0].label == wide);
        // At the screen's right edge it stays flush under its drop-down, on the screen.
        const Rect edge{kW - kMargin - colsW(2), 100, colsW(2), kCtlH};
        const Popup e = listPopup({wide}, 0, {}, edge, big, 0);
        CHECK(e.panels[0].x == edge.x && e.panels[0].x + e.panels[0].w <= kW);
    }
    // A long list scrolls inside the screen: under the drop-down when there is more room there, else above it
    // sharing its top line; a bar shows where the shown rows are.
    {
        std::vector<std::string> items;
        for (int i = 0; i < 40; ++i) items.push_back("ROW " + std::to_string(i));
        const Rect small{0, 0, kW, anchor.y + kCtlH + 10 * kPitch};
        const Popup p = listPopup(items, 0, {}, anchor, small, 0);
        CHECK(p.listTotal == 40 && p.listShown < 40 && p.listShown > 1 && p.track.h > 0);
        CHECK(p.panels[0].y + p.panels[0].h <= small.y + small.h && static_cast<int>(p.cells.size()) == p.listShown);
        const Rect high{0, 0, kW, anchor.y + kCtlH + 2 * kPitch};
        const Popup u = listPopup(items, 0, {}, anchor, high, 0);
        CHECK(u.panels[0].y + u.panels[0].h - 1 == anchor.y && u.panels[0].y >= 0);
        const Rect th = listThumb(p);
        CHECK(th.y == p.track.y + 1 && th.h > 0 && th.h < p.track.h - 2);
        // Keys: Down and Up step, PgDn / PgUp a page, End the last, Home the first; the lit row always shows.
        PopupMenu m = PopupMenu::dropDown(items, 5, anchor, small);
        const auto shows = [&m]() { return m.lit >= m.first && m.lit < m.first + m.p.listShown && m.p.cursor >= 0; };
        CHECK(m.lit == 5 && shows());
        CHECK(m.key(PK_DOWN) == kPopNone && m.lit == 6 && m.key(PK_UP) == kPopNone && m.lit == 5);
        CHECK(m.key(PK_PGDN) == kPopNone && m.lit == 5 + m.p.listShown - 1 && shows());
        CHECK(m.key(PK_END) == kPopNone && m.lit == 39 && shows() && m.first == 40 - m.p.listShown);
        CHECK(m.key(PK_PGUP) == kPopNone && m.lit == 39 - (m.p.listShown - 1) && shows());
        CHECK(m.key(PK_HOME) == kPopNone && m.lit == 0 && m.first == 0 && shows());
        CHECK(m.key(PK_LEFT) == kPopNone && m.key(PK_RIGHT) == kPopNone && m.lit == 0 && m.key(PK_ENTER) == 0);
        // The wheel scrolls without moving the lit choice; a press on the bar pages; a click on a row picks it.
        m.wheel(3);
        CHECK(m.first == 3 && m.lit == 0 && m.p.cursor == -1);
        const Rect t = m.p.track;
        CHECK(m.barPress(t.x, t.y + t.h - 1) && m.first > 3 && m.lit == 0);
        m.barRelease(t.x, t.y + t.h - 1);
        CHECK(m.click(t.x, t.y + t.h - 1) == kPopNone);
        const Rect r = m.p.cells[1].r;
        CHECK(m.click(r.x + r.w - 1, r.y + r.h - 1) == m.first + 1);
        CHECK(m.click(m.p.panels[0].x - 1, r.y) == kPopClose && m.click(r.x, m.p.panels[0].y + m.p.panels[0].h) == kPopClose);
        // M76: hover lights the row under the mouse only while it is there; the lit choice (what Enter picks)
        // does not follow it.
        {
            PopupMenu d = PopupMenu::dropDown(items, 5, anchor, small);
            const Rect r2 = d.p.cells[2].r;
            d.hover(r2.x + 1, r2.y + 1);
            CHECK(d.p.hot == 2 && d.lit == 5);
            d.hover(d.p.panels[0].x - 5, r2.y);
            CHECK(d.p.hot == -1 && d.lit == 5 && d.key(PK_ENTER) == 5);
        }
    }
    // A letter jumps to the next choice that starts with it, round to the start; other keys do nothing.
    {
        PopupMenu m = PopupMenu::dropDown({"MAJOR", "MINOR", "DORIAN", "MIXOLYDIAN"}, 0, anchor, big);
        m.letter('m');
        CHECK(m.lit == 1);
        m.letter('M');
        CHECK(m.lit == 3);
        m.letter('m');
        CHECK(m.lit == 0);
        m.letter('d');
        CHECK(m.lit == 2);
        m.letter('z');
        CHECK(m.lit == 2 && m.key(PK_ENTER) == 2);
    }
}

// M78: the scroll bar sits centred in the room right of a list's rows: the same background gap left of the
// track (from the rows' end) as right of it (to the frame's line), and above and below it; the thumb one
// pixel inside the track on every side; the grip's two lines centred in the thumb both ways, at every size
// and every thumb length.
// Q189 A: the thumb as drawn, found from the pixels alone. A flat thumb, a one-pixel R_LINE outline round
// one face colour with no bevel, and a grip of a dark line over a light line on the same x range, with as
// many face pixels left of it as right of it (at least one each) and as many face rows above the pair as
// below it (at least one each); every other inside pixel is face.
static bool gripCentredAt(const Canvas& c, Rect th) {
    if (th.w < 5 || th.h < 6) return false;
    const int inL = th.x + 1, inR = th.x + th.w - 2, inT = th.y + 1, inB = th.y + th.h - 2, mx = th.x + th.w / 2;
    for (int x = th.x; x < th.x + th.w; ++x)
        if (c.at(x, th.y) != R_LINE || c.at(x, th.y + th.h - 1) != R_LINE) return false;
    for (int y = th.y; y < th.y + th.h; ++y)
        if (c.at(th.x, y) != R_LINE || c.at(th.x + th.w - 1, y) != R_LINE) return false;
    int gy = inT;
    while (gy <= inB && c.at(mx, gy) != R_FACE_LO) ++gy;
    if (gy > inB) return false;
    int ly = gy + 1;
    while (ly <= inB && c.at(mx, ly) == R_FACE) ++ly;
    if (ly > inB || c.at(mx, ly) != R_FACE_HI || ly - gy > 2) return false;
    int a = inL, b = inR;
    while (a <= b && c.at(a, gy) == R_FACE) ++a;
    while (b >= a && c.at(b, gy) == R_FACE) --b;
    if (a > b || a - inL < 1 || a - inL != inR - b) return false;
    for (int y = inT; y <= inB; ++y)
        for (int x = inL; x <= inR; ++x) {
            const bool g = x >= a && x <= b && (y == gy || y == ly);
            if (c.at(x, y) != (!g ? R_FACE : y == gy ? R_FACE_LO : R_FACE_HI)) return false;
        }
    const int up = gy - inT, down = inB - ly;
    return up >= 1 && up == down;
}
// Q189 A in both themes: the grip's light line is lighter than the face and its dark line darker, so the
// groove reads the same way in dark and in light.
static bool gripThemesRead() {
    auto lum = [](uint32_t c) { return 299 * ((c >> 16) & 255) + 587 * ((c >> 8) & 255) + 114 * (c & 255); };
    for (const bool light : {false, true}) {
        const uint32_t* p = palette(light);
        if (lum(p[R_FACE_HI]) <= lum(p[R_FACE]) || lum(p[R_FACE]) <= lum(p[R_FACE_LO])) return false;
    }
    return true;
}

static void testScrollBarCentred() {
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        const int g = scrollGap();
        CHECK(g >= 1 && 2 * g + gM.scrollT + 1 == scrollRoom() && kGap + scrollBarRoom() == scrollRoom());
        const Rect box{10, 10, 200, 20 * kCtlH};
        const int right = box.x + box.w - 1, rowsEnd = box.x + box.w - scrollRoom();
        const Rect t = scrollTrack(box);
        CHECK(t.x - rowsEnd == g && right - (t.x + t.w) == g && t.y - (box.y + 1) == g && box.y + box.h - 1 - (t.y + t.h) == g);
        // Drawn: a row's band ending where the rows end, then count the background each side of the bar.
        Canvas c(box.x + box.w + 10, box.y + box.h + 10, R_FACE);
        c.fill(box, R_DISP_BG);
        c.frame(box, R_LINE);
        c.fill(Rect{box.x + 1, box.y + 1, rowsEnd - box.x - 1, kCtlH}, R_DISP_OFF);
        drawScrollBar(c, t, scrollThumb(t, 40, 10, 0));
        const int my = box.y + 1 + kCtlH / 2, mx = t.x + t.w / 2;
        int left = 0, rgt = 0, top = 0, bot = 0;
        while (c.at(rowsEnd + left, my) == R_DISP_BG) ++left;
        while (c.at(right - 1 - rgt, my) == R_DISP_BG) ++rgt;
        while (c.at(mx, box.y + 1 + top) == R_DISP_BG) ++top;
        while (c.at(mx, box.y + box.h - 2 - bot) == R_DISP_BG) ++bot;
        CHECK(c.at(rowsEnd - 1, my) == R_DISP_OFF && c.at(right, my) == R_LINE);
        CHECK(left == g && rgt == g && top == g && bot == g);
        // The thumb: one pixel inside the track left and right, and the same one-pixel gap to the track's end
        // at the top of its travel as at the bottom, for every thumb length.
        for (int total = 11; total <= 80; ++total) {
            const Rect top0 = scrollThumb(t, total, 10, 0), end = scrollThumb(t, total, 10, total - 10);
            CHECK(top0.x - t.x == 1 && t.x + t.w - (top0.x + top0.w) == 1 && end.x == top0.x && end.w == top0.w);
            CHECK(top0.y - t.y == 1 && t.y + t.h - (end.y + end.h) == 1 && end.h == top0.h);
        }
        // Q189 A, the flat thumb and its grip, odd and even thumb lengths, on a screen and sunk in the face, in
        // both themes: as found from the drawn pixels, the grip has equal face left and right and equal face
        // rows above and below; by the numbers, one face pixel each side and the pair's height of the inside's
        // parity.
        CHECK(gripThemesRead());
        for (const bool screen : {true, false})
            for (int total = 11; total <= 80; ++total) {
                const Rect th = scrollThumb(t, total, 10, 0);
                const int gy = scrollGripLo(th), st = scrollGripStep(th);
                CHECK(gy - (th.y + 1) == (th.y + th.h - 2) - (gy + st) && (st + 1) % 2 == (th.h - 2) % 2);
                CHECK(scrollGripX(th) - (th.x + 1) == 1 && (th.x + th.w - 2) - (scrollGripX(th) + scrollGripW(th) - 1) == 1);
                Canvas gc(box.x + box.w + 10, box.y + box.h + 10, R_DISP_BG);
                drawScrollBar(gc, t, th, screen);
                CHECK(gripCentredAt(gc, th));
                if (st == 2) CHECK(gc.at(th.x + th.w / 2, gy + 1) == R_FACE);
            }
        // CHORDS FOR as drawn: every demo whose list scrolls.
        for (int s = 0; s < kDemoCount; ++s) {
            View v;
            buildDemo(s, false, v);
            const int n = static_cast<int>(v.rows.size());
            if (n <= kListRows) continue;
            Canvas lc(kW, layout(v).h);
            render(v, lc);
            CHECK(gripCentredAt(lc, scrollThumb(scrollTrack(layout(v).list), n, kListRows, v.listTop)));
        }
    }
}

// Q190: every scroll bar takes the mouse. Only the drawn track counts, to its exact edges; a press on the
// thumb drags it with the grab point kept, clamped at both ends; a press above or below pages (the rows
// shown less one) towards the pointer and, held, pages again until the thumb reaches it. In the pop-ups none
// of it changes the lit row, the chosen preset, the part shown or the keys' mode, or closes the list.
static void testScrollBarMouse() {
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        const Rect t = scrollTrack(Rect{10, 10, 200, 20 * kCtlH});
        CHECK(t.w == gM.scrollT);
        for (const int total : {11, 25, 40, 80, 300}) {
            const int shown = 10, span = total - shown;
            const Rect th0 = scrollThumb(t, total, shown, 0);
            CHECK(scrollPartAt(t, th0, t.x - 1, th0.y) == kBarOff && scrollPartAt(t, th0, t.x + t.w, th0.y) == kBarOff);
            CHECK(scrollPartAt(t, th0, t.x, t.y - 1) == kBarOff && scrollPartAt(t, th0, t.x, t.y + t.h) == kBarOff);
            CHECK(scrollPartAt(t, th0, t.x, th0.y) == kBarThumb && scrollPartAt(t, th0, t.x + t.w - 1, th0.y + th0.h - 1) == kBarThumb);
            CHECK(scrollPartAt(t, th0, t.x, th0.y + th0.h) == kBarBelow && scrollPartAt(t, th0, t.x + t.w - 1, t.y + t.h - 1) == kBarBelow);
            CHECK(scrollPartAt(t, th0, t.x, t.y) == kBarAbove);
            // A drag from the thumb's middle: at every row's place, down and back up (also off the bar
            // sideways), the thumb's top stays the grab above the pointer; a press that does not move changes
            // nothing; past either end the list stops there.
            ScrollHold h;
            const int gx = t.x + t.w / 2, gy = th0.y + th0.h / 2;
            int first = scrollPress(h, t, total, shown, 0, gx, gy);
            CHECK(first == 0 && h.part == kBarThumb && h.grab == gy - th0.y && !h.paging());
            CHECK(scrollMove(h, t, total, shown, first, gx, gy) == 0);
            for (int f = 0; f <= span; ++f) {
                const int y = scrollThumb(t, total, shown, f).y + h.grab;
                first = scrollMove(h, t, total, shown, first, gx + (f % 2 ? 40 : 0), y);
                CHECK(scrollThumb(t, total, shown, first).y == y - h.grab);
            }
            CHECK(first == span && scrollMove(h, t, total, shown, first, gx, t.y + t.h + 500) == span);
            for (int f = span; f >= 0; --f) {
                const int y = scrollThumb(t, total, shown, f).y + h.grab;
                first = scrollMove(h, t, total, shown, first, gx, y);
                CHECK(scrollThumb(t, total, shown, first).y == y - h.grab);
            }
            CHECK(first == 0 && scrollMove(h, t, total, shown, first, gx, t.y - 500) == 0);
            // Between rows' places: the thumb as near the grab as any row's thumb can be.
            for (int y = t.y - 5; y < t.y + t.h + 5; ++y) {
                const int got = scrollThumb(t, total, shown, scrollMove(h, t, total, shown, span / 2, gx, y)).y;
                int best = 1 << 20;
                for (int f = 0; f <= span; ++f) best = std::min(best, std::abs(scrollThumb(t, total, shown, f).y - (y - h.grab)));
                CHECK(std::abs(got - (y - h.grab)) == best);
            }
            // Paging down from the top with the pointer near the track's end, then up again from the end.
            for (const bool down : {true, false}) {
                ScrollHold pg;
                const int py = down ? t.y + t.h - 2 : t.y + 1;
                int f = scrollPress(pg, t, total, shown, down ? 0 : span, gx, py);
                CHECK(pg.part == (down ? kBarBelow : kBarAbove) && pg.paging());
                CHECK(f == (down ? std::min(span, shown - 1) : std::max(0, span - (shown - 1))));
                scrollMove(pg, t, total, shown, f, t.x + t.w, py);  // off the bar sideways: no repeat
                CHECK(scrollStep(pg, t, total, shown, f) == f);
                scrollMove(pg, t, total, shown, f, t.x, py);
                for (int n = 0; n < 1000; ++n) {
                    const int g = scrollStep(pg, t, total, shown, f);
                    if (g == f) break;
                    CHECK(g == (down ? std::min(span, f + shown - 1) : std::max(0, f - (shown - 1))));
                    f = g;
                }
                const Rect tf = scrollThumb(t, total, shown, f);
                CHECK(down ? f == span && py < tf.y + tf.h : py >= tf.y || f == 0);
            }
            // The pointer stopping mid-way: repeats stop once the thumb has reached it.
            {
                ScrollHold pg;
                const int py = t.y + t.h / 2;
                int f = scrollPress(pg, t, total, shown, 0, gx, py);
                for (int n = 0; n < 1000; ++n) {
                    const int g = scrollStep(pg, t, total, shown, f);
                    if (g == f) break;
                    f = g;
                }
                const Rect tf = scrollThumb(t, total, shown, f);
                CHECK(py < tf.y + tf.h && (f == 0 || py >= scrollThumb(t, total, shown, std::max(0, f - (shown - 1))).y));
            }
        }
        // The pop-ups. press drags the thumb to the end, then pages back up; the list's own state stays.
        const auto exercise = [](PopupMenu& m) {
            m.setFirst(0);
            CHECK(m.scrolls() && m.p.listTotal > m.p.listShown && m.p.listFirst == 0);
            const Rect t = m.p.track;
            const Rect th = scrollThumb(t, m.p.listTotal, m.p.listShown, 0);
            const int x = t.x + t.w / 2, y = th.y + th.h / 2, end = m.p.listTotal - m.p.listShown;
            CHECK(!m.barPress(t.x - 1, y) && !m.bar.held() && !m.onTrack(t.x - 1, y) && m.onTrack(t.x, y) && m.onTrack(t.x + t.w - 1, y));
            CHECK(m.barPress(x, y) && m.bar.part == kBarThumb && m.p.listFirst == 0 && m.p.hot == -1);
            m.barMove(x + 60, y + (t.h - th.h) / 2);  // halfway, off the bar sideways
            const int mid = m.p.listFirst, want = scrollFirstAt(t, m.p.listTotal, m.p.listShown, th.y + (t.h - th.h) / 2);
            CHECK(listThumb(m.p).y == scrollThumb(t, m.p.listTotal, m.p.listShown, want).y && (end < 2 || (mid > 0 && mid < end)));
            m.barMove(x, t.y + t.h + 300);
            CHECK(m.p.listFirst == end);
            m.barRelease(x, t.y + t.h + 300);
            CHECK(!m.bar.held() && m.click(x, t.y + t.h - 2) == kPopNone);  // the bar's click picks nothing
            CHECK(m.barPress(x, t.y) && m.bar.paging() && m.p.listFirst == std::max(0, end - (m.p.listShown - 1)));
            for (int n = 0; n < 1000 && m.p.listFirst > 0; ++n) m.barRepeat();
            CHECK(m.p.listFirst == 0);
            m.barRelease(x, t.y);
            CHECK(m.click(x, t.y) == kPopNone && !m.bar.held());
        };
        std::vector<std::string> items;
        for (int i = 0; i < 40; ++i) items.push_back("ROW " + std::to_string(i));
        const Rect anchor{colX(2), 100, colsW(2), kCtlH};
        for (const bool keys : {false, true}) {
            PopupMenu d = PopupMenu::dropDown(items, 5, anchor, Rect{0, 0, kW, anchor.y + kCtlH + 10 * kPitch});
            d.useKeys(keys);
            exercise(d);
            CHECK(d.lit == 5 && d.byKeys == keys && d.listing);
            CHECK(d.key(PK_ENTER) == 5);  // still open, the same choice under the keys
        }
        {
            PopupMenu m = PopupMenu::presetPanel(presetMenu({}, "Lead to vi, minor turn"), Rect{0, 0, kW, 4000});
            const int sel = m.pv.sel, group = m.pv.group;
            exercise(m);
            CHECK(m.pv.sel == sel && m.pv.group == group && m.pv.first == m.p.listFirst && !m.byKeys);
        }
        {  // A drag that takes PRESET's lit row out of view, let go, then a second drag back: the keys' cursor is on it again.
            PopupMenu m = PopupMenu::presetPanel(presetMenu({}, "Lead to vi, minor turn"), Rect{0, 0, kW, 4000});
            const int cur = m.p.cursor, f0 = m.p.listFirst, end = m.p.listTotal - m.p.listShown;
            const Rect presetTrack = m.p.track, th0 = listThumb(m.p);
            const int x = presetTrack.x + presetTrack.w / 2, to = f0 > end / 2 ? 0 : end, away = to == 0 ? presetTrack.y - 300 : presetTrack.y + presetTrack.h + 300;
            CHECK(cur >= 0 && m.barPress(x, th0.y + 1));
            m.barMove(x, away);
            m.barRelease(x, away);
            CHECK(m.p.listFirst == to && m.p.cursor == -1);
            const Rect th1 = listThumb(m.p);
            CHECK(m.barPress(x, th1.y + 1));
            m.barMove(x, th0.y + 1);
            m.barRelease(x, th0.y + 1);
            CHECK(m.p.listFirst == f0 && m.p.cursor == cur && m.pv.sel == m.menu.currentRow);
        }
        {
            int shown = 0;
            const Rect wa{0, 0, 1024, 500};
            for (int s = 0; s < leiahelp::H_COUNT; ++s) {
                PopupMenu m = PopupMenu::helpWindow(s, wa);
                if (m.p.listTotal <= m.p.listShown) continue;
                ++shown;
                const int cur = m.p.cursor;
                exercise(m);
                CHECK(m.helpSection == s && m.helpFirst == m.p.listFirst && m.p.cursor == cur && !m.byKeys);
            }
            CHECK(shown > 0);
        }
    }
}

// M79: in every list you pick from, the mouse draws a thin outline round the row under it and nothing else:
// the row's inside and text and every other row (the lit one's band too) stay as they were; the band marks
// only the row the keys are on. M76: when the mouse leaves, nothing stays lit and the choice is unchanged;
// the same in the sketch cell's menu (a plain panel, PopupMenu::flat).
static void testHoverOutlineOnly() {
    std::vector<std::string> items;
    for (int i = 0; i < 40; ++i) items.push_back("ROW " + std::to_string(i));
    const auto inRect = [](Rect r, int x, int y) { return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h; };
    const auto ring = [&](Rect r, int x, int y) { return inRect(r, x, y) && !inRect(inset(r, 1), x, y); };
    // a and b differ only on the row's outline (its edge, or one pixel in inside a band).
    const auto onlyOutline = [&](const Canvas& a, const Canvas& b, Rect r) {
        for (int y = 0; y < a.h; ++y)
            for (int x = 0; x < a.w; ++x)
                if (a.at(x, y) != b.at(x, y) && !ring(r, x, y) && !ring(inset(r, 1), x, y)) return false;
        return true;
    };
    const auto same = [](const Canvas& a, const Canvas& b) { return a.px == b.px; };
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        const Rect anchor{colX(2), 100, colsW(2), kCtlH}, area{0, 0, kW, anchor.y + kCtlH + 10 * kPitch};
        PopupMenu d = PopupMenu::dropDown(items, 5, anchor, area);
        const Rect b = d.p.bounds();
        const auto draw = [&] {
            Canvas c(b.w, b.h, R_BG);
            drawPopup(c, d.p, -b.x, -b.y);
            return c;
        };
        const auto cellOf = [&](int cmd) {
            for (size_t i = 0; i < d.p.info.size(); ++i)
                if (d.p.info[i].cmd == cmd) return static_cast<int>(i);
            return -1;
        };
        const auto local = [&](int i) {
            Rect r = d.p.cells[static_cast<size_t>(i)].r;
            r.x -= b.x, r.y -= b.y;
            return r;
        };
        // Opened by the mouse: no band; the hovered row gets its outline, nothing else changes.
        bool band = false;
        for (const PopInfo& in : d.p.info) band = band || in.open;
        CHECK(!band);
        const Canvas c0 = draw();
        const int j = cellOf(7), cur = d.p.cursor;
        CHECK(j >= 0 && cellOf(5) >= 0);
        const Rect rj = d.p.cells[static_cast<size_t>(j)].r;
        d.hover(rj.x + rj.w / 2, rj.y + kCtlH / 2);
        const Canvas c1 = draw();
        CHECK(d.p.hot == j && d.lit == 5 && d.p.cursor == cur && !same(c0, c1) && onlyOutline(c0, c1, local(j)));
        CHECK(c1.at(local(j).x, local(j).y) == R_DISP_MID);
        // M76: the mouse leaves; the list is drawn as it was opened, the choice unchanged.
        d.leave();
        CHECK(d.p.hot == -1 && d.lit == 5 && d.p.cursor == cur && same(c0, draw()));
        // By the keys: the band on the keys' row only; hovering another row, or the band's row, changes only
        // that row's outline.
        CHECK(d.key(PK_DOWN) == kPopNone && d.lit == 6);
        int bands = 0;
        for (const PopInfo& in : d.p.info) bands += in.open ? 1 : 0;
        const int kr = cellOf(6);
        CHECK(bands == 1 && kr >= 0 && d.p.info[static_cast<size_t>(kr)].open);
        const Canvas k0 = draw();
        for (const int cmd : {8, 6}) {
            const int h = cellOf(cmd);
            const Rect rh = d.p.cells[static_cast<size_t>(h)].r;
            d.hover(rh.x + rh.w / 2, rh.y + kCtlH / 2);
            const Canvas k1 = draw();
            CHECK(d.p.hot == h && d.lit == 6 && onlyOutline(k0, k1, local(h)) && !same(k0, k1));
            d.leave();
            CHECK(same(k0, draw()));
        }
        // The sketch cell's menu: the pointer lights a button while over it; once it leaves, nothing stays lit
        // and the keys' place is where it was.
        PopupMenu s = PopupMenu::flat(savedCellPopup(SavedCellState{1, 3, "Am7", true, false}));
        const Rect sb = s.p.bounds();
        const auto drawS = [&] {
            Canvas c(sb.w, sb.h, R_BG);
            drawPopup(c, s.p, -sb.x, -sb.y);
            return c;
        };
        const Canvas s0 = drawS();
        const int scur = s.p.cursor;
        const Rect sr = s.p.cells[SC_REPLACE].r;
        s.hover(sr.x + sr.w / 2, sr.y + kCtlH / 2);
        CHECK(s.p.hot == SC_REPLACE && !same(s0, drawS()));
        s.hover(sb.x - 5, sb.y - 5);
        CHECK(s.p.hot == -1 && s.p.cursor == scur && same(s0, drawS()));
        s.hover(sr.x + sr.w / 2, sr.y + kCtlH / 2);
        s.leave();
        CHECK(s.p.hot == -1 && s.p.cursor == scur && same(s0, drawS()));
    }
}

static void testFocus() {
    View v;
    const std::vector<Control> cs = controls(v);
    // Tab visits every enabled, focusable control once, in order, and wraps.
    std::set<int> seen;
    int f = C_MENU, steps = 0;
    do {
        seen.insert(f);
        f = tabNext(cs, f, false);
    } while (f != C_MENU && ++steps < C_COUNT);
    CHECK(f == C_MENU);
    CHECK(seen.count(C_LOGO) == 0 && seen.count(C_MENU) == 1);
    CHECK(seen.count(C_FAMILY) == 1);  // greyed in SMART but still takes the focus (item 2)
    CHECK(seen.count(C_LIST) == 1 && seen.count(C_PRESET) == 1 && seen.count(C_TILE0 + 11) == 1);
    for (int id = 0; id < C_COUNT; ++id)
        if (offCanvas(id)) CHECK(seen.count(id) == 0);  // in the PRESET drop-down or MENU > MIDI only
    // PRESET is the first stop and MENU the second; the sketch is always shown (Q230), so the last stop is in
    // its cells, below UNDO SKETCH, and Tab from it wraps to PRESET.
    {
        // Keep-chords: PANIC sits in the title bar left of PRESET, so it is the last stop and Tab from it wraps.
        CHECK(tabNext(cs, C_MENU, true) == C_PRESET && tabNext(cs, C_PRESET, true) == C_PANIC &&
              tabNext(cs, C_PANIC, false) == C_PRESET && tabNext(cs, C_MEM0 + 7, false) == C_PANIC);
    }
    CHECK(tabNext(cs, tabNext(cs, C_SCALE, false), true) == C_SCALE);
    // Exception 13: Tab runs row by row, left to right, in the new rows: MENU first, then the ports.
    CHECK(tabNext(cs, C_MENU, false) == C_INPUT && tabNext(cs, C_OUTPUT, false) == C_NEVER_SEND &&
          tabNext(cs, C_NEVER_SEND, false) == C_KEY);
    // Candidate E: explicit forward/back sequence independent of numeric IDs.
    const int eOrder[]={C_FREE,C_SKETCH_MODE,C_LAYOUT,C_FAMILY,C_SNAP,C_COLOUR,C_RANGE,C_TARGET,
        C_VOICING,C_BASS,C_LATCH,C_HUMANIZE,C_STRUM,C_STRUM_RATE,C_SYNC,C_STRUM_DIR,C_STRUM_LENGTH,C_TILE0};
    for(size_t i=1;i<std::size(eOrder);++i){
        CHECK(tabNext(cs,eOrder[i-1],false)==eOrder[i]);
        CHECK(tabNext(cs,eOrder[i],true)==eOrder[i-1]);
    }
    // With nothing played, PIN LAST, UNDO PIN, UNPIN ALL and LAST PLAYED are greyed but still take the focus.
    CHECK(tabNext(cs, C_LIST, false) == C_KEEP && tabNext(cs, C_CLEAR_PINS, false) == C_CLEAR_SKETCH &&
          tabNext(cs, C_CLEAR_SKETCH, false) == C_TRAIL0);
    CHECK(tabNext(cs, C_TRAIL0 + 4, false) == C_MEM_PREV);  // the sketch header is text: Tab passes it (Q230)
    // Arrows go to the neighbour on screen.
    CHECK(arrowNext(cs, C_OFF, 1, 0) == C_SMART);
    CHECK(arrowNext(cs, C_SMART, -1, 0) == C_OFF);
    CHECK(arrowNext(cs, C_FREE, 1, 0) == C_SKETCH_MODE && arrowNext(cs, C_SKETCH_MODE, -1, 0) == C_FREE);
    CHECK(arrowNext(cs, C_SCALE, 1, 0) == C_OFF);
    CHECK(arrowNext(cs,C_KEY,0,1)==C_LAYOUT);
    CHECK(arrowNext(cs,C_LAYOUT,0,1)==C_COLOUR);
    CHECK(arrowNext(cs,C_COLOUR,0,1)==C_VOICING);
    CHECK(arrowNext(cs,C_VOICING,0,1)==C_STRUM_RATE);
    CHECK(arrowNext(cs,C_STRUM_RATE,0,-1)==C_VOICING);
    CHECK(arrowNext(cs,C_SYNC,0,-1)==C_VOICING);
    CHECK(arrowNext(cs,C_STRUM_LENGTH,0,-1)==C_HUMANIZE);
    CHECK(arrowNext(cs,C_FAMILY,0,-1)==C_FREE || arrowNext(cs,C_FAMILY,0,-1)==C_SMART || arrowNext(cs,C_FAMILY,0,-1)==C_OFF);
    const int strumOrder[]={C_STRUM,C_STRUM_RATE,C_SYNC,C_STRUM_DIR,C_STRUM_LENGTH};
    for(size_t i=1;i<std::size(strumOrder);++i){
        CHECK(arrowNext(cs,strumOrder[i-1],1,0)==strumOrder[i]);
        CHECK(arrowNext(cs,strumOrder[i],-1,0)==strumOrder[i-1]);
    }
    {
        const int dn=arrowNext(cs,C_STRUM_RATE,0,1);
        CHECK(dn==C_TILE0+2 || dn==C_TILE0+3);
    }
    // Every upper row's vertical transition reaches the adjacent active row.
    for(int id:{C_LAYOUT,C_FAMILY,C_SNAP}) CHECK(cs[arrowNext(cs,id,0,1)].r.y==kRowMode);
    for(int id:{C_COLOUR,C_RANGE,C_TARGET}) CHECK(cs[arrowNext(cs,id,0,1)].r.y==kRowFree);
    for(int id:{C_VOICING,C_BASS,C_LATCH,C_HUMANIZE}) CHECK(cs[arrowNext(cs,id,0,1)].r.y==kRowStrum);
    CHECK(arrowNext(cs, C_TARGET, -1, 0) == C_RANGE);
    CHECK(arrowNext(cs, C_TILE0 + 4, 1, 0) == C_TILE0 + 5);
    CHECK(arrowNext(cs, C_TILE0, 0, 1) == C_LIST);
    CHECK(cs[arrowNext(cs, C_LIST, 0, 1)].r.y == kRowActions);  // keep-chords: the actions row is under the list
    // Nothing further right on the STRUM row: the last tile, below and within 45 degrees, is next.
    CHECK(arrowNext(cs, C_STRUM_LENGTH, 1, 0) == C_TILE0 + 11 && arrowNext(cs, C_TILE0 + 11, 1, 0) == C_TILE0 + 11);
    // Keep-chords: RESET NOTE is on the list title row, so Down from it lands in the list.
    { const int dn = arrowNext(cs, C_RESET_NOTE, 0, 1); if (dn != C_LIST) printf("down from RESET NOTE: %d\n", dn); CHECK(dn == C_LIST); }
    {
        // With chords played and a key pinned, the actions row and the Trail join in.
        View pv;
        pv.canKeep = pv.canUndo = pv.anyPinned = true;
        for (bool& b : pv.trailSet) b = true;
        const std::vector<Control> pc = controls(pv);
        CHECK(tabNext(pc, C_LIST, false) == C_KEEP && tabNext(pc, C_CLEAR_SKETCH, false) == C_TRAIL0);
        CHECK(tabNext(pc, C_TRAIL0 + 4, false) == C_MEM_PREV);
        CHECK(arrowNext(pc, C_PANIC, 1, 0) == C_PRESET && arrowNext(pc, C_RESET_NOTE, 0, 1) != C_SKETCH);
        // Down from the first LAST PLAYED chord passes the sketch header to the sketch cell nearest under it.
        { const int dn = arrowNext(pc, C_TRAIL0, 0, 1); if (dn != C_MEM0 + 2 && dn != C_MEM0 + 3) printf("down from TRAIL0: %d\n", dn); CHECK(dn == C_MEM0 + 2 || dn == C_MEM0 + 3); }
        CHECK(arrowNext(pc, C_TRAIL0 + 3, 0, -1) == C_CLEAR_PINS);
        CHECK(arrowNext(pc, C_TRAIL0 + 1, 1, 0) == C_TRAIL0 + 2);
        CHECK(pc[C_CLEAR_PINS].label == "UNASSIGN ALL 0" && !pc[C_CLEAR_PINS].on);
        pv.clearPinsArmed = true;
        CHECK(controls(pv)[C_CLEAR_PINS].label == "CONFIRM: 0 KEYS" && controls(pv)[C_CLEAR_PINS].on);
        pv.learnTarget = 1;
        CHECK(controls(pv)[C_LEARN_FOR].kind == Kind::Picker && controls(pv)[C_LEARN_FOR].label == "PEDAL OR KNOB FOR" &&
              controls(pv)[C_LEARN_FOR].value == "ASSIGN TO KEY");
        CHECK(choicesFor(C_LEARN_FOR, nullptr).size() == kLearnTargets && choicesFor(C_LEARN_FOR, nullptr)[7] == "PAGE >" && choicesFor(C_LEARN_FOR, nullptr)[8] == "CHORDS ON/OFF");
    }
    {
        View fv;
        fv.mode = 2;
        const std::vector<Control> fc = controls(fv);
        // FREE skips the disabled SMART row on vertical arrows; Tab still visits it.
        CHECK(arrowNext(fc,C_FAMILY,1,0)==C_SNAP && arrowNext(fc,C_SNAP,-1,0)==C_FAMILY);
        for(int id:{C_LAYOUT,C_FAMILY,C_SNAP}) CHECK(fc[arrowNext(fc,id,0,1)].r.y==kRowFree);
        for(int id:{C_VOICING,C_BASS,C_LATCH,C_HUMANIZE}) CHECK(fc[arrowNext(fc,id,0,-1)].r.y==kRowPlay);
        CHECK(tabNext(fc,C_SNAP,false)==C_COLOUR);
        View ov;ov.mode=0;
        CHECK(arrowNext(controls(ov),C_LAYOUT,0,1)==C_COLOUR);
    }
    // List cursor skips headers.
    ChordRouter r = appRouter();
    std::string title;
    const std::vector<Row> rows = computeRows(r, 0, title);
    CHECK(rows.size() > 3 && rows[0].header);
    const int first = listMove(rows, -1, 1);
    CHECK(first == 1);
    int cur = first;
    for (int i = 0; i < 200; ++i) {
        cur = listMove(rows, cur, 1);
        CHECK(cur >= 0 && !rows[static_cast<size_t>(cur)].header);
    }
    CHECK(cur == static_cast<int>(rows.size()) - 1 || rows.back().header);
    CHECK(listMove(rows, first, -1) == first);
    {  // Q208: a major chord on the raised 4th always sits under "Chromatic chords", in every scale and range
        unsigned found = 0;
        for (unsigned sc = 0; sc < static_cast<unsigned>(ScaleMode::Count); ++sc)
            for (unsigned rg = 0; rg < static_cast<unsigned>(ChordRange::Count); ++rg) {
                ChordRouter q = appRouter();
                (void)q.map.setScale(static_cast<ScaleMode>(sc));
                (void)q.map.setRange(static_cast<ChordRange>(rg));
                for (uint8_t pc = 0; pc < 12; ++pc) {
                    std::string head, tt;
                    for (const Row& row : computeRows(q, pc, tt)) {
                        if (row.header) head = row.name;
                        else if (row.purpose == "#IV (raised fourth)" && head.rfind("Lead to", 0) != 0) {
                            if (head != "Outside chords") printf("RAISED FOURTH: scale=%u range=%u pc=%u group=%s chord=%s\n",sc,rg,pc,head.c_str(),row.name.c_str());
                            CHECK(head == "Outside chords");
                            ++found;
                        }
                    }
                }
            }
        CHECK(found > 0);
    }
    CHECK(listTopFor(0, 20, 40) == 20 - kListRows + 1);
    CHECK(listTopFor(10, 3, 40) == 3);
    CHECK(listTopFor(30, -1, 40) == 40 - kListRows);
    CHECK(listTopFor(5, -1, 4) == 0);
    // Clicking a list row finds it, in both layouts.
    for (int d = 0; d < 2; ++d) {
        View lv;
        lv.labelsInside = d == 1;
        lv.rows = rows;
        const Layout& lay = layout(lv.labelsInside);
        CHECK(listRowAt(lv, 100, lay.listRow0 + 1) == 0 && listRowAt(lv, 100, lay.listRow0 + kListRowH * 2 + 3) == 2);
        CHECK(listRowAt(lv, lay.list.x + lay.list.w - 5, lay.listRow0 + 1) == -1);  // scroll bar
    }
}

static void testKnobLearn() {
    // Default: waits for K5. K1-K4, mod wheel and sustain are never taken as K5.
    ChordRouter r = appRouter();
    KnobLearn k;
    CHECK(r.controls.knobs[0] < 0);
    CHECK(knobWanted(r, k));
    CHECK(knobText(r, k) == "K5: turn it once to learn" && knobShortText(r, k) == "TURN K5");
    CHECK(!knobLearnCc(r, k, 0, 7));
    CHECK(!knobLearnCc(r, k, 0, 8));
    CHECK(!knobLearnCc(r, k, 0, 14));
    CHECK(!knobLearnCc(r, k, 0, 15));
    CHECK(!knobLearnCc(r, k, 0, 1));
    CHECK(!knobLearnCc(r, k, 0, 64));
    CHECK(!knobLearnCc(r, k, 0, 121));
    CHECK(r.controls.knobs[0] < 0);
    CHECK(knobLearnCc(r, k, 0, 16));
    CHECK(r.controls.knobs[0] == 16 && r.controls.knobChannel == 0);
    CHECK(knobText(r, k) == "K5 (CC 16, ch 1)" && knobShortText(r, k) == "K5");
    CHECK(!knobWanted(r, k));
    CHECK(!knobLearnCc(r, k, 0, 17));  // learned once; later moves are ordinary
    // The learned knob now steps chords: a CC 16 does not pass through, CC 14 still does.
    {
        Sink s;
        r.consume(cc(0, 16, 70), 0, s);
        CHECK(s.msgs.empty());
        Sink t;
        r.consume(cc(0, 14, 70), 0, t);
        CHECK(t.msgs.size() == 1 && t.msgs[0] == cc(0, 14, 70));
    }
    // LEARN takes any knob on any channel, even a stock one, and names stock ones.
    knobStartLearn(k);
    CHECK(knobWanted(r, k));
    CHECK(knobText(r, k) == "Learning: move a control" && knobShortText(r, k) == "LEARNING");
    CHECK(learnText(r, k) == "CHORD SELECT: Learning: move a control");
    CHECK(!knobLearnCc(r, k, 2, 123));  // channel mode messages are not knobs
    CHECK(knobLearnCc(r, k, 2, 30));
    CHECK(r.controls.knobs[0] == 30 && r.controls.knobChannel == 2 && k.name.empty());
    CHECK(knobText(r, k) == "CC 30 ch 3" && knobShortText(r, k) == "CC 30 CH 3");
    knobStartLearn(k);
    CHECK(knobLearnCc(r, k, 0, 8));
    CHECK(knobText(r, k) == "K2 (CC 8, ch 1)" && knobShortText(r, k) == "K2");
    CHECK(learnShortText(r, k) == "K2" && r.learnedSeen[0] == -1);
    r.learnedSeen[0] = 100;  // the control has arrived: the readout shows its last value
    CHECK(learnShortText(r, k) == "K2 =100" && learnText(r, k) == "CHORD SELECT: K2 (CC 8, ch 1), last value 100");
    r.bypass = true;  // OFF passes every control through, the learned one too, and says so
    CHECK(learnShortText(r, k) == "OFF: PASSES" &&
          learnText(r, k) == "CHORD SELECT: K2 (CC 8, ch 1). Chords are OFF, so this control goes straight to the output");
    r.bypass = false;
    // CLEAR: no chord knob, every knob passes through, nothing waits.
    knobClear(r, k);
    CHECK(r.controls.knobs[0] < 0 && !knobWanted(r, k));
    CHECK(knobText(r, k) == "None" && knobShortText(r, k) == "NONE");
    // Exception 10: every short text fits the MIDI readout.
    for (const char* t : {"TURN K5", "LEARNING", "CC 127 CH 16 =127", "NONE", "OFF: PASSES", "K5 =127"})
        CHECK(textW(t) <= colsW(4) - 8);  // the readout in MENU > MIDI > MIDI CC
    {
        Sink s;
        r.consume(cc(0, 8, 70), 0, s);
        CHECK(s.msgs.size() == 1);
    }
    CHECK(!knobLearnCc(r, k, 0, 16));
    // PIN LAST and UNDO PIN learn any control, a pedal too; one control does one job.
    k.target = LearnTarget::KeepLast;
    knobStartLearn(k);
    CHECK(learnText(r, k) == "ASSIGN TO KEY: Learning: move a control or press a pad or key" &&
          learnShortText(r, k) == "LEARNING");
    CHECK(!knobLearnCc(r, k, 0, 121));  // channel mode messages are not controls
    CHECK(knobLearnCc(r, k, 0, 8));     // K2, CHORD SELECT until now
    CHECK(r.actions.keep.cc.is(0, 8) && r.controls.knobs[0] < 0 && !k.learning);
    CHECK(learnText(r, k) == "ASSIGN TO KEY: CC 8 ch 1" && learnShortText(r, k) == "CC 8 CH 1");
    {
        Sink s;  // a learned PIN LAST is not passed through
        r.consume(cc(0, 8, 127), 0, s);
        r.consume(cc(0, 8, 0), 0, s);
        CHECK(s.msgs.empty());
    }
    k.target = LearnTarget::UndoPin;
    CHECK(learnText(r, k) == "UNDO: None" && learnShortText(r, k) == "NONE");
    knobStartLearn(k);
    CHECK(knobLearnCc(r, k, 0, 8));
    CHECK(r.actions.undo.cc.is(0, 8) && !r.actions.keep.cc.valid());
    k.target = LearnTarget::ChordSelect;  // CHORD SELECT takes it back
    knobStartLearn(k);
    CHECK(knobLearnCc(r, k, 0, 8));
    CHECK(!r.actions.undo.cc.valid() && r.controls.knobs[0] == 8);
    k.target = LearnTarget::KeepLast;
    knobStartLearn(k);
    CHECK(knobLearnCc(r, k, 3, 64));
    CHECK(r.actions.keep.cc.is(3, 64) && r.controls.knobs[0] == 8);
    // LEARN pressed again cancels and keeps what was learned.
    knobStartLearn(k);
    k.learning = false;
    CHECK(!knobLearnCc(r, k, 3, 20) && r.actions.keep.cc.is(3, 64));
    // CLEAR acts on the chosen one only.
    learnClear(r, k);
    CHECK(!r.actions.keep.cc.valid() && r.controls.knobs[0] == 8 && learnText(r, k) == "ASSIGN TO KEY: None");
    k.target = LearnTarget::ChordSelect;
    learnClear(r, k);
    CHECK(r.controls.knobs[0] < 0 && learnText(r, k) == "CHORD SELECT: None");
    CHECK(std::string(learnTargetName(LearnTarget::UndoPin)) == "UNDO");
    for (int id : {C_KEEP, C_UNDO, C_CLEAR_PINS, C_LEARN_FOR, C_TRAIL0})
        CHECK(std::string(controlHelp(id)).size() > 20);
    // A key or pad (note on) learns a button, never CHORD SELECT; one control, CC or note, does one job.
    knobStartLearn(k);  // CHORD SELECT
    CHECK(!knobLearnNote(r, k, 9, 36) && k.learning);
    k.learning = false;
    k.target = LearnTarget::Store;
    knobStartLearn(k);
    CHECK(learnShortText(r, k) == "LEARNING");
    CHECK(knobLearnNote(r, k, 9, 36) && !k.learning);
    CHECK(r.actions.store.cc.isNote(9, 36) && !r.actions.store.cc.is(9, 36));
    CHECK(learnText(r, k) == "ADD TO SKETCH: Note 36 ch 10" && learnShortText(r, k) == "NOTE 36 CH 10");
    k.target = LearnTarget::Next;
    knobStartLearn(k);
    CHECK(knobLearnNote(r, k, 9, 36));
    CHECK(r.actions.next.cc.isNote(9, 36) && !r.actions.store.cc.valid());
    k.target = LearnTarget::PageRight;
    knobStartLearn(k);
    CHECK(knobLearnCc(r, k, 0, 30));
    CHECK(r.actions.pageRight.cc.is(0, 30) && r.actions.next.cc.isNote(9, 36));
    CHECK(r.actions.find(0, 30, false) == LearnTarget::PageRight && r.actions.find(9, 36, true) == LearnTarget::Next &&
          r.actions.find(9, 36, false) == LearnTarget::ChordSelect);
    k.target = LearnTarget::ChordSelect;  // CHORD SELECT takes the CC back from PAGE >
    knobStartLearn(k);
    CHECK(knobLearnCc(r, k, 0, 30));
    CHECK(!r.actions.pageRight.cc.valid() && r.controls.knobs[0] == 30);
    for (int t = 0; t < kLearnTargets; ++t)
        CHECK(choicesFor(C_LEARN_FOR, nullptr)[static_cast<size_t>(t)] == learnTargetName(static_cast<LearnTarget>(t)));
}

// Every line of the settings text except the ports and OFF.
static std::string withoutPorts(const std::string& text) {
    std::string o;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(start, end - start);
        start = end + 1;
        const std::string key = lineKey(line);
        if (key != "input" && key != "output" && key != "bypass") o += line + "\n";
    }
    return o;
}

// Same knob mapping (channel and knob CCs).
static bool sameControls(const Controls& x, const Controls& y) {
    return x.knobChannel == y.knobChannel &&
           std::equal(std::begin(x.knobs), std::end(x.knobs), std::begin(y.knobs));
}

static void testPresets() {
    // Names: made file-safe, never a Windows device name, at most 32 characters.
    CHECK(sanitizePresetName("Ballad in A") == "Ballad in A");
    CHECK(sanitizePresetName("  My/Song: A?  ") == "MySong A");
    CHECK(sanitizePresetName("a<b>c|d*e\"f\\g") == "abcdefg");
    CHECK(sanitizePresetName("Take 2...") == "Take 2");
    CHECK(sanitizePresetName("").empty() && sanitizePresetName("   ").empty() && sanitizePresetName("..").empty());
    CHECK(sanitizePresetName("CON").empty() && sanitizePresetName("nul.txt").empty() && sanitizePresetName("com3").empty());
    CHECK(sanitizePresetName("COM0") == "COM0" && sanitizePresetName("Console") == "Console");
    CHECK(sanitizePresetName(std::string(40, 'x')) == std::string(kPresetNameMax, 'x'));
    CHECK(sanitizePresetName("caf\xE9\tbar") == "cafbar");
    CHECK(presetNameOk("Song1") && !presetNameOk(" Song1") && !presetNameOk("a/b") && !presetNameOk(""));
    // Typing into the name field.
    std::string name;
    CHECK(presetNameKey(name, 'A') && presetNameKey(name, ' ') && presetNameKey(name, '1'));
    CHECK(!presetNameKey(name, '/') && !presetNameKey(name, '?') && !presetNameKey(name, 13) && !presetNameKey(name, 0xE9));
    CHECK(name == "A 1");
    CHECK(presetNameKey(name, 8) && name == "A ");
    std::string full(kPresetNameMax, 'z');
    CHECK(!presetNameKey(full, 'q') && full.size() == kPresetNameMax);
    std::string none;
    CHECK(!presetNameKey(none, 8));

    // Round trip: the whole chord setup comes back, a note's chosen chord included; ports and OFF stay.
    ChordRouter a = appRouter();
    KnobLearn ka;
    knobStartLearn(ka);
    knobLearnCc(a, ka, 0, 16);
    ka.name = "K5";
    a.latch = a.strum = a.bassNote = true;
    a.style = VoicingStyle::Rootless;
    a.layout = static_cast<KeyLayout>(1);
    (void)a.map.setColour(static_cast<ChordColour>(1));
    (void)a.map.setTarget(5);
    {
        std::string title;
        bool picked = false;
        for (const Row& row : computeRows(a, 2, title))
            if (!picked && !row.header && !row.current) picked = applyRow(a, 2, row);
        CHECK(picked);
    }
    a.inputPort = "Keys A";
    a.outputPort = "Out A";
    {  // a pin and a learned PIN LAST belong to the settings, not to a preset
        const uint8_t pin[3] = {60, 64, 67};
        a.pins.set(60, pin, 3, "C");
        a.actions.keep.cc.cc = 64;
    }
    const std::string text = presetText(a);
    CHECK(text.rfind("# Leia preset", 0) == 0);
    CHECK(text.find("protectinput=") == std::string::npos);  // the output safety belongs to this computer
    CHECK(text.find("input=") == std::string::npos && text.find("output=") == std::string::npos &&
          text.find("bypass=") == std::string::npos && text.find("theme=") == std::string::npos);
    // The chord knob and the pads are not part of a preset.
    for (const char* k : {"knobname=", "knobwait=", "knobs=", "knobchannel=", "pads=", "padchannel=", "padcontrols=",
                          "pin=", "pinname=", "keepcc=", "undocc="})
        CHECK(text.find(k) == std::string::npos);
    CHECK(text.find("middlec=") == std::string::npos);  // the middle-C name belongs to the window

    ChordRouter b = appRouter();
    b.middleC = 3;
    Sink sink;
    b.inputPort = "Keys B";
    b.outputPort = "Out B";
    b.setBypass(true, sink);
    {  // b has a chosen chord of its own on another note: loading clears it
        std::string title;
        for (const Row& row : computeRows(b, 7, title))
            if (!row.header && !row.current && applyRow(b, 7, row)) break;
    }
    // b's chord knob is learned to another CC than a's: loading a's preset leaves it as it is.
    KnobLearn kb;
    knobStartLearn(kb);
    knobLearnCc(b, kb, 2, 30);
    const std::string knobBefore = knobText(b, kb);
    const Controls controlsBefore = b.controls;
    CHECK(applyPresetText(text + "input=Elsewhere\noutput=Elsewhere\nbypass=off\ntheme=light\nmiddlec=5\n", b) == 0);
    CHECK(b.inputPort == "Keys B" && b.outputPort == "Out B" && b.bypass && b.middleC == 3u);
    b.middleC = a.middleC;
    CHECK(knobText(b, kb) == knobBefore && knobBefore != knobText(a, ka));
    CHECK(sameControls(b.controls, controlsBefore));
    CHECK(!b.pins.pinned(60) && !b.actions.keep.cc.valid());  // a's pin and PIN LAST did not come along
    b.controls = a.controls;  // with the same knob, pins and PIN LAST, the rest of the setup matches a's
    b.pins = a.pins;
    b.actions = a.actions;
    CHECK(withoutPorts(saveIni(b)) == withoutPorts(saveIni(a)));
    CHECK(b.map.settings().target == 5);
    // An old preset that still has knob and pad lines loads cleanly; those lines change nothing.
    {
        ChordRouter o = appRouter();
        const Controls before = o.controls;
        const std::string old = text + "knobname=K9\nknobwait=0\nknobs=40,41,42,43\nknobchannel=5\n"
                                       "pads=1,2,3,4,5,6,7,8\npadchannel=9\npadcontrols=on\n";
        CHECK(applyPresetText(old, o) == 0);
        CHECK(sameControls(o.controls, before));
    }
    // Lines a hand-edited preset gets wrong are skipped and counted.
    ChordRouter c = appRouter();
    CHECK(applyPresetText(text + "nonsense=1\nlatch=maybe\n", c) == 2);
    CHECK(c.latch);

    // STRUM: DIRECTION and LENGTH travel in presets, RATE does not; a preset from before them plays UP, RING.
    {
        ChordRouter s = appRouter();
        s.strum = true;
        s.strumMs = 300;
        s.strumDir = StrumDirection::Down;
        s.strumLength = StrumLength::OneStep;
        const std::string saved = presetText(s);
        CHECK(saved.find("strumms=") == std::string::npos);
        CHECK(saved.find("strumdirection=down\n") != std::string::npos && saved.find("strumlength=onestep\n") != std::string::npos);
        ChordRouter t = appRouter();
        t.strumMs = 50;
        CHECK(applyPresetText(saved + "strumms=2000\n", t) == 0);  // a hand-written RATE line is ignored
        CHECK(t.strum && t.strumMs == 50 && t.strumDir == StrumDirection::Down && t.strumLength == StrumLength::OneStep);
        std::string old;  // the same preset without its two STRUM release 1 lines
        size_t at = 0;
        while (at < saved.size()) {
            size_t end = saved.find('\n', at);
            if (end == std::string::npos) end = saved.size();
            const std::string line = saved.substr(at, end - at);
            if (line.rfind("strumdirection=", 0) != 0 && line.rfind("strumlength=", 0) != 0) old += line + "\n";
            at = end + 1;
        }
        CHECK(applyPresetText(old, t) == 0);
        CHECK(t.strum && t.strumMs == 50 && t.strumDir == StrumDirection::Up && t.strumLength == StrumLength::Ring);
    }

    // The settings file remembers the last preset; it is a window line, so loadIni never sees it.
    GuiPrefs p;
    KnobLearn kp;
    const std::string rest = splitGuiIni(saveIni(appRouter()) + guiIni(false, 1, KnobLearn{}, "Ballad in A"), p, kp);
    CHECK(p.preset == "Ballad in A" && rest.find("preset=") == std::string::npos);
    ChordRouter d = appRouter();
    CHECK(loadIni(rest, d) == 0);

    // Files, in a folder of the test's own.
    std::error_code ec;
    const std::filesystem::path top = std::filesystem::temp_directory_path(ec) / ("leia-gui-test-presets-" + std::to_string(test_getpid()));
    std::filesystem::remove_all(top, ec);
    const std::string dir = (top / "presets").string();
    CHECK(listPresets(dir).empty() && !presetExists(dir, "beta"));
    CHECK(savePreset(dir, "beta", text) && savePreset(dir, "Alpha", text) && savePreset(dir, "gamma", "# hand\n"));
    CHECK(!savePreset(dir, "CON", text) && !savePreset(dir, " beta", text) && !savePreset(dir, "a/b", text));
    CHECK(::writeFile((top / "presets" / "notes.txt").string(), "not a preset"));
    CHECK(listPresets(dir) == (std::vector<std::string>{"Alpha", "beta", "gamma"}));
    std::string back;
    CHECK(loadPresetFile(dir, "beta", back) && back == text);
    CHECK(!loadPresetFile(dir, "delta", back));
    CHECK(deletePreset(dir, "gamma") && !presetExists(dir, "gamma") && !deletePreset(dir, "gamma"));
    CHECK(listPresets(dir) == (std::vector<std::string>{"Alpha", "beta"}));
    std::filesystem::remove_all(top, ec);

    // The preset row: labels and what may be pressed.
    View v;
    std::vector<Control> cs = controls(v);
    CHECK(cs[C_PRESET].value == "NONE" && !cs[C_SAVE].enabled && !cs[C_DELETE].enabled && cs[C_SAVE].label == "SAVE PRESET");
    CHECK(cs[C_PRESET_NAME].kind == Kind::Edit && !canFocus(cs[C_PRESET_NAME]) && offCanvas(C_PRESET_NAME));  // typed in the PRESET drop-down
    v.preset = v.presetName = "Ballad in A";
    v.presetNameOk = true;
    cs = controls(v);
    CHECK(cs[C_PRESET].value == "Ballad in A" && cs[C_SAVE].enabled && cs[C_SAVE].label == "SAVE PRESET" && !cs[C_DELETE].enabled);
    v.presetExists = true;
    cs = controls(v);
    CHECK(cs[C_SAVE].label == "REPLACE PRESET" && cs[C_DELETE].enabled && cs[C_DELETE].label == "DELETE PRESET" && !cs[C_DELETE].on);
    v.deleteArmed = true;
    cs = controls(v);
    CHECK(cs[C_DELETE].label == "CONFIRM DELETE" && cs[C_DELETE].on);
    // Layout B: the name, SAVE PRESET and DELETE PRESET live in the PRESET drop-down and the pedal-or-knob
    // row in MENU > MIDI, so none of them is on the canvas or a Tab stop there.
    for (int id : {C_PRESET_NAME, C_SAVE, C_DELETE, C_LEARN_FOR, C_LEARN, C_CLEAR}) {
        CHECK(offCanvas(id) && !cs[id].visible);
        for (int from = 0; from < C_COUNT; ++from) CHECK(tabNext(cs, from, false) != id && tabNext(cs, from, true) != id);
    }
    // Title bar: the logo in cells 0-1, PRESET: <NAME> in cells 3-4, MENU in cell 5; CLEAR PINS, STRUM,
    // LATCH and FREE sit under MENU: one right-hand column (Q206 A: SNAP TO KEY is in cell 2 of the FREE row).
    CHECK(cs[C_PRESET].r.x == colX(6) && cs[C_PRESET].r.w == colsW(4) && cs[C_MENU].r.x == colX(10));
    CHECK(cs[C_PRESET].r.y == cs[C_MENU].r.y && cs[C_PRESET].r.h == cs[C_MENU].r.h);
    for (int id : {C_CLEAR_SKETCH, C_STRUM_LENGTH, C_HUMANIZE, C_SNAP})
        CHECK(cs[id].r.x == cs[C_MENU].r.x && cs[id].r.w == cs[C_MENU].r.w);
    CHECK(cs[C_SKETCH_MODE].r.x+cs[C_SKETCH_MODE].r.w == cs[C_MENU].r.x+cs[C_MENU].r.w);
    // Bug 10: Scroll Lock is never a panic key; an older settings line naming it is dropped and said so.
    {
        GuiPrefs gp;
        KnobLearn gk;
        splitGuiIni("keyspanic2=scrolllock\n", gp, gk);
        CHECK(gp.keys.droppedScrollLock && gp.keys.panic2 == mpk225::vk::kEscape);
        uint8_t code = 0;
        CHECK(!mpk225::panicKeyFromName("scrolllock", code) && mpk225::panicKeyFromName("escape", code) &&
              code == mpk225::vk::kEscape);
    }
    // Bug 11 / item 6: every help line fits the HINT line (107 characters at most).
    for (int id = 0; id < C_COUNT; ++id) CHECK(std::string(controlHelp(id)).size() <= 107);
    // MENU (the pop-up itself is tested in testPopups): the button and its help line.
    {
        View mv;
        CHECK(controls(mv)[C_MENU].label == "MENU" && std::string(controlHelp(C_MENU)).find("APP") != std::string::npos);
        CHECK(std::string(controlHelp(C_MENU)).find("HIDE") == std::string::npos);
    }
    // The two options in the settings file: on by default / off by default, read back, and with Remember
    // settings off only the option lines change.
    {
        GuiPrefs gp;
        KnobLearn gk;
        splitGuiIni("theme=light\n", gp, gk);
        CHECK(gp.remember && !gp.trayOnClose);
        const std::string left = splitGuiIni("mode=smart\n" + optionsIni(false, true), gp, gk);
        CHECK(!gp.remember && gp.trayOnClose && left == "mode=smart\n");
        const std::string kept = "# Leia settings\nmode=smart\ntheme=dark\n" + optionsIni(true, false);
        const std::string now = replaceOptionsIni(kept, false, true);
        CHECK(now == "# Leia settings\nmode=smart\ntheme=dark\n" + optionsIni(false, true));
        CHECK(replaceOptionsIni(now, false, true) == now);
        CHECK(replaceOptionsIni("", true, false) == optionsIni(true, false));
    }
    // Help text for each new control, in plain words.
    for (int id : {C_PRESET, C_PRESET_NAME, C_SAVE, C_DELETE}) CHECK(std::string(controlHelp(id)).size() > 20);
}

static void testIni() {
    // Window keys come out of the text before loadIni sees it, and go back in after saveIni.
    ChordRouter r = appRouter();
    KnobLearn k;
    knobStartLearn(k);
    knobLearnCc(r, k, 0, 16);
    k.name = "K5";
    const std::string text = saveIni(r) + guiIni(true, kZoomCount - 1, k);
    CHECK(text.find("theme=light") != std::string::npos &&
          text.find(std::string("\nzoom=") + kZoomWords[kZoomCount - 1] + "\n") != std::string::npos);
    GuiPrefs p;
    KnobLearn k2;
    const std::string rest = splitGuiIni(text, p, k2);
    CHECK(rest.find("theme=") == std::string::npos && rest.find("knobwait") == std::string::npos);
    CHECK(p.light && p.themeSet && p.zoom == kZoomCount - 1 && p.knobWaitSet);
    CHECK(k2.name == "K5" && !k2.awaitK5);
    ChordRouter r2 = appRouter();
    CHECK(loadIni(rest, r2) == 0);
    finishKnobLoad(r2, k2, p);
    CHECK(r2.controls.knobs[0] == 16 && r2.controls.knobChannel == 0);
    CHECK(knobText(r2, k2) == "K5 (CC 16, ch 1)");
    // Old settings file without the window keys: dark, the biggest size (the app steps down to one that
    // fits), waits for K5 when no knob is set.
    GuiPrefs p3;
    KnobLearn k3;
    k3.awaitK5 = false;
    ChordRouter r3 = appRouter();
    const std::string old = saveIni(r3);
    const std::string rest3 = splitGuiIni(old, p3, k3);
    CHECK(rest3 == old || rest3 + "\n" == old || rest3 == old + "\n");
    CHECK(loadIni(rest3, r3) == 0);
    finishKnobLoad(r3, k3, p3);
    CHECK(!p3.themeSet && p3.zoom == kZoomDefault && kZoomDefault == kZoomCount - 1 && k3.awaitK5);
    // Cleared knob is remembered as cleared (no K5 wait after a restart).
    KnobLearn k4;
    ChordRouter r4 = appRouter();
    knobClear(r4, k4);
    GuiPrefs p5;
    KnobLearn k5;
    ChordRouter r5 = appRouter();
    CHECK(loadIni(splitGuiIni(saveIni(r4) + guiIni(false, 0, k4), p5, k5), r5) == 0);
    finishKnobLoad(r5, k5, p5);
    CHECK(!knobWanted(r5, k5) && knobText(r5, k5) == "None" && p5.zoom == 0 && !p5.light);
    // Bad values are ignored.
    GuiPrefs p6;
    KnobLearn k6;
    splitGuiIni("zoom=97\ntheme=purple\n", p6, k6);
    CHECK(p6.zoom == kZoomDefault && !p6.themeSet);
    CHECK(!p6.zoomSet);  // no zoom= line: never picked, so the app shows the biggest size that fits
    {   // size fixes: zoom= is written only for a size picked (-1: never picked) and read back as picked
        GuiPrefs pz;
        KnobLearn kz;
        CHECK(guiIni(false, -1, kz).find("\nzoom=") == std::string::npos);  // the header comment names zoom=
        splitGuiIni(guiIni(false, kZoomCount - 1, kz), pz, kz);
        CHECK(pz.zoomSet && pz.zoom == kZoomCount - 1);
    }
    // Q230 A: SKETCH is always shown. No drawer= line is written; an old one (open, closed or anything) is
    // read and dropped, never passed on to the router's settings. A preset never carries it.
    {
        KnobLearn kd;
        CHECK(guiIni(false, 0, kd).find("drawer") == std::string::npos);
    }
    for (const char* w : {"closed", "open", "OPEN", "1", ""}) {
        GuiPrefs pd;
        KnobLearn kd;
        CHECK(splitGuiIni(std::string("drawer=") + w + "\nzoom=1.5\n", pd, kd).find("drawer") == std::string::npos);
        CHECK(pd.zoomSet && pd.zoom > 0 && pd.zoom == zoomFromWord("1.5", -1));  // the lines after it still load
    }
    CHECK(presetSkipsKey("drawer"));
    // export=tempo,beats,channel: round trip; an old file without it, or a broken line, keeps the defaults.
    {
        ExportPrefs e;
        e.bpm = 96;
        e.beats = 8;
        e.channel = 9;
        GuiPrefs pe;
        KnobLearn ke;
        const std::string t = exportIni(e);
        CHECK(t.find("\nexport=96,8,10\n") != std::string::npos && splitGuiIni(t, pe, ke).empty() && pe.exportPrefs == e);
        GuiPrefs po;
        splitGuiIni(guiIni(false, 0, ke) + optionsIni(true, false), po, ke);
        CHECK(po.exportPrefs == ExportPrefs{});
        for (const char* bad : {"", "120", "120,4", "19,4,1", "301,4,1", "120,5,1", "120,4,0", "120,4,17", "a,4,1",
                                "120,4,1,9", "120,,1"}) {
            GuiPrefs pb;
            pb.exportPrefs = e;
            splitGuiIni(std::string("export=") + bad + "\n", pb, ke);
            CHECK(pb.exportPrefs == e);
        }
        for (const char* key : {"export", "storecc", "nextcc", "prevcc", "pageleftcc", "pagerightcc"})
            CHECK(presetSkipsKey(key));
    }
    for (const char* bad : {"", "x", "1.", ".5", "1.55", "0.5", "-1", "1,5", "2X"}) {
        GuiPrefs pb;
        KnobLearn kb;
        pb.zoom = 1;
        splitGuiIni(std::string("zoom=") + bad + "\n", pb, kb);
        CHECK(pb.zoom == 1);
    }
    // Every ZOOM size is written and read back as itself.
    for (int z = 0; z < kZoomCount; ++z) {
        GuiPrefs pz;
        KnobLearn kz;
        splitGuiIni(guiIni(false, z, kz), pz, kz);
        CHECK(pz.zoom == z);
        CHECK(std::string(kZoomNames[z]) == std::string(kZoomWords[z]) + "X");
        CHECK(z == 0 || kZoomScale10[z] > kZoomScale10[z - 1]);
        // A size is either its own drawing shown 1:1 (1X, 1.2X, 1.5X) or the 1X drawing in whole blocks.
        CHECK(kZoomMetrics[z] >= 0 && kZoomMetrics[z] < kMetricsCount && kZoomMult[z] >= 1);
        CHECK(kZoomMetrics[z] == 0 ? kZoomScale10[z] == 10 * kZoomMult[z] : kZoomMult[z] == 1);
        CHECK(zoomW(z) == kMetrics[kZoomMetrics[z]].W * kZoomMult[z] && zoomH(z) == kMetrics[kZoomMetrics[z]].H * kZoomMult[z]);
        CHECK(zoomW(z) % 4 == 0 && zoomPadW(z) % 4 == 0);
        CHECK(z == 0 || (zoomW(z) > zoomW(z - 1) && zoomH(z) > zoomH(z - 1) && zoomPadW(z) > zoomPadW(z - 1) &&
                         zoomPadH(z) > zoomPadH(z - 1)));
    }
    CHECK(std::string(kZoomNames[1]) == kMetrics[1].name && std::string(kZoomNames[2]) == kMetrics[2].name);
    // 1X fits a 1024 x 768 screen (work area 728 high, less the title bar), 1.2X a 1600 x 900 one, 1.5X a
    // 1920 x 1080 one.
    CHECK(zoomW(0) <= 1024 - 16 && zoomH(0) <= 699 && zoomW(1) <= 1600 - 16 && zoomH(1) <= 900 - 40 - 39 && zoomW(2) <= 1920 - 16 && zoomH(2) <= 1080 - 40 - 39);
    // 1.2 and 1.5 are sizes of their own; an old in-between word reads as the nearest size, a tie as the smaller.
    const struct { const char* word; const char* name; } oldWords[] = {
        {"1", "1X"}, {"1.1", "1X"}, {"1.2", "1.2X"}, {"1.3", "1.2X"}, {"1.4", "1.5X"}, {"1.5", "1.5X"}, {"1.7", "1.5X"},
        {"1.8", "2X"}, {"2", "2X"}, {"2.5", "2X"}, {"2.6", "3X"}, {"3", "3X"}, {"4", "4X"}};
    for (const auto& o : oldWords) {
        GuiPrefs pw;
        KnobLearn kw;
        splitGuiIni(std::string("zoom=") + o.word + "\n", pw, kw);
        CHECK(kZoomNames[pw.zoom] == std::string(o.name));
    }
}

// The play pad: its own key grid, controls on that grid, every text inside its box, the held key lit,
// and its settings lines (host-neutral, round-tripping, never in a preset).
static void testPlayPad() {
    const int wantW[kMetricsCount] = {372, 448, 548}, wantH[kMetricsCount] = {298, 347, 454};
    CHECK(kPadW == wantW[gM.id] && kPadW % 4 == 0 && kPadH == wantH[gM.id] && kPadKeyPitch % 2 == 0);
    // C23: the pad's display is the main window's (same height), its chord in the dot-matrix letters,
    // and the dots end inside the dark area.
    CHECK(kPadDispH == gM.vfdH && kPadDispY == padRowY(1) && padRowY(kPadUpperRow) == kPadDispY + kPadDispH + kGap);
    CHECK(kMargin + kPanelTextDx + kPadDotCells * kDotCell <= kMargin + kPadContentW - gM.vfdIn);
    {
        PadView v;
        buildPadDemo(0, false, v);
        Canvas c(kPadW, kPadH);
        renderPad(v, c);
        int lit = 0;
        for (int y = kPadDispY; y < kPadDispY + kPadDispH; ++y)
            for (int x = kMargin; x < kMargin + kPadContentW; ++x) lit += c.at(x, y) == R_DISP_OFF;
        CHECK(lit > 0);  // the unlit dots of the dot matrix are drawn
    }
    // Key help: every key with its colon ends a label gap before its description, every description
    // fits its column, and both columns fill the content width; the longest panic key name too.
    for (const char* panic : {"pause", "escape", "pagedown", "f12"}) {
        PadView hv;
        hv.panicName = panic;
        const std::vector<PadHelp> help = padHelp(hv);
        CHECK(help.size() == 2u * kPadHelpRows);
        for (const PadHelp& h : help) {
            CHECK(h.row >= 0 && h.row < kPadHelpRows && (h.col == 0 || h.col == 1));
            CHECK(textW(h.key + ":") + kLabelGap <= kPadHelpTabKeys * kPadKeyPitch);
            CHECK(textW(h.what) <= kPadHelpWhatW);
        }
    }
    CHECK(padKeyX(2 * kPadHelpColKeys) - kGap == kPadW - kMargin);
    CHECK(padHelpY(kPadHelpRows - 1) + kFontH + kMargin == kPadH);
    const std::vector<PadCap> caps = padCaps();
    CHECK(caps.size() == 37);
    for (const PadCap& k : caps) {
        CHECK((k.r.x - kMargin) % (kPadKeyPitch / 2) == 0 && k.r.w == kPadKeyW && k.r.h == kCtlH);
        CHECK(k.r.x >= kMargin && k.r.x + k.r.w <= kPadW - kMargin);
        CHECK(k.r.y == padRowY(kPadUpperRow + 1) || k.r.y == padRowY(kPadUpperRow + 2) ||
              k.r.y == padRowY(kPadLowerRow + 1) || k.r.y == padRowY(kPadLowerRow + 2));
        for (const PadCap& o : caps)
            if (&o != &k && o.r.y == k.r.y) CHECK(o.r.x + o.r.w + kGap <= k.r.x || k.r.x + k.r.w + kGap <= o.r.x);
    }
    CHECK(caps.front().label == 'Q' && caps.front().r.x == kMargin);
    const std::vector<Control> pc = padControls(PadView{});
    CHECK(pc[P_KEYS].r.x == kMargin && pc[P_KEYS].r.x + pc[P_KEYS].r.w + kGap == pc[P_OCT_DOWN].r.x);
    CHECK(pc[P_OCT_DOWN].r.x + pc[P_OCT_DOWN].r.w + kGap == pc[P_OCT_UP].r.x);
    CHECK(pc[P_OCT_UP].r.x + pc[P_OCT_UP].r.w == kPadW - kMargin);
    for (const Control& k : pc) CHECK((k.r.x - kMargin) % kPadKeyPitch == 0 && textW(k.label) + gM.togglePad <= k.r.w);
    CHECK(padHit(PadView{}, pc[P_OCT_UP].r.x + 2, pc[P_OCT_UP].r.y + 2) == P_OCT_UP);
    CHECK(padHit(PadView{}, caps.front().r.x + 2, caps.front().r.y + 2) == -1);
    // Every text stays inside the pad's content width, in every state.
    for (int s = 0; s < kPadDemoCount; ++s)
        for (bool light : {false, true}) {
            PadView v;
            buildPadDemo(s, light, v);
            v.latch = true;
            v.accent = 127;
            std::vector<TextMark> marks;
            Canvas c(kPadW, kPadH);
            c.marks = &marks;
            renderPad(v, c);
            for (const TextMark& m : marks) {
                CHECK(m.x >= kMargin && m.x + textW(m.s) <= kPadW - kMargin);
                CHECK(m.y >= kMargin && m.y + kFontH <= kPadH - kMargin);
            }
            // The held Z lights in the accent colour only while the keys play: pad in front, or ALL WINDOWS.
            bool lit = false;
            for (const PadCap& k : caps)
                if (k.label == 'Z')
                    for (int y = k.r.y; y < k.r.y + k.r.h; ++y)
                        for (int x = k.r.x; x < k.r.x + k.r.w; ++x) lit = lit || c.at(x, y) == R_ACCENT;
            CHECK(lit == (s != 1));
        }
    // The KEYS switch: PAD IN FRONT off, ALL WINDOWS on; both labels fit the cell.
    {
        PadView v;
        CHECK(padControls(v)[P_KEYS].label == "KEYS: PAD IN FRONT" && !padControls(v)[P_KEYS].on);
        v.anywhere = true;
        const std::vector<Control> sc = padControls(v);
        CHECK(sc[P_KEYS].label == "KEYS: ALL WINDOWS" && sc[P_KEYS].on && sc[P_KEYS].kind == Kind::Toggle);
        CHECK(textW("KEYS: PAD IN FRONT") + gM.togglePad <= sc[P_KEYS].r.w);
        CHECK(padHit(v, sc[P_KEYS].r.x + 2, sc[P_KEYS].r.y + 2) == P_KEYS);
    }
    // Settings lines: keysarm= is the KEYS switch key; keysanywhere= (the old strip / hide choice) is read and dropped.
    KeysPrefs k;
    k.pad = true;
    k.octave = 5;
    k.velocity = 90;
    k.accent = 0;
    k.panic2 = mpk225::vk::kEscape;
    k.arm = 0x77;  // F8
    const std::string text = keysIni(k);
    CHECK(text.find("keysarm=f8\n") != std::string::npos && text.find("keysanywhere") == std::string::npos);
    CHECK(text.find("renoise") == std::string::npos && text.find("keystarget") == std::string::npos);
    GuiPrefs gp;
    KnobLearn gk;
    CHECK(splitGuiIni(text, gp, gk).empty());
    CHECK(gp.keys.pad && gp.keys.octave == 5 && gp.keys.velocity == 90 && gp.keys.accent == 0 &&
          gp.keys.panic == mpk225::vk::kPause && gp.keys.panic2 == mpk225::vk::kEscape);
    CHECK(keysIni(gp.keys) == text);
    CHECK(gp.keys.arm == 0x77);
    GuiPrefs dp;
    CHECK(keysIni(dp.keys).find("keysaccent=127\n") != std::string::npos &&
          keysIni(dp.keys).find("keys=off\n") != std::string::npos);
    CHECK(dp.keys.arm == mpk225::vk::kF9 && keysIni(dp.keys).find("keysarm=f9\n") != std::string::npos);
    GuiPrefs np;
    CHECK(splitGuiIni("keysarm=none\nkeysanywhere=hide\n", np, gk).empty());
    CHECK(np.keys.arm == 0 && keysIni(np.keys).find("keysanywhere") == std::string::npos);
    // Old or later lines are read and dropped; bad values keep the default.
    GuiPrefs op;
    const std::string left = splitGuiIni(
        "keys=hook\nkeystarget=some.exe\nkeysarm=scrolllock\nkeyslayout=piano\nkeysoctave=12\nkeysvelocity=0\n"
        "keysaccent=x\nkeyspanic=none\nkeyspanic2=bogus\nmode=smart\n",
        op, gk);
    CHECK(left == "mode=smart\n");
    CHECK(!op.keys.pad && op.keys.octave == 3 && op.keys.velocity == 100 && op.keys.accent == 127 &&
          op.keys.panic == mpk225::vk::kPause && op.keys.panic2 == mpk225::vk::kEscape);
    for (const char* key : {"keys", "keysoctave", "keysvelocity", "keysaccent", "keyspanic", "keyspanic2", "keyslayout"})
        CHECK(presetSkipsKey(key));
    CHECK(!presetSkipsKey("mode"));
}

// The grey of a tile outside the scale (and of any greyed control) is a true checkerboard at the size being
// drawn: the colour changes at every single pixel, across and down. At the redrawn sizes it starts from
// the box's own corner, so every tile wears the same pattern and its left and right edges match.
static void testDither() {
    const auto grey = [](uint8_t p) { return p == R_FACE || p == R_BG; };
    for (const Rect box : {Rect{7, 4, 21, 12}, Rect{8, 5, 20, 13}, Rect{8, 4, 1, 1}}) {
        Canvas c(64, 32, R_TEXT);
        c.dither(box, R_FACE, R_BG);
        int face = 0;
        for (int y = 0; y < c.h; ++y)
            for (int x = 0; x < c.w; ++x) {
                const uint8_t p = c.at(x, y);
                const bool in = x >= box.x && x < box.x + box.w && y >= box.y && y < box.y + box.h;
                CHECK(in ? grey(p) : p == R_TEXT);
                if (in && x > box.x) CHECK(p != c.at(x - 1, y));
                if (in && y > box.y) CHECK(p != c.at(x, y - 1));
                face += in && p == R_FACE;
            }
        CHECK(std::abs(2 * face - box.w * box.h) <= 1);  // half of each colour
        if (gM.ditherOwn) CHECK(c.at(box.x, box.y) == R_FACE);
    }
    // In the picture: every tile outside the scale, in every demo state.
    int tiles = 0;
    for (int s = 0; s < kDemoCount; ++s) {
        View v;
        buildDemo(s, false, v);
        Canvas c;
        render(v, c);
        const std::vector<Control> cs = controls(v);
        for (int t = 0; t < 12; ++t) {
            if (v.tiles[t].inScale || t == v.selKey) continue;
            ++tiles;
            const Rect a = inset(cs[static_cast<size_t>(C_TILE0 + t)].r, gM.tileDither);
            CHECK(a.w % 2 == 1);
            int greys = 0;
            for (int y = a.y; y < a.y + a.h; ++y)
                for (int x = a.x; x < a.x + a.w; ++x) {
                    const uint8_t p = c.at(x, y);
                    const bool edge = x == a.x || y == a.y || x == a.x + a.w - 1 || y == a.y + a.h - 1;
                    if (edge) CHECK(grey(p));  // text, lamp and pin stay inside
                    if (!grey(p)) continue;
                    ++greys;
                    if (x > a.x && grey(c.at(x - 1, y))) CHECK(p != c.at(x - 1, y));
                    if (y > a.y && grey(c.at(x, y - 1))) CHECK(p != c.at(x, y - 1));
                }
            CHECK(2 * greys > a.w * a.h);
            CHECK(c.at(a.x, a.y) == c.at(a.x + a.w - 1, a.y));                  // left and right edges match
            if (gM.ditherOwn) CHECK(c.at(a.x, a.y) == R_FACE);                  // the same pattern on every tile
        }
    }
    CHECK(tiles > 0);
}

static void testZoomSteps() {
    // A 1440p screen: up to 2X fits, so ZOOM goes 1X -> 1.2X -> 1.5X -> 2X -> 1X.
    auto qhd = [](int z) { return kZoomScale10[z] <= 20; };
    int q = 0;
    for (const char* name : {"1.2X", "1.5X", "2X", "1X"}) {
        q = nextZoom(q, qhd);
        CHECK(kZoomNames[q] == std::string(name));
    }
    // A 1024 x 768 screen (the picture may be 699 high): the compact layout now permits 1X and 1.2X.
    auto xga = [](int z) { return zoomW(z) <= 1008 && zoomH(z) <= 699; };
    CHECK(nextZoom(0, xga) == 1 && nextZoom(1, xga) == 0 && xga(0) && xga(1) && !xga(2));
    // Everything fits: every size is visited in order, then back to 1X.
    auto all = [](int) { return true; };
    int z = 0, steps = 0;
    do { z = nextZoom(z, all); ++steps; } while (z != 0 && steps < 20);
    CHECK(steps == kZoomCount);
    // Nothing bigger fits: ZOOM stays at 1X (the app then says so on the LAST line).
    CHECK(nextZoom(0, [](int t) { return t == 0; }) == 0);
    // A bad saved index starts from the default, the biggest, so the next is 1X.
    CHECK(nextZoom(99, all) == 0 && nextZoom(kZoomDefault, all) == 0);
}

static void testPng() {
    Canvas c(5, 3, 1);
    c.set(2, 1, 7);
    const std::vector<uint8_t> png = encodePng(c, kPaletteDark, 16);
    CHECK(png.size() > 60);
    CHECK(memcmp(png.data(), "\x89PNG\r\n\x1a\n", 8) == 0);
    CHECK(memcmp(png.data() + 12, "IHDR", 4) == 0);
    CHECK(png[24] == 8 && png[25] == 3);  // 8-bit, indexed
    CHECK(memcmp(png.data() + 33 + 4, "PLTE", 4) == 0);
    CHECK(png[33 + 3] == 48);  // 16 entries * 3 bytes
    CHECK(memcmp(png.data() + png.size() - 8, "IEND", 4) == 0);
    CHECK(png_detail::crc32(reinterpret_cast<const uint8_t*>("IEND"), 4) == 0xAE426082u);
    // Big repeating image compresses well (runs and row copies).
    Canvas big;
    render(View{}, big);
    CHECK(encodePng(big, kPaletteDark, 16).size() < big.px.size() / 4);
}

// M102, the Windows rule: the focus ring and the chord list's cursor band show only after a focus key
// (View::focusCues; the app sets it on Tab, the arrows, Enter, Space ... and clears it on a click).
static void testFocusCues() {
    for (int id : {static_cast<int>(C_STRUM), static_cast<int>(C_LIST)}) {
        View v;
        buildDemo(3, false, v);  // "Keyboard focus in the chord list": rows and a cursor row
        v.focus = id;
        v.focusCues = false;
        Canvas off(kW, layout(v).h), on(kW, layout(v).h);
        render(v, off);  // as after a click: the focus moved, nothing shows it
        v.focusCues = true;
        render(v, on);  // as after Tab
        const Rect r = controls(v)[static_cast<size_t>(id)].r;
        const Rect f = inset(r, -gM.focusOut);
        CHECK(off.at(f.x, f.y + f.h / 2) != R_TEXT && on.at(f.x, f.y + f.h / 2) == R_TEXT);
        // Nothing else changes, outside the ring (and, for the list, its cursor band).
        int outside = 0, inside = 0;
        for (int y = 0; y < on.h; ++y)
            for (int x = 0; x < on.w; ++x) {
                if (on.at(x, y) == off.at(x, y)) continue;
                const bool ring = f.contains(x, y) && !inset(f, 2).contains(x, y);
                if (ring) continue;
                (r.contains(x, y) ? inside : outside) += 1;
            }
        CHECK(outside == 0);
        CHECK(id == C_LIST ? inside > 0 : inside == 0);  // the band is the list's only change inside
    }
}

static void testRender() {
    std::vector<Control> renderControls;
    for (int s = 0; s < kDemoCount; ++s)
        for (int t = 0; t < 2; ++t) {
            View v;
            buildDemo(s, t == 1, v);
            Canvas c;
            render(v, c);
            controls(v, renderControls);
            Canvas reused(kW, layout(v).h);
            render(v, reused, renderControls);
            CHECK(c.px == reused.px);
            std::set<uint8_t> used(c.px.begin(), c.px.end());
            CHECK(*used.rbegin() < 16);
            CHECK(used.count(R_HEAD) && used.count(R_DISP_BG) && used.count(R_TEXT));
            // Focus ring is drawn (accent pixels just outside the focused control), but only once a focus
            // key was used (M102): until then, or after a click, there is none.
            const Control k = controls(v)[static_cast<size_t>(v.focus)];
            if (!v.focusCues) {
                CHECK(c.at(k.r.x - gM.focusOut, k.r.y - gM.focusOut) != R_TEXT);
                v.focusCues = true;
                render(v, c);
            }
            CHECK(c.at(k.r.x - gM.focusOut, k.r.y - gM.focusOut) == R_TEXT);  // item 8: a TEXT ring
            // Variant F renders too, at its own height.
            v.labelsInside = false;
            Canvas d(kW, layout(false).h);
            render(v, d);
            const Control kd = controls(v)[static_cast<size_t>(v.focus)];
            CHECK(d.at(kd.r.x - gM.focusOut, kd.r.y - gM.focusOut) == R_TEXT);
            // C32: an "on" button shows "on" with one ACCENT lamp (or none, when lamp and label do not fit);
            // its letters keep the normal text colour. Working pickers and name fields are FACE_HI inside.
            for (const Control& b : controls(v)) {
                if (!b.visible) continue;
                const Rect in = inset(b.r, 1);
                if (b.kind == Kind::Button && b.id != C_SKETCH) {
                    int acc = 0;
                    for (int y = in.y; y < in.y + in.h; ++y)
                        for (int x = in.x; x < in.x + in.w; ++x) acc += d.at(x, y) == R_ACCENT;
                    if (!(acc == (b.on ? gM.lampS * gM.lampS : 0) || (b.on && acc == 0)))
                        printf("button %d (%s) accent px %d\n", b.id, b.label.c_str(), acc);
                    CHECK(acc == (b.on ? gM.lampS * gM.lampS : 0) || (b.on && acc == 0));
                }
                if ((b.kind == Kind::Picker || b.kind == Kind::Edit) && b.enabled) {
                    if (d.at(in.x, in.y + in.h - 1) != R_FACE_HI)
                        printf("field %d (%s) r %d %d %d %d px %d on %d\n", b.id, b.label.c_str(), b.r.x, b.r.y, b.r.w, b.r.h,
                               d.at(in.x, in.y + in.h - 1), b.on ? 1 : 0);
                    CHECK(d.at(in.x, in.y + in.h - 1) == R_FACE_HI);
                }
            }
        }
    View v;
    buildDemo(4, false, v);  // a note playing
    CHECK(v.playing && v.held[v.selKey]);
    CHECK(v.tiles[9].chord.size() > 0);
    CHECK(!v.sent.empty() && v.sent.find('A') != std::string::npos);  // the notes sent show with the chord
    {
        // Sent notes show only for the note that played them, and not in OFF.
        ChordRouter pr = appRouter();
        KnobLearn kl;
        Sink ns;
        pr.consume(0x90u | (62u << 8) | (100u << 16), 0, ns);
        View pv;
        fillFromRouter(pv, pr, 2, kl);
        CHECK(pv.sent == noteNamesText(pr.sentNotes, pr.sentCount, pr.middleC, pr.sentSpeller) && pv.sent.size() >= 8);
        Canvas pc;
        render(pv, pc);
        bool lit = false;  // some lit text right of "SENT"
        for (int y = kVfdY + 6; y < kVfdY + 6 + kFontH && !lit; ++y)
            for (int x = cellX(2) + kPanelTextDx + 30; x < 400 && !lit; ++x) lit = pc.at(x, y) == R_DISP_ON;
        CHECK(lit);
        fillFromRouter(pv, pr, 4, kl);
        CHECK(pv.sent.empty());
        pr.setBypass(true, ns);
        fillFromRouter(pv, pr, 2, kl);
        CHECK(pv.sent.empty());
    }
    buildDemo(2, false, v);
    CHECK(v.mode == 0);
    buildDemo(1, false, v);
    CHECK(v.mode == 2 && v.listTitle.find("FREE") == 0);
    buildDemo(6, false, v);
    CHECK(v.learning && v.knobText == "CHORD SELECT: Learning: move a control" && v.knobShort == "LEARNING");
    buildDemo(8, false, v);  // six chords played, two keys pinned
    {
        CHECK(v.trailSet[5] && v.trailOn[0] && !v.trailOn[1] && v.trailOn[2] && !v.trailOn[3]);
        CHECK(v.anyPinned && v.pinned.rfind("ASSIGNED: ", 0) == 0 && v.canKeep && v.keyCount == 2);
        CHECK(v.trailFull[0].find(" PLAYS ") != std::string::npos && v.trail[0].size() <= 17);
        int marks = 0;
        for (bool b : v.tilePinned) marks += b;
        CHECK(marks == 2);
        CHECK(v.knobText == "ASSIGN TO KEY: CC 64 ch 1" && v.knobShort == "CC 64 CH 1" && v.learnTarget == 1);
        // Keep-chords build: the 3 x 3 mark is gone; an assigned note box lists its keys in a key-name bar.
        int named = 0;
        for (int t = 0; t < 12; ++t) {
            named += !v.tileKeys[t].empty();
            CHECK(v.tileKeys[t].empty() != v.tilePinned[t]);
        }
        CHECK(named == 2);
        Canvas pc;
        render(v, pc);
        int marked = 0;
        for (int t = 0; t < 12; ++t) {
            const Rect tr = controls(v)[static_cast<size_t>(C_TILE0 + t)].r;
            const int mx = tr.x + (tr.w - 13) / 2 + 13 + 3, my = tr.y + tr.h - 8;  // 3 px right of the lamp
            bool any = true;
            for (int y = my; y < my + 3; ++y)
                for (int x = mx; x < mx + 3; ++x) any = any && pc.at(x, y) == R_ACCENT;
            marked += any;
        }
        CHECK(marked == 0);
    }
    buildDemo(0, false, v);
    CHECK(v.knobText == "CHORD SELECT: K5: turn it once to learn" && v.knobShort == "TURN K5");
    CHECK(!v.canKeep && !v.anyPinned && v.pinned == "NO KEY IS ASSIGNED" && !v.trailSet[0]);
    CHECK(v.listCursor > 0 && !v.rows[static_cast<size_t>(v.listCursor)].header);
    // Picker choices match the router's current setting.
    ChordRouter r = appRouter();
    for (int ctl : {C_KEY, C_SCALE, C_LAYOUT, C_COLOUR, C_RANGE, C_VOICING, C_FAMILY}) {
        const std::vector<std::string> ch = choicesFor(ctl);
        const int cur = currentChoice(ctl, r);
        CHECK(!ch.empty() && cur >= 0 && cur < static_cast<int>(ch.size()));
    }
    CHECK(choicesFor(C_KEY).size() == 12 && choicesFor(C_SCALE).size() == static_cast<unsigned>(ScaleMode::Count));
    // Lead-to picker: Off plus one choice per scale degree that can be led into (scale audit 06: not the
    // diminished vii); the list gains a "Lead to" group.
    {
        ChordRouter t = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\n", t) == 0);
        const std::vector<std::string> ch = choicesFor(C_TARGET, &t);
        CHECK(ch.size() == 7 && ch[0] == "Off" && ch[1] == "I (C)" && ch[6] == "vi (Am)");
        CHECK(choicesFor(C_TARGET).size() == 1 && currentChoice(C_TARGET, t) == 0);
        std::string title;
        for (uint8_t pc = 0; pc < 12; ++pc)
            for (const Row& row : computeRows(t, pc, title)) CHECK(row.name.find("Lead to") != 0);
        const std::vector<Row> before = computeRows(t, 4, title);
        CHECK(t.map.setTarget(5) && currentChoice(C_TARGET, t) == 6);
        const std::vector<Row> rows = computeRows(t, 4, title);
        bool header = false, e7 = false, e7b9 = false;
        for (const Row& row : rows) {
            header = header || (row.header && row.name.find("Lead to vi (Am)") == 0);
            e7 = e7 || (!row.header && row.name == "E7" && row.numeral == "V7/vi" && row.purpose == "secondary dominant (V of Am)");
            e7b9 = e7b9 || (!row.header && row.numeral == "V7b9/vi" && row.purpose == "secondary dominant (V of Am)");
        }
        CHECK(header && e7 && e7b9 && rows.size() > before.size());
        bool sub = false;
        for (const Row& row : computeRows(t, 10, title))
            sub = sub || (row.numeral == "subV7/vi" && row.purpose == "tritone substitute (into Am)");
        CHECK(sub);
        bool dim = false;
        for (const Row& row : computeRows(t, 8, title))
            dim = dim || (row.numeral.find("vii\xC2\xB0" "7/vi") == 0 && row.purpose == "leading-tone chord (into Am)");
        CHECK(dim);
        View tv;
        KnobLearn k;
        fillFromRouter(tv, t, 4, k);
        CHECK(tv.target == "vi (Am)");
        CHECK(t.map.setTarget(kNoLeadTarget));
        CHECK(computeRows(t, 4, title).size() == before.size());
    }
    // Contact sheet uses both palettes.
    const Canvas sheet = contactSheet();
    std::set<uint8_t> used(sheet.px.begin(), sheet.px.end());
    CHECK(*used.rbegin() < 2*kPaletteCount && *used.begin() < kPaletteCount && *used.rbegin() >= kPaletteCount);
}


static void testPresetMenu();
static void testSaveWithoutKey();

// The built-in library (tools/presets/BuiltinPresetGenerator.h, include/BuiltinPresets.h): the table is
// what the generator makes, every preset loads cleanly and plays a chord on every key in every KEY,
// names are unique, valid and at most 32 characters, and no two presets are too similar.
static void testBuiltinPresets() {
    const presetgen::Result res = presetgen::generate();
    for (const std::string& e : res.errors) printf("FAIL generator: %s\n", e.c_str());
    CHECK(res.errors.empty());
    CHECK(res.presets.size() == kBuiltinPresetCount);
    bool same = res.presets.size() == kBuiltinPresetCount;
    for (size_t i = 0; same && i < res.presets.size(); ++i) {
        const presetgen::Preset& p = res.presets[i];
        const BuiltinPreset& b = kBuiltinPresets[i];
        same = p.name == b.name && p.group == b.group && p.mood == b.mood && p.description == b.description &&
               p.text == b.text;
    }
    if (!same) printf("FAIL include/BuiltinPresets.h is out of date: run test_chords_gui --write-presets include/BuiltinPresets.h\n");
    CHECK(same);
    CHECK(kBuiltinPresetCount == 170);  // the preset audit's library (Q213 = A), less Freygish, wide (Q224 = A),
                                        // plus the tuned Rast, Bayati and Saba (Q237 = A)

    std::set<std::string> names;
    std::vector<presetgen::Signature> sigs;
    for (const BuiltinPreset& b : kBuiltinPresets) {
        const std::string name = b.name;
        CHECK(presetNameOk(name) && name.size() <= kPresetNameMax);
        CHECK(names.insert(name).second);
        CHECK(std::string(b.text).find("tonic=") == std::string::npos);
        for (uint8_t t = 0; t < 12; ++t) {
            const std::string err = presetgen::checkAtTonic(b.text, t);
            if (!err.empty()) printf("FAIL built-in %s in KEY %s: %s\n", b.name, kTonicNames[t], err.c_str());
            CHECK(err.empty());
        }
        CHECK(findBuiltin(name) == &b);
        sigs.push_back(presetgen::signature(b.text));
    }
    // No pair breaks the too-similar rule.
    std::vector<std::pair<ScaleMode, VoicingStyle>> sv;
    std::vector<std::string> scaleSet;
    std::vector<uint16_t> scaleKeys;
    for (const BuiltinPreset& b : kBuiltinPresets) {
        ChordRouter a = appRouter();
        applyPresetText(b.text, a);
        sv.push_back({a.map.settings().scale, a.style});
        scaleSet.push_back(presetgen::withoutRange(b.text));
        scaleKeys.push_back(presetgen::scaleKeysOf(b.text));
    }
    for (size_t i = 0; i < kBuiltinPresetCount; ++i)
        for (size_t j = i + 1; j < kBuiltinPresetCount; ++j) {
            // Different tuning tables are different presets (the synth plays the table): Bayati and Saba.
            if (presetgen::lineValue(kBuiltinPresets[i].text, "tuningkeys") !=
                presetgen::lineValue(kBuiltinPresets[j].text, "tuningkeys"))
                continue;
            const std::string why = presetgen::similarity(sigs[i], sigs[j], sv[i] == sv[j],
                                                          scaleSet[i] == scaleSet[j] ? scaleKeys[i] : 0);
            if (!why.empty())
                printf("FAIL too similar: %s / %s: %s\n", kBuiltinPresets[i].name, kBuiltinPresets[j].name, why.c_str());
            CHECK(why.empty());
        }
    // The rule itself: a preset is too similar to itself and to itself moved up a fifth.
    {
        const presetgen::Signature& s = sigs[0];
        presetgen::Signature moved(12);
        for (unsigned k = 0; k < 12; ++k)
            for (uint8_t n : s[k]) moved[(k + 7) % 12].push_back(static_cast<uint8_t>(n + 7));
        CHECK(!presetgen::similarity(s, s, false).empty());
        CHECK(!presetgen::similarity(s, moved, true).empty());
        CHECK(presetgen::similarity(s, moved, false).empty() || s == moved);
        // Rule 3: the same notes on every scale key, other notes on three keys outside the scale.
        const uint16_t major = presetgen::scaleKeysOf(kBuiltinPresets[0].text);
        CHECK(major == 0xAB5);  // C D E F G A B
        presetgen::Signature outside = s;
        for (unsigned k : {1u, 3u, 6u}) outside[k].push_back(static_cast<uint8_t>(outside[k].back() + 12));
        CHECK(!presetgen::similarity(s, outside, false, major).empty());
        CHECK(presetgen::similarity(s, outside, false, 0).empty());
        CHECK(presetgen::lineValue("mode=smart\nscale=dorian\n", "scale") == "dorian");
        CHECK(presetgen::withoutRange("mode=smart\nrange=in-key\nscale=dorian\n") ==
              presetgen::withoutRange("mode=smart\nrange=spice\nscale=dorian"));
    }
    // A built-in keeps the KEY it is loaded in; a saved preset with tonic= still sets the KEY.
    {
        ChordRouter r = appRouter();
        r.map.setTonic(9);
        CHECK(applyPresetText(kBuiltinPresets[0].text, r) == 0);
        CHECK(r.map.settings().tonic == 9);
        ChordRouter u = appRouter();
        u.map.setTonic(4);
        CHECK(applyPresetText(presetText(u), r) == 0);
        CHECK(r.map.settings().tonic == 4);
    }
    CHECK(!presetNameOk(builtinLabel(kBuiltinPresets[0])));  // a status label can never be a saved name
    CHECK(findBuiltin("no such preset") == nullptr);
    testPresetMenu();
    testSaveWithoutKey();
}

// Checks a group's list: presets alphabetical inside each sub-type, every heading followed by a preset,
// the count right; returns the headings in order.
static std::vector<std::string> groupHeadings(const PresetGroup& g, size_t& unsorted) {
    std::vector<std::string> heads;
    size_t leaves = 0;
    for (size_t i = 0; i < g.rows.size(); ++i) {
        const PresetRow& r = g.rows[i];
        if (r.heading) {
            heads.push_back(r.label);
            CHECK(r.leaf < 0 && i + 1 < g.rows.size() && !g.rows[i + 1].heading);
            continue;
        }
        ++leaves;
        CHECK(r.leaf >= 0);
        if (i > 0 && !g.rows[i - 1].heading && presetmenu_detail::nameLess(r.label, g.rows[i - 1].label)) ++unsorted;
    }
    CHECK(leaves == g.count);
    return heads;
}

static void testPresetMenu() {
    // USER first, then the 16 groups (one per tradition, Q248) in library order with their counts; every
    // preset once, in panel order.
    {
        const PresetMenu m = presetMenu({}, "");
        CHECK(m.groups.size() == 1 + 23);
        CHECK(m.groups[0].label == "USER" && m.groups[0].count == 0 && m.groups[0].rows.empty());
        const char* const kGroups[] = {"Jazz",    "Planing", "Gospel",  "Bossa",  "Melancholy", "Dream pop",
                                       "Hymn & chant", "Maqam", "Klezmer", "Flamenco", "Raga", "Gamelan",
                                       "Japan",   "Celtic",  "Highlife", "Ethiopian", "Sacred", "Blues", "Classical", "Modal", "Pop", "Film", "West African"};
        const size_t kCounts[] = {20, 14, 15, 9, 15, 15, 16, 6, 3, 4, 9, 4, 3, 4, 3, 6, 9, 1, 1, 6, 1, 2, 4};
        for (size_t i = 0; i < 23 && i + 1 < m.groups.size(); ++i) {
            if (m.groups[1 + i].label != kGroups[i] || m.groups[1 + i].count != kCounts[i])
                printf("FAIL group %zu: %s %zu\n", i, m.groups[1 + i].label.c_str(), m.groups[1 + i].count);
            CHECK(m.groups[1 + i].label == kGroups[i] && m.groups[1 + i].count == kCounts[i]);
        }
        CHECK(m.order.size() == kBuiltinPresetCount && m.current == -1 && m.currentGroup == 0 && m.currentRow == -1);
        std::vector<int> leaves;
        size_t unsorted = 0;
        for (const PresetGroup& g : m.groups) {
            groupHeadings(g, unsorted);
            for (const PresetRow& r : g.rows)
                if (r.leaf >= 0) leaves.push_back(r.leaf);
        }
        CHECK(unsorted == 0);
        bool inOrder = leaves.size() == m.order.size();
        for (size_t i = 0; inOrder && i < leaves.size(); ++i) inOrder = leaves[i] == static_cast<int>(i);
        CHECK(inOrder);  // the wheel walks the panel top to bottom, group by group
        std::vector<int> seen(kBuiltinPresetCount, 0);
        for (const PresetRef& p : m.order)
            if (p.builtin && p.index < kBuiltinPresetCount) ++seen[p.index];
        CHECK(std::count(seen.begin(), seen.end(), 1) == static_cast<std::ptrdiff_t>(kBuiltinPresetCount));
        // The big groups have a rule row for each sub-type; the small ones are plain lists.
        CHECK(groupHeadings(m.groups[1], unsorted) ==
              (std::vector<std::string>{"Major", "Dorian", "Lydian", "Mixolydian", "Minor", "Melodic minor", "Lydian dominant", "Lead-ins", "Parallel chords"}));
        CHECK(m.groups[1].rows.size() == 20 + 9 && m.groups[1].rows[0].heading);
        CHECK(groupHeadings(m.groups[2], unsorted).size() == 2 && m.groups[2].rows.size() == 16); CHECK(std::count_if(m.groups[2].rows.begin(), m.groups[2].rows.end(), [](const PresetRow& r){return !r.heading;}) == 14); { const auto heads = groupHeadings(m.groups[2], unsorted); CHECK(std::count(heads.begin(), heads.end(), "Lydian") == 1 && std::count(heads.begin(), heads.end(), "Parallel chords") == 1); } // Planing: SMART diatonic and FREE parallel chords
        const std::vector<std::string> gospel = groupHeadings(m.groups[3], unsorted);
        CHECK(std::count(gospel.begin(), gospel.end(), "Lead-ins") == 1 && std::count(gospel.begin(), gospel.end(), "Mixolydian") == 1);
        CHECK(groupHeadings(m.groups[4], unsorted).size() == 5 && m.groups[4].rows.size() == 9 + 5);  // Bossa
        const std::vector<std::string> sad = groupHeadings(m.groups[5], unsorted);
        CHECK(sad.size() == 5 && sad[0] == "Dorian");
        const std::vector<std::string> dream = groupHeadings(m.groups[6], unsorted);
        CHECK(std::count(dream.begin(), dream.end(), "Lydian") == 1 && std::count(dream.begin(), dream.end(), "Minor") == 1);
        CHECK(groupHeadings(m.groups[14], unsorted).size() == 4 && m.groups[14].rows.size() == 4 + 4);  // Celtic
        CHECK(groupHeadings(m.groups[16], unsorted).size() == 6 && m.groups[16].rows.size() == 12); // Ethiopian
        CHECK(groupHeadings(m.groups[23], unsorted).size() == 3 && m.groups[23].rows.size() == 7); // West African
        // A settings file keeps only the preset's name (preset=), never its group, so a preset from an old
        // group (Maqam, klezmer, flamenco; Asia; Folk & dance) loads by its name into its new group.
        for (const char* n : {"Mi sheberakh (approx.)", "Kafi thaat, Sa-Pa drone", "Tizita major (approx.)", "Byzantine chromatic (approx.)"})
            CHECK(findBuiltin(n) && currentPresetName(n) == n);
        CHECK(builtinLabel(*findBuiltin("Byzantine chromatic (approx.)")) == "Hymn & chant: Byzantine chromatic (approx.)");
        CHECK(builtinLabel(*findBuiltin("Kafi thaat, Sa-Pa drone")) == "Raga: Kafi thaat, Sa-Pa drone");
        // Q209 and the preset audit: renamed and cut presets still load, by their old names, the nearest
        // kept preset; no old name is still a built-in.
        for (const BuiltinRename& r : kBuiltinOldNames) {
            if (!findBuiltin(r.newName) || findBuiltin(r.oldName)) printf("FAIL old name %s -> %s\n", r.oldName, r.newName);
            CHECK(findBuiltin(r.newName) && !findBuiltin(r.oldName) && currentPresetName(r.oldName) == r.newName);
        }
        CHECK(currentPresetName("Lydian 11&13, wide") == "Lydian 11&13, wide" && currentPresetName("my own") == "my own");
        CHECK(currentPresetName("Hymn, Dorian, close") == "Chant, Dorian triads");
        CHECK(currentPresetName("Freygish, wide (approx.)") == "Hijaz (approx.)");  // Q224
        const BuiltinPreset* hijaz = findBuiltin("Hijaz (approx.)");
        CHECK(hijaz && std::string(hijaz->description).find("Also: Freygish (klezmer).") != std::string::npos &&
              std::string(hijaz->description).find("Also: Maqam") == std::string::npos);
    }
    // The current preset: its group and row.
    {
        const PresetMenu m = presetMenu({"Song1"}, "Minor 9ths, rootless");
        CHECK(m.current >= 1 && m.order[static_cast<size_t>(m.current)].builtin && m.currentGroup == 1);
        const PresetRow& r = m.groups[1].rows[static_cast<size_t>(m.currentRow)];
        CHECK(r.label == "Minor 9ths, rootless" && r.leaf == m.current);
        CHECK(m.groups[0].count == 1 && m.groups[0].rows[0].label == "Song1");
    }
    // A saved preset of a built-in's name wins, as when loading; USER is alphabetical.
    {
        const PresetMenu m = presetMenu({"Zed", "Major 9ths, rootless"}, "Major 9ths, rootless");
        CHECK(m.current == 0 && !m.order[0].builtin && m.order[0].index == 1 && m.currentGroup == 0 && m.currentRow == 0);
    }
    // Many saved presets: USER stays one alphabetical list (the panel scrolls), every one there once.
    {
        std::vector<std::string> saved;
        for (int i = 0; i < 60; ++i) saved.push_back(std::string(1, static_cast<char>('A' + i % 26)) + "song" + std::to_string(i));
        const PresetMenu m = presetMenu(saved, "Csong28");
        size_t unsorted = 0;
        CHECK(groupHeadings(m.groups[0], unsorted).empty() && unsorted == 0 && m.groups[0].rows.size() == 60);
        CHECK(m.order.size() == 60 + kBuiltinPresetCount);
        CHECK(m.current >= 0 && saved[m.order[static_cast<size_t>(m.current)].index] == "Csong28" && m.currentGroup == 0);
        std::vector<int> seen(60, 0);
        for (const PresetRef& p : m.order)
            if (!p.builtin && p.index < 60) ++seen[p.index];
        CHECK(std::count(seen.begin(), seen.end(), 1) == 60);
    }
    // Mouse wheel: up is the one before, down the one after, wrapping; from nothing, down = first.
    {
        PresetMenu m = presetMenu({"A1", "B2"}, "");
        const int n = static_cast<int>(m.order.size());
        CHECK(n == 2 + static_cast<int>(kBuiltinPresetCount));
        CHECK(presetWheelStep(m, -1) == 0 && presetWheelStep(m, 1) == n - 1);
        m.current = 0;
        CHECK(presetWheelStep(m, -1) == 1 && presetWheelStep(m, 1) == n - 1 && presetWheelStep(m, -3) == 3);
        CHECK(presetWheelStep(m, 0) == 0);
        m.current = n - 1;
        CHECK(presetWheelStep(m, -1) == 0 && presetWheelStep(m, 2) == n - 3);
        CHECK(presetWheelStep(m, -n) == n - 1);
        PresetMenu empty;
        CHECK(presetWheelStep(empty, -1) == -1);
        // The wheel goes from the last saved preset into the first built-in of the first group.
        m = presetMenu({"A1", "B2"}, "B2");
        CHECK(m.current == 1 && m.order[static_cast<size_t>(presetWheelStep(m, -1))].builtin);
        CHECK(m.groups[1].rows[1].leaf == presetWheelStep(m, -1));  // row 0 is the MAJOR rule
    }
    CHECK(menuText("Rock & Roll") == "Rock && Roll");
}

// Q72: SAVE without KEY leaves out only the tonic= line. Loaded in the same KEY it plays exactly the
// same notes as the preset saved with its KEY; in another KEY it keeps that KEY.
static void testSaveWithoutKey() {
    ChordRouter u = appRouter();
    u.map.setTonic(4);
    CHECK(applySetting(u, "scale", "dorian") && applySetting(u, "colour", "9ths") && applySetting(u, "voicing", "open"));
    u.bassNote = true;
    const std::string with = presetText(u), without = presetText(u, false);
    CHECK(presetTextHasKey(with) && !presetTextHasKey(without));
    CHECK(!presetTextHasKey(kBuiltinPresets[0].text));
    CHECK(presetTextHasKey("# x\r\ntonic=E\r\n"));
    CHECK(without.find("tonic=") == std::string::npos);
    {  // the same text less the tonic= line, plus a note saying so (d144fc2)
        const size_t at = with.find("\ntonic=");
        CHECK(at != std::string::npos);
        if (at != std::string::npos) {
            std::string expect = with;
            expect.erase(at, with.find('\n', at + 1) - at);
            expect.insert(expect.find('\n') + 1, "# No KEY: plays in the KEY the window is set to.\n");
            CHECK(without == expect);
        }
    }
    CHECK(without.find("scale=dorian") != std::string::npos);
    auto play = [](ChordRouter& r) {
        std::vector<uint32_t> out;
        auto send = [&](uint32_t m) { out.push_back(m); };
        uint64_t now = 0;
        for (unsigned k = 48; k <= 83; ++k) {
            r.keyOn(static_cast<uint8_t>(k), 100, now, send);
            r.keyOff(static_cast<uint8_t>(k), now + 10, send);
            now += 1000;
        }
        return out;
    };
    ChordRouter a = appRouter(), b = appRouter();
    a.map.setTonic(9);
    b.map.setTonic(4);
    CHECK(applyPresetText(with, a) == 0 && applyPresetText(without, b) == 0);
    CHECK(a.map.settings().tonic == 4 && b.map.settings().tonic == 4);
    CHECK(play(a) == play(b));
    ChordRouter c = appRouter();
    c.map.setTonic(9);
    CHECK(applyPresetText(without, c) == 0 && c.map.settings().tonic == 9);
}

#include <cstdlib>
static bool manualChordRecognitionTest() {
    using namespace chordsgui;
    using namespace mpk225;
    const UseSize use(kZoomMetrics[0]);
    ChordRouter r; r.bypass = true; r.inputChannel = 0;
    View v{}; KnobLearn k{};
    std::vector<uint32_t> sent, expected;
    auto send = [&](uint32_t m) { sent.push_back(m); };
    auto note = [&](unsigned status, unsigned n, unsigned vel) {
        const uint32_t m = status | (n << 8) | (vel << 16);
        expected.push_back(m); r.consume(m, 0, send);
    };
    auto check = [&](const std::string& want) {
        const unsigned played = r.lastPlayedCount, emitted = r.emitted;
        fillFromRouter(v, r, 0, k);
        if (v.manualChord != want || sent != expected || r.lastPlayedCount != played || r.emitted != emitted) {
            printf("Recognition: expected [%s], got [%s]\n", want.c_str(), v.manualChord.c_str());
            return false;
        }
        return true;
    };
    if (!check("")) return false;
    note(0x90,60,91); if (!check(memoryNoteName(60,r.middleC))) return false;
    note(0x90,64,82); note(0x90,67,73); if (!check("C")) return false;
    if (const char* path = std::getenv("LEIA_RECOGNITION_PREVIEW")) {
        Canvas c(kW,layout(v).h); render(v,c);
        if (!writeFile(path,encodePng(c,palette(v.light),16))) return false;
    }
    note(0x80,60,27); note(0x80,64,28); note(0x80,67,29); if (!check("")) return false;
    note(0x90,52,91); note(0x90,55,82); note(0x90,60,73); if (!check("C/E")) return false;
    note(0x91,61,64); if (!check("C/E")) return false;
    note(0x81,61,35);
    note(0x90,52,0); note(0x80,55,28); note(0x80,60,29); if (!check("")) return false;
    for(unsigned n:{48u,62u,63u,65u,67u,70u}) note(0x90,n,90);
    fillFromRouter(v,r,0,k);
    if(v.manualChord.empty() || v.manualChord=="?" || sent!=expected) return false;
    printf("Six-note recognition: %s\n",v.manualChord.c_str());
    for(unsigned n:{48u,62u,63u,65u,67u,70u}) note(0x80,n,37);
    if(!check("")) return false;
    for(unsigned n=60;n<72;++n) note(0x90,n,90);
    if(!check("?")) return false;
    for(unsigned n=60;n<72;++n) note(0x80,n,0);
    if(!check("")) return false;
    note(0x90,60,80); note(0x90,72,80);
    if(!check(memoryNoteName(60,r.middleC))) return false;
    r.releaseSource(KeySource::Midi,0,send);
    if(!manualChordName(r).empty()) return false;
    r.inputChannel=ChordRouter::kAnyChannel;
    r.consume(0x90u|(60u<<8)|(90u<<16),0,send);
    r.consume(0x91u|(64u<<8)|(90u<<16),0,send);
    r.consume(0x92u|(67u<<8)|(90u<<16),0,send);
    if(manualChordName(r)!="C") return false;
    r.setBypass(false,send);
    fillFromRouter(v,r,0,k); if(!v.manualChord.empty()) return false;
    r.panic(send);
    if(!manualChordName(r).empty()) return false;
    printf("PASS: manual chord recognition, inversions, six notes, release, channel filtering and unchanged MIDI bytes\n");
    return true;
}

int main(int argc, char** argv) {
    if (!manualChordRecognitionTest()) return 1;

    if (argc > 2 && std::string(argv[1]) == "--write-presets") {
        const presetgen::Result res = presetgen::generate();
        for (const std::string& e : res.errors) printf("generator: %s\n", e.c_str());
        for (const std::string& m : res.merged) printf("merged: %s\n", m.c_str());
        if (!::writeFile(argv[2], presetgen::headerText(res))) {
            printf("cannot write %s\n", argv[2]);
            return 1;
        }
        printf("%zu built-in presets written to %s\n", res.presets.size(), argv[2]);
        return res.errors.empty() ? 0 : 1;
    }
    testFont();
    testPalettes();
    // Everything that depends on the drawn size runs once under each of them (1X, 1.2X, 1.5X).
    for (int size = 0; size < kMetricsCount; ++size) {
        const UseSize use(size);
        const int before = failures;
        testLayout();
        for (bool inside : {false, true})
            for (int mult = 1; mult <= 4; ++mult) checkGrid(inside, 10 * mult);
        testSketchAlwaysShown();
        testTextGrid();
        testCentred();
        testPerformanceTickGrid();
        testPickerFit();
        testPlayPad();
        testDither();
        testPopups();
        if (failures != before) printf("... at the %s size\n", gM.name);
    }
    testChoiceCaps();
    testDropDowns();
    testHelpWindow();
    testHelpCopyLinks();
    testPresetHeadingsAndScrollBars();
    testScrollBarCentred();
    testScrollBarMouse();
    testHoverOutlineOnly();
    testFocus();
    testKnobLearn();
    testIni();
    testZoomSteps();
    testPresets();
    testBuiltinPresets();
    testPng();
    testFocusCues();
    testRender();
    if (argc > 1) {
        std::string err;
        bool ok = true;
        for (int size = 0; size < kMetricsCount && ok; ++size) ok = writeMockups(argv[1], err, size) && writePadMockups(argv[1], err, size) && writeMenuMockups(argv[1], err, size);
        if (!ok) {
            printf("FAIL %s\n", err.c_str());
            ++failures;
        } else {
            printf("mockups written to %s\n", argv[1]);
        }
    }
    // A second folder: the review images (grid overlays and variant D), not part of the repository.
    if (argc > 2) {
        std::string err;
        if (!writeReviewImages(argv[2], err)) {
            printf("FAIL %s\n", err.c_str());
            ++failures;
        } else {
            printf("review images written to %s\n", argv[2]);
        }
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("chords gui tests passed\n");
    return 0;
}
