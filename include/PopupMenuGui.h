// Leia's own pop-up menus: MENU in the title bar, the PRESET panel, the drop-down lists, and the tray
// icon's right-click menu. Drawn like the window (ChordsGui.h): the same sixteen colours, font, bevels, lamps
// and tick boxes, on the same grid. Pure code (no Windows), so the tests check the layout, the hits and
// the keys; tools/leia_app_win.cpp shows a Popup in a borderless window and feeds it the mouse and keys.
// Design notes: design/chords-gui/DESIGN.md "Pop-up menus".
//
// One rule for every panel: a raised bevel (the window's own frame line, a light top-left edge, a dark
// bottom-right edge), the face colour inside. Rows are on the window's row pitch and columns on its
// column pitch, counted from the panel's content corner. The free sides of a panel have the window's
// margin inside (the frame line counts in it). The side that meets what opened it (the title bar for
// MENU and PRESET, a drop-down's box) shares that line, and the first row then sits one gap inside it, so the rows
// land on the window's own rows. A group label is dim text centred between two equal etched rules (a dark
// line over a light one) that reach its slot's edges (M106, labelSpans); a caption is dim text alone. Everything reads in capitals (note names keep their
// flat: "Eb").
//
// One rule by what a thing does (Q175): what you PRESS (MENU, the tray menu, the sketch cell's menu) is
// framed buttons; what you PICK from a list (PRESET's presets, every drop-down list, HELP's parts) is the
// CHORDS FOR list's look: plain rows on the green screen (R_DISP_*), headings as its bands, ">" on the
// current one, the lit one a bright band, the keys' cursor the window's focus ring, the pointer a thin
// outline, and the one scroll bar (ChordsGui.h scrollTrack, scrollThumb, drawScrollBar).
#pragma once

#include "ChordsGui.h"
#include "HelpText.h"
#include "PresetMenu.h"

#include <functional>
#include <string>
#include <vector>

