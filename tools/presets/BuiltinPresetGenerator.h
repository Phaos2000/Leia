// Built-in preset library for Leia, made by rule from our own chord engine.
// Every preset is a list of settings (scale, colour, voicing, range, LEAD TO, FREE family and shape,
// bass, chosen chords per scale step) with no key: it plays in whatever KEY the app is set to.
// The rules, the "too similar" test, the moods and the sources for every style are in
// docs\PRESET_LIBRARY.md. The tests run generate() and fail when include\BuiltinPresets.h differs
// from what it makes; `test_chords_gui --write-presets include\BuiltinPresets.h` writes it again.
// Deterministic: no clock, no random numbers, no files read.
#pragma once

#include <stdint.h>
#include <cmath>
#include <initializer_list>
#include <string>
#include <vector>

#include "../../include/ChordPresets.h"

namespace chordsgui {
namespace presetgen {

struct Spec {
    std::string group;                 // picker group ("Jazz", "Dream pop" ...)
    std::string name;                  // at most kPresetNameMax characters, a valid preset name
    std::string tradition;             // first sentence of the description
    std::string settings;              // "key=value key=value", applied on top of kBase
    std::vector<std::string> choices;  // "step:type:offset" = choiceN line (semitones above the home note)
    std::string extra;                 // a last sentence for the description, or ""
    std::string tuningName;            // the tuning table's name (tuningname=), or "" for 12 equal steps
    std::string tuningKeys;            // the table, as tuningkeys= ("0:0,2:200,4:350 ..."), or ""
};

struct Preset {
    std::string name, group, mood, description, text;
};

using Signature = std::vector<std::vector<uint8_t>>;  // notes sent by input keys 60..71, tonic C

struct Result {
    std::vector<Preset> presets;
    std::vector<std::string> errors;  // a spec the engine cannot play as written
    std::vector<std::string> merged;  // "<dropped> = <kept>: <reason>"
};

// Every setting a preset sets. A built-in writes all of them, so nothing from the last preset stays.
inline const char* const kBase =
    "mode=smart scale=major colour=7ths voicing=smooth range=spice target=off family=major shape=0 "
    "snap=off layout=chromatic bass=off latch=off strum=off strumdirection=up strumlength=ring";

inline std::vector<std::string> words(const std::string& s) {
    std::vector<std::string> out;
    size_t a = 0;
    while (a < s.size()) {
        while (a < s.size() && s[a] == ' ') ++a;
        size_t b = a;
        while (b < s.size() && s[b] != ' ') ++b;
        if (b > a) out.push_back(s.substr(a, b - a));
        a = b;
    }
    return out;
}

inline std::string settingOf(const Spec& sp, const std::string& key) {
    std::string v;
    for (const std::string& w : words(std::string(kBase) + " " + sp.settings)) {
        const size_t eq = w.find('=');
        if (eq != std::string::npos && w.substr(0, eq) == key) v = w.substr(eq + 1);
    }
    return v;
}

// ---- words used in names and descriptions -----------------------------------------------------------
inline std::string scaleName(const std::string& w) {
    if (w == "dorian") return "Dorian";
    if (w == "phrygian") return "Phrygian";
    if (w == "lydian") return "Lydian";
    if (w == "mixolydian") return "Mixolydian";
    if (w == "locrian") return "Locrian";
    if (w == "harmonic-minor") return "harmonic minor";
    if (w == "melodic-minor") return "melodic minor";
    if (w == "major-pentatonic") return "major pentatonic";
    if (w == "minor-pentatonic") return "minor pentatonic";
    return w;  // major, minor, chromatic
}
// voicingName and colourName are for preset names (the preset audit, .goal\preset-audit.md section 5): the
// words on screen, shortened to fit kPresetNameMax letters ('/' cannot be in a name). voicingPhrase is for
// descriptions.
inline std::string voicingName(const std::string& w) {
    if (w == "drop2") return "drop 2";
    if (w == "open") return "drop 2&4";
    if (w == "smooth") return "voice-led";
    return w;
}
inline std::string colourName(const std::string& c) { return c == "lush" ? std::string("11&13") : c; }
inline std::string voicingPhrase(const std::string& w) {
    if (w == "drop2") return "drop-2";
    if (w == "open") return "drop-2-and-4";
    if (w == "smooth") return "voice-leading";
    return w;
}
inline std::string cap(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}
// A chord type as it may appear in a preset name ('/' is not allowed there).
inline std::string typeNameForTitle(const std::string& t) {
    if (t == "6/9") return "six-nine";
    if (t == "m6/9") return "minor six-nine";
    if (t == "6/9#11") return "six-nine #11";
    return t;
}
inline const char* colourPhrase(const std::string& c) {
    if (c == "triads") return "three-note chords";
    if (c == "7ths") return "seventh chords";
    if (c == "9ths") return "ninth chords";
    return "11th and 13th chords";
}
inline const char* const kStepNames[12] = {"1", "b2", "2", "b3", "3", "4", "#4", "5", "b6", "6", "b7", "7"};

inline std::string choicePhrase(const std::string& c) {
    const size_t a = c.find(':'), b = c.rfind(':');
    const unsigned step = static_cast<unsigned>(std::stoul(c.substr(0, a)));
    const std::string type = c.substr(a + 1, b - a - 1);
    const unsigned off = static_cast<unsigned>(std::stoul(c.substr(b + 1)));
    std::string s = type + " on " + kStepNames[step % 12u];
    const unsigned bassAboveRoot = (12u - off) % 12u;
    if (bassAboveRoot == 3) s += " over its minor 3rd";
    else if (bassAboveRoot == 4) s += " over its 3rd";
    else if (bassAboveRoot == 7) s += " over its 5th";
    else if (bassAboveRoot == 10) s += " over its 7th";
    else if (bassAboveRoot != 0) s += " over a note " + std::to_string(bassAboveRoot) + " semitones above its root";
    return s;
}

inline std::string describe(const Spec& sp) {
    std::string d = sp.tradition;
    const std::string mode = settingOf(sp, "mode"), scale = scaleName(settingOf(sp, "scale"));
    const std::string voicing = voicingPhrase(settingOf(sp, "voicing"));
    if (mode == "free") {
        const ChordType t = ChordFamilies::shape([&] {
            ChordFamily f = ChordFamily::Major;
            tryParseFamily(settingOf(sp, "family"), f);
            return f;
        }(), static_cast<unsigned>(std::stoul(settingOf(sp, "shape"))));
        d += " Every key plays a " + std::string(kChords[static_cast<unsigned>(t)].name) + " chord";
        if (settingOf(sp, "snap") == "on") d += ", moved onto the " + scale + " scale";
        d += "; " + voicing + " voicing.";
    } else {
        d += " " + cap(scale) + " scale, " + colourPhrase(settingOf(sp, "colour")) + ", " + voicing + " voicing.";
        const std::string range = settingOf(sp, "range");
        if (range == "in-key") d += " Keys outside the scale play the nearest scale chord.";
        else if (range == "spice") d += " Keys outside the scale play chromatic chords: passing and borrowed.";
        else d += " Every chord type is offered on every key.";
        const std::string target = settingOf(sp, "target");
        if (target != "off") d += " Passing chords lead to the chord on scale step " + target + ".";
        if (!sp.choices.empty()) {
            d += " Chosen chords:";
            for (size_t i = 0; i < sp.choices.size(); ++i) d += (i ? ", " : " ") + choicePhrase(sp.choices[i]);
            d += ".";
        }
    }
    if (settingOf(sp, "bass") == "on") d += " Low bass note added.";
    if (settingOf(sp, "layout") == "degrees") d += " White keys play the scale steps.";
    if (settingOf(sp, "strum") == "on") d += " Strummed.";
    if (!sp.tuningKeys.empty()) {
        tuning::TuningTable t;
        if (tuning::parseTuningKeys(sp.tuningKeys, t)) {
            std::string cents;
            for (unsigned k = 0; k < 12; ++k)
                if (t.has(k)) cents += (cents.empty() ? "" : " ") + std::to_string(std::lround(t.cents[k]));
            d += " Tuning: " + sp.tuningName + ", " + cents +
                 " cents (SAVE .SCL writes it for your instrument, which then plays it exactly).";
        }
    }
    if (!sp.extra.empty()) d += " " + sp.extra;
    return d;
}

// The tuningkeys= value for the given keys in just intonation (5-limit ratios; Hindustani 12 notes,
// docs\PRESET_LIBRARY.md and .goal\tuning-plan.md section 6).
inline std::string justKeys(std::initializer_list<unsigned> keys) {
    static const double kRatio[12] = {1.0,       16.0 / 15, 9.0 / 8, 6.0 / 5, 5.0 / 4, 4.0 / 3,
                                      45.0 / 32, 3.0 / 2,   8.0 / 5, 5.0 / 3, 9.0 / 5, 15.0 / 8};
    std::string o;
    for (unsigned k : keys)
        o += (o.empty() ? "" : ",") + std::to_string(k) + ":" + tuning::formatCents(1200.0 * std::log2(kRatio[k % 12u]));
    return o;
}

// ---- the catalogue ------------------------------------------------------------------------------------
inline std::vector<Spec> catalogue() {
    std::vector<Spec> v;
    auto add = [&](const char* group, const std::string& name, const char* tradition, const std::string& set,
                   std::vector<std::string> choices = {}) {
        v.push_back(Spec{group, name, tradition, set, std::move(choices)});
    };
    const char* const tJazz = "Jazz: chords built on the scale, with passing chords on the other keys.";
    const char* const tPlane =
        "Jazz planing: one chord shape moved to every key, as in modal jazz and impressionist harmony.";
    const char* const tGospel = "Gospel: church piano colour with a low bass note and passing chords.";
    const char* const tSad = "Melancholy: minor-key chords, spread voicings, nothing from outside the scale.";
    const char* const tDream = "Dream pop: spread, ringing chords in the spirit of 1980s and 1990s dream pop.";
    const char* const tHymn = "Hymn and chorale: plain church harmony in close parts.";
    const char* const tChant = "Plainchant and organum: church modes, parallel fifths and fourths.";
    const char* const tByz =
        "Byzantine chant, approximated: the tradition uses intervals that 12-note equal temperament does not have.";
    const char* const tMaqam =
        "Arabic maqam, approximated: maqam is melody with quarter tones, so these chords only suggest it.";
    const char* const tRaga =
        "Hindustani thaat over a Sa-Pa drone: raga is melodic, so the chords are a drone and colour; the "
        "tuning table gives the thaat's notes in just intonation.";
    const char* const tMaqamTuned =
        "Arabic maqam with its neutral steps, which 12 equal keys cannot play: the tuning table carries "
        "them for the synth, and the chords only suggest the melody.";
    const char* const tGamelan =
        "Javanese gamelan, approximated: slendro and pelog are not tuned to 12 equal steps.";
    const char* const tJapan = "Japanese pentatonic pitch set in twelve equal steps, harmonized with open chords.";
    const char* const tFlamenco = "Flamenco: Phrygian dominant harmony in twelve equal steps.";
    const char* const tKlez = "Klezmer and synagogue prayer modes, approximated.";
    const char* const tEthiopia = "Ethiopian tizita major, approximated as a major pentatonic scale.";
    const char* const tHighlife = "West African highlife: bright major triads and sevenths.";
    const char* const tBossa = "Bossa nova: rootless jazz chords over a low bass note.";
    const char* const tCeltic = "Celtic folk: modal triads and drone fifths.";

    // The library as the preset audit kept it (.goal\preset-audit.md section 5, Q213 = A): 10 groups. Each
    // grid group lists only the combinations that carry its sound; any other combination is three boxes
    // away. Name form: scale, extensions, voicing, then ", bass" (colourName, voicingName). Names of cut and
    // renamed presets still load their nearest kept preset: kBuiltinOldNames in include\ChordPresets.h.
    // A few specs below are kept only because they merge into an earlier preset (generate() names them
    // in its "Also:" line); they are marked "merges".
    struct Grid { const char* scale; const char* colour; const char* voicing; };
    auto gridName = [](const Grid& g) {
        return cap(scaleName(g.scale)) + " " + colourName(g.colour) + ", " + voicingName(g.voicing);
    };
    auto gridSet = [](const Grid& g) {
        return std::string("scale=") + g.scale + " colour=" + g.colour + " voicing=" + g.voicing;
    };

    // 5.1 Jazz: one rootless 9ths voicing per scale, a second voicing for five of them, and the LEAD TO and
    // substitution presets.
    const Grid jazz[] = {{"major", "9ths", "rootless"},         {"major", "lush", "drop2"},
                         {"dorian", "9ths", "rootless"},        {"dorian", "lush", "open"},
                         {"mixolydian", "9ths", "rootless"},    {"mixolydian", "lush", "smooth"},
                         {"lydian", "9ths", "open"},            {"lydian", "lush", "rootless"},
                         {"melodic-minor", "9ths", "rootless"}, {"melodic-minor", "lush", "drop2"},
                         {"minor", "9ths", "rootless"}};
    for (const Grid& g : jazz) add("Jazz", gridName(g), tJazz, gridSet(g));
    add("Jazz", "Backdoor and tritone subs", tJazz, "colour=lush voicing=smooth target=1",
        {"5:m11:0", "1:7:0", "6:7:8"});
    add("Jazz", "Tritone subs to I, rootless", tJazz, "colour=9ths voicing=rootless target=1",
        {"1:7:0", "6:7:8"});  // merges
    add("Jazz", "ii-V to ii, rootless", tJazz, "colour=9ths voicing=rootless target=2", {"9:7b9:0"});
    add("Jazz", "Lead to IV, 9ths, drop 2", tJazz, "colour=9ths voicing=drop2 target=4", {"0:9:0"});
    add("Jazz", "Lead to vi, minor turn", tJazz, "colour=9ths voicing=smooth target=6", {"4:7b9:0"});

    // 5.2 Planing: one chord shape moved to every key (FREE); SCALE cannot set these, so they have a group.
    struct Plane { const char* family; unsigned shape; const char* voicing; };
    const Plane planes[] = {
        {"major", 1, "smooth"},      {"major", 2, "open"},        {"major", 3, "wide"},
        {"minor", 1, "drop2"},       {"minor", 2, "smooth"},      {"minor", 3, "open"},
        {"dominant", 1, "rootless"}, {"dominant", 2, "rootless"} /* merges */, {"altered", 1, "close"},
        {"sus", 3, "open"},          {"sus", 7, "rootless"},      {"sixths", 4, "open"},
        {"quartal", 1, "open"}};
    for (const Plane& p : planes) {
        ChordFamily f = ChordFamily::Major;
        tryParseFamily(p.family, f);
        const std::string type = kChords[static_cast<unsigned>(ChordFamilies::shape(f, p.shape))].name;
        add("Planing", "Parallel " + typeNameForTitle(type) + ", " + voicingName(p.voicing), tPlane,
            std::string("mode=free family=") + p.family + " shape=" + std::to_string(p.shape) +
                " voicing=" + p.voicing);
    }

    // 5.3 Gospel. With BASS on, voice leading plays close chords, so the major 7ths preset says close and
    // is set to close.
    const Grid gospel[] = {{"major", "7ths", "close"},      {"major", "9ths", "open"},  {"major", "9ths", "drop2"},
                           {"major", "lush", "open"},       {"mixolydian", "9ths", "open"},
                           {"minor", "9ths", "open"},       {"dorian", "9ths", "open"},
                           {"dorian", "lush", "open"}};
    for (const Grid& g : gospel)
        add("Gospel", "Gospel " + scaleName(g.scale) + " " + colourName(g.colour) + ", " + voicingName(g.voicing),
            tGospel, "bass=on " + gridSet(g));
    add("Gospel", "Gospel major 11&13, drop 2", tGospel, "bass=on scale=major colour=lush voicing=drop2");  // merges
    add("Gospel", "Gospel minor 9ths, wide", tGospel, "bass=on scale=minor colour=9ths voicing=wide");
    add("Gospel", "Gospel passing dim to ii", tGospel, "bass=on colour=7ths voicing=smooth target=2", {"1:dim7:0"});
    add("Gospel", "Gospel walk-up to IV", tGospel, "bass=on colour=7ths voicing=smooth target=4", {"4:7:8"});
    add("Gospel", "Gospel 2-5-1 to V", tGospel, "bass=on colour=9ths voicing=open target=5", {"2:9:0"});
    add("Gospel", "Sunday six-nine, wide", tGospel, "bass=on colour=lush voicing=wide", {"0:6/9:0"});

    // 5.4 Bossa nova: the Jazz rootless voicing over a low bass note.
    for (const char* s : {"major", "dorian", "minor", "melodic-minor"})
        for (const char* col : {"9ths", "lush"})
            add("Bossa", "Bossa " + scaleName(s) + " " + colourName(col), tBossa,
                std::string("bass=on voicing=rootless scale=") + s + " colour=" + col);
    add("Bossa", "Bossa tritone subs, 11&13", tBossa, "bass=on voicing=rootless colour=lush target=1",
        {"1:7:0", "6:7:8"});

    // 5.5 Melancholy: per scale one triad, one 7ths and one 9ths preset in different voicings (Phrygian
    // keeps two triad presets instead of its harsh 9ths).
    const Grid sad[] = {{"minor", "triads", "wide"},           {"minor", "7ths", "open"},
                        {"minor", "9ths", "smooth"},           {"dorian", "triads", "open"},
                        {"dorian", "7ths", "smooth"},          {"dorian", "9ths", "wide"},
                        {"phrygian", "triads", "smooth"},      {"phrygian", "triads", "wide"},
                        {"phrygian", "7ths", "open"},          {"harmonic-minor", "triads", "wide"},
                        {"harmonic-minor", "7ths", "open"},    {"harmonic-minor", "9ths", "smooth"},
                        {"minor-pentatonic", "triads", "wide"}, {"minor-pentatonic", "7ths", "open"},
                        {"minor-pentatonic", "9ths", "smooth"}};
    for (const Grid& g : sad) add("Melancholy", gridName(g), tSad, "range=in-key " + gridSet(g));

    // 5.6 Dream pop (Q209 names): every preset with a chosen colour chord, plus five plain wide ones.
    struct Dream { const char* scale; const char* colour; const char* voicing; bool bass; const char* choice; };
    const Dream dreams[] = {
        {"lydian", "lush", "wide", false, "0:maj7#11:0"},
        {"lydian", "9ths", "wide", false, nullptr},
        {"major", "lush", "open", false, "0:maj7sus2:0"},
        {"major", "9ths", "open", false, "0:add9:0"},
        {"major", "9ths", "wide", false, "0:sus4add9:0"},
        {"mixolydian", "9ths", "wide", false, nullptr},
        {"mixolydian", "lush", "open", false, "0:add9:0"},
        {"mixolydian", "lush", "wide", false, nullptr},
        {"lydian", "9ths", "wide", true, "0:add9:0"},
        {"lydian", "lush", "open", true, "0:6/9#11:0"},
        {"major", "9ths", "open", true, "0:sus2:0"},
        {"dorian", "lush", "wide", true, nullptr},
        {"dorian", "9ths", "wide", true, nullptr},
        {"minor", "lush", "wide", true, "0:madd9:0"},
        {"minor", "9ths", "open", true, "0:madd9:0"}};
    for (const Dream& d : dreams) {
        std::vector<std::string> ch;
        if (d.choice) ch.push_back(d.choice);
        add("Dream pop", gridName(Grid{d.scale, d.colour, d.voicing}) + (d.bass ? ", bass" : ""), tDream,
            "range=in-key " + gridSet(Grid{d.scale, d.colour, d.voicing}) + (d.bass ? " bass=on" : ""), ch);
    }

    // 5.7 Hymn & chant: hymn and chorale, plainchant and organum, and the Byzantine ison.
    const char* const kHymnChant = "Hymn & chant";
    add(kHymnChant, "Hymn, major, close", tHymn, "bass=on colour=triads voicing=close");
    add(kHymnChant, "Hymn, major, smooth", tHymn, "bass=on colour=triads voicing=smooth");  // merges
    add(kHymnChant, "Hymn, minor, close", tHymn, "bass=on scale=minor colour=triads voicing=close");
    add(kHymnChant, "Chorale, harmonic minor", tHymn, "bass=on scale=harmonic-minor colour=triads voicing=close");
    add(kHymnChant, "Chorale, harmonic minor, smooth", tHymn,
        "bass=on scale=harmonic-minor colour=triads voicing=smooth");  // merges
    add(kHymnChant, "Amen cadence, drop 2&4", tHymn, "bass=on colour=triads voicing=open");
    v.back().extra = "Also: maqam Ajam on a piano.";
    add(kHymnChant, "Chorale, V of V", tHymn, "bass=on colour=triads voicing=close target=5", {"2:7:0", "6:7:8"});
    add(kHymnChant, "Chorale 7ths, close", tHymn, "bass=on colour=7ths voicing=close");  // merges
    add(kHymnChant, "Chorale 7ths, minor, close", tHymn, "bass=on scale=harmonic-minor colour=7ths voicing=close");
    for (const char* s : {"dorian", "phrygian", "mixolydian" /* merges */})
        add(kHymnChant, "Organum fifths, " + scaleName(s), tChant,
            std::string("mode=free family=quartal shape=0 snap=on voicing=close scale=") + s);
    for (const char* s : {"dorian", "phrygian", "lydian", "mixolydian"})
        add(kHymnChant, "Chant, " + scaleName(s) + " triads", tChant,
            std::string("range=in-key bass=on colour=triads voicing=close scale=") + s);
    add(kHymnChant, "Quartal organum, Dorian", tChant,
        "mode=free family=quartal shape=1 snap=on voicing=close scale=dorian");
    add(kHymnChant, "Quartal organum, Phrygian", tChant,
        "mode=free family=quartal shape=1 snap=on voicing=close scale=phrygian");
    add(kHymnChant, "Ison-like fifths (approx.)", tByz,
        "range=in-key scale=dorian colour=triads voicing=wide bass=on", {"0:5:0", "3:5:0", "5:5:0", "7:5:0", "10:5:0"});

    add(kHymnChant, "Byzantine chromatic (approx.)", "Byzantine chromatic pitch set in twelve equal steps, not the complete chant practice.", "scale=phrygian-dominant colour=7ths voicing=open bass=on",
        {"0:7:0"});

    // 5.8 Maqam, klezmer, flamenco (one group each, Q248): on a piano they share Phrygian with a major
    // home chord.
    const char* const kNearEast = "Maqam";
    add(kNearEast, "Hijaz (approx.)", "Hijaz: the corresponding twelve-tone pitch set, with chords suggesting the melodic tradition.", "bass=on scale=phrygian-dominant colour=triads voicing=close", {"0:maj:0"});
    v.back().extra = "Also: Freygish (klezmer).";  // Freygish = Hijaz on a piano; Freygish, wide cut (Q224)
    // Tuned maqam (tuning-plan.md section 6, two sources each): the neutral 3rd or 2nd is in the table.
    add(kNearEast, "Rast (approx.)", tMaqamTuned, "range=in-key bass=on scale=major colour=triads voicing=close");
    v.back().tuningName = "Maqam Rast";
    v.back().tuningKeys = "0:0,2:200,4:350,5:500,7:700,9:900,11:1050";
    add(kNearEast, "Bayati (approx.)", tMaqamTuned, "range=in-key bass=on scale=minor colour=triads voicing=close");
    v.back().tuningName = "Maqam Bayati";
    v.back().tuningKeys = "0:0,2:150,3:300,5:500,7:700,8:800,10:1000";
    add(kNearEast, "Saba (approx.)", tMaqamTuned, "range=in-key bass=on scale=minor colour=triads voicing=close");
    v.back().tuningName = "Maqam Saba";
    v.back().tuningKeys = "0:0,2:150,3:300,4:400,7:700,8:800,10:1000";
    v.back().extra = "Saba's 4th, 400 cents, is on the key below the minor scale's 4th; the chords keep the scale's 4th.";
    add(kNearEast, "Nahawand (approx.)", tMaqam, "bass=on scale=harmonic-minor colour=7ths voicing=drop2");
    add(kNearEast, "Kurd (approx.)", tMaqam, "bass=on scale=phrygian colour=7ths voicing=close");
    // Klezmer: Freygish (I major over Phrygian) is Hijaz on a piano, so Hijaz names it. The others use wide
    // triads over a low bass, with the chords each prayer mode is known for: Mi sheberakh (Ukrainian Dorian,
    // raised 4th) = II7 and II7 over its 3rd on the raised 4th, Adonai malakh = I7, Magen avot = a major V.
    add("Klezmer", "Mi sheberakh (approx.)", "Klezmer: the Ukrainian Dorian pitch set with its raised fourth.", "bass=on scale=ukrainian-dorian colour=7ths voicing=wide",
        {"2:7:0", "6:7:8"});
    add("Klezmer", "Adonai malakh (approx.)", tKlez, "bass=on scale=mixolydian colour=triads voicing=wide",
        {"0:7:0"});
    add("Klezmer", "Magen avot (approx.)", tKlez, "bass=on scale=minor colour=triads voicing=wide", {"7:maj:0"});
    add("Flamenco", "Andalusian cadence, triads", tFlamenco,
        "scale=phrygian-dominant colour=triads voicing=close strum=on", {"0:maj:0"});
    add("Flamenco", "Andalusian cadence, bass", tFlamenco, "scale=phrygian-dominant colour=triads voicing=open bass=on",
        {"0:maj:0"});
    add("Flamenco", "Phrygian dominant 7ths", tFlamenco, "scale=phrygian-dominant colour=7ths voicing=smooth", {"0:7:0"});
    add("Flamenco", "Flamenco 7b9, drop 2", tFlamenco, "scale=phrygian-dominant colour=9ths voicing=drop2 target=4",
        {"0:7b9:0"});

    // 5.9 Raga, gamelan, Japan (one group each, Q248): raga thaats over a Sa-Pa drone (bass plus an open fifth on the home note), gamelan, Japan.
    // Each thaat's tuning: its seven swaras in just intonation (tuning-plan.md section 7).
    struct Thaat { const char* name; const char* scale; std::string keys; };
    const Thaat thaats[] = {{"Kalyan", "lydian", justKeys({0, 2, 4, 6, 7, 9, 11})},
                            {"Bilaval", "major", justKeys({0, 2, 4, 5, 7, 9, 11})},
                            {"Khamaj", "mixolydian", justKeys({0, 2, 4, 5, 7, 9, 10})},
                            {"Kafi", "dorian", justKeys({0, 2, 3, 5, 7, 9, 10})},
                            {"Asavari", "minor", justKeys({0, 2, 3, 5, 7, 8, 10})},
                            {"Bhairavi", "phrygian", justKeys({0, 1, 3, 5, 7, 8, 10})}};
    for (const Thaat& t : thaats) {
        add("Raga", std::string(t.name) + " thaat, Sa-Pa drone", tRaga,
            std::string("range=in-key colour=triads voicing=open bass=on scale=") + t.scale, {"0:5:0"});
        v.back().tuningName = std::string(t.name) + " thaat, just intonation";
        v.back().tuningKeys = t.keys;
    }
    add("Gamelan", "Slendro-like, drop 2&4 (approx.)", tGamelan,
        "range=in-key scale=slendro colour=triads voicing=open");
    add("Gamelan", "Slendro-like, white keys", tGamelan,
        "range=in-key scale=slendro colour=triads voicing=open layout=degrees");
    add("Gamelan", "Pelog-like fifths (approx.)", tGamelan,
        "mode=free family=quartal shape=0 snap=on scale=phrygian voicing=wide");
    add("Gamelan", "Gamelan quartal shimmer", tGamelan,
        "mode=free family=quartal shape=1 snap=on scale=major-pentatonic voicing=wide");
    add("Japan", "Japanese In (approx.)", tJapan, std::string("range=in-key scale=") + kScaleWords[static_cast<unsigned>(ScaleMode::JapaneseIn)] + " colour=triads voicing=open",
        {"0:sus4:0", "1:maj:0", "5:sus2:0", "7:sus4b5:0", "8:add4no5:0"});
    add("Japan", "Hirajoshi (approx.)", tJapan, std::string("range=in-key scale=") + kScaleWords[static_cast<unsigned>(ScaleMode::Hirajoshi)] + " colour=triads voicing=wide",
        {"0:madd9:0", "2:sus4b5:0", "3:add4no5:0", "7:sus4:0", "8:maj7:0"});
    add("Japan", "Japanese Yo (approx.)", tJapan, std::string("range=in-key scale=") + kScaleWords[static_cast<unsigned>(ScaleMode::JapaneseYo)] + " colour=triads voicing=open",
        {"0:sus4add9:0", "2:sus4:0", "5:sus2:0", "7:sus4:0", "9:quartal:0"});

    // 5.10 Celtic, highlife, Ethiopian (one group each, Q248).
    for (const char* s : {"dorian", "mixolydian", "major", "minor"})
        add("Celtic", "Celtic " + scaleName(s) + " triads, wide", tCeltic,
            std::string("range=in-key bass=on colour=triads voicing=wide scale=") + s);
    for (const char* s : {"dorian", "mixolydian"})  // merge into Organum fifths, Dorian
        add("Celtic", "Celtic fifths, " + scaleName(s), tCeltic,
            std::string("mode=free family=quartal shape=0 snap=on voicing=open scale=") + s);
    add("Highlife", "Highlife triads, close", tHighlife, "range=in-key colour=triads voicing=close strum=on");
    add("Highlife", "Highlife 7ths, drop 2&4", tHighlife, "range=in-key colour=7ths voicing=open");
    add("Highlife", "Highlife, Mixolydian triads", tHighlife,
        "range=in-key scale=mixolydian colour=triads voicing=close");
    add("Ethiopian", "Tizita major (approx.)", tEthiopia,
        "range=in-key scale=major-pentatonic colour=triads voicing=open bass=on", {"0:add9:0"});
    add("Sacred", "Messiaen resonance", "Olivier Messiaen: the six-note chord of resonance, transposed intact to each key. Mode 3 provides the scale reference.", std::string("mode=free scale=messiaen-3 snap=off voicing=original family=") + kFamilyWords[static_cast<unsigned>(ChordFamilies::familyOf(ChordType::Resonance))] + " shape=" + std::to_string(ChordFamilies::indexInFamily(ChordType::Resonance)));
    add("Sacred", "Messiaen mode 5 fourths", "Olivier Messiaen: the six-note chord in fourths, associated with mode 5.", "scale=messiaen-5 colour=lush range=anything voicing=open", {"0:fourths6:0"});
    add("Gospel", "Gospel 7-3-6", "Gospel: half-diminished seven to dominant three to minor six. Play Bm7b5, E7, Am7 in C.", "scale=major colour=triads range=anything voicing=original bass=on", {"11:m7b5:0","4:7:0","9:m7:0"});
    add("Gospel", "Gospel 3-6-2-5-1", "Gospel turnaround: minor three, dominant six, minor two, dominant five and major home. Play Em7, A7, Dm7, G7, Cmaj7 in C.", "scale=major colour=7ths range=anything voicing=wide bass=on", {"4:m7:0","9:7:0","2:m7:0","7:7:0","0:maj7:0"});
    // M75 standard preset additions. Progressions are played by the user, not sequenced.
    add("Blues", "12-bar blues", "Blues: dominant sevenths on I, IV and V. Play the twelve-bar form with these keys.", "scale=blues colour=7ths voicing=close range=anything", {"0:7:0","5:7:0","7:7:0"});
    add("Pop", "Pop four chords", "Pop harmony: play I-V-vi-IV, vi-IV-I-V or the 1950s I-vi-IV-V progression.", "colour=triads voicing=close range=in-key", {"0:maj:0","7:maj:0","9:min:0","5:maj:0"});
    add("Classical", "Picardy third", "Classical harmony: a minor-key palette with a major home chord for the final cadence.", "scale=minor colour=triads voicing=close range=anything", {"0:maj:0"});
    add("Modal", "Locrian", "Locrian modal harmony, including the diminished home chord.", "scale=locrian colour=triads voicing=close range=in-key");
    add("Modal", "Major pentatonic", "Five-note major pentatonic harmony.", "scale=major-pentatonic colour=triads voicing=close range=in-key");
    add("Pop", "Royal Road", "Japanese pop harmony: play IVmaj7-V7-iii7-vi7.", "colour=7ths voicing=smooth range=anything", {"5:maj7:0","7:7:0","4:m7:0","9:m7:0"});
    add("Film", "Chromatic mediants", "Film harmony: major chords on the home note and its major-third-related roots.", "colour=triads voicing=wide range=anything", {"0:maj:0","4:maj:0","8:maj:0"});
    add("Jazz", "Coltrane changes", "Jazz harmony inspired by Coltrane: major-key centres a major third apart, approached by their dominants.", "colour=7ths voicing=smooth range=anything", {"0:maj7:0","3:7:0","8:maj7:0","11:7:0","4:maj7:0","7:7:0"});
    add("Jazz", "Lydian dominant", "Jazz harmony with a raised fourth and minor seventh.", "scale=lydian-dominant colour=9ths voicing=drop2 range=in-key");
    add("Modal", "Harmonic major", "Major-scale harmony coloured by the lowered sixth.", "scale=harmonic-major colour=7ths voicing=smooth range=in-key");
    add("Modal", "Hungarian minor", "Minor-scale harmony with raised fourth and seventh.", "scale=hungarian-minor colour=7ths voicing=wide range=in-key");
    add("Modal", "Double harmonic", "Double harmonic major, with its two augmented-second intervals.", "scale=double-harmonic colour=triads voicing=close range=in-key");
    add("Modal", "Okinawan", "Harmony using the Okinawan five-note pitch set.", "scale=okinawan colour=triads voicing=open range=in-key");
    add("Planing", "Whole-tone augmented planing", "Impressionist colour: parallel augmented chords on whole-tone roots.", "mode=free family=dim shape=1 snap=on scale=whole-tone voicing=close");
    add("Sacred", "Fauxbourdon 6-3", "Renaissance-inspired fauxbourdon: first-inversion consonant triads, with an open fifth and octave on the home note.", "scale=dorian colour=triads range=anything voicing=original", {"0:5:0","2:maj:8","3:min:9","5:min:9","7:maj:8","9:maj:8","10:min:9"});
    add("Sacred", "Allegri-style cadence", "Falsobordone-inspired minor harmony: play the minor fourth in first inversion, the major dominant, and finish on a major home chord.", "scale=minor colour=triads range=anything voicing=wide", {"0:maj:0","5:min:0","8:min:9","7:maj:0"});
    add("Sacred", "Gorecki-inspired Aeolian", "Henryk Gorecki-inspired wide minor-key triads, with a major fourth for the closing colour.", "scale=minor colour=triads range=anything voicing=wide", {"0:min:0","2:dim:0","3:maj:0","5:maj:0","7:min:0","8:maj:0","10:maj:0"});
    add("Raga", "Marwa thaat (approx.)", "Marwa thaat pitch set in twelve equal steps. A Western chord palette, not the melodic rules of raga Marwa.", "scale=marwa range=in-key colour=triads voicing=original", {"0:5:0"});
    add("Raga", "Purvi thaat (approx.)", "Purvi thaat pitch set in twelve equal steps, harmonized with Western chords.", "scale=purvi range=in-key colour=triads voicing=original", {"0:5:0"});
    add("Raga", "Todi thaat (approx.)", "Todi thaat pitch set in twelve equal steps, harmonized with Western chords.", "scale=todi range=in-key colour=triads voicing=original", {"0:5:0"});
    add("Film", "Minor line cliche", "Minor line cliche: play the home note, major seventh, minor seventh and major sixth keys to descend beneath the minor harmony.", "scale=minor colour=9ths range=anything voicing=original", {"0:min:0","11:mMaj7:1","10:6:5","9:m7b5:0"});
    add("Jazz", "Mu major", "Jazz-rock mu major: major triad with the added second placed beside the third. Every key plays this close four-note sonority.", std::string("mode=free scale=major snap=off voicing=close family=") + kFamilyWords[static_cast<unsigned>(ChordFamilies::familyOf(ChordType::MajorAdd9))] + " shape=" + std::to_string(ChordFamilies::indexInFamily(ChordType::MajorAdd9)));
    add("Planing", "Diatonic Lydian planing", "Impressionist-inspired diatonic planing: root-position seventh chords move through the Lydian scale, keeping all four voices in the scale.", "scale=lydian colour=7ths range=in-key voicing=original", {"0:maj7:0","2:7:0","4:m7:0","6:m7b5:0","7:maj7:0","9:m7:0","11:m7:0"});
    // M75 original voicing presets.
    add("Jazz", "So What voicing", "Modal jazz: the So What chord, three stacked fourths topped by a major third.", "mode=free family=quartal shape=3 scale=dorian voicing=original");
    add("Jazz", "Kenny Barron minor 11", "Jazz piano: the six-note Kenny Barron minor-eleventh voicing.", "scale=dorian colour=lush range=anything voicing=original", {"0:m11KB:0"});
    add("Sacred", "Messiaen sixth and sharp fourth", "Olivier Messiaen: added sixth and raised fourth in their written registers.", "scale=lydian colour=lush range=anything voicing=original", {"0:6#11:0"});
    add("Sacred", "Messiaen mode 2 dominants", "Olivier Messiaen: dominant flat-ninth chords on the four minor-third-related roots.", "scale=diminished-half-whole colour=lush range=anything voicing=original", {"0:7b9:0","3:7b9:0","6:7b9:0","9:7b9:0"});
    add("Sacred", "Messiaen chord on the dominant", "Olivier Messiaen: the six-note chord on the dominant in its written register order.", "scale=major colour=lush range=anything voicing=original", {"7:13add11:0"});
    add("Sacred", "Lauridsen added second", "Morten Lauridsen-inspired added-second sonority, with its specified four-note structure.", "scale=minor colour=7ths range=anything voicing=original", {"0:m7#5:0"});
    // African modal palettes: chord arrangements are LEIA interpretations, not traditional harmony.
    add("Ethiopian", "Tizita minor (approx.)", "Tizita minor pitch set in twelve equal steps; LEIA chord arrangement.", "scale=hirajoshi range=in-key colour=triads voicing=close");
    add("Ethiopian", "Bati major (approx.)", "Bati major pitch set in twelve equal steps; LEIA chord arrangement.", "scale=okinawan range=in-key colour=triads voicing=close");
    add("Ethiopian", "Bati minor (approx.)", "Bati minor pitch set in twelve equal steps; LEIA chord arrangement.", "scale=minor-pentatonic range=in-key colour=triads voicing=original");
    add("Ethiopian", "Ambassel (approx.)", "Ambassel pitch set in twelve equal steps; LEIA chord arrangement.", "scale=japanese-in range=in-key colour=triads voicing=close");
    add("Ethiopian", "Anchihoye (approx.)", "Anchihoye pitch set in twelve equal steps; LEIA chord arrangement.", "scale=anchihoye range=in-key colour=triads voicing=close");
    struct Kora { const char* name; const char* scale; const char* keys; };
    for (const auto& k : {
        Kora{"Silaba", "major", "0:0,2:200,4:385,5:500,7:700,9:900,11:1085"},
        Kora{"Hardino", "major", "0:0,2:185,4:405,5:500,7:700,9:885,11:1105"},
        Kora{"Sauta", "lydian", "0:0,2:185,4:405,6:605,7:700,9:885,11:1105"},
        Kora{"Tomora Mesengo", "dorian", "0:0,2:230,3:325,5:500,7:700,9:930,10:1025"}
    }) {
        add("West African", std::string("Kora ") + k.name, "Mande kora tuning example; LEIA chord arrangement, not traditional kora technique.",
            std::string("scale=") + k.scale + " range=in-key colour=triads voicing=close");
        v.back().tuningName = std::string("Kora ") + k.name + " (example)";
        v.back().tuningKeys = k.keys;
    }
    return v;
}

// ---- building and checking ------------------------------------------------------------------------------
inline ChordRouter freshRouter(uint8_t tonic) {
    ChordRouter r;
    applyAppDefaults(r);
    r.map.setTonic(tonic);
    return r;
}

// Puts a spec into a router at the given home note. Returns "" or what went wrong.
inline std::string configure(const Spec& sp, ChordRouter& r) {
    for (const std::string& w : words(std::string(kBase) + " " + sp.settings)) {
        const size_t eq = w.find('=');
        if (eq == std::string::npos || !applySetting(r, w.substr(0, eq), w.substr(eq + 1)))
            return "setting not understood: " + w;
    }
    for (const std::string& c : sp.choices) {
        const size_t a = c.find(':'), b = c.rfind(':');
        if (a == std::string::npos || a == b) return "choice not understood: " + c;
        if (!applySetting(r, "choice" + c.substr(0, a), c.substr(a + 1, b - a - 1) + "," + c.substr(b + 1)))
            return "choice not understood: " + c;
    }
    if (!sp.tuningKeys.empty() &&
        (!applySetting(r, "tuningname", sp.tuningName) || !applySetting(r, "tuningkeys", sp.tuningKeys) ||
         !r.tuning.any() || r.tuning.name != sp.tuningName))
        return "tuning not understood: " + sp.tuningKeys;
    // Every key keeps its own choice now: in IN KEY a key outside the scale borrows its scale key's
    // choice, written out key by key so the preset sounds as it always did.
    r.map.adoptBorrowedChoices();
    if (r.map.unavailableChoices()) return "a chosen chord is not offered on its key";
    return std::string();
}

// The stored text: the preset file lines without comments, KEY (tonic=) or the FIXED chord (chord=).
inline std::string keyFreeText(const ChordRouter& r) {
    const std::string all = presetText(r);
    std::string o;
    size_t start = 0;
    while (start < all.size()) {
        size_t end = all.find('\n', start);
        if (end == std::string::npos) end = all.size();
        const std::string line = all.substr(start, end - start);
        start = end + 1;
        const std::string key = lineKey(line);
        if (key.empty() || key == "tonic" || key == "chord") continue;
        o += line + "\n";
    }
    return o;
}

// Loads the text at one home note and plays every input key 48..83. Returns "" or what went wrong.
inline std::string checkAtTonic(const std::string& text, uint8_t tonic) {
    ChordRouter r = freshRouter(tonic);
    const unsigned bad = applyPresetText(text, r);
    if (bad) return std::to_string(bad) + " lines not understood";
    if (r.map.settings().tonic != tonic) return "the KEY changed";
    if (r.map.unavailableChoices()) return "a chosen chord is not offered";
    auto send = [](uint32_t) {};
    uint64_t now = 0;
    for (unsigned k = 48; k <= 83; ++k) {
        r.keyOn(static_cast<uint8_t>(k), 100, now, send);
        if (r.sentCount < 2) return "key " + std::to_string(k) + " plays fewer than two notes";
        r.keyOff(static_cast<uint8_t>(k), now + 10, send);
        now += 1000;
    }
    if (r.fallbacks) return std::to_string(r.fallbacks) + " keys found no voicing";
    return std::string();
}

inline Signature signature(const std::string& text) {
    ChordRouter r = freshRouter(0);
    applyPresetText(text, r);
    Signature s(12);
    auto send = [](uint32_t) {};
    for (unsigned i = 0; i < 12; ++i) {
        const uint8_t k = static_cast<uint8_t>(60u + i);
        r.keyOn(k, 100, i * 1000ull, send);
        s[i].assign(r.sentNotes, r.sentNotes + r.sentCount);
        r.keyOff(k, i * 1000ull + 500, send);
    }
    return s;
}

// The value of one "key=value" line of a preset text, or "".
inline std::string lineValue(const std::string& text, const std::string& key) {
    const std::string want = key + "=";
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        if (text.compare(at, want.size(), want) == 0) return text.substr(at + want.size(), end - at - want.size());
        at = end + 1;
    }
    return std::string();
}
// Rule 3 compares only presets whose texts are the same apart from the RANGE line.
inline std::string withoutRange(const std::string& text) {
    std::string o;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        if (text.compare(at, 6, "range=") != 0) o += text.substr(at, end - at) + "\n";
        at = end + 1;
    }
    return o;
}

