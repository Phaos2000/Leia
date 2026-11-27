// Host tests for the MPK225 Chords window (include/ChordsGui.h): font, palettes, layout, keyboard focus,
// chord knob learn, window settings in the .ini, presets (include/ChordPresets.h), PNG output and the
// demo states.
// With a folder argument it also writes the mockups there:
//   test_chords_gui design/chords-gui/mockups
// With --write-presets <file> it only writes the built-in preset table (include\BuiltinPresets.h).
#include "ChordPresets.h"
#include "../tools/presets/BuiltinPresetGenerator.h"
#include <stdio.h>
#include <string.h>
#include <set>
using namespace chordsgui;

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
            CHECK(squeezedW(n) <= 55 - 4);
            CHECK(glyphsW(n) <= 74);
        }
    // Every glyph stays inside its 5 columns.
    for (int g = 0; g <= kFontLast - kFontFirst; ++g)
        for (int r = 0; r < kFontH; ++r) CHECK((kFont[g][r] & ~0x1Fu) == 0);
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
    View v;
    const std::vector<Control> cs = controls(v);
    CHECK(static_cast<int>(cs.size()) == C_COUNT);
    for (int i = 0; i < C_COUNT; ++i) {
        const Control& c = cs[static_cast<size_t>(i)];
        CHECK(c.id == i);
        CHECK(c.r.w > 0 && c.r.h > 0);
        CHECK(c.r.x >= 0 && c.r.y >= 0 && c.r.x + c.r.w <= kW && c.r.y + c.r.h <= kH);
        if (c.kind != Kind::Tile && c.kind != Kind::List && c.kind != Kind::Logo)
            CHECK(c.kind == Kind::Picker || textW(c.label) <= c.r.w - 6);
    }
    // No two controls overlap (the focus ring needs 2 px around each, so check with a 1 px margin).
    for (int i = 0; i < C_COUNT; ++i)
        for (int j = i + 1; j < C_COUNT; ++j) {
            const Rect a = cs[static_cast<size_t>(i)].r, b = cs[static_cast<size_t>(j)].r;
            const bool overlap = a.x < b.x + b.w + 1 && b.x < a.x + a.w + 1 && a.y < b.y + b.h + 1 && b.y < a.y + a.h + 1;
            if (overlap) printf("overlap %d %d\n", i, j);
            CHECK(!overlap);
        }
    CHECK(hitTest(cs, 10, 150) == C_OFF);
    CHECK(hitTest(cs, 8 + 59 * 3 + 5, 210) == C_TILE0 + 3);
    CHECK(hitTest(cs, 400, 300) == C_LIST);
    CHECK(hitTest(cs, 50, 10) == C_LOGO);
    CHECK(hitTest(cs, 440, 100) == -1);  // display is not a control
    // FREE disables colour and range, enables family and snap.
    v.mode = 2;
    const std::vector<Control> fs = controls(v);
    CHECK(!fs[C_COLOUR].enabled && !fs[C_RANGE].enabled && fs[C_FAMILY].enabled && fs[C_SNAP].enabled);
    v.mode = 1;
    const std::vector<Control> ss = controls(v);
    CHECK(ss[C_COLOUR].enabled && !ss[C_FAMILY].enabled && !ss[C_SNAP].enabled);
}