namespace chordsgui {

struct PopText {
    int x = 0, y = 0, w = 0;  // the slot: x, row top, content width (where a rule ends)
    std::string s;
    bool rule = false;        // a group label (dim text and a rule); false: a caption
    bool value = false;       // a readout between [-] and [+]: bright text, centred in the slot
    bool box = false;         // a boxed readout: a picker's field without the arrow, dim "S:" then val
    std::string val;          // the boxed readout's value
    bool body = false;        // a line of HELP's text: bright, left-aligned, no rule
    bool band = false;        // a section heading: a title-bar band (R_HEAD) one row high, its text R_HEAD_TEXT
    bool bold = false;        // HELP: a heading or the part's title, bright and bold (drawBold) rather than dim
    bool screen = false;      // on a list's screen: a band is a heading band (R_DISP_OFF, CHORDS FOR's), an
                              // empty text a separator line, other text dim screen text
    // M81, HELP's text: the line's place in the part (helpLines), and the letters selected on it
    // [selFrom, selTo) (none when selTo <= selFrom).
    int line = -1;
    int selFrom = -1, selTo = -1;
};
// M81: a web address in HELP's text, drawn as a link: its box (the line's band over its letters), the
// address, its place among the part's links, its line and letters [from, to).
struct PopLink {
    Rect r;
    std::string url;
    int index = -1, line = -1, from = 0, to = 0;
};
struct PopInfo {
    int cmd = -1;          // what picking the cell does (a menu's command, or a preset's place in PresetMenu::order)
    int list = 0;          // PRESET: which part of the panel (PresetZone)
    int kid = -1;          // PRESET: the cell's place in its part (action, group, row)
    bool group = false;    // PRESET: a group row (its count shows at the right)
    bool open = false;     // PRESET: the chosen group or the lit preset (drawn pressed in)
    bool row = false;      // a list row (lamp, name) rather than a window control
    bool plain = false;    // a row you pick from a list, no frame (Q175): a preset, a drop-down choice or a
                           // HELP part as a row on its screen; a PRESET group as a tab beside the screen
};
struct Popup {
    std::vector<Rect> panels;     // the frame (one panel)
    std::vector<Control> cells;   // id == index, so arrowNext works on them
    std::vector<PopInfo> info;    // one per cell
    std::vector<PopText> texts;
    // M76: the keys' cursor (moved only by the keys, or put on a cell by a click; drawn only while `keys`)
    // and the cell under the pointer (drawn only while the pointer is on it; it never moves the cursor).
    int cursor = -1;
    int hot = -1;
    int typing = -1;              // the text field taking typing (shows its caret), or -1
    // A drop-down list: how many rows it has, how many show and the first shown; the scroll bar's track
    // (only when not all rows show).
    int listTotal = 0, listShown = 0, listFirst = 0;
    Rect track;
    // The lists' screens (framed in the line colour, R_DISP_BG inside), drawn over the panels.
    std::vector<Rect> screens;
    bool trackOnScreen = true;    // the track on a screen (R_DISP_OFF), else sunk in the face (HELP's text)
    // The keys' cursor shows (the focus ring) only after a key was pressed, until the next click.
    bool keys = false;
    // M81, HELP: the links on the lines shown, the one the keys are on (its index, -1 none), and the text's
    // area (where the pointer selects; the scroll bar is not in it).
    std::vector<PopLink> links;
    int linkFocus = -1;
    Rect textArea;
    Rect bounds() const {
        if (panels.empty()) return Rect{};
        int x0 = panels[0].x, y0 = panels[0].y, x1 = x0 + panels[0].w, y1 = y0 + panels[0].h;
        for (const Rect& r : panels) {
            x0 = std::min(x0, r.x), y0 = std::min(y0, r.y);
            x1 = std::max(x1, r.x + r.w), y1 = std::max(y1, r.y + r.h);
        }
        return Rect{x0, y0, x1 - x0, y1 - y0};
    }
    bool inside(int x, int y) const {
        for (const Rect& r : panels)
            if (r.contains(x, y)) return true;
        return false;
    }
};

// The width of n columns (one column is a note tile, two a cell).
inline int colsW(int n) { return n > 0 ? n * kColPitch - kGap : 0; }
// A popup's scroll bar is CHORDS FOR's (ChordsGui.h scrollTrack): 9, 11 and 12 pixels wide at 1X, 1.2X and
// 1.5X, centred between the rows and the screen's right frame line (M78).
inline int scrollBarW() { return gM.scrollT; }
// Room the scroll bar takes from a screen's rows, besides the gap every row keeps from the frame
// (kGap + scrollBarRoom() == scrollRoom()).
inline int scrollBarRoom() { return gM.scrollW; }

inline void movePopup(Popup& p, int dx, int dy) {
    for (Rect& r : p.panels) r.x += dx, r.y += dy;
    for (Rect& r : p.screens) r.x += dx, r.y += dy;
    p.track.x += dx, p.track.y += dy;
    for (Control& k : p.cells) k.r.x += dx, k.r.y += dy;
    for (PopText& t : p.texts) t.x += dx, t.y += dy;
    for (PopLink& l : p.links) l.r.x += dx, l.r.y += dy;
    p.textArea.x += dx, p.textArea.y += dy;
}

// Fills one panel row by row from its content corner.
struct PopRows {
    Popup& p;
    int x, y, w;
    void label(const std::string& s) { p.texts.push_back(PopText{x, y, w, upper(s), true}); y += kPitch; }
    void caption(const std::string& s) { p.texts.push_back(PopText{x, y, w, upper(s), false}); y += kPitch; }
    // A readout from column col, cols columns wide, on the current row (the row does not advance).
    void readout(int col, int cols, const std::string& s) {
        p.texts.push_back(PopText{x + col * kColPitch, y, colsW(cols), upper(s), false, true});
    }
    // A boxed readout "LABEL: value" from column col, cols columns wide: a drop-down's field without the
    // arrow (it shows, it does not open).
    void boxed(int col, int cols, const std::string& label, const std::string& val) {
        p.texts.push_back(PopText{x + col * kColPitch, y, colsW(cols), upper(label), false, false, true, upper(val)});
    }
    // A drop-down "LABEL: value" from column col, cols columns wide, the main window's widget.
    void picker(int col, int cols, const std::string& label, const std::string& value, int cmd, bool enabled = true) {
        cell(col, cols, Kind::Picker, label, cmd, false, enabled);
        p.cells.back().value = value;
    }
    // A cell from column col, cols columns wide, on the current row.
    void cell(int col, int cols, Kind kind, const std::string& label, int cmd, bool on, bool enabled = true) {
        Control k;
        k.id = static_cast<int>(p.cells.size());
        k.kind = kind;
        k.r = Rect{x + col * kColPitch, y, colsW(cols), kCtlH};
        k.label = label;
        k.on = on;
        k.enabled = enabled;
        p.cells.push_back(k);
        PopInfo i;
        i.cmd = cmd;
        p.info.push_back(i);
    }
    void next() { y += kPitch; }
    // The panel from frame top `top` to here: the last row, then the margin.
    void close(int top) { p.panels.push_back(Rect{x - kMargin, top, w + 2 * kMargin, y - kGap + kMargin - top}); }
};

// ---- MENU ------------------------------------------------------------------------------------------
// Under the title bar, flush with the window's right edge, six columns wide (the last six of the window),
// so its rows and columns are the window's own. Every row is six cells, two halves or the full width, and
// every group has a dim label and a rule. Picking closes it, except the ticks, sizes and drop-downs.
//   VIEW              DARK | LIGHT, then the six sizes (every one can be picked; one too big for the screen
//                     says by how many pixels on the status line)
//   TOOLS             PLAY PAD (ticked while the pad is open) | SWITCH KEY: F9 / F8 / SCROLL LOCK / NONE
//                     (a drop-down: the key that flips the pad's KEYS switch from any window)
//   SKETCH            WRAP AT THE ENDS (ticked while on) | CLEAR SKETCH, then EXPORT SKETCH .MID | EXPORT SKETCH
//                     SHEET (greyed while the sketch is empty), then OPEN EXPORTS FOLDER
//   MIDI              KEYBOARD CHANNEL: 1-16 / ANY | SEND CHANNEL: 1-16 / SAME (drop-downs), then CLOCK IN: NONE /
//                     a port | TEMPO: 20-300 BPM (drop-downs) | TAP, TEMPO and TAP greyed while CLOCK IN is
//                     a port (TEMPO then shows the clock's tempo), then LOAD .SCL... | SAVE .SCL (greyed while there is no
//                     tuning table)
//   MIDI CC  CONTROL: the job LEARN and CLEAR act on (a drop-down) | SET TO: what it is set to (a
//                     boxed readout), then LEARN (CANCEL while it waits) | CLEAR
//   APP               REMEMBER SETTINGS | X HIDES TO TRAY, then OPEN LEIA ON STARTUP, then HELP | QUIT, the
//                     closing row (as in the tray menu). HELP opens the help window (helpPopup) at the part that
//                     matters now.
// A drop-down opens the same Leia list as the main window's (listPopup) over the menu; MENU stays open.
enum TitleMenuCmd : int {
    MC_DARK, MC_LIGHT, MC_ZOOM0, MC_CONTROL_COLOURS = MC_ZOOM0 + kZoomCount, MC_PLAY_PAD, MC_ANYWHERE_KEY,
    MC_MEM_WRAP, MC_MEM_CLEAR, MC_EXPORT_MID,
    MC_EXPORT_SHEET, MC_OPEN_EXPORTS, MC_KEYS_CH, MC_SEND_CH, MC_BASS_CH, MC_CLOCK_IN, MC_TEMPO, MC_TAP,
    MC_LOAD_SCL, MC_SAVE_SCL, MC_LEARN_FOR, MC_LEARN, MC_LEARN_CLEAR, MC_REMEMBER, MC_TRAY_ON_CLOSE,
    MC_STARTUP, MC_HELP, MC_QUIT, MC_COUNT
};
inline bool titleMenuDropDown(int cmd) {
    return cmd == MC_KEYS_CH || cmd == MC_SEND_CH || cmd == MC_BASS_CH || cmd == MC_CLOCK_IN || cmd == MC_TEMPO || cmd == MC_LEARN_FOR || cmd == MC_ANYWHERE_KEY;
}
// The KEYS switch key's drop-down (index into kAnywhereToggles).
inline std::vector<std::string> anywhereKeyChoices() {
    std::vector<std::string> out;
    for (const mpk225::AnywhereToggleName& t : mpk225::kAnywhereToggles) out.push_back(t.label);
    return out;
}
// The values: channel 0-15 as 1-16, 16 as ANY (keyboard) or SAME (send).
inline std::string keysChannelValue(int ch) { return ch >= 0 && ch < 16 ? std::to_string(ch + 1) : std::string("ANY"); }
inline std::string sendChannelValue(int ch) { return ch >= 0 && ch < 16 ? std::to_string(ch + 1) : std::string("SAME"); }
inline std::string keysChannelText(int ch) { return "KEYBOARD CHANNEL " + keysChannelValue(ch); }
inline std::string sendChannelText(int ch) { return "SEND CHANNEL " + sendChannelValue(ch); }
// A channel drop-down's list: 1 ... 16, then ANY / SAME; the index is the channel (16 = ANY / SAME).
inline std::vector<std::string> channelChoices(bool send) {
    std::vector<std::string> out;
    for (int ch = 0; ch <= 16; ++ch) out.push_back(send ? sendChannelValue(ch) : keysChannelValue(ch));
    return out;
}
inline std::vector<std::string> learnChoices() {
    std::vector<std::string> out;
    for (int t = 0; t < kLearnTargets; ++t) out.push_back(learnTargetName(static_cast<LearnTarget>(t)));
    return out;
}
inline void titleMenuViewRows(PopRows& r, const View& v) {
    r.label("VIEW");
    r.cell(0, 3, Kind::Radio, "DARK", MC_DARK, !v.light);
    r.cell(3, 3, Kind::Radio, "LIGHT", MC_LIGHT, v.light);
    r.next();
    const int zoom = zoomIndex(v.zoom);
    for (int z = 0; z < kZoomCount; ++z)
        r.cell(z, 1, Kind::Radio, kZoomNames[z], MC_ZOOM0 + z, z == zoom);  // never greyed
    r.next();
    r.cell(0,6,Kind::Toggle,"COLOUR-CODED CONTROLS",MC_CONTROL_COLOURS,v.controlColours);
    r.next();
}
inline Popup titleMenuPopup(const View& v, const bool* fits = nullptr) {
    Popup p;
    const int top = kHeadH;  // shares the title bar's bottom line
    PopRows r{p, colX(6), top + 1 + kGap, colsW(6)};
    (void)fits;  // kept for callers; a size too big says so on the status line instead
    titleMenuViewRows(r, v);
    r.label("TOOLS");
    r.cell(0, 3, Kind::Toggle, "PLAY PAD", MC_PLAY_PAD, v.playPad);
    r.picker(3, 3, "SWITCH KEY", mpk225::kAnywhereToggles[v.anywhereKey % mpk225::kAnywhereToggleCount].label,
             MC_ANYWHERE_KEY);
    r.next();
    r.label("SKETCH");
    r.cell(0, 3, Kind::Toggle, "WRAP AT THE ENDS", MC_MEM_WRAP, v.memWrap);
    r.cell(3, 3, Kind::Button, "CLEAR SKETCH", MC_MEM_CLEAR, false, v.memAny);
    r.next();
    r.cell(0, 3, Kind::Button, "EXPORT SKETCH .MID", MC_EXPORT_MID, false, v.memAny);
    r.cell(3, 3, Kind::Button, "EXPORT SKETCH SHEET", MC_EXPORT_SHEET, false, v.memAny);
    r.next();
    r.cell(0, 6, Kind::Button, "OPEN EXPORTS FOLDER", MC_OPEN_EXPORTS, false);
    r.next();
    r.label("MIDI");
    r.picker(0, 2, "INPUT CH", keysChannelValue(v.keysChannel), MC_KEYS_CH);
    r.picker(2, 2, "SEND CH", sendChannelValue(v.sendChannel), MC_SEND_CH);
    r.picker(4, 2, "BASS CH", sendChannelValue(v.bassChannel), MC_BASS_CH);
    r.next();
    // CLOCK IN: the port the music program sends MIDI clock to (NONE, or an input that is not SEND TO's,
    // Leia's own or KEYBOARD IN's). TEMPO: the tempo for note-value RATEs (SYNC TO TEMPO on) while no clock
    // runs, 20-300 BPM; TAP sets it from four clicks. TEMPO and TAP are the internal clock (Leia sends no
    // clock), so both are greyed whenever CLOCK IN is a port, running or not; while the clock runs TEMPO shows
    // its tempo, and when it stops or is lost TEMPO keeps that tempo (M132/M134/M136).
    const bool ownTempo = v.clockIn == "NONE";
    r.picker(0, 3, "CLOCK IN", v.clockIn, MC_CLOCK_IN);
    r.picker(3, 2, "TEMPO", v.tempo, MC_TEMPO, ownTempo);
    r.cell(5, 1, Kind::Button, "TAP", MC_TAP, false, ownTempo);
    r.next();
    // LOAD .SCL reads a Scala file into the tuning table; SAVE .SCL writes the table (a tuned preset's or a
    // loaded file's) for the instrument to load, greyed while there is none. Leia sends nothing extra.
    r.cell(0, 3, Kind::Button, "LOAD .SCL...", MC_LOAD_SCL, false);
    r.cell(3, 3, Kind::Button, "SAVE .SCL", MC_SAVE_SCL, false, v.tuningAny);
    r.next();
    // MIDI CC (was the main window's pedal-or-knob row): the job LEARN and CLEAR act on, what it is
    // set to, and the two buttons. LEARN reads CANCEL while it waits for a control to move.
    r.label("MIDI CC");
    r.picker(0, 3, "CONTROL", learnTargetName(static_cast<LearnTarget>(v.learnTarget)), MC_LEARN_FOR);
    r.boxed(3, 3, "SET TO", v.knobShort);
    r.next();
    r.cell(0, 3, Kind::Button, v.learning ? "CANCEL" : "LEARN", MC_LEARN, v.learning);
    r.cell(3, 3, Kind::Button, "CLEAR", MC_LEARN_CLEAR, false);
    r.next();
    r.label("APP");
    r.cell(0, 3, Kind::Toggle, "REMEMBER SETTINGS", MC_REMEMBER, v.remember);
    r.cell(3, 3, Kind::Toggle, "X HIDES TO TRAY", MC_TRAY_ON_CLOSE, v.trayOnClose);
    r.next();
    r.cell(0, 6, Kind::Toggle, "OPEN LEIA ON STARTUP", MC_STARTUP, v.startup);
    r.next();
    // The closing row, like the tray's SHOW WINDOW | HELP | QUIT: no group label of its own.
    r.cell(0, 3, Kind::Button, "HELP", MC_HELP, false);
    r.cell(3, 3, Kind::Button, "QUIT", MC_QUIT, false);
    r.next();
    r.close(top);
    return p;
}

// ---- EXPORT ----------------------------------------------------------------------------------------
// MENU > SKETCH > EXPORT SKETCH .MID or EXPORT SKETCH SHEET opens this in MENU's place (the same six columns under
// the title bar). The options stay open when picked; SAVE AS... opens Windows' save dialog in the exports
// folder, CANCEL (or Esc, or a click outside) closes it. Every sketch chord is one step.
//   EXPORT SKETCH .MID (or EXPORT SKETCH SHEET)
//   TEMPO        [-10] [-1] 120 BPM [+1] [+10]          20-300
//   STEP         1 BEAT | 2 BEATS | 3 BEATS, then 1 BAR | 2 BARS | 4 BARS
//   MIDI CHANNEL [-] CHANNEL 1 [+]                      1-16 (greyed for the sheet, which has no notes)
//   SAVE AS... | CANCEL
enum ExportCmd : int {
    EX_BPM_DOWN10, EX_BPM_DOWN, EX_BPM_UP, EX_BPM_UP10, EX_STEP0, EX_CH_DOWN = EX_STEP0 + kExportSteps, EX_CH_UP,
    EX_SAVE, EX_CANCEL, EX_COUNT
};
inline bool exportKeeps(int cmd) { return cmd >= 0 && cmd < EX_SAVE; }
// An option cell picked: returns whether it changed anything.
inline bool applyExportCmd(ExportPrefs& e, int cmd) {
    const ExportPrefs was = e;
    static const int kBpmStep[4] = {-10, -1, 1, 10};
    if (cmd >= EX_BPM_DOWN10 && cmd <= EX_BPM_UP10)
        e.bpm = static_cast<unsigned>(std::clamp(static_cast<int>(e.bpm) + kBpmStep[cmd - EX_BPM_DOWN10], 20, 300));
    else if (cmd >= EX_STEP0 && cmd < EX_STEP0 + kExportSteps) e.beats = kExportStepBeats[cmd - EX_STEP0];
    else if (cmd == EX_CH_DOWN && e.channel > 0) --e.channel;
    else if (cmd == EX_CH_UP && e.channel < 15) ++e.channel;
    return !(e == was);
}
inline Popup exportPopup(const ExportPrefs& e, bool sheet) {
    Popup p;
    const int top = kHeadH;  // where MENU was
    PopRows r{p, colX(6), top + 1 + kGap, colsW(6)};
    r.label(sheet ? "EXPORT SKETCH SHEET" : "EXPORT SKETCH .MID");
    r.caption("TEMPO");
    r.cell(0, 1, Kind::Button, "-10", EX_BPM_DOWN10, false, e.bpm > 20);
    r.cell(1, 1, Kind::Button, "-1", EX_BPM_DOWN, false, e.bpm > 20);
    r.readout(2, 2, std::to_string(e.bpm) + " BPM");
    r.cell(4, 1, Kind::Button, "+1", EX_BPM_UP, false, e.bpm < 300);
    r.cell(5, 1, Kind::Button, "+10", EX_BPM_UP10, false, e.bpm < 300);
    r.next();
    r.caption("STEP (EACH SKETCH CHORD)");
    for (int i = 0; i < kExportSteps; ++i) {
        r.cell(2 * (i % 3), 2, Kind::Radio, kExportStepNames[i], EX_STEP0 + i, e.beats == kExportStepBeats[i]);
        if (i % 3 == 2) r.next();
    }
    r.caption("MIDI CHANNEL");
    r.cell(0, 1, Kind::Button, "-", EX_CH_DOWN, false, !sheet && e.channel > 0);
    r.readout(1, 4, sheet ? std::string("NOT IN A SHEET") : "CHANNEL " + std::to_string(e.channel + 1u));
    r.cell(5, 1, Kind::Button, "+", EX_CH_UP, false, !sheet && e.channel < 15);
    r.next();
    r.cell(0, 3, Kind::Button, "SAVE AS...", EX_SAVE, false);
    r.cell(3, 3, Kind::Button, "CANCEL", EX_CANCEL, false);
    r.next();
    r.close(top);
    return p;
}

// ---- tray menu -------------------------------------------------------------------------------------
// The tray icon's right-click menu, six columns wide, built at (0, 0); the app places it at the icon.
//   MODE   OFF | SMART | FREE, and what OFF does
//   MUSIC  KEY: the twelve notes; SCALE: the twelve scales; MIDDLE C NAME: C3 | C4 | C5
//   TOOLS  PLAY PAD (ticked while open) | KEYS: ALL WINDOWS (ticked while on), then ALL NOTES OFF
//   APP    SHOW WINDOW | HELP | QUIT (HELP shows the window with the help open)
inline const char* trayScaleName(int i) {
    switch (static_cast<ScaleMode>(i)) {
        case ScaleMode::UkrainianDorian: return "Ukrainian Dorian";
        case ScaleMode::AlteredDiminished: return "Altered dim.";
        case ScaleMode::WholeTone: return "Whole tone";
        case ScaleMode::DiminishedHalfWhole: return "Dim. half-whole";
        case ScaleMode::DiminishedWholeHalf: return "Dim. whole-half";
        default: return kScaleLongNames[i];
    }
}
inline constexpr int kScaleCount = static_cast<int>(ScaleMode::Count);
enum TrayCmd : int {
    T_MODE0 = 0, T_KEY0 = T_MODE0 + 4, T_SCALE0 = T_KEY0 + 12, T_MIDDLEC0 = T_SCALE0 + kScaleCount,
    T_PLAY_PAD = T_MIDDLEC0 + 3, T_ANYWHERE, T_PANIC, T_SHOW, T_HELP, T_QUIT, T_COUNT
};
struct TrayState {
    int mode = 1;            // 0 OFF, 1 SMART, 2 FREE
    unsigned tonic = 0;      // 0 = C
    int scale = 0;           // ScaleMode
    unsigned middleC = 4;    // the octave number middle C is named with: 3, 4 or 5
    bool playPad = false;
    bool anywhere = false;   // the pad's KEYS switch on ALL WINDOWS
};
inline Popup trayPopup(const TrayState& s) {
    Popup p;
    PopRows r{p, kMargin, kMargin, colsW(6)};
    r.label("MODE");
    static const char* const kModes[4] = {"OFF", "SMART", "FREE", "SKETCH"};
    for (int m = 0; m < 4; ++m) {
        r.cell(3 * (m % 2), 3, Kind::Radio, kModes[m], T_MODE0 + m, s.mode == m);
        if (m == 1) r.next();
    }
    r.next();
    r.caption("OFF passes notes straight through");
    r.label("MUSIC");
    r.caption("KEY");
    for (int row = 0; row < 2; ++row) {
        for (int c = 0; c < 6; ++c) {
            const int n = row * 6 + c;
            r.cell(c, 1, Kind::Radio, kTonicNames[n], T_KEY0 + n, s.tonic == static_cast<unsigned>(n));
        }
        r.next();
    }
    r.caption("SCALE");
    for (int i = 0; i < kScaleCount; ++i) {
        r.cell(2 * (i % 3), 2, Kind::Radio, upper(trayScaleName(i)), T_SCALE0 + i, s.scale == i);
        if (i % 3 == 2 || i == kScaleCount - 1) r.next();
    }
    r.caption("MIDDLE C NAME");
    for (int o = 0; o < 3; ++o)
        r.cell(2 * o, 2, Kind::Radio, "C" + std::to_string(3 + o), T_MIDDLEC0 + o, s.middleC == static_cast<unsigned>(3 + o));
    r.next();
    r.label("TOOLS");
    r.cell(0, 3, Kind::Toggle, "PLAY PAD", T_PLAY_PAD, s.playPad);
    r.cell(3, 3, Kind::Toggle, "KEYS: ALL WINDOWS", T_ANYWHERE, s.anywhere);
    r.next();
    r.cell(0, 6, Kind::Button, "ALL NOTES OFF", T_PANIC, false);
    r.next();
    r.label("APP");
    r.cell(0, 2, Kind::Button, "SHOW WINDOW", T_SHOW, false);
    r.cell(2, 2, Kind::Button, "HELP", T_HELP, false);
    r.cell(4, 2, Kind::Button, "QUIT", T_QUIT, false);
    r.next();
    r.close(0);
    return p;
}

// ---- sketch cell menu ----------------------------------------------------------------------------------
// A right-click on a sketch chord (or the menu key on a focused one): six columns wide, built at (0, 0); the
// app places it at the mouse. Every edit can be undone (UNDO SKETCH, Ctrl+Z); none asks first.
//   SKETCH <n>/<count>: <chord>       (the chord name keeps its case: Am7, not AM7)
//   INSERT LAST PLAYED HERE | REPLACE WITH LAST PLAYED   (greyed with nothing played; INSERT also when full)
//   MOVE LEFT | MOVE RIGHT                               (greyed at the ends)
//   REMOVE FROM SKETCH
enum SavedCellCmd : int { SC_INSERT, SC_REPLACE, SC_LEFT, SC_RIGHT, SC_DELETE, SC_ADD_SUGGESTION, SC_ASSIGN_KEY, SC_UNASSIGN_KEY, SC_SAVE_BANK, SC_EXPLORE, SC_DELETE_BANK, SC_COUNT };
struct SavedCellState {
    int index = 0, count = 0;  // the chord (0 = first) and how many the sketch holds
    std::string label;         // the chord's name, as the cell shows it
    bool played = false;       // something was played since start (the last played chord exists)
    bool full = false;         // the sketch holds as many as it can
    bool assignable = false, explore = false;
};
inline Popup savedCellPopup(const SavedCellState& s) {
    Popup p;
    PopRows r{p, kMargin, kMargin, colsW(6)};
    // Bug 3: not through label(), which upper-cases: the chord name keeps its case.
    p.texts.push_back(PopText{r.x, r.y, r.w, "SKETCH " + std::to_string(s.index + 1) + "/" + std::to_string(s.count) + ": " + s.label, true});
    r.next();
    r.cell(0, 6, Kind::Button, "INSERT LAST PLAYED HERE", SC_INSERT, false, s.played && !s.full);
    r.next();
    r.cell(0, 6, Kind::Button, "REPLACE WITH LAST PLAYED", SC_REPLACE, false, s.played);
    r.next();
    r.cell(0, 3, Kind::Button, "MOVE LEFT", SC_LEFT, false, s.index > 0);
    r.cell(3, 3, Kind::Button, "MOVE RIGHT", SC_RIGHT, false, s.index + 1 < s.count);
    r.next();
    r.cell(0, 6, Kind::Button, "REMOVE FROM SKETCH", SC_DELETE, false);
    r.next();
    if(s.assignable){r.cell(0,6,Kind::Button,"ASSIGN TO KEY...",SC_ASSIGN_KEY,false);r.next();}
    if(s.explore){r.cell(0,6,Kind::Button,"EXPLORE FROM HERE",SC_EXPLORE,false);r.next();}
    r.close(0);
    return p;
}

inline Popup suggestionCellPopup(const std::string& label, bool full, bool assignable=false, const std::string& source="TRY NEXT", const std::string& unassign="", bool bank=false) {
    Popup p;
    PopRows r{p, kMargin, kMargin, colsW(3)};
    p.texts.push_back(PopText{r.x, r.y, r.w, source + ": " + label, true});
    r.next();
    if(bank){r.cell(0,3,Kind::Button,"SAVE TO BANK",SC_SAVE_BANK,false);r.next();
        r.cell(0,3,Kind::Button,"EXPLORE FROM HERE",SC_EXPLORE,false);r.next();}
    r.cell(0, 3, Kind::Button, "ADD TO SKETCH", SC_ADD_SUGGESTION, false, !full);
    r.next();
    if(assignable){r.cell(0,3,Kind::Button,"ASSIGN TO KEY...",SC_ASSIGN_KEY,false);r.next();}
    if(!unassign.empty()){r.cell(0,3,Kind::Button,unassign,SC_UNASSIGN_KEY,false);r.next();}
    r.close(0);
    return p;
}

inline Popup bankCellPopup(const std::string& label,unsigned keys,unsigned steps,bool full,bool assignable){
    Popup p;PopRows r{p,kMargin,kMargin,colsW(4)};
    p.texts.push_back(PopText{r.x,r.y,r.w,"BANK: "+label,true});r.next();
    r.label(std::to_string(keys)+" KEY ASSIGNMENTS / "+std::to_string(steps)+" SKETCH USES");
    r.cell(0,4,Kind::Button,"ADD TO SKETCH",SC_ADD_SUGGESTION,false,!full);r.next();
    r.cell(0,4,Kind::Button,"EXPLORE FROM HERE",SC_EXPLORE,false);r.next();
    if(assignable){r.cell(0,4,Kind::Button,"ASSIGN TO KEY...",SC_ASSIGN_KEY,false);r.next();}
    r.cell(0,4,Kind::Button,"DELETE FROM BANK",SC_DELETE_BANK,false,!keys&&!steps);r.next();
    r.close(0);return p;
}

// Exact key picker: octave bands, then note, including absolute MIDI number.
inline Popup assignmentOctaves(unsigned middleC){
    Popup p;PopRows r{p,kMargin,kMargin,colsW(6)};r.label("ASSIGN CHORD: CHOOSE OCTAVE");
    for(int g=0;g<11;++g){
        r.cell((g%2)*3,3,Kind::Button,noteNameOctave(uint8_t(g*12),middleC)+" - "+
            noteNameOctave(uint8_t(std::min(g*12+11,127)),middleC),g,false);
        if(g%2||g==10)r.next();
    }
    r.close(0);return p;
}
inline Popup assignmentNotes(int group,unsigned middleC){
    Popup p;PopRows r{p,kMargin,kMargin,colsW(6)};r.label("CHOOSE EXACT MIDI KEY");
    for(int j=0;j<12&&group*12+j<128;++j){
        int n=group*12+j;
        r.cell((j%3)*2,2,Kind::Button,noteNameOctave(uint8_t(n),middleC)+" ["+std::to_string(n)+"]",n,false);
        if(j%3==2||n==127)r.next();
    }
    r.close(0);return p;
}
inline Popup assignmentReplace(const std::string& key,const std::string& oldName,const std::string& newName){
    Popup p;PopRows r{p,kMargin,kMargin,colsW(6)};r.label("REPLACE "+key+" ASSIGNMENT?");
    p.texts.push_back(PopText{r.x,r.y,r.w,oldName+" -> "+newName,true});r.next();
    r.cell(0,3,Kind::Button,"CANCEL",0,false);r.cell(3,3,Kind::Button,"REPLACE",1,false);
    r.next();r.close(0);return p;
}

// ---- PRESET ----------------------------------------------------------------------------------------
// The title bar's PRESET box opens one fixed panel in MENU's place: the window's last six columns, hanging
// from the title-bar line, its rows on the window's own rows. Nothing ever opens sideways.
//   NAME: <typed> (columns 0-2)        | SAVE PRESET, REPLACE PRESET or CONFIRM REPLACE (3-5)
//   UNDO PRESET LOAD (0-2)             | DELETE PRESET or CONFIRM DELETE (3-5)
//   GROUPS (0-1)                       PRESETS IN <GROUP> (2-5)
//   USER              2               |the chosen group's presets in one scrolling list; a group that
//   [JAZZ            85]==============|holds more than one sub-type has a filled heading band for each
//   ...                               |(MAJOR, DORIAN, LEAD-INS...), its presets indented under it; a
//                                     |scroll bar in the right margin
// M72: the rows are text on the panel, not buttons. The left pane is a column of tabs: every group (USER
// first) with its count at the right edge, the chosen one filled in the heading colour out to the presets
// pane's edge (a heading-colour line down its left side), so it reads as joined to its list. It does not
// scroll (on a screen too short for it, it scrolls with the keys and the wheel). The right pane is always as
// tall as the left, so the frame keeps its size whichever group is chosen. The lit preset has a light band
// across its row, as has the row under the pointer or the keys; a lamp is lit on the loaded preset and on its
// group.
struct PresetActs {
    std::string name;  // NAME: typed so far
    bool undoLoad = false, nameOk = false, exists = false, deleteArmed = false, replaceArmed = false;
};
inline PresetActs presetActs(const View& v) {
    PresetActs a;
    a.name = v.presetName;
    a.undoLoad = v.undoLoad;
    a.nameOk = v.presetNameOk;
    a.exists = v.presetExists;
    a.deleteArmed = v.deleteArmed;
    a.replaceArmed = v.replaceArmed && v.presetExists;
    return a;
}
// PA_SAVE_ENTER: Enter while NAME takes typing (the app asks REPLACE first when the name is saved).
enum PresetActCmd : int { PA_UNDO_LOAD = 1 << 20, PA_NAME, PA_SAVE, PA_DELETE, PA_SAVE_ENTER, PA_INIT };
inline constexpr int PA_COPY_TEXT = -10001, PA_PASTE_TEXT = -10002;
inline bool isPresetAct(int cmd) { return (cmd >= PA_UNDO_LOAD && cmd <= PA_INIT) || cmd == PA_COPY_TEXT || cmd == PA_PASTE_TEXT; }
// PopInfo::list in the panel: the action cells (kid 0 NAME, 1 SAVE, 2 UNDO, 3 DELETE), the groups (kid =
// group), the presets (kid = row in the chosen group).
enum PresetZone : int { PZ_ACTS = 0, PZ_GROUPS = 1, PZ_ROWS = 2 };
inline constexpr int kPresetPanelRows = 18;     // list rows: USER and the 16 built-in groups fit, with room
inline constexpr int kPresetPanelMinRows = 6;   // fewest list rows on a short screen
// The panel's height with `rows` list rows: the frame line, a gap, four rows (actions, actions, actions, labels),
// the list rows, the screen's last gap, the margin.
inline int presetPanelHeight(int rows) { return 1 + (4 + rows) * kPitch + kGap + kMargin; }
// How many list rows fit under the title bar in the work area (canvas pixels).
inline int presetPanelRows(Rect area) {
    const int avail = area.y + area.h - std::max(kHeadH, area.y);
    int rows = kPresetPanelRows;
    while (rows > kPresetPanelMinRows && presetPanelHeight(rows) > avail) --rows;
    return rows;
}
// What the panel shows: the chosen group, the first preset row and the first group shown, the lit preset
// row (-1 none) and whether NAME takes typing.
struct PresetView {
    int group = 0, first = 0, groupFirst = 0, sel = -1;
    bool editing = false;
};
// The presets' screen (Q175, as CHORDS FOR and a Triton's list): four columns from the third, its frame
// one gap outside the rows (above the first row, below the last, at both sides), the scroll bar inside its
// right frame line. The groups are tabs beside it; the chosen one opens into the screen.
inline Rect presetScreen(int x2, int listTop, int rows) { return Rect{x2, listTop - kGap, colsW(4), rows * kPitch + kGap}; }
// The rows' width on that screen: a gap each side, the scroll bar's room always kept, so rows and headings
// line up from group to group.
inline int presetRowW() { return colsW(4) - 2 * kGap - scrollBarRoom(); }
inline Popup presetPanelPopup(const PresetMenu& m, const PresetView& s, Rect area, const PresetActs& a) {
    Popup p;
    const int top = kHeadH;  // shares the title bar's bottom line, as MENU
    const int rows = presetPanelRows(area);
    const int ng = static_cast<int>(m.groups.size());
    const int gi = std::clamp(s.group, 0, std::max(0, ng - 1));
    static const PresetGroup kNoGroup{};
    const PresetGroup& g = ng > 0 ? m.groups[static_cast<size_t>(gi)] : kNoGroup;
    const int n = static_cast<int>(g.rows.size());
    const bool leafSel = s.sel >= 0 && s.sel < n && g.rows[static_cast<size_t>(s.sel)].leaf >= 0;
    PopRows r{p, colX(6), top + 1 + kGap, colsW(6)};
    auto mark = [&](int kid) {
        p.info.back().list = PZ_ACTS;
        p.info.back().kid = kid;
    };
    r.cell(0, 3, Kind::Edit, "NAME", PA_NAME, false);
    p.cells.back().value = a.name;
    mark(0);
    r.cell(3, 3, Kind::Button, a.replaceArmed ? "CONFIRM REPLACE" : a.exists ? "REPLACE PRESET" : "SAVE PRESET", PA_SAVE,
           a.replaceArmed, a.nameOk);
    mark(1);
    r.next();
    r.cell(0, 2, Kind::Button, "INIT PRESET", PA_INIT, false, true);
    mark(6);
    r.cell(2, 2, Kind::Button, "UNDO PRESET LOAD", PA_UNDO_LOAD, false, a.undoLoad);
    mark(2);
    const bool armed = a.deleteArmed && leafSel;
    r.cell(4, 2, Kind::Button, armed ? "CONFIRM DELETE" : "DELETE PRESET", PA_DELETE, armed, leafSel);
    mark(3);
    r.next();
    r.cell(0, 3, Kind::Button, "COPY AS TEXT", PA_COPY_TEXT, false, true);
    mark(4);
    r.cell(3, 3, Kind::Button, "PASTE PRESET", PA_PASTE_TEXT, false, true);
    mark(5);
    r.next();
    const int x2 = r.x + 2 * kColPitch;  // the presets pane
    p.texts.push_back(PopText{r.x, r.y, colsW(2), "GROUPS", true});
    p.texts.push_back(PopText{x2, r.y, colsW(4), "PRESETS IN " + upper(g.label), true});
    r.next();
    const int listTop = r.y;
    const int gFirst = std::clamp(s.groupFirst, 0, std::max(0, ng - rows));
    for (int i = gFirst; i < std::min(ng, gFirst + rows); ++i) {
        const PresetGroup& gr = m.groups[static_cast<size_t>(i)];
        Control c;
        c.id = static_cast<int>(p.cells.size());
        c.kind = Kind::Radio;
        c.r = Rect{r.x, listTop + (i - gFirst) * kPitch, colsW(2) + kGap, kCtlH};  // a tab out to the pane's edge
        c.label = upper(gr.label);
        c.value = std::to_string(gr.count);
        c.on = m.current >= 0 && i == m.currentGroup;
        PopInfo in;
        in.list = PZ_GROUPS;
        in.kid = i;
        in.group = true;
        in.row = true;
        in.plain = true;
        in.open = i == gi;
        p.cells.push_back(c);
        p.info.push_back(in);
    }
    const int first = std::clamp(s.first, 0, std::max(0, n - rows));
    p.listTotal = n, p.listShown = rows, p.listFirst = first;
    const Rect screen = presetScreen(x2, listTop, rows);
    p.screens.push_back(screen);
    const int px = x2 + kGap, pw = presetRowW();  // every row and heading: one left edge, no indent
    auto heading = [&](int y, const std::string& label) {
        // A section heading (MAJOR, DORIAN, LEAD-INS ...): CHORDS FOR's band the rows' width, not a cell, so
        // it is never lit or chosen and Up/Down pass over it.
        PopText t{px, y, pw, upper(label)};
        t.band = t.screen = true;
        p.texts.push_back(t);
    };
    if (n == 0) {
        PopText t{px, listTop, pw, "NO SAVED PRESETS YET"};
        t.screen = true;
        p.texts.push_back(t);
    }
    // Scrolled into a section, its heading stays in the top row (over the row it covers there), so the
    // presets shown always say what they are.
    int sticky = -1;
    if (first > 0 && first < n && !g.rows[static_cast<size_t>(first)].heading)
        for (int i = 0; i < first; ++i)
            if (g.rows[static_cast<size_t>(i)].heading) sticky = i;
    for (int i = first; i < std::min(n, first + rows); ++i) {
        const PresetRow& row = g.rows[static_cast<size_t>(i)];
        const int y = listTop + (i - first) * kPitch;
        if (i == first && sticky >= 0) {
            heading(y, g.rows[static_cast<size_t>(sticky)].label);
            continue;
        }
        if (row.heading) {
            heading(y, row.label);
            continue;
        }
        Control c;
        c.id = static_cast<int>(p.cells.size());
        c.kind = Kind::Radio;
        c.r = Rect{px, y, pw, kCtlH};
        c.label = upper(row.label);
        c.on = row.leaf == m.current;
        PopInfo in;
        in.list = PZ_ROWS;
        in.kid = i;
        in.cmd = row.leaf;
        in.row = true;
        in.plain = true;
        in.open = i == s.sel;
        p.cells.push_back(c);
        p.info.push_back(in);
    }
    // The scroll bar, as CHORDS FOR's: inside the screen's right frame line, always there (the whole track
    // its thumb when every row shows).
    p.track = scrollTrack(screen);
    p.typing = s.editing ? 0 : -1;
    r.y = screen.y + screen.h + kGap;  // the margin below the screen, as at its sides
    r.close(top);
    // Kept on the screen: moved up only when even the fewest rows do not fit, and sideways at the edges.
    const Rect f = p.panels[0];
    int dx = 0, dy = 0;
    if (f.x + f.w > area.x + area.w) dx = area.x + area.w - f.x - f.w;
    if (f.x + dx < area.x) dx = area.x - f.x;
    if (f.y + f.h > area.y + area.h) dy = area.y + area.h - f.y - f.h;
    if (f.y + dy < area.y) dy = area.y - f.y;
    movePopup(p, dx, dy);
    return p;
}

// ---- drop-down lists -------------------------------------------------------------------------------
// Every drop-down (KEY, SCALE, VOICING, KEYS, EXTENSIONS, RANGE, LEAD TO, FAMILY, KEYBOARD IN, SEND TO, SAVE and
// MENU's KEYBOARD CHANNEL, SEND CHANNEL and CONTROL) opens this list, a list you pick from (Q175): a screen
// with CHORDS FOR's plain rows (the current choice bright with ">", the lit one a bright band), exactly as
// wide as the drop-down box (Q161), moved sideways only where the screen ends. It
// opens under the drop-down, sharing its bottom line, when every row fits there or there is more room
// there than above, else above it sharing its top line. Rows that do not fit scroll: Leia's one scroll bar
// down the screen's right side shows where the shown rows are. An empty choice is a separator (a thin rule
// the row's width); no choices at all shows one greyed (NONE FOUND) row.
// items: the choices as shown; current: the picked one (-1 none); ticks: more lit lamps (may be empty);
// anchor: the drop-down; area: the screen's work area, both in window canvas pixels; first: the first row
// shown (clamped).
inline constexpr const char* kNoneFound = "(NONE FOUND)";
inline bool listHeading(const std::string& s) { return !s.empty() && s[0] == 1; }
inline std::vector<std::string> scaleMenuItems() {
    std::vector<std::string> out;
    for (const auto& g : kScaleMenuGroups) {
        out.push_back(std::string(1, char(1)) + g.name);
        for (unsigned i=g.first; i<g.first+g.count; ++i)
            out.push_back(upper(kScaleLongNames[static_cast<unsigned>(kScaleMenuOrder[i])]));
    }
    return out;
}
inline int scaleMenuModeAt(int row) {
    if (row < 0) return -1;
    for (const auto& g : kScaleMenuGroups) {
        if (row == 0) return -1;
        --row;
        if (row < static_cast<int>(g.count)) return static_cast<int>(kScaleMenuOrder[g.first+row]);
        row -= static_cast<int>(g.count);
    }
    return -1;
}
inline int scaleMenuRow(int mode) {
    const auto items=scaleMenuItems();
    for (int i=0; i<static_cast<int>(items.size()); ++i)
        if (scaleMenuModeAt(i)==mode && mode>=0) return i;
    return -1;
}

inline Popup listPopup(const std::vector<std::string>& items, int current, const std::vector<bool>& ticks, Rect anchor,
                       Rect area, int first) {
    Popup p;
    const bool none = items.empty();
    const int n = none ? 1 : static_cast<int>(items.size());
    // Q161: the list is exactly as wide as its drop-down box (same left and right edge); its rows sit one
    // gap inside the frame all round (the same gap as between rows), a scroll bar takes one more gap, and a
    // choice still too long for its row ends in "..." (drawText).
    int fw = std::max(anchor.w, 3 * kGap + 2 * gM.boxTextDx + gM.lampTextDx);
    bool grouped=false;
    for (const auto& item : items) if (listHeading(item)) grouped=true;
    if (grouped) {
        for (const auto& item : items) {
            const auto label=listHeading(item) ? item.substr(1) : item;
            fw=std::max(fw,static_cast<int>(textW(label))+4*kGap+2*gM.boxTextDx+gM.lampTextDx+scrollBarRoom());
        }
        fw=std::min(fw,area.w);
    }
    const int areaRight = area.x + area.w, areaBottom = area.y + area.h;
    int fx = anchor.x;
    if (fx + fw > areaRight) fx = areaRight - fw;
    if (fx < area.x) fx = area.x;
    const int yBelow = anchor.y + kCtlH - 1;
    const int fitBelow = (areaBottom - yBelow - 1 - kGap) / kPitch, fitAbove = (anchor.y - area.y - kGap) / kPitch;
    const bool below = n <= fitBelow || fitBelow >= fitAbove;
    const int shown = std::max(1, std::min(n, below ? fitBelow : fitAbove));
    const int w = fw - 2 * kGap - (shown < n ? scrollBarRoom() : 0);
    first = std::clamp(first, 0, n - shown);
    const int h = below ? 1 + kGap + shown * kPitch : kGap + shown * kPitch + 1;
    const int fy = below ? yBelow : anchor.y - h + 1, top = below ? fy + 1 + kGap : fy + kGap;
    p.panels.push_back(Rect{fx, fy, fw, h});
    p.screens.push_back(Rect{fx, fy, fw, h});  // the whole list is a screen, as CHORDS FOR (Q175)
    p.listTotal = n, p.listShown = shown, p.listFirst = first;
    for (int i = first; i < first + shown; ++i) {
        const int y = top + (i - first) * kPitch;
        if (!none && listHeading(items[static_cast<size_t>(i)])) {
            PopText t{fx+kGap,y,w,items[static_cast<size_t>(i)].substr(1)};
            t.screen=true; t.band=true;
            p.texts.push_back(t);
            continue;
        }
        if (!none && items[static_cast<size_t>(i)].empty()) {
            PopText t{fx + kGap, y, w, ""};
            t.screen = true;
            p.texts.push_back(t);
            continue;
        }
        Control c;
        c.id = static_cast<int>(p.cells.size());
        c.kind = Kind::Radio;
        c.r = Rect{fx + kGap, y, w, kCtlH};
        c.label = none ? std::string(kNoneFound) : items[static_cast<size_t>(i)];
        c.on = !none && (i == current || (static_cast<size_t>(i) < ticks.size() && ticks[static_cast<size_t>(i)]));
        c.enabled = !none;
        PopInfo in;
        in.cmd = none ? -1 : i;
        in.kid = i;
        in.row = true;
        in.plain = true;
        p.cells.push_back(c);
        p.info.push_back(in);
    }
    // The scroll bar, as CHORDS FOR's: centred between the rows and the frame's right line.
    if (shown < n) p.track = scrollTrack(p.panels[0]);
    return p;
}
// The scroll bar's thumb inside the track: never shorter than two controls' height (or the track).
inline int thumbMinH() { return gM.thumbMin; }
// The thumb where the list scrolls (ChordsGui.h scrollThumb), else nothing.
inline Rect listThumb(const Popup& p) {
    if (p.listShown >= p.listTotal || p.track.h <= 0) return Rect{};
    return scrollThumb(p.track, p.listTotal, p.listShown, p.listFirst);
}
// The lit choice of a drop-down: its row drawn as the lit band (PopInfo::open).
inline void markLit(Popup& p, int lit) {
    for (PopInfo& in : p.info) in.open = lit >= 0 && in.cmd == lit;
}

// ---- drawing ---------------------------------------------------------------------------------------
// A list row: a lamp, the name (ending in "..." when cut) and, for a PRESET group, its count right-aligned
// in dim text. A chosen group or lit preset (in.open) is drawn pressed in.
// Q175: a row you pick from a list (in.plain) has no frame and no lamp. On its screen (a preset, a
// drop-down choice, a HELP part) it is CHORDS FOR's row: dim screen text, the current one bright with ">"
// before it, the lit one (in.open) a bright band with the text in the screen's colour.
// A PRESET group is a tab on the panel beside the screen: text in the panel's colours, its count at the
// right, ">" on the current preset's group; the chosen group's tab is the screen's colour and opens into
// it (the screen's frame line is gone where they meet), as a Triton's list.
// The width a group tab is drawn: its two columns (its hit rect reaches on across the gap to the screen).
inline Rect groupTabRect(const Rect& hit) { return Rect{hit.x, hit.y, colsW(2), hit.h}; }
inline void drawPlainRow(Canvas& c, const Control& k, const PopInfo& in) {
    const int ty = k.r.y + kTextDy;
    if (in.group) {
        const Rect r = groupTabRect(k.r);
        if (in.open) {
            const int w = k.r.w + 1;  // over the screen's frame line: the tab opens into the screen
            c.fill(Rect{r.x, r.y, w, r.h}, R_DISP_BG);
            c.hline(r.x, r.y, w, R_LINE);
            c.hline(r.x, r.y + r.h - 1, w, R_LINE);
            c.vline(r.x, r.y, r.h, R_LINE);
        }
        const uint8_t text = in.open ? R_DISP_ON : R_TEXT, count = in.open ? R_DISP_MID : R_TEXT_DIM;
        if (k.on) (void)drawText(c, r.x + gM.listMarkDx, ty, ">", text);
        const int tx = r.x + kPanelTextDx;
        int right = r.x + r.w - gM.boxTextDx;
        if (!k.value.empty()) {
            const int vw = textW(k.value);
            (void)drawText(c, right - vw, ty, k.value, count);
            right -= vw + kLabelGap;
        }
        (void)drawText(c, tx, ty, k.label, text, right - tx);
        return;
    }
    if (in.open) c.fill(k.r, R_DISP_MID);
    const uint8_t text = in.open ? R_DISP_BG : k.on && k.enabled ? R_DISP_ON : R_DISP_MID;
    if (k.on) (void)drawText(c, k.r.x + gM.listMarkDx, ty, ">", text);
    const int tx = k.r.x + kPanelTextDx;
    (void)drawText(c, tx, ty, k.label, text, k.r.x + k.r.w - gM.boxTextDx - tx);
}
// Where the cursor is on a plain row. The keys' cursor is the window's focus ring; the pointer's is a
// one-pixel outline (bright on the screen, dim on the panel; inside a filled band, in the band's ground).
inline void drawPlainCursor(Canvas& c, const Control& k, const PopInfo& in, bool keys) {
    const Rect r = in.group ? groupTabRect(k.r) : k.r;
    if (keys) return drawFocus(c, r);
    if (in.group) c.frame(in.open ? inset(r, 1) : r, in.open ? R_DISP_MID : R_TEXT_DIM);
    else if (in.open) c.frame(inset(r, 1), R_DISP_BG);
    else c.frame(r, R_DISP_MID);
}
inline void drawPresetRow(Canvas& c, const Control& k, const PopInfo& in) {
    if (in.plain) return drawPlainRow(c, k, in);
    const bool chosenGroup = in.group && in.open && k.enabled;
    drawBevel(c, k.r, in.open, k.enabled);
    if (chosenGroup) c.fill(inset(k.r, 1), R_HEAD);
    const int dy = in.open ? 1 : 0;
    const uint8_t text = chosenGroup ? R_HEAD_TEXT : k.enabled ? R_TEXT : R_TEXT_DIM;
    const Rect led{k.r.x + gM.boxTextDx, k.r.y + gM.lampDy, gM.lampS, gM.lampS};
    if (k.on) c.fill(led, R_ACCENT);
    else c.frame(led, chosenGroup ? R_HEAD_TEXT : R_FACE_LO);
    const int tx = led.x + gM.lampTextDx;
    int right = k.r.x + k.r.w - gM.boxTextDx;
    if (!k.value.empty()) {
        const int vw = textW(k.value);
        (void)drawText(c, right - vw + dy, k.r.y + kTextDy + dy, k.value, chosenGroup ? R_HEAD_TEXT : R_TEXT_DIM);
        right -= vw + kLabelGap;
    }
    (void)drawText(c, tx + dy, k.r.y + kTextDy + dy, k.label, text, right - tx);
}
// HELP's bold: each letter drawn twice, one pixel apart, and one pixel more between letters, so the space
// between letters stays what it is in plain text. boldW is the width drawn.
inline int boldW(size_t n) { return n ? static_cast<int>(n) * (kFontAdvance + 1) - kFontSpace() : 0; }
inline int boldW(const std::string& s) { return boldW(glyphs(s).size()); }
inline int drawBold(Canvas& c, int x, int y, const std::string& s, uint8_t col, int maxW = -1) {
    std::vector<int> g = glyphs(s);
    while (maxW >= 0 && !g.empty() && boldW(g.size()) > maxW) g.pop_back();
    c.mark(x, y, s, false);
    for (size_t i = 0; i < g.size(); ++i) {
        const int gx = x + static_cast<int>(i) * (kFontAdvance + 1);
        drawGlyph(c, gx, y, g[i], col);
        drawGlyph(c, gx + 1, y, g[i], col);
    }
    return boldW(g.size());
}
// The width a PopText's text takes: bold or plain.
inline int popTextW(const PopText& t) { return t.bold ? boldW(t.s) : textW(t.s); }
// M106: where a group label's parts go, from its slot's left edge: the left rule [0, leftEnd), the text from
// textX, the right rule [rightFrom, w). Equal rules; centred only when each rule is at least kGap long.
struct LabelSpans {
    bool centred = false;
    int leftEnd = 0, textX = 0, rightFrom = 0;
};
inline LabelSpans labelSpans(const PopText& t) {
    LabelSpans s;
    if (!t.rule || t.s.empty()) return s;
    const int tw = popTextW(t), rule = (t.w - tw - 2 * kLabelGap) / 2;
    if (rule < kGap) return s;
    s.centred = true;
    s.leftEnd = rule;
    s.textX = rule + kLabelGap;
    s.rightFrom = t.w - rule;
    return s;
}
// M81: one letter's step on a line of HELP's text (a bold heading's letters are one pixel wider apart), and
// the band of a line whose row top is y: its letters with half a gap above and below, so the bands of a
// paragraph's lines (kFontH + kGap apart, helpLineH) meet without overlapping. A selection fills it; a link's
// box is it over the link's letters, half a gap wider each side.
inline int helpAdvance(bool bold) { return bold ? kFontAdvance + 1 : kFontAdvance; }
inline Rect helpBand(int x, int y, int w) { return Rect{x, y + kTextDy - kGap / 2, w, kFontH + kGap}; }
// dx, dy: where the popup's (0, 0) is on the canvas.
inline void drawPopup(Canvas& c, const Popup& p, int dx = 0, int dy = 0) {
    View v;
    v.focus = v.pressed = -1;
    for (Rect f : p.panels) drawBevel(c, Rect{f.x + dx, f.y + dy, f.w, f.h}, false, true);
    for (Rect s : p.screens) {
        const Rect r{s.x + dx, s.y + dy, s.w, s.h};
        c.frame(r, R_LINE);
        c.fill(inset(r, 1), R_DISP_BG);
    }
    for (const PopText& t : p.texts) {
        const int x = t.x + dx, y = t.y + dy;
        if (t.band) {
            // A section heading on a list's screen: CHORDS FOR's band, one row high, its text where a row's
            // starts.
            c.fill(Rect{x, y, t.w, kCtlH}, R_DISP_OFF);
            (void)drawText(c, x + kPanelTextDx, y + kTextDy, t.s, R_DISP_ON, t.w - kPanelTextDx - gM.boxTextDx);
            continue;
        }
        if (t.screen) {
            // On a screen: a separator line the row's width, or dim screen text where a row's starts.
            if (t.s.empty()) c.hline(x, y + kCtlH / 2, t.w, R_DISP_OFF);
            else (void)drawText(c, x + kPanelTextDx, y + kTextDy, t.s, R_DISP_MID, t.w - kPanelTextDx);
            continue;
        }
        if (t.body) {
            // M81: the selection is a title-bar band (R_HEAD) over its letters, which are drawn in its text
            // colour; a link's letters are the screen's mid green, underlined.
            const int adv = helpAdvance(t.bold), gy = y + kTextDy;
            const std::vector<int> g = glyphs(t.s);
            const int n = static_cast<int>(g.size());
            const int a = std::clamp(t.selFrom, 0, n), b = std::clamp(t.selTo, 0, n);
            if (b > a) c.fill(helpBand(x + a * adv, y, (b - a) * adv), R_HEAD);
            if (t.bold) (void)drawBold(c, x, gy, t.s, R_TEXT, t.w);
            else (void)drawText(c, x, gy, t.s, R_TEXT, t.w);
            auto letter = [&](int i, uint8_t col) {
                drawGlyph(c, x + i * adv, gy, g[static_cast<size_t>(i)], col);
                if (t.bold) drawGlyph(c, x + i * adv + 1, gy, g[static_cast<size_t>(i)], col);
            };
            for (const PopLink& l : p.links) {
                if (l.line != t.line) continue;
                for (int i = std::max(0, l.from); i < std::min(n, l.to); ++i) {
                    const uint8_t col = i >= a && i < b ? R_HEAD_TEXT : R_DISP_MID;
                    letter(i, col);
                    c.hline(x + i * adv, gy + kFontH, i + 1 < l.to ? adv : adv - kFontSpace(), col);
                }
                if (p.keys && l.index == p.linkFocus) c.frame(Rect{l.r.x + dx, l.r.y + dy, l.r.w, l.r.h}, R_TEXT);
            }
            for (int i = a; i < b; ++i) letter(i, R_HEAD_TEXT);
            continue;
        }
        if (t.value) {
            const int tw = std::min(textW(t.s), t.w);
            (void)drawText(c, x + (t.w - tw) / 2, y + kTextDy, t.s, R_TEXT, t.w);
            continue;
        }
        if (t.box) {
            // A drop-down's field (ChordsGui.h drawControl, Kind::Picker) without the arrow button.
            const Rect r{x, y, t.w, kCtlH};
            c.frame(r, R_LINE);
            const Rect in = inset(r, 1);
            c.fill(in, R_FACE_HI);
            c.hline(in.x, in.y, in.w, R_FACE_LO);
            const int pre = drawText(c, x + gM.boxTextDx, y + kTextDy, t.s + ":", R_TEXT_DIM) + gM.nameGap;
            (void)drawText(c, x + gM.boxTextDx + pre, y + kTextDy, t.val, R_TEXT, t.w - 2 * gM.boxTextDx - pre);
            continue;
        }
        // A separator (no text) is a rule the slot's width. A group label (M106) is "---- VIEW ----": the
        // text centred in its slot, kLabelGap from an equal rule on each side, both rules reaching the slot's
        // edges (when the slot's spare width is odd, the right gap takes the one spare pixel). A label too long
        // for a rule of kGap on each side keeps the old form: text from the left, the rule after it. The rule
        // is etched (a dark line over a light one), so it shows on both themes' faces.
        auto etch = [&](int from, int to) {
            if (to <= from) return;
            c.hline(from, y + kCtlH / 2, to - from, R_FACE_LO);
            c.hline(from, y + kCtlH / 2 + 1, to - from, R_FACE_HI);
        };
        const LabelSpans ls = labelSpans(t);
        if (ls.centred) {
            (void)(t.bold ? drawBold(c, x + ls.textX, y + kTextDy, t.s, R_TEXT, t.w) : drawText(c, x + ls.textX, y + kTextDy, t.s, R_TEXT_DIM, t.w));
            etch(x, x + ls.leftEnd);
            etch(x + ls.rightFrom, x + t.w);
            continue;
        }
        const int end = x + (t.bold ? drawBold(c, x, y + kTextDy, t.s, R_TEXT, t.w) : drawText(c, x, y + kTextDy, t.s, R_TEXT_DIM, t.w));
        const int from = t.s.empty() ? x : end + kLabelGap;
        if (t.rule) etch(from, x + t.w);
    }
    if (p.track.w > 0 && p.track.h > 0) {
        // The one scroll bar (ChordsGui.h drawScrollBar): the whole track its thumb when every row shows.
        const Rect tr{p.track.x + dx, p.track.y + dy, p.track.w, p.track.h};
        const Rect th = scrollThumb(tr, p.listTotal, p.listShown, p.listFirst);
        drawScrollBar(c, tr, th, p.trackOnScreen);
    }
    for (size_t i = 0; i < p.cells.size(); ++i) {
        Control k = p.cells[i];
        k.id = -100;  // a popup cell's id is its place in the popup, not a window control's (C_VOICING, C_SKETCH)
        k.r.x += dx, k.r.y += dy;
        if (p.info[i].row) drawPresetRow(c, k, p.info[i]);
        else if (static_cast<int>(i) == p.typing) {
            View t = v;
            k.id = t.focus = -101;  // the field taking typing shows its caret
            drawControl(c, k, t);
        } else drawControl(c, k, v);
        const bool ring = p.keys && static_cast<int>(i) == p.cursor, under = static_cast<int>(i) == p.hot;
        if (!k.enabled || (!ring && !under)) continue;
        if (p.info[i].plain) {
            // The pointer's thin outline, under the keys' focus ring when both are on one row.
            if (under) drawPlainCursor(c, k, p.info[i], false);
            if (ring) drawPlainCursor(c, k, p.info[i], true);
            continue;
        }
        // A button (what you press): lit lighter under the pointer or the keys; the keys' one has the ring.
        const Rect lit = inset(k.r, 2);
        for (int y = lit.y; y < lit.y + lit.h; ++y)
            for (int x = lit.x; x < lit.x + lit.w; ++x)
                if (c.at(x, y) == R_FACE) c.set(x, y, R_FACE_HI);
        if (ring) drawFocus(c, k.r);
    }
}

// ---- mouse and keys --------------------------------------------------------------------------------
inline constexpr int kPopNone = -2, kPopClose = -1;  // what an input did, else the command picked
enum PopKey { PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_ENTER, PK_ESC, PK_PGUP, PK_PGDN, PK_HOME, PK_END };

// ---- HELP ------------------------------------------------------------------------------------------
// MENU > HELP, the tray menu's HELP and a click on the status line open Leia's own help window under the
// title bar, sharing its line, eleven columns wide (fewer where the screen is narrower).
//   HELP ------------  (gap)  Part's title (bold) ---------------------------------  [CLOSE]
//   [the ten parts, 3 cols]   the text, seven columns; it scrolls (a bar down its right side)
// Up and Down (or a click) pick a part, which shows from its top; the wheel scrolls three lines a notch, Page
// Up, Page Down, Home and End scroll too; Esc, CLOSE or a click outside closes it. As many rows as fit the
// screen (24 at most, 10 at least), moved onto the screen like PRESET's panel. The text: include/HelpText.h.
// The text is drawn as written, in sentence case (M74). Readability (M74): about 66 letters to a line at every
// size, lines of a paragraph kFontH + kGap apart (about 1.4 times the letter height), a full row (kPitch)
// from one paragraph or step to the next, two rows above a heading; headings are bold, in the text colour.
inline constexpr int kHelpRows = 24, kHelpMinRows = 10;
enum HelpZone : int { HZ_PARTS, HZ_CLOSE };
struct HelpLine {
    int indent = 0;     // in letters (a step's or a bullet's wrapped lines hang under its text)
    std::string s;
    bool head = false;  // a sub-heading: bold
    int y = 0;          // its top, in pixels below the part's first line
    bool cut = false;   // a word longer than the line had to be cut (the tests check this never happens)
};
// The distance from one line of a paragraph to the next, and from a paragraph to the next.
inline int helpLineH() { return kFontH + kGap; }
// Where a word longer than a line may break: after the last '/', '-' or '.' that fits (a web address),
// else at the room itself (cut).
inline size_t helpLongBreak(const std::string& text, size_t room, bool& cut) {
    for (size_t k = room; k > 1; --k) {
        const char ch = text[k - 1];
        if (ch == '/' || ch == '-' || ch == '.') return k;
    }
    cut = true;
    return room;
}
// The lines of help part `section`, wrapped at spaces to w pixels. Each line of HelpText is a paragraph:
// "# " a heading, "- " a bullet, "1. " a numbered step (wrapped lines hang under the text); empty lines are
// ignored, the gaps come from the kinds of line.
inline std::vector<HelpLine> helpLines(int section, int w, const leiahelp::HelpSection* sections = leiahelp::kHelpSections) {
    std::vector<HelpLine> out;
    const int per = std::max(8, (w + kFontSpace()) / kFontAdvance);  // letters to a line (the font is fixed-width)
    const std::string all = sections[std::clamp(section, 0, leiahelp::H_COUNT - 1)].text;
    size_t at = 0;
    while (at <= all.size()) {
        size_t nl = all.find('\n', at);
        if (nl == std::string::npos) nl = all.size();
        const std::string line = all.substr(at, nl - at);
        at = nl + 1;
        if (line.empty()) continue;
        if (line.rfind("# ", 0) == 0) {
            out.push_back(HelpLine{0, line.substr(2), true, out.empty() ? 0 : out.back().y + 2 * kPitch});
            continue;
        }
        int y = out.empty() ? 0 : out.back().y + kPitch;
        // The marker ("- ", "3. ") and how far the wrapped lines hang.
        size_t mark = 0;
        if (line.rfind("- ", 0) == 0) mark = 2;
        else {
            size_t d = 0;
            while (d < line.size() && line[d] >= '0' && line[d] <= '9') ++d;
            if (d > 0 && d + 1 < line.size() && line[d] == '.' && line[d + 1] == ' ') mark = d + 2;
        }
        const int hang = static_cast<int>(mark);
        std::string text = line.substr(mark);
        bool firstRow = true;
        while (!text.empty()) {
            const size_t room = static_cast<size_t>(per - hang);
            size_t cut = text.size();
            bool hard = false;
            if (cut > room) {
                cut = text.rfind(' ', room);
                if (cut == std::string::npos || cut == 0) cut = helpLongBreak(text, room, hard);
            }
            const std::string piece = text.substr(0, cut);
            out.push_back(HelpLine{firstRow ? 0 : hang, firstRow ? line.substr(0, mark) + piece : piece, false, y, hard});
            firstRow = false;
            text.erase(0, cut);
            while (!text.empty() && text[0] == ' ') text.erase(0, 1);
            y += helpLineH();
        }
    }
    return out;
}

// ---- HELP's links and copying (M81) ------------------------------------------------------------------
// A web address in the text is written in full, "https://" to the next space or line end, less a full stop,
// comma, colon, semicolon or bracket that ends the sentence. Only addresses written in HelpText.h open
// (helpAllowed): nothing is ever built from what the user typed or picked.
struct HelpSpan {
    int from = 0, to = 0;  // letters [from, to) of the string
    std::string url;
};
inline std::vector<HelpSpan> helpLinkSpans(const std::string& s) {
    std::vector<HelpSpan> out;
    static const std::string kScheme = "https://";
    size_t at = 0;
    while ((at = s.find(kScheme, at)) != std::string::npos) {
        size_t e = at;
        while (e < s.size() && s[e] != ' ' && s[e] != '\n') ++e;
        while (e > at + kScheme.size() && std::string(".,:;)").find(s[e - 1]) != std::string::npos) --e;
        if (e > at + kScheme.size()) out.push_back(HelpSpan{static_cast<int>(at), static_cast<int>(e), s.substr(at, e - at)});
        at = std::max(e, at + kScheme.size());
    }
    return out;
}
// Every address written in HelpText.h, each once, in the order written.
inline const std::vector<std::string>& helpAddresses() {
    static const std::vector<std::string> all = [] {
        std::vector<std::string> v;
        for (int i = 0; i < leiahelp::H_COUNT; ++i)
            for (const HelpSpan& h : helpLinkSpans(leiahelp::kHelpSections[i].text))
                if (std::find(v.begin(), v.end(), h.url) == v.end()) v.push_back(h.url);
        return v;
    }();
    return all;
}
inline bool helpAllowed(const std::string& url) {
    if (url.rfind("https://", 0) != 0) return false;
    const std::vector<std::string>& a = helpAddresses();
    return std::find(a.begin(), a.end(), url) != a.end();
}
// What copying and opening a link do: the app puts the text on the Windows clipboard and opens the address
// in the default browser; the tests and the self-test put fakes here, so they never touch either.
struct HelpIo {
    std::function<void(const std::string&)> copy, open;
};
inline HelpIo& helpIo() {
    static HelpIo io;
    return io;
}
// Opens a link only when it is one of HelpText.h's own addresses. True when it was passed on to open.
inline bool openHelpLink(const std::string& url) {
    if (!helpAllowed(url) || !helpIo().open) return false;
    helpIo().open(url);
    return true;
}
// The links of a part's lines, in reading order, one entry per line a link is on: an address longer than a
// line wraps after a '/', '-' or '.' (helpLongBreak) and is one link in pieces, each piece with the link's
// index and its whole address. index counts the links (helpLinkCount), not the pieces.
inline bool helpAddressStart(const std::string& s) {
    for (const std::string& a : helpAddresses())
        if (a.size() > s.size() && a.compare(0, s.size(), s) == 0) return true;
    return false;
}
inline std::vector<PopLink> helpLinksOf(const std::vector<HelpLine>& lines) {
    std::vector<PopLink> out;
    int index = 0;
    auto piece = [&](const std::string& url, size_t line, int from, int to) {
        PopLink l;
        l.url = url, l.index = index, l.line = static_cast<int>(line), l.from = from, l.to = to;
        out.push_back(l);
    };
    for (size_t i = 0; i < lines.size(); ++i)
        for (const HelpSpan& h : helpLinkSpans(lines[i].s)) {
            if (helpAllowed(h.url)) {
                piece(h.url, i, h.from, h.to);
                ++index;
                continue;
            }
            // Runs to the line's end and starts an address: the rest is at the start of the lines below.
            const std::string& s = lines[i].s;
            if (s.find(' ', static_cast<size_t>(h.from)) != std::string::npos) continue;
            std::string join = s.substr(static_cast<size_t>(h.from));
            if (!helpAddressStart(join)) continue;
            std::vector<std::pair<size_t, int>> rest;  // (line, letters) of the pieces below
            std::string url;
            for (size_t j = i + 1; j < lines.size() && url.empty(); ++j) {
                const std::string& t = lines[j].s;
                const size_t sp = std::min(t.find(' '), t.size());
                std::string cand = join + t.substr(0, sp);
                size_t n = sp;
                while (n > 0 && std::string(".,:;)").find(cand.back()) != std::string::npos) cand.pop_back(), --n;
                if (helpAllowed(cand)) url = cand, rest.emplace_back(j, static_cast<int>(n));
                else if (sp == t.size() && helpAddressStart(join + t)) join += t, rest.emplace_back(j, static_cast<int>(sp));
                else break;
            }
            if (url.empty()) continue;
            piece(url, i, h.from, static_cast<int>(s.size()));
            for (const auto& [j, n] : rest) piece(url, j, 0, n);
            ++index;
        }
    return out;
}
inline int helpLinkCount(const std::vector<PopLink>& links) { return links.empty() ? 0 : links.back().index + 1; }
// Q176: the parts' screen is the fewest columns that hold the longest part name as a list row draws it (the
// text inset, the name, the box inset, one gap each side inside the screen): three at every size. One empty
// The text follows one gutter after it (Q182, as PRESET's presets after its groups), on eight columns:
// 3 | 8 at 1X, 1.2X and 1.5X, fewer text columns only where the screen is narrower.
inline int helpPartCols() {
    int need = 0;
    for (int i = 0; i < leiahelp::H_COUNT; ++i) need = std::max(need, textW(leiahelp::kHelpSections[i].title));
    need += 2 * kGap + kPanelTextDx + gM.boxTextDx;
    int n = 1;
    while (colsW(n) < need) ++n;
    return n;
}
inline int helpTextCol() { return helpPartCols(); }  // the text's first column, one gutter after the parts
inline constexpr int kHelpTextCols = 8;
inline int helpCols(Rect area) {
    return std::min(std::clamp((area.w - 2 * kMargin + kGap) / kColPitch, 8, 12), helpTextCol() + kHelpTextCols);
}
// The frame's height with `rows` text rows: the line it shares, a gap, the title row, the rows, the margin.
inline int helpHeight(int rows) { return 1 + (1 + rows) * kPitch + kGap + kMargin; }
inline int helpRows(Rect area) {
    const int avail = area.y + area.h - std::max(kHeadH, area.y);
    int rows = kHelpRows;
    while (rows > kHelpMinRows && helpHeight(rows) > avail) --rows;
    return rows;
}
// The text's box: from the text's first column to the panel's last, as tall as the parts' screen (the
// scroll bar runs down its right side, as on a list's screen).
inline Rect helpTextBox(int tx, int y0, int cols, int rows) {
    return Rect{tx, y0 - kGap, colsW(cols - helpTextCol()), rows * kPitch + kGap};
}
// M85: the part's title and its text start one panel text inset (kPanelTextDx, as a panel's labels from
// their column edge) inside the box's left edge, which is one gutter after the parts' screen (Q182), and
// stop at least that inset short of the scroll bar, whose room is always kept, so the text wraps the same
// whether it scrolls or not; never more than 75 letters to a line (M74).
inline int helpTextDx() { return kPanelTextDx; }
inline constexpr int kHelpMaxLetters = 75;
inline int helpTextW(Rect area) {
    const Rect track = scrollTrack(helpTextBox(0, 0, helpCols(area), kHelpRows));
    return std::min(track.x - 2 * helpTextDx(), kHelpMaxLetters * kFontAdvance - kFontSpace());
}
// The text's first line that may show: from `first` on, the lines that fit in the viewport's `h` pixels.
// helpMaxFirst: the smallest first line from which the part's last line still fits (0 when all fit).
inline bool helpFits(const std::vector<HelpLine>& lines, int first, int i, int h) {
    return lines[static_cast<size_t>(i)].y - lines[static_cast<size_t>(first)].y + kTextDy + kFontH <= h;
}
inline int helpMaxFirst(const std::vector<HelpLine>& lines, int h) {
    const int n = static_cast<int>(lines.size());
    int f = 0;
    while (f < n - 1 && !helpFits(lines, f, n - 1, h)) ++f;
    return f;
}
inline Popup helpPopup(int section, int first, Rect area, const leiahelp::HelpSection* sections = leiahelp::kHelpSections) {
    Popup p;
    section = std::clamp(section, 0, leiahelp::H_COUNT - 1);
    const int top = kHeadH, cols = helpCols(area), rows = helpRows(area), parts = helpPartCols();
    PopRows r{p, colX(0), top + 1 + kGap, colsW(cols)};
    const int bx = r.x + helpTextCol() * kColPitch, tx = bx + helpTextDx(), tw = helpTextW(area);
    p.texts.push_back(PopText{r.x, r.y, colsW(parts), "HELP", true});
    PopText title{tx, r.y, colsW(cols - helpTextCol() - 1) - helpTextDx(), sections[section].title, true};
    title.bold = true;
    p.texts.push_back(title);
    r.cell(cols - 1, 1, Kind::Button, "CLOSE", kPopClose, false);
    p.info.back().list = HZ_CLOSE;
    p.info.back().kid = 0;
    r.next();
    const int y0 = r.y;
    // The parts are a list you pick from (Q175): plain rows on a screen, as the drop-down lists.
    p.screens.push_back(Rect{r.x, y0 - kGap, colsW(parts), rows * kPitch + kGap});
    for (int i = 0; i < leiahelp::H_COUNT; ++i) {
        Control c;
        c.id = static_cast<int>(p.cells.size());
        c.kind = Kind::Radio;
        c.r = Rect{r.x + kGap, y0 + i * kPitch, colsW(parts) - 2 * kGap, kCtlH};
        c.label = sections[i].title;
        c.on = i == section;
        PopInfo in;
        in.list = HZ_PARTS;
        in.kid = i;
        in.cmd = i;
        in.row = true;
        in.plain = true;
        in.open = i == section;
        p.cells.push_back(c);
        p.info.push_back(in);
    }
    const std::vector<HelpLine> lines = helpLines(section, tw, sections);
    // The viewport: the rows' height less the last gap, as the scroll bar's track. The scrolling unit is a
    // line: listTotal lines, listFirst the first shown, listShown = listTotal less the most lines that can be
    // scrolled past, so the scroll bar's thumb and the keys work as in a list.
    const int n = static_cast<int>(lines.size()), h = rows * kPitch - kGap, maxFirst = n ? helpMaxFirst(lines, h) : 0;
    first = std::clamp(first, 0, maxFirst);
    p.listTotal = n, p.listShown = n - maxFirst, p.listFirst = first;
    const std::vector<PopLink> links = helpLinksOf(lines);
    for (int i = first; i < n && helpFits(lines, first, i, h); ++i) {
        const HelpLine& l = lines[static_cast<size_t>(i)];
        const int dx = l.indent * kFontAdvance;
        PopText t{tx + dx, y0 + l.y - lines[static_cast<size_t>(first)].y, tw - l.indent * kFontAdvance, l.s};
        t.body = true;
        t.bold = l.head;
        t.line = i;
        p.texts.push_back(t);
        // M81: the links on this line, each boxed by the line's band over its letters, half a gap wider
        // each side (the keys' ring is drawn on the box).
        for (PopLink k : links) {
            if (k.line != i) continue;
            const int adv = helpAdvance(l.head);
            k.r = helpBand(t.x + k.from * adv - kGap / 2, t.y, glyphsW(static_cast<size_t>(k.to - k.from)) + 2 * (kGap / 2));
            p.links.push_back(k);
        }
    }
    // The one scroll bar down the text box's right side (sunk in the face: the text is not on a screen),
    // always there, as on PRESET's screen.
    const Rect box = helpTextBox(bx, y0, cols, rows);
    p.track = scrollTrack(box);
    p.trackOnScreen = false;
    p.textArea = Rect{box.x, box.y, p.track.x - box.x, box.h};
    r.y = box.y + box.h + kGap;
    r.close(top);
    const Rect f = p.panels[0];
    int dx = 0, dy = 0;
    if (f.x + f.w > area.x + area.w) dx = area.x + area.w - f.x - f.w;
    if (f.x + dx < area.x) dx = area.x - f.x;
    if (f.y + f.h > area.y + area.h) dy = area.y + area.h - f.y - f.h;
    if (f.y + dy < area.y) dy = area.y - f.y;
    movePopup(p, dx, dy);
    return p;
}

// The open menu and what the mouse and keys do to it: a plain panel (MENU, tray, sketch cell, export), a
// drop-down list, or PRESET's panel.
struct PopupMenu {
    Popup p;
    Rect anchor, area;
    // A drop-down list (listPopup): its choices, lamps, the picked one, the first row shown and the lit
    // choice (an index into items, kept while the list scrolls; -1 none).
    bool listing = false;
    std::vector<std::string> items;
    std::vector<bool> ticks;
    int current = -1, first = 0, lit = -1;
    // PRESET's panel: the presets, what shows, the action cells' state. pickedByKey: the last preset picked
    // came from Enter (load and close) rather than a click (load, stay open). rev counts rebuilds, so the
    // app can tell that something changed.
    bool panel = false;
    PresetMenu menu;
    PresetView pv;
    PresetActs acts;
    bool pickedByKey = false;
    int rev = 0;
    // The help window (helpPopup): the part shown and its first text row.
    bool help = false;
    int helpSection = 0, helpFirst = 0;
    const leiahelp::HelpSection* helpSections = leiahelp::kHelpSections;
    // M76: the keys' cursor shows (the focus ring; a drop-down's lit band) once a key is pressed, and hides
    // again at a click. The pointer only lights the cell it is on (p.hot), while it is on it: it never moves
    // the cursor, the lit choice or the chosen item; a click (or Enter) does.
    bool byKeys = false;
    bool pointerIn = false;  // the pointer is over the pop-up's window, at (px, py)
    int px = 0, py = 0;
    void useKeys(bool k) {
        if (byKeys == k) return;
        byKeys = k;
        p.keys = k;
        if (listing) markLit(p, k ? lit : -1);
        ++rev;
    }
    // After a rebuild: the cell under the pointer, if it is still over the pop-up.
    void rehot() { p.hot = pointerIn ? hit(px, py) : -1; }
    // The pointer left the pop-up's window (or another pop-up opened over it): nothing stays lit by it.
    void leave() {
        pointerIn = false;
        if (p.hot >= 0) p.hot = -1, ++rev;
    }