// The scale's keys at KEY C for a preset text (bit k = input key 60 + k is a scale key).
inline uint16_t scaleKeysOf(const std::string& text) {
    ChordRouter r = freshRouter(0);
    applyPresetText(text, r);
    return SmartChordMap::scaleMask(r.map.settings());
}

inline uint16_t pitchClasses(const std::vector<uint8_t>& notes) {
    uint16_t m = 0;
    for (uint8_t n : notes) m = static_cast<uint16_t>(m | (1u << (n % 12u)));
    return m;
}

// The "too similar" rule (docs\PRESET_LIBRARY.md). Returns "" or the reason. Played at KEY C, input
// keys C4..B4 rising, with the notes each key sends (BASS included; strum and latch only change
// timing and are not compared).
//  1. The note lists differ on fewer than 3 of the 12 keys.
//  2. The same chords moved up by s semitones (1..11) on every key: the pitch-class set and note
//     count of key k in one equal those of key k+s in the other. Only between presets with the same
//     scale and voicing: two modes of one scale put home on a different chord, and the player hears
//     that, so they are kept apart.
//  3. The same notes on every scale key (preset audit, section 3). scaleKeys is the scale's keys at KEY C,
//     passed (nonzero) only between presets whose settings differ in RANGE alone (withoutRange). Such
//     a pair (In key against In key + chromatic) plays the same chord on every scale key and differs
//     only on the keys outside the scale, which rule 1 does not see; to a player who stays in the scale
//     they are one preset. Presets that differ in anything else (a LEAD TO, a chosen chord) are not
//     compared this way: their difference outside the scale is the point of them.
inline std::string similarity(const Signature& a, const Signature& b, bool sameScaleAndVoicing,
                              uint16_t scaleKeys = 0) {
    unsigned differ = 0;
    for (size_t k = 0; k < 12; ++k)
        if (a[k] != b[k]) ++differ;
    if (differ < 3) return "the same notes on " + std::to_string(12 - differ) + " of 12 keys";
    if (scaleKeys) {
        bool same = true;
        for (size_t k = 0; k < 12 && same; ++k)
            if ((scaleKeys >> k) & 1u) same = a[k] == b[k];
        if (same) return "the same notes on every scale key (only keys outside the scale differ)";
    }
    if (!sameScaleAndVoicing) return std::string();
    for (unsigned s = 1; s < 12; ++s) {
        bool same = true;
        for (unsigned k = 0; k < 12 && same; ++k) {
            const std::vector<uint8_t>& y = b[(k + s) % 12u];
            const unsigned x = pitchClasses(a[k]);
            const unsigned moved = ((x << s) | (x >> (12u - s))) & 0xFFFu;
            same = a[k].size() == y.size() && moved == pitchClasses(y);
        }
        if (same) return "the same chords moved by " + std::to_string(s) + " semitones";
    }
    return std::string();
}