// The layout grid (TECH-WIKI design/USER_DESIGN_PRIORITIES_ERA_GRID_UX_20261101.md, section 2), checked
// at 1x and at 2x zoom (t = zoom in tenths, mapped like the app: x * t / 10). At 1.5x nearest-neighbour
// rounding moves odd edges by up to 1 px; that is the one documented exception.
static void checkGrid(int t) {
    auto sc = [t](int v) { return v * t / 10; };
    auto S = [&sc](Rect r) { return Rect{sc(r.x), sc(r.y), sc(r.x + r.w) - sc(r.x), sc(r.y + r.h) - sc(r.y)}; };
    const Layout& lay = layout();
    const std::vector<Control> cs = controls(View{});
    // One size for each kind of control.
    for (const Control& c : cs) {
        const Rect r = S(c.r);
        CHECK(c.r.x == lay.r[c.id].x && c.r.y == lay.r[c.id].y && c.r.w == lay.r[c.id].w && c.r.h == lay.r[c.id].h);
        switch (c.kind) {
            case Kind::Button: CHECK(r.w == sc(kButtonW) && r.h == sc(kCtlH)); break;
            case Kind::Toggle: CHECK(r.w == sc(kToggleW) && r.h == sc(kCtlH)); break;
            case Kind::Radio: CHECK(r.w == sc(kRadioW) && r.h == sc(kCtlH)); break;
            case Kind::Picker:
            case Kind::Edit: CHECK(r.h == sc(kCtlH)); break;
            case Kind::Tile: CHECK(r.w == sc(kTileW) && r.h == sc(kTileH)); break;
            default: break;
        }
    }
    // Labels fit their buttons with the label padding the draw code uses.
    for (const Control& c : cs) {
        if (c.kind == Kind::Toggle) CHECK(12 + textW(c.label) <= c.r.w - 6);
        if (c.kind == Kind::Radio) CHECK(8 + textW(c.label) <= c.r.w - 6);
    }
    CHECK(textW("THEME LIGHT") <= kButtonW - 6 && textW("THEME DARK") <= kButtonW - 6 && textW("ZOOM 1.5X") <= kButtonW - 6);
    CHECK(textW("K5: turn it once to learn") <= lay.knob.w - 8 && textW("Learning: turn a knob") <= lay.knob.w - 8);
    // Rows: first item on the left margin, last item on the right margin, gaps by the rule, one y per row.
    CHECK(lay.rows.size() == 7);
    for (const LayoutRow& row : lay.rows) {
        CHECK(!row.items.empty());
        if (row.fill) CHECK(S(row.items.front().r).x == sc(kMargin));
        const Rect last = S(row.items.back().r);
        CHECK(last.x + last.w == sc(kW - kMargin));
        for (size_t i = 0; i < row.items.size(); ++i) {
            const LayoutItem& it = row.items[i];
            CHECK(it.r.y == row.y && it.r.h == kCtlH);
            if (it.label) CHECK(it.r.w == textW(it.label));
            if (!i) continue;
            const Rect a = S(row.items[i - 1].r), b = S(it.r);
            const int want = row.fill ? layoutGap(row.items[i - 1], it) : kGap;
            if (b.x - (a.x + a.w) != sc(want)) printf("gap row y=%d item %d: %d\n", row.y, static_cast<int>(i), b.x - (a.x + a.w));
            CHECK(b.x - (a.x + a.w) == sc(want));
        }
    }
    // Near misses: box edges in neighbouring rows either line up exactly or are at least kGap apart.
    auto edges = [](const LayoutRow& row) {
        std::vector<int> e;
        for (const LayoutItem& it : row.items)
            if (!it.label) { e.push_back(it.r.x); e.push_back(it.r.x + it.r.w); }
        return e;
    };
    for (size_t ri : {1u, 2u, 4u, 5u}) {  // ports-mode, mode-colour, tools-knob, knob-presets
        for (int a : edges(lay.rows[ri]))
            for (int b : edges(lay.rows[ri + 1])) {
                const int d = std::abs(sc(a) - sc(b));
                if (d != 0 && d < sc(kGap)) printf("near miss rows %d/%d: %d vs %d\n", static_cast<int>(ri), static_cast<int>(ri + 1), a, b);
                CHECK(d == 0 || d >= sc(kGap));
            }
    }
    // Shared edges the layout promises.
    CHECK(lay.r[C_RANGE].x + lay.r[C_RANGE].w == lay.r[C_SCALE].x);
    CHECK(lay.r[C_FAMILY].x + lay.r[C_FAMILY].w == lay.r[C_LATCH].x + lay.r[C_LATCH].w);
    CHECK(lay.r[C_SNAP].x == lay.r[C_STRUM].x);
    for (int c : {C_SNAP, C_STRUM, C_TARGET}) CHECK(lay.r[c].x + lay.r[c].w == kW - kMargin);
    // RESET NOTE / RESET ALL / PANIC / SHORTCUT: one width, flush, starting at the left margin.
    CHECK(lay.r[C_RESET_NOTE].x == kMargin);
    for (int c : {C_RESET_ALL, C_PANIC, C_SHORTCUT}) {
        CHECK(lay.r[c].w == lay.r[C_RESET_NOTE].w && lay.r[c].y == lay.r[C_RESET_NOTE].y);
        CHECK(lay.r[c].x == lay.r[c - 1].x + lay.r[c - 1].w + kGap);
    }
    CHECK(lay.r[C_SAVE].x == lay.r[C_ZOOM].x && lay.r[C_DELETE].x == lay.r[C_HIDE].x);
    // Full-width blocks share the margins; the tiles fill the content width.
    for (const Rect& r : {kVfdRect, kListRect}) CHECK(S(r).x == sc(kMargin) && S(r).x + S(r).w == sc(kW - kMargin));
    const Rect t0 = S(lay.r[C_TILE0]), t11 = S(lay.r[C_TILE0 + 11]);
    CHECK(t0.x == sc(kMargin) && t11.x + t11.w == sc(kW - kMargin));
    for (int i = 1; i < 12; ++i) CHECK(S(lay.r[C_TILE0 + i]).x - (S(lay.r[C_TILE0 + i - 1]).x + S(lay.r[C_TILE0 + i - 1]).w) == sc(kGap));
    // Rows stack with kGap between them, and the bottom margin equals the side margins.
    const int tops[] = {kHeadH + 1, kRowPorts, kRowStatus, kVfdY, kRowMode, kRowColour, kRowCaption, kTileY,
                        kRowListTitle, kListY, kRowTools, kRowKnob, kRowPresets, kFootY};
    const int heights[] = {0, kCtlH, kCtlH, kVfdH, kCtlH, kCtlH, kCtlH, kTileH, kCtlH, kListH, kCtlH, kCtlH, kCtlH};
    for (size_t i = 0; i + 1 < sizeof(tops) / sizeof(tops[0]); ++i) CHECK(sc(tops[i + 1]) - sc(tops[i] + heights[i]) == sc(kGap));
    CHECK(sc(kH) - sc(kFootY + 2 * kFootPitch + kFontH) == sc(kMargin));
}

