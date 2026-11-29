// PlayPadGui.h - the play pad: a small always-on-top window that turns the PC keyboard into a MIDI
// keyboard while it is in front (docs\QWERTY_MODE_DESIGN.md, Step 1). Pure drawing and hit testing on
// the same 16-role canvas as the main window (ChordsGui.h); the app owns the window and the keys.
//
// Grid. The pad keeps the main window's rows (15 px controls on a 19 px pitch, 4 px gaps, 8 px
// margins, 6 px label gap) and declares one column unit of its own: the key cap, 26 px wide on a
// 30 px pitch, twelve across (the upper row's white keys). Black keys sit half a pitch (15 px) to the
// right of the white key below them, as on a piano and as the number row sits over the letter row on
// a PC keyboard. Controls span three key pitches (86 px), so every edge in the pad lies on the key grid.
//
//   row 0   [x] PLAY KEYS (6 keys wide)   [OCTAVE -] [OCTAVE +]
//   row 1-4 display, the main window's: the mode and the notes sent, the chord now in dot-matrix
//           letters, then the two rows' first notes, velocity and accent
//   row 5   caption: upper row and its range
//   row 6-7 upper row: black keys 2 3 5 6 7 9 0 =, white keys Q W E R T Y U I O P [ ]
//   row 8   caption: lower row and its range
//   row 9-10 lower row: black keys S D G H J L ;, white keys Z X C V B N M , . /
//   foot    key help, two columns of six lines on the main window's 12 px foot pitch, 8 px bottom margin
//
// PLAY ANYWHERE (PlayAnywhere.h) on, with MENU > TOOLS > WHILE ON: STRIP, the pad shrinks to its first two
// rows on the same grid (padStripH, 50 px at 1X):
//   row 0   [x] PLAY ANYWHERE (6 keys wide, a click turns it off)   [OCTAVE -] [OCTAVE +]
//   row 1   the chord now and its notes, or which key turns it off
#pragma once

#include <array>
#include <iterator>
#include <string>
#include <vector>

#include "ChordsGui.h"
#include "QwertyKeys.h"