    static PopupMenu helpWindow(int section, Rect area, const leiahelp::HelpSection* sections = leiahelp::kHelpSections) {
        PopupMenu m;
        m.help = true;
        m.helpSections = sections;
        m.area = area;
        m.helpSection = std::clamp(section, 0, leiahelp::H_COUNT - 1);
        m.rebuildHelp();
        m.p.cursor = m.find(HZ_PARTS, m.helpSection);
        return m;
    }
    void rebuildHelp() {
        const bool had = p.cursor >= 0 && p.cursor < static_cast<int>(p.info.size());
        const int list = had ? p.info[static_cast<size_t>(p.cursor)].list : -1, kid = had ? p.info[static_cast<size_t>(p.cursor)].kid : -1;
        p = helpPopup(helpSection, helpFirst, area, helpSections);
        p.keys = byKeys;
        rehot();
        helpFirst = p.listFirst;
        p.cursor = had ? find(list, kid) : -1;
        hlines = helpLines(helpSection, helpTextW(area), helpSections);
        hlinks = helpLinksOf(hlines);
        // The selection on the lines shown, and the link the keys are on (it holds the cursor alone).
        const HelpPos s = selStart(), e = selEnd();
        for (PopText& t : p.texts) {
            if (!t.body || !hasSel() || t.line < s.line || t.line > e.line) continue;
            t.selFrom = t.line == s.line ? s.col : 0;
            t.selTo = t.line == e.line ? e.col : lineLen(t.line);
        }
        p.linkFocus = helpLink;
        if (helpLink >= 0) p.cursor = -1;
        ++rev;
    }
    // Show help part s from its top, the cursor on it. Another part drops the selection.
    void pickHelp(int s) {
        if (s < 0 || s >= leiahelp::H_COUNT) return;
        if (s != helpSection) helpSection = s, helpFirst = 0, selAnchor = selCaret = HelpPos{}, helpLink = -1;
        rebuildHelp();
        p.cursor = find(HZ_PARTS, s);
    }

