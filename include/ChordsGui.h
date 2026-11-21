// MPK225 Chords window, drawn pixel by pixel on a 720x542 canvas of 16 palette colours (no Windows code).
// The Windows app (tools/mpk225_chords_app_win.cpp) fills a View from the router, renders it here and
// blits the canvas scaled 1x / 1.5x / 2x. tests/test_chords_gui.cpp renders the same View on the host and
// writes the PNG mockups. Design notes: design/chords-gui/DESIGN.md.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

#include "ChordsGuiFont.h"
#include "ChordsGuiIcon.h"
#include "ChordsGuiModel.h"

namespace chordsgui {

inline constexpr int kW = 720, kH = 542;

// ---- palettes ------------------------------------------------------------------------------------
// Sixteen roles; each theme gives every role one colour, and nothing else is ever drawn.
enum Role : uint8_t {
    R_LINE, R_BG, R_FACE, R_FACE_HI, R_FACE_LO, R_TEXT, R_TEXT_DIM, R_HEAD,
    R_HEAD_TEXT, R_DISP_BG, R_DISP_OFF, R_DISP_MID, R_DISP_ON, R_ACCENT, R_OK, R_ERR
};
inline constexpr const char* kRoleNames[16] = {"LINE",      "BG",      "FACE",     "FACE_HI",  "FACE_LO",  "TEXT",
                                               "TEXT_DIM",  "HEAD",    "HEAD_TEXT", "DISP_BG", "DISP_OFF", "DISP_MID",
                                               "DISP_ON",   "ACCENT",  "OK",       "ERR"};

// Dark: graphite panel, oxblood title bar, teal vacuum-fluorescent display, amber accent.
inline constexpr uint32_t kPaletteDark[16] = {
    0x000000, 0x101215, 0x1f2227, 0x3a3f47, 0x0a0b0d, 0xc4c8ce, 0x6e747c, 0x5c1812,
    0xf0ece4, 0x050807, 0x102620, 0x2f9c84, 0x72f2d2, 0xf0a032, 0x58d068, 0xff4a36,
};
// Light: warm grey panel, navy title bar, green reflective LCD, orange accent.
inline constexpr uint32_t kPaletteLight[16] = {
    0x141414, 0x9c988c, 0xc9c4b6, 0xeae6da, 0x7a766a, 0x18181a, 0x5e5a50, 0x24306a,
    0xf2eee2, 0xa8b86a, 0x98a85e, 0x4a5628, 0x1c2410, 0xc8501a, 0x2e8a3a, 0xb82418,
};
inline const uint32_t* palette(bool light) { return light ? kPaletteLight : kPaletteDark; }

// ---- canvas --------------------------------------------------------------------------------------
struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};
inline Rect inset(Rect a, int d) { return Rect{a.x + d, a.y + d, a.w - 2 * d, a.h - 2 * d}; }

struct Canvas {
    int w, h;
    std::vector<uint8_t> px;
    explicit Canvas(int width = kW, int height = kH, uint8_t c = R_BG)
        : w(width), h(height), px(static_cast<size_t>(width) * static_cast<size_t>(height), c) {}
    void set(int x, int y, uint8_t c) {
        if (x >= 0 && y >= 0 && x < w && y < h) px[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] = c;
    }
    uint8_t at(int x, int y) const {
        return (x >= 0 && y >= 0 && x < w && y < h) ? px[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)] : 0;
    }
    void fill(Rect a, uint8_t c) {  // clipped once, then whole row runs (render fills a lot)
        const int x0 = std::max(a.x, 0), x1 = std::min(a.x + a.w, w);
        const int y0 = std::max(a.y, 0), y1 = std::min(a.y + a.h, h);
        if (x0 >= x1) return;
        for (int y = y0; y < y1; ++y) {
            uint8_t* row = px.data() + static_cast<size_t>(y) * static_cast<size_t>(w);
            std::fill(row + x0, row + x1, c);
        }
    }
    void hline(int x, int y, int n, uint8_t c) { fill(Rect{x, y, n, 1}, c); }
    void vline(int x, int y, int n, uint8_t c) { fill(Rect{x, y, 1, n}, c); }
    void frame(Rect a, uint8_t c) {
        hline(a.x, a.y, a.w, c);
        hline(a.x, a.y + a.h - 1, a.w, c);
        vline(a.x, a.y, a.h, c);
        vline(a.x + a.w - 1, a.y, a.h, c);
    }
    void dither(Rect a, uint8_t c0, uint8_t c1) {
        for (int y = a.y; y < a.y + a.h; ++y)
            for (int x = a.x; x < a.x + a.w; ++x) set(x, y, ((x + y) & 1) ? c1 : c0);
    }
};

// ---- text (our own 5x9 font) ---------------------------------------------------------------------
// Unicode code point -> glyph in kFont. Characters the font lacks become a close ASCII stand-in or '?'.
inline int glyphFor(uint32_t cp) {
    if (cp >= 32 && cp <= 126) return static_cast<int>(cp);
    if (cp < 32) return ' ';
    switch (cp) {
        case 0xB0: return kGlyphDegree;       // degree sign: diminished
        case 0xF8: return kGlyphHalfDim;      // o with stroke: half-diminished
        case 0x25BC: return kGlyphDown;       // down triangle
        case 0x25B2: return kGlyphUp;         // up triangle
        case 0x2713: case 0x2714: return kGlyphCheck;
        case 0x266D: return 'b';              // flat
        case 0x266F: return '#';              // sharp
        case 0x2192: return '>';
        case 0x2013: case 0x2014: case 0x2212: return '-';
        case 0xD7: return 'x';
        case 0x394: case 0x25B3: return '^';  // triangle for maj7
        default: return '?';
    }
}

inline std::vector<int> glyphs(const std::string& s) {
    std::vector<int> g;
    size_t i = 0;
    while (i < s.size()) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp = '?';
        size_t n = 1;
        if (c < 0x80) cp = c;
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1Fu; n = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0Fu; n = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07u; n = 4; }
        for (size_t k = 1; k < n; ++k) {
            if (i + k >= s.size() || (static_cast<unsigned char>(s[i + k]) & 0xC0) != 0x80) { cp = '?'; n = k; break; }
            cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3Fu);
        }
        i += n;
        g.push_back(glyphFor(cp));
    }
    return g;
}

inline int glyphsW(size_t n, int scale = 1) { return n ? (static_cast<int>(n) * kFontAdvance - 1) * scale : 0; }
inline int textW(const std::string& s, int scale = 1) { return glyphsW(glyphs(s).size(), scale); }

// Cut to fit maxW pixels, ending in "..." when something was cut. maxW < 0 = no limit.
inline std::vector<int> fitGlyphs(std::vector<int> g, int maxW, int scale = 1) {
    if (maxW < 0 || glyphsW(g.size(), scale) <= maxW) return g;
    size_t k = g.size();
    while (k > 0 && glyphsW(k + 3, scale) > maxW) --k;
    g.resize(k);
    if (glyphsW(k + 3, scale) <= maxW) g.insert(g.end(), 3, '.');
    return g;
}
inline std::string fitText(const std::string& s, int maxW) {
    const std::vector<int> all = glyphs(s), fit = fitGlyphs(all, maxW);
    if (fit.size() == all.size()) return s;
    std::string out;
    for (int c : fit) out += static_cast<char>(c >= 32 && c <= 126 ? c : '?');
    return out;
}

inline void drawGlyph(Canvas& c, int x, int y, int code, uint8_t col, int scale = 1) {
    if (code < kFontFirst || code > kFontLast) code = '?';
    const uint8_t* rows = kFont[code - kFontFirst];
    for (int r = 0; r < kFontH; ++r)
        for (int b = 0; b < kFontW; ++b)
            if (rows[r] & (0x10 >> b)) c.fill(Rect{x + b * scale, y + r * scale, scale, scale}, col);
}

