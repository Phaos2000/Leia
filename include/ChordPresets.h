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
    static const char* const kSkip[] = {"input", "inputchosen", "output", "outputchosen", "protectinput", "keyboardchannel", "sendchannel", "bypass", "theme", "zoom", "drawer", "window", "padwindow", "preset", "middlec",
                                        "knobname", "knobwait", "knobs", "knobchannel",
                                        "pads", "padchannel", "padcontrols",
                                        "pin", "pinname", "keepcc", "undocc", "storecc", "nextcc", "prevcc",
                                        "pageleftcc", "pagerightcc", "memitem", "memwrap", "export"};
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
        if (line.rfind("# Leia settings", 0) == 0 || line.rfind("# Pinned keys", 0) == 0 ||
            presetSkipsKey(key) || (!withKey && key == "tonic"))
            continue;
        o += line;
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
inline unsigned applyPresetText(const std::string& text, ChordRouter& r) {
    std::string kept;
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(start, end - start);
        start = end + 1;
        if (presetSkipsKey(lineKey(line))) continue;
        kept += line;
        kept += '\n';
    }
    r.map.resetAll();
    const unsigned bad = loadIni(kept, r);
    r.previous = VoicedChord{};
    r.dirty = true;
    return bad;
}

// ---- preset files ----------------------------------------------------------------------------------
// folder = the presets folder (normally <settings folder>\presets). Names must be sanitised already;
// every call checks again and refuses a name that is not its own sanitised form.
inline std::filesystem::path presetPath(const std::string& folder, const std::string& name) {
    return std::filesystem::path(folder) / (name + ".ini");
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
    if (folder.empty() || !std::filesystem::is_directory(folder, ec)) return names;
    for (std::filesystem::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2)) continue;
        const std::filesystem::path& p = it->path();
        std::string ext = p.extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext != ".ini") continue;
        const std::string stem = p.stem().string();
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
    std::filesystem::create_directories(folder, ec);
    if (!std::filesystem::is_directory(folder, ec)) return false;
    return ::writeFile(presetPath(folder, name).string(), text);  // the text one, not the PNG one
}

inline bool loadPresetFile(const std::string& folder, const std::string& name, std::string& text) {
    if (!presetExists(folder, name)) return false;
    return ::readFile(presetPath(folder, name).string(), text);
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

// Built-ins that were renamed (Q209: the Dream pop presets lost their song-title and coined names). A
// settings file keeps the name of the last preset loaded (preset=); an old name there is read as the new one.
struct BuiltinRename { const char* oldName; const char* newName; };
inline constexpr BuiltinRename kBuiltinOldNames[] = {
    {"Four-Calendar Cafe", "Lydian 11&13, wide"},
    {"Evangeline (Lydian, open)", "Lydian 9ths, drop 2&4"},
    {"Oil of Angels (Lydian, wide)", "Lydian 9ths, wide"},
    {"Pur (Lydian lush, open)", "Lydian 11&13, drop 2&4"},
    {"Cherry-coloured Funk", "Major 11&13, drop 2&4"},
    {"My Truth (lush, wide)", "Major 11&13, wide"},
    {"Know Who You Are at Every Age", "Major 9ths, drop 2&4"},
    {"Iceblink Luck (sus, wide)", "Major 9ths, wide"},
    {"Squeeze-Wax (Mixolydian, open)", "Mixolydian 9ths, drop 2&4"},
    {"Halo Drift (Mixolydian 9ths)", "Mixolydian 9ths, wide"},
    {"Road, River and Rail (lush)", "Mixolydian 11&13, drop 2&4"},
    {"Summerhead (Mixolydian, wide)", "Mixolydian 11&13, wide"},
    {"Heaven or Las Vegas", "Major 9ths, wide, bass"},
    {"Ella Megalast Burls Forever", "Lydian 9ths, wide, bass"},
    {"Pitch the Baby (Lydian, bass)", "Lydian 9ths, drop 2&4, bass"},
    {"Glassbloom (Lydian lush, wide)", "Lydian 11&13, wide, bass"},
    {"Lantern Tide (Lydian, open)", "Lydian 11&13, drop 2&4, bass"},
    {"Essence (sus2, open)", "Major 9ths, drop 2&4, bass"},
    {"Velvet Undertow (major, wide)", "Major 11&13, wide, bass"},
    {"Bluebeard (major lush, open)", "Major 11&13, drop 2&4, bass"},
    {"Mirrorlake (Mixolydian, open)", "Mixolydian 9ths, drop 2&4, bass"},
    {"Fifty-fifty Clown (Mixolydian)", "Mixolydian 9ths, wide, bass"},
    {"Snowglow (Mixolydian lush)", "Mixolydian 11&13, drop 2&4, bass"},
    {"Moth Choir (Mixolydian, wide)", "Mixolydian 11&13, wide, bass"},
    {"Wolf in the Breast (Dorian)", "Dorian 11&13, wide, bass"},
    {"Theft, and Wandering Around Lost", "Dorian 9ths, wide, bass"},
    {"Velvet Rain (Dorian, open)", "Dorian 9ths, drop 2&4, bass"},
    {"Amber Veil (Dorian lush, open)", "Dorian 11&13, drop 2&4, bass"},
    {"I Wear Your Ring (minor, wide)", "Minor 11&13, wide, bass"},
    {"Frostlight (minor 9ths, open)", "Minor 9ths, drop 2&4, bass"}};

// The name a settings file's preset= line means now: a renamed built-in's new name, else the name itself.
inline std::string currentPresetName(const std::string& name) {
    if (findBuiltin(name)) return name;
    for (const BuiltinRename& r : kBuiltinOldNames)
        if (name == r.oldName) return r.newName;
    return name;
}

}  // namespace chordsgui