// Text and marks are centred: inside each enabled button (less its 2 px bevel) the drawn pixels have
// equal space left and right and equal space above and below.
static void testCentred() {
    for (int mode : {1, 2}) {
        View v;
        v.mode = mode;
        v.presetNameOk = v.presetExists = true;
        v.focus = C_LIST;
        Canvas c;
        render(v, c);
        for (const Control& k : controls(v)) {
            if (!k.enabled || (k.kind == Kind::Button && k.on)) continue;
            Rect in;
            if (k.kind == Kind::Button || k.kind == Kind::Toggle || k.kind == Kind::Radio) in = inset(k.r, 2);
            else if (k.kind == Kind::Picker) in = inset(Rect{k.r.x + k.r.w - 13, k.r.y, 13, k.r.h}, 2);
            else continue;
            int x0 = 1 << 20, y0 = 1 << 20, x1 = -1, y1 = -1;
            for (int y = in.y; y < in.y + in.h; ++y)
                for (int x = in.x; x < in.x + in.w; ++x)
                    if (c.at(x, y) != R_FACE) {
                        x0 = std::min(x0, x); x1 = std::max(x1, x);
                        y0 = std::min(y0, y); y1 = std::max(y1, y);
                    }
            const int l = x0 - in.x, r = in.x + in.w - 1 - x1, u = y0 - in.y, d = in.y + in.h - 1 - y1;
            if (x1 < 0 || l != r || u != d) printf("off centre: control %d (%s) l%d r%d u%d d%d\n", k.id, k.label.c_str(), l, r, u, d);
            CHECK(x1 >= 0 && l == r && u == d);
        }
    }
}

