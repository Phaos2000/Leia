#pragma once
// Tuning tables for the Leia app (.goal/tuning-plan.md, step 1). Host-side only; nothing here sends
// anything to a device.
//
// A tuning table gives some of the 12 keys above the home key (KEY) a pitch in cents that is not a
// whole number of equal steps: Rast's third at 350 cents, a thaat's just fifth at 702. Leia still plays
// ordinary MIDI notes; with TUNING set to SYNTH the table is meant for the synth, which loads the .scl
// and .kbm files SAVE .SCL writes. TUNING OFF ignores the table. The table never changes the chords:
// they follow SCALE as before.
//
// Scala files, read by LOAD .SCL (https://www.huygens-fokker.org/scala/scl_format.html):
// - .scl: "!" lines are comments. The first other line is the description (may be empty), the next
//   the number of notes, then one pitch per line: with a "." it is cents ("408." is fine, a minus sign
//   allowed), with a "/" a ratio ("5/4"), else a whole number over 1 ("2" = 2/1). 1/1 is not listed;
//   the last pitch is the period. Text after the value is ignored.
// - .kbm (the keyboard mapping): map size, first and last note to retune, middle note, reference note,
//   its frequency, the scale degree of the octave, then one degree (or "x", silent) per key.
// Leia's 12 keys hold one note each, so a scale of more than 12 notes, or one whose period is not the
// octave, is refused with a plain message, and the table is left as it was.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace tuning {

enum class TuningMode : uint8_t { Off, Synth, Count };
inline constexpr const char* kTuningModeWords[] = {"off", "synth"};
inline constexpr const char* kTuningModeNames[] = {"OFF", "SYNTH"};
static_assert(sizeof(kTuningModeWords) / sizeof(kTuningModeWords[0]) == static_cast<unsigned>(TuningMode::Count), "a word per TUNING mode");

inline bool tryParseTuningMode(const std::string& value, TuningMode& out) {
    for (unsigned i = 0; i < static_cast<unsigned>(TuningMode::Count); ++i)
        if (value == kTuningModeWords[i]) { out = static_cast<TuningMode>(i); return true; }
    return false;
}

inline constexpr size_t kTuningNameMax = 48;    // bytes of UTF-8
inline constexpr double kTuningNudgeMax = 64.0;  // cents: a table entry must lie closer than this to its key

struct TuningTable {
    std::string name;   // the .scl description, or a preset's tuning name
    uint16_t mask = 0;  // keys (0 = the home key) the table gives a pitch; 0 = no table
    double cents[12]{}; // cents above the home key; a key outside the mask keeps 100 per step
    TuningTable() { clear(); }
    void clear() {
        name.clear();
        mask = 0;
        for (unsigned k = 0; k < 12; ++k) cents[k] = 100.0 * k;
    }
    bool any() const { return mask != 0; }
    bool has(unsigned k) const { return k < 12 && (mask >> k & 1u); }
    double offset(unsigned k) const { return k < 12 ? cents[k] - 100.0 * k : 0.0; }
    bool operator==(const TuningTable& o) const {
        if (name != o.name || mask != o.mask) return false;
        for (unsigned k = 0; k < 12; ++k)
            if (std::fabs(cents[k] - o.cents[k]) > 1e-9) return false;
        return true;
    }
    bool operator!=(const TuningTable& o) const { return !(*this == o); }
};

// ---- text helpers ------------------------------------------------------------------------------------
// Cents as short text: at most three decimals, no trailing zeros ("350", "701.955"), never "-0".
inline std::string formatCents(double c) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "%.3f", c);
    std::string s = buf;
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    if (s == "-0" || s.empty()) s = "0";
    return s;
}

// The tuningkeys= value: "key:cents" for each key in the table, by key ("0:0,2:200,4:350").
inline std::string tuningKeysText(const TuningTable& t) {
    std::string o;
    for (unsigned k = 0; k < 12; ++k)
        if (t.has(k)) o += (o.empty() ? "" : ",") + std::to_string(k) + ":" + formatCents(t.cents[k]);
    return o;
}

