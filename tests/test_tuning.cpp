// Tuning tables (include\Tuning.h; D:\000 software projects\MPK225 OpenKlave\.goal\tuning-plan.md, step 1):
// the .scl and .kbm readers on the format's edge cases, the tuningkeys= line, SAVE .SCL's files read back,
// the settings file and presets carrying the table, and the tuned built-in presets.
#include "ChordPresets.h"
#include "Tuning.h"
#include <cmath>
#include <stdio.h>
#include <string>
using namespace mpk225;
using namespace chordsgui;
using namespace tuning;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { ++failures; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static bool closeTo(double a, double b, double e = 1e-3) { return std::fabs(a - b) < e; }
static bool says(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

static void textHelpers() {
    CHECK(formatCents(350.0) == "350");
    CHECK(formatCents(701.955) == "701.955");
    CHECK(formatCents(203.9100) == "203.91");
    CHECK(formatCents(-0.0001) == "0");
    CHECK(formatCents(-12.5) == "-12.5");
    CHECK(sanitizeTuningName("  !Rast\tmaqam  ") == "Rast maqam");
    CHECK(sanitizeTuningName(std::string(60, 'a')).size() == kTuningNameMax);
    // a cut never splits a UTF-8 letter: 47 'a' then "e acute" (2 bytes) keeps 47
    CHECK(sanitizeTuningName(std::string(47, 'a') + "\xC3\xA9").size() == 47);

}

static void keysLine() {
    TuningTable t;
    CHECK(parseTuningKeys("0:0,2:200,4:350,7:701.955", t));
    CHECK(t.mask == 0x95u && closeTo(t.cents[4], 350.0) && closeTo(t.offset(4), -50.0) && closeTo(t.cents[1], 100.0));
    CHECK(tuningKeysText(t) == "0:0,2:200,4:350,7:701.955");
    CHECK(tuningCentsList(t) == "0 200 350 701.955");
    TuningTable u = t;
    u.name = "x";
    CHECK(parseTuningKeys(tuningKeysText(t), u) && u.mask == t.mask);  // the line reads back
    const TuningTable keep = t;
    CHECK(!parseTuningKeys("0:0,4:350,4:351", t) && t == keep);  // a key twice
    CHECK(!parseTuningKeys("0:0,12:1200", t) && t == keep);       // no key 12
    CHECK(!parseTuningKeys("0:0,4:465", t) && t == keep);         // 65 cents from its key
    CHECK(!parseTuningKeys("2:200", t) && t == keep);             // no key 0
    CHECK(!parseTuningKeys("0:5,2:200", t) && t == keep);         // key 0 not at 0
    CHECK(!parseTuningKeys("0:0,2:2x0", t) && t == keep);         // not a number
    CHECK(!parseTuningKeys("0:0,,2:200", t) && t == keep);        // an empty entry
    CHECK(parseTuningKeys("", t) && !t.any());                    // empty: no table
}

static void sclReader() {
    // Comments anywhere, a blank description, cents with and without a fraction, ratios, a bare whole
    // number, text after a value, CR LF line ends.
    SclResult r = parseScl("! test.scl\r\n!\r\n\r\n 5\r\n! the notes\r\n 9/8 a tone\r\n 350.\r\n 3/2\r\n 1050.0\r\n 2\r\n", "test");
    CHECK(r.ok);
    CHECK(r.notes == 5 && r.table.name == "test");  // no description: the file name
    CHECK(r.table.mask == ((1u << 0) | (1u << 2) | (1u << 4) | (1u << 7) | (1u << 11)));
    CHECK(closeTo(r.table.cents[2], 203.910) && closeTo(r.table.cents[4], 350.0) && closeTo(r.table.cents[7], 701.955) &&
          closeTo(r.table.cents[11], 1050.0) && closeTo(r.table.cents[5], 500.0));
    // The description is the first line that is not a comment, even one starting with spaces.
    r = parseScl("   Maqam Rast\n 7\n 200.\n 350.\n 500.\n 700.\n 900.\n 1050.\n 2/1\n", "f");
    CHECK(r.ok && r.table.name == "Maqam Rast" && r.table.mask == 0xAB5u);
    r = parseScl("!only comments\n", "f");
    CHECK(!r.ok && says(r.error, "no scale"));
    r = parseScl("Desc\n", "f");
    CHECK(!r.ok && says(r.error, "before the number"));
    r = parseScl("Desc\n five\n", "f");
    CHECK(!r.ok && says(r.error, "Line 2") && says(r.error, "whole number"));
    r = parseScl("Desc\n 0\n", "f");
    CHECK(!r.ok && says(r.error, "no notes"));
    r = parseScl("Desc\n 13\n", "f");
    CHECK(!r.ok && says(r.error, "at most 12"));
    r = parseScl("Desc\n 3\n 200.\n 2/1\n", "f");
    CHECK(!r.ok && says(r.error, "2 of its 3"));
    r = parseScl("Desc\n 2\n 200.\n 1900.\n", "f");  // a period that is not the octave (Bohlen-Pierce-like)
    CHECK(!r.ok && says(r.error, "Line 4") && says(r.error, "period"));
    r = parseScl("Desc\n 2\n 3/0\n 2/1\n", "f");
    CHECK(!r.ok && says(r.error, "zero"));
    r = parseScl("Desc\n 2\n 3:2\n 2/1\n", "f");
    CHECK(!r.ok && says(r.error, "not a pitch"));
    r = parseScl("Desc\n 2\n -50.\n 2/1\n", "f");
    CHECK(!r.ok && says(r.error, "outside the octave"));
    r = parseScl("Desc\n 3\n 1/1\n 200.\n 2/1\n", "f");  // 1/1 listed again
    CHECK(!r.ok && says(r.error, "outside the octave"));
    r = parseScl("Desc\n 3\n 190.\n 210.\n 2/1\n", "f");  // two notes nearest key 2
    CHECK(!r.ok && says(r.error, "Line 4") && says(r.error, "same key"));
    r = parseScl("Desc\n 2\n 1180.\n 2/1\n", "f");  // nearest key 12, which is the home key
    CHECK(!r.ok && says(r.error, "same key"));
    // Long ratios still read (more digits than a 64-bit number holds).
    r = parseScl("Desc\n 2\n 3000000000000000000000/2000000000000000000000\n 2/1\n", "f");
    CHECK(r.ok && closeTo(r.table.cents[7], 701.955));
    // A note exactly halfway: to the key in the scale, the upper one when both or neither are, the free one
    // when one is taken.
    r = parseScl("Desc\n 2\n 350.\n 2/1\n", "f", 1u << 3);
    CHECK(r.ok && r.table.has(3) && !r.table.has(4));
    r = parseScl("Desc\n 2\n 350.\n 2/1\n", "f", (1u << 3) | (1u << 4));
    CHECK(r.ok && r.table.has(4));
    r = parseScl("Desc\n 2\n 350.\n 2/1\n", "f", 0);
    CHECK(r.ok && r.table.has(4));
    r = parseScl("Desc\n 3\n 350.\n 400.\n 2/1\n", "f", 0);
    CHECK(r.ok && r.table.has(3) && closeTo(r.table.cents[3], 350.0) && closeTo(r.table.cents[4], 400.0));
    r = parseScl("Desc\n 4\n 300.\n 350.\n 400.\n 2/1\n", "f", 0);
    CHECK(!r.ok && says(r.error, "same key"));
    r = parseScl("Desc\n 2\n 1150.\n 2/1\n", "f", 0);  // halfway to the home key: key 11
    CHECK(r.ok && r.table.has(11) && closeTo(r.table.cents[11], 1150.0));
    // A control character in the description becomes a space; a long one is cut.
    r = parseScl(std::string("A\x01") + "B\n 1\n 2/1\n", "f");
    CHECK(r.ok && r.table.name == "A B" && r.table.mask == 1u);
}

static void kbmReader() {
    KbmResult k = parseKbm(kbmText(2, "x"));
    CHECK(k.ok && k.mapSize == 12 && k.first == 0 && k.last == 127 && k.middle == 62 && k.reference == 62 &&
          k.octaveDegree == 12 && closeTo(k.frequency, 293.664768, 1e-5));
    k = parseKbm("! 12-tone\n0\n0\n127\n60\n69\n440.0\n0\n");  // map size 0: linear, no entries
    CHECK(k.ok && k.mapSize == 0);
    k = parseKbm("12\n0\n127\n60\n69\n440.0\n");
    CHECK(!k.ok && says(k.error, "7 opening values"));
    k = parseKbm("12\n0\n128\n60\n69\n440.0\n12\n");
    CHECK(!k.ok && says(k.error, "Line 3") && says(k.error, "0 to 127"));
    k = parseKbm("12\n0\n127\n60\n69\n0\n12\n");
    CHECK(!k.ok && says(k.error, "frequency"));
    k = parseKbm("129\n0\n127\n60\n69\n440.0\n12\n");
    CHECK(!k.ok && says(k.error, "128"));
    k = parseKbm("12\n0\n127\n60\n69\n440.0\n12\n0\nx\n2\n");  // missing entries count as x
    CHECK(!k.ok && says(k.error, "reference note"));             // 69 - 60 = slot 9, missing
    k = parseKbm("12\n0\n127\n60\n69\n440.0\n12\n0\n1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n");
    CHECK(k.ok);
    k = parseKbm("12\n0\n127\n60\n69\n440.0\n12\n0\n1\n2\n3\n4\n5\n6\n7\n8\nX\n10\n11\n");
    CHECK(!k.ok && says(k.error, "silent"));
    k = parseKbm("12\n0\n127\n60\n69\n440.0\n12\n0\n1\ny\n");
    CHECK(!k.ok && says(k.error, "scale degree or x"));
    k = parseKbm("7\n0\n127\n62\n57\n440.0\n7\n0\n1\n2\n3\n4\n5\n6\n");  // reference below the middle note
    CHECK(k.ok);
}

static void savedFilesReadBack() {
    TuningTable t;
    CHECK(parseTuningKeys("0:0,2:150,3:300,5:500,7:700,8:800,10:1000", t));
    t.name = "Maqam Bayati";
    const SclResult r = parseScl(sclText(t, "bayati"), "bayati");
    CHECK(r.ok && r.notes == 12 && r.table.name == "Maqam Bayati" && r.table.mask == 0xFFFu);
    for (unsigned k = 0; k < 12; ++k) CHECK(closeTo(r.table.cents[k], t.cents[k]));
    const SclResult e = parseScl(sclText(TuningTable(), "plain"), "plain");  // no table: 12 equal steps
    CHECK(e.ok && e.table.name == "12 equal steps" && closeTo(e.table.cents[6], 600.0));
    for (unsigned tonic = 0; tonic < 12; ++tonic) {
        const KbmResult k = parseKbm(kbmText(tonic, "k"));
        CHECK(k.ok && k.middle == 60 + tonic && k.reference == k.middle);
    }
    CHECK(closeTo(parseKbm(kbmText(9, "a")).frequency, 440.0, 1e-9));
}

static void settingsAndPresets() {
    ChordRouter r;
    std::string ini = saveIni(r);
    CHECK(!says(ini, "\ntuning=") && !says(ini, "tuningname=") && !says(ini, "tuningkeys="));
    CHECK(parseTuningKeys("0:0,2:200,4:350,7:700", r.tuning));
    r.tuning.name = "Maqam Rast";
    ini = saveIni(r);
    CHECK(!says(ini, "\ntuning=") && says(ini, "\ntuningname=Maqam Rast\n") &&
          says(ini, "\ntuningkeys=0:0,2:200,4:350,7:700\n"));
    ChordRouter b;
    CHECK(loadIni(ini, b) == 0);
    CHECK(b.tuning == r.tuning);
    // Files from before Q252 carry TUNING OFF or SYNTH: the line is understood and changes nothing.
    ChordRouter old;
    CHECK(loadIni("tuning=synth\n" + ini, old) == 0 && old.tuning == r.tuning);
    CHECK(loadIni("tuning=off\n", old) == 0 && old.tuning == r.tuning);
    ChordRouter c;  // a bad tuningkeys= line is one line not understood; the table stays empty
    CHECK(loadIni("tuningname=X\ntuningkeys=0:0,4:470\n", c) == 1 && !c.tuning.any() && c.tuning.name.empty());
    // A preset carries the table; an untuned preset clears the table.
    const std::string p = presetText(r);
    CHECK(says(p, "tuningkeys=") && !says(p, "\ntuning="));
    ChordRouter d;
    CHECK(applyPresetText(p, d) == 0 && d.tuning == r.tuning);
    ChordRouter plain;
    CHECK(applyPresetText(presetText(plain), d) == 0 && !d.tuning.any());
    // STRUM release 2: a preset carries RATE as a note value (strumrate=), not CLOCK IN or TEMPO (the
    // PC's); a preset without strumrate= plays the default 1/128 TRIPLET.
    ChordRouter e;
    e.strumRate = 13;  // 1/16
    e.clockPort = "Leia Clock";
    e.tempo = 96;
    const std::string q = presetText(e);
    CHECK(says(q, "\nstrumrate=1/16\n") && !says(q, "clockin=") && !says(q, "tempo="));
    ChordRouter f;
    f.clockPort = "Other";
    f.tempo = 140;
    CHECK(applyPresetText(q, f) == 0 && f.strumRate == 13 && f.clockPort == "Other" && f.tempo == 140);
    CHECK(applyPresetText("tonic=D\n", f) == 0 && f.strumRate == kNoteValueDefault);
}

static const BuiltinPreset* tunedPreset(const char* name) {
    for (const BuiltinPreset& p : kBuiltinPresets)
        if (std::string(p.name) == name) return &p;
    return nullptr;
}

static void tunedBuiltins() {
    struct Want { const char* name; const char* tuningName; const char* keys; };
    const Want want[] = {
        {"Rast (approx.)", "Maqam Rast", "tuningkeys=0:0,2:200,4:350,5:500,7:700,9:900,11:1050\n"},
        {"Bayati (approx.)", "Maqam Bayati", "tuningkeys=0:0,2:150,3:300,5:500,7:700,8:800,10:1000\n"},
        {"Saba (approx.)", "Maqam Saba", "tuningkeys=0:0,2:150,3:300,4:400,7:700,8:800,10:1000\n"},
    };
    for (const Want& w : want) {
        const BuiltinPreset* p = tunedPreset(w.name);
        CHECK(p != nullptr);
        if (!p) continue;
        CHECK(says(p->text, w.keys));
        CHECK(says(p->description, "Tuning: "));
        ChordRouter r;
        CHECK(applyPresetText(p->text, r) == 0 && r.tuning.name == w.tuningName && r.tuning.any());
    }
    unsigned thaats = 0;
    for (const BuiltinPreset& p : kBuiltinPresets) {
        if (!says(p.text, "thaat, just intonation")) continue;
        ++thaats;
        ChordRouter r;
        CHECK(applyPresetText(p.text, r) == 0 && r.tuning.any() && closeTo(r.tuning.cents[7], 701.955) &&
              says(p.description, "Tuning: "));
        for (unsigned k = 0; k < 12; ++k) CHECK(std::fabs(r.tuning.offset(k)) < kTuningNudgeMax);
    }
    CHECK(thaats >= 6);
}

int main() {
    textHelpers();
    keysLine();
    sclReader();
    {
        const SclResult r = parseScl("Inline comments and cents\n3\n5/4!comment\n701.955c\n2/1\n", "compatibility");
        CHECK(r.ok && r.notes == 3 && closeTo(r.table.cents[4], 386.3137, 0.001) && closeTo(r.table.cents[7], 701.955));
        CHECK(parseScl("Uppercase cents\n2\n701.955C!comment\n2/1\n", "compatibility").ok);
        CHECK(!parseScl("Bad suffix\n2\n701.955xyz\n2/1\n", "invalid").ok);
        CHECK(!parseScl("Bad ratio\n2\n5/0!comment\n2/1\n", "invalid").ok);
    }
    kbmReader();
    savedFilesReadBack();
    settingsAndPresets();
    tunedBuiltins();
    if (failures) {
        printf("FAIL test_tuning: %d\n", failures);
        return 1;
    }
    printf("test_tuning: all passed\n");
    return 0;
}