static void testFocus() {
    View v;
    const std::vector<Control> cs = controls(v);
    // Tab visits every enabled, focusable control once, in order, and wraps.
    std::set<int> seen;
    int f = C_THEME, steps = 0;
    do {
        seen.insert(f);
        f = tabNext(cs, f, false);
    } while (f != C_THEME && ++steps < C_COUNT);
    CHECK(f == C_THEME);
    CHECK(seen.count(C_LOGO) == 0);
    CHECK(seen.count(C_FAMILY) == 0);  // disabled in SMART
    CHECK(seen.count(C_LIST) == 1 && seen.count(C_LEARN) == 1 && seen.count(C_TILE0 + 11) == 1);
    CHECK(tabNext(cs, C_THEME, true) == C_PRESET_NAME);  // SAVE and DELETE are off until a name is typed
    CHECK(tabNext(cs, tabNext(cs, C_SCALE, false), true) == C_SCALE);
    // Arrows go to the neighbour on screen.
    CHECK(arrowNext(cs, C_OFF, 1, 0) == C_SMART);
    CHECK(arrowNext(cs, C_SMART, -1, 0) == C_OFF);
    CHECK(arrowNext(cs, C_TILE0 + 4, 1, 0) == C_TILE0 + 5);
    CHECK(arrowNext(cs, C_TILE0, 0, 1) == C_LIST);
    CHECK(arrowNext(cs, C_LIST, 0, 1) == C_RESET_NOTE || arrowNext(cs, C_LIST, 0, 1) == C_RESET_ALL ||
          arrowNext(cs, C_LIST, 0, 1) == C_PANIC || arrowNext(cs, C_LIST, 0, 1) == C_SHORTCUT);
    CHECK(arrowNext(cs, C_STRUM, 1, 0) == C_STRUM);  // nothing further right
    CHECK(arrowNext(cs, C_RESET_NOTE, 0, 1) == C_PRESET);  // the knob readout between them is not a control
    CHECK(arrowNext(cs, C_TARGET, 1, 0) == C_LATCH);  // LEAD TO ends its row: Right goes to LATCH, just below
    CHECK(arrowNext(cs, C_TARGET, -1, 0) == C_SHORTCUT && arrowNext(cs, C_SHORTCUT, 1, 0) == C_TARGET);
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
    CHECK(listTopFor(0, 20, 40) == 20 - kListRows + 1);
    CHECK(listTopFor(10, 3, 40) == 3);
    CHECK(listTopFor(30, -1, 40) == 40 - kListRows);
    CHECK(listTopFor(5, -1, 4) == 0);
}