// The table's cents, by key, separated by spaces ("0 200 350 500 700 900 1050").
inline std::string tuningCentsList(const TuningTable& t) {
    std::string o;
    for (unsigned k = 0; k < 12; ++k)
        if (t.has(k)) o += (o.empty() ? "" : " ") + formatCents(t.cents[k]);
    return o;
}

// A name that fits one line: control characters become spaces, a leading "!" (a Scala comment mark) and
// spaces are trimmed, at most kTuningNameMax bytes, never cut inside a UTF-8 letter.
inline std::string sanitizeTuningName(const std::string& typed) {
    std::string s;
    for (char ch : typed) {
        const unsigned char c = static_cast<unsigned char>(ch);
        s += (c < 0x20 || c == 0x7F) ? ' ' : ch;
    }
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '!')) ++a;
    s.erase(0, a);
    if (s.size() > kTuningNameMax) {
        size_t p = kTuningNameMax;
        while (p > 0 && (static_cast<unsigned char>(s[p]) & 0xC0) == 0x80) --p;
        s.resize(p);
    }
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

// A built-in's name without its " (approx.)", shown while TUNING plays its table exactly.
inline std::string tunedPresetName(const std::string& name) {
    static const std::string kApprox = " (approx.)";
    if (name.size() > kApprox.size() && name.compare(name.size() - kApprox.size(), kApprox.size(), kApprox) == 0)
        return name.substr(0, name.size() - kApprox.size());
    return name;
}

inline std::string trimSpaces(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

inline bool allDigits(const std::string& s) {
    if (s.empty()) return false;
    for (char c : s)
        if (c < '0' || c > '9') return false;
    return true;
}

// A decimal number: optional sign, digits, at most one ".", at least one digit ("408.", "-5.5", ".5").
inline bool parseDecimal(const std::string& text, double& out) {
    const std::string s = trimSpaces(text);
    size_t i = 0, digits = 0, dots = 0;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
    for (; i < s.size(); ++i) {
        if (s[i] >= '0' && s[i] <= '9') ++digits;
        else if (s[i] == '.') { if (++dots > 1) return false; }
        else return false;
    }
    if (!digits) return false;
    out = std::strtod(s.c_str(), nullptr);
    return std::isfinite(out);
}

// Digits as a double, so ratios beyond 2^31 - 1 (and beyond 64 bits) still read.
inline double digitsValue(const std::string& s) {
    double v = 0.0;
    for (char c : s) v = v * 10.0 + (c - '0');
    return v;
}

// The tuningkeys= value back into a table (the name is left alone). Keys 0-11, each once, key 0 at 0,
// each within kTuningNudgeMax cents of its key. An empty value is no table. On a fault the table is
// unchanged and false is returned.
inline bool parseTuningKeys(const std::string& value, TuningTable& t) {
    TuningTable n;
    n.name = t.name;
    const std::string v = trimSpaces(value);
    if (v.empty()) { t.mask = 0; for (unsigned k = 0; k < 12; ++k) t.cents[k] = 100.0 * k; return true; }
    size_t start = 0;
    while (start <= v.size()) {
        size_t end = v.find(',', start);
        if (end == std::string::npos) end = v.size();
        const std::string item = v.substr(start, end - start);
        start = end + 1;
        const size_t colon = item.find(':');
        if (colon == std::string::npos) return false;
        const std::string ks = trimSpaces(item.substr(0, colon));
        double c = 0.0;
        if (!allDigits(ks) || ks.size() > 2 || !parseDecimal(item.substr(colon + 1), c)) return false;
        const unsigned k = static_cast<unsigned>(std::stoul(ks));
        if (k > 11 || n.has(k) || std::fabs(c - 100.0 * k) >= kTuningNudgeMax) return false;
        n.mask = static_cast<uint16_t>(n.mask | (1u << k));
        n.cents[k] = c;
        if (end == v.size()) break;
    }
    if (!n.has(0) || n.cents[0] != 0.0) return false;
    t = n;
    return true;
}

// ---- .scl ---------------------------------------------------------------------------------------------
struct SclResult {
    bool ok = false;
    std::string error;  // plain words, with the line number where there is one
    TuningTable table;
    unsigned notes = 0;  // notes to the octave, the period included
};

inline std::vector<std::string> splitLines(const std::string& text) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
        start = end + 1;
    }
    return lines;
}