    // ---- M81: selecting, copying and the links ----
    // A place in the part's text: a line of helpLines and a letter boundary on it (0 .. its length).
    struct HelpPos {
        int line = -1, col = 0;
        bool operator==(const HelpPos& o) const { return line == o.line && col == o.col; }
        bool operator<(const HelpPos& o) const { return line < o.line || (line == o.line && col < o.col); }
    };
    std::vector<HelpLine> hlines;  // the part's lines, as helpPopup wraps them
    std::vector<PopLink> hlinks;   // the part's links (helpLinksOf), all of them, shown or not
    HelpPos selAnchor, selCaret;   // where the selection started and where it ends now
    int helpLink = -1;             // the link the keys are on (Tab), or -1
    bool textHeld = false;         // a press in the text is held: moving selects
    bool textDragged = false;      // and the selection grew since the press
    int pressLink = -1;            // the link the press was on, or -1
    int lineLen(int line) const {
        return line >= 0 && line < static_cast<int>(hlines.size()) ? static_cast<int>(glyphs(hlines[static_cast<size_t>(line)].s).size()) : 0;
    }
    bool hasSel() const { return selAnchor.line >= 0 && selCaret.line >= 0 && !(selAnchor == selCaret); }
    HelpPos selStart() const { return selCaret < selAnchor ? selCaret : selAnchor; }
    HelpPos selEnd() const { return selCaret < selAnchor ? selAnchor : selCaret; }
    // The text line shown at canvas row y (the last whose band starts at or above it; the first shown when
    // y is above them all), or nullptr when no line shows.
    const PopText* helpLineAt(int y) const {
        const PopText* best = nullptr;
        for (const PopText& t : p.texts) {
            if (!t.body || t.line < 0) continue;
            if (!best) best = &t;
            if (helpBand(t.x, t.y, 0).y <= y) best = &t;
        }
        return best;
    }
    // The place under (x, y): the nearest letter boundary on that line.
    HelpPos helpPosAt(int x, int y) const {
        const PopText* t = helpLineAt(y);
        if (!t) return HelpPos{};
        const int adv = helpAdvance(t->bold), n = lineLen(t->line);
        const int col = x < t->x ? 0 : std::clamp((x - t->x + adv / 2) / adv, 0, n);
        return HelpPos{t->line, col};
    }
    // The link under (x, y) on the lines shown: its index, or -1.
    int helpLinkAt(int x, int y) const {
        for (const PopLink& l : p.links)
            if (l.r.contains(x, y)) return l.index;
        return -1;
    }
    std::string helpLinkUrl(int index) const {
        for (const PopLink& l : hlinks)
            if (l.index == index) return l.url;
        return std::string();
    }
    // A link wrapped over lines: line `line` ends in a piece that goes on at the start of the next line.
    bool helpLinkGoesOn(int line) const {
        for (size_t i = 0; i + 1 < hlinks.size(); ++i)
            if (hlinks[i].line == line && hlinks[i + 1].index == hlinks[i].index && hlinks[i + 1].line == line + 1) return true;
        return false;
    }
    // A press in the text (true when the text took it): one click puts the caret there (Shift: the
    // selection grows to it from where it started), a double click selects the word.
    bool helpPress(int x, int y, bool shift, int clicks) {
        if (!help || !p.textArea.contains(x, y)) return false;
        useKeys(false);
        const HelpPos q = helpPosAt(x, y);
        if (q.line < 0) return false;
        textHeld = true;
        textDragged = false;
        pressLink = helpLinkAt(x, y);
        helpLink = -1;
        if (clicks >= 2) {
            const std::string& s = hlines[static_cast<size_t>(q.line)].s;
            int a = q.col, b = q.col;
            while (a > 0 && s[static_cast<size_t>(a - 1)] != ' ') --a;
            while (b < static_cast<int>(s.size()) && s[static_cast<size_t>(b)] != ' ') ++b;
            selAnchor = HelpPos{q.line, a}, selCaret = HelpPos{q.line, b};
            textDragged = true;  // a word picked: not a click on a link
        } else if (shift && selAnchor.line >= 0) {
            selCaret = q;
            textDragged = true;
        } else selAnchor = selCaret = q;
        p.cursor = find(HZ_PARTS, helpSection);
        rebuildHelp();
        return true;
    }
    // The pointer moved with the press held: the selection follows it. Above or below the text, the text
    // scrolls a line at a time.
    bool helpDrag(int x, int y) {
        if (!textHeld) return false;
        if (y < p.textArea.y) wheel(-1);
        else if (y >= p.textArea.y + p.textArea.h) wheel(1);
        const HelpPos q = helpPosAt(x, y);
        if (q.line < 0 || q == selCaret) return true;
        selCaret = q;
        textDragged = true;
        rebuildHelp();
        return true;
    }
    // The button went up: true when it opened a link (pressed and let go on the same link, nothing selected
    // between).
    bool helpRelease(int x, int y) {
        if (!textHeld) return false;
        textHeld = false;
        const int l = helpLinkAt(x, y);
        const bool open = !textDragged && pressLink >= 0 && l == pressLink;
        pressLink = -1;
        hover(x, y);
        return open && openHelpLink(helpLinkUrl(l));
    }
    // The pointer's shape at (x, y): 0 the arrow, 1 the text beam, 2 the hand (on a link).
    int helpCursorAt(int x, int y) const {
        if (!help || bar.held()) return 0;
        if (textHeld) return 1;
        if (helpLinkAt(x, y) >= 0) return 2;
        return p.textArea.contains(x, y) ? 1 : 0;
    }
    void helpSelectAll() {
        if (hlines.empty()) return;
        selAnchor = HelpPos{0, 0};
        selCaret = HelpPos{static_cast<int>(hlines.size()) - 1, lineLen(static_cast<int>(hlines.size()) - 1)};
        rebuildHelp();
    }
    // The selected text as plain text: a line break where a line ends on screen, an empty line above a
    // heading, a wrapped line's hang as spaces, the steps' numbers and the bullets' dashes as written; a web
    // address wrapped over lines is copied whole, with no break in it.
    std::string helpCopyText() const {
        if (!hasSel()) return std::string();
        const HelpPos s = selStart(), e = selEnd();
        std::string out;
        for (int i = s.line; i <= e.line; ++i) {
            const HelpLine& l = hlines[static_cast<size_t>(i)];
            const int a = i == s.line ? s.col : 0, b = i == e.line ? e.col : lineLen(i);
            const bool joined = i > s.line && helpLinkGoesOn(i - 1);
            if (i > s.line && !joined) out += l.head ? "\r\n\r\n" : "\r\n";
            if (a == 0 && l.indent > 0 && b > 0 && !joined) out += std::string(static_cast<size_t>(l.indent), ' ');
            if (b > a) out += l.s.substr(static_cast<size_t>(a), static_cast<size_t>(b - a));
        }
        return out;
    }
    // Ctrl+C: true when something was copied.
    bool helpCopy() const {
        const std::string s = helpCopyText();
        if (s.empty() || !helpIo().copy) return false;
        helpIo().copy(s);
        return true;
    }
    // Tab and Shift+Tab: the part's row, then each link of the part in reading order, then CLOSE, round
    // again. A link the keys move to scrolls into view.
    void helpTab(bool back) {
        useKeys(true);
        const int n = helpLinkCount(hlinks), stops = n + 2;
        const bool onClose = helpLink < 0 && p.cursor >= 0 && p.cursor < static_cast<int>(p.info.size()) &&
                             p.info[static_cast<size_t>(p.cursor)].list == HZ_CLOSE;
        const int now = helpLink >= 0 ? 1 + helpLink : onClose ? n + 1 : 0;
        const int to = (now + (back ? -1 : 1) + stops) % stops;
        if (to == 0 || to == n + 1) {
            helpLink = -1;
            rebuildHelp();
            p.cursor = to == 0 ? find(HZ_PARTS, helpSection) : find(HZ_CLOSE, 0);
            return;
        }
        helpLink = to - 1;
        int top = -1, line = -1;  // the link's first and last lines
        for (const PopLink& l : hlinks)
            if (l.index == helpLink) top = top < 0 ? l.line : top, line = l.line;
        const int h = helpRows(area) * kPitch - kGap;
        if (top < helpFirst) helpFirst = top;
        else if (!helpFits(hlines, std::min(helpFirst, line), line, h)) {
            int f = helpFirst;
            while (f < line && !helpFits(hlines, f, line, h)) ++f;
            helpFirst = f;
        }
        rebuildHelp();
    }
    // The right-click menu on the text: COPY (grey with nothing selected) and SELECT ALL; on a link, OPEN
    // LINK and COPY LINK. Framed buttons (what you press, Q175), three columns wide, at (0, 0): the app moves
    // it to the pointer.
    enum HelpCtxCmd : int { HC_COPY, HC_SELECT_ALL, HC_OPEN_LINK, HC_COPY_LINK };
    static Popup helpContextPopup(bool onLink, bool hasSelection) {
        Popup q;
        PopRows r{q, kMargin, kMargin, colsW(3)};
        if (onLink) {
            r.cell(0, 3, Kind::Button, "OPEN LINK", HC_OPEN_LINK, false);
            r.next();
            r.cell(0, 3, Kind::Button, "COPY LINK", HC_COPY_LINK, false);
        } else {
            r.cell(0, 3, Kind::Button, "COPY", HC_COPY, false, hasSelection);
            r.next();
            r.cell(0, 3, Kind::Button, "SELECT ALL", HC_SELECT_ALL, false);
        }
        r.next();
        r.close(0);
        return q;
    }
    // Does what the right-click menu's cmd says; url: the link it was opened on.
    void helpDo(int cmd, const std::string& url) {
        switch (cmd) {
            case HC_COPY: (void)helpCopy(); break;
            case HC_SELECT_ALL: helpSelectAll(); break;
            case HC_OPEN_LINK: (void)openHelpLink(url); break;
            case HC_COPY_LINK:
                if (helpAllowed(url) && helpIo().copy) helpIo().copy(url);
                break;
            default: break;
        }
    }