static void testKnobLearn() {
    // Default: waits for K5. K1-K4, mod wheel and sustain are never taken as K5.
    ChordRouter r = appRouter();
    KnobLearn k;
    CHECK(r.controls.knobs[0] < 0);
    CHECK(knobWanted(r, k));
    CHECK(knobText(r, k) == "K5: turn it once to learn");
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
    CHECK(knobText(r, k) == "K5 (CC 16, ch 1)");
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
    CHECK(knobText(r, k) == "Learning: turn a knob");
    CHECK(!knobLearnCc(r, k, 2, 123));  // channel mode messages are not knobs
    CHECK(knobLearnCc(r, k, 2, 30));
    CHECK(r.controls.knobs[0] == 30 && r.controls.knobChannel == 2 && k.name.empty());
    CHECK(knobText(r, k) == "CC 30 ch 3");
    knobStartLearn(k);
    CHECK(knobLearnCc(r, k, 0, 8));
    CHECK(knobText(r, k) == "K2 (CC 8, ch 1)");
    // CLEAR: no chord knob, every knob passes through, nothing waits.
    knobClear(r, k);
    CHECK(r.controls.knobs[0] < 0 && !knobWanted(r, k));
    CHECK(knobText(r, k) == "None");
    {
        Sink s;
        r.consume(cc(0, 8, 70), 0, s);
        CHECK(s.msgs.size() == 1);
    }
    CHECK(!knobLearnCc(r, k, 0, 16));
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
    const std::string text = presetText(a);
    CHECK(text.rfind("# MPK225 Chords preset", 0) == 0);
    CHECK(text.find("input=") == std::string::npos && text.find("output=") == std::string::npos &&
          text.find("bypass=") == std::string::npos && text.find("theme=") == std::string::npos);
    // The chord knob and the pads are not part of a preset.
    for (const char* k : {"knobname=", "knobwait=", "knobs=", "knobchannel=", "pads=", "padchannel=", "padcontrols="})
        CHECK(text.find(k) == std::string::npos);
    CHECK(text.find("middlec=") == std::string::npos);  // the middle-C name belongs to the window
    // Saved without the KEY: the same text less the tonic= line, plus a note saying so.
    {
        const std::string keyFree = presetText(a, false);
        const size_t at = text.find("\ntonic=");
        CHECK(at != std::string::npos && presetTextHasKey(text) && !presetTextHasKey(keyFree));
        if (at != std::string::npos) {
            std::string expect = text;
            expect.erase(at, text.find('\n', at + 1) - at);
            expect.insert(expect.find('\n') + 1, "# No KEY: plays in the KEY the window is set to.\n");
            CHECK(keyFree == expect);
        }
        ChordRouter k = appRouter();
        const unsigned keyBefore = k.map.settings().tonic;
        CHECK(applyPresetText(keyFree, k) == 0);
        CHECK(k.map.settings().tonic == keyBefore);
    }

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
    b.controls = a.controls;  // with the same knob, the rest of the setup matches a's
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

    // The settings file remembers the last preset; it is a window line, so loadIni never sees it.
    GuiPrefs p;
    KnobLearn kp;
    const std::string rest = splitGuiIni(saveIni(appRouter()) + guiIni(false, 1, KnobLearn{}, "Ballad in A"), p, kp);
    CHECK(p.preset == "Ballad in A" && rest.find("preset=") == std::string::npos);
    ChordRouter d = appRouter();
    CHECK(loadIni(rest, d) == 0);

    // Files, in a folder of the test's own.
    std::error_code ec;
    const std::filesystem::path top = std::filesystem::temp_directory_path(ec) / "mpk225-chords-gui-test-presets";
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
    CHECK(cs[C_PRESET].value == "(none)" && !cs[C_SAVE].enabled && !cs[C_DELETE].enabled && cs[C_SAVE].label == "SAVE");
    CHECK(cs[C_PRESET_NAME].kind == Kind::Edit && canFocus(cs[C_PRESET_NAME]));
    v.preset = v.presetName = "Ballad in A";
    v.presetNameOk = true;
    cs = controls(v);
    CHECK(cs[C_PRESET].value == "Ballad in A" && cs[C_SAVE].enabled && cs[C_SAVE].label == "SAVE" && !cs[C_DELETE].enabled);
    v.presetExists = true;
    cs = controls(v);
    CHECK(cs[C_SAVE].label == "OVERWRITE" && cs[C_DELETE].enabled && cs[C_DELETE].label == "DELETE" && !cs[C_DELETE].on);
    v.deleteArmed = true;
    cs = controls(v);
    CHECK(cs[C_DELETE].label == "CONFIRM" && cs[C_DELETE].on);
    CHECK(tabNext(cs, C_STRUM, false) == C_PRESET && tabNext(cs, C_PRESET, false) == C_PRESET_NAME &&
          tabNext(cs, C_PRESET_NAME, false) == C_SAVE && tabNext(cs, C_SAVE, false) == C_DELETE);
    CHECK(arrowNext(cs, C_LATCH, 0, 1) == C_SAVE && arrowNext(cs, C_SAVE, 0, -1) == C_LATCH);
    // Grid: SAVE and DELETE line up with ZOOM and HIDE in the title bar; the row is one pitch below LATCH.
    const Rect sv = cs[C_SAVE].r, dl = cs[C_DELETE].r;
    CHECK(sv.x == cs[C_ZOOM].r.x && dl.x == cs[C_HIDE].r.x && sv.y - cs[C_LATCH].r.y == kPitch);
    CHECK(textW("OVERWRITE") <= sv.w - 6 && textW("CONFIRM") <= dl.w - 6);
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
    const std::string text = saveIni(r) + guiIni(true, 2, k);
    CHECK(text.find("theme=light") != std::string::npos && text.find("zoom=2") != std::string::npos);
    GuiPrefs p;
    KnobLearn k2;
    const std::string rest = splitGuiIni(text, p, k2);
    CHECK(rest.find("theme=") == std::string::npos && rest.find("knobwait") == std::string::npos);
    CHECK(p.light && p.themeSet && p.zoom == 2 && p.knobWaitSet);
    CHECK(k2.name == "K5" && !k2.awaitK5);
    ChordRouter r2 = appRouter();
    CHECK(loadIni(rest, r2) == 0);
    finishKnobLoad(r2, k2, p);
    CHECK(r2.controls.knobs[0] == 16 && r2.controls.knobChannel == 0);
    CHECK(knobText(r2, k2) == "K5 (CC 16, ch 1)");
    // Old settings file without the window keys: dark, 1.5x, waits for K5 when no knob is set.
    GuiPrefs p3;
    KnobLearn k3;
    k3.awaitK5 = false;
    ChordRouter r3 = appRouter();
    const std::string old = saveIni(r3);
    const std::string rest3 = splitGuiIni(old, p3, k3);
    CHECK(rest3 == old || rest3 + "\n" == old || rest3 == old + "\n");
    CHECK(loadIni(rest3, r3) == 0);
    finishKnobLoad(r3, k3, p3);
    CHECK(!p3.themeSet && p3.zoom == 1 && k3.awaitK5);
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
    splitGuiIni("zoom=7\ntheme=purple\n", p6, k6);
    CHECK(p6.zoom == 1 && !p6.themeSet);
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

static void testRender() {
    for (int s = 0; s < kDemoCount; ++s)
        for (int t = 0; t < 2; ++t) {
            View v;
            buildDemo(s, t == 1, v);
            Canvas c;
            render(v, c);
            std::set<uint8_t> used(c.px.begin(), c.px.end());
            CHECK(*used.rbegin() < 16);
            CHECK(used.count(R_HEAD) && used.count(R_DISP_BG) && used.count(R_TEXT));
            // Focus ring is drawn (accent pixels just outside the focused control).
            const Control k = controls(v)[static_cast<size_t>(v.focus)];
            CHECK(c.at(k.r.x - 2, k.r.y - 2) == R_ACCENT);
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
        CHECK(pv.sent == noteNamesText(pr.sentNotes, pr.sentCount, pr.middleC) && pv.sent.size() >= 8);
        Canvas pc;
        render(pv, pc);
        bool lit = false;  // some lit text right of "SENT"
        for (int y = 74; y < 83 && !lit; ++y)
            for (int x = 200; x < 300 && !lit; ++x) lit = pc.at(x, y) == R_DISP_ON;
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
    CHECK(v.learning && v.knobText == "Learning: turn a knob");
    buildDemo(0, false, v);
    CHECK(v.knobText == "K5: turn it once to learn");
    CHECK(v.listCursor > 0 && !v.rows[static_cast<size_t>(v.listCursor)].header);
    // Picker choices match the router's current setting.
    ChordRouter r = appRouter();
    for (int ctl : {C_KEY, C_SCALE, C_LAYOUT, C_COLOUR, C_RANGE, C_VOICING, C_FAMILY}) {
        const std::vector<std::string> ch = choicesFor(ctl);
        const int cur = currentChoice(ctl, r);
        CHECK(!ch.empty() && cur >= 0 && cur < static_cast<int>(ch.size()));
    }
    CHECK(choicesFor(C_KEY).size() == 12 && choicesFor(C_SCALE).size() == 12);
    // Lead-to picker: Off plus one choice per scale degree; the list gains a "Lead to" group.
    {
        ChordRouter t = appRouter();
        CHECK(loadIni("mode=smart\ntonic=C\nscale=major\n", t) == 0);
        const std::vector<std::string> ch = choicesFor(C_TARGET, &t);
        CHECK(ch.size() == 8 && ch[0] == "Off" && ch[1] == "I (C)" && ch[6] == "vi (Am)" && ch[7] == "vii\xC2\xB0 (Bdim)");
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
            e7 = e7 || (!row.header && row.name == "E7" && row.numeral == "V7/vi" && row.purpose == "pulls into Am");
            e7b9 = e7b9 || (!row.header && row.numeral == "V7b9/vi" && row.purpose == "pulls into Am");
        }
        CHECK(header && e7 && e7b9 && rows.size() > before.size());
        bool sub = false;
        for (const Row& row : computeRows(t, 10, title))
            sub = sub || (row.numeral == "subV7/vi" && row.purpose == "slides down into Am");
        CHECK(sub);
        bool dim = false;
        for (const Row& row : computeRows(t, 8, title))
            dim = dim || (row.numeral.find("vii\xC2\xB0" "7/vi") == 0 && row.purpose == "steps up into Am");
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
    CHECK(*used.rbegin() < 32 && *used.begin() < 16 && *used.rbegin() >= 16);
}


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
    CHECK(kBuiltinPresetCount >= 200);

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
    for (const BuiltinPreset& b : kBuiltinPresets) {
        ChordRouter a = appRouter();
        applyPresetText(b.text, a);
        sv.push_back({a.map.settings().scale, a.style});
    }
    for (size_t i = 0; i < kBuiltinPresetCount; ++i)
        for (size_t j = i + 1; j < kBuiltinPresetCount; ++j) {
            const std::string why = presetgen::similarity(sigs[i], sigs[j], sv[i] == sv[j]);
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
    // The picker: saved names first, then "<group>: <name>" for every built-in.
    {
        const std::vector<std::string> saved = {"Song1"};
        const std::vector<std::string> items = presetPickerItems(saved);
        CHECK(items.size() == 1 + kBuiltinPresetCount);
        CHECK(builtinAtPickerRow(saved, 0) == nullptr);
        CHECK(builtinAtPickerRow(saved, 1) == &kBuiltinPresets[0]);
        CHECK(items[1] == builtinLabel(kBuiltinPresets[0]));
        CHECK(builtinAtPickerRow(saved, items.size()) == nullptr);
        CHECK(!presetNameOk(items[1]));  // a label can never be a saved name
        CHECK(findBuiltin("no such preset") == nullptr);
    }
}

int main(int argc, char** argv) {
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
    testLayout();
    checkGrid(10);
    checkGrid(20);
    testCentred();
    testFocus();
    testKnobLearn();
    testIni();
    testPresets();
    testBuiltinPresets();
    testPng();
    testRender();
    if (argc > 1) {
        std::string err;
        if (!writeMockups(argv[1], err)) {
            printf("FAIL %s\n", err.c_str());
            ++failures;
        } else {
            printf("mockups written to %s\n", argv[1]);
        }
    }
    if (failures) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("chords gui tests passed\n");
    return 0;
}