inline std::string firstToken(const std::string& line) {
    const std::string s = trimSpaces(line);
    size_t e = 0;
    while (e < s.size() && s[e] != ' ' && s[e] != '\t') ++e;
    return s.substr(0, e);
}

inline bool sclComment(const std::string& line) {
    const std::string s = trimSpaces(line);
    return !s.empty() && s[0] == '!';
}

// Reads a .scl text into a 12-key table. fileName: the file's name without ".scl", the table's name
// when the description is empty. scaleMask: the current SCALE's keys, which settle a note lying exactly
// halfway between two keys (it goes to the one in the scale; the upper one when both or neither are).
inline SclResult parseScl(const std::string& text, const std::string& fileName, uint16_t scaleMask = 0) {
    SclResult r;
    const std::vector<std::string> lines = splitLines(text);
    auto fail = [&](size_t line, const std::string& what) {
        r.ok = false;
        r.error = line ? "Line " + std::to_string(line) + ": " + what : what;
        return r;
    };
    int state = 0;  // 0 description, 1 count, 2 pitches
    std::string description;
    unsigned count = 0;
    size_t countLine = 0;
    std::vector<double> pitch;
    std::vector<size_t> pitchLine;
    for (size_t i = 0; i < lines.size() && (state < 2 || pitch.size() < count); ++i) {
        const std::string& line = lines[i];
        const size_t n = i + 1;
        if (sclComment(line)) continue;
        if (state == 0) { description = trimSpaces(line); state = 1; continue; }
        const std::string tok = firstToken(line);
        if (tok.empty()) continue;
        if (state == 1) {
            if (!allDigits(tok)) return fail(n, "\"" + tok + "\" should be the number of notes, a whole number.");
            if (tok.size() > 6) return fail(n, "the scale has " + tok + " notes to the octave; Leia's 12 keys hold at most 12.");
            count = static_cast<unsigned>(std::stoul(tok));
            countLine = n;
            if (count == 0) return fail(n, "the scale has no notes.");
            if (count > 12) return fail(n, "the scale has " + tok + " notes to the octave; Leia's 12 keys hold at most 12.");
            state = 2;
            continue;
        }
        double c = 0.0;
        if (tok.find('.') != std::string::npos) {
            if (!parseDecimal(tok, c)) return fail(n, "\"" + tok + "\" is not a number of cents.");
        } else if (tok.find('/') != std::string::npos) {
            const size_t slash = tok.find('/');
            const std::string a = tok.substr(0, slash), b = tok.substr(slash + 1);
            if (!allDigits(a) || !allDigits(b)) return fail(n, "\"" + tok + "\" is not a ratio of two whole numbers.");
            const double x = digitsValue(a), y = digitsValue(b);
            if (x <= 0.0 || y <= 0.0 || !std::isfinite(x) || !std::isfinite(y))
                return fail(n, "\"" + tok + "\" has a zero in it, so it is no pitch.");
            c = 1200.0 * std::log2(x / y);
        } else if (allDigits(tok)) {
            const double x = digitsValue(tok);
            if (x <= 0.0 || !std::isfinite(x)) return fail(n, "\"" + tok + "\" is zero, so it is no pitch.");
            c = 1200.0 * std::log2(x);
        } else {
            return fail(n, "\"" + tok + "\" is not a pitch (cents have a dot, ratios a slash).");
        }
        if (!std::isfinite(c)) return fail(n, "\"" + tok + "\" is not a pitch Leia can read.");
        pitch.push_back(c);
        pitchLine.push_back(n);
    }
    if (state == 0) return fail(0, "The file has no scale in it: no description and no number of notes.");
    if (state == 1) return fail(0, "The file ends before the number of notes.");
    if (pitch.size() < count)
        return fail(0, "The file lists " + std::to_string(pitch.size()) + " of its " + std::to_string(count) + " notes.");
    (void)countLine;
    const double period = pitch.back();
    if (std::fabs(period - 1200.0) > 1.0)
        return fail(pitchLine.back(), "the last note, the period, is " + formatCents(period) +
                                          " cents; Leia's keys repeat every octave (1200 cents).");
    // Give each note the nearest key: 1/1 is key 0; notes lying exactly between two keys go last.
    TuningTable t;
    int owner[12];  // index into pitch of the note on each key; -2 = 1/1
    for (int& o : owner) o = -1;
    owner[0] = -2;
    t.mask = 1u;
    t.cents[0] = 0.0;
    auto centsOf = [&](int who) { return who == -2 ? 0.0 : pitch[static_cast<size_t>(who)]; };
    auto collide = [&](size_t i, unsigned k) {
        return fail(pitchLine[i], formatCents(pitch[i]) + " cents and " + formatCents(centsOf(owner[k])) +
                                      " cents fall nearest the same key; Leia's 12 keys hold one note each.");
    };
    std::vector<size_t> ties;
    for (size_t i = 0; i + 1 < pitch.size(); ++i) {
        const double c = pitch[i];
        if (c <= 1e-9 || c >= 1200.0 - 1e-9)
            return fail(pitchLine[i], formatCents(c) + " cents lies outside the octave above 1/1.");
        const double steps = c / 100.0, lo = std::floor(steps);
        if (std::fabs(steps - lo - 0.5) < 1e-6) { ties.push_back(i); continue; }
        unsigned k = static_cast<unsigned>(std::lround(steps));
        if (k == 12) k = 0;
        if (owner[k] != -1) return collide(i, k);
        owner[k] = static_cast<int>(i);
        t.mask = static_cast<uint16_t>(t.mask | (1u << k));
        t.cents[k] = c;
    }
    for (size_t i : ties) {
        const unsigned lo = static_cast<unsigned>(std::floor(pitch[i] / 100.0)), hi = (lo + 1u) % 12u;
        const unsigned cand[2] = {hi, lo};
        int pick = -1;
        for (unsigned k : cand)
            if (pick < 0 && owner[k] == -1 && (scaleMask >> k & 1u)) pick = static_cast<int>(k);
        for (unsigned k : cand)
            if (pick < 0 && owner[k] == -1) pick = static_cast<int>(k);
        if (pick < 0) return collide(i, lo);
        owner[pick] = static_cast<int>(i);
        t.mask = static_cast<uint16_t>(t.mask | (1u << pick));
        t.cents[pick] = pitch[i];
    }
    t.name = sanitizeTuningName(description);
    if (t.name.empty()) t.name = sanitizeTuningName(fileName);
    if (t.name.empty()) t.name = "Scala file";
    r.ok = true;
    r.table = t;
    r.notes = count;
    return r;
}