// Returns the width drawn.
inline int drawText(Canvas& c, int x, int y, const std::string& s, uint8_t col, int maxW = -1, int scale = 1) {
    const std::vector<int> g = fitGlyphs(glyphs(s), maxW, scale);
    for (size_t i = 0; i < g.size(); ++i) drawGlyph(c, x + static_cast<int>(i) * kFontAdvance * scale, y, g[i], col, scale);
    return glyphsW(g.size(), scale);
}
inline void drawCentred(Canvas& c, Rect r, int y, const std::string& s, uint8_t col) {
    const std::vector<int> g = fitGlyphs(glyphs(s), r.w - 4);
    const int x = r.x + (r.w - glyphsW(g.size())) / 2;
    for (size_t i = 0; i < g.size(); ++i) drawGlyph(c, x + static_cast<int>(i) * kFontAdvance, y, g[i], col);
}

// Like drawCentred, but text one glyph too long for the box is drawn with the letters 1 px closer
// (tile chord names such as "C#maj9#11" fit a 55 px tile that way). Still too long: cut with "...".
inline int squeezedW(size_t n) { return n ? static_cast<int>(n) * (kFontAdvance - 1) - 1 : 0; }
inline void drawCentredSqueezed(Canvas& c, Rect r, int y, const std::string& s, uint8_t col) {
    const std::vector<int> all = glyphs(s);
    if (glyphsW(all.size()) <= r.w - 4 || squeezedW(all.size()) > r.w - 4) return drawCentred(c, r, y, s, col);
    const int x = r.x + (r.w - squeezedW(all.size())) / 2;
    for (size_t i = 0; i < all.size(); ++i) drawGlyph(c, x + static_cast<int>(i) * (kFontAdvance - 1), y, all[i], col);
}

inline std::string upper(std::string s) {
    for (char& ch : s)
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    return s;
}

// Vacuum-fluorescent display text: each font pixel is a 2x3 dot on a 3x4 pitch (18 px per character,
// 36 px tall). Every dot of every cell is drawn, unlit ones in DISP_OFF, like a real dot-matrix tube.
inline constexpr int kDotCell = 18;
inline void drawDots(Canvas& c, int x, int y, const std::string& s, int cells) {
    const std::vector<int> g = fitGlyphs(glyphs(s), glyphsW(static_cast<size_t>(cells)));
    for (int i = 0; i < cells; ++i) {
        const int code = i < static_cast<int>(g.size()) ? g[static_cast<size_t>(i)] : ' ';
        const uint8_t* rows = kFont[code - kFontFirst];
        for (int r = 0; r < kFontH; ++r)
            for (int b = 0; b < kFontW; ++b)
                c.fill(Rect{x + i * kDotCell + b * 3, y + r * 4, 2, 3}, (rows[r] & (0x10 >> b)) ? R_DISP_ON : R_DISP_OFF);
    }
}

// ---- icon ----------------------------------------------------------------------------------------
// Grid letters (design/chords-gui/icon/*.txt) -> roles. 255 = transparent.
inline uint8_t iconRole(char ch) {
    switch (ch) {
        case 'K': return R_LINE;
        case 'F': return R_FACE;
        case 'H': return R_FACE_HI;
        case 'W': return R_HEAD_TEXT;
        case 'D': return R_DISP_BG;
        case 'M': return R_DISP_MID;
        case 'O': return R_DISP_ON;
        default: return 255;
    }
}
// mode: 0 OFF, 1 SMART, 2 FREE. size: 16 or 32 (the grid used); scale: whole-number enlargement.
inline void drawIcon(Canvas& c, int x, int y, int mode, int size, int scale = 1, uint8_t offset = 0) {
    for (int r = 0; r < size; ++r) {
        const char* row = size == 16 ? kIcon16[mode][r] : kIcon32[mode][r];
        for (int k = 0; k < size; ++k) {
            const uint8_t role = iconRole(row[k]);
            if (role != 255) c.fill(Rect{x + k * scale, y + r * scale, scale, scale}, static_cast<uint8_t>(role + offset));
        }
    }
}

// ---- controls ------------------------------------------------------------------------------------
enum Ctl : int {
    C_LOGO, C_THEME, C_ZOOM, C_HIDE, C_INPUT, C_OUTPUT, C_OFF, C_SMART, C_FREE, C_KEY, C_SCALE, C_LAYOUT,
    C_COLOUR, C_RANGE, C_VOICING, C_FAMILY, C_SNAP, C_TILE0, C_LIST = C_TILE0 + 12, C_RESET_NOTE, C_RESET_ALL,
    C_PANIC, C_SHORTCUT, C_TARGET, C_PADS, C_LEARN, C_CLEAR, C_BASS, C_LATCH, C_STRUM,
    C_PRESET, C_PRESET_NAME, C_SAVE, C_DELETE, C_COUNT
};
enum class Kind : uint8_t { Button, Toggle, Radio, Picker, Tile, List, Logo, Edit };

struct Control {
    int id = C_LOGO;
    Kind kind = Kind::Button;
    Rect r;
    std::string label, value;
    bool enabled = true, on = false, focusable = true;
};

inline constexpr const char* kZoomNames[3] = {"1X", "1.5X", "2X"};
inline constexpr const char* kZoomWords[3] = {"1", "1.5", "2"};
inline constexpr int kZoomTenths[3] = {10, 15, 20};

// Everything the window shows. The app fills it from the router (fillFromRouter) plus its own port state.
struct View {
    bool light = false;
    int zoom = 1;  // index into kZoomTenths
    int mode = 1;  // 0 OFF, 1 SMART, 2 FREE
    std::string input, output, status;
    bool statusOk = true, inOk = true, outOk = true;
    std::string tonic, scale, layout, layoutShort, colour, range, voicing, family, target;
    bool snap = false, pads = false, bass = false, latch = false, strum = false;
    Tile tiles[12];
    int selKey = 0, tonicPc = 0;
    bool held[12]{};
    bool playing = false;
    std::string sent;  // notes of the last chord sent, when it came from the chosen note: "C3 E3 G3"
    std::string listTitle;
    std::vector<Row> rows;
    int listTop = 0, listCursor = -1;
    std::string lastLine, knobText;
    bool learning = false;
    // Presets: the one last loaded or saved, the name typed in the NAME field, whether that name is
    // usable and already saved (SAVE then reads OVERWRITE), and whether DELETE waits for its second press.
    std::string preset, presetName;
    bool presetNameOk = false, presetExists = false, deleteArmed = false;
    int focus = C_SMART, pressed = -1;
};

inline constexpr Rect kVfdRect{8, 68, 704, 72};
inline constexpr Rect kListRect{8, 268, 704, 160};
inline constexpr Rect kKnobBox{172, 454, 190, 16};
inline constexpr int kListRow0 = 271, kListRowH = 11, kListRows = 14;