// ---- moods --------------------------------------------------------------------------------------------
inline bool hasSemitone(ChordType t, unsigned s) {
    const ChordDefinition& d = kChords[static_cast<unsigned>(t)];
    for (unsigned i = 0; i < d.count; ++i)
        if (d.semitone[i] == s) return true;
    return false;
}
inline bool minorChord(ChordType t) { return hasSemitone(t, 3) && !hasSemitone(t, 4); }
inline bool colourChord(ChordType t) {
    static const char* const kColour[] = {"add9", "madd9", "sus2", "sus4add9", "maj7sus2", "maj7#11", "maj9#11",
                                          "6/9#11", "maj9", "maj13", "6/9", "m9", "m11", "9sus4", "quartal"};
    for (const char* n : kColour)
        if (std::string(kChords[static_cast<unsigned>(t)].name) == n) return true;
    return false;
}

// sad: the home chord is minor and the voicing is smooth, open or wide.
// ethereal: open or wide voicing, and (SMART) Lydian, 9ths or lush colour, or a colour chord at home;
// (FREE) a colour chord as the shape.
inline std::string mood(ChordRouter& r) {
    ChordType home = ChordType::Major;
    const bool free = r.mode == ChordPlayMode::Free;
    if (free) {
        home = ChordFamilies::shape(r.family, r.shape);
    } else {
        SmartChordMap::Selection sel;
        if (r.map.select(r.map.settings().tonic, sel)) home = sel.chord.type;
    }
    const VoicingStyle v = r.style;
    const bool spread = v == VoicingStyle::Open || v == VoicingStyle::Wide;
    const bool sad = minorChord(home) && (spread || v == VoicingStyle::Smooth);
    const SmartChordSettings& s = r.map.settings();
    const bool richScale = !free && (s.scale == ScaleMode::Lydian || s.colour == ChordColour::Ninths ||
                                     s.colour == ChordColour::Lush);
    const bool ethereal = spread && (richScale || colourChord(home));
    return sad && ethereal ? "sad, ethereal" : sad ? "sad" : ethereal ? "ethereal" : "";
}