    int helpKey(PopKey k) {
        // A page: the lines that show now, less one kept for context.
        const int shown = static_cast<int>(std::count_if(p.texts.begin(), p.texts.end(), [](const PopText& t) { return t.body; }));
        const int page = std::max(1, shown - 1);
        const bool onClose = p.cursor >= 0 && p.cursor < static_cast<int>(p.info.size()) &&
                             p.info[static_cast<size_t>(p.cursor)].list == HZ_CLOSE;
        if (helpLink >= 0) {
            // On a link: Enter opens it, Esc closes; any other key leaves it for the part's row first.
            if (k == PK_ENTER) {
                (void)openHelpLink(helpLinkUrl(helpLink));
                return kPopNone;
            }
            if (k == PK_ESC) return kPopClose;
            helpLink = -1;
            rebuildHelp();
            p.cursor = find(HZ_PARTS, helpSection);
            if (k == PK_UP || k == PK_DOWN || k == PK_LEFT || k == PK_RIGHT) return kPopNone;
        }
        switch (k) {
            case PK_ESC: return kPopClose;
            case PK_UP: pickHelp(onClose ? helpSection : std::max(0, helpSection - 1)); return kPopNone;
            case PK_DOWN: pickHelp(onClose ? helpSection : std::min(leiahelp::H_COUNT - 1, helpSection + 1)); return kPopNone;
            case PK_RIGHT: p.cursor = find(HZ_CLOSE, 0); return kPopNone;
            case PK_LEFT: p.cursor = find(HZ_PARTS, helpSection); return kPopNone;
            case PK_PGUP: wheel(-page); return kPopNone;
            case PK_PGDN: wheel(page); return kPopNone;
            case PK_HOME: helpFirst = 0; rebuildHelp(); return kPopNone;
            case PK_END: helpFirst = p.listTotal; rebuildHelp(); return kPopNone;
            case PK_ENTER:
                if (onClose) return kPopClose;
                if (p.cursor >= 0 && p.cursor < static_cast<int>(p.info.size())) pickHelp(p.info[static_cast<size_t>(p.cursor)].kid);
                return kPopNone;
        }
        return kPopNone;
    }