inline std::vector<Control> controls(const View& v) {
    std::vector<Control> cs(C_COUNT);
    auto put = [&](int id, Kind k, int x, int y, int w, int h, const std::string& label) -> Control& {
        Control& c = cs[static_cast<size_t>(id)];
        c.id = id;
        c.kind = k;
        c.r = Rect{x, y, w, h};
        c.label = label;
        return c;
    };
    const bool free = v.mode == 2;
    put(C_LOGO, Kind::Logo, 4, 0, 182, 24, "").focusable = false;
    put(C_THEME, Kind::Button, 500, 4, 84, 16, v.light ? "THEME LIGHT" : "THEME DARK");
    put(C_ZOOM, Kind::Button, 590, 4, 72, 16, std::string("ZOOM ") + kZoomNames[v.zoom]);
    put(C_HIDE, Kind::Button, 668, 4, 44, 16, "HIDE");
    put(C_INPUT, Kind::Picker, 78, 28, 270, 16, "KEYBOARD IN").value = v.input;
    put(C_OUTPUT, Kind::Picker, 408, 28, 304, 16, "SEND TO").value = v.output;
    put(C_OFF, Kind::Radio, 8, 146, 40, 16, "OFF").on = v.mode == 0;
    put(C_SMART, Kind::Radio, 52, 146, 52, 16, "SMART").on = v.mode == 1;
    put(C_FREE, Kind::Radio, 108, 146, 44, 16, "FREE").on = v.mode == 2;
    put(C_KEY, Kind::Picker, 188, 146, 44, 16, "KEY").value = v.tonic;
    put(C_SCALE, Kind::Picker, 276, 146, 170, 16, "SCALE").value = v.scale;
    put(C_LAYOUT, Kind::Picker, 488, 146, 224, 16, "KEYS").value = v.layout;
    Control& colour = put(C_COLOUR, Kind::Picker, 46, 166, 80, 16, "COLOUR");
    colour.value = v.colour;
    colour.enabled = !free;
    Control& range = put(C_RANGE, Kind::Picker, 168, 166, 110, 16, "RANGE");
    range.value = v.range;
    range.enabled = !free;
    put(C_VOICING, Kind::Picker, 332, 166, 80, 16, "VOICING").value = v.voicing;
    Control& family = put(C_FAMILY, Kind::Picker, 462, 166, 150, 16, "FAMILY");
    family.value = v.family;
    family.enabled = free;
    Control& snap = put(C_SNAP, Kind::Toggle, 620, 166, 92, 16, "SNAP TO KEY");
    snap.on = v.snap;
    snap.enabled = free;
    for (int i = 0; i < 12; ++i) put(C_TILE0 + i, Kind::Tile, 8 + i * 59, 200, 55, 52, "").on = i == v.selKey;
    put(C_LIST, Kind::List, kListRect.x, kListRect.y, kListRect.w, kListRect.h, "");
    put(C_RESET_NOTE, Kind::Button, 8, 432, 76, 16, "RESET NOTE");
    put(C_RESET_ALL, Kind::Button, 88, 432, 70, 16, "RESET ALL");
    put(C_PANIC, Kind::Button, 162, 432, 48, 16, "PANIC");
    put(C_SHORTCUT, Kind::Button, 214, 432, 64, 16, "SHORTCUT");
    Control& target = put(C_TARGET, Kind::Picker, 338, 432, 96, 16, "LEAD TO");
    target.value = v.target;
    target.enabled = !free;
    put(C_PADS, Kind::Toggle, 8, 454, 130, 16, "PAD CONTROLS").on = v.pads;
    put(C_LEARN, Kind::Button, 366, 454, 48, 16, "LEARN").on = v.learning;
    put(C_CLEAR, Kind::Button, 418, 454, 48, 16, "CLEAR");
    put(C_BASS, Kind::Toggle, 478, 454, 72, 16, "BASS").on = v.bass;
    put(C_LATCH, Kind::Toggle, 556, 454, 72, 16, "LATCH").on = v.latch;
    put(C_STRUM, Kind::Toggle, 634, 454, 78, 16, "STRUM").on = v.strum;
    // Preset row: the picker lines up with KEYBOARD IN; the name field starts under SEND TO and ends
    // with BASS above it; SAVE and DELETE sit exactly under LATCH and STRUM.
    put(C_PRESET, Kind::Picker, 78, 476, 270, 16, "PRESET").value = v.preset.empty() ? std::string("(none)") : v.preset;
    put(C_PRESET_NAME, Kind::Edit, 408, 476, 142, 16, "NAME").value = v.presetName;
    put(C_SAVE, Kind::Button, 556, 476, 72, 16, v.presetExists ? "OVERWRITE" : "SAVE").enabled = v.presetNameOk;
    Control& del = put(C_DELETE, Kind::Button, 634, 476, 78, 16, v.deleteArmed ? "CONFIRM" : "DELETE");
    del.enabled = v.presetExists;
    del.on = v.deleteArmed && v.presetExists;
    return cs;
}

// One-line help for each control (shown on the last line while it has keyboard focus; also in DESIGN.md).
inline const char* controlHelp(int id) {
    if (id >= C_TILE0 && id < C_TILE0 + 12) return "Note tile: shows its chord; click or Enter to list its chords below";
    switch (id) {
        case C_THEME: return "Switch between the dark and the light theme (the logo does the same)";
        case C_ZOOM: return "Window size: 1x, 1.5x or 2x";
        case C_HIDE: return "Hide to the tray; the chords keep running";
        case C_INPUT: return "The keyboard to read (MIDI input)";
        case C_OUTPUT: return "Where chords go: the loopMIDI port your music program reads";
        case C_OFF: return "OFF: every key and control passes through unchanged";
        case C_SMART: return "SMART: each note plays a chord that fits the key and scale";
        case C_FREE: return "FREE: every key plays the same chord shape on its own note";
        case C_KEY: return "Home note of the key";
        case C_SCALE: return "Scale the SMART chords come from";
        case C_LAYOUT: return "Every key plays its own note, or the white keys play the scale";
        case C_COLOUR: return "How rich SMART chords are: triads, 7ths, 9ths or lush";
        case C_RANGE: return "Which chords SMART offers: in key, with spice, or anything";
        case C_VOICING: return "How the chord notes are spread";
        case C_FAMILY: return "FREE: the family of chord shapes";
        case C_SNAP: return "FREE: move notes outside the key onto the nearest key note";
        case C_LIST: return "Chords for the chosen note: Up/Down to move, Enter to choose";
        case C_RESET_NOTE: return "The chosen note plays its default chord again";
        case C_RESET_ALL: return "Every note plays its default chord again";
        case C_PANIC: return "Stop every sounding note";
        case C_SHORTCUT: return "Make a desktop shortcut to this app";
        case C_TARGET: return "SMART: add chords that lead into this chord of the key to each note's list";
        case C_PADS: return "Pads 1-8 control chords instead of going to your music program";
        case C_LEARN: return "Press, then turn a knob: that knob steps the last note's chord";
        case C_CLEAR: return "No chord knob: every knob goes to your music program";
        case C_BASS: return "Add the lowest chord note again, an octave lower";
        case C_LATCH: return "Chords keep sounding after you let go, until the next one";
        case C_STRUM: return "Play chord notes one after another, low to high";
        case C_PRESET: return "Load a saved preset: key, scale, chord choices and options (ports stay as they are)";
        case C_PRESET_NAME: return "Type a preset name; Enter saves it. Backspace deletes a letter";
        case C_SAVE: return "Save the chord setup under the name typed; OVERWRITE replaces the preset of that name";
        case C_DELETE: return "Delete the preset named in NAME: press once, then CONFIRM";
        default: return "";
    }
}

// ---- drawing -------------------------------------------------------------------------------------
inline void drawBevel(Canvas& c, Rect r, bool pressed, bool enabled) {
    c.frame(r, R_LINE);
    const Rect in = inset(r, 1);
    if (!enabled) {
        c.dither(in, R_FACE, R_BG);
        return;
    }
    c.fill(in, R_FACE);
    const uint8_t hi = pressed ? R_FACE_LO : R_FACE_HI, lo = pressed ? R_FACE_HI : R_FACE_LO;
    c.hline(in.x, in.y, in.w - 1, hi);
    c.vline(in.x, in.y, in.h - 1, hi);
    c.hline(in.x + 1, in.y + in.h - 1, in.w - 1, lo);
    c.vline(in.x + in.w - 1, in.y + 1, in.h - 1, lo);
}

