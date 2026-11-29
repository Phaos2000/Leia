// Built-in preset library for Leia, made by rule from our own chord engine.
// Every preset is a list of settings (scale, colour, voicing, range, LEAD TO, FREE family and shape,
// bass, chosen chords per scale step) with no key: it plays in whatever KEY the app is set to.
// The rules, the "too similar" test, the moods and the sources for every style are in
// docs\PRESET_LIBRARY.md. The tests run generate() and fail when include\BuiltinPresets.h differs
// from what it makes; `test_chords_gui --write-presets include\BuiltinPresets.h` writes it again.
// Deterministic: no clock, no random numbers, no files read.
#pragma once

#include <stdint.h>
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
    "snap=off layout=chromatic bass=off latch=off strum=off";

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
// voicingName is for preset names, which keep their words until the preset audit; voicingPhrase is for
// descriptions and uses the words on screen.
inline std::string voicingName(const std::string& w) { return w == "drop2" ? std::string("drop 2") : w; }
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
    return d;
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
    const char* const tDream =
        "Dream pop: open, ringing chords in the spirit of 1980s and 1990s dream pop. A song title used as a name "
        "says nothing about that song's chords.";
    const char* const tHymn = "Hymn and chorale: plain church harmony in close parts.";
    const char* const tChant = "Plainchant and organum: church modes, parallel fifths and fourths.";
    const char* const tByz =
        "Byzantine chant, approximated: the tradition uses intervals that 12-note equal temperament does not have.";
    const char* const tMaqam =
        "Arabic maqam, approximated: maqam is melody with quarter tones, so these chords only suggest it.";
    const char* const tRaga =
        "Hindustani thaat over a Sa-Pa drone, approximated: raga is melodic and not tuned to 12 equal steps.";
    const char* const tGamelan =
        "Javanese gamelan, approximated: slendro and pelog are not tuned to 12 equal steps.";
    const char* const tJapan = "Japanese pentatonic scale, approximated with open sus and fourth-stacked chords.";
    const char* const tFlamenco = "Flamenco: the Phrygian mode with a major chord on the home note.";
    const char* const tKlez = "Klezmer and synagogue prayer modes, approximated.";
    const char* const tEthiopia = "Ethiopian tizita major, approximated as a major pentatonic scale.";
    const char* const tHighlife = "West African highlife: bright major triads and sevenths.";
    const char* const tBossa = "Bossa nova: rootless jazz chords over a low bass note.";
    const char* const tCeltic = "Celtic folk: modal triads and drone fifths.";

    // Jazz: the scale x voicing x colour grid, then 7ths with the two jazz piano voicings.
    const char* const jazzScales[] = {"major", "dorian", "mixolydian", "lydian", "melodic-minor", "minor"};
    for (const char* s : jazzScales)
        for (const char* voi : {"rootless", "drop2", "smooth", "open"})
            for (const char* col : {"9ths", "lush"})
                add("Jazz", cap(scaleName(s)) + " " + col + ", " + voicingName(voi), tJazz,
                    std::string("scale=") + s + " colour=" + col + " voicing=" + voi);
    for (const char* s : jazzScales)
        for (const char* voi : {"rootless", "drop2"})
            add("Jazz", cap(scaleName(s)) + " 7ths, " + voicingName(voi), tJazz,
                std::string("scale=") + s + " colour=7ths voicing=" + voi);
    add("Jazz", "Backdoor and tritone subs", tJazz, "colour=lush voicing=smooth target=1",
        {"5:m11:0", "1:7:0", "6:7:8"});
    add("Jazz", "Tritone subs to I, rootless", tJazz, "colour=9ths voicing=rootless target=1", {"1:7:0", "6:7:8"});
    add("Jazz", "ii-V to ii, rootless", tJazz, "colour=9ths voicing=rootless target=2", {"9:7b9:0"});
    add("Jazz", "Lead to IV, 9ths, drop 2", tJazz, "colour=9ths voicing=drop2 target=4", {"0:9:0"});
    add("Jazz", "Lead to vi, minor turn", tJazz, "colour=9ths voicing=smooth target=6", {"4:7b9:0"});
    struct Plane { const char* family; unsigned shape; const char* voicing; };
    const Plane planes[] = {
        {"major", 1, "smooth"},   {"major", 2, "open"},      {"major", 3, "wide"},     {"major", 6, "drop2"},
        {"minor", 1, "drop2"},    {"minor", 2, "smooth"},    {"minor", 3, "open"},     {"minor", 4, "rootless"},
        {"dominant", 1, "rootless"}, {"dominant", 2, "rootless"}, {"dominant", 3, "drop2"},
        {"altered", 0, "drop2"},  {"altered", 1, "close"},   {"altered", 7, "rootless"},
        {"sus", 3, "open"},       {"sus", 7, "rootless"},    {"sus", 8, "drop2"},
        {"sixths", 4, "open"},    {"sixths", 5, "drop2"},    {"sixths", 6, "wide"},
        {"quartal", 1, "close"},  {"quartal", 1, "open"}};
    for (const Plane& p : planes) {
        ChordFamily f = ChordFamily::Major;
        tryParseFamily(p.family, f);
        const std::string type = kChords[static_cast<unsigned>(ChordFamilies::shape(f, p.shape))].name;
        add("Jazz", "Parallel " + typeNameForTitle(type) + ", " + voicingName(p.voicing), tPlane,
            std::string("mode=free family=") + p.family + " shape=" + std::to_string(p.shape) +
                " voicing=" + p.voicing);
    }

    // Gospel.
    for (const char* s : {"major", "mixolydian", "minor", "dorian"})
        for (const char* col : {"7ths", "9ths", "lush"})
            for (const char* voi : {"smooth", "open", "drop2"}) {
                // Held (M96: no added presets): since open became drop-2-and-4, 7ths in drop 2 no longer
                // merge into 7ths in open and would be 4 new presets. Left out until the user decides.
                if (std::string(col) == "7ths" && std::string(voi) == "drop2") continue;
                add("Gospel", "Gospel " + scaleName(s) + " " + col + ", " + voicingName(voi), tGospel,
                    std::string("bass=on scale=") + s + " colour=" + col + " voicing=" + voi);
            }
    add("Gospel", "Gospel passing dim to ii", tGospel, "bass=on colour=7ths voicing=smooth target=2", {"1:dim7:0"});
    add("Gospel", "Gospel walk-up to IV", tGospel, "bass=on colour=7ths voicing=smooth target=4", {"4:7:8"});
    add("Gospel", "Gospel 2-5-1 to V", tGospel, "bass=on colour=9ths voicing=open target=5", {"2:9:0"});
    add("Gospel", "Gospel minor 9ths, wide", tGospel, "bass=on scale=minor colour=9ths voicing=wide");
    add("Gospel", "Sunday six-nine, wide", tGospel, "bass=on colour=lush voicing=wide");

    // Melancholy (the preset names keep their "Sad" prefix until the preset audit decides them).
    for (const char* s : {"minor", "dorian", "phrygian", "harmonic-minor", "minor-pentatonic"})
        for (const char* voi : {"wide", "open", "smooth"})
            for (const char* col : {"triads", "7ths", "9ths"}) {
                const std::string sc = std::string(s) == "minor-pentatonic" ? std::string("pentatonic") : scaleName(s);
                std::string name = "Sad " + sc + " " + col + ", " + voicingName(voi);
                if (name.size() > kPresetNameMax) name = cap(sc) + " " + col + ", " + voicingName(voi);
                add("Melancholy", name, tSad, std::string("range=in-key scale=") + s + " colour=" + col + " voicing=" + voi);
            }

    // Dream pop: names from song titles (checked against the discography sources in the doc) and coined words.
    struct Dream { const char* name; const char* scale; const char* colour; const char* voicing; bool bass; const char* choice; };
    const Dream dreams[] = {
        {"Four-Calendar Cafe", "lydian", "lush", "wide", false, "0:maj7#11:0"},
        {"Evangeline (Lydian, open)", "lydian", "9ths", "open", false, nullptr},
        {"Oil of Angels (Lydian, wide)", "lydian", "9ths", "wide", false, nullptr},
        {"Pur (Lydian lush, open)", "lydian", "lush", "open", false, nullptr},
        {"Cherry-coloured Funk", "major", "lush", "open", false, "0:maj7sus2:0"},
        {"My Truth (lush, wide)", "major", "lush", "wide", false, nullptr},
        {"Know Who You Are at Every Age", "major", "9ths", "open", false, "0:add9:0"},
        {"Iceblink Luck (sus, wide)", "major", "9ths", "wide", false, "0:sus4add9:0"},
        {"Squeeze-Wax (Mixolydian, open)", "mixolydian", "9ths", "open", false, nullptr},
        {"Halo Drift (Mixolydian 9ths)", "mixolydian", "9ths", "wide", false, nullptr},
        {"Road, River and Rail (lush)", "mixolydian", "lush", "open", false, "0:add9:0"},
        {"Summerhead (Mixolydian, wide)", "mixolydian", "lush", "wide", false, nullptr},
        {"Heaven or Las Vegas", "major", "9ths", "wide", true, nullptr},
        {"Ella Megalast Burls Forever", "lydian", "9ths", "wide", true, "0:add9:0"},
        {"Pitch the Baby (Lydian, bass)", "lydian", "9ths", "open", true, nullptr},
        {"Glassbloom (Lydian lush, wide)", "lydian", "lush", "wide", true, nullptr},
        {"Lantern Tide (Lydian, open)", "lydian", "lush", "open", true, "0:6/9#11:0"},
        {"Essence (sus2, open)", "major", "9ths", "open", true, "0:sus2:0"},
        {"Velvet Undertow (major, wide)", "major", "lush", "wide", true, nullptr},
        {"Bluebeard (major lush, open)", "major", "lush", "open", true, nullptr},
        {"Mirrorlake (Mixolydian, open)", "mixolydian", "9ths", "open", true, nullptr},
        {"Fifty-fifty Clown (Mixolydian)", "mixolydian", "9ths", "wide", true, nullptr},
        {"Snowglow (Mixolydian lush)", "mixolydian", "lush", "open", true, nullptr},
        {"Moth Choir (Mixolydian, wide)", "mixolydian", "lush", "wide", true, nullptr},
        {"Wolf in the Breast (Dorian)", "dorian", "lush", "wide", true, nullptr},
        {"Theft, and Wandering Around Lost", "dorian", "9ths", "wide", true, nullptr},
        {"Velvet Rain (Dorian, open)", "dorian", "9ths", "open", true, nullptr},
        {"Amber Veil (Dorian lush, open)", "dorian", "lush", "open", true, nullptr},
        {"I Wear Your Ring (minor, wide)", "minor", "lush", "wide", true, "0:madd9:0"},
        {"Frostlight (minor 9ths, open)", "minor", "9ths", "open", true, "0:madd9:0"}};
    for (const Dream& d : dreams) {
        std::vector<std::string> ch;
        if (d.choice) ch.push_back(d.choice);
        add("Dream pop", d.name, tDream,
            std::string("range=in-key scale=") + d.scale + " colour=" + d.colour + " voicing=" + d.voicing +
                (d.bass ? " bass=on" : ""),
            ch);
    }

    // Hymn and chorale.
    add("Hymn", "Hymn, major, close", tHymn, "bass=on colour=triads voicing=close");
    add("Hymn", "Hymn, major, smooth", tHymn, "bass=on colour=triads voicing=smooth");
    add("Hymn", "Hymn, minor, close", tHymn, "bass=on scale=minor colour=triads voicing=close");
    add("Hymn", "Chorale, harmonic minor", tHymn, "bass=on scale=harmonic-minor colour=triads voicing=close");
    add("Hymn", "Chorale, harmonic minor, smooth", tHymn, "bass=on scale=harmonic-minor colour=triads voicing=smooth");
    add("Hymn", "Amen cadence, open", tHymn, "bass=on colour=triads voicing=open");
    add("Hymn", "Chorale, V of V", tHymn, "bass=on colour=triads voicing=close target=5", {"2:7:0", "6:7:8"});
    add("Hymn", "Chorale 7ths, close", tHymn, "bass=on colour=7ths voicing=close");
    add("Hymn", "Chorale 7ths, minor, close", tHymn, "bass=on scale=harmonic-minor colour=7ths voicing=close");
    add("Hymn", "Hymn, Dorian, close", tHymn, "bass=on scale=dorian colour=triads voicing=close");

    // Plainchant and organum.
    for (const char* s : {"dorian", "phrygian", "lydian", "mixolydian"})
        add("Chant", "Organum fifths, " + scaleName(s), tChant,
            std::string("mode=free family=quartal shape=0 snap=on voicing=close scale=") + s);
    for (const char* s : {"dorian", "phrygian", "lydian", "mixolydian"})
        add("Chant", "Chant, " + scaleName(s) + " triads", tChant,
            std::string("range=in-key bass=on colour=triads voicing=close scale=") + s);
    add("Chant", "Quartal organum, Dorian", tChant, "mode=free family=quartal shape=1 snap=on voicing=close scale=dorian");
    add("Chant", "Quartal organum, Phrygian", tChant,
        "mode=free family=quartal shape=1 snap=on voicing=close scale=phrygian");

    // Byzantine.
    add("Byzantine", "Byzantine chromatic (approx.)", tByz, "scale=phrygian colour=7ths voicing=open bass=on", {"0:7:0"});
    add("Byzantine", "Ison-like fifths (approx.)", tByz, "range=in-key scale=dorian colour=triads voicing=wide bass=on",
        {"0:5:0", "3:5:0", "5:5:0", "7:5:0", "10:5:0"});

    // Maqam.
    add("Maqam", "Hijaz (approx.)", tMaqam, "bass=on scale=phrygian colour=triads voicing=close", {"0:maj:0"});
    // Held (M96: no added presets): these two used to merge into Byzantine chromatic and Amen cadence, open;
    // since open became drop-2-and-4 they no longer do and would be 2 new presets. Left out until decided:
    //   add("Maqam", "Hijaz 7ths (approx.)", tMaqam, "bass=on scale=phrygian colour=7ths voicing=drop2", {"0:7:0"});
    //   add("Maqam", "Ajam (approx.)", tMaqam, "bass=on scale=major colour=triads voicing=drop2");
    add("Maqam", "Nahawand (approx.)", tMaqam, "bass=on scale=harmonic-minor colour=7ths voicing=drop2");
    add("Maqam", "Kurd (approx.)", tMaqam, "bass=on scale=phrygian colour=7ths voicing=close");

    // Raga: thaat over a Sa-Pa drone (bass plus an open fifth on the home note).
    struct Thaat { const char* name; const char* scale; };
    const Thaat thaats[] = {{"Kalyan", "lydian"}, {"Bilaval", "major"}, {"Khamaj", "mixolydian"},
                            {"Kafi", "dorian"},  {"Asavari", "minor"}, {"Bhairavi", "phrygian"}};
    for (const Thaat& t : thaats)
        add("Raga", std::string(t.name) + " thaat, Sa-Pa drone", tRaga,
            std::string("range=in-key colour=triads voicing=open bass=on scale=") + t.scale, {"0:5:0"});

    // Gamelan.
    add("Gamelan", "Slendro-like, open (approx.)", tGamelan, "range=in-key scale=major-pentatonic colour=triads voicing=open");
    add("Gamelan", "Slendro-like, white keys", tGamelan,
        "range=in-key scale=major-pentatonic colour=triads voicing=open layout=degrees");
    add("Gamelan", "Pelog-like fifths (approx.)", tGamelan,
        "mode=free family=quartal shape=0 snap=on scale=phrygian voicing=wide");
    add("Gamelan", "Gamelan quartal shimmer", tGamelan,
        "mode=free family=quartal shape=1 snap=on scale=major-pentatonic voicing=wide");
    add("Gamelan", "Slendro fifths (approx.)", tGamelan,
        "mode=free family=quartal shape=0 snap=on scale=major-pentatonic voicing=open");

    // Japanese.
    add("Japanese", "In scale (approx.)", tJapan, "range=in-key scale=phrygian colour=triads voicing=open",
        {"0:sus4:0", "1:maj7:0", "5:sus2:0", "7:quartal:0", "8:maj7:0"});
    add("Japanese", "Hirajoshi (approx.)", tJapan, "range=in-key scale=minor colour=triads voicing=wide",
        {"0:madd9:0", "2:quartal:0", "3:maj7:0", "7:sus4:0", "8:maj7:0"});
    add("Japanese", "Yo scale (approx.)", tJapan, "range=in-key scale=dorian colour=triads voicing=open",
        {"0:sus4add9:0", "2:sus4:0", "5:sus2:0", "7:sus4:0", "9:quartal:0"});

    // Flamenco.
    add("Flamenco", "Andalusian cadence, triads", tFlamenco, "scale=phrygian colour=triads voicing=close strum=on",
        {"0:maj:0"});
    add("Flamenco", "Andalusian cadence, bass", tFlamenco, "scale=phrygian colour=triads voicing=open bass=on",
        {"0:maj:0"});
    add("Flamenco", "Phrygian dominant 7ths", tFlamenco, "scale=phrygian colour=7ths voicing=smooth", {"0:7:0"});
    add("Flamenco", "Flamenco 7b9, drop 2", tFlamenco, "scale=phrygian colour=9ths voicing=drop2 target=4", {"0:7b9:0"});

    // Klezmer. Freygish in close triads is the same preset as Hijaz; the generator keeps one and names
    // both. The others use wide triads over a low bass, with the chords each prayer mode is known for:
    // Freygish = I major, Mi sheberakh (Ukrainian Dorian, raised 4th) = II7 and II7 over its 3rd on
    // the raised 4th, Adonai malakh = I7, Magen avot = a major V.
    add("Klezmer", "Freygish (approx.)", tKlez, "bass=on scale=phrygian colour=triads voicing=close", {"0:maj:0"});
    add("Klezmer", "Freygish, wide (approx.)", tKlez, "bass=on scale=phrygian colour=triads voicing=wide", {"0:maj:0"});
    add("Klezmer", "Freygish 7ths, wide (approx.)", tKlez, "bass=on scale=phrygian colour=7ths voicing=wide", {"0:7:0"});
    add("Klezmer", "Mi sheberakh (approx.)", tKlez, "bass=on scale=dorian colour=7ths voicing=wide",
        {"2:7:0", "6:7:8"});
    add("Klezmer", "Adonai malakh (approx.)", tKlez, "bass=on scale=mixolydian colour=triads voicing=wide", {"0:7:0"});
    add("Klezmer", "Magen avot (approx.)", tKlez, "bass=on scale=minor colour=triads voicing=wide", {"7:maj:0"});

    // Ethiopian.
    add("Ethiopian", "Tizita major (approx.)", tEthiopia,
        "range=in-key scale=major-pentatonic colour=triads voicing=open bass=on", {"0:add9:0"});

    // Highlife.
    add("Highlife", "Highlife triads, close", tHighlife, "range=in-key colour=triads voicing=close strum=on");
    add("Highlife", "Highlife 7ths, open", tHighlife, "range=in-key colour=7ths voicing=open");
    add("Highlife", "Highlife, Mixolydian triads", tHighlife, "range=in-key scale=mixolydian colour=triads voicing=close");

    // Bossa nova.
    for (const char* s : {"major", "dorian", "minor", "melodic-minor"})
        for (const char* col : {"9ths", "lush"})
            add("Bossa", "Bossa " + scaleName(s) + " " + col, tBossa,
                std::string("bass=on voicing=rootless scale=") + s + " colour=" + col);
    add("Bossa", "Bossa tritone subs, lush", tBossa, "bass=on voicing=rootless colour=lush target=1", {"1:7:0", "6:7:8"});

    // Celtic.
    for (const char* s : {"dorian", "mixolydian", "major", "minor"})
        add("Celtic", "Celtic " + scaleName(s) + " triads, wide", tCeltic,
            std::string("range=in-key bass=on colour=triads voicing=wide scale=") + s);
    for (const char* s : {"dorian", "mixolydian", "major"})
        add("Celtic", "Celtic fifths, " + scaleName(s), tCeltic,
            std::string("mode=free family=quartal shape=0 snap=on voicing=open scale=") + s);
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
inline std::string similarity(const Signature& a, const Signature& b, bool sameScaleAndVoicing) {
    unsigned differ = 0;
    for (size_t k = 0; k < 12; ++k)
        if (a[k] != b[k]) ++differ;
    if (differ < 3) return "the same notes on " + std::to_string(12 - differ) + " of 12 keys";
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
    struct Kept { size_t index; Signature sig; std::string scale, voicing; };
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
        bool merged = false;
        for (const Kept& k : kept) {
            const std::string why = similarity(sig, k.sig, scale == k.scale && voicing == k.voicing);
            if (why.empty()) continue;
            Preset& keep = res.presets[k.index];
            keep.description += " Also: " + sp.group + " (" + sp.name + ").";
            res.merged.push_back(sp.name + " = " + keep.name + ": " + why);
            merged = true;
            break;
        }
        if (merged) continue;
        kept.push_back(Kept{res.presets.size(), sig, scale, voicing});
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
