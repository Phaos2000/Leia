// Host tests for the MPK225 Chords window (include/ChordsGui.h): font, palettes, layout, keyboard focus,
// chord knob learn, window settings in the .ini, PNG output and the demo states.
// With a folder argument it also writes the mockups there:
//   test_chords_gui design/chords-gui/mockups
#include "ChordsGui.h"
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
    CHECK(tabNext(cs, C_THEME, true) == C_STRUM);
    CHECK(tabNext(cs, tabNext(cs, C_SCALE, false), true) == C_SCALE);
    // Arrows go to the neighbour on screen.
    CHECK(arrowNext(cs, C_OFF, 1, 0) == C_SMART);
    CHECK(arrowNext(cs, C_SMART, -1, 0) == C_OFF);
    CHECK(arrowNext(cs, C_TILE0 + 4, 1, 0) == C_TILE0 + 5);
    CHECK(arrowNext(cs, C_TILE0, 0, 1) == C_LIST);
    CHECK(arrowNext(cs, C_LIST, 0, 1) == C_RESET_NOTE || arrowNext(cs, C_LIST, 0, 1) == C_RESET_ALL ||
          arrowNext(cs, C_LIST, 0, 1) == C_PANIC || arrowNext(cs, C_LIST, 0, 1) == C_SHORTCUT);
    CHECK(arrowNext(cs, C_STRUM, 1, 0) == C_STRUM);  // nothing further right
    CHECK(arrowNext(cs, C_RESET_NOTE, 0, 1) == C_PADS);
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

static void testIni() {
    // Window keys come out of the text before loadIni sees it, and go back in after saveIni.
    ChordRouter r = appRouter();
    KnobLearn k;
    knobStartLearn(k);
    knobLearnCc(r, k, 0, 16);
    k.name = "K5";
    r.padsEnabled = false;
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
    CHECK(!r2.padsEnabled);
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
        CHECK(pv.sent == noteNamesText(pr.sentNotes, pr.sentCount) && pv.sent.size() >= 8);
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

int main(int argc, char** argv) {
    testFont();
    testPalettes();
    testLayout();
    testFocus();
    testKnobLearn();
    testIni();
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
