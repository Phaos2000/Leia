// Named chord presets for the Leia app: presets\<name>.ini next to the settings file.
// A preset is the chord part of the settings file, in the same key=value text: key, scale, colour,
// range, voicing, LEAD TO, mode (SMART / FREE), family, shape, snap, keys layout, bass, latch, strum,
// and the chosen chord of every note.
// Left out on purpose: the MIDI ports (input=, output=) and OFF (bypass=), so loading a preset never
// changes where notes come from or go to and never turns the chords on or off; the window lines
// (theme, zoom, last preset) and the middle-C name (middlec=), which belong to the window, not to a
// song; and the chord knob and the
// pads (knobname=, knobwait=, knobs=, knobchannel=, pads=, padchannel=, padcontrols=), which belong to
// the keyboard, so loading a preset leaves them as they are. Old presets with those lines load
// cleanly; the lines are ignored.
// Files are plain text the user may edit; unknown or broken lines are skipped and counted.
#pragma once

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "BuiltinPresets.h"
#include "ChordsGui.h"

namespace chordsgui {

inline constexpr size_t kPresetNameMax = 32;

inline std::vector<std::string> presetSaveChoices(unsigned tonic) {
    const std::string key = mpk225::kTonicNames[tonic % 12];
    return {"With KEY " + key + ": always plays in " + key, "Without KEY: plays in the KEY that is set when loaded"};
}

// A character that may be typed into a preset name (printable ASCII, nothing Windows forbids in file names).
inline bool presetNameChar(unsigned ch) {
    if (ch < 0x20 || ch > 0x7E) return false;
    switch (ch) {
        case '<': case '>': case ':': case '"': case '/': case '\\': case '|': case '?': case '*': return false;
        default: return true;
    }
}

inline bool reservedDeviceName(const std::string& name) {
    // CON, PRN, AUX, NUL, COM1-9, LPT1-9 are devices on Windows, also with an extension ("nul.txt").
    std::string base = name.substr(0, name.find('.'));
    while (!base.empty() && base.back() == ' ') base.pop_back();
    for (char& c : base) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (base == "CON" || base == "PRN" || base == "AUX" || base == "NUL") return true;
    return base.size() == 4 && (base.compare(0, 3, "COM") == 0 || base.compare(0, 3, "LPT") == 0) &&
           base[3] >= '1' && base[3] <= '9';
}

// The file-safe form of a typed name, or "" when nothing usable is left. Drops characters Windows
// forbids and control characters, trims spaces (both ends) and dots (the end), and keeps at most
// kPresetNameMax characters. Device names (CON, NUL, COM1 ...) and "." / ".." give "".
inline std::string sanitizePresetName(const std::string& typed) {
    std::string s;
    for (char c : typed)
        if (presetNameChar(static_cast<unsigned char>(c))) s += c;
    if (s.size() > kPresetNameMax) s.resize(kPresetNameMax);
    while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
    size_t a = 0;
    while (a < s.size() && s[a] == ' ') ++a;
    s.erase(0, a);
    if (s.empty() || reservedDeviceName(s)) return std::string();
    return s;
}

// One key typed into the name field: a character adds itself (when allowed and there is room),
// 8 (Backspace) removes the last one. Returns whether the name changed.
inline bool presetNameKey(std::string& name, unsigned ch) {
    if (ch == 8) {
        if (name.empty()) return false;
        name.pop_back();
        return true;
    }
    if (!presetNameChar(ch) || name.size() >= kPresetNameMax) return false;
    name += static_cast<char>(ch);
    return true;
}

// ---- preset text ---------------------------------------------------------------------------------
inline bool presetSkipsKey(const std::string& key) {
    // strumms: STRUM's RATE is how the player likes to strum, not part of a chord set (strum-plan.md 1.11).
    // tuning: OFF or SYNTH says what the synth can do, so it stays with the PC; the table itself
    // (tuningname, tuningkeys) is part of the preset. clockin, tempo, strumsync: the PC's clock setup
    // (strum-plan.md 2.4, M132); strumrate, RATE as a note value, is part of the preset's feel and travels with it.
    static const char* const kSkip[] = {"input", "inputchosen", "output", "outputchosen", "protectinput", "keyboardchannel", "sendchannel", "basschannel", "bypass", "theme", "controlcolours", "zoom", "drawer", "window", "padwindow", "preset", "middlec", "strumms", "tuning", "clockin", "tempo", "strumsync",
                                        "knobname", "knobwait", "knobs", "knobchannel",
                                        "pads", "padchannel", "padcontrols",
                                        "pin", "pinname", "keepcc", "undocc", "storecc", "nextcc", "prevcc",
                                        "pageleftcc", "pagerightcc", "memitem", "memwrap", "sketchstart", "export"};
    for (const char* s : kSkip)
        if (key == s) return true;
    return key.rfind("keys", 0) == 0;  // the play pad's lines belong to the PC, not to a chord set
}

inline std::string lineKey(const std::string& line) {
    size_t a = 0;
    while (a < line.size() && (line[a] == ' ' || line[a] == '\t')) ++a;
    const size_t eq = line.find('=', a);
    if (eq == std::string::npos || line[a] == '#' || line[a] == ';') return std::string();
    std::string key = line.substr(a, eq - a);
    while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
    for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return key;
}

// The preset file text for the router's chord setup. Without the KEY (withKey false) there is no
// tonic= line, so the preset plays in whatever KEY the window is set to, like a built-in; everything
// else stays, so at the same KEY it plays exactly the same notes.
inline std::string presetText(const ChordRouter& r, bool withKey = true) {
    const std::string all = saveIni(r);
    std::string o = "# Leia preset. Plain text, same lines as the settings file; ports, OFF, knob and pads are not kept.\n";
    if (!withKey) o += "# No KEY: plays in the KEY the window is set to.\n";
    size_t start = 0;
    while (start < all.size()) {
        size_t end = all.find('\n', start);
        if (end == std::string::npos) end = all.size();
        const std::string line = all.substr(start, end - start);
        start = end + 1;
        const std::string key = lineKey(line);
        if (line.rfind("# Leia settings", 0) == 0 || line.rfind("# Pinned keys", 0) == 0 || line.rfind("# Assigned keys", 0) == 0 ||
            presetSkipsKey(key) || (!withKey && key == "tonic"))
            continue;
        o += line == "mode=sketch" ? "mode=smart" : line;
        o += '\n';
    }
    return o;
}

// Whether a preset text sets the KEY (has a tonic= line): old presets and those saved with the KEY do.
// One without plays in the current KEY.
inline bool presetTextHasKey(const std::string& text) {
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        start = end + 1;
        if (lineKey(line) == "tonic") return true;
    }
    return false;
}