// ---- the whole library -----------------------------------------------------------------------------------
inline Result generate() {
    Result res;
    struct Kept { size_t index; Signature sig; std::string scale, voicing, scaleSet, tuningKeys; };
    std::vector<Kept> kept;
    for (const Spec& sp : catalogue()) {
        const std::string label = sp.group + " / " + sp.name;
        if (!presetNameOk(sp.name) || sp.name.size() > kPresetNameMax) {
            res.errors.push_back(label + ": not a valid preset name of at most 32 characters");
            continue;
        }
        bool dup = false;
        for (const Preset& p : res.presets) dup = dup || p.name == sp.name;
        for (const std::string& m : res.merged) dup = dup || m.compare(0, sp.name.size() + 3, sp.name + " = ") == 0;
        if (dup) {
            res.errors.push_back(label + ": name used twice");
            continue;
        }
        ChordRouter r = freshRouter(0);
        const std::string err = configure(sp, r);
        if (!err.empty()) {
            res.errors.push_back(label + ": " + err);
            continue;
        }
        const std::string text = keyFreeText(r);
        std::string bad;
        for (uint8_t t = 0; t < 12 && bad.empty(); ++t) {
            bad = checkAtTonic(text, t);
            if (!bad.empty()) bad = std::string("in KEY ") + kTonicNames[t] + ": " + bad;
        }
        if (!bad.empty()) {
            res.errors.push_back(label + ": " + bad);
            continue;
        }
        const Signature sig = signature(text);
        const std::string scale = settingOf(sp, "scale"), voicing = settingOf(sp, "voicing");
        const std::string scaleSet = withoutRange(text);
        const uint16_t scaleKeys = scaleKeysOf(text);
        bool merged = false;
        // Presets with different tuning tables are never one preset: the table is what the synth plays.
        const std::string tuningKeys = lineValue(text, "tuningkeys");
        for (const Kept& k : kept) {
            if (tuningKeys != k.tuningKeys) continue;
            const std::string why = similarity(sig, k.sig, scale == k.scale && voicing == k.voicing,
                                               scaleSet == k.scaleSet ? scaleKeys : 0);
            if (why.empty()) continue;
            Preset& keep = res.presets[k.index];
            keep.description += " Also: " + sp.group + " (" + sp.name + ").";
            res.merged.push_back(sp.name + " = " + keep.name + ": " + why);
            merged = true;
            break;
        }
        if (merged) continue;
        kept.push_back(Kept{res.presets.size(), sig, scale, voicing, scaleSet, tuningKeys});
        res.presets.push_back(Preset{sp.name, sp.group, mood(r), describe(sp), text});
    }
    return res;
}