inline void drawControl(Canvas& c, const Control& k, const View& v) {
    const bool pressed = v.pressed == k.id || (k.kind == Kind::Button && k.on);
    const uint8_t text = k.enabled ? R_TEXT : R_TEXT_DIM;
    const int dy = pressed ? 1 : 0;
    switch (k.kind) {
        case Kind::Button:
            drawBevel(c, k.r, pressed, k.enabled);
            drawCentred(c, Rect{k.r.x + dy, k.r.y, k.r.w, k.r.h}, k.r.y + 4 + dy, k.label, k.on ? R_ACCENT : text);
            break;
        case Kind::Radio: {
            drawBevel(c, k.r, pressed || k.on, k.enabled);
            const Rect led{k.r.x + 5, k.r.y + 5, 5, 5};
            if (k.on) c.fill(led, R_ACCENT);
            else c.frame(led, R_FACE_LO);
            drawText(c, k.r.x + 13 + dy, k.r.y + 4 + dy, k.label, k.on ? R_TEXT : text, k.r.w - 15);
            break;
        }
        case Kind::Toggle: {
            drawBevel(c, k.r, pressed, k.enabled);
            const Rect box{k.r.x + 4, k.r.y + 3, 9, 10};
            c.fill(box, R_DISP_BG);
            c.frame(box, R_LINE);
            if (k.on) drawGlyph(c, box.x + 2, box.y + 1, kGlyphCheck, k.enabled ? R_DISP_ON : R_DISP_MID);
            drawText(c, k.r.x + 17 + dy, k.r.y + 4 + dy, k.label, text, k.r.w - 19);
            break;
        }
        case Kind::Picker: {
            c.frame(k.r, R_LINE);
            const Rect in = inset(k.r, 1);
            if (k.enabled) c.fill(in, R_BG);
            else c.dither(in, R_FACE, R_BG);
            c.hline(in.x, in.y, in.w, R_FACE_LO);
            const Rect arrow{k.r.x + k.r.w - 12, k.r.y + 1, 11, k.r.h - 2};
            drawBevel(c, Rect{arrow.x - 1, k.r.y, arrow.w + 1, k.r.h}, pressed, k.enabled);
            drawGlyph(c, arrow.x + 3, k.r.y + 4 + dy, kGlyphDown, text);
            drawText(c, k.r.x + 4, k.r.y + 4, k.value, text, k.r.w - 19);
            break;
        }
        case Kind::Edit: {
            c.frame(k.r, R_LINE);
            const Rect in = inset(k.r, 1);
            c.fill(in, R_BG);
            c.hline(in.x, in.y, in.w, R_FACE_LO);
            const bool typing = v.focus == k.id;
            if (k.value.empty() && !typing) {
                drawText(c, k.r.x + 4, k.r.y + 4, "type a name", R_TEXT_DIM, k.r.w - 8);
                break;
            }
            // The end of the name stays in view, with room for the caret.
            const size_t room = static_cast<size_t>((k.r.w - 10) / kFontAdvance);
            std::vector<int> g = glyphs(k.value);
            if (g.size() > room) g.erase(g.begin(), g.end() - static_cast<std::ptrdiff_t>(room));
            for (size_t i = 0; i < g.size(); ++i)
                drawGlyph(c, k.r.x + 4 + static_cast<int>(i) * kFontAdvance, k.r.y + 4, g[i], R_TEXT);
            if (typing) c.vline(k.r.x + 4 + glyphsW(g.size()) + 1, k.r.y + 3, 10, R_ACCENT);
            break;
        }
        default: break;
    }
}

inline void drawTile(Canvas& c, const Control& k, const View& v) {
    const int pc = k.id - C_TILE0;
    const Tile& t = v.tiles[pc];
    const bool sel = pc == v.selKey;
    uint8_t note = R_TEXT, chord = R_TEXT, numeral = R_TEXT_DIM;
    if (sel) {
        c.frame(k.r, R_LINE);
        c.fill(inset(k.r, 1), R_DISP_BG);
        note = chord = R_DISP_ON;
        numeral = R_DISP_MID;
        const int x0 = k.r.x + 2, y0 = k.r.y + 2, x1 = k.r.x + k.r.w - 3, y1 = k.r.y + k.r.h - 3;
        c.hline(x0, y0, 4, R_ACCENT); c.vline(x0, y0, 4, R_ACCENT);
        c.hline(x1 - 3, y0, 4, R_ACCENT); c.vline(x1, y0, 4, R_ACCENT);
        c.hline(x0, y1, 4, R_ACCENT); c.vline(x0, y1 - 3, 4, R_ACCENT);
        c.hline(x1 - 3, y1, 4, R_ACCENT); c.vline(x1, y1 - 3, 4, R_ACCENT);
    } else {
        drawBevel(c, k.r, v.pressed == k.id, true);
        if (!t.inScale) c.dither(Rect{k.r.x + 2, k.r.y + 2, k.r.w - 4, k.r.h - 4}, R_FACE, R_BG);
    }
    std::string head = t.note;
    if (pc == v.tonicPc) head += " \xE2\x96\xB2";  // up triangle = home note
    drawCentred(c, k.r, k.r.y + 4, head, note);
    drawCentredSqueezed(c, k.r, k.r.y + 18, t.chord, chord);
    drawCentred(c, k.r, k.r.y + 32, t.numeral, numeral);
    const Rect led{k.r.x + k.r.w / 2 - 6, k.r.y + 45, 12, 3};
    if (v.held[pc]) c.fill(led, R_ACCENT);
    else c.frame(Rect{led.x, led.y, led.w, led.h}, sel ? R_DISP_OFF : R_FACE_LO);
}

inline void drawList(Canvas& c, const View& v) {
    const Rect r = kListRect;
    c.frame(r, R_LINE);
    c.fill(inset(r, 1), R_DISP_BG);
    const int rowW = r.w - 12;
    const int n = static_cast<int>(v.rows.size());
    for (int i = 0; i < kListRows; ++i) {
        const int idx = v.listTop + i;
        if (idx >= n) break;
        const Row& row = v.rows[static_cast<size_t>(idx)];
        const int y = kListRow0 + i * kListRowH;
        const bool cursor = v.focus == C_LIST && idx == v.listCursor;
        uint8_t col = row.current ? R_DISP_ON : R_DISP_MID;
        if (row.header) {
            c.fill(Rect{r.x + 2, y, rowW, kListRowH - 1}, cursor ? R_DISP_MID : R_DISP_OFF);
            drawText(c, r.x + 4, y + 1, upper(row.name), cursor ? R_DISP_BG : R_DISP_ON, rowW - 6);
            continue;
        }
        if (cursor) {
            c.fill(Rect{r.x + 2, y, rowW, kListRowH - 1}, R_DISP_MID);
            col = R_DISP_BG;
        }
        if (row.current) drawText(c, r.x + 5, y + 1, ">", col);
        drawText(c, r.x + 14, y + 1, row.name, col, 74);
        drawText(c, r.x + 90, y + 1, row.numeral, col, 122);
        drawText(c, r.x + 216, y + 1, row.purpose, col, 248);
        drawText(c, r.x + 468, y + 1, row.tag, col, rowW - 468);
    }
    if (n == 0) drawText(c, r.x + 14, kListRow0 + 1, "(nothing to choose here)", R_DISP_MID);
    // Scroll bar.
    const Rect track{r.x + r.w - 10, r.y + 2, 8, r.h - 4};
    c.fill(track, R_DISP_OFF);
    if (n > kListRows) {
        const int th = std::max(8, track.h * kListRows / n);
        const int ty = track.y + (track.h - th) * v.listTop / std::max(1, n - kListRows);
        c.fill(Rect{track.x + 1, ty, track.w - 2, th}, R_DISP_MID);
    } else {
        c.fill(Rect{track.x + 1, track.y, track.w - 2, track.h}, R_DISP_MID);
    }
}