    static PopupMenu dropDown(std::vector<std::string> items, int current, Rect anchor, Rect area,
                          std::vector<bool> ticks = {}) {
        PopupMenu m;
        m.listing = true;
        m.items = std::move(items);
        m.ticks = std::move(ticks);
        m.current = current;
        m.anchor = anchor;
        m.area = area;
        m.lit = m.usable(current) ? current : m.step(-1, 1);
        m.relist();
        // The lit row in the middle where the list scrolls.
        m.first = m.lit < 0 ? 0 : m.lit - m.p.listShown / 2;
        m.relist();
        return m;
    }
    bool usable(int i) const { return i >= 0 && i < static_cast<int>(items.size()) && !items[static_cast<size_t>(i)].empty() && !listHeading(items[static_cast<size_t>(i)]); }
    // The next usable choice from i in direction dir (not wrapping), or i when there is none.
    int step(int i, int dir) const {
        for (int j = i + dir; j >= 0 && j < static_cast<int>(items.size()); j += dir)
            if (usable(j)) return j;
        return usable(i) ? i : -1;
    }
    void relist() {
        p = listPopup(items, current, ticks, anchor, area, first);
        p.keys = byKeys;
        rehot();
        markLit(p, byKeys ? lit : -1);  // the keys' lit band shows only once a key moved it (M76)
        first = p.listFirst;
        p.cursor = -1;
        for (size_t i = 0; i < p.info.size(); ++i)
            if (p.info[i].cmd == lit && lit >= 0) p.cursor = static_cast<int>(i);
        ++rev;
    }
    // Light choice i and scroll so it shows.
    void light(int i) {
        if (!usable(i)) return;
        lit = i;
        if (lit < first) first = lit;
        if (lit >= first + p.listShown) first = lit - p.listShown + 1;
        relist();
    }
    static int upperOf(int c) { return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c; }
    // A letter typed: the next choice (after the lit one, round to the start) that starts with it.
    void letter(int ch) {
        useKeys(true);
        ch = upperOf(ch);
        if (panel) {
            const PresetGroup& g = chosen();
            const int n = static_cast<int>(g.rows.size());
            for (int k = 1; k <= n; ++k) {
                const int i = ((pv.sel < 0 ? -1 : pv.sel) + k + n) % n;
                if (!leafRow(i) || g.rows[static_cast<size_t>(i)].label.empty()) continue;
                if (upperOf(static_cast<unsigned char>(g.rows[static_cast<size_t>(i)].label[0])) == ch) { selRow(i); return; }
            }
            return;
        }
        if (!listing || items.empty()) return;
        const int n = static_cast<int>(items.size());
        for (int k = 1; k <= n; ++k) {
            const int i = ((lit < 0 ? -1 : lit) + k + n) % n;
            if (!usable(i)) continue;
            if (upperOf(static_cast<unsigned char>(items[static_cast<size_t>(i)][0])) == ch) { light(i); return; }
        }
    }
    // The mouse wheel: scroll by rows (the lit choice stays lit; it shows again when scrolled back). On
    // PRESET's panel the presets scroll, or the groups when the pointer (canvas x) is over them and they do
    // not all show.
    void wheel(int rows, int x = -1000000) {
        if (help) {
            helpFirst = std::max(0, helpFirst + rows);
            rebuildHelp();
            return;
        }
        if (panel) {
            if (x >= colX(6) - kMargin && x < colX(8) - kGap && static_cast<int>(menu.groups.size()) > panelRows()) pv.groupFirst += rows;
            else pv.first += rows;
            rebuild();
            return;
        }
        if (!listing) return;
        first += rows;
        relist();
    }