// Puts a preset's chord setup into the router. Every note's chosen chord is cleared first (a preset
// lists only the notes that have one). Ports, OFF, window, knob and pad lines in the text are
// ignored. Returns how many lines were not understood (they are skipped).
// The caller releases sounding notes first (ChordRouter::stop) and only on the thread that sends MIDI.
inline constexpr size_t kPresetMaxBytes = 65536;
struct PresetReadReport {
    unsigned bad = 0, understood = 0;
    bool newer = false;
    std::string firstError, fatal;
};
inline std::string versionedPresetText(const ChordRouter& r, bool withKey = true) {
    return "leia-preset=1\n" + presetText(r, withKey);
}
inline bool validPresetUtf8(const std::string& text) {
    for (size_t i = 0; i < text.size();) {
        unsigned c = static_cast<unsigned char>(text[i++]);
        if (c < 128) continue;
        unsigned n = 0, cp = 0, minimum = 0;
        if (c >= 194 && c <= 223) { n = 1; cp = c & 31; minimum = 128; }
        else if (c >= 224 && c <= 239) { n = 2; cp = c & 15; minimum = 2048; }
        else if (c >= 240 && c <= 244) { n = 3; cp = c & 7; minimum = 65536; }
        else return false;
        if (text.size() - i < n) return false;
        while (n--) { c = static_cast<unsigned char>(text[i++]); if ((c & 192) != 128) return false; cp = (cp << 6) | (c & 63); }
        if (cp < minimum || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
    }
    return true;
}
inline bool preparePresetText(const std::string& text, std::string& kept, PresetReadReport& report) {
    report = PresetReadReport{}; kept.clear();
    if (text.size() > kPresetMaxBytes) { report.fatal = "Preset exceeds 64 KB"; return false; }
    if (text.compare(0, 2, "\xFF\xFE") == 0 || text.compare(0, 2, "\xFE\xFF") == 0 || text.find(char(0)) != std::string::npos) {
        report.fatal = "UTF-16 or binary preset: save as UTF-8 text"; return false;
    }
    if (!validPresetUtf8(text)) { report.fatal = "Invalid UTF-8 preset text"; return false; }
    const size_t bom = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3u : 0u;
    std::istringstream in(text.substr(bom)); std::string line; unsigned lineNo = 0; bool versionSeen = false;
    while (std::getline(in, line)) {
        ++lineNo;
        while (!line.empty() && std::isspace(static_cast<unsigned char>(line.back()))) line.pop_back();
        size_t start = 0; while (start < line.size() && std::isspace(static_cast<unsigned char>(line[start]))) ++start;
        line.erase(0, start); const std::string key = lineKey(line);
        if (key == "leia-preset") {
            const size_t eq = line.find(61); std::string v = line.substr(eq + 1);
            while (!v.empty() && std::isspace(static_cast<unsigned char>(v.front()))) v.erase(0, 1);
            bool valid = !versionSeen && !v.empty() && v.size() <= 9; unsigned version = 0;
            for (char ch : v) { if (ch < 48 || ch > 57) { valid = false; break; } version = version * 10 + static_cast<unsigned>(ch - 48); }
            if (!valid || version == 0) { report.fatal = "Line " + std::to_string(lineNo) + ": invalid preset version"; return false; }
            report.newer = version > 1; versionSeen = true;
        } else if (!presetSkipsKey(key)) kept += line;
        kept += char(10);  // preserve original line numbers, including skipped metadata
    }
    return true;
}

inline unsigned applyPresetText(const std::string& text, ChordRouter& r, PresetReadReport* details = nullptr) {
    PresetReadReport report; std::string kept;
    if (!preparePresetText(text, kept, report)) {
        report.bad = 1; if (details) *details = report; return 1;
    }
    r.map.resetAll();
    // A preset older than STRUM release 1 has no strumdirection= or strumlength=: it plays UP and RING.
    // RATE in milliseconds (strumms) is not in presets and stays as the player set it; RATE as a note value
    // (strumrate=) is, and a preset without it plays the default 1/128 TRIPLET. ALTERNATE starts again at UP.
    r.humanize = false;
    r.strumDir = StrumDirection::Up;
    r.strumLength = StrumLength::Ring;
    r.strumRate = kNoteValueDefault;
    r.resetAlternate();
    r.tuning.clear();  // an untuned preset plays 12 equal steps; a tuned one brings its own table
    const unsigned bad = loadIni(kept, r, &report.firstError, &report.understood); report.bad = bad; if (details) *details = report;
    r.previous = VoicedChord{};
    r.dirty = true;
    return bad;
}

// Browsing changes harmony, not the player's current performance setup.
// Keep the full preset parser for explicit INIT/UNDO and legacy file validation.
inline unsigned applyBrowsingPresetText(const std::string& text, ChordRouter& r, PresetReadReport* details = nullptr) {
    const auto layout = r.layout;
    const bool snap = r.snap, bass = r.bassNote, latch = r.latch, human = r.humanize, strum = r.strum;
    const auto direction = r.strumDir;
    const auto length = r.strumLength;
    const auto rate = r.strumRate;
    const unsigned bad = applyPresetText(text, r, details);
    r.layout = layout; r.snap = snap; r.bassNote = bass; r.latch = latch;
    r.humanize = human; r.strum = strum; r.strumDir = direction; r.strumLength = length; r.strumRate = rate;
    return bad;
}

// Initialize through the same preset field boundary as save/load. Default chord
// settings are independent of the user's MIDI ports, channels, controls and pins.
// The caller stops generated notes first, just as with a preset load.
inline unsigned initPreset(ChordRouter& r) {
    ChordRouter defaults;
    applyAppDefaults(defaults);
    return applyPresetText(presetText(defaults), r);
}

// ---- preset files ----------------------------------------------------------------------------------
// folder = the presets folder (normally <settings folder>\presets). Names must be sanitised already;
// every call checks again and refuses a name that is not its own sanitised form.
inline std::filesystem::path presetPath(const std::string& folder, const std::string& name) {
    return std::filesystem::u8path(folder) / (name + ".ini");
}

inline bool presetNameOk(const std::string& name) { return !name.empty() && sanitizePresetName(name) == name; }

inline bool presetExists(const std::string& folder, const std::string& name) {
    if (!presetNameOk(name) || folder.empty()) return false;
    std::error_code ec;
    return std::filesystem::is_regular_file(presetPath(folder, name), ec);
}

// Saved preset names, sorted without regard to case.
inline std::vector<std::string> listPresets(const std::string& folder) {
    std::vector<std::string> names;
    std::error_code ec;
    if (folder.empty() || !std::filesystem::is_directory(std::filesystem::u8path(folder), ec)) return names;
    for (std::filesystem::directory_iterator it(std::filesystem::u8path(folder), ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2)) continue;
        const std::filesystem::path& p = it->path();
        std::string ext = p.extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext != ".ini") continue;
        const std::string stem = p.stem().u8string();
        if (presetNameOk(stem)) names.push_back(stem);
    }
    auto low = [](std::string s) {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    std::sort(names.begin(), names.end(), [&](const std::string& a, const std::string& b) {
        const std::string la = low(a), lb = low(b);
        return la != lb ? la < lb : a < b;
    });
    return names;
}