// ---- the generated header -----------------------------------------------------------------------------------
inline std::string cString(const std::string& s) {
    std::string o = "\"";
    for (char c : s) {
        if (c == '\\' || c == '"') o += '\\';
        if (c == '\n') { o += "\\n"; continue; }
        o += c;
    }
    return o + "\"";
}

inline std::string headerText(const Result& res) {
    std::string o;
    o += "// Generated by `test_chords_gui --write-presets include\\BuiltinPresets.h` from\n";
    o += "// tools\\presets\\BuiltinPresetGenerator.h. Do not edit: the tests fail when this table and the\n";
    o += "// generator disagree. Built-in presets are read-only, have no KEY line and are never written to\n";
    o += "// the presets folder. Rules and sources: docs\\PRESET_LIBRARY.md.\n";
    o += "#pragma once\n\n#include <stddef.h>\n\nnamespace chordsgui {\n\n";
    o += "struct BuiltinPreset {\n    const char* name;\n    const char* group;\n    const char* mood;\n";
    o += "    const char* description;\n    const char* text;\n};\n\n";
    o += "inline constexpr BuiltinPreset kBuiltinPresets[] = {\n";
    for (const Preset& p : res.presets) {
        o += "    {" + cString(p.name) + ", " + cString(p.group) + ", " + cString(p.mood) + ",\n";
        o += "     " + cString(p.description) + ",\n";
        size_t start = 0;
        while (start < p.text.size()) {
            size_t end = p.text.find('\n', start);
            if (end == std::string::npos) end = p.text.size() - 1;
            o += "     " + cString(p.text.substr(start, end + 1 - start));
            start = end + 1;
            o += start < p.text.size() ? "\n" : "},\n";
        }
    }
    o += "};\n\ninline constexpr size_t kBuiltinPresetCount = sizeof(kBuiltinPresets) / sizeof(kBuiltinPresets[0]);\n\n";
    o += "}  // namespace chordsgui\n";
    return o;
}

}  // namespace presetgen
}  // namespace chordsgui