namespace chordsgui {

// The pad's numbers come from the size being drawn (gM, ChordsGui.h; finishMetrics derives them). 1X values
// in the comments. kPadKeys (12 white keys across) and kPadColKeys (a control spans three keys) are fixed.
inline const int& kPadKeyW = gM.padKeyW;          // 26
inline const int& kPadKeyPitch = gM.padKeyPitch;  // 30: half a pitch is a whole 15 px
inline const int& kPadW = gM.padW;                // 372 (a multiple of 4: DIB rows)
inline const int& kPadContentW = gM.padContentW;  // 356
inline const int& kPadColW = gM.padColW;          // 86
inline int padRowY(int k) { return kMargin + k * kPitch; }  // 8 + 19k (no title bar: Windows draws it)
inline int padKeyX(int i) { return kMargin + i * kPadKeyPitch; }
inline int padColX(int k) { return padKeyX(k * kPadColKeys); }  // 8 98 188 278
inline const int& kPadDispY = gM.padDispY;        // 27
inline const int& kPadDispH = gM.padDispH;        // 72 tall, as the main window's display
inline const int& kPadFootY = gM.padFootY;        // 221: row 11's text slot, as the captions sit in theirs
inline const int& kPadH = gM.padH;                // 298: six help lines
inline constexpr int kPadUpperRow = 1 + kPadDispRows, kPadLowerRow = kPadUpperRow + 3;  // caption rows 5 and 8

enum PadControl : int { P_PLAY, P_OCT_DOWN, P_OCT_UP, P_COUNT };

struct PadView {
    bool light = false;
    bool on = true;        // PLAY KEYS
    bool active = false;   // the pad is the window in front (keys count only then)
    int pressed = -1;      // control held down by the mouse
    int mode = 1;          // 0 OFF, 1 SMART, 2 FREE (as View::mode)
    bool latch = false;
    std::string chord;     // the chord of the last key played (as the main window's display)
    std::string sent;      // its notes, as sent
    std::string lowerC, upperC;  // names of the first note of each row, e.g. "C3" and "C4"
    uint8_t velocity = mpk225::QwertyKeys::kVelocityDefault, accent = mpk225::QwertyKeys::kAccentDefault;
    std::string panicName = "pause";
    std::string panicName2;  // the second panic key, e.g. "esc" (empty: none)
    std::string modeName;    // e.g. "SMART C MAJOR": shown before the chord (empty: "CHORD")
    bool octaveDownOk = true, octaveUpOk = true;
    std::array<bool, 128> down{};  // by scan code: the key is sounding
    std::array<char, 128> label{};  // by scan code: the cap's letter in the PC's keyboard layout (0: the US letter)
    bool anywhere = false;   // PLAY ANYWHERE is on: the note rows play in every window
    bool strip = false;      // drawn as the thin strip (anywhere on, WHILE ON: STRIP)
    std::string toggleName;  // the key that turns PLAY ANYWHERE off, e.g. "SCROLL LOCK" (empty: none)
};
// The strip's height at the size being drawn.
inline int padStripH() { return padStripH(gM); }

// The letter a cap shows: the layout's, or the built-in US letter when the app gave none.
inline char padLabel(const PadView& v, uint8_t scan, char builtIn) {
    const char c = v.label[scan & 0x7Fu];
    return c ? c : builtIn;
}

inline std::vector<Control> padControls(const PadView& v) {
    std::vector<Control> cs(P_COUNT);
    cs[P_PLAY].id = P_PLAY;
    cs[P_PLAY].kind = Kind::Toggle;
    cs[P_PLAY].r = Rect{padColX(0), padRowY(0), 2 * kPadColW + kGap, kCtlH};
    cs[P_PLAY].label = v.strip ? "PLAY ANYWHERE" : "PLAY KEYS";
    cs[P_PLAY].on = v.strip ? v.anywhere : v.on;
    cs[P_OCT_DOWN].id = P_OCT_DOWN;
    cs[P_OCT_DOWN].r = Rect{padColX(2), padRowY(0), kPadColW, kCtlH};
    cs[P_OCT_DOWN].label = "OCTAVE -";
    cs[P_OCT_DOWN].enabled = v.octaveDownOk;
    cs[P_OCT_UP].id = P_OCT_UP;
    cs[P_OCT_UP].r = Rect{padColX(3), padRowY(0), kPadColW, kCtlH};
    cs[P_OCT_UP].label = "OCTAVE +";
    cs[P_OCT_UP].enabled = v.octaveUpOk;
    return cs;
}

inline int padHit(const PadView& v, int x, int y) {
    const std::vector<Control> cs = padControls(v);
    for (const Control& k : cs)
        if (k.r.contains(x, y)) return k.id;
    return -1;
}

// Where a key cap is drawn: white keys on the key grid, black keys half a pitch right of the white key
// one semitone below them, one row higher.
struct PadCap {
    Rect r;
    char label;
    uint8_t scan;
};
inline std::vector<PadCap> padCaps() {
    std::vector<PadCap> caps;
    auto row = [&](const mpk225::QwertyKeyCap* white, size_t nw, const mpk225::QwertyKeyCap* black, size_t nb,
                   int whiteRow) {
        for (size_t i = 0; i < nw; ++i)
            caps.push_back(PadCap{Rect{padKeyX(static_cast<int>(i)), padRowY(whiteRow), kPadKeyW, kCtlH}, white[i].label,
                                  white[i].scan});
        for (size_t b = 0; b < nb; ++b)
            for (size_t i = 0; i < nw; ++i)
                if (white[i].offset + 1 == black[b].offset)
                    caps.push_back(PadCap{Rect{padKeyX(static_cast<int>(i)) + kPadKeyPitch / 2, padRowY(whiteRow - 1),
                                               kPadKeyW, kCtlH},
                                          black[b].label, black[b].scan});
    };
    row(mpk225::kUpperWhite, std::size(mpk225::kUpperWhite), mpk225::kUpperBlack, std::size(mpk225::kUpperBlack),
        kPadUpperRow + 2);
    row(mpk225::kLowerWhite, std::size(mpk225::kLowerWhite), mpk225::kLowerBlack, std::size(mpk225::kLowerBlack),
        kPadLowerRow + 2);
    return caps;
}

// Key help: a table of two columns, each six key pitches wide, four lines on the foot pitch. The key is
// in full-contrast TEXT with a colon after it; what it does starts three key pitches in, in TEXT_DIM, so
// every line of a column starts its two parts on the same two grid lines. Same weight for both (a
// doubled-pixel bold was tried and was too heavy). Lines are grouped by job: choosing a chord, pins,
// playing, stopping.
inline constexpr int kPadHelpColKeys = 6;  // kPadHelpTabKeys 3 and kPadHelpRows 4 are in ChordsGui.h
inline const int& kPadHelpWhatW = gM.padHelpWhatW;  // 1X 86: 14 characters
inline int padHelpY(int row) { return kPadFootY + row * kFootPitch; }
struct PadHelp {
    int col, row;
    std::string key, what;
};
inline std::vector<PadHelp> padHelp(const PadView& v) {
    // Both panic keys when they fit the key column, else the first one.
    std::string panic = upper(v.panicName);
    if (!v.panicName2.empty() && textW(panic + "/" + upper(v.panicName2) + ":") <= kPadHelpTabKeys * kPadKeyPitch - kGap)
        panic += "/" + upper(v.panicName2);
    return {{0, 0, "UP/DOWN", "chord select"},   {1, 0, "LEFT/RIGHT", "list group"},
            {0, 1, "ENTER", "pin last"},        {1, 1, "BACKSPACE", "undo pin"},
            {0, 2, "INSERT", "store"},           {1, 2, "NUM 1-8", "saved list"},
            {0, 3, "CTRL+Z/Y", "undo/redo list"}, {1, 3, "NUM / *", "velocity"},
            {0, 4, "NUM -/+", "octave"},         {1, 4, "PGUP/PGDN", "octave"},
            {0, 5, "SHIFT", "accent"},           {1, 5, panic, "all notes off"}};
}

inline void renderPad(const PadView& v, Canvas& c) {
    c.fill(Rect{0, 0, c.w, c.h}, R_FACE);  // the caller sizes it: Canvas(kPadW, kPadH), or padStripH() for the strip
    View cv;  // drawControl reads only pressed, focus and labelsInside from it
    cv.pressed = v.pressed;
    cv.focus = -1;
    for (const Control& k : padControls(v)) drawControl(c, k, cv);
    if (v.strip) {
        std::string line;
        if (!v.chord.empty()) line = v.chord + (v.sent.empty() ? std::string() : "  SENT " + v.sent);
        else line = v.toggleName.empty() ? std::string("PLAYS IN EVERY WINDOW") : "PLAYS IN EVERY WINDOW: " + v.toggleName + " TURNS IT OFF";
        drawText(c, kMargin, padRowY(1) + kTextDy, line, v.chord.empty() ? R_TEXT_DIM : R_TEXT, kPadContentW);
        return;
    }

    // Display: the main window's (72 px, the same inset and line tops). Line 1, the mode and the notes
    // sent; the chord in the same dot-matrix letters as the main window's chord name; the last line,
    // where each row starts, velocity and accent.
    const Rect d{kMargin, kPadDispY, kPadContentW, kPadDispH};
    c.frame(d, R_LINE);
    c.fill(inset(d, 1), R_FACE_LO);
    c.fill(inset(d, gM.vfdIn), R_DISP_BG);
    const int tx = d.x + kPanelTextDx, tw = d.w - 2 * kPanelTextDx;
    const int y1 = d.y + gM.vfdTop, yDots = d.y + gM.vfdDots, y2 = d.y + gM.vfdBottom;
    std::string big = "--";
    if (!v.on) {
        drawText(c, tx, y1, "PLAY KEYS OFF: THE PC KEYBOARD PLAYS NOTHING", R_DISP_MID, tw);
    } else if (!v.active && v.anywhere) {
        drawText(c, tx, y1, "PLAY ANYWHERE ON: THE NOTE ROWS PLAY IN EVERY WINDOW", R_DISP_MID, tw);
    } else if (!v.active) {
        drawText(c, tx, y1, "ANOTHER WINDOW HAS THE KEYBOARD: CLICK THE PAD", R_DISP_MID, tw);
    } else if (v.mode == 0) {
        drawText(c, tx, y1, "CHORDS OFF: EACH KEY PLAYS ONE NOTE", R_DISP_MID, tw);
    } else {
        int x = tx + drawText(c, tx, y1, v.modeName.empty() ? std::string("CHORD") : v.modeName, R_DISP_MID, tw);
        if (!v.sent.empty() && x + gM.padGap < tx + tw) {
            x += gM.padGap;
            x += drawText(c, x, y1, "SENT", R_DISP_MID, tx + tw - x) + gM.sentGap;
            if (x < tx + tw) drawText(c, x, y1, v.sent, R_DISP_ON, tx + tw - x);
        }
        if (!v.chord.empty()) big = v.chord;
    }
    drawDots(c, tx, yDots, big, kPadDotCells);
    const std::string acc = v.accent ? std::to_string(v.accent) : std::string("OFF");
    const std::string zKey(1, padLabel(v, 0x2C, 'Z')), qKey(1, padLabel(v, 0x10, 'Q'));
    drawText(c, tx, y2,
             zKey + " = " + v.lowerC + "  " + qKey + " = " + v.upperC + "  VELOCITY " + std::to_string(v.velocity) +
                 "  SHIFT " + acc + (v.latch ? "  LATCH" : ""),
             v.on ? R_DISP_ON : R_DISP_MID, tw);

    drawText(c, kMargin, padRowY(kPadUpperRow) + kTextDy, "UPPER ROW, FROM " + qKey + " = " + v.upperC, R_TEXT_DIM,
             kPadContentW);
    drawText(c, kMargin, padRowY(kPadLowerRow) + kTextDy, "LOWER ROW, FROM " + zKey + " = " + v.lowerC, R_TEXT_DIM,
             kPadContentW);
    const bool live = v.on && (v.active || v.anywhere);  // behind another window the keys are dimmed: they play nothing
    for (const PadCap& k : padCaps()) {
        const bool on = live && v.down[k.scan & 0x7Fu];
        drawBevel(c, k.r, on, live);
        // A held key is sunken with an ACCENT lamp before its letter, like an "on" button.
        drawButtonLabel(c, k.r, on ? 1 : 0, std::string(1, padLabel(v, k.scan, k.label)), live ? R_TEXT : R_TEXT_DIM, on, false);
    }

    for (const PadHelp& h : padHelp(v)) {
        drawText(c, padKeyX(h.col * kPadHelpColKeys), padHelpY(h.row), h.key + ":", R_TEXT);
        drawText(c, padKeyX(h.col * kPadHelpColKeys + kPadHelpTabKeys), padHelpY(h.row), h.what, R_TEXT_DIM,
                 kPadHelpWhatW);
    }
}

// ---- demo states (mockups, tests) --------------------------------------------------------------------
inline constexpr int kPadDemoCount = 4;
inline constexpr const char* kPadDemoStates[kPadDemoCount] = {"playing", "behind", "off", "strip"};
inline void buildPadDemo(int state, bool light, PadView& v) {
    v = PadView{};
    v.light = light;
    v.lowerC = "C3";
    v.upperC = "C4";
    v.active = state != 1;
    v.on = state != 2;
    if (state == 0) {
        v.chord = "C4 Cmaj7";
        v.sent = "C3 E3 G3 B3";
        v.down[0x2C] = true;  // Z, held
        v.latch = false;
    }
    if (state == 3) {  // PLAY ANYWHERE on, the strip, a chord just played in another window
        v.active = false;
        v.anywhere = v.strip = true;
        v.toggleName = "SCROLL LOCK";
        v.chord = "C4 Cmaj7";
        v.sent = "C3 E3 G3 B3";
    }
}
inline bool writePadMockups(const std::string& dir, std::string& error, int size = 0) {
    const UseSize use(size);
    for (int s = 0; s < kPadDemoCount; ++s)
        for (int t = 0; t < 2; ++t) {
            PadView v;
            buildPadDemo(s, t == 1, v);
            Canvas c(kPadW, v.strip ? padStripH() : kPadH);
            renderPad(v, c);
            const std::string path = dir + "/pad-" + kPadDemoStates[s] + sizeTag(size) + (t ? "-light.png" : "-dark.png");
            if (!writeFile(path, encodePng(c, palette(v.light), 16))) { error = "could not write " + path; return false; }
        }
    return true;
}

}  // namespace chordsgui