// Writes the preset (making the folder when needed). The caller decides about overwriting: the window
// shows OVERWRITE before it saves over an existing preset.
inline bool savePreset(const std::string& folder, const std::string& name, const std::string& text) {
    if (!presetNameOk(name) || folder.empty()) return false;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(folder), ec);
    if (!std::filesystem::is_directory(std::filesystem::u8path(folder), ec)) return false;
    return ::writeFile(presetPath(folder, name).u8string(), text);  // the text one, not the PNG one
}

inline bool loadPresetFile(const std::string& folder, const std::string& name, std::string& text, std::string* error = nullptr) {
    if (error) error->clear();
    if (!presetExists(folder, name)) return false;
    std::ifstream in(presetPath(folder, name), std::ios::binary); if (!in) return false;
    std::string data(kPresetMaxBytes + 1, char(0));
    in.read(&data[0], static_cast<std::streamsize>(data.size()));
    if (in.bad()) return false; data.resize(static_cast<size_t>(in.gcount()));
    PresetReadReport report; std::string kept;
    if (!preparePresetText(data, kept, report)) { if (error) *error = report.fatal; return false; }
    if (data.compare(0, 3, "\xEF\xBB\xBF") == 0) data.erase(0, 3);
    text = std::move(data); return true;
}

inline std::string sharedPresetText(const ChordRouter& r, const std::string& name, bool withKey) {
    const std::string safe = sanitizePresetName(name);
    return "leia-preset=1\n# Preset name: " + (safe.empty() ? std::string("Imported preset") : safe) + "\n" + presetText(r, withKey);
}
inline std::string sharedPresetName(const std::string& text) {
    std::istringstream in(text); std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("# Preset name: ", 0) == 0) {
            const std::string n = sanitizePresetName(line.substr(15));
            if (!n.empty()) return n;
        }
    }
    return "Imported preset";
}
inline bool validateSharedPreset(const std::string& text, PresetReadReport& report) {
    ChordRouter scratch; applyAppDefaults(scratch);
    const unsigned bad = applyPresetText(text, scratch, &report);
    if (!report.fatal.empty() || (bad && !report.newer)) return false;
    std::string kept; PresetReadReport prep;
    if (!preparePresetText(text, kept, prep)) return false;
    std::istringstream in(kept); std::string line; unsigned metadata = 0;
    while (std::getline(in, line)) { const auto key = lineKey(line); if (key == "chordnames" || key == "choicekeys") ++metadata; }
    if (report.understood <= metadata) { report.fatal = "No chord settings found in copied text"; return false; }
    if (scratch.map.unavailableChoices()) { report.fatal = "A chosen chord is unavailable"; return false; }
    return true;
}
inline std::string importedPresetName(const std::string& requested, const std::vector<std::string>& used) {
    std::string base = sanitizePresetName(requested); if (base.empty()) base = "Imported preset";
    for (unsigned i = 1; i <= 10000; ++i) {
        const std::string suffix = i == 1 ? std::string() : " (" + std::to_string(i) + ")";
        const std::string name = sanitizePresetName(base.substr(0, kPresetNameMax - suffix.size()) + suffix);
        if (name.empty()) continue;
        const std::string folded = lower(name); bool taken = false;
        for (const auto& n : used) if (lower(n) == folded) { taken = true; break; }
        for (const auto& p : kBuiltinPresets) if (lower(p.name) == folded) { taken = true; break; }
        if (!taken) return name;
    }
    return std::string();
}
inline bool deletePreset(const std::string& folder, const std::string& name) {
    if (!presetExists(folder, name)) return false;
    std::error_code ec;
    return std::filesystem::remove(presetPath(folder, name), ec) && !ec;
}

