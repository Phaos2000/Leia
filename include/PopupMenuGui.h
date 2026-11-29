// Leia's own pop-up menus: MENU in the title bar, the PRESET picker's lists, and the tray icon's
// right-click menu. Drawn like the window (ChordsGui.h): the same sixteen colours, font, bevels, lamps
// and tick boxes, on the same grid. Pure code (no Windows), so the tests check the layout, the hits and
// the keys; tools/leia_app_win.cpp shows a Popup in a borderless window and feeds it the mouse and keys.
// Design notes: design/chords-gui/DESIGN.md "Pop-up menus".
//
// One rule for every panel: a raised bevel (the window's own frame line, a light top-left edge, a dark
// bottom-right edge), the face colour inside. Rows are on the window's row pitch and columns on its
// column pitch, counted from the panel's content corner. The free sides of a panel have the window's
// margin inside (the frame line counts in it). The side that meets what opened it (the title bar for
// MENU, the PRESET button) shares that line, and the first row then sits one gap inside it, so the rows
// land on the window's own rows. A group label is dim text with a thin dark rule to the right edge; a
// caption is dim text alone. Everything reads in capitals (note names keep their flat: "Eb").
#pragma once

#include "ChordsGui.h"
#include "PresetMenu.h"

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
};
struct PopInfo {
    int cmd = -1;          // what picking the cell does (a menu's command, or a preset's place in PresetMenu::order)
    int list = 0;          // PRESET: which list (0 the first, then each one it opened)
    int kid = -1;          // PRESET: the node's place in its list
    bool group = false;    // PRESET: opens a list
    bool open = false;     // PRESET: the group whose list is open (drawn pressed in)
    bool row = false;      // PRESET: a list row (lamp, name, arrow) rather than a window control
};
struct Popup {
    std::vector<Rect> panels;     // one, or one per open PRESET list
    std::vector<Control> cells;   // id == index, so arrowNext works on them
    std::vector<PopInfo> info;    // one per cell
    std::vector<PopText> texts;
    int cursor = -1;              // the lit cell (mouse or keys), or -1
    // A drop-down list: how many rows it has, how many show and the first shown; the scroll bar's track
    // (only when not all rows show).
    int listTotal = 0, listShown = 0, listFirst = 0;
    Rect track;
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

inline void movePopup(Popup& p, int dx, int dy) {
    for (Rect& r : p.panels) r.x += dx, r.y += dy;
    p.track.x += dx, p.track.y += dy;
    for (Control& k : p.cells) k.r.x += dx, k.r.y += dy;
    for (PopText& t : p.texts) t.x += dx, t.y += dy;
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
    void picker(int col, int cols, const std::string& label, const std::string& value, int cmd) {
        cell(col, cols, Kind::Picker, label, cmd, false);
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
//   TOOLS             PLAY PAD (ticked while the pad is open) | PLAY ANYWHERE (ticked while on), then
//                     ON/OFF KEY: SCROLL LOCK / F8 / F9 / NONE | WHILE ON: STRIP / HIDE (drop-downs)
//   SKETCH            WRAP AT THE ENDS (ticked while on) | CLEAR SKETCH, then EXPORT SKETCH .MID | EXPORT SKETCH
//                     SHEET (greyed while the sketch is empty), then OPEN EXPORTS FOLDER
//   MIDI              KEYBOARD CHANNEL: 1-16 / ANY | SEND CHANNEL: 1-16 / SAME (drop-downs)
//   PEDALS AND KNOBS  CONTROL: the job LEARN and CLEAR act on (a drop-down) | SET TO: what it is set to (a
//                     boxed readout), then LEARN (CANCEL while it waits) | CLEAR
//   APP               REMEMBER SETTINGS | X HIDES TO TRAY, then START WITH WINDOWS | QUIT
// A drop-down opens the same Leia list as the main window's (listPopup) over the menu; MENU stays open.
enum TitleMenuCmd : int {
    MC_DARK, MC_LIGHT, MC_ZOOM0, MC_PLAY_PAD = MC_ZOOM0 + kZoomCount, MC_ANYWHERE, MC_ANYWHERE_KEY,
    MC_ANYWHERE_FORM, MC_MEM_WRAP, MC_MEM_CLEAR, MC_EXPORT_MID,
    MC_EXPORT_SHEET, MC_OPEN_EXPORTS, MC_KEYS_CH, MC_SEND_CH, MC_LEARN_FOR, MC_LEARN, MC_LEARN_CLEAR, MC_REMEMBER,
    MC_TRAY_ON_CLOSE, MC_STARTUP, MC_QUIT, MC_COUNT
};
inline bool titleMenuDropDown(int cmd) {
    return cmd == MC_KEYS_CH || cmd == MC_SEND_CH || cmd == MC_LEARN_FOR || cmd == MC_ANYWHERE_KEY || cmd == MC_ANYWHERE_FORM;
}
// PLAY ANYWHERE's two drop-downs: the key that turns it on and off (index into kAnywhereToggles), and what
// the pad does while it is on (index = AnywhereForm).
inline std::vector<std::string> anywhereKeyChoices() {
    std::vector<std::string> out;
    for (const mpk225::AnywhereToggleName& t : mpk225::kAnywhereToggles) out.push_back(t.label);
    return out;
}
inline std::vector<std::string> anywhereFormChoices() {
    return {mpk225::anywhereFormLabel(mpk225::AnywhereForm::Strip), mpk225::anywhereFormLabel(mpk225::AnywhereForm::Hide)};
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
inline Popup titleMenuPopup(const View& v, const bool* fits = nullptr) {
    Popup p;
    const int top = kHeadH;  // shares the title bar's bottom line
    PopRows r{p, colX(6), top + 1 + kGap, colsW(6)};
    r.label("VIEW");
    r.cell(0, 3, Kind::Radio, "DARK", MC_DARK, !v.light);
    r.cell(3, 3, Kind::Radio, "LIGHT", MC_LIGHT, v.light);
    r.next();
    const int zoom = zoomIndex(v.zoom);
    for (int z = 0; z < kZoomCount; ++z)
        r.cell(z, 1, Kind::Radio, kZoomNames[z], MC_ZOOM0 + z, z == zoom);  // never greyed
    (void)fits;  // kept for callers; a size too big says so on the status line instead
    r.next();
    r.label("TOOLS");
    r.cell(0, 3, Kind::Toggle, "PLAY PAD", MC_PLAY_PAD, v.playPad);
    r.cell(3, 3, Kind::Toggle, "PLAY ANYWHERE", MC_ANYWHERE, v.anywhere);
    r.next();
    r.picker(0, 3, "ON/OFF KEY", mpk225::kAnywhereToggles[v.anywhereKey % mpk225::kAnywhereToggleCount].label, MC_ANYWHERE_KEY);
    r.picker(3, 3, "WHILE ON", v.anywhereHide ? "HIDE" : "STRIP", MC_ANYWHERE_FORM);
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
    r.picker(0, 3, "KEYBOARD CHANNEL", keysChannelValue(v.keysChannel), MC_KEYS_CH);
    r.picker(3, 3, "SEND CHANNEL", sendChannelValue(v.sendChannel), MC_SEND_CH);
    r.next();
    // PEDALS AND KNOBS (was the main window's pedal-or-knob row): the job LEARN and CLEAR act on, what it is
    // set to, and the two buttons. LEARN reads CANCEL while it waits for a control to move.
    r.label("PEDALS AND KNOBS");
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
    r.cell(0, 3, Kind::Toggle, "START WITH WINDOWS", MC_STARTUP, v.startup);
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
//   TOOLS  PLAY PAD (ticked while open) | PLAY ANYWHERE (ticked while on), then ALL NOTES OFF
//   APP    SHOW WINDOW | QUIT
inline constexpr int kScaleCount = static_cast<int>(ScaleMode::Count);
enum TrayCmd : int {
    T_MODE0 = 0, T_KEY0 = T_MODE0 + 3, T_SCALE0 = T_KEY0 + 12, T_MIDDLEC0 = T_SCALE0 + kScaleCount,
    T_PLAY_PAD = T_MIDDLEC0 + 3, T_ANYWHERE, T_PANIC, T_SHOW, T_QUIT, T_COUNT
};
struct TrayState {
    int mode = 1;            // 0 OFF, 1 SMART, 2 FREE
    unsigned tonic = 0;      // 0 = C
    int scale = 0;           // ScaleMode
    unsigned middleC = 4;    // the octave number middle C is named with: 3, 4 or 5
    bool playPad = false;
    bool anywhere = false;   // PLAY ANYWHERE on
};
inline Popup trayPopup(const TrayState& s) {
    Popup p;
    PopRows r{p, kMargin, kMargin, colsW(6)};
    r.label("MODE");
    static const char* const kModes[3] = {"OFF", "SMART", "FREE"};
    for (int m = 0; m < 3; ++m) r.cell(2 * m, 2, Kind::Radio, kModes[m], T_MODE0 + m, s.mode == m);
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
        r.cell(2 * (i % 3), 2, Kind::Radio, upper(kScaleLongNames[i]), T_SCALE0 + i, s.scale == i);
        if (i % 3 == 2 || i == kScaleCount - 1) r.next();
    }
    r.caption("MIDDLE C NAME");
    for (int o = 0; o < 3; ++o)
        r.cell(2 * o, 2, Kind::Radio, "C" + std::to_string(3 + o), T_MIDDLEC0 + o, s.middleC == static_cast<unsigned>(3 + o));
    r.next();
    r.label("TOOLS");
    r.cell(0, 3, Kind::Toggle, "PLAY PAD", T_PLAY_PAD, s.playPad);
    r.cell(3, 3, Kind::Toggle, "PLAY ANYWHERE", T_ANYWHERE, s.anywhere);
    r.next();
    r.cell(0, 6, Kind::Button, "ALL NOTES OFF", T_PANIC, false);
    r.next();
    r.label("APP");
    r.cell(0, 3, Kind::Button, "SHOW WINDOW", T_SHOW, false);
    r.cell(3, 3, Kind::Button, "QUIT", T_QUIT, false);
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
enum SavedCellCmd : int { SC_INSERT, SC_REPLACE, SC_LEFT, SC_RIGHT, SC_DELETE, SC_COUNT };
struct SavedCellState {
    int index = 0, count = 0;  // the chord (0 = first) and how many the sketch holds
    std::string label;         // the chord's name, as the cell shows it
    bool played = false;       // something was played since start (the last played chord exists)
    bool full = false;         // the sketch holds as many as it can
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
    r.close(0);
    return p;
}

// ---- PRESET ----------------------------------------------------------------------------------------
// The PresetMenu tree (PresetMenu.h) as cascading lists, each as wide as the PRESET button (two cells).
// A row: a lamp lit along the path to the current preset, the name, and an arrow on a group. The first
// list opens under the button when it fits the screen, else above it, sharing the button's edge line
// and flush with the window's left edge; the line between USER and the built-in groups is a dim
// BUILT-IN label. A group's list opens beside it (right, or left when the screen ends), sharing the
// frame line, its first row level with the group's row; moved up by whole rows to stay on the screen.
// path: the open group in each list, in order.
// With acts.on (the title bar's PRESET), the first list starts with UNDO PRESET LOAD, NAME: <typed>, SAVE
// PRESET (REPLACE PRESET when the name is saved) and DELETE PRESET (CONFIRM DELETE), then a dim PRESETS
// label, and every list is six columns wide (the window's last six, as MENU).
struct PresetActs {
    bool on = false;
    std::string name;  // typed so far
    bool undoLoad = false, nameOk = false, exists = false, deleteArmed = false;
};
inline PresetActs presetActs(const View& v) {
    PresetActs a;
    a.on = true;
    a.name = v.presetName;
    a.undoLoad = v.undoLoad;
    a.nameOk = v.presetNameOk;
    a.exists = v.presetExists;
    a.deleteArmed = v.deleteArmed && v.presetExists;
    return a;
}
enum PresetActCmd : int { PA_UNDO_LOAD = 1 << 20, PA_NAME, PA_SAVE, PA_DELETE };
inline constexpr int kPresetActRows = 4;
inline bool isPresetAct(int cmd) { return cmd >= PA_UNDO_LOAD && cmd <= PA_DELETE; }
inline std::string presetNameRow(const std::string& name) { return "NAME: " + (name.empty() ? std::string("TYPE ONE") : upper(name)); }
inline const PresetMenuNode* presetList(const PresetMenu& m, const std::vector<int>& path, size_t level) {
    const PresetMenuNode* n = &m.root;
    for (size_t i = 0; i < level; ++i) {
        if (i >= path.size() || path[i] < 0 || path[i] >= static_cast<int>(n->kids.size())) return nullptr;
        n = &n->kids[static_cast<size_t>(path[i])];
        if (n->kids.empty()) return nullptr;
    }
    return n;
}
// anchor: the PRESET button; area: the screen's work area, both in window canvas pixels.
inline Popup presetPopup(const PresetMenu& m, const std::vector<int>& path, Rect anchor, Rect area,
                         const PresetActs& acts = PresetActs{}) {
    Popup p;
    const int w = acts.on ? colsW(6) : anchor.w, fw = w + 2 * kMargin;
    const int areaBottom = area.y + area.h, areaRight = area.x + area.w;
    Rect parent;
    int openerY = 0, dir = 1;
    for (size_t level = 0; level <= path.size(); ++level) {
        const PresetMenuNode* list = presetList(m, path, level);
        if (!list || list->kids.empty()) break;
        const int n = static_cast<int>(list->kids.size());
        const int extra = level == 0 && acts.on ? kPresetActRows + 1 : 0;  // the action rows and the PRESETS label
        const int rows = n + extra;
        Rect f{0, 0, fw, 0};
        int top = 0;  // the first row
        if (level == 0) {
            f.x = anchor.x - kMargin;
            const int hBelow = 1 + kGap + rows * kPitch - kGap + kMargin, hAbove = kMargin + rows * kPitch + 1;
            const int yBelow = anchor.y + kCtlH - 1, yAbove = anchor.y - hAbove + 1;
            const bool below = yBelow + hBelow <= areaBottom || areaBottom - yBelow >= anchor.y - area.y;
            f.y = below ? yBelow : yAbove;
            f.h = below ? hBelow : hAbove;
            top = below ? f.y + 1 + kGap : f.y + kMargin;
            for (int j = 0; j < (extra ? kPresetActRows : 0); ++j) {
                Control c;
                c.id = static_cast<int>(p.cells.size());
                c.kind = Kind::Button;
                c.r = Rect{f.x + kMargin, top + j * kPitch, w, kCtlH};
                c.label = j == 0   ? std::string("UNDO PRESET LOAD")
                          : j == 1 ? presetNameRow(acts.name)
                          : j == 2 ? std::string(acts.exists ? "REPLACE PRESET" : "SAVE PRESET")
                                   : std::string(acts.deleteArmed ? "CONFIRM DELETE" : "DELETE PRESET");
                c.enabled = j == 0 ? acts.undoLoad : j == 1 ? true : j == 2 ? acts.nameOk : acts.exists;
                c.on = j == 3 && acts.deleteArmed;
                PopInfo in;
                in.list = 0;
                in.kid = -100 - j;
                in.cmd = PA_UNDO_LOAD + j;
                p.cells.push_back(c);
                p.info.push_back(in);
            }
            if (extra) {
                p.texts.push_back(PopText{f.x + kMargin, top + kPresetActRows * kPitch, w, "PRESETS", true});
                top += extra * kPitch;
            }
        } else {
            f.h = 2 * kMargin + n * kPitch - kGap;
            f.y = openerY - kMargin;
            while (f.y + f.h > areaBottom && f.y - kPitch >= area.y) f.y -= kPitch;
            if (f.y + f.h > areaBottom) f.y = areaBottom - f.h;
            if (f.y < area.y) f.y = area.y;
            top = f.y + kMargin;
            const int right = parent.x + parent.w - 1, left = parent.x - fw + 1;
            if (dir > 0 && right + fw > areaRight && left >= area.x) dir = -1;
            else if (dir < 0 && left < area.x && right + fw <= areaRight) dir = 1;
            f.x = dir > 0 ? right : left;
            if (f.x + fw > areaRight) f.x = areaRight - fw;
            if (f.x < area.x) f.x = area.x;
        }
        p.panels.push_back(f);
        for (int i = 0; i < n; ++i) {
            const PresetMenuNode& k = list->kids[static_cast<size_t>(i)];
            const int y = top + i * kPitch;
            if (k.separator) {
                p.texts.push_back(PopText{f.x + kMargin, y, w, "BUILT-IN", true});
                continue;
            }
            Control c;
            c.id = static_cast<int>(p.cells.size());
            c.kind = Kind::Radio;
            c.r = Rect{f.x + kMargin, y, w, kCtlH};
            c.label = upper(k.label);
            c.on = k.checked;
            c.enabled = !k.grayed;
            PopInfo in;
            in.list = static_cast<int>(level);
            in.kid = i;
            in.group = !k.kids.empty();
            in.cmd = in.group ? -1 : k.leaf;
            in.row = true;
            in.open = in.group && level < path.size() && path[level] == i;
            if (in.open) openerY = y;
            p.cells.push_back(c);
            p.info.push_back(in);
        }
        parent = f;
    }
    return p;
}

// ---- drop-down lists -------------------------------------------------------------------------------
// Every drop-down (KEY, SCALE, VOICE, KEYS, COLOUR, RANGE, LEAD TO, FAMILY, KEYBOARD IN, SEND TO, SAVE and
// MENU's KEYBOARD CHANNEL, SEND CHANNEL and CONTROL) opens this list, drawn like PRESET's: one row per
// choice (a lamp lit on the current one, the text), at least as wide as the drop-down and wider by whole
// columns when a choice needs it, flush with it (moved left by whole columns where the screen ends). It
// opens under the drop-down, sharing its bottom line, when every row fits there or there is more room
// there than above, else above it sharing its top line. Rows that do not fit scroll: a thin bar in the
// right margin shows where the shown rows are. An empty choice is a separator (a thin rule the row's
// width); no choices at all shows one greyed (NONE FOUND) row.
// items: the choices as shown; current: the picked one (-1 none); ticks: more lit lamps (may be empty);
// anchor: the drop-down; area: the screen's work area, both in window canvas pixels; first: the first row
// shown (clamped).
inline constexpr const char* kNoneFound = "(NONE FOUND)";
inline Popup listPopup(const std::vector<std::string>& items, int current, const std::vector<bool>& ticks, Rect anchor,
                       Rect area, int first) {
    Popup p;
    const bool none = items.empty();
    const int n = none ? 1 : static_cast<int>(items.size());
    // Q161: the list is exactly as wide as its drop-down box (same left and right edge); its rows sit one
    // gap inside the frame all round (the same gap as between rows), a scroll bar takes one more gap, and a
    // choice still too long for its row ends in "..." (drawText).
    const int fw = std::max(anchor.w, 3 * kGap + 2 * gM.boxTextDx + gM.lampTextDx);
    const int areaRight = area.x + area.w, areaBottom = area.y + area.h;
    int fx = anchor.x;
    if (fx + fw > areaRight) fx = areaRight - fw;
    if (fx < area.x) fx = area.x;
    const int yBelow = anchor.y + kCtlH - 1;
    const int fitBelow = (areaBottom - yBelow - 1 - kGap) / kPitch, fitAbove = (anchor.y - area.y - kGap) / kPitch;
    const bool below = n <= fitBelow || fitBelow >= fitAbove;
    const int shown = std::max(1, std::min(n, below ? fitBelow : fitAbove));
    const int w = fw - 2 * kGap - (shown < n ? kGap : 0);
    first = std::clamp(first, 0, n - shown);
    const int h = below ? 1 + kGap + shown * kPitch : kGap + shown * kPitch + 1;
    const int fy = below ? yBelow : anchor.y - h + 1, top = below ? fy + 1 + kGap : fy + kGap;
    p.panels.push_back(Rect{fx, fy, fw, h});
    p.listTotal = n, p.listShown = shown, p.listFirst = first;
    for (int i = first; i < first + shown; ++i) {
        const int y = top + (i - first) * kPitch;
        if (!none && items[static_cast<size_t>(i)].empty()) {
            p.texts.push_back(PopText{fx + kGap, y, w, "", true});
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
        p.cells.push_back(c);
        p.info.push_back(in);
    }
    // The scroll bar: half a gap from the rows, half a gap wide, one gap from the frame, as tall as the rows.
    if (shown < n) p.track = Rect{fx + kGap + w + kGap / 2, top, std::max(1, kGap / 2), shown * kPitch - kGap};
    return p;
}
// The scroll bar's thumb inside the track.
inline Rect listThumb(const Popup& p) {
    const Rect t = p.track;
    if (p.listShown >= p.listTotal || t.h <= 0) return Rect{};
    const int th = std::max(std::min(kCtlH, t.h), t.h * p.listShown / p.listTotal);
    const int ty = t.y + (t.h - th) * p.listFirst / (p.listTotal - p.listShown);
    return Rect{t.x, ty, t.w, th};
}

// ---- drawing ---------------------------------------------------------------------------------------
// The group arrow: the font's down arrow turned to point right, so it is drawn afresh at every size.
inline Rect rightArrowBox() {
    const FontData& f = *gM.font;
    const uint8_t* rows = f.rows + (kGlyphDown - kFontFirst) * f.h;
    int r0 = f.h, r1 = -1, b0 = f.w, b1 = -1;
    for (int r = 0; r < f.h; ++r)
        for (int b = 0; b < f.w; ++b)
            if (rows[r] & ((1 << (f.w - 1)) >> b)) r0 = std::min(r0, r), r1 = std::max(r1, r), b0 = std::min(b0, b), b1 = std::max(b1, b);
    return r1 < 0 ? Rect{} : Rect{b0, r0, r1 - r0 + 1, b1 - b0 + 1};  // x, y: first set column, row; w, h: turned size
}
inline void drawRightArrow(Canvas& c, int x, int y, uint8_t col) {
    const FontData& f = *gM.font;
    const uint8_t* rows = f.rows + (kGlyphDown - kFontFirst) * f.h;
    const Rect a = rightArrowBox();
    for (int r = 0; r < f.h; ++r)
        for (int b = 0; b < f.w; ++b)
            if (rows[r] & ((1 << (f.w - 1)) >> b)) c.set(x + (r - a.y), y + (b - a.x), col);
}
inline void drawPresetRow(Canvas& c, const Control& k, const PopInfo& in) {
    drawBevel(c, k.r, in.open, k.enabled);
    const int dy = in.open ? 1 : 0;
    const uint8_t text = k.enabled ? R_TEXT : R_TEXT_DIM;
    const Rect led{k.r.x + gM.boxTextDx, k.r.y + gM.lampDy, gM.lampS, gM.lampS};
    if (k.on) c.fill(led, R_ACCENT);
    else c.frame(led, R_FACE_LO);
    const Rect a = rightArrowBox();
    const int tx = led.x + gM.lampTextDx, right = k.r.x + k.r.w - gM.boxTextDx;
    drawText(c, tx + dy, k.r.y + kTextDy + dy, k.label, text, (in.group ? right - a.w - kLabelGap : right) - tx);
    if (in.group) drawRightArrow(c, right - a.w + dy, k.r.y + (k.r.h - a.h) / 2 + dy, text);
}
// dx, dy: where the popup's (0, 0) is on the canvas.
inline void drawPopup(Canvas& c, const Popup& p, int dx = 0, int dy = 0) {
    View v;
    v.focus = v.pressed = -1;
    for (Rect f : p.panels) drawBevel(c, Rect{f.x + dx, f.y + dy, f.w, f.h}, false, true);
    for (const PopText& t : p.texts) {
        const int x = t.x + dx, y = t.y + dy;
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
        // A separator (no text) is a rule the slot's width; a group label's rule starts after the text.
        const int end = x + drawText(c, x, y + kTextDy, t.s, R_TEXT_DIM, t.w);
        const int from = t.s.empty() ? x : end + kLabelGap;
        if (t.rule && from < x + t.w) c.hline(from, y + kCtlH / 2, x + t.w - from, R_FACE_LO);
    }
    if (p.listShown < p.listTotal && p.track.h > 0) {
        c.fill(Rect{p.track.x + dx, p.track.y + dy, p.track.w, p.track.h}, R_FACE_LO);
        const Rect th = listThumb(p);
        c.fill(Rect{th.x + dx, th.y + dy, th.w, th.h}, R_TEXT);
    }
    for (size_t i = 0; i < p.cells.size(); ++i) {
        Control k = p.cells[i];
        k.id = -100;  // a popup cell's id is its place in the popup, not a window control's (C_VOICING, C_DRAWER)
        k.r.x += dx, k.r.y += dy;
        if (p.info[i].row) drawPresetRow(c, k, p.info[i]);
        else drawControl(c, k, v);
        if (static_cast<int>(i) == p.cursor && k.enabled) {
            const Rect lit = inset(k.r, 2);
            for (int y = lit.y; y < lit.y + lit.h; ++y)
                for (int x = lit.x; x < lit.x + lit.w; ++x)
                    if (c.at(x, y) == R_FACE) c.set(x, y, R_FACE_HI);
            drawFocus(c, k.r);
        }
    }
}

// ---- mouse and keys --------------------------------------------------------------------------------
inline constexpr int kPopNone = -2, kPopClose = -1;  // what an input did, else the command picked
enum PopKey { PK_UP, PK_DOWN, PK_LEFT, PK_RIGHT, PK_ENTER, PK_ESC, PK_PGUP, PK_PGDN, PK_HOME, PK_END };

// The open menu and what the mouse and keys do to it. For PRESET it keeps the tree and the open path and
// rebuilds the lists when the path changes.
struct PopupMenu {
    bool cascade = false;
    Popup p;
    PresetMenu menu;
    std::vector<int> path;
    Rect anchor, area;
    PresetActs acts;
    // A drop-down list (listPopup): its choices, lamps, the picked one, the first row shown and the lit
    // choice (an index into items, kept while the list scrolls; -1 none).
    bool listing = false;
    std::vector<std::string> items;
    std::vector<bool> ticks;
    int current = -1, first = 0, lit = -1;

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
    bool usable(int i) const { return i >= 0 && i < static_cast<int>(items.size()) && !items[static_cast<size_t>(i)].empty(); }
    // The next usable choice from i in direction dir (not wrapping), or i when there is none.
    int step(int i, int dir) const {
        for (int j = i + dir; j >= 0 && j < static_cast<int>(items.size()); j += dir)
            if (usable(j)) return j;
        return usable(i) ? i : -1;
    }
    void relist() {
        p = listPopup(items, current, ticks, anchor, area, first);
        first = p.listFirst;
        p.cursor = -1;
        for (size_t i = 0; i < p.info.size(); ++i)
            if (p.info[i].cmd == lit && lit >= 0) p.cursor = static_cast<int>(i);
    }
    // Light choice i and scroll so it shows.
    void light(int i) {
        if (!usable(i)) return;
        lit = i;
        if (lit < first) first = lit;
        if (lit >= first + p.listShown) first = lit - p.listShown + 1;
        relist();
    }
    // A letter typed: the next choice (after the lit one, round to the start) that starts with it.
    void letter(int ch) {
        if (!listing || items.empty()) return;
        if (ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
        const int n = static_cast<int>(items.size());
        for (int k = 1; k <= n; ++k) {
            const int i = ((lit < 0 ? -1 : lit) + k + n) % n;
            if (!usable(i)) continue;
            int c0 = static_cast<unsigned char>(items[static_cast<size_t>(i)][0]);
            if (c0 >= 'a' && c0 <= 'z') c0 = c0 - 'a' + 'A';
            if (c0 == ch) { light(i); return; }
        }
    }
    // The mouse wheel: scroll by rows (the lit choice stays lit; it shows again when scrolled back).
    void wheel(int rows) {
        if (!listing) return;
        first += rows;
        relist();
    }
    // The action rows changed (a letter typed, DELETE armed): rebuild with the cursor kept.
    void setActs(PresetActs a) {
        acts = std::move(a);
        rebuild();
    }

    static PopupMenu flat(Popup pp) {
        PopupMenu m;
        m.p = std::move(pp);
        return m;
    }
    static PopupMenu presets(PresetMenu pm, Rect anchor, Rect area, PresetActs acts = PresetActs{}) {
        PopupMenu m;
        m.cascade = true;
        m.menu = std::move(pm);
        m.acts = std::move(acts);
        m.anchor = anchor;
        m.area = area;
        m.rebuild();
        return m;
    }
    int find(int list, int kid) const {
        for (size_t i = 0; i < p.info.size(); ++i)
            if (p.info[i].list == list && p.info[i].kid == kid) return static_cast<int>(i);
        return -1;
    }
    void rebuild() {
        const int list = p.cursor >= 0 ? p.info[static_cast<size_t>(p.cursor)].list : -1;
        const int kid = p.cursor >= 0 ? p.info[static_cast<size_t>(p.cursor)].kid : -1;
        p = presetPopup(menu, path, anchor, area, acts);
        p.cursor = list >= 0 ? find(list, kid) : -1;
    }
    void setPath(std::vector<int> np) {
        if (np == path) return;
        path = std::move(np);
        rebuild();
    }
    int hit(int x, int y) const { return hitTest(p.cells, x, y); }
    // The mouse moved to (x, y): light the cell under it; on PRESET a group opens its list and any row
    // closes the lists opened further along.
    void hover(int x, int y) {
        const int h = hit(x, y);
        const bool ok = h >= 0 && p.cells[static_cast<size_t>(h)].enabled;
        if (listing) {
            // Off the rows the lit choice stays lit, so Enter still picks what is shown lit.
            if (ok) lit = p.info[static_cast<size_t>(h)].cmd, p.cursor = h;
            return;
        }
        if (cascade && h >= 0) {
            const PopInfo in = p.info[static_cast<size_t>(h)];
            std::vector<int> np(path.begin(), path.begin() + std::min<std::ptrdiff_t>(in.list, static_cast<std::ptrdiff_t>(path.size())));
            if (in.group && ok) np.push_back(in.kid);
            p.cursor = h;
            setPath(np);
            p.cursor = ok ? find(in.list, in.kid) : -1;
            return;
        }
        p.cursor = ok ? h : -1;
    }
    int click(int x, int y) {
        const int h = hit(x, y);
        if (listing && h < 0 && p.listShown < p.listTotal && x >= p.track.x - kGap / 2 && x < p.track.x + p.track.w + kGap / 2 &&
            y >= p.track.y && y < p.track.y + p.track.h) {
            // On the scroll bar: a page towards the click.
            const Rect th = listThumb(p);
            if (y < th.y) wheel(-(p.listShown - 1 > 0 ? p.listShown - 1 : 1));
            else if (y >= th.y + th.h) wheel(p.listShown - 1 > 0 ? p.listShown - 1 : 1);
            return kPopNone;
        }
        if (h < 0) return p.inside(x, y) ? kPopNone : kPopClose;
        if (!p.cells[static_cast<size_t>(h)].enabled) return kPopNone;
        hover(x, y);
        const int c = find(p.info[static_cast<size_t>(h)].list, p.info[static_cast<size_t>(h)].kid);
        const PopInfo& in = p.info[static_cast<size_t>(cascade ? c : h)];
        return in.group ? kPopNone : in.cmd;
    }
    // The first usable row of a list, or -1.
    int firstIn(int list) const {
        for (size_t i = 0; i < p.info.size(); ++i)
            if (p.info[i].list == list && p.cells[i].enabled) return static_cast<int>(i);
        return -1;
    }
    int key(PopKey k) {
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
        if (!cascade) {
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
        if (p.cursor < 0) {
            if (k == PK_ESC && path.empty()) return kPopClose;
            if ((k == PK_ESC || k == PK_LEFT) && !path.empty()) {
                std::vector<int> np = path;
                np.pop_back();
                const int list = static_cast<int>(np.size()), kid = path.back();
                setPath(np);
                p.cursor = find(list, kid);
                return kPopNone;
            }
            p.cursor = firstIn(static_cast<int>(path.size()));
            return kPopNone;
        }
        const PopInfo in = p.info[static_cast<size_t>(p.cursor)];
        switch (k) {
            case PK_UP:
            case PK_DOWN: {
                std::vector<int> rows;
                for (size_t i = 0; i < p.info.size(); ++i)
                    if (p.info[i].list == in.list && p.cells[i].enabled) rows.push_back(p.info[i].kid);
                size_t at = 0;
                while (at < rows.size() && rows[at] != in.kid) ++at;
                const size_t n = rows.size();
                const int kid = rows[(at + (k == PK_DOWN ? 1 : n - 1)) % n];
                setPath(std::vector<int>(path.begin(), path.begin() + std::min<std::ptrdiff_t>(in.list, static_cast<std::ptrdiff_t>(path.size()))));
                p.cursor = find(in.list, kid);
                return kPopNone;
            }
            case PK_RIGHT:
            case PK_ENTER: {
                if (!in.group) return k == PK_ENTER ? in.cmd : kPopNone;
                std::vector<int> np(path.begin(), path.begin() + std::min<std::ptrdiff_t>(in.list, static_cast<std::ptrdiff_t>(path.size())));
                np.push_back(in.kid);
                setPath(np);
                p.cursor = firstIn(in.list + 1);
                return kPopNone;
            }
            case PK_LEFT:
            case PK_ESC: {
                if (in.list == 0) return k == PK_ESC ? kPopClose : kPopNone;
                const int opener = path[static_cast<size_t>(in.list - 1)];
                setPath(std::vector<int>(path.begin(), path.begin() + (in.list - 1)));
                p.cursor = find(in.list - 1, opener);
                return kPopNone;
            }
        }
        return kPopNone;
    }
};

// ---- mockups ---------------------------------------------------------------------------------------
// chords-menu, chords-preset-menu (the window with that menu open, as on a 1080p screen) and
// chords-tray-menu (the tray menu alone), dark and light, at one native size (sizeTag as writeMockups).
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
            p.cursor = MC_PLAY_PAD;
            drawPopup(c, p);
            const std::string path = dir + "/chords-menu" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(w.light), 16))) { error = "could not write " + path; return false; }
        }
        {
            View w = v;
            w.pressed = C_PRESET;
            Canvas c(kW, h);
            render(w, c);
            PopupMenu m = PopupMenu::presets(presetMenu({"My song", "Verse ideas"}, w.preset), controls(w)[C_PRESET].r,
                                             Rect{0, 0, kW, h}, presetActs(w));
            // Open the first built-in group that is split into smaller lists and light its second list.
            std::vector<int> open;
            const auto& top = m.menu.root.kids;
            for (size_t i = 0; i < top.size() && open.empty(); ++i)
                for (size_t j = 0; j < top[i].kids.size() && open.empty(); ++j)
                    if (top[i].label.rfind("USER", 0) != 0 && !top[i].kids[j].kids.empty()) open = {static_cast<int>(i)};
            m.setPath(open);
            m.p.cursor = m.find(static_cast<int>(open.size()), 1);
            drawPopup(c, m.p);
            const std::string path = dir + "/chords-preset-menu" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(w.light), 16))) { error = "could not write " + path; return false; }
        }
        {
            TrayState s;
            s.tonic = static_cast<unsigned>(v.tonicPc);
            for (int i = 0; i < kScaleCount; ++i)
                if (v.scale == kScaleLongNames[i]) s.scale = i;
            s.mode = v.mode;
            Popup p = trayPopup(s);
            p.cursor = static_cast<int>(p.cells.size()) - 2;  // SHOW WINDOW
            const Rect b = p.bounds();
            Canvas c(b.w, b.h, R_BG);
            drawPopup(c, p);
            const std::string path = dir + "/chords-tray-menu" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(v.light), 16))) { error = "could not write " + path; return false; }
        }
        {
            SavedCellState s;
            s.index = 2;
            s.count = 12;
            s.label = "Am7";
            s.played = true;
            Popup p = savedCellPopup(s);
            p.cursor = 1;  // REPLACE WITH LAST PLAYED
            const Rect b = p.bounds();
            Canvas c(b.w, b.h, R_BG);
            drawPopup(c, p);
            const std::string path = dir + "/chords-saved-cell-menu" + sizeTag(size) + theme;
            if (!writeFile(path, encodePng(c, palette(v.light), 16))) { error = "could not write " + path; return false; }
        }
    }
    return true;
}

}  // namespace chordsgui