    static PopupMenu flat(Popup pp) {
        PopupMenu m;
        m.p = std::move(pp);
        return m;
    }

    // ---- PRESET's panel ----
    static PopupMenu presetPanel(PresetMenu pm, Rect area, PresetActs acts = PresetActs{}) {
        PopupMenu m;
        m.panel = true;
        m.menu = std::move(pm);
        m.acts = std::move(acts);
        m.area = area;
        m.pv.group = m.menu.currentGroup;
        m.pv.sel = m.menu.current >= 0 ? m.menu.currentRow : -1;
        // The current preset in the middle of the list, its group in view.
        m.pv.first = m.pv.sel < 0 ? 0 : m.pv.sel - m.panelRows() / 2;
        m.revealGroup(m.pv.group);
        m.rebuild();
        m.p.cursor = m.pv.sel >= 0 ? m.find(PZ_ROWS, m.pv.sel) : m.find(PZ_GROUPS, m.pv.group);
        return m;
    }
    int panelRows() const { return presetPanelRows(area); }
    int groupCount() const { return static_cast<int>(menu.groups.size()); }
    const PresetGroup& chosen() const {
        static const PresetGroup kNone{};
        return pv.group >= 0 && pv.group < groupCount() ? menu.groups[static_cast<size_t>(pv.group)] : kNone;
    }
    int rowCount() const { return static_cast<int>(chosen().rows.size()); }
    bool leafRow(int i) const { return i >= 0 && i < rowCount() && chosen().rows[static_cast<size_t>(i)].leaf >= 0; }
    // The next preset row from i in direction dir (not wrapping), or -1.
    int leafStep(int i, int dir) const {
        for (int j = i + dir; j >= 0 && j < rowCount(); j += dir)
            if (leafRow(j)) return j;
        return -1;
    }
    // The preset row at i, else the nearest after it, else before it.
    int leafNear(int i) const {
        i = std::clamp(i, 0, std::max(0, rowCount() - 1));
        if (leafRow(i)) return i;
        const int a = leafStep(i, 1);
        return a >= 0 ? a : leafStep(i, -1);
    }
    // The lit preset (row in the chosen group), or nullptr.
    const PresetRef* selRef() const {
        if (!leafRow(pv.sel)) return nullptr;
        return &menu.order[static_cast<size_t>(chosen().rows[static_cast<size_t>(pv.sel)].leaf)];
    }
    int find(int list, int kid) const {
        for (size_t i = 0; i < p.info.size(); ++i)
            if (p.info[i].list == list && p.info[i].kid == kid) return static_cast<int>(i);
        return -1;
    }
    void rebuild() {
        const int list = p.cursor >= 0 && p.cursor < static_cast<int>(p.info.size()) ? p.info[static_cast<size_t>(p.cursor)].list : -1;
        const int kid = list >= 0 ? p.info[static_cast<size_t>(p.cursor)].kid : -1;
        const int rows = panelRows();
        pv.groupFirst = std::clamp(pv.groupFirst, 0, std::max(0, groupCount() - rows));
        pv.first = std::clamp(pv.first, 0, std::max(0, rowCount() - rows));
        p = presetPanelPopup(menu, pv, area, acts);
        p.keys = byKeys;
        rehot();
        p.cursor = list >= 0 ? find(list, kid) : -1;
        ++rev;
    }
    // Scroll so preset row i shows (with its sub-type's rule row when that is just above it).
    void revealRow(int i) {
        const int rows = panelRows();
        if (i < 0) return;
        const int from = i > 0 && chosen().rows[static_cast<size_t>(i - 1)].heading ? i - 1 : i;
        if (from < pv.first) pv.first = from;
        if (i >= pv.first + rows) pv.first = i - rows + 1;
        // The top row is under the sticky heading when it is a preset with a heading above it (Q175 fix 8):
        // never row i, so scroll one more row.
        if (i == pv.first && i > 0 && !chosen().rows[static_cast<size_t>(i)].heading)
            for (int k = 0; k < i; ++k)
                if (chosen().rows[static_cast<size_t>(k)].heading) {
                    pv.first = i - 1;
                    break;
                }
    }
    void revealGroup(int gi) {
        const int rows = panelRows();
        if (gi < pv.groupFirst) pv.groupFirst = gi;
        if (gi >= pv.groupFirst + rows) pv.groupFirst = gi - rows + 1;
    }
    // Light preset row i (keys or a click) and put the cursor on it.
    void selRow(int i) {
        if (!leafRow(i)) return;
        pv.sel = i;
        revealRow(i);
        rebuild();
        p.cursor = find(PZ_ROWS, i);
    }
    // Choose group gi: its presets show, the current preset lit when it is in it, else none.
    void choose(int gi) {
        if (gi < 0 || gi >= groupCount()) return;
        if (gi != pv.group) {
            pv.group = gi;
            pv.sel = gi == menu.currentGroup && menu.current >= 0 ? menu.currentRow : -1;
            pv.first = pv.sel < 0 ? 0 : pv.sel - panelRows() / 2;
        }
        revealGroup(gi);
        rebuild();
    }
    void lightGroup(int gi) {
        if (gi < 0 || gi >= groupCount()) return;
        revealGroup(gi);
        rebuild();
        p.cursor = find(PZ_GROUPS, gi);
    }
    void setEditing(bool on) {
        if (pv.editing == on) return;
        pv.editing = on;
        rebuild();
        if (on) p.cursor = find(PZ_ACTS, 0);
    }
    // The action cells changed (a letter typed, DELETE armed): rebuild with the cursor kept.
    void setActs(PresetActs a) {
        acts = std::move(a);
        rebuild();
    }
    // The presets were read again (after SAVE, DELETE or a load). followCurrent: show the current preset's
    // group with it lit; else keep the chosen group and the lit row (clamped onto a preset), so after a
    // DELETE the next preset is lit.
    void renew(PresetMenu pm, PresetActs a, bool followCurrent) {
        const std::string groupName = chosen().label;
        menu = std::move(pm);
        acts = std::move(a);
        if (followCurrent && menu.current >= 0) {
            pv.group = menu.currentGroup;
            pv.sel = menu.currentRow;
        } else {
            pv.group = 0;
            for (int i = 0; i < groupCount(); ++i)
                if (menu.groups[static_cast<size_t>(i)].label == groupName) pv.group = i;
            pv.sel = pv.sel < 0 || rowCount() == 0 ? -1 : leafNear(pv.sel);
        }
        revealRow(pv.sel);
        revealGroup(pv.group);
        rebuild();
    }
    // The HINT line's text for the cell under the pointer, else the keys' cursor, on PRESET's panel (the app
    // shows it in capitals).
    std::string panelHint() const {
        const int at = p.hot >= 0 ? p.hot : p.cursor;
        if (!panel || at < 0 || at >= static_cast<int>(p.info.size())) return std::string();
        const PopInfo& in = p.info[static_cast<size_t>(at)];
        const PresetRef* sel = selRef();
        const std::string selName = !sel ? std::string()
                                    : sel->builtin ? std::string(kBuiltinPresets[sel->index].name)
                                                   : chosen().rows[static_cast<size_t>(pv.sel)].label;
        if (in.list == PZ_GROUPS) {
            const PresetGroup& g = menu.groups[static_cast<size_t>(in.kid)];
            const std::string what = in.kid == 0 ? "the presets you saved" : "built-in presets";
            return g.label + ": " + std::to_string(g.count) + " " + what + ". A click shows them on the right";
        }
        if (in.list == PZ_ROWS) {
            const PresetRef& r = menu.order[static_cast<size_t>(in.cmd)];
            const std::string name = chosen().rows[static_cast<size_t>(in.kid)].label;
            if (r.builtin) return name + ": " + kBuiltinPresets[r.index].description;
            return name + ": your saved preset. A click loads it (the panel stays open), Enter loads it and closes";
        }
        switch (in.kid) {
            case 0:
                return pv.editing ? std::string("Type a name. Enter saves it, Backspace rubs out, Esc closes the panel")
                                  : std::string("A click (or Enter) types a name for SAVE PRESET");
            case 1:
                if (!acts.nameOk) return "Type a name in NAME first";
                if (acts.replaceArmed) return "Click again (or Enter) to save over the preset " + acts.name;
                if (acts.exists) return "Saves over the preset " + acts.name + " (asks first)";
                return "Saves the settings as " + acts.name + ", with or without the KEY";
            case 6: return "Resets chord settings to defaults; keeps pins, sketch, presets and MIDI setup. Undo restores the previous setup";
            case 4: return "Copies the current chord setup as text, with or without KEY";
            case 5: return "Imports a preset from copied text into USER without loading it or replacing another preset";
            case 2:
                return acts.undoLoad ? std::string("Restores the chord setup from before loading or initializing a preset")
                                     : std::string("Nothing to undo: no preset was loaded or initialized");
            case 3:
                if (!sel) return "Light a saved preset in the list first";
                if (sel->builtin) return "Built-in presets cannot be deleted";
                if (acts.deleteArmed) return "Click again to delete the preset " + selName + " for good";
                return "Deletes the saved preset " + selName + " (asks first)";
        }
        return std::string();
    }
    // Action rows: NAME/SAVE, INIT/UNDO/DELETE, COPY/PASTE. Existing kid IDs stay stable.
    int actsKey(int kid, PopKey k) {
        int next = -1;
        switch (k) {
            case PK_LEFT:
                next = kid==1?0:kid==2?6:kid==3?2:kid==5?4:-1;
                if(next>=0) p.cursor=find(PZ_ACTS,next);
                return kPopNone;
            case PK_RIGHT:
                next = kid==0?1:kid==6?2:kid==2?3:kid==4?5:-1;
                if(next>=0) p.cursor=find(PZ_ACTS,next);
                return kPopNone;
            case PK_UP:
                next = kid==6||kid==2?0:kid==3?1:kid==4?6:kid==5?3:-1;
                if(next>=0) p.cursor=find(PZ_ACTS,next);
                return kPopNone;
            case PK_DOWN:
                next = kid==0?6:kid==1?3:kid==6||kid==2?4:kid==3?5:-1;
                if(next>=0) p.cursor=find(PZ_ACTS,next);
                else if (kid == 5 && leafRow(pv.sel)) selRow(pv.sel);
                else lightGroup(pv.group);
                return kPopNone;
            case PK_ENTER: {
                const int c = find(PZ_ACTS, kid);
                return c >= 0 && p.cells[static_cast<size_t>(c)].enabled ? p.info[static_cast<size_t>(c)].cmd : kPopNone;
            }
            default: return kPopNone;
        }
    }
    int rowsKey(int row, PopKey k) {
        const int page = std::max(1, panelRows() - 1);
        int to = -1;
        switch (k) {
            case PK_UP:
                to = leafStep(row, -1);
                if (to < 0) { p.cursor = find(PZ_ACTS, 5); return kPopNone; }
                break;
            case PK_DOWN: to = leafStep(row, 1); break;
            case PK_PGUP: to = leafNear(std::max(0, (row < 0 ? 0 : row) - page)); break;
            case PK_PGDN: {
                const int at = std::min(rowCount() - 1, (row < 0 ? 0 : row) + page);
                to = leafRow(at) ? at : leafStep(at, -1);
                break;
            }
            case PK_HOME: to = leafStep(-1, 1); break;
            case PK_END: to = leafStep(rowCount(), -1); break;
            case PK_LEFT: lightGroup(pv.group); return kPopNone;
            case PK_ENTER:
                if (!leafRow(row)) return kPopNone;
                pickedByKey = true;
                return chosen().rows[static_cast<size_t>(row)].leaf;
            default: return kPopNone;
        }
        if (to >= 0) selRow(to);
        return kPopNone;
    }
    int panelKey(PopKey k) {
        pickedByKey = false;
        if (k == PK_ESC) return kPopClose;
        if (p.cursor < 0) {
            if (leafRow(pv.sel)) selRow(pv.sel);
            else lightGroup(pv.group);
            return kPopNone;
        }
        const PopInfo in = p.info[static_cast<size_t>(p.cursor)];
        if (in.list == PZ_ACTS) return actsKey(in.kid, k);
        if (in.list == PZ_ROWS) return rowsKey(in.kid, k);
        // The groups: Up and Down light one, Right and Enter choose it and go to its presets, the paging
        // keys go to the presets.
        switch (k) {
            case PK_UP:
                if (in.kid > 0) lightGroup(in.kid - 1);
                else p.cursor = find(PZ_ACTS, 4);
                return kPopNone;
            case PK_DOWN: lightGroup(in.kid + 1); return kPopNone;
            case PK_RIGHT:
            case PK_ENTER: {
                choose(in.kid);
                const int to = leafRow(pv.sel) ? pv.sel : leafStep(-1, 1);
                if (to >= 0) selRow(to);
                else p.cursor = find(PZ_GROUPS, in.kid);
                return kPopNone;
            }
            case PK_PGUP:
            case PK_PGDN:
            case PK_HOME:
            case PK_END: return rowsKey(pv.sel, k);
            default: return kPopNone;
        }
    }