inline void drawVfd(Canvas& c, const View& v) {
    const Rect r = kVfdRect;
    c.frame(r, R_LINE);
    c.fill(inset(r, 1), R_FACE_LO);
    c.fill(Rect{r.x + 3, r.y + 3, r.w - 6, r.h - 6}, R_DISP_BG);
    const Tile& t = v.tiles[v.selKey];
    if (v.mode == 0) {
        drawText(c, 18, 74, "CHORDS OFF", R_DISP_MID);
        drawDots(c, 18, 86, "--", 22);
        drawText(c, 18, 126, "OFF: KEYS PASS THROUGH UNCHANGED", R_DISP_MID);
    } else {
        std::string line = "NOTE " + t.note;
        if (v.held[v.selKey]) line += "  PLAYING";
        drawText(c, 18, 74, line, R_DISP_MID, 146);
        if (!v.sent.empty()) {
            const int lw = drawText(c, 170, 74, "SENT", R_DISP_MID);
            drawText(c, 170 + lw + 6, 74, v.sent, R_DISP_ON, 258 - lw - 6);
        }
        drawDots(c, 18, 86, t.chord, 22);
        std::string fn = t.numeral.empty() ? std::string() : "FUNCTION " + t.numeral;
        if (t.custom) fn += fn.empty() ? "YOUR CHOICE" : "   YOUR CHOICE";
        if (!t.inScale) fn += fn.empty() ? "OUTSIDE THE SCALE" : "   OUTSIDE THE SCALE";
        drawText(c, 18, 126, fn, R_DISP_MID, 410);
    }
    // Right-hand readout.
    static const char* const kModes[3] = {"OFF", "SMART", "FREE"};
    static const int kModeX[3] = {440, 490, 556};
    for (int i = 0; i < 3; ++i) {
        const bool on = v.mode == i;
        c.fill(Rect{kModeX[i], 78, 5, 5}, on ? R_DISP_ON : R_DISP_OFF);
        drawText(c, kModeX[i] + 9, 76, kModes[i], on ? R_DISP_ON : R_DISP_MID);
    }
    drawText(c, 440, 90, "KEY", R_DISP_MID);
    drawText(c, 476, 90, v.tonic + " " + upper(v.scale), R_DISP_ON, 228);
    drawText(c, 440, 102, "KEYS", R_DISP_MID);
    drawText(c, 476, 102, v.layoutShort, R_DISP_ON, 228);
    drawText(c, 440, 114, "IN", R_DISP_MID);
    drawGlyph(c, 458, 114, v.inOk ? kGlyphCheck : 'X', v.inOk ? R_DISP_ON : R_DISP_MID);
    drawText(c, 476, 114, "OUT", R_DISP_MID);
    drawGlyph(c, 500, 114, v.outOk ? kGlyphCheck : 'X', v.outOk ? R_DISP_ON : R_DISP_MID);
    c.fill(Rect{440, 128, 5, 5}, v.playing ? R_DISP_ON : R_DISP_OFF);
    drawText(c, 449, 126, "PLAYING", v.playing ? R_DISP_ON : R_DISP_MID);
}

inline void drawFocus(Canvas& c, Rect r) {
    const Rect f{r.x - 2, r.y - 2, r.w + 4, r.h + 4};
    int pos = 0;
    auto dot = [&](int x, int y) { c.set(x, y, ((pos++ / 2) & 1) ? R_LINE : R_ACCENT); };
    for (int x = f.x; x < f.x + f.w; ++x) dot(x, f.y);
    for (int y = f.y + 1; y < f.y + f.h; ++y) dot(f.x + f.w - 1, y);
    for (int x = f.x + f.w - 2; x >= f.x; --x) dot(x, f.y + f.h - 1);
    for (int y = f.y + f.h - 2; y > f.y; --y) dot(f.x, y);
}

inline void render(const View& v, Canvas& c) {
    c.fill(Rect{0, 0, c.w, c.h}, R_FACE);
    // Title bar.
    c.fill(Rect{0, 0, kW, 24}, R_HEAD);
    c.hline(0, 24, kW, R_LINE);
    drawIcon(c, 8, 4, v.mode, 16);
    drawText(c, 30, 3, "MPK225 CHORDS", R_HEAD_TEXT, -1, 2);
    const std::vector<Control> cs = controls(v);
    // Labels.
    drawText(c, 8, 32, "KEYBOARD IN", R_TEXT_DIM);
    drawText(c, 360, 32, "SEND TO", R_TEXT_DIM);
    drawText(c, 164, 150, "KEY", R_TEXT_DIM);
    drawText(c, 240, 150, "SCALE", R_TEXT_DIM);
    drawText(c, 456, 150, "KEYS", R_TEXT_DIM);
    drawText(c, 8, 170, "COLOUR", R_TEXT_DIM);
    drawText(c, 134, 170, "RANGE", R_TEXT_DIM);
    drawText(c, 286, 170, "VOICING", R_TEXT_DIM);
    drawText(c, 420, 170, "FAMILY", R_TEXT_DIM);
    drawText(c, 146, 458, "KNOB", R_TEXT_DIM);
    drawText(c, 290, 436, "LEAD TO", R_TEXT_DIM);
    drawText(c, 8, 480, "PRESET", R_TEXT_DIM);
    drawText(c, 360, 480, "NAME", R_TEXT_DIM);
    // Status line.
    const Rect led{8, 51, 7, 7};
    c.fill(led, v.statusOk ? R_OK : R_ERR);
    c.frame(led, R_LINE);
    drawText(c, 20, 50, v.status, R_TEXT, 692);
    drawVfd(c, v);
    for (const Control& k : cs) {
        if (k.kind == Kind::Tile) drawTile(c, k, v);
        else if (k.kind != Kind::List && k.kind != Kind::Logo) drawControl(c, k, v);
    }
    drawText(c, 8, 188,
             "CHORD ON EACH NOTE  (\xE2\x96\xB2 = HOME NOTE, * = YOUR CHOICE, DOTTED = OUTSIDE THE SCALE)", R_TEXT_DIM, 704);
    drawText(c, 8, 257, v.listTitle, R_TEXT, 704);
    drawList(c, v);
    // Chord knob readout.
    c.frame(kKnobBox, R_LINE);
    c.fill(inset(kKnobBox, 1), R_BG);
    c.hline(kKnobBox.x + 1, kKnobBox.y + 1, kKnobBox.w - 2, R_FACE_LO);
    drawText(c, kKnobBox.x + 4, kKnobBox.y + 4, v.knobText, v.learning ? R_ACCENT : R_TEXT, kKnobBox.w - 8);
    // Last event, help.
    const int lw = drawText(c, 8, 502, "LAST", R_TEXT_DIM);
    drawText(c, 8 + lw + 6, 502, v.lastLine, R_TEXT, 704 - lw - 6);
    const char* help = controlHelp(v.focus);
    drawText(c, 8, 516, std::string("FOCUS: ") + help, R_TEXT_DIM, 704);
    drawText(c, 8, 527,
             "Tray icon = mode: chord + sparkle SMART, chord FREE, one note OFF.  Tab/arrows move, Enter/Space press.",
             R_TEXT_DIM, 704);
    if (v.focus >= 0 && v.focus < C_COUNT && cs[static_cast<size_t>(v.focus)].focusable)
        drawFocus(c, cs[static_cast<size_t>(v.focus)].r);
}

// ---- hit testing and keyboard focus ---------------------------------------------------------------
inline int hitTest(const std::vector<Control>& cs, int x, int y) {
    for (size_t i = cs.size(); i-- > 0;)
        if (cs[i].r.contains(x, y)) return cs[i].id;
    return -1;
}
// Row index under (x, y) in the list, or -1 (also -1 on the scroll bar).
inline int listRowAt(const View& v, int x, int y) {
    if (!kListRect.contains(x, y) || x >= kListRect.x + kListRect.w - 10 || y < kListRow0) return -1;
    const int i = (y - kListRow0) / kListRowH;
    if (i >= kListRows) return -1;
    const int idx = v.listTop + i;
    return idx < static_cast<int>(v.rows.size()) ? idx : -1;
}
inline bool canFocus(const Control& c) { return c.focusable && c.enabled; }