// ---- built-in presets --------------------------------------------------------------------------------
// The library in include\BuiltinPresets.h (generated, read-only, inside the exe; never written to the
// presets folder). A built-in has no KEY line, so it plays in the KEY the window is set to. The picker
// shows it in its group's pop-out (PresetMenu.h); the status line says "<group>: <name>", and ':'
// cannot be in a saved name, so the two never mix.
inline const BuiltinPreset* findBuiltin(const std::string& name) {
    for (const BuiltinPreset& p : kBuiltinPresets)
        if (name == p.name) return &p;
    return nullptr;
}

// "<group>: <name>", for the status line. The picker itself is a tree of pop-outs (PresetMenu.h).
inline std::string builtinLabel(const BuiltinPreset& p) { return std::string(p.group) + ": " + p.name; }

// Built-ins that were renamed or cut. Q209 took the song-title and coined names off the Dream pop
// presets; the preset audit (.goal\preset-audit.md, 253 -> 127 presets, 126 after Q224) renamed the words lush, open
// and smooth and cut the rest. A settings file keeps the name of the last preset loaded (preset=); an
// old name there loads the kept preset named here: the same preset under its new name, or for a cut one
// the nearest kept preset with the same scale and extensions (the same chord shape for Planing). None
// of the old names is a built-in name today (tests\test_chords_gui.cpp checks this).
struct BuiltinRename { const char* oldName; const char* newName; };
inline constexpr BuiltinRename kBuiltinOldNames[] = {
    // Q209: Dream pop song-title and coined names, pointed at what is kept now.
    {"Four-Calendar Cafe", "Lydian 11&13, wide"},
    {"Evangeline (Lydian, open)", "Lydian 9ths, drop 2&4"},
    {"Oil of Angels (Lydian, wide)", "Lydian 9ths, wide"},
    {"Pur (Lydian lush, open)", "Lydian 11&13, drop 2&4, bass"},
    {"Cherry-coloured Funk", "Major 11&13, drop 2&4"},
    {"My Truth (lush, wide)", "Major 11&13, drop 2&4"},
    {"Know Who You Are at Every Age", "Major 9ths, drop 2&4"},
    {"Iceblink Luck (sus, wide)", "Major 9ths, wide"},
    {"Squeeze-Wax (Mixolydian, open)", "Mixolydian 9ths, wide"},
    {"Halo Drift (Mixolydian 9ths)", "Mixolydian 9ths, wide"},
    {"Road, River and Rail (lush)", "Mixolydian 11&13, drop 2&4"},
    {"Summerhead (Mixolydian, wide)", "Mixolydian 11&13, wide"},
    {"Heaven or Las Vegas", "Major 9ths, wide"},
    {"Ella Megalast Burls Forever", "Lydian 9ths, wide, bass"},
    {"Pitch the Baby (Lydian, bass)", "Lydian 9ths, wide, bass"},
    {"Glassbloom (Lydian lush, wide)", "Lydian 11&13, wide"},
    {"Lantern Tide (Lydian, open)", "Lydian 11&13, drop 2&4, bass"},
    {"Essence (sus2, open)", "Major 9ths, drop 2&4, bass"},
    {"Velvet Undertow (major, wide)", "Sunday six-nine, wide"},
    {"Bluebeard (major lush, open)", "Gospel major 11&13, drop 2&4"},
    {"Mirrorlake (Mixolydian, open)", "Gospel Mixolydian 9ths, drop 2&4"},
    {"Fifty-fifty Clown (Mixolydian)", "Mixolydian 9ths, wide"},
    {"Snowglow (Mixolydian lush)", "Mixolydian 11&13, drop 2&4"},
    {"Moth Choir (Mixolydian, wide)", "Mixolydian 11&13, wide"},
    {"Wolf in the Breast (Dorian)", "Dorian 11&13, wide, bass"},
    {"Theft, and Wandering Around Lost", "Dorian 9ths, wide, bass"},
    {"Velvet Rain (Dorian, open)", "Gospel Dorian 9ths, drop 2&4"},
    {"Amber Veil (Dorian lush, open)", "Gospel Dorian 11&13, drop 2&4"},
    {"I Wear Your Ring (minor, wide)", "Minor 11&13, wide, bass"},
    {"Frostlight (minor 9ths, open)", "Minor 9ths, drop 2&4, bass"},
    // Preset audit, Jazz (85 -> 15).
    {"Major lush, rootless", "Bossa major 11&13"},
    {"Major 9ths, drop 2", "Gospel major 9ths, drop 2"},
    {"Major lush, drop 2", "Major 11&13, drop 2"},
    {"Major 9ths, smooth", "Major 9ths, rootless"},
    {"Major lush, smooth", "Major 11&13, drop 2"},
    {"Major 9ths, open", "Major 9ths, drop 2&4"},
    {"Major lush, open", "Major 11&13, drop 2&4"},
    {"Major 7ths, rootless", "Highlife 7ths, drop 2&4"},
    {"Major 7ths, drop 2", "Highlife 7ths, drop 2&4"},
    {"Dorian lush, rootless", "Bossa Dorian 11&13"},
    {"Dorian 9ths, drop 2", "Dorian 9ths, rootless"},
    {"Dorian lush, drop 2", "Dorian 11&13, drop 2&4"},
    {"Dorian 9ths, smooth", "Dorian 9ths, rootless"},
    {"Dorian lush, smooth", "Dorian 11&13, drop 2&4"},
    {"Dorian 9ths, open", "Gospel Dorian 9ths, drop 2&4"},
    {"Dorian lush, open", "Dorian 11&13, drop 2&4"},
    {"Dorian 7ths, rootless", "Dorian 7ths, voice-led"},
    {"Dorian 7ths, drop 2", "Dorian 7ths, voice-led"},
    {"Mixolydian lush, rootless", "Mixolydian 11&13, voice-led"},
    {"Mixolydian 9ths, drop 2", "Mixolydian 9ths, rootless"},
    {"Mixolydian lush, drop 2", "Mixolydian 11&13, voice-led"},
    {"Mixolydian 9ths, smooth", "Mixolydian 9ths, rootless"},
    {"Mixolydian lush, smooth", "Mixolydian 11&13, voice-led"},
    {"Mixolydian 9ths, open", "Gospel Mixolydian 9ths, drop 2&4"},
    {"Mixolydian lush, open", "Mixolydian 11&13, drop 2&4"},
    {"Mixolydian 7ths, rootless", "Mixolydian 9ths, rootless"},
    {"Mixolydian 7ths, drop 2", "Mixolydian 9ths, rootless"},
    {"Lydian 9ths, rootless", "Lydian 9ths, drop 2&4"},
    {"Lydian lush, rootless", "Lydian 11&13, rootless"},
    {"Lydian 9ths, drop 2", "Lydian 9ths, drop 2&4"},
    {"Lydian lush, drop 2", "Lydian 11&13, rootless"},
    {"Lydian 9ths, smooth", "Lydian 9ths, drop 2&4"},
    {"Lydian lush, smooth", "Lydian 11&13, rootless"},
    {"Lydian 9ths, open", "Lydian 9ths, drop 2&4"},
    {"Lydian lush, open", "Lydian 11&13, rootless"},
    {"Lydian 7ths, rootless", "Lydian 11&13, rootless"},
    {"Lydian 7ths, drop 2", "Lydian 9ths, drop 2&4"},
    {"Melodic minor lush, rootless", "Bossa melodic minor 11&13"},
    {"Melodic minor 9ths, drop 2", "Melodic minor 9ths, rootless"},
    {"Melodic minor lush, drop 2", "Melodic minor 11&13, drop 2"},
    {"Melodic minor 9ths, smooth", "Melodic minor 9ths, rootless"},
    {"Melodic minor lush, smooth", "Melodic minor 11&13, drop 2"},
    {"Melodic minor 9ths, open", "Melodic minor 9ths, rootless"},
    {"Melodic minor lush, open", "Melodic minor 11&13, drop 2"},
    {"Melodic minor 7ths, rootless", "Melodic minor 9ths, rootless"},
    {"Melodic minor 7ths, drop 2", "Melodic minor 11&13, drop 2"},
    {"Minor lush, rootless", "Bossa minor 11&13"},
    {"Minor 9ths, drop 2", "Minor 9ths, rootless"},
    {"Minor lush, drop 2", "Bossa minor 11&13"},
    {"Minor 9ths, smooth", "Minor 9ths, voice-led"},
    {"Minor lush, smooth", "Bossa minor 11&13"},
    {"Minor 9ths, open", "Gospel minor 9ths, drop 2&4"},
    {"Minor lush, open", "Bossa minor 11&13"},
    {"Minor 7ths, rootless", "Minor 7ths, drop 2&4"},
    {"Minor 7ths, drop 2", "Minor 7ths, drop 2&4"},
    // Preset audit, Planing (the FREE presets that were in Jazz, 21 -> 12).
    {"Parallel maj7, smooth", "Parallel maj7, voice-led"},
    {"Parallel maj9, open", "Parallel maj9, drop 2&4"},
    {"Parallel maj13, drop 2", "Parallel maj9, drop 2&4"},
    {"Parallel m9, smooth", "Parallel m9, voice-led"},
    {"Parallel m11, open", "Parallel m11, drop 2&4"},
    {"Parallel m13, rootless", "Parallel m11, drop 2&4"},
    {"Parallel 7#11, drop 2", "Parallel 9, rootless"},
    {"Parallel 7b9, drop 2", "Parallel 7#9, close"},
    {"Parallel 7#9b13, rootless", "Parallel 7#9, close"},
    {"Parallel 9sus4, open", "Parallel 9sus4, drop 2&4"},
    {"Parallel 7b9sus4, drop 2", "Parallel 9sus4, drop 2&4"},
    {"Parallel six-nine, open", "Parallel six-nine, drop 2&4"},
    {"Parallel minor six-nine, drop 2", "Parallel m9, voice-led"},
    {"Parallel six-nine #11, wide", "Parallel six-nine, drop 2&4"},
    {"Parallel quartal, close", "Parallel quartal, drop 2&4"},
    {"Parallel quartal, open", "Parallel quartal, drop 2&4"},
    // Preset audit, Gospel (33 -> 13). "smooth" with BASS on played close.
    {"Gospel major 7ths, smooth", "Gospel major 7ths, close"},
    {"Gospel major 7ths, open", "Gospel major 7ths, close"},
    {"Gospel major 9ths, smooth", "Gospel major 9ths, drop 2&4"},
    {"Gospel major 9ths, open", "Gospel major 9ths, drop 2&4"},
    {"Gospel major lush, smooth", "Gospel major 11&13, drop 2&4"},
    {"Gospel major lush, open", "Gospel major 11&13, drop 2&4"},
    {"Gospel Mixolydian 7ths, smooth", "Gospel Mixolydian 9ths, drop 2&4"},
    {"Gospel Mixolydian 7ths, open", "Gospel Mixolydian 9ths, drop 2&4"},
    {"Gospel Mixolydian 9ths, smooth", "Gospel Mixolydian 9ths, drop 2&4"},
    {"Gospel Mixolydian 9ths, open", "Gospel Mixolydian 9ths, drop 2&4"},
    {"Gospel Mixolydian 9ths, drop 2", "Gospel Mixolydian 9ths, drop 2&4"},
    {"Gospel Mixolydian lush, smooth", "Mixolydian 11&13, voice-led"},
    {"Gospel Mixolydian lush, open", "Mixolydian 11&13, drop 2&4"},
    {"Gospel minor 7ths, smooth", "Minor 7ths, drop 2&4"},
    {"Gospel minor 7ths, open", "Minor 7ths, drop 2&4"},
    {"Gospel minor 9ths, smooth", "Gospel minor 9ths, drop 2&4"},
    {"Gospel minor 9ths, open", "Gospel minor 9ths, drop 2&4"},
    {"Gospel minor 9ths, drop 2", "Gospel minor 9ths, drop 2&4"},
    {"Gospel minor lush, smooth", "Bossa minor 11&13"},
    {"Gospel minor lush, open", "Bossa minor 11&13"},
    {"Gospel Dorian 7ths, smooth", "Dorian 7ths, voice-led"},
    {"Gospel Dorian 7ths, open", "Dorian 7ths, voice-led"},
    {"Gospel Dorian 9ths, smooth", "Gospel Dorian 9ths, drop 2&4"},
    {"Gospel Dorian 9ths, open", "Gospel Dorian 9ths, drop 2&4"},
    {"Gospel Dorian 9ths, drop 2", "Gospel Dorian 9ths, drop 2&4"},
    {"Gospel Dorian lush, smooth", "Gospel Dorian 11&13, drop 2&4"},
    {"Gospel Dorian lush, open", "Gospel Dorian 11&13, drop 2&4"},
    // Preset audit, Bossa (9 -> 9, lush renamed 11&13).
    {"Bossa major lush", "Bossa major 11&13"},
    {"Bossa Dorian lush", "Bossa Dorian 11&13"},
    {"Bossa minor lush", "Bossa minor 11&13"},
    {"Bossa melodic minor lush", "Bossa melodic minor 11&13"},
    {"Bossa tritone subs, lush", "Bossa tritone subs, 11&13"},
    // Preset audit, Melancholy (45 -> 15, "Sad" dropped, Phrygian 9ths cut).
    {"Sad minor triads, wide", "Minor triads, wide"},
    {"Sad minor triads, open", "Minor triads, wide"},
    {"Sad minor triads, smooth", "Minor triads, wide"},
    {"Sad minor 7ths, wide", "Minor 7ths, drop 2&4"},
    {"Sad minor 7ths, open", "Minor 7ths, drop 2&4"},
    {"Sad minor 7ths, smooth", "Minor 7ths, drop 2&4"},
    {"Sad minor 9ths, wide", "Minor 9ths, voice-led"},
    {"Sad minor 9ths, open", "Minor 9ths, drop 2&4, bass"},
    {"Sad minor 9ths, smooth", "Minor 9ths, voice-led"},
    {"Sad Dorian triads, wide", "Dorian triads, drop 2&4"},
    {"Sad Dorian triads, open", "Dorian triads, drop 2&4"},
    {"Sad Dorian triads, smooth", "Dorian triads, drop 2&4"},
    {"Sad Dorian 7ths, wide", "Dorian 7ths, voice-led"},
    {"Sad Dorian 7ths, open", "Dorian 7ths, voice-led"},
    {"Sad Dorian 7ths, smooth", "Dorian 7ths, voice-led"},
    {"Sad Dorian 9ths, wide", "Dorian 9ths, wide"},
    {"Sad Dorian 9ths, open", "Dorian 9ths, wide"},
    {"Sad Dorian 9ths, smooth", "Dorian 9ths, wide"},
    {"Sad Phrygian triads, wide", "Phrygian triads, wide"},
    {"Sad Phrygian triads, open", "Phrygian triads, wide"},
    {"Sad Phrygian triads, smooth", "Phrygian triads, voice-led"},
    {"Sad Phrygian 7ths, wide", "Phrygian 7ths, drop 2&4"},
    {"Sad Phrygian 7ths, open", "Phrygian 7ths, drop 2&4"},
    {"Sad Phrygian 7ths, smooth", "Phrygian dominant 7ths"},
    {"Sad Phrygian 9ths, wide", "Phrygian 7ths, drop 2&4"},
    {"Sad Phrygian 9ths, open", "Phrygian 7ths, drop 2&4"},
    {"Sad Phrygian 9ths, smooth", "Phrygian 7ths, drop 2&4"},
    {"Sad harmonic minor triads, wide", "Harmonic minor triads, wide"},
    {"Sad harmonic minor triads, open", "Harmonic minor triads, wide"},
    {"Harmonic minor triads, smooth", "Harmonic minor triads, wide"},
    {"Sad harmonic minor 7ths, wide", "Harmonic minor 7ths, drop 2&4"},
    {"Sad harmonic minor 7ths, open", "Harmonic minor 7ths, drop 2&4"},
    {"Sad harmonic minor 7ths, smooth", "Harmonic minor 7ths, drop 2&4"},
    {"Sad harmonic minor 9ths, wide", "Harmonic minor 9ths, voice-led"},
    {"Sad harmonic minor 9ths, open", "Harmonic minor 9ths, voice-led"},
    {"Sad harmonic minor 9ths, smooth", "Harmonic minor 9ths, voice-led"},
    {"Sad pentatonic triads, wide", "Minor pentatonic triads, wide"},
    {"Sad pentatonic triads, open", "Minor pentatonic triads, wide"},
    {"Sad pentatonic triads, smooth", "Minor pentatonic triads, wide"},
    {"Sad pentatonic 7ths, wide", "Minor pentatonic 7ths, drop 2&4"},
    {"Sad pentatonic 7ths, open", "Minor pentatonic 7ths, drop 2&4"},
    {"Sad pentatonic 7ths, smooth", "Minor pentatonic 7ths, drop 2&4"},
    {"Sad pentatonic 9ths, wide", "Minor pentatonic 9ths, voice-led"},
    {"Sad pentatonic 9ths, open", "Minor pentatonic 9ths, voice-led"},
    {"Sad pentatonic 9ths, smooth", "Minor pentatonic 9ths, voice-led"},
    // Preset audit, Dream pop (30 -> 15): the cut ones under their Q209 names.
    {"Lydian 11&13, drop 2&4", "Lydian 11&13, drop 2&4, bass"},
    {"Major 11&13, wide", "Major 11&13, drop 2&4"},
    {"Mixolydian 9ths, drop 2&4", "Mixolydian 9ths, wide"},
    {"Major 9ths, wide, bass", "Major 9ths, wide"},
    {"Lydian 9ths, drop 2&4, bass", "Lydian 9ths, wide, bass"},
    {"Lydian 11&13, wide, bass", "Lydian 11&13, wide"},
    {"Major 11&13, wide, bass", "Sunday six-nine, wide"},
    {"Major 11&13, drop 2&4, bass", "Gospel major 11&13, drop 2&4"},
    {"Mixolydian 9ths, drop 2&4, bass", "Gospel Mixolydian 9ths, drop 2&4"},
    {"Mixolydian 9ths, wide, bass", "Mixolydian 9ths, wide"},
    {"Mixolydian 11&13, drop 2&4, bass", "Mixolydian 11&13, drop 2&4"},
    {"Mixolydian 11&13, wide, bass", "Mixolydian 11&13, wide"},
    {"Dorian 9ths, drop 2&4, bass", "Gospel Dorian 9ths, drop 2&4"},
    {"Dorian 11&13, drop 2&4, bass", "Gospel Dorian 11&13, drop 2&4"},
    // Preset audit, the other groups.
    {"Amen cadence, open", "Amen cadence, drop 2&4"},
    {"Hymn, Dorian, close", "Chant, Dorian triads"},
    {"Organum fifths, Lydian", "Organum fifths, Dorian"},
    {"Freygish 7ths, wide (approx.)", "Byzantine chromatic (approx.)"},
    // Q224: Freygish plays what Hijaz plays on a piano; Hijaz (approx.) says "Also: Freygish (klezmer)."
    {"Freygish, wide (approx.)", "Hijaz (approx.)"},
    {"Freygish (approx.)", "Hijaz (approx.)"},
    {"Slendro-like, open (approx.)", "Slendro-like, drop 2&4 (approx.)"},
    {"In scale (approx.)", "Japanese In (approx.)"},
    {"Yo scale (approx.)", "Japanese Yo (approx.)"},
    {"Highlife 7ths, open", "Highlife 7ths, drop 2&4"}};

// The name a settings file's preset= line means now: a renamed built-in's new name, else the name itself.
inline std::string currentPresetName(const std::string& name) {
    if (findBuiltin(name)) return name;
    for (const BuiltinRename& r : kBuiltinOldNames)
        if (name == r.oldName) return r.newName;
    return name;
}

}  // namespace chordsgui