    int hit(int x, int y) const { return hitTest(p.cells, x, y); }
    // The mouse moved to (x, y), anywhere (the window has the mouse captured): the cell under it is lit for
    // as long as the pointer stays on it, and off the cells nothing is (M76). It moves nothing else: not the
    // keys' cursor, a list's lit choice, PRESET's lit preset or group, nor HELP's part. On PRESET's panel a
    // greyed cell lights too (its hint says why it is grey).
    void hover(int x, int y) {
        pointerIn = p.inside(x, y), px = x, py = y;
        const int h = pointerIn ? hit(x, y) : -1;
        if (h != p.hot) p.hot = h, ++rev;
    }
    // The scroll bar (Q190, ChordsGui.h scrollPress): exactly the drawn track, on a list, PRESET's presets or
    // HELP's text. bar: the press held on it. While it is held the pointer lights nothing (hover waits for the
    // release), and nothing but the first row shown changes: not the keys' cursor or ring, a list's lit
    // choice, PRESET's lit preset or group, nor HELP's part.
    ScrollHold bar;
    int barList = -1, barKid = -1;  // the keys' cursor when the bar was pressed: back on it whenever the bar shows it
    bool scrolls() const { return (listing || panel || help) && p.track.w > 0 && p.track.h > 0; }
    bool onTrack(int x, int y) const {
        return scrolls() && scrollPartAt(p.track, scrollThumb(p.track, p.listTotal, p.listShown, p.listFirst), x, y) != kBarOff;
    }
    void setFirst(int f) {
        if (f == p.listFirst) return;
        if (help) helpFirst = std::max(0, f), rebuildHelp();
        else if (panel) pv.first = f, rebuild();
        else if (listing) first = f, relist();
        // A drag that scrolls the cursor's row out of view and back again leaves the cursor where it was.
        if (bar.held() && barList >= 0 && (help || panel)) p.cursor = find(barList, barKid);
    }
    // A press at (x, y): true when the bar took it.
    bool barPress(int x, int y) {
        bar = ScrollHold{};
        if (!scrolls()) return false;
        ScrollHold h;
        const int f = scrollPress(h, p.track, p.listTotal, p.listShown, p.listFirst, x, y);
        if (!h.held()) return false;
        if (p.hot >= 0) p.hot = -1, ++rev;
        // A cursor out of view since an earlier press keeps the one remembered then.
        if (p.cursor >= 0 && p.cursor < static_cast<int>(p.info.size()))
            barList = p.info[static_cast<size_t>(p.cursor)].list, barKid = p.info[static_cast<size_t>(p.cursor)].kid;
        bar = h;
        setFirst(f);
        return true;
    }
    void barMove(int x, int y) {
        if (bar.held()) setFirst(scrollMove(bar, p.track, p.listTotal, p.listShown, p.listFirst, x, y));
    }
    void barRepeat() {
        if (bar.paging()) setFirst(scrollStep(bar, p.track, p.listTotal, p.listShown, p.listFirst));
    }
    // The button went up (or the press was lost): the pointer lights what it is on again.
    void barRelease(int x, int y) {
        bar = ScrollHold{};
        hover(x, y);
    }
    int click(int x, int y) {
        pickedByKey = false;
        const int h = hit(x, y);
        if (h < 0 && onTrack(x, y)) return kPopNone;  // the bar's press did its work (barPress)
        useKeys(false);
        if (panel && pv.editing && !(h >= 0 && p.info[static_cast<size_t>(h)].list == PZ_ACTS && p.info[static_cast<size_t>(h)].kid == 0))
            setEditing(false);  // a click anywhere but NAME stops the typing; the text stays
        if (h < 0) return p.inside(x, y) ? kPopNone : kPopClose;
        if (help) {
            if (p.info[static_cast<size_t>(h)].list == HZ_CLOSE) return kPopClose;
            pickHelp(p.info[static_cast<size_t>(h)].kid);
            return kPopNone;
        }
        if (panel) p.cursor = h;
        if (!p.cells[static_cast<size_t>(h)].enabled) return kPopNone;
        if (!panel) {
            // The click picks the cell: the cursor (and a list's lit choice) go to it.
            p.cursor = h;
            if (listing) lit = p.info[static_cast<size_t>(h)].cmd;
            return p.info[static_cast<size_t>(h)].cmd;
        }
        const PopInfo in = p.info[static_cast<size_t>(h)];
        if (in.list == PZ_GROUPS) {
            choose(in.kid);
            p.cursor = find(PZ_GROUPS, in.kid);
            return kPopNone;
        }
        if (in.list == PZ_ROWS) {
            selRow(in.kid);
            return in.cmd;
        }
        return in.cmd;
    }
    int key(PopKey k) {
        useKeys(true);
        if (help) return helpKey(k);
        if (panel) return panelKey(k);
        if (listing) {
            const int n = static_cast<int>(items.size()), page = std::max(1, p.listShown - 1);
            switch (k) {
                case PK_UP: light(lit < 0 ? step(n, -1) : step(lit, -1)); return kPopNone;
                case PK_DOWN: light(step(lit, 1)); return kPopNone;
                case PK_PGUP: {
                    // A page up, onto the nearest choice at or after that row (a separator is skipped).
                    const int to = std::max(0, (lit < 0 ? 0 : lit) - page);
                    light(usable(to) ? to : step(to, 1));
                    return kPopNone;
                }
                case PK_PGDN: {
                    const int to = std::min(n - 1, (lit < 0 ? 0 : lit) + page);
                    light(usable(to) ? to : step(to, -1));
                    return kPopNone;
                }
                case PK_HOME: light(step(-1, 1)); return kPopNone;
                case PK_END: light(step(n, -1)); return kPopNone;
                case PK_ENTER: return usable(lit) ? lit : kPopNone;
                case PK_ESC: return kPopClose;
                case PK_LEFT:
                case PK_RIGHT: return kPopNone;
            }
            return kPopNone;
        }
        switch (k) {
            case PK_UP: p.cursor = arrowNext(p.cells, p.cursor, 0, -1); return kPopNone;
            case PK_DOWN: p.cursor = arrowNext(p.cells, p.cursor, 0, 1); return kPopNone;
            case PK_LEFT: p.cursor = arrowNext(p.cells, p.cursor, -1, 0); return kPopNone;
            case PK_RIGHT: p.cursor = arrowNext(p.cells, p.cursor, 1, 0); return kPopNone;
            case PK_ENTER:
                return p.cursor >= 0 && p.cells[static_cast<size_t>(p.cursor)].enabled ? p.info[static_cast<size_t>(p.cursor)].cmd : kPopNone;
            case PK_ESC: return kPopClose;
            default: return kPopNone;
        }
    }
};

// ---- mockups ---------------------------------------------------------------------------------------
// chords-menu, chords-preset-menu, chords-preset-loaded (the window with that menu open, as on a 1080p
// screen), chords-dropdown (SCALE's list), chords-help, chords-help-select (HELP with text selected, the keys
// on a link and the right-click menu open) and chords-tray-menu and chords-saved-cell-menu (the menu alone),
// dark and light, at one native size (sizeTag as writeMockups).
inline bool writeMenuMockups(const std::string& dir, std::string& error, int size = 0) {
    const UseSize use(size);
    for (int t = 0; t < 2; ++t) {
        const std::string theme = t ? "-light.png" : "-dark.png";
        View v;
        buildDemo(0, t == 1, v);
        const int h = layout(v).h;
        {
            View w = v;
            w.pressed = C_MENU;
            w.knobShort = "CC 64";
            w.zoom = size;  // the size being drawn is the one lit
            Canvas c(kW, h);
            render(w, c);
            const bool fits[kZoomCount] = {true, true, true, false, false, false};
            Popup p = titleMenuPopup(w, fits);
            p.cursor = MC_PLAY_PAD, p.keys = true;  // as after an arrow key: the cursor shows
            drawPopup(c, p);
            const std::string path = dir + "/chords-menu" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(w.light), kPaletteCount))) { error = "could not write " + path; return false; }
        }
        {
            View w = v;
            w.pressed = C_PRESET;
            // The panel as on a 1080p screen: it may hang below the window, so the picture is as tall as both.
            PopupMenu m = PopupMenu::presetPanel(presetMenu({"My song", "Verse ideas"}, w.preset), Rect{0, 0, kW, 1040}, presetActs(w));
            // JAZZ chosen (the biggest group, with its sub-type rule rows), its third row lit.
            for (int i = 0; i < m.groupCount(); ++i)
                if (m.menu.groups[static_cast<size_t>(i)].label == "Jazz") m.choose(i);
            m.selRow(m.leafStep(m.leafStep(-1, 1), 1));
            const Rect b = m.p.bounds();
            Canvas c(kW, std::max(h, b.y + b.h));
            render(w, c);
            drawPopup(c, m.p);
            const std::string path = dir + "/chords-preset-menu" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(w.light), kPaletteCount))) { error = "could not write " + path; return false; }
        }
        {
            // PRESET with a preset loaded (Q175): its group and row marked ">", the panel scrolled to it.
            View w = v;
            w.pressed = C_PRESET;
            w.preset = kBuiltinPresets[0].name;
            PopupMenu m = PopupMenu::presetPanel(presetMenu({"My song", "Verse ideas"}, w.preset),
                                                 Rect{0, 0, kW, 1040}, presetActs(w));
            const Rect b = m.p.bounds();
            Canvas c(kW, std::max(h, b.y + b.h));
            render(w, c);
            drawPopup(c, m.p);
            const std::string path = dir + "/chords-preset-loaded" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(w.light), kPaletteCount))) { error = "could not write " + path; return false; }
        }
        {
            // A drop-down list (Q175): SCALE's, opened on a screen no taller than the window, so it scrolls.
            View w = v;
            w.pressed = C_SCALE;
            const auto items=scaleMenuItems();
            int cur = 0;
            for (size_t i = 0; i < items.size(); ++i)
                if (scaleMenuModeAt(static_cast<int>(i)) >= 0 && items[i] == upper(v.scale)) cur = static_cast<int>(i);
            const Layout g = layout(w);
            const PopupMenu m = PopupMenu::dropDown(items, cur, g.r[C_SCALE], Rect{0, 0, kW, h});
            Canvas c(kW, h);
            render(w, c);
            drawPopup(c, m.p);
            const std::string path = dir + "/chords-dropdown" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(w.light), kPaletteCount))) { error = "could not write " + path; return false; }
        }
        {
            // HELP as on a 1024 x 768 screen, at the cable steps (numbered steps, a heading, the web address).
            const PopupMenu m = PopupMenu::helpWindow(leiahelp::H_CONNECT, Rect{0, 0, 1024, 728});
            const Rect b = m.p.bounds();
            Canvas c(b.w, b.h, R_BG);
            drawPopup(c, m.p, -b.x, -b.y);
            const std::string path = dir + "/chords-help" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(v.light), kPaletteCount))) { error = "could not write " + path; return false; }
        }
        {
            // M81: the same part with step 1 and the next step selected and the keys on the first link, and
            // the right-click menu beside it, as on a link.
            PopupMenu m = PopupMenu::helpWindow(leiahelp::H_CONNECT, Rect{0, 0, 1024, 728});
            int step = -1;
            for (size_t i = 0; i < m.hlines.size(); ++i)
                if (step < 0 && m.hlines[i].s.rfind("1. Download", 0) == 0) step = static_cast<int>(i);
            if (step >= 0) {
                m.selAnchor = PopupMenu::HelpPos{step, 3};
                m.selCaret = PopupMenu::HelpPos{step + 2, 10};
            }
            m.helpTab(false);
            Popup ctx = PopupMenu::helpContextPopup(true, true);
            ctx.cursor = 0, ctx.keys = true;
            const Rect b = m.p.bounds();
            const Rect cb = ctx.bounds();
            const int cx = b.x + b.w / 2, cy = b.y + b.h / 2;
            movePopup(ctx, cx - cb.x, cy - cb.y);
            Canvas c(b.w, b.h, R_BG);
            drawPopup(c, m.p, -b.x, -b.y);
            drawPopup(c, ctx, -b.x, -b.y);
            const std::string path = dir + "/chords-help-select" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(v.light), kPaletteCount))) { error = "could not write " + path; return false; }
        }
        {
            TrayState s;
            s.tonic = static_cast<unsigned>(v.tonicPc);
            for (int i = 0; i < kScaleCount; ++i)
                if (v.scale == kScaleLongNames[i]) s.scale = i;
            s.mode = v.mode;
            Popup p = trayPopup(s);
            p.cursor = T_SHOW, p.keys = true;
            const Rect b = p.bounds();
            Canvas c(b.w, b.h, R_BG);
            drawPopup(c, p);
            const std::string path = dir + "/chords-tray-menu" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(v.light), kPaletteCount))) { error = "could not write " + path; return false; }
        }
        {
            SavedCellState s;
            s.index = 2;
            s.count = 12;
            s.label = "Am7";
            s.played = true;
            Popup p = savedCellPopup(s);
            p.cursor = 1, p.keys = true;  // REPLACE WITH LAST PLAYED
            const Rect b = p.bounds();
            Canvas c(b.w, b.h, R_BG);
            drawPopup(c, p);
            const std::string path = dir + "/chords-saved-cell-menu" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(v.light), kPaletteCount))) { error = "could not write " + path; return false; }
        }
    }
    return true;
}

}  // namespace chordsgui