inline int tabNext(const std::vector<Control>& cs, int cur, bool back) {
    const int n = static_cast<int>(cs.size());
    for (int step = 1; step <= n; ++step) {
        const int i = ((cur + (back ? -step : step)) % n + n) % n;
        if (canFocus(cs[static_cast<size_t>(i)])) return i;
    }
    return cur;
}
// Arrow keys: the nearest control in that direction (centre to centre along the arrow) plus twice the
// sideways gap between the two controls' edges; controls more than 45 degrees off the arrow are skipped.
inline int arrowNext(const std::vector<Control>& cs, int cur, int dx, int dy) {
    if (cur < 0 || cur >= static_cast<int>(cs.size())) return tabNext(cs, -1, false);
    const Rect a = cs[static_cast<size_t>(cur)].r;
    const int ax = a.x + a.w / 2, ay = a.y + a.h / 2;
    int best = -1, bestScore = 0;
    for (const Control& c : cs) {
        if (c.id == cur || !canFocus(c)) continue;
        const int cx = c.r.x + c.r.w / 2, cy = c.r.y + c.r.h / 2;
        const int primary = dx ? (cx - ax) * dx : (cy - ay) * dy;
        if (primary <= 0) continue;
        const int side = dx ? std::max(0, std::max(c.r.y - (a.y + a.h), a.y - (c.r.y + c.r.h)))
                            : std::max(0, std::max(c.r.x - (a.x + a.w), a.x - (c.r.x + c.r.w)));
        if (side > primary) continue;
        const int score = primary + 2 * side;
        if (best < 0 || score < bestScore) { best = c.id; bestScore = score; }
    }
    return best < 0 ? cur : best;
}
// Move the list cursor by delta rows, skipping headers.
inline int listMove(const std::vector<Row>& rows, int cur, int delta) {
    const int n = static_cast<int>(rows.size());
    if (n == 0) return -1;
    int i = cur < 0 ? (delta >= 0 ? -1 : n) : cur;
    const int step = delta >= 0 ? 1 : -1;
    int moves = std::abs(delta) ? std::abs(delta) : 1, last = cur;
    while (moves > 0) {
        i += step;
        if (i < 0 || i >= n) break;
        if (!rows[static_cast<size_t>(i)].header) { last = i; --moves; }
    }
    return last;
}
// First visible row so that `cursor` is on screen.
inline int listTopFor(int top, int cursor, int total) {
    if (cursor >= 0) {
        if (cursor < top) top = cursor;
        if (cursor >= top + kListRows) top = cursor - kListRows + 1;
    }
    top = std::min(top, std::max(0, total - kListRows));
    return std::max(0, top);
}
inline int currentRow(const std::vector<Row>& rows) {
    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].current) return static_cast<int>(i);
    return -1;
}

// ---- pickers ---------------------------------------------------------------------------------------
// Lead-to choices: "Off", then each scale degree as numeral and chord, e.g. "vi (Am)".
inline std::string targetChoiceText(const SmartChordSettings& s, unsigned degree) {
    const uint8_t pc = SmartChordMap::degreePc(s, degree);
    if (pc > 11) return std::string();
    return function_detail::targetNumeral(s, pc) + " (" + function_detail::targetChordName(s, pc) + ")";
}
inline std::vector<std::string> choicesFor(int ctl, const ChordRouter* r = nullptr) {
    std::vector<std::string> out;
    auto add = [&](const char* const* names, unsigned n) {
        for (unsigned i = 0; i < n; ++i) out.push_back(names[i]);
    };
    switch (ctl) {
        case C_KEY: add(kTonicNames, 12); break;
        case C_SCALE: add(kScaleLongNames, static_cast<unsigned>(ScaleMode::Count)); break;
        case C_LAYOUT: add(kLayoutNames, static_cast<unsigned>(KeyLayout::Count)); break;
        case C_COLOUR: add(kColourNames, static_cast<unsigned>(ChordColour::Count)); break;
        case C_RANGE: add(kRangeNames, static_cast<unsigned>(ChordRange::Count)); break;
        case C_VOICING: add(kVoicingNames, static_cast<unsigned>(VoicingStyle::Count)); break;
        case C_FAMILY: add(kChordFamilyNames, static_cast<unsigned>(ChordFamily::Count)); break;
        case C_TARGET:
            out.push_back("Off");
            if (r)
                for (unsigned d = 0; d < kMaxLeadTarget; ++d) {
                    const std::string t = targetChoiceText(r->map.settings(), d);
                    if (t.empty()) break;
                    out.push_back(t);
                }
            break;
        default: break;
    }
    return out;
}
inline int currentChoice(int ctl, const ChordRouter& r) {
    const SmartChordSettings& s = r.map.settings();
    switch (ctl) {
        case C_KEY: return s.tonic;
        case C_SCALE: return static_cast<int>(s.scale);
        case C_LAYOUT: return static_cast<int>(r.layout);
        case C_COLOUR: return static_cast<int>(s.colour);
        case C_RANGE: return static_cast<int>(s.range);
        case C_VOICING: return static_cast<int>(r.style);
        case C_FAMILY: return static_cast<int>(r.family);
        case C_TARGET: {
            if (s.target == kNoLeadTarget) return 0;
            return targetChoiceText(s, s.target).empty() ? -1 : s.target + 1;
        }
        default: return -1;
    }
}

// ---- router -> view --------------------------------------------------------------------------------
inline void fillFromRouter(View& v, ChordRouter& r, int selKey, const KnobLearn& k) {
    const SmartChordSettings& s = r.map.settings();
    v.mode = modeIndex(r);
    v.tonicPc = s.tonic;
    v.tonic = kTonicNames[s.tonic];
    v.scale = kScaleLongNames[static_cast<unsigned>(s.scale)];
    v.layout = kLayoutNames[static_cast<unsigned>(r.layout)];
    v.layoutShort = kLayoutShort[static_cast<unsigned>(r.layout)];
    v.colour = kColourNames[static_cast<unsigned>(s.colour)];
    v.range = kRangeNames[static_cast<unsigned>(s.range)];
    v.voicing = kVoicingNames[static_cast<unsigned>(r.style)];
    v.family = kChordFamilyNames[static_cast<unsigned>(r.family)];
    v.target = s.target == kNoLeadTarget ? std::string("Off") : targetChoiceText(s, s.target);
    if (v.target.empty()) v.target = "Off";
    v.snap = r.snap;
    v.pads = r.padsEnabled;
    v.bass = r.bassNote;
    v.latch = r.latch;
    v.strum = r.strum;
    v.selKey = selKey % 12;
    for (uint8_t pc = 0; pc < 12; ++pc) {
        v.tiles[pc] = computeTile(r, pc);
        v.held[pc] = false;
    }
    v.playing = false;
    for (unsigned n = 0; n < 128; ++n) {
        const bool down = r.bypass ? r.rawHeld[n] : r.engine.isHeld(static_cast<uint8_t>(n));
        if (down && !r.bypass) v.held[r.targetKey(static_cast<uint8_t>(n)) % 12u] = true;
        if (down || r.sounding[n]) v.playing = true;
    }
    v.sent.clear();
    if (!r.bypass && r.sentCount && r.sentKey >= 0 &&
        static_cast<int>(r.targetKey(static_cast<uint8_t>(r.sentKey)) % 12) == v.selKey)
        v.sent = noteNamesText(r.sentNotes, r.sentCount);
    v.rows = computeRows(r, static_cast<uint8_t>(v.selKey), v.listTitle);
    const int n = static_cast<int>(v.rows.size());
    if (v.listCursor < 0 || v.listCursor >= n || v.rows[static_cast<size_t>(v.listCursor)].header) {
        v.listCursor = currentRow(v.rows);
        if (v.listCursor < 0) v.listCursor = listMove(v.rows, -1, 1);
    }
    v.listTop = listTopFor(v.listTop, -1, n);
    v.lastLine = r.log.empty() ? std::string("Play a key: its chord shows above.") : r.log.back();
    v.knobText = knobText(r, k);
    v.learning = k.learning;
}