// ---- .kbm (checked when one sits next to the .scl) ------------------------------------------------------
struct KbmResult {
    bool ok = false;
    std::string error;
    unsigned mapSize = 0, first = 0, last = 127, middle = 60, reference = 69, octaveDegree = 0;
    double frequency = 440.0;
};

inline KbmResult parseKbm(const std::string& text) {
    KbmResult r;
    auto fail = [&](size_t line, const std::string& what) {
        r.ok = false;
        r.error = line ? "Line " + std::to_string(line) + ": " + what : what;
        return r;
    };
    const std::vector<std::string> lines = splitLines(text);
    std::vector<std::string> tok;
    std::vector<size_t> at;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (sclComment(lines[i])) continue;
        const std::string t = firstToken(lines[i]);
        if (t.empty()) continue;
        tok.push_back(t);
        at.push_back(i + 1);
    }
    if (tok.size() < 7)
        return fail(0, "The file ends before its 7 opening values (map size, first and last note, middle note, "
                       "reference note, frequency, octave degree).");
    unsigned v[7] = {};
    for (unsigned i = 0; i < 7; ++i) {
        if (i == 5) continue;
        if (!allDigits(tok[i]) || tok[i].size() > 6) return fail(at[i], "\"" + tok[i] + "\" should be a whole number.");
        v[i] = static_cast<unsigned>(std::stoul(tok[i]));
        if (i >= 1 && i <= 4 && v[i] > 127) return fail(at[i], "note " + tok[i] + " is outside MIDI's 0 to 127.");
    }
    if (!parseDecimal(tok[5], r.frequency) || r.frequency <= 0.0)
        return fail(at[5], "\"" + tok[5] + "\" should be the reference frequency in hertz, above 0.");
    r.mapSize = v[0]; r.first = v[1]; r.last = v[2]; r.middle = v[3]; r.reference = v[4]; r.octaveDegree = v[6];
    if (r.mapSize > 128) return fail(at[0], "a map of " + tok[0] + " keys is longer than MIDI's 128 notes.");
    std::vector<int> entry(r.mapSize, -1);  // -1 = x (silent)
    for (unsigned i = 0; i < r.mapSize && 7 + i < tok.size(); ++i) {
        const std::string& t = tok[7 + i];
        if (t == "x" || t == "X") continue;
        if (!allDigits(t) || t.size() > 6) return fail(at[7 + i], "\"" + t + "\" should be a scale degree or x.");
        entry[i] = static_cast<int>(std::stoul(t));
    }
    if (r.mapSize) {
        const int d = static_cast<int>(r.reference) - static_cast<int>(r.middle);
        const int m = static_cast<int>(r.mapSize);
        const int slot = ((d % m) + m) % m;
        if (entry[static_cast<size_t>(slot)] < 0)
            return fail(0, "The reference note (" + std::to_string(r.reference) + ") is marked x, silent; it needs a scale degree.");
    }
    r.ok = true;
    return r;
}