// ---- window-only settings in the .ini ---------------------------------------------------------------
// theme=dark|light, zoom=1|1.5|2, knobname=K5 (empty for an unnamed knob), knobwait=0|1,
// preset=<name of the last preset loaded or saved> (empty for none).
// The router's loadIni counts unknown keys as errors, so these lines are split off before it runs.
struct GuiPrefs {
    bool light = false, themeSet = false;
    int zoom = 1;
    bool knobWaitSet = false;
    std::string preset;  // last preset loaded or saved (shown in the PRESET picker on start)
};

inline std::string splitGuiIni(const std::string& text, GuiPrefs& p, KnobLearn& k) {
    std::string rest, line;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        line = text.substr(start, end - start);
        start = end + 1;
        std::string t = line;
        while (!t.empty() && (t.back() == '\r' || t.back() == ' ' || t.back() == '\t')) t.pop_back();
        size_t a = 0;
        while (a < t.size() && (t[a] == ' ' || t[a] == '\t')) ++a;
        t = t.substr(a);
        const size_t eq = t.find('=');
        std::string key = eq == std::string::npos ? std::string() : t.substr(0, eq), value = eq == std::string::npos ? std::string() : t.substr(eq + 1);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
        while (!value.empty() && (value[0] == ' ' || value[0] == '\t')) value.erase(0, 1);
        for (char& ch : key) ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
        if (t.rfind("# Window:", 0) == 0) {
        } else if (key == "theme") {
            p.light = value == "light";
            p.themeSet = value == "light" || value == "dark";
        } else if (key == "zoom") {
            for (int z = 0; z < 3; ++z)
                if (value == kZoomWords[z]) p.zoom = z;
        } else if (key == "knobname") {
            k.name = value.substr(0, 16);
        } else if (key == "knobwait") {
            k.awaitK5 = value == "1" || value == "on";
            p.knobWaitSet = true;
        } else if (key == "preset") {
            p.preset = value.substr(0, 64);
        } else {
            if (end == text.size() && line.empty()) break;
            rest += line;
            rest += '\n';
        }
    }
    return rest;
}
// Call after loadIni: an old settings file (no knobwait line) with no chord knob waits for K5.
inline void finishKnobLoad(const ChordRouter& r, KnobLearn& k, const GuiPrefs& p) {
    if (r.controls.knobs[0] >= 0) k.awaitK5 = false;
    else if (!p.knobWaitSet) k.awaitK5 = true;
    if (r.controls.knobs[0] < 0) k.name.clear();
    k.learning = false;
}
inline std::string guiIni(bool light, int zoom, const KnobLearn& k, const std::string& preset = std::string()) {
    std::string o = "# Window: theme=dark|light, zoom=1|1.5|2; chord knob name, whether it still waits for K5; last preset\n";
    o += std::string("theme=") + (light ? "light" : "dark") + "\n";
    o += std::string("zoom=") + kZoomWords[zoom < 0 || zoom > 2 ? 1 : zoom] + "\n";
    o += "knobname=" + k.name + "\n";
    o += std::string("knobwait=") + (k.awaitK5 ? "1" : "0") + "\n";
    o += "preset=" + preset + "\n";
    return o;
}

// ---- PNG (indexed colour, fixed-Huffman deflate) -----------------------------------------------------
namespace png_detail {
inline uint32_t crc32(const uint8_t* p, size_t n, uint32_t crc = 0) {
    static const std::array<uint32_t, 256> table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    crc = ~crc;
    for (size_t i = 0; i < n; ++i) crc = table[(crc ^ p[i]) & 0xFFu] ^ (crc >> 8);
    return ~crc;
}
struct Bits {
    std::vector<uint8_t>& out;
    uint32_t acc = 0;
    int n = 0;
    void put(uint32_t v, int count) {
        acc |= v << n;
        n += count;
        while (n >= 8) {
            out.push_back(static_cast<uint8_t>(acc & 0xFFu));
            acc >>= 8;
            n -= 8;
        }
    }
    void flush() {
        if (n > 0) out.push_back(static_cast<uint8_t>(acc & 0xFFu));
        acc = 0;
        n = 0;
    }
};
inline uint32_t rev(uint32_t code, int len) {
    uint32_t r = 0;
    for (int i = 0; i < len; ++i) { r = (r << 1) | (code & 1u); code >>= 1; }
    return r;
}
inline void putSym(Bits& b, unsigned v) {
    if (v < 144) b.put(rev(0x30u + v, 8), 8);
    else if (v < 256) b.put(rev(0x190u + v - 144u, 9), 9);
    else if (v < 280) b.put(rev(v - 256u, 7), 7);
    else b.put(rev(0xC0u + v - 280u, 8), 8);
}
inline void putMatch(Bits& b, unsigned len, unsigned dist) {
    static const uint16_t kLenBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                          31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t kDistBase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                           193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const uint8_t kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    int i = 28;
    while (kLenBase[i] > len) --i;
    putSym(b, 257u + static_cast<unsigned>(i));
    if (kLenExtra[i]) b.put(len - kLenBase[i], kLenExtra[i]);
    int j = 29;
    while (kDistBase[j] > dist) --j;
    b.put(rev(static_cast<uint32_t>(j), 5), 5);
    if (kDistExtra[j]) b.put(dist - kDistBase[j], kDistExtra[j]);
}
// zlib stream; matches are looked for only one byte back (runs) and one row back (stride).
inline std::vector<uint8_t> zlib(const std::vector<uint8_t>& d, size_t stride) {
    std::vector<uint8_t> out = {0x78, 0x01};
    Bits b{out};
    b.put(1, 1);  // final block
    b.put(1, 2);  // fixed Huffman codes
    const size_t n = d.size();
    size_t i = 0;
    while (i < n) {
        size_t bestLen = 0, bestDist = 0;
        const size_t dists[2] = {1, stride};
        for (size_t dist : dists) {
            if (dist == 0 || dist > i || dist > 32768) continue;
            const size_t max = std::min<size_t>(258, n - i);
            size_t len = 0;
            while (len < max && d[i + len] == d[i + len - dist]) ++len;
            if (len > bestLen) { bestLen = len; bestDist = dist; }
        }
        if (bestLen >= 3) {
            putMatch(b, static_cast<unsigned>(bestLen), static_cast<unsigned>(bestDist));
            i += bestLen;
        } else {
            putSym(b, d[i]);
            ++i;
        }
    }
    putSym(b, 256);
    b.flush();
    uint32_t s1 = 1, s2 = 0;
    for (uint8_t v : d) { s1 = (s1 + v) % 65521u; s2 = (s2 + s1) % 65521u; }
    const uint32_t adler = (s2 << 16) | s1;
    for (int k = 3; k >= 0; --k) out.push_back(static_cast<uint8_t>(adler >> (8 * k)));
    return out;
}
inline void chunk(std::vector<uint8_t>& png, const char* type, const std::vector<uint8_t>& data) {
    const uint32_t len = static_cast<uint32_t>(data.size());
    for (int k = 3; k >= 0; --k) png.push_back(static_cast<uint8_t>(len >> (8 * k)));
    const size_t at = png.size();
    png.insert(png.end(), type, type + 4);
    png.insert(png.end(), data.begin(), data.end());
    const uint32_t crc = crc32(png.data() + at, data.size() + 4);
    for (int k = 3; k >= 0; --k) png.push_back(static_cast<uint8_t>(crc >> (8 * k)));
}
}  // namespace png_detail

// 8-bit indexed PNG of the canvas with `count` palette entries (16 for one theme, 32 for both).
inline std::vector<uint8_t> encodePng(const Canvas& c, const uint32_t* pal, int count) {
    using namespace png_detail;
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    std::vector<uint8_t> ihdr;
    for (uint32_t v : {static_cast<uint32_t>(c.w), static_cast<uint32_t>(c.h)})
        for (int k = 3; k >= 0; --k) ihdr.push_back(static_cast<uint8_t>(v >> (8 * k)));
    ihdr.insert(ihdr.end(), {8, 3, 0, 0, 0});
    chunk(png, "IHDR", ihdr);
    std::vector<uint8_t> plte;
    for (int i = 0; i < count; ++i)
        for (int k = 2; k >= 0; --k) plte.push_back(static_cast<uint8_t>(pal[i] >> (8 * k)));
    chunk(png, "PLTE", plte);
    std::vector<uint8_t> raw;
    raw.reserve(static_cast<size_t>(c.w + 1) * static_cast<size_t>(c.h));
    for (int y = 0; y < c.h; ++y) {
        raw.push_back(0);
        raw.insert(raw.end(), c.px.begin() + static_cast<std::ptrdiff_t>(y) * c.w,
                   c.px.begin() + static_cast<std::ptrdiff_t>(y + 1) * c.w);
    }
    chunk(png, "IDAT", zlib(raw, static_cast<size_t>(c.w) + 1));
    chunk(png, "IEND", {});
    return png;
}
inline bool writeFile(const std::string& path, const std::vector<uint8_t>& bytes) {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    f.close();
    return !f.fail();
}
inline bool writeViewPng(const std::string& path, const View& v) {
    Canvas c;
    render(v, c);
    return writeFile(path, encodePng(c, palette(v.light), 16));
}

// ---- demo states (mockups, --snapshot, tests) ------------------------------------------------------
struct NullSend {
    void operator()(uint32_t) const {}
};
inline constexpr int kDemoCount = 8;
inline constexpr const char* kDemoStates[kDemoCount] = {"smart-list", "free",         "off",     "focus",
                                                        "playing",    "disconnected", "learning", "presets"};
inline constexpr const char* kDemoTitles[kDemoCount] = {
    "SMART, chord list for A", "FREE, minor shapes", "OFF: everything passes through", "Keyboard focus in the chord list",
    "A note playing",          "Keyboard disconnected", "Chord knob: learning",
    "Preset name typed that is already saved: OVERWRITE"};

inline void buildDemo(int state, bool light, View& v) {
    ChordRouter r;
    applyAppDefaults(r);
    KnobLearn k;
    NullSend ns;
    v = View{};
    v.light = light;
    v.input = "MPK225";
    v.output = "loopMIDI Port";
    v.status = "Running: IN  ->  chords  ->  OUT.  In your music program, use OUT as the MIDI input.";
    int sel = 0;
    switch (state) {
        case 0: sel = 9; break;
        case 1: r.mode = ChordPlayMode::Free; r.family = ChordFamily::Minor; v.focus = C_FREE; break;
        case 2: r.setBypass(true, ns); v.focus = C_OFF; break;
        case 3: sel = 2; v.focus = C_LIST; break;
        case 4:
            r.consume(0x90u | (69u << 8) | (100u << 16), 0, ns);
            sel = r.targetKey(69) % 12;
            break;
        case 5:
            v.input = "MPK225 (not connected)";
            v.inOk = false;
            v.statusOk = false;
            v.status = "MPK225 not found: plug the keyboard in";
            break;
        case 6: knobStartLearn(k); v.focus = C_LEARN; break;
        default: break;
    }
    fillFromRouter(v, r, sel, k);
    if (state == 7) {
        v.preset = "Ballad in A";
        v.presetName = "Ballad in A";
        v.presetNameOk = v.presetExists = true;
        v.focus = C_PRESET_NAME;
    }
    if (state == 3) v.listCursor = listMove(v.rows, v.listCursor, 2);
    v.listTop = listTopFor(0, v.listCursor, static_cast<int>(v.rows.size()));
}

inline void blit(Canvas& dst, const Canvas& src, int x, int y, uint8_t offset) {
    for (int sy = 0; sy < src.h; ++sy)
        for (int sx = 0; sx < src.w; ++sx) dst.set(x + sx, y + sy, static_cast<uint8_t>(src.at(sx, sy) + offset));
}

// Every demo state in both themes side by side, then the icon at 16, 32, 64 and 256 px.
// Indices 0-15 are the dark palette, 16-31 the light one (contactPalette()).
inline std::vector<uint32_t> contactPalette() {
    std::vector<uint32_t> p(kPaletteDark, kPaletteDark + 16);
    p.insert(p.end(), kPaletteLight, kPaletteLight + 16);
    return p;
}
inline Canvas contactSheet() {
    const int pad = 16, label = 16, cellH = kH + label + pad, iconH = 256 + label + pad;
    const int W = pad * 3 + kW * 2, H = pad + 28 + kDemoCount * cellH + 2 * iconH;
    Canvas sheet(W, H, R_BG);
    drawText(sheet, pad, pad, "MPK225 CHORDS  -  GUI STATES  (LEFT DARK, RIGHT LIGHT)", R_TEXT, -1, 2);
    int y = pad + 28;
    for (int s = 0; s < kDemoCount; ++s) {
        for (int t = 0; t < 2; ++t) {
            View v;
            buildDemo(s, t == 1, v);
            Canvas c;
            render(v, c);
            const int x = pad + t * (kW + pad);
            drawText(sheet, x, y, std::string(kDemoStates[s]) + (t ? "-light: " : "-dark: ") + kDemoTitles[s], R_TEXT_DIM);
            blit(sheet, c, x, y + label, static_cast<uint8_t>(t * 16));
        }
        y += cellH;
    }
    static const char* const kModes[3] = {"OFF", "SMART", "FREE"};
    for (int t = 0; t < 2; ++t) {
        const uint8_t off = static_cast<uint8_t>(t * 16);
        sheet.fill(Rect{0, y, W, iconH}, static_cast<uint8_t>(R_BG + off));
        drawText(sheet, pad, y + 2, t ? "ICON ON THE LIGHT THEME: 16, 32, 64, 256 PX" : "ICON ON THE DARK THEME: 16, 32, 64, 256 PX",
                 static_cast<uint8_t>(R_TEXT + off));
        int x = pad;
        for (int m = 0; m < 3; ++m) {
            drawText(sheet, x, y + label + 2, kModes[m], static_cast<uint8_t>(R_TEXT_DIM + off));
            drawIcon(sheet, x, y + label + 14, m, 16, 1, off);
            drawIcon(sheet, x + 24, y + label + 14, m, 32, 1, off);
            drawIcon(sheet, x + 64, y + label + 14, m, 32, 2, off);
            drawIcon(sheet, x + 136, y + label, m, 32, 8, off);
            x += 136 + 256 + pad * 2;
        }
        y += iconH;
    }
    return sheet;
}

// Writes chords-<state>-dark.png / -light.png for every demo state and chords-contact-sheet.png into dir.
inline bool writeMockups(const std::string& dir, std::string& error) {
    for (int s = 0; s < kDemoCount; ++s)
        for (int t = 0; t < 2; ++t) {
            View v;
            buildDemo(s, t == 1, v);
            const std::string path = dir + "/chords-" + kDemoStates[s] + (t ? "-light.png" : "-dark.png");
            if (!writeViewPng(path, v)) { error = "could not write " + path; return false; }
        }
    const std::vector<uint32_t> pal = contactPalette();
    const std::string path = dir + "/chords-contact-sheet.png";
    if (!writeFile(path, encodePng(contactSheet(), pal.data(), 32))) { error = "could not write " + path; return false; }
    return true;
}

}  // namespace chordsgui