// ---- SAVE .SCL -------------------------------------------------------------------------------------------
// The .scl for the synth: 12 notes, one per key from the home key; keys outside the table stay at 100
// cents per step. With no table it is 12 equal steps, which puts a retuned synth back.
inline std::string sclText(const TuningTable& t, const std::string& fileName) {
    const std::string name = t.any() && !t.name.empty() ? t.name : std::string("12 equal steps");
    std::string o;
    o += "! " + fileName + ".scl\n";
    o += "! Written by Leia. 12 notes, one per key from the home key (KEY); load the .kbm of the same name with it.\n";
    o += name + "\n";
    o += " 12\n";
    o += "!\n";
    char buf[48];
    for (unsigned k = 1; k < 12; ++k) {
        std::snprintf(buf, sizeof buf, " %.3f\n", t.cents[k]);
        o += buf;
    }
    o += " 1200.000\n";
    return o;
}

// The .kbm that puts the .scl's 1/1 on the home key (tonic 0 = C, MIDI note 60 + tonic), at its
// 12-equal pitch from A = 440 Hz, so only the table's nudges change what the synth plays.
inline std::string kbmText(unsigned tonic, const std::string& fileName) {
    const unsigned middle = 60u + tonic % 12u;
    char freq[48];
    std::snprintf(freq, sizeof freq, "%.6f", 440.0 * std::pow(2.0, (static_cast<double>(middle) - 69.0) / 12.0));
    std::string o;
    o += "! " + fileName + ".kbm\n";
    o += "! Written by Leia: the .scl's 1/1 is the home key (KEY), MIDI note " + std::to_string(middle) + ".\n";
    o += "! Map size\n12\n";
    o += "! First MIDI note to retune\n0\n";
    o += "! Last MIDI note to retune\n127\n";
    o += "! Middle note, where scale degree 0 sits\n" + std::to_string(middle) + "\n";
    o += "! Reference note\n" + std::to_string(middle) + "\n";
    o += "! Its frequency in hertz (12 equal steps from A = 440)\n" + std::string(freq) + "\n";
    o += "! Scale degree of the octave\n12\n";
    o += "! One scale degree per key from the middle note\n";
    for (unsigned k = 0; k < 12; ++k) o += std::to_string(k) + "\n";
    return o;
}

}  // namespace tuning
