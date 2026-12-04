// Leia window, drawn pixel by pixel on a 720 x 590 canvas at 1X of 16 palette colours (no Windows code).
// The Windows app (tools/leia_app_win.cpp) fills a View from the router, renders it here and
// copies the canvas to the window pixel for pixel at the ZOOM size (kZoomNames: 1X to 4X). tests/test_chords_gui.cpp renders the same View on the host and
// writes the PNG mockups. Design notes: design/chords-gui/DESIGN.md.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "ChordsGuiFont.h"
#include "ChordsGuiIcon.h"
#include "ChordsGuiModel.h"
#include "ChordFitExplore.h"
#include "DeliveredOutput.h"
#include "MidiFileExport.h"
#include "PlayAnywhere.h"
#include "QwertyKeys.h"

namespace chordsgui {

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};
inline Rect inset(Rect a, int d) { return Rect{a.x + d, a.y + d, a.w - 2 * d, a.h - 2 * d}; }

// ---- layout grid ---------------------------------------------------------------------------------
// Every position in the window comes from these numbers; buildLayout() below places every box on them.
// Rules (TECH-WIKI design/USER_DESIGN_PRIORITIES_ERA_GRID_UX_20261101.md, section 2; design/chords-gui/
// DESIGN.md "Grid"): twelve columns, the twelve note tiles. Column k starts at x 8 + 59k and is 55 px
// wide, 4 px gap. A cell is two columns (114 px); every control is 1, 2 or 6 cells wide (the display 6,
// nothing 3 except as noted in DESIGN.md), so every box edge is a column edge. Picker names sit inside
// the box ("KEY: C"; variant F puts them above, in their own row). Free text starts on a column edge,
// text in a box 4 px in, text in a panel (display, list) 10 px in from a column edge and then on the 6 px
// character grid.
// Every row top is 29 + 19k. Deliberate exceptions are numbered in DESIGN.md and marked "Exception n:"
// where they are drawn.
//
// Sizes. Each native size (1X, and the redraws 1.2X and 1.5X) is one Metrics: every pixel number the
// drawing uses, with its own font, title icon and display dots. finishMetrics() derives the rest (the
// pitch, the columns, the rows, the window height). gM is the size being drawn; the k... names below
// read it, so the drawing code reads the same at every size. useMetrics() switches; the app and the
// tests switch, then render. 2X-4X are not Metrics: the app copies the 1X canvas pixel for pixel.
inline constexpr int kListRows = 13;   // Exception 9: rows the list shows at every size
inline constexpr int kFootLines = 2;   // LATEST, HINT
struct Metrics {
    int id = 0;                  // index in kMetrics
    const char* name = "";
    const FontData* font = nullptr;
    // The grid.
    int W = 0;                   // a multiple of 4: canvas rows are DWORD-aligned DIB rows
    int margin = 0;              // left, right and bottom margin
    int gap = 0;                 // between controls side by side, between rows, between tiles
    int labelGap = 0;            // from a lamp to its text, from the icon to the title
    int ctlH = 0;                // every control
    int textDy = 0;              // text top inside a control or a text slot
    int tileW = 0;               // a column is one tile wide
    int headH = 0;               // title bar rows 0..headH-1, then a line
    int footPitch = 0;           // the three foot lines
    int panelTextDx = 0;         // panel text starts this far in from a column edge
    int listRowH = 0, listPadTop = 0, listPadBottom = 0;
    // Title bar: icon size and top, title text top and scale.
    int titleIcon = 0, iconY = 0, titleY = 0, titleScale = 0;
    // Text helpers: drawCentred keeps centrePad px free; a squeezed name loses `squeeze` px per letter;
    // the focus ring sits focusOut px outside the box.
    int centrePad = 0, squeeze = 0, focusOut = 0;
    // Boxes: text inset in a picker, edit or readout; gap after "NAME:" in a picker.
    int boxTextDx = 0, nameGap = 0;
    // Radio: lamp size, lamp top, text start after the lamp, room kept right of the text.
    int lampS = 0, lampDy = 0, lampTextDx = 0, radioPad = 0;
    // Tick box: box size and top, text start, room; check mark offset in the box.
    int tickS = 0, tickDy = 0, tickTextDx = 0, togglePad = 0, checkDx = 0, checkDy = 0;
    // Picker arrow button width, arrow glyph offset, room kept for it.
    int arrowW = 0, arrowDx = 0, pickerPad = 0;
    // Edit field: room for the hint, room kept for the caret, caret top and height.
    int editPad = 0, editRoomPad = 0, caretDy = 0, caretH = 0;
    // Tile: first text line, line pitch, accent corner inset and length, lamp width, height and distance
    // from the bottom, pin square gap and size, dither inset.
    int tileY0 = 0, tileLinePitch = 0, cornerIn = 0, cornerLen = 0, tLampW = 0, tLampH = 0, tLampUp = 0, pinGap = 0,
        pinS = 0, tileDither = 0;
    // The grey checkerboard (Canvas::dither) starts from each box's own corner, so every tile and every
    // greyed control wears the same pattern. 1X keeps its checkerboard on the canvas's pixels, as drawn so far.
    bool ditherOwn = false;
    // List: row inset, room right of the rows, text top in a row, ">" mark x, scroll bar room and inset,
    // shortest thumb, track width (M78: the track centred in the room right of a list's rows).
    int listIn = 0, listRowPad = 0, listTextDy = 0, listMarkDx = 0, scrollW = 0, scrollIn = 0, thumbMin = 0, scrollT = 0;
    // Display: dark inset, the three left lines, readout pitch, mode lamps, the IN / OUT check marks, the
    // gap after SENT. Dot matrix: its font (the 1X letters at every size: the same dots, bigger), dot size
    // and pitch, character pitch, cells.
    int vfdIn = 0, vfdTop = 0, vfdDots = 0, vfdBottom = 0, readPitch = 0, modeLamp = 0, modeLampDy = 0, modeTextDx = 0,
        inCheckDx = 0, outCheckDx = 0, sentGap = 0;
    const FontData* dotFont = nullptr;
    int dotW = 0, dotH = 0, dotPX = 0, dotPY = 0, dotCell = 0, dotCells = 0;
    int statusLamp = 0;
    // Play pad: key cap width and the gap after the mode name. Its display is the main window's (the same
    // height, inset, line tops and dot-matrix name).
    int padKeyW = 0, padGap = 0;

    // Derived by finishMetrics.
    int fontW = 0, fontH = 0, advance = 0, contentW = 0, pitch = 0, tileH = 0, colW = 0, colPitch = 0, cellW = 0,
        row0 = 0;
    int rowPorts = 0, rowStatus = 0, vfdY = 0, vfdH = 0, rowKey = 0, rowPlay = 0, rowMode = 0, rowFree = 0,
        rowStrum = 0, rowCaption = 0, tileY = 0, rowListTitle = 0, listY = 0, listH = 0, rowActions = 0, rowTrail = 0, rowMemActions = 0,
        rowMem = 0, rowFit = 0, footY = 0, footValueX = 0, H = 0, HAbove = 0, listRow0 = 0, titleBtnY = 0, titleX = 0;
    int padKeyPitch = 0, padW = 0, padContentW = 0, padColW = 0, padDispY = 0, padDispH = 0, padFootY = 0, padH = 0,
        padHelpWhatW = 0;
    Rect vfdRect, listRect;
};
inline constexpr int kPadKeys = 12, kPadColKeys = 3, kPadHelpTabKeys = 3, kPadHelpRows = 6, kPadDispRows = 4,
                     kPadDotCells = 18;  // the pad's dot-matrix chord name: 18 characters
inline constexpr Metrics finishMetrics(Metrics m) {
    m.fontW = m.font->w;
    m.fontH = m.font->h;
    m.advance = m.font->advance;
    m.contentW = m.W - 2 * m.margin;
    m.pitch = m.ctlH + m.gap;
    m.tileH = 3 * m.pitch - m.gap;
    m.colW = m.tileW;
    m.colPitch = m.tileW + m.gap;
    m.cellW = 2 * m.colW + m.gap;
    m.row0 = m.headH + 1 + m.gap;
    auto row = [&](int k) { return m.row0 + k * m.pitch; };
    m.rowPorts = row(0);
    m.rowStatus = -1;
    m.vfdY = row(1);
    m.vfdH = 4 * m.pitch - m.gap;
    m.rowKey = row(5);
    m.rowPlay = row(6);
    m.rowMode = row(7);
    m.rowFree = row(8);         // Q206 A: the FREE row, FAMILY and SNAP TO KEY
    m.rowStrum = row(9);       // strum-plan.md 1.9, M109: LENGTH, DIRECTION, RATE, STRUM
    m.rowCaption = row(10);
    m.tileY = row(11);
    m.rowFit = row(14);         // TRY NEXT: directly below the chord tiles
    m.rowListTitle = row(15);
    m.listY = row(16);
    m.listH = 8 * m.pitch - m.gap;
    m.rowActions = row(24);
    m.rowTrail = row(25);       // LAST PLAYED: and the last five chords
    m.rowMemActions = row(26);  // the sketch header and its buttons
    m.rowMem = row(27);         // the sketch cells
    m.footY = row(28);
    m.footValueX = m.margin + m.colPitch;
    m.H = m.footY + (kFootLines - 1) * m.footPitch + m.fontH + m.margin;
    m.HAbove = m.H + 6 * m.pitch;  // six label rows: ports, key, play, mode, FREE, STRUM
    m.listRow0 = m.listY + m.listPadTop;
    m.titleBtnY = (m.headH - m.ctlH) / 2;
    m.titleX = m.margin + m.titleIcon + m.labelGap;
    m.vfdRect = Rect{m.margin, m.vfdY, m.contentW, m.vfdH};
    m.listRect = Rect{m.margin, m.listY, m.contentW, m.listH};
    m.padKeyPitch = m.padKeyW + m.gap;
    m.padW = 2 * m.margin + kPadKeys * m.padKeyPitch - m.gap;
    m.padContentW = m.padW - 2 * m.margin;
    m.padColW = kPadColKeys * m.padKeyPitch - m.gap;
    m.padDispY = m.margin + m.pitch;
    m.padDispH = kPadDispRows * m.pitch - m.gap;  // = vfdH: the main window's display
    m.padFootY = m.margin + (kPadDispRows + 7) * m.pitch + m.textDy;  // row 0, the display, 2 x (caption, 2 key rows)
    m.padH = m.padFootY + (kPadHelpRows - 1) * m.footPitch + m.fontH + m.margin;
    m.padHelpWhatW = kPadHelpTabKeys * m.padKeyPitch - m.gap;
    return m;
}

// 1X: the original grid. Column k starts at x 8 + 59k, rows at 29 + 19k; canvas 720 x 590.
inline constexpr Metrics metrics1x() {
    Metrics m;
    m.id = 0, m.name = "1X", m.font = &kFont5x9;
    m.W = 720, m.margin = 8, m.gap = 4, m.labelGap = 6, m.ctlH = 15, m.textDy = 4, m.tileW = 55, m.headH = 24;
    m.footPitch = 12, m.panelTextDx = 10, m.listRowH = 11, m.listPadTop = 3, m.listPadBottom = 2;
    m.titleIcon = 16, m.iconY = 4, m.titleY = 5, m.titleScale = 2;
    m.centrePad = 4, m.squeeze = 1, m.focusOut = 2, m.boxTextDx = 4, m.nameGap = 7;
    m.lampS = 5, m.lampDy = 5, m.lampTextDx = 8, m.radioPad = 12;
    m.tickS = 9, m.tickDy = 3, m.tickTextDx = 12, m.togglePad = 16, m.checkDx = 2, m.checkDy = 1;
    m.arrowW = 13, m.arrowDx = 4, m.pickerPad = 21;
    m.editPad = 8, m.editRoomPad = 10, m.caretDy = 2, m.caretH = 11;
    m.tileY0 = 5, m.tileLinePitch = 13, m.cornerIn = 2, m.cornerLen = 4, m.tLampW = 13, m.tLampH = 3, m.tLampUp = 8;
    m.pinGap = 3, m.pinS = 3, m.tileDither = 2;
    m.listIn = 2, m.listRowPad = 16, m.listTextDy = 1, m.listMarkDx = 3, m.scrollW = 10, m.scrollIn = 2, m.thumbMin = 30;
    m.scrollT = 9;
    m.vfdIn = 3, m.vfdTop = 6, m.vfdDots = 18, m.vfdBottom = 58, m.readPitch = 13, m.modeLamp = 5, m.modeLampDy = 1;
    m.modeTextDx = 9, m.inCheckDx = 18, m.outCheckDx = 24, m.sentGap = 7;
    m.dotFont = &kFont5x9, m.dotW = 2, m.dotH = 3, m.dotPX = 3, m.dotPY = 4, m.dotCell = 18, m.dotCells = 22;
    m.statusLamp = 7;
    m.padKeyW = 26, m.padGap = 7;
    return finishMetrics(m);
}
// 1.2X: redrawn, not stretched. The 6 x 10 font keeps the 1X letter shape (capitals 6 wide and 8 tall
// against 5 and 7, 7 px a letter); column k starts at x 10 + 69k, rows at 33 + 22k; canvas 844 x 683.
// Rules that carry over from 1X: a lamp is the capital height less 2 and centred on the capitals; a tick
// box is the capital height plus 2; the status lamp is the capital height; a value starts one whole letter
// step after its "NAME:". A control is 18 px and its 8 px capitals have 5 px above and 5 below.
inline constexpr Metrics metrics12x() {
    Metrics m;
    m.id = 1, m.name = "1.2X", m.font = &kFont6x10;
    m.W = 844, m.margin = 10, m.gap = 4, m.labelGap = 7, m.ctlH = 18, m.textDy = 5, m.tileW = 65, m.headH = 28;
    m.footPitch = 14, m.panelTextDx = 12, m.listRowH = 13, m.listPadTop = 2, m.listPadBottom = 1;
    m.titleIcon = 20, m.iconY = 4, m.titleY = 6, m.titleScale = 2;
    m.centrePad = 4, m.squeeze = 1, m.focusOut = 2, m.boxTextDx = 5, m.nameGap = 8;
    m.lampS = 6, m.lampDy = 6, m.lampTextDx = 10, m.radioPad = 14;
    m.tickS = 10, m.tickDy = 4, m.tickTextDx = 14, m.togglePad = 18, m.checkDx = 2, m.checkDy = 1;
    m.arrowW = 15, m.arrowDx = 4, m.pickerPad = 25;
    m.editPad = 10, m.editRoomPad = 12, m.caretDy = 2, m.caretH = 14;
    m.tileY0 = 6, m.tileLinePitch = 15, m.cornerIn = 2, m.cornerLen = 5, m.tLampW = 15, m.tLampH = 4, m.tLampUp = 10;
    m.pinGap = 4, m.pinS = 4, m.tileDither = 2, m.ditherOwn = true;
    m.listIn = 2, m.listRowPad = 18, m.listTextDy = 1, m.listMarkDx = 4, m.scrollW = 12, m.scrollIn = 2, m.thumbMin = 36;
    m.scrollT = 11;
    m.vfdIn = 3, m.vfdTop = 8, m.vfdDots = 20, m.vfdBottom = 68, m.readPitch = 15, m.modeLamp = 6, m.modeLampDy = 1;
    m.modeTextDx = 11, m.inCheckDx = 21, m.outCheckDx = 28, m.sentGap = 8;
    m.dotFont = &kFont5x9, m.dotW = 3, m.dotH = 4, m.dotPX = 4, m.dotPY = 5, m.dotCell = 22, m.dotCells = 22;
    m.statusLamp = 8;
    m.padKeyW = 32, m.padGap = 8;
    return finishMetrics(m);
}
// 1.5X: redrawn, not stretched. The 7 x 13 font keeps the 1X letter shape (capitals 7 wide and 10 tall,
// 9 px a letter); column k starts at x 13 + 89k, rows at 43 + 29k; canvas 1088 x 899. Every 1X number
// times one and a half, to the nearest pixel that keeps the grid. A control is 23 px, an odd number, so
// its 10 px capitals have 6 px above and 7 below (a spare pixel always goes below the text).
inline constexpr Metrics metrics15x() {
    Metrics m;
    m.id = 2, m.name = "1.5X", m.font = &kFont7x13;
    m.W = 1088, m.margin = 13, m.gap = 6, m.labelGap = 9, m.ctlH = 23, m.textDy = 6, m.tileW = 83, m.headH = 36;
    m.footPitch = 18, m.panelTextDx = 15, m.listRowH = 17, m.listPadTop = 3, m.listPadBottom = 2;
    m.titleIcon = 24, m.iconY = 6, m.titleY = 8, m.titleScale = 2;
    m.centrePad = 6, m.squeeze = 1, m.focusOut = 3, m.boxTextDx = 6, m.nameGap = 11;
    m.lampS = 8, m.lampDy = 7, m.lampTextDx = 13, m.radioPad = 19;
    m.tickS = 12, m.tickDy = 5, m.tickTextDx = 17, m.togglePad = 23, m.checkDx = 2, m.checkDy = 1;
    m.arrowW = 19, m.arrowDx = 6, m.pickerPad = 31;
    m.editPad = 12, m.editRoomPad = 15, m.caretDy = 3, m.caretH = 17;
    m.tileY0 = 7, m.tileLinePitch = 20, m.cornerIn = 3, m.cornerLen = 6, m.tLampW = 19, m.tLampH = 5, m.tLampUp = 12;
    m.pinGap = 5, m.pinS = 5, m.tileDither = 3, m.ditherOwn = true;
    m.listIn = 3, m.listRowPad = 24, m.listTextDy = 2, m.listMarkDx = 5, m.scrollW = 15, m.scrollIn = 3, m.thumbMin = 46;
    m.scrollT = 12;
    m.vfdIn = 4, m.vfdTop = 10, m.vfdDots = 28, m.vfdBottom = 90, m.readPitch = 20, m.modeLamp = 8, m.modeLampDy = 1;
    m.modeTextDx = 14, m.inCheckDx = 27, m.outCheckDx = 36, m.sentGap = 11;
    m.dotFont = &kFont5x9, m.dotW = 4, m.dotH = 5, m.dotPX = 5, m.dotPY = 6, m.dotCell = 27, m.dotCells = 22;
    m.statusLamp = 10;
    m.padKeyW = 38, m.padGap = 11;
    return finishMetrics(m);
}
inline constexpr int kMetricsCount = 3;
inline constexpr Metrics kMetrics[kMetricsCount] = {metrics1x(), metrics12x(), metrics15x()};

// The grid rules every size keeps (checked at compile time for every Metrics).
inline constexpr bool gridOk(const Metrics& m) {
    return m.W % 4 == 0 && m.padW % 4 == 0                                            // DWORD-aligned DIB rows
           && 12 * m.tileW + 11 * m.gap == m.contentW && 6 * m.cellW + 5 * m.gap == m.contentW  // tiles, cells fill
           && m.listPadTop + kListRows * m.listRowH + m.listPadBottom == m.listH      // Exception 9
           && m.padKeyPitch % 2 == 0                                                  // black keys on a whole pixel
           && m.dotCell >= m.dotFont->w * m.dotPX && m.dotW < m.dotPX && m.dotH < m.dotPY           // dot matrix
           && m.titleIcon + 2 * m.iconY == m.headH                                    // the icon is centred in the bar
           && m.lampS == m.font->cap - 2 && m.modeLamp == m.lampS && m.lampDy == m.textDy + 1  // lamps on the capitals
           && m.tickS == m.font->cap + 2 && m.tickDy == m.textDy - 1 && m.statusLamp == m.font->cap
           && m.nameGap == 2 * m.advance - m.font->w && m.sentGap == m.nameGap && m.padGap == m.nameGap  // one letter step
           && m.inCheckDx == 3 * m.advance && m.outCheckDx == 4 * m.advance           // on the character grid
           && m.vfdBottom == m.vfdTop + 4 * m.readPitch && m.tLampH == m.pinS
           && (m.tileW - 2 * m.tileDither) % 2 == 1                                   // a tile's grey: same left and right edge
           && m.ditherOwn == (m.id != 0)
           // Text sits centred by its capitals; where the room is odd the spare pixel goes below the text.
           && m.textDy == (m.ctlH - m.font->cap) / 2                                  // in a control
           && 2 * m.titleY + m.titleScale * m.font->cap == m.headH                    // the title in its bar
           && m.listTextDy == (m.listRowH - m.fontH) / 2                              // a list row holds the whole letter box
           && m.vfdTop == m.vfdIn + (m.vfdH - 2 * m.vfdIn - 4 * m.readPitch - m.font->cap) / 2  // five lines in the display
           && m.vfdDots == m.vfdTop + m.font->cap                                     // the big name between lines 1 and 5
                               + (m.vfdBottom - m.vfdTop - m.font->cap - ((m.dotFont->h - 1) * m.dotPY + m.dotH)) / 2
           && m.padDispH == m.vfdH && m.padContentW - 2 * m.panelTextDx >= kPadDotCells * m.dotCell  // the pad's display
           && m.tileLinePitch == m.readPitch                                          // one line pitch for stacked text
           && m.thumbMin == 2 * m.ctlH                                                 // a scroll bar's thumb: two controls at least
           && m.listRowPad == m.listIn + m.gap + m.scrollW                            // M78: one room right of every list's rows
           && (m.gap + m.scrollW - 1 - m.scrollT) % 2 == 0 && m.scrollT >= 9          // M78: the track centred in it
           && m.lampTextDx - m.lampS == m.tickTextDx - m.tickS                        // lamp and tick box: one gap to the text
           && m.lampTextDx + m.centrePad == m.radioPad && m.tickTextDx + m.centrePad == m.togglePad
           && m.arrowDx == 2 + (m.arrowW - 4 - m.font->w) / 2;                        // the arrow, centred on its button
}
static_assert(gridOk(kMetrics[0]), "1X grid");
static_assert(gridOk(kMetrics[1]), "1.2X grid");
static_assert(gridOk(kMetrics[2]), "1.5X grid");
// Layout B (presets in the title bar, the pedal-or-knob row in MENU > MIDI, no caption above the last
// chords, two foot lines) made every size three row pitches and one foot line shorter than layout D.
// Q206 A (the long names VOICING, EXTENSIONS and RANGE in two-cell pickers) added the FREE row: one pitch taller.
// STRUM release 1 (strum-plan.md 1.9) added the STRUM row: one pitch taller again (two with names above).
static_assert(kMetrics[1].H == 683 && kMetrics[1].HAbove == 815 && kMetrics[1].padW == 448 && kMetrics[1].padH == 347,
              "1.2X: canvas heights");
static_assert(kMetrics[2].H == 899 && kMetrics[2].HAbove == 1073 && kMetrics[2].padW == 548 && kMetrics[2].padH == 454,
              "1.5X: canvas heights");
static_assert(kMetrics[0].H == 590 && kMetrics[0].HAbove == 704 && kMetrics[0].padW == 372 && kMetrics[0].padH == 298,
              "1X window heights of the app's layout and variant F, and the play pad");
static_assert(kMetrics[0].rowStrum == 200 && kMetrics[1].rowStrum == 231 && kMetrics[2].rowStrum == 304,
              "the STRUM row's top at each size");
// Exception 5: one- and two-cell boxes are 114 and 232 px, even widths, while text is always odd, so
// centred text cannot be exactly centred. The rule: the spare pixel goes to the right of the text
// (drawCentred rounds the left gap down); tests/test_chords_gui.cpp checks right gap = left gap + 1.
static_assert(kMetrics[0].cellW % 2 == 0 && kMetrics[0].tileW % 2 && kMetrics[0].ctlH % 2 && kMetrics[0].tileH % 2,
              "1X cell parity as declared");

inline Metrics gM = kMetrics[0];  // the size being drawn
inline void useMetrics(int i) { gM = kMetrics[i < 0 || i >= kMetricsCount ? 0 : i]; }

inline const int& kW = gM.W;
inline const int& kMargin = gM.margin;
inline const int& kContentW = gM.contentW;
inline const int& kGap = gM.gap;
inline const int& kLabelGap = gM.labelGap;
inline const int& kCtlH = gM.ctlH;
inline const int& kTextDy = gM.textDy;
inline const int& kPitch = gM.pitch;
inline const int& kTileW = gM.tileW;
inline const int& kTileH = gM.tileH;
inline const int& kColW = gM.colW;
inline const int& kColPitch = gM.colPitch;
inline const int& kCellW = gM.cellW;
inline const int& kPanelTextDx = gM.panelTextDx;
inline const int& kHeadH = gM.headH;
inline const int& kFootPitch = gM.footPitch;
inline const int& kFontW = gM.fontW;
inline const int& kFontH = gM.fontH;
inline const int& kFontAdvance = gM.advance;
inline int colX(int k) { return kMargin + k * kColPitch; }     // 1X: 8 67 126 185 ... 657
inline int cellX(int k) { return colX(2 * k); }               // 1X: 8 126 244 362 480 598
inline int cellsW(int n) { return n * kCellW + (n - 1) * kGap; }  // 1X: 114, 232, 350, 704
inline int rowY(int k) { return gM.row0 + k * kPitch; }       // 1X: 29 + 19k
// Rows of the app's layout D (names inside the pickers, "KEY: C"), top to bottom: the y of each row's
// top edge, one row after another with no label rows. Variant F (names above, mockups only) adds a
// label row before each named row; buildLayout(false) places it and kHAbove is its height.
inline const int& kRowPorts = gM.rowPorts;                // 1X 29
inline const int& kRowStatus = gM.rowStatus;              // 48, slot
inline const int& kVfdY = gM.vfdY;                        // 67
inline const int& kVfdH = gM.vfdH;                        // 72 tall
inline const int& kRowKey = gM.rowKey;                    // 143
inline const int& kRowPlay = gM.rowPlay;                  // 162
inline const int& kRowMode = gM.rowMode;                  // 181: EXTENSIONS, RANGE, LEAD TO (cell 5 empty, Exception 21)
inline const int& kRowFree = gM.rowFree;                  // 200: FAMILY, SNAP TO KEY (cells 3-5 empty, Exception 22)
inline const int& kRowStrum = gM.rowStrum;                // 219: LENGTH, DIRECTION, RATE, STRUM
inline const int& kRowCaption = gM.rowCaption;            // 238, slot
inline const int& kTileY = gM.tileY;                      // 257
inline const int& kRowListTitle = gM.rowListTitle;        // 314, slot
inline const int& kListY = gM.listY;                      // 333
inline const int& kListH = gM.listH;                      // 148 tall: 13 rows of 11 px, 3 px top, 2 bottom
inline const int& kRowActions = gM.rowActions;            // 485: RESET NOTE ... PIN LAST, UNDO PIN, UNPIN ALL
inline const int& kRowTrail = gM.rowTrail;                // 504: LAST PLAYED: and the last five chords, newest left
inline const int& kRowMemActions = gM.rowMemActions;      // 523: the sketch header; ADD, PLAY PREVIOUS, PLAY NEXT, UNDO
inline const int& kRowMem = gM.rowMem;                    // 542: PAGE <, eight sketch cells, PAGE >, REDO SKETCH
inline const int& kRowFit = gM.rowFit;                    // 561: FITS NEXT: and five suggestions
inline const int& kFootY = gM.footY;                      // 580: two text lines on the foot pitch
inline const int& kFootValueX = gM.footValueX;            // 67: footer values after their labels
inline const int& kH = gM.H;                              // 609: the bottom margin is kMargin too
inline const int& kHAbove = gM.HAbove;                    // 723: variant F, six label rows more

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
    0x000000, 0x101215, 0x1f2227, 0x3a3f47, 0x0a0b0d, 0xd8dce0, 0xa8acb0, 0x5c1812,
    0xf0ece4, 0x050807, 0x102620, 0x2f9c84, 0x72f2d2, 0xf0a032, 0x58d068, 0xff4a36,
};
// Light: warm grey panel, navy title bar, green reflective LCD, orange accent.
inline constexpr uint32_t kPaletteLight[16] = {
    0x141414, 0xb4b0a4, 0xc9c4b6, 0xeae6da, 0x7a766a, 0x18181a, 0x45423b, 0x24306a,
    0xf2eee2, 0xa8b86a, 0x98a85e, 0x3c4621, 0x1c2410, 0xb44817, 0x287933, 0xb82418,
};
// Candidate C: original 16 roles remain unchanged.
inline constexpr unsigned kPaletteCount=33;
inline constexpr uint8_t R_SKETCH_PICKER=31, R_PIN_ACCENT=32;
inline constexpr auto makePalette(bool light) {
    std::array<uint32_t,kPaletteCount> p{};
    for(unsigned i=0;i<16;++i)p[i]=light?kPaletteLight[i]:kPaletteDark[i];
    const uint32_t dark[]={0x203F51,0x2B4050,0x172B3B,0x4A381F,0x4D3A25,0x281C10,0x315343,0x45654F,0x1C3025,0x673431,0x81504A,0x391B1A,0x493651,0x5F4A68,0x2B2032,0x2C4036,0xC0A3D8};
    const uint32_t lit[]={0x91B6CB,0xB8D2E3,0x5E859A,0xD5B67E,0xE7CEA0,0x987842,0x9CBFAE,0xC5DBCA,0x658C78,0xD79A93,0xEAC1B9,0x9D5E57,0xB6A3C7,0xDACBE5,0x847194,0xC5DBCA,0x533366};
    for(unsigned i=16;i<kPaletteCount;++i)p[i]=light?lit[i-16]:dark[i-16];
    return p;
}
inline constexpr auto kFullDark=makePalette(false), kFullLight=makePalette(true);
inline const uint32_t* palette(bool light) { return light ? kFullLight.data() : kFullDark.data(); }

// ---- canvas --------------------------------------------------------------------------------------

// Where each piece of text starts, for the grid test (tests/test_chords_gui.cpp checkText).
struct TextMark {
    int x = 0, y = 0;
    std::string s;
    bool centred = false;
};
struct Canvas {
    int w, h;
    std::vector<uint8_t> px;
    std::vector<TextMark>* marks = nullptr;  // set by the test only
    void mark(int x, int y, const std::string& s, bool centred) const {
        if (marks && !s.empty()) marks->push_back(TextMark{x, y, s, centred});
    }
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
    // The grey of something unavailable: a checkerboard of single canvas pixels, c0 and c1 changing at every
    // pixel across and down. It is drawn afresh at each drawn size, never copied from another size. With
    // gM.ditherOwn the corner pixel of the box is always c0.
    void dither(Rect a, uint8_t c0, uint8_t c1) {
        const int phase = gM.ditherOwn ? a.x + a.y : 0;
        for (int y = a.y; y < a.y + a.h; ++y)
            for (int x = a.x; x < a.x + a.w; ++x) set(x, y, ((x + y - phase) & 1) ? c1 : c0);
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
    g.reserve(s.size());  // UTF-8 bytes are an upper bound; avoid repeated growth while decoding text.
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

// The width of n letters: n steps less the empty space after the last one (1 px at 1X, 2 px at 1.2X and 1.5X).
inline int kFontSpace() { return kFontAdvance - gM.font->w; }
inline int glyphsW(size_t n, int scale = 1) { return n ? (static_cast<int>(n) * kFontAdvance - kFontSpace()) * scale : 0; }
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
    const FontData& f = *gM.font;
    const uint8_t* rows = f.rows + (code - kFontFirst) * f.h;
    // The common 1x glyph is entirely inside the canvas: clip once, write pixels directly.
    if (scale == 1 && x >= 0 && y >= 0 && x <= c.w - f.w && y <= c.h - f.h) {

        for (int r = 0; r < f.h; ++r) {
            uint8_t* row = c.px.data() + static_cast<size_t>(y + r) * c.w + x;
            const unsigned mask = rows[r];
            for (int b = 0; b < f.w; ++b)
                if (mask & ((1u << (f.w - 1)) >> b)) row[b] = col;

        }
        return;
    }
    for (int r = 0; r < f.h; ++r)
        for (int b = 0; b < f.w; ++b)
            if (rows[r] & ((1 << (f.w - 1)) >> b)) c.fill(Rect{x + b * scale, y + r * scale, scale, scale}, col);
}

// Most GUI strings are short. Decode them into caller-local storage so painting does not
// allocate and grow a vector for each label. Keep the vector fallback for unusually long text.
inline bool glyphsInto(const std::string& s, int* out, size_t capacity, size_t& count) {
    count = 0;
    size_t i = 0;
    while (i < s.size()) {
        if (count == capacity) return false;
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
        out[count++] = glyphFor(cp);
    }
    return true;
}
inline size_t fittedGlyphCount(size_t count, int maxW, int scale, bool& ellipsis) {
    ellipsis = false;
    if (maxW < 0 || glyphsW(count, scale) <= maxW) return count;
    while (count > 0 && glyphsW(count + 3, scale) > maxW) --count;
    if (glyphsW(count + 3, scale) <= maxW) { ellipsis = true; return count + 3; }
    return count;
}

// Returns the width drawn.
inline int drawText(Canvas& c, int x, int y, const std::string& s, uint8_t col, int maxW = -1, int scale = 1) {
    std::array<int, 256> glyphBuffer;
    size_t count = 0;
    if (!glyphsInto(s, glyphBuffer.data(), glyphBuffer.size(), count)) {
        const std::vector<int> g = fitGlyphs(glyphs(s), maxW, scale);
        c.mark(x, y, s, false);
        for (size_t i = 0; i < g.size(); ++i) drawGlyph(c, x + static_cast<int>(i) * kFontAdvance * scale, y, g[i], col, scale);
        return glyphsW(g.size(), scale);
    }
    bool ellipsis = false;
    const size_t shown = fittedGlyphCount(count, maxW, scale, ellipsis);
    if (ellipsis) for (size_t i = shown - 3; i < shown; ++i) glyphBuffer[i] = '.';
    c.mark(x, y, s, false);
    for (size_t i = 0; i < shown; ++i) drawGlyph(c, x + static_cast<int>(i) * kFontAdvance * scale, y, glyphBuffer[i], col, scale);
    return glyphsW(shown, scale);
}
inline int drawTextColon(Canvas& c, int x, int y, const std::string& s, uint8_t col) {
    if (c.marks) return drawText(c, x, y, s + ":", col);
    const int width = drawText(c, x, y, s, col);
    drawGlyph(c, x + width + (s.empty() ? 0 : kFontSpace()), y, glyphFor(':'), col);
    return width + kFontAdvance - (s.empty() ? kFontSpace() : 0);
}
// A font of even width has no middle column, so its letters with a centre stem (I, T, Y, 1 and the like)
// are the odd-width letter drawn in the first w - 1 columns, and the last column stays empty. That empty
// column is not part of the letter: where such a letter ends a centred label it is left out of the
// width of the label, so the label sits as it does at 1X. 0 at 1X and 1.5X (odd widths), and for a space.
inline int spareColumn(int code) {
    const FontData& f = *gM.font;
    if (f.w % 2 || code < kFontFirst || code > kFontLast) return 0;
    unsigned all = 0;
    for (int r = 0; r < f.h; ++r) all |= f.rows[(code - kFontFirst) * f.h + r];
    return all && !(all & 1u) ? 1 : 0;
}
inline int spareColumn(const std::vector<int>& g) { return g.empty() ? 0 : spareColumn(g.back()); }
// The width a label is centred by.
inline int labelW(const std::string& s) {
    std::array<int, 256> g;
    size_t count = 0;
    if (!glyphsInto(s, g.data(), g.size(), count)) {
        const std::vector<int> fallback = glyphs(s);
        return glyphsW(fallback.size()) - spareColumn(fallback);
    }
    return glyphsW(count) - (count ? spareColumn(g[count - 1]) : 0);
}

// Exception 5: in an even-width box the spare pixel goes to the right of the text (the left gap rounds down).
// Returns the x of the first letter.
inline int drawCentred(Canvas& c, Rect r, int y, const std::string& s, uint8_t col) {
    std::array<int, 256> glyphBuffer;
    size_t count = 0;
    if (!glyphsInto(s, glyphBuffer.data(), glyphBuffer.size(), count)) {
        const std::vector<int> g = fitGlyphs(glyphs(s), r.w - gM.centrePad);
        const int x = r.x + (r.w - (glyphsW(g.size()) - spareColumn(g))) / 2;
        c.mark(x, y, s, true);
        for (size_t i = 0; i < g.size(); ++i) drawGlyph(c, x + static_cast<int>(i) * kFontAdvance, y, g[i], col);
        return x;
    }
    bool ellipsis = false;
    const size_t shown = fittedGlyphCount(count, r.w - gM.centrePad, 1, ellipsis);
    if (ellipsis) for (size_t i = shown - 3; i < shown; ++i) glyphBuffer[i] = '.';
    const int x = r.x + (r.w - (glyphsW(shown) - (shown ? spareColumn(glyphBuffer[shown - 1]) : 0))) / 2;
    c.mark(x, y, s, true);
    for (size_t i = 0; i < shown; ++i) drawGlyph(c, x + static_cast<int>(i) * kFontAdvance, y, glyphBuffer[i], col);
    return x;
}

// Like drawCentred, but text one glyph too long for the box is drawn with the letters 1 px closer
// (tile chord names such as "C#maj9#11" fit a 55 px tile that way). Still too long: cut with "...".
inline int squeezedW(size_t n) { return n ? static_cast<int>(n) * (kFontAdvance - gM.squeeze) - kFontSpace() : 0; }
inline std::string compactTileChordName(const std::string& s) {
    std::string out=s;
    const size_t at=out.find("6/9#11full");
    if (at!=std::string::npos) out.replace(at,10,"6/9#11+");
    return out;
}
inline int drawCentredSqueezed(Canvas& c, Rect r, int y, const std::string& s, uint8_t col) {
    const std::string shown=compactTileChordName(s);
    std::array<int, 256> glyphBuffer;
    size_t count = 0;
    if (!glyphsInto(shown, glyphBuffer.data(), glyphBuffer.size(), count)) {
        const std::vector<int> all = glyphs(shown);
        if (glyphsW(all.size()) <= r.w - gM.centrePad || squeezedW(all.size()) > r.w - gM.centrePad)
            return drawCentred(c, r, y, shown, col);
        const int x = r.x + (r.w - (squeezedW(all.size()) - spareColumn(all))) / 2;
        c.mark(x, y, shown, true);
        for (size_t i = 0; i < all.size(); ++i) drawGlyph(c, x + static_cast<int>(i) * (kFontAdvance - gM.squeeze), y, all[i], col);
        return x;
    }
    if (glyphsW(count) <= r.w - gM.centrePad || squeezedW(count) > r.w - gM.centrePad)
        return drawCentred(c, r, y, shown, col);
    const int x = r.x + (r.w - (squeezedW(count) - (count ? spareColumn(glyphBuffer[count - 1]) : 0))) / 2;
    c.mark(x, y, shown, true);
    for (size_t i = 0; i < count; ++i) drawGlyph(c, x + static_cast<int>(i) * (kFontAdvance - gM.squeeze), y, glyphBuffer[i], col);
    return x;
}

// A button's label. An "on" button (sunken) also shows an ACCENT lamp, the lamp, a gap and the label
// centred together like a radio's; the label keeps the normal text colour (orange letters on the face
// were too faint in the light theme). When the label and the lamp do not fit side by side, the lamp is
// left out and the sunken face alone shows "on" (a chord name is never cut to make room for the lamp).
// dy is the 1 px press offset of the label; the lamp stays put, as on a radio.
inline void drawButtonLabel(Canvas& c, Rect r, int dy, const std::string& s, uint8_t col, bool on, bool squeeze) {
    const int y = r.y + kTextDy + dy;
    std::array<int, 256> glyphBuffer;
    size_t count = 0;
    if (!glyphsInto(s, glyphBuffer.data(), glyphBuffer.size(), count)) {
        const std::vector<int> g = glyphs(s);
        count = g.size();
        const int w = squeeze && glyphsW(count) > r.w - gM.lampTextDx - gM.centrePad ? squeezedW(count) : glyphsW(count);
        const bool lamp = on && w <= r.w - gM.lampTextDx - gM.centrePad;
        const Rect t = lamp ? Rect{r.x + gM.lampTextDx + dy, r.y, r.w - gM.lampTextDx, r.h} : Rect{r.x + dy, r.y, r.w, r.h};
        const int x = squeeze ? drawCentredSqueezed(c, t, y, s, col) : drawCentred(c, t, y, s, col);
        if (lamp) c.fill(Rect{x - dy - gM.lampTextDx, r.y + gM.lampDy, gM.lampS, gM.lampS}, R_ACCENT);
        return;
    }
    const int w = squeeze && glyphsW(count) > r.w - gM.lampTextDx - gM.centrePad ? squeezedW(count) : glyphsW(count);
    const bool lamp = on && w <= r.w - gM.lampTextDx - gM.centrePad;
    const Rect t = lamp ? Rect{r.x + gM.lampTextDx + dy, r.y, r.w - gM.lampTextDx, r.h} : Rect{r.x + dy, r.y, r.w, r.h};
    const int x = squeeze ? drawCentredSqueezed(c, t, y, s, col) : drawCentred(c, t, y, s, col);
    if (lamp) c.fill(Rect{x - dy - gM.lampTextDx, r.y + gM.lampDy, gM.lampS, gM.lampS}, R_ACCENT);
}

inline std::string upper(std::string s) {
    for (char& ch : s)
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    return s;
}

// Whether a word is written like a chord name ("Am7", "Cmaj7/E", "F#m7b5", "Gsus4"): a root A-G, an optional
// sharp or flat, then only chord marks. Used so runtime text can be all capitals except chord names (Q154).
inline bool chordWord(const std::string& w) {
    if (w.empty() || w[0] < 'A' || w[0] > 'G') return false;
    size_t i = 1;
    // A spelled note may carry one sharp or flat, a double flat "bb" or a double sharp "x" (E#, Cb, Fx).
    auto accidental = [&w](size_t& k) {
        if (k < w.size() && w[k] == 'x') { ++k; return; }
        for (int n = 0; n < 2 && k < w.size() && (w[k] == '#' || w[k] == 'b'); ++n) ++k;
    };
    accidental(i);
    static const char* const kMarks[] = {"maj", "min", "dim", "aug", "sus", "add", "alt", "quartal", "m"};
    while (i < w.size()) {
        const char ch = w[i];
        if ((ch >= '0' && ch <= '9') || ch == '#' || ch == 'b' || ch == '+' || ch == '-' || ch == '(' || ch == ')' ||
            ch == ',') { ++i; continue; }
        if (ch == '/' && i + 1 < w.size() && w[i + 1] >= 'A' && w[i + 1] <= 'G') {
            i += 2;
            accidental(i);
            continue;
        }
        bool took = false;
        for (const char* m : kMarks) {
            const size_t n = std::char_traits<char>::length(m);
            if (w.compare(i, n, m) == 0) { i += n; took = true; break; }
        }
        if (!took) return false;
    }
    return true;
}
// All capitals, except words written like chord names, which keep their case (Q154, audit item 5).
inline std::string capsKeepChords(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        if (s[i] == ' ') { out += ' '; ++i; continue; }
        size_t j = s.find(' ', i);
        if (j == std::string::npos) j = s.size();
        const std::string word = s.substr(i, j - i);
        size_t a = 0, b = word.size();
        while (a < b && (word[a] == '(' || word[a] == '"' || word[a] == '\'')) ++a;
        while (b > a && std::strchr(",.:;)\"'", word[b - 1])) --b;
        if (b - a >= 3 && word.compare(b - 2, 2, "'s") == 0) b -= 2;  // "Bb's list"
        const std::string core = word.substr(a, b - a);
        out += chordWord(core) ? upper(word.substr(0, a)) + core + upper(word.substr(b)) : upper(word);
        i = j;
    }
    return out;
}

// Vacuum-fluorescent display text: each font pixel is a dot (1X: 2x3 on a 3x4 pitch, 18 px per character,
// 36 px tall). Every dot of every cell is drawn, unlit ones in DISP_OFF, like a real dot-matrix tube.
inline const int& kDotCell = gM.dotCell;
inline void drawDots(Canvas& c, int x, int y, const std::string& s, int cells) {
    std::array<int, 256> glyphBuffer;
    size_t count = 0;
    if (!glyphsInto(s, glyphBuffer.data(), glyphBuffer.size(), count)) {
        const std::vector<int> g = fitGlyphs(glyphs(s), glyphsW(static_cast<size_t>(cells)));
        c.mark(x, y, s, false);
        for (int i = 0; i < cells; ++i) {
            const int code = i < static_cast<int>(g.size()) ? g[static_cast<size_t>(i)] : ' ';
            const FontData& f = *gM.dotFont;
            const uint8_t* rows = f.rows + (code - kFontFirst) * f.h;
            for (int r = 0; r < f.h; ++r)
                for (int b = 0; b < f.w; ++b)
                    c.fill(Rect{x + i * kDotCell + b * gM.dotPX, y + r * gM.dotPY, gM.dotW, gM.dotH},
                           (rows[r] & ((1 << (f.w - 1)) >> b)) ? R_DISP_ON : R_DISP_OFF);
        }
        return;
    }
    bool ellipsis = false;
    const size_t shown = fittedGlyphCount(count, glyphsW(static_cast<size_t>(cells)), 1, ellipsis);
    if (ellipsis) for (size_t i = shown - 3; i < shown; ++i) glyphBuffer[i] = '.';
    c.mark(x, y, s, false);
    for (int i = 0; i < cells; ++i) {
        const int code = i < static_cast<int>(shown) ? glyphBuffer[static_cast<size_t>(i)] : ' ';
        const FontData& f = *gM.dotFont;
        const uint8_t* rows = f.rows + (code - kFontFirst) * f.h;
        for (int r = 0; r < f.h; ++r)
            for (int b = 0; b < f.w; ++b)
                c.fill(Rect{x + i * kDotCell + b * gM.dotPX, y + r * gM.dotPY, gM.dotW, gM.dotH},
                       (rows[r] & ((1 << (f.w - 1)) >> b)) ? R_DISP_ON : R_DISP_OFF);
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
// mode: 0 OFF, 1 SMART, 2 FREE. size: the grid used (16, 20, 24 or 32; 20 and 24 are the title-bar grids of
// 1.2X and 1.5X, the 16 px drawing enlarged by hand); scale: whole-number enlargement.
inline void drawIcon(Canvas& c, int x, int y, int mode, int size, int scale = 1, uint8_t offset = 0) {
    for (int r = 0; r < size; ++r) {
        const char* row = size == 16 ? kIcon16[mode][r] : size == 20 ? kIcon20[mode][r] : size == 24 ? kIcon24[mode][r] : kIcon32[mode][r];
        for (int k = 0; k < size; ++k) {
            const uint8_t role = iconRole(row[k]);
            if (role != 255) c.fill(Rect{x + k * scale, y + r * scale, scale, scale}, static_cast<uint8_t>(role + offset));
        }
    }
}

// ---- controls ------------------------------------------------------------------------------------
// In reading order, row by row: Tab follows this order. Exception 13: the order follows the new rows,
// so MENU (the title bar) comes first, LEAD TO ends the SMART row, FAMILY and SNAP TO KEY are in the FREE row
// under it (Q206 A), and the STRUM row (LENGTH, DIRECTION, RATE, STRUM; M109) comes under that (strum-plan.md 1.9).
// Up and Down skip a row that the mode greys out (the FREE row in SMART, the SMART row in FREE).
// Layout B: the presets sit in the title bar and the pedal-or-knob row in MENU > MIDI > MIDI CC.
// Their controls stay here, hidden (visible = false: never drawn on the canvas), so the drop-down and the
// panel act through the same ids.
enum Ctl : int {
    C_LOGO, C_PRESET, C_MENU,                                    // title bar: logo, PRESET: <NAME>, MENU
    C_PRESET_NAME, C_SAVE, C_DELETE,                             // in the PRESET drop-down only
    C_INPUT, C_OUTPUT, C_NEVER_SEND,                             // ports
    C_KEY, C_SCALE, C_OFF, C_SMART, C_FREE, C_SKETCH_MODE,                      // key row
    C_VOICING, C_LAYOUT,                        // play row
    C_COLOUR, C_RANGE, C_TARGET,                                 // SMART row (cell 5 empty, Exception 21)
    C_FAMILY, C_SNAP, C_BASS, C_LATCH, C_HUMANIZE,                                            // FREE row (cells 3-5 empty, Exception 22)
    C_STRUM_LENGTH, C_STRUM_DIR, C_STRUM_RATE, C_SYNC, C_STRUM,  // STRUM row (M109: the switch beside RATE;
                                                                 // C_SYNC: SYNC TO TEMPO, M132, interim place)
    C_TILE0, C_LIST = C_TILE0 + 12,                              // tiles, chord list
    C_RESET_NOTE, C_RESET_ALL, C_PANIC, C_KEEP, C_UNDO, C_CLEAR_PINS,  // actions
    C_TRAIL0, C_LEARN_FOR = C_TRAIL0 + 5,                        // LAST PLAYED; what LEARN / CLEAR act on
    C_LEARN, C_CLEAR,                                            // MENU > MIDI > MIDI CC only
    C_SKETCH,                                                    // the sketch header: where it stands (text, not a box)
    C_STORE, C_MEM_PREV, C_MEM_NEXT, C_MEM_UNDO,                 // ADD TO SKETCH, PLAY PREVIOUS, PLAY NEXT, UNDO
    C_MEM_LEFT, C_MEM0, C_MEM_RIGHT = C_MEM0 + 8, C_MEM_REDO,    // PAGE <, eight cells, PAGE >, REDO SKETCH
    C_FIT0, C_BANK_TAB = C_FIT0 + 5, C_SKETCH_TAB, C_BANK_SAVE, C_BANK_APPEND, C_BANK_INFO,
    C_BANK_LEFT, C_BANK0, C_BANK_RIGHT = C_BANK0 + 8, C_COUNT
};
inline constexpr int kTrailCells = 5;  // LAST PLAYED: the last five chords, cells 1-5
inline constexpr int kMemCells = 8;    // one row of the sketch; PAGE < and PAGE > page through the rest
inline constexpr int kFitCells = 5;    // FITS NEXT: the best five by rankNext, cells 1-5
// Controls that live off the canvas: in the PRESET drop-down or the MIDI CC panel.
inline constexpr bool offCanvas(int id) {
    return id == C_PRESET_NAME || id == C_SAVE || id == C_DELETE || id == C_LEARN_FOR || id == C_LEARN || id == C_CLEAR;
}
enum class Kind : uint8_t { Button, Toggle, Radio, Picker, Tile, List, Logo, Edit };

struct Control {
    int id = C_LOGO;
    Kind kind = Kind::Button;
    Rect r;
    std::string label, value;
    bool enabled = true, on = false, focusable = true;
    bool visible = true;  // false: off the canvas; never drawn, hit or focused
    bool alignedTick = false; // performance grid: common checkbox and label anchors
};

// ZOOM sizes, smallest first. Every size shows the picture pixel for pixel, never smoothed or stretched.
// 1X, 1.2X and 1.5X are each drawn in their own numbers (kZoomMetrics: which of kMetrics), one canvas pixel
// to one screen pixel; 2X, 3X and 4X copy each pixel of the 1X drawing to a 2x2, 3x3 or 4x4 block of the
// screen (kZoomMult: screen pixels per canvas pixel). Exception 12: from 2X up the window is taller than a
// 1080p screen less its taskbar. Every size can always be picked without a warning, and the title bar stays on screen.
// kZoomScale10: the size in tenths of 1X, used to read an old in-between word (1.1, 1.3) as the nearest size.
inline constexpr int kZoomCount = 6;
inline constexpr const char* kZoomNames[kZoomCount] = {"1X", "1.2X", "1.5X", "2X", "3X", "4X"};
inline constexpr const char* kZoomWords[kZoomCount] = {"1", "1.2", "1.5", "2", "3", "4"};
inline constexpr int kZoomMetrics[kZoomCount] = {0, 1, 2, 0, 0, 0};
inline constexpr int kZoomMult[kZoomCount] = {1, 1, 1, 2, 3, 4};
inline constexpr int kZoomScale10[kZoomCount] = {10, 12, 15, 20, 30, 40};
inline constexpr const char* kZoomWordList = "1|1.2|1.5|2|3|4";  // for the settings file's comment line
inline constexpr int kZoomDefault = kZoomCount - 1;  // the biggest; the app steps down to the biggest size that fits
inline constexpr int zoomIndex(int z) { return z < 0 || z >= kZoomCount ? kZoomDefault : z; }
// The window's picture at a ZOOM size, in screen pixels: the main window and the play pad.
inline constexpr int zoomW(int z) { return kMetrics[kZoomMetrics[zoomIndex(z)]].W * kZoomMult[zoomIndex(z)]; }
inline constexpr int zoomH(int z) { return kMetrics[kZoomMetrics[zoomIndex(z)]].H * kZoomMult[zoomIndex(z)]; }
inline constexpr int zoomPadW(int z) { return kMetrics[kZoomMetrics[zoomIndex(z)]].padW * kZoomMult[zoomIndex(z)]; }
inline constexpr int zoomPadH(int z) { return kMetrics[kZoomMetrics[zoomIndex(z)]].padH * kZoomMult[zoomIndex(z)]; }
// Each size is bigger than the one before in every direction, so "the biggest that fits" is one walk down.
constexpr bool zoomsGrow() {
    for (int z = 1; z < kZoomCount; ++z)
        if (zoomW(z) <= zoomW(z - 1) || zoomH(z) <= zoomH(z - 1) || zoomPadW(z) <= zoomPadW(z - 1) ||
            zoomPadH(z) <= zoomPadH(z - 1) || kZoomScale10[z] <= kZoomScale10[z - 1])
            return false;
    return true;
}
static_assert(zoomsGrow(), "ZOOM sizes, smallest first");

// A zoom= word from the settings file: one of kZoomWords, or an old in-between size such as 1.3, read as the
// nearest size (a tie goes to the smaller one, which fits more screens). Anything else gives `fallback`.
inline int zoomFromWord(const std::string& w, int fallback) {
    for (int z = 0; z < kZoomCount; ++z)
        if (w == kZoomWords[z]) return z;
    int whole = 0, tenth = 0, digits = 0;
    size_t i = 0;
    for (; i < w.size() && w[i] >= '0' && w[i] <= '9' && digits < 2; ++i, ++digits) whole = whole * 10 + (w[i] - '0');
    if (digits == 0) return fallback;
    if (i < w.size() && w[i] == '.') {
        if (i + 2 != w.size() || w[i + 1] < '0' || w[i + 1] > '9') return fallback;
        tenth = w[i + 1] - '0';
    } else if (i != w.size()) {
        return fallback;
    }
    const int t = whole * 10 + tenth;
    if (t < 10 || t > 2 * kZoomScale10[kZoomCount - 1]) return fallback;
    int best = 0;
    for (int z = 1; z < kZoomCount; ++z) {
        const int d = kZoomScale10[z] - t, b = kZoomScale10[best] - t;
        if ((d < 0 ? -d : d) < (b < 0 ? -b : b)) best = z;
    }
    return best;
}

// The ZOOM size after `z`: the next bigger one that fits, or 1X when none does. fits(i) says whether size i fits.
template <class Fits>
inline int nextZoom(int z, Fits fits) {
    for (int n = zoomIndex(z) + 1; n < kZoomCount; ++n)
        if (fits(n)) return n;
    return 0;
}

// Everything the window shows. The app fills it from the router (fillFromRouter) plus its own port state.
struct View {
    bool manualIsNote = false;
    std::string manualChord;  // OFF: the notes actually held on the keyboard channel
    bool light = false;
    bool controlColours = false;
    int zoom = kZoomDefault;  // index into kZoomNames
    bool remember = true;      // MENU > Remember settings: load the settings file at start, save it on close
    bool trayOnClose = false;  // MENU > X HIDES TO TRAY: the close button hides to the tray
    bool playPad = false;      // MENU > PLAY PAD: the play pad window is open
    bool anywhere = false;     // the play pad's KEYS: ALL WINDOWS: the note rows play in every window (PlayAnywhere.h)
    int anywhereKey = 0;       // MENU > SWITCH KEY: index into mpk225::kAnywhereToggles
    bool startup = false;      // MENU > OPEN LEIA ON STARTUP: Leia starts in the tray when Windows starts
    int keysChannel = 0, sendChannel = 16, bassChannel = 16;  // MENU > MIDI: 0-15 = channel 1-16; 16 = ANY / SAME
    // The router holds a tuning table (a tuned preset or a loaded .scl), so MENU > MIDI > SAVE .SCL is not greyed.
    bool tuningAny = false;
    // MENU > MIDI > CLOCK IN (the port name or NONE) and TEMPO ("120 BPM"; the clock's tempo while it runs).
    // clockText: the display's readout ("CLOCK 120.0 BPM", "CLOCK STOPPED", "CLOCK --", "CLOCK X"; empty while
    // CLOCK IN is NONE), bright while clockRunning (strum-plan.md 2.5). Any CLOCK IN port greys TEMPO and TAP (M136).
    // syncTempo: the main window's SYNC TO TEMPO switch (M132).
    std::string clockIn = "NONE", tempo = "120 BPM", clockText;
    bool clockRunning = false, syncTempo = false;
    int mode = 1;  // 0 OFF, 1 SMART, 2 FREE
    std::string input, output, status;
    bool statusOk = true, inOk = true, outOk = true;
    std::string tonic, scale, layout, layoutShort, colour, range, voicing, family, target;
    std::string keyText;  // the home note as the scale spells it (C# major reads Db), for the KEY readout
    bool chromaticScale = false;  // SCALE Chromatic: RANGE, LEAD TO and KEYS change nothing, so they are grey
    bool snap = false, bass = false, latch = false, strum = false, humanize = false;
    // The STRUM row's values as their lists say them: "VELOCITY" or "20 MS", "UP: LOW TO HIGH", "ONE STEP".
    std::string strumRate = "VELOCITY", strumDir = "UP: LOW TO HIGH", strumLength = "RING";
    Tile tiles[12];
    // Derived music labels depend only on these semantic settings, not on
    // held notes, output activity, the trail or the timer's refresh rate.
    std::array<unsigned,22> harmonyKey{};
    bool harmonyKeyValid = false;
    int harmonyRowsPc = -1;
    int selKey = 0, tonicPc = 0;
    bool held[12]{};
    bool playing = false;
    bool outputPitchesKnown = false;
    std::vector<std::string> outputPitches;
    std::string sent;  // notes of the last chord sent, when it came from the chosen note: "C3 E3 G3"
    std::string listTitle;
    std::vector<Row> rows;
    int listTop = 0, listCursor = -1;
    // knobShort: the MIDI readout and knobText the FOCUS line, both for the target LEARN and CLEAR act on.
    std::string lastLine, knobText, knobShort;
    bool learning = false;
    int learnTarget = 0;  // LearnTarget: 0 CHORD SELECT, 1 PIN LAST, 2 UNDO PIN, 3 ADD TO SKETCH ... 7 PAGE >
    // The Trail row, newest left: the cell text ("C4 Am7"), the FOCUS text ("C4 plays Am7: A3 C4 E4"),
    // whether there is a chord in the cell and whether its key is pinned to exactly that chord.
    std::string trail[kTrailCells], trailFull[kTrailCells], assignKeyTarget, lastCaptureLabel;
    bool trailSet[kTrailCells]{}, trailOn[kTrailCells]{};
    std::string pinned;      // "PINNED: C4 Am7, G3 Em" or "NO KEY IS PINNED"
    bool tilePinLabel[12]{}; // name matches the pin on the exact last-played key
    bool tilePinned[12]{};   // the key last played on this tile's note is pinned (exactly that key)
    std::string tilePins[12];  // this note's pinned keys, for the HINT line: "PINNED: C4 Am7, C5 G"
    bool canKeep = false, canUndo = false, anyPinned = false, clearPinsArmed = false;
    // undoLoad: the newest change is a preset load, so the PRESET drop-down's UNDO PRESET LOAD row is on and
    // puts back the chords from before it (the app sets it). UNDO PIN only ever undoes pins (bug 8).
    bool undoLoad = false;
    // protectInput: the NEVER SEND TO THE INPUT KEYBOARD tick box. labelsInside is the app's
    // layout D of design/chords-gui/DESIGN.md, names inside the pickers ("KEY: C"), 583 px tall; false
    // draws variant F (names above the boxes, 678 px tall), kept for comparison images only.
    bool protectInput = true, labelsInside = true;
    // Presets: the one last loaded or saved, the name typed in the PRESET panel's NAME box, whether that name
    // is usable and already saved (SAVE PRESET then reads REPLACE PRESET), whether SAVE waits for its second
    // press over a saved name (CONFIRM REPLACE), and whether DELETE PRESET waits for its second press (CONFIRM
    // DELETE). popupHint: what the open PRESET panel puts on the HINT line (empty: the usual hint).
    std::string preset, presetName, popupHint;
    bool presetNameOk = false, presetExists = false, deleteArmed = false, replaceArmed = false;
    // Chord memory (docs/CHORD_MEMORY_STAGES_2_4.md): the eight cells of the page in view (cell text,
    // HINT text, filled, the current item), the header's readout of where the sketch stands, what the
    // buttons can do, MENU > SKETCH: WRAP AT THE ENDS, and the FITS NEXT cells (text, HINT text, filled).
    std::string mem[kMemCells], memFull[kMemCells], memState;
    std::string sketchKeyRange, sketchKeySequence, sketchSound = "--", sketchStatus;
    bool memSet[kMemCells]{}, memOn[kMemCells]{};
    bool memCanLeft = false, memCanRight = false, memCanStore = false, memCanStep = false, memCanUndo = false,
         memCanRedo = false, memWrap = true, memAny = false, memGlobalHistory = false;
    bool bankAvailable=false, bankView=false, bankCanSave=false, bankCanAppend=false;
    unsigned bankPage=0, bankPages=1, bankCount=0, sketchCount=0, sketchPage=0, sketchPages=1;
    uint32_t bankSelected=0, bankId[kMemCells]{};
    MemoryItem bankItem[kMemCells]{};
    std::string bankLabel[kMemCells], bankFull[kMemCells];
    unsigned bankKeys[kMemCells]{}, bankSteps[kMemCells]{};
    uint64_t bankRevision=0; unsigned bankCachedPage=~0u,bankCachedMiddleC=~0u;
    std::string fit[kFitCells], fitFull[kFitCells];
    bool fitSet[kFitCells]{};
    MemoryItem fitItem[kFitCells]{};  // what a FITS NEXT cell plays (and ADD TO SKETCH then adds)
    // With no suggestion at all, the row's six (disabled) cells are drawn as this dim line instead.
    std::string fitEmpty = "PLAY A CHORD TO SEE SUGGESTIONS";
    // What FITS NEXT ranks from: whichever happened last, a chord played or a saved item chosen.
    bool fitFromItem = false;
    int fitSeenCursor = -1;
    unsigned fitSeenPlayed = 0;
    MemoryItem fitPlayed{};  // the last chord really played (not only heard), what the row ranks from
    bool fitHasPlayed = false;
    // A harmony-context change or new source is the only reason to re-rank.
    // Idle refresh and pointer movement never run the expanded candidate search.
    bool fitCacheValid=false;
    uint32_t fitCachedContext=0;
    unsigned fitCachedMiddleC=0,fitCachedVelocity=0;
    MemoryItem fitCachedPrev{};
    int focus = C_SMART, pressed = -1;
    int hover = -1;  // the control under the mouse: the HINT line follows it, else the focus
    // M102, the Windows rule: the focus ring and the chord list's cursor band show only once a key that
    // moves or uses the focus is pressed (Tab, the arrows, Enter, Space ...). A click moves the focus but
    // hides them until the next such key; the window starts with them hidden.
    bool focusCues = false;
    bool sketchDragging = false;
    int sketchDrop = -1;
    std::string sketchDragHint, sketchDragLabel;
    int sketchDragX = 0, sketchDragY = 0;
    int sketchLiftCell = -1; // visual vacancy only; the memory list is unchanged until drop
};

inline const Rect& kVfdRect = gM.vfdRect;    // the app's layout D (variant F moves both down)
inline const Rect& kListRect = gM.listRect;
// Exception 9: the list box is eight rows of the grid, but its text rows are shorter (1X: 11 px), so it shows 13 rows.
inline const int& kListRowH = gM.listRowH;
inline const int& kListPadTop = gM.listPadTop;
inline const int& kListRow0 = gM.listRow0;  // 1X 298
inline const int& kTitleBtnY = gM.titleBtnY;  // 1X 4. Exception 1: a 15 px button in a 24 px bar has 4 px above, 5 below
inline const int& kTitleX = gM.titleX;  // 1X 30. Exception 2: the title starts after the 16 px icon, not on a column
inline constexpr const char* kTitle = "Leia";

// ---- layout: six cells on the twelve columns ----------------------------------------------------------
// buildLayout walks the rows top to bottom, one 19 px pitch each; a label row (variant F only) comes
// before each row whose boxes are named. Every box is 1, 2 or 6 cells wide and starts on a cell edge, so
// every edge in the window is a column edge. The app's layout D (inside = true) has no label rows and draws the
// names inside the pickers instead ("KEY: C").
struct LayoutLabel {
    int x = 0, y = 0;
    const char* text = nullptr;
};
struct Layout {
    bool inside = false;
    Rect r[C_COUNT];
    Rect knob, vfd, list;
    int rowPorts = 0, rowStatus = 0, rowKey = 0, rowPlay = 0, rowMode = 0, rowFree = 0, rowStrum = 0, rowCaption = 0,
        rowTiles = 0;
    int rowListTitle = 0, rowActions = 0, rowTrail = 0, foot = 0, h = 0, listRow0 = 0;
    int rowMemActions = 0, rowMem = 0, rowFit = 0;  // the sketch header's row, the sketch cells, FITS NEXT
    std::vector<int> rows;             // the top of every row used (label rows too), for the test and the overlay
    std::vector<LayoutLabel> labels;   // names above their boxes (none in variant D)
};
inline Rect cellRect(int cell, int cells, int y) { return Rect{cellX(cell), y, cellsW(cells), kCtlH}; }

// Exception 7: pickers are one or two cells wide (KEY one, SCALE two), not one size per kind; the wider
// ones hold the long values.
inline Layout buildLayout(bool inside) {
    Layout g{};
    g.inside = inside;
    int k = 0;
    auto labelRow = [&] {
        if (inside) return;
        g.rows.push_back(rowY(k));
        ++k;
    };
    auto label = [&](int cell, const char* t) {
        if (!inside) g.labels.push_back(LayoutLabel{cellX(cell), rowY(k - 1) + kTextDy, t});
    };
    auto row = [&](int& y) {
        y = rowY(k);
        g.rows.push_back(y);
        ++k;
    };
    // Title bar: the icon and the title over cells 0-1, the two-cell PRESET: <NAME> drop-down in cells 3-4 and
    // the one-cell MENU button in cell 5 (the right margin), over the other right-hand buttons. Cell 2 stays empty.
    g.r[C_LOGO] = Rect{kMargin, 0, kTitleX + textW(kTitle, gM.titleScale) - kMargin, kHeadH};
    g.r[C_PRESET] = cellRect(3, 2, kTitleBtnY);
    g.r[C_MENU] = cellRect(5, 1, kTitleBtnY);
    labelRow();
    label(0, "KEYBOARD IN");
    label(2, "SEND TO");
    row(g.rowPorts);
    g.r[C_INPUT] = cellRect(0, 2, g.rowPorts);
    g.r[C_OUTPUT] = cellRect(2, 2, g.rowPorts);
    // Exception 6: NEVER SEND TO THE INPUT KEYBOARD is the only two-cell tick box (its label needs both).
    g.r[C_NEVER_SEND] = cellRect(4, 2, g.rowPorts);
    g.rowStatus = -1; // no separate status row
    int y = 0;
    row(y);
    k += 3;  // the display is four rows tall
    g.vfd = Rect{kMargin, y, kContentW, kVfdH};
    labelRow();
    label(0, "KEY");
    label(1, "SCALE");
    label(3, "MODE");
    row(g.rowKey);
    g.r[C_KEY] = cellRect(0, 1, g.rowKey);
    g.r[C_SCALE] = cellRect(1, 2, g.rowKey);
    // Four equal radios within the existing six-column mode region.
    const int modeX=cellX(3), modeW=cellsW(3), radioW=modeW-3*kGap;
    for(int i=0;i<4;++i) {
        const int x=modeX+(radioW*i)/4+i*kGap;
        g.r[C_OFF+i]=Rect{x,g.rowKey,(radioW*(i+1))/4-(radioW*i)/4,kCtlH};
    }
    // Q206 A: the pickers with long names (VOICING, EXTENSIONS, RANGE) are two cells, so the play row and the
    // SMART row each hold two two-cell pickers and two one-cell boxes, and FREE's two controls get their own row.
    labelRow();
    label(0, "KEYS");
    label(3, "FAMILY");
    row(g.rowPlay);
    g.r[C_LAYOUT] = cellRect(0, 3, g.rowPlay);
    g.r[C_FAMILY] = cellRect(3, 2, g.rowPlay);
    g.r[C_SNAP] = cellRect(5, 1, g.rowPlay);
    labelRow();
    label(0, "EXTENSIONS");
    label(2, "RANGE");
    label(4, "LEAD TO");
    row(g.rowMode);
    g.r[C_COLOUR] = cellRect(0, 2, g.rowMode);
    g.r[C_RANGE] = cellRect(2, 2, g.rowMode);
    g.r[C_TARGET] = cellRect(4, 2, g.rowMode);
    labelRow();
    label(0, "VOICING");
    row(g.rowFree);
    g.r[C_VOICING] = cellRect(0, 3, g.rowFree);
    g.r[C_BASS] = cellRect(3, 1, g.rowFree);
    g.r[C_LATCH] = cellRect(4, 1, g.rowFree);
    g.r[C_HUMANIZE] = cellRect(5, 1, g.rowFree);
    // strum-plan.md 1.9: every strum control in one row. M109: the switch ends the row beside RATE, the way
    // BASS and LATCH end the play row; STRUM stays in cell 5 under LATCH. M132: SYNC TO TEMPO (C_SYNC, the
    // switch that picks RATE's unit) sits in cell 4 for now, RATE down to one cell. INTERIM PLACE: it moves
    // when the sections layout (proposals r2, Y recommended) is decided.
    labelRow();
    label(1, "RATE");
    label(3, "DIRECTION");
    label(5, "LENGTH");
    row(g.rowStrum);
    g.r[C_STRUM] = cellRect(0, 1, g.rowStrum);
    g.r[C_STRUM_RATE] = cellRect(1, 1, g.rowStrum);
    g.r[C_SYNC] = cellRect(2, 1, g.rowStrum);
    g.r[C_STRUM_DIR] = cellRect(3, 2, g.rowStrum);
    g.r[C_STRUM_LENGTH] = cellRect(5, 1, g.rowStrum);
    row(g.rowCaption);
    row(g.rowTiles);
    k += 2;  // the tiles are three rows tall
    for (int i = 0; i < 12; ++i) g.r[C_TILE0 + i] = Rect{colX(i), g.rowTiles, kTileW, kTileH};
    // TRY NEXT: immediately after the playable tiles, before the alternative chord list.
    row(g.rowFit);
    for (int i = 0; i < kFitCells; ++i) g.r[C_FIT0 + i] = cellRect(1 + i, 1, g.rowFit);
    row(g.rowListTitle);
    row(y);
    k += 7;  // the list is eight rows tall
    g.list = Rect{kMargin, y, kContentW, kListH};
    g.listRow0 = y + kListPadTop;
    g.r[C_LIST] = g.list;
    row(g.rowActions);
    g.r[C_RESET_NOTE] = cellRect(0, 1, g.rowActions);
    g.r[C_RESET_ALL] = cellRect(1, 1, g.rowActions);
    g.r[C_PANIC] = cellRect(2, 1, g.rowActions);
    g.r[C_KEEP] = cellRect(3, 1, g.rowActions);
    g.r[C_UNDO] = cellRect(4, 1, g.rowActions);
    g.r[C_CLEAR_PINS] = cellRect(5, 1, g.rowActions);
    // LAST PLAYED: a dim label in cell 0 (drawn by render), the last five chords in cells 1-5.
    row(g.rowTrail);
    for (int i = 0; i < kTrailCells; ++i) g.r[C_TRAIL0 + i] = cellRect(1 + i, 1, g.rowTrail);
    // The sketch, always shown (Q230). Its header (Exception 18: dim text over cells 0-1 that says where the
    // sketch stands, like LAST PLAYED: and FITS NEXT:) starts the row; ADD TO SKETCH, PLAY PREVIOUS, PLAY NEXT
    // and UNDO SKETCH fill the rest. Exception 15: the page buttons and the eight cells are one column (a tile)
    // wide, so ten of them and the one-cell REDO SKETCH fill the twelve columns.
    row(g.rowMemActions);
    g.r[C_SKETCH] = cellRect(0, 2, g.rowMemActions);
    g.r[C_STORE] = cellRect(2, 1, g.rowMemActions);
    g.r[C_MEM_PREV] = cellRect(3, 1, g.rowMemActions);
    g.r[C_MEM_NEXT] = cellRect(4, 1, g.rowMemActions);
    g.r[C_MEM_UNDO] = cellRect(5, 1, g.rowMemActions);
    row(g.rowMem);
    g.r[C_MEM_LEFT] = Rect{colX(0), g.rowMem, kTileW, kCtlH};
    for (int i = 0; i < kMemCells; ++i) g.r[C_MEM0 + i] = Rect{colX(1 + i), g.rowMem, kTileW, kCtlH};
    g.r[C_MEM_RIGHT] = Rect{colX(1 + kMemCells), g.rowMem, kTileW, kCtlH};
    g.r[C_MEM_REDO] = cellRect(5, 1, g.rowMem);
    g.r[C_BANK_TAB]=cellRect(0,1,g.rowMemActions); g.r[C_SKETCH_TAB]=cellRect(1,1,g.rowMemActions);
    g.r[C_BANK_SAVE]=g.r[C_STORE]; g.r[C_BANK_APPEND]=g.r[C_MEM_PREV]; g.r[C_BANK_INFO]=g.r[C_MEM_NEXT];
    g.r[C_BANK_LEFT]=g.r[C_MEM_LEFT]; g.r[C_BANK_RIGHT]=g.r[C_MEM_RIGHT];
    for(int i=0;i<kMemCells;++i)g.r[C_BANK0+i]=g.r[C_MEM0+i];

    row(g.foot);
    g.h = g.foot + (kFootLines - 1) * kFootPitch + kFontH + kMargin;
    return g;
}
// The app's layout D (names inside, the default) or variant F (names above, mockups only).
// Built once per size (gM.id) and variant, and kept.
inline const Layout& layout(bool inside = true) {
    static Layout cache[kMetricsCount][2];
    static bool built[kMetricsCount][2] = {};
    const int a = inside ? 1 : 0;
    Layout& l = cache[gM.id][a];
    if (!built[gM.id][a]) l = buildLayout(inside), built[gM.id][a] = true;
    return l;
}
inline const Layout& layout(const View& v) { return layout(v.labelsInside); }
// The window height for a view (one height at each size: the sketch is always shown).
inline int viewH(const View& v) { return layout(v).h; }

inline void controls(const View& v, std::vector<Control>& cs) {
    if (cs.size() != C_COUNT) cs.resize(C_COUNT);
    for (Control& c : cs) {
        c.id = C_LOGO;
        c.kind = Kind::Button;
        c.r = Rect{};
        c.label.clear();
        c.value.clear();
        c.enabled = true;
        c.on = false;
        c.focusable = true;
        c.visible = true;
        c.alignedTick = false;
    }
    const Layout& lay = layout(v);
    auto put = [&](int id, Kind k, const std::string& label) -> Control& {
        Control& c = cs[static_cast<size_t>(id)];
        c.id = id;
        c.kind = k;
        c.r = lay.r[id];
        c.label = label;
        return c;
    };
    const bool free = v.mode == 2, sketch = v.mode == 3;
    put(C_LOGO, Kind::Logo, "").focusable = false;
    put(C_MENU, Kind::Button, "MENU");
    put(C_INPUT, Kind::Picker, "KEYBOARD IN").value = v.input;
    put(C_OUTPUT, Kind::Picker, "SEND TO").value = v.output;
    put(C_NEVER_SEND, Kind::Toggle, "NEVER SEND TO THE INPUT KEYBOARD").on = v.protectInput;
    put(C_OFF, Kind::Radio, "OFF").on = v.mode == 0;
    put(C_SMART, Kind::Radio, "SMART").on = v.mode == 1;
    put(C_FREE, Kind::Radio, "FREE").on = v.mode == 2;
    put(C_SKETCH_MODE, Kind::Radio, "SKETCH").on = v.mode == 3;
    put(C_KEY, Kind::Picker, "KEY").value = v.tonic;
    put(C_SCALE, Kind::Picker, "SCALE").value = v.scale;
    // Scale audit 04: under SCALE Chromatic every chord is in the scale (RANGE adds nothing), no step has a
    // chord to lead into (LEAD TO offers only Off), and WHITE KEYS plays the keys as they are (KEYS).
    Control& keys = put(C_LAYOUT, Kind::Picker, sketch ? "SKETCH KEYS" : "KEYS");
    keys.value = sketch ? v.sketchKeyRange : v.layout;
    keys.enabled = sketch || !v.chromaticScale;
    Control& colour = put(C_COLOUR, Kind::Picker, "EXTENSIONS");
    colour.value = v.colour;
    colour.enabled = !free;
    Control& range = put(C_RANGE, Kind::Picker, "RANGE");
    range.value = v.range;
    range.enabled = !free && !v.chromaticScale;
    put(C_VOICING, Kind::Picker, "VOICING").value = v.voicing;
    Control& family = put(C_FAMILY, Kind::Picker, "FAMILY");
    family.value = v.family;
    family.enabled = free;
    Control& snap = put(C_SNAP, Kind::Toggle, "SNAP TO KEY");
    snap.on = v.snap;
    snap.enabled = free;
    for (int i = 0; i < 12; ++i) put(C_TILE0 + i, Kind::Tile, "").on = i == v.selKey;
    put(C_LIST, Kind::List, "");
    put(C_RESET_NOTE, Kind::Button, "RESET NOTE");
    put(C_RESET_ALL, Kind::Button, "RESET ALL");
    put(C_PANIC, Kind::Button, "PANIC");
    // Exception 11: LEAD TO is a one-cell picker; its box shows the numeral only (Exception 14).
    Control& target = put(C_TARGET, Kind::Picker, "LEAD TO");
    target.value = v.target;
    target.enabled = !free && !v.chromaticScale;
    put(C_KEEP, Kind::Button, v.bankAvailable&&!v.assignKeyTarget.empty()?"ASSIGN "+v.assignKeyTarget:"ASSIGN LAST").enabled = v.canKeep;
    // Bug 8: UNDO PIN only undoes pins; UNDO PRESET LOAD is the first item of the PRESET drop-down.
    put(C_UNDO, Kind::Button, "UNDO ASSIGN").enabled = v.canUndo;
    Control& clearPins = put(C_CLEAR_PINS, Kind::Button, v.clearPinsArmed ? "CONFIRM CLEAR" : "UNASSIGN ALL");
    clearPins.enabled = v.anyPinned && !sketch;
    clearPins.on = v.clearPinsArmed && v.anyPinned && !sketch;
    // LAST PLAYED: the first empty cell says what fills the row.
    for (int i = 0; i < kTrailCells; ++i) {
        const bool firstEmpty = !v.trailSet[i] && (i == 0 || v.trailSet[i - 1]);
        Control& t = put(C_TRAIL0 + i, Kind::Button, firstEmpty && v.trail[i].empty() ? std::string("PLAY A CHORD") : v.trail[i]);
        t.enabled = v.trailSet[i];
        t.on = !sketch && v.trailOn[i];
    }
    // The pedal-or-knob row lives in MENU > MIDI > MIDI CC; the preset name, SAVE PRESET and
    // DELETE PRESET in the PRESET drop-down. Their controls stay (the app acts on them) but are off the canvas.
    put(C_LEARN_FOR, Kind::Picker, "PEDAL OR KNOB FOR").value = learnTargetName(static_cast<LearnTarget>(v.learnTarget));
    put(C_LEARN, Kind::Button, "LEARN").on = v.learning;
    put(C_CLEAR, Kind::Button, "CLEAR");
    put(C_BASS, Kind::Toggle, "BASS").on = v.bass;
    put(C_LATCH, Kind::Toggle, "LATCH").on = v.latch;
    put(C_HUMANIZE, Kind::Toggle, "HUMANIZE").on = v.humanize;
    put(C_STRUM_LENGTH, Kind::Picker, "LENGTH").value = v.strumLength;
    put(C_STRUM_DIR, Kind::Picker, "DIRECTION").value = v.strumDir;
    put(C_STRUM_RATE, Kind::Picker, "RATE").value = v.strumRate;
    put(C_SYNC, Kind::Toggle, "SYNC").on = v.syncTempo;  // SYNC TO TEMPO, in one cell for now (M132)
    put(C_STRUM, Kind::Toggle, "STRUM").on = v.strum;
    if (sketch) {
        for (int id : {C_BASS, C_LATCH, C_HUMANIZE, C_SYNC, C_STRUM, C_STRUM_RATE, C_STRUM_DIR, C_STRUM_LENGTH}) {
            cs[id].enabled = false;
            cs[id].on = false;
        }
    }
    for (int id : {C_SNAP, C_BASS, C_LATCH, C_HUMANIZE, C_SYNC, C_STRUM}) cs[id].alignedTick = true;
    put(C_PRESET, Kind::Picker, "PRESET").value = v.preset.empty() ? std::string("NONE") : v.preset;
    put(C_PRESET_NAME, Kind::Edit, "NAME").value = v.presetName;
    put(C_SAVE, Kind::Button, v.presetExists ? "REPLACE PRESET" : "SAVE PRESET").enabled = v.presetNameOk;
    Control& del = put(C_DELETE, Kind::Button, v.deleteArmed ? "CONFIRM DELETE" : "DELETE PRESET");
    del.enabled = v.presetExists;
    del.on = v.deleteArmed && v.presetExists;
    put(C_MEM_LEFT, Kind::Button, "PAGE <").enabled = v.memCanLeft;
    for (int i = 0; i < kMemCells; ++i) {
        Control& m = put(C_MEM0 + i, Kind::Button, v.mem[i]);
        m.enabled = v.memSet[i];
        m.on = v.memOn[i];
    }
    put(C_MEM_RIGHT, Kind::Button, "PAGE >").enabled = v.memCanRight;
    put(C_STORE, Kind::Button, v.bankAvailable?"ADD LAST":"ADD TO SKETCH").enabled = v.memCanStore;
    for (int i = 0; i < kFitCells; ++i) put(C_FIT0 + i, Kind::Button, v.fit[i]).enabled = v.fitSet[i];
    put(C_MEM_PREV, Kind::Button, "PLAY PREVIOUS").enabled = v.memCanStep;
    put(C_MEM_NEXT, Kind::Button, "PLAY NEXT").enabled = v.memCanStep;
    put(C_MEM_UNDO, Kind::Button, v.memGlobalHistory?"UNDO MEMORY":"UNDO SKETCH").enabled = v.memCanUndo;
    put(C_MEM_REDO, Kind::Button, v.memGlobalHistory?"REDO MEMORY":"REDO SKETCH").enabled = v.memCanRedo;
    // The sketch header is text, not a control: it takes no focus and a click on it does nothing; the HINT
    // line still explains it under the mouse.
    put(C_SKETCH, Kind::Button, v.memState).focusable = false;
    auto bankControl=[&](int id,Kind kind,const std::string& label,bool shown,bool enabled=true){
        auto& c=put(id,kind,label);c.visible=shown;c.focusable=shown;c.enabled=enabled;return &c;
    };
    bankControl(C_BANK_TAB,Kind::Radio,"BANK "+std::to_string(v.bankCount),v.bankAvailable)->on=v.bankView;
    bankControl(C_SKETCH_TAB,Kind::Radio,v.sketchPages>1?"SKETCH "+std::to_string(v.sketchPage+1)+"/"+std::to_string(v.sketchPages):"SKETCH "+std::to_string(v.sketchCount),v.bankAvailable)->on=!v.bankView;
    if(v.bankAvailable)cs[C_SKETCH].visible=false;
    const bool showBank=v.bankAvailable&&v.bankView;
    bankControl(C_BANK_SAVE,Kind::Button,"SAVE LAST",showBank,v.bankCanSave);
    bankControl(C_BANK_APPEND,Kind::Button,"ADD SELECTED",showBank,v.bankCanAppend);
    bankControl(C_BANK_INFO,Kind::Button,"PAGE "+std::to_string(v.bankPage+1)+"/"+std::to_string(v.bankPages),showBank)->focusable=false;
    bankControl(C_BANK_LEFT,Kind::Button,"PAGE <",showBank,v.bankPage>0);
    bankControl(C_BANK_RIGHT,Kind::Button,"PAGE >",showBank,v.bankPage+1<v.bankPages);
    for(int i=0;i<kMemCells;++i)bankControl(C_BANK0+i,Kind::Button,v.bankLabel[i],showBank,v.bankId[i]!=0)->on=v.bankId[i]&&v.bankId[i]==v.bankSelected;
    if(showBank){for(int id:{C_STORE,C_MEM_PREV,C_MEM_NEXT,C_MEM_LEFT,C_MEM_RIGHT})cs[id].visible=cs[id].focusable=false;
        for(int i=0;i<kMemCells;++i)cs[C_MEM0+i].visible=cs[C_MEM0+i].focusable=false;}
    for (int id = 0; id < C_COUNT; ++id) {
        Control& c = cs[static_cast<size_t>(id)];
        if (offCanvas(id)) c.visible = c.focusable = false;
    }
}
inline std::vector<Control> controls(const View& v) {
    std::vector<Control> cs;
    controls(v, cs);
    return cs;
}

// Item 2: a greyed control still takes the focus, and the hint line says why it is grey.
inline std::string greyReason(int id) {
    if (id >= C_TRAIL0 && id < C_TRAIL0 + kTrailCells) return "LAST PLAYED: PLAY A CHORD FIRST";
    if (id >= C_MEM0 && id < C_MEM0 + kMemCells) return "SKETCH: THIS CELL IS EMPTY. ADD TO SKETCH FILLS THE NEXT ONE";
    if (id >= C_FIT0 && id < C_FIT0 + kFitCells) return "TRY NEXT: PLAY A CHORD FIRST";
    switch (id) {
        case C_COLOUR: return "EXTENSIONS: SMART MODE ONLY";
        case C_RANGE: return "RANGE: SMART MODE ONLY";
        case C_TARGET: return "LEAD TO: SMART MODE ONLY";
        case C_FAMILY: return "FAMILY: FREE MODE ONLY";
        case C_SNAP: return "SNAP TO KEY: FREE MODE ONLY";
        case C_KEEP: return "ASSIGN LAST: PLAY A CHORD FIRST";
        case C_UNDO: return "UNDO ASSIGN: NO ASSIGNMENT TO UNDO";
        case C_CLEAR_PINS: return "UNPIN ALL: NO KEY IS PINNED";
        case C_STORE: return "ADD: PLAY A CHORD FIRST";
        case C_MEM_PREV: return "PLAY PREVIOUS: THE SKETCH IS EMPTY";
        case C_MEM_NEXT: return "PLAY NEXT: THE SKETCH IS EMPTY";
        case C_MEM_UNDO: return "UNDO SKETCH: NOTHING TO UNDO";
        case C_MEM_REDO: return "REDO SKETCH: NOTHING TO REDO";
        case C_MEM_LEFT: return "PAGE <: THIS IS THE FIRST PAGE";
        case C_MEM_RIGHT: return "PAGE >: THIS IS THE LAST PAGE";
        default: return "GREYED OUT";
    }
}
// The same, knowing the view: under SCALE Chromatic (outside FREE) RANGE, LEAD TO and KEYS say why.
inline std::string greyReason(const View& v, int id) {
    if(id>=C_BANK0&&id<C_BANK0+kMemCells)return "BANK: EMPTY CELL. SAVE LAST OR SAVE A CHORD FROM ITS MENU";
    if(id==C_BANK_SAVE)return "SAVE LAST: PLAY A CHORD FIRST";
    if(id==C_BANK_APPEND)return "ADD TO SKETCH: SELECT A BANK CHORD AND MAKE ROOM IN SKETCH";
    if(id==C_BANK_LEFT||id==C_BANK_RIGHT)return "BANK: NO MORE PAGES IN THIS DIRECTION";
    if(v.memGlobalHistory&&id==C_MEM_UNDO)return "UNDO MEMORY: NOTHING TO UNDO";
    if(v.memGlobalHistory&&id==C_MEM_REDO)return "REDO MEMORY: NOTHING TO REDO";
    if (v.chromaticScale && v.mode != 2) {
        if (id == C_RANGE) return "RANGE: SCALE CHROMATIC HOLDS EVERY NOTE, SO NO CHORD IS OUTSIDE IT";
        if (id == C_TARGET) return "LEAD TO: SCALE CHROMATIC HAS NO STEPS TO LEAD INTO";
    }
    if (v.mode == 3 && (id == C_KEEP || id == C_UNDO || id == C_CLEAR_PINS)) return "PIN EDITING: RETURN TO SMART OR FREE. YOUR PINS ARE KEPT.";
    if (v.mode == 3 && (id == C_BASS || id == C_LATCH || id == C_HUMANIZE || id == C_SYNC || id == C_STRUM || id == C_STRUM_RATE || id == C_STRUM_DIR || id == C_STRUM_LENGTH)) return "SKETCH PLAYS STORED PITCHES DIRECTLY; GENERATION OPTIONS ARE KEPT FOR SMART AND FREE";
    if (v.chromaticScale && id == C_LAYOUT && v.mode != 3) return "KEYS: SCALE CHROMATIC USES EVERY KEY AS IT IS";
    return greyReason(id);
}

// MENU opens a pop-up Leia draws itself: PopupMenuGui.h titleMenuPopup.

// One-line help for each control (the HINT line, 107 characters at most, for the control under the
// mouse, else the one with the focus; tests/test_chords_gui.cpp checks the length).
inline const char* controlHelp(int id) {
    if (id >= C_TILE0 && id < C_TILE0 + 12) return "Click to list its chords; drag its chord into SKETCH";
    if (id >= C_TRAIL0 && id < C_TRAIL0 + kTrailCells)
        return "Click to pin or unpin this chord; drag it into SKETCH";
    if (id >= C_MEM0 && id < C_MEM0 + kMemCells) {
        static const char* const kCell[kMemCells] = {
            "Hold to play, or press key 1. Drag to move or remove. Right-click for edits",
            "Hold to play, or press key 2. Drag to move or remove. Right-click for edits",
            "Hold to play, or press key 3. Drag to move or remove. Right-click for edits",
            "Hold to play, or press key 4. Drag to move or remove. Right-click for edits",
            "Hold to play, or press key 5. Drag to move or remove. Right-click for edits",
            "Hold to play, or press key 6. Drag to move or remove. Right-click for edits",
            "Hold to play, or press key 7. Drag to move or remove. Right-click for edits",
            "Hold to play, or press key 8. Drag to move or remove. Right-click for edits"};
        return kCell[id - C_MEM0];
    }
    if (id >= C_FIT0 && id < C_FIT0 + kFitCells)
        return "Hold to hear; right-click to add to SKETCH, or drag to insert";
    switch (id) {
        case C_SKETCH: return "Where the sketch stands: the chord chosen, how many, the page; keys 1-8 play the page shown";
        case C_MEM_LEFT: return "Show the eight sketch chords before these";
        case C_MEM_RIGHT: return "Show the eight sketch chords after these";
        case C_STORE: return "Add what you played last, exactly (a chord or one note), to the end of the sketch (also Insert)";
        case C_MEM_PREV: return "Play the sketch chord before the current one (MENU > SKETCH: WRAP AT THE ENDS)";
        case C_MEM_NEXT: return "Play the sketch chord after the current one (MENU > SKETCH: WRAP AT THE ENDS)";
        case C_MEM_UNDO: return "Undo the last change to the sketch (also Ctrl+Z in the sketch)";
        case C_MEM_REDO: return "Redo the sketch change undone (also Ctrl+Y in the sketch)";
        case C_MENU: return "HELP; VIEW: theme, size; TOOLS: play pad; SKETCH; MIDI: channels, pedals, knobs; APP: settings, quit";
        case C_INPUT: return "The keyboard to read (MIDI input)";
        case C_OUTPUT: return "Where chords go: the Leia port when installed, else a virtual MIDI cable";
        case C_NEVER_SEND: return "Refuse any output named like the keyboard in, so chords never go back into it";
        case C_OFF: return "OFF: every key and control passes through unchanged";
        case C_SMART: return "SMART: each note plays a chord that fits the key and scale";
        case C_FREE: return "FREE: every key plays the same chord shape on its own note";
        case C_SKETCH_MODE: return "SKETCH: eight white MIDI keys play the eight visible sketch cells";
        case C_KEY: return "Home note of the key";
        case C_SCALE: return "Scale the SMART chords come from";
        case C_LAYOUT: return "All keys play their own note, or the white keys play the scale";
        case C_COLOUR: return "How rich SMART chords are: triads, 7ths, 9ths, or 11ths and 13ths";
        case C_RANGE: return "Which chords SMART offers: in key, in key plus outside chords, or anything";
        case C_VOICING: return "How the chord notes are spread";
        case C_FAMILY: return "FREE: the family of chord shapes";
        case C_SNAP: return "FREE: move notes outside the key onto the nearest key note";
        case C_LIST: return "Chords for the chosen note: Up/Down to move, Enter to choose";
        case C_RESET_NOTE: return "The chosen note plays its default chord again";
        case C_RESET_ALL: return "Every note plays its default chord again";
        case C_PANIC: return "All notes off: stop sounding and queued notes, clear sustain and latch";
        case C_TARGET: return "SMART: add chords that lead into this chord of the key to each note's list";
        case C_KEEP: return "Pin the newest chord to its exact key: that key then always plays exactly it";
        case C_UNDO: return "Undo the last pin change on the newest chord's key";
        case C_CLEAR_PINS: return "Unassign every key: press once, then CONFIRM CLEAR. Esc cancels";
        case C_LEARN_FOR: return "MENU > MIDI CC > CONTROL: the job LEARN and CLEAR set up";
        case C_LEARN: return "Press, then move any knob, slider, lever or pedal; Esc or LEARN again cancels";
        case C_CLEAR: return "Forget the control: it reaches the output again";
        case C_BASS: return "Add the lowest chord note again, an octave lower";
        case C_LATCH: return "Chords keep sounding after you let go, until the next one";
        case C_HUMANIZE: return "Vary generated chord timing and velocity, with a stronger top note; OFF passes notes unchanged";
        case C_STRUM: return "Play chord notes one after another, as RATE, DIRECTION and LENGTH say";
        case C_STRUM_RATE: return "Time between the strummed notes: a note value with SYNC on, else milliseconds";
        case C_SYNC: return "SYNC TO TEMPO: RATE as a note value at the clock's tempo or TEMPO's (MENU > MIDI)";
        case C_STRUM_DIR: return "Which note plays first; ALTERNATE flips every chord";
        case C_STRUM_LENGTH: return "RING: notes sound until you let go; ONE STEP: each note stops when the next starts";
        case C_PRESET: return "Click to open the preset library; scroll to browse presets";
        case C_PRESET_NAME: return "The PRESET panel's NAME: type a preset name; Enter saves it, Backspace deletes a letter";
        case C_SAVE: return "Save the chord setup under the name in NAME, with its KEY or without; asks before saving over a preset";
        case C_DELETE: return "Delete the saved preset lit in the PRESET panel: press once, then CONFIRM DELETE";
        default: return "";
    }
}

// The old HELP foot line (the tray icon's look, Tab and the arrows) now lives in the help window's text:
// include/HelpText.h, parts TRAY ICON and PC KEYBOARD KEYS.
// Exception 14: in the app's layout a picker shows "NAME: value" in one or two cells, so three values have
// a short form in the box; their menus keep the full text. EXTENSIONS "11ths & 13ths" shows "11/13", RANGE
// "In key + outside" shows "+ Outside", LEAD TO shows only the numeral ("III" for "III (F#quartal)"), and
// LENGTH "ONE STEP" shows "STEP" (Q221 A: short forms in the boxes, full words in the lists).
// tests/test_chords_gui.cpp testPickerFit checks every value of every picker over all keys and scales.
inline const char* boxName(const Control& k) { return k.label.c_str(); }
inline std::string boxText(const Control& k, bool inside) {
    if (k.id == C_SCALE && k.value == "Ukrainian Dorian (Dorian sharp 4)") return "Ukrainian Dorian";
    if (k.id == C_SCALE && k.value == "Diminished, half-whole (Messiaen 2)") return "Dim. half-whole";
    if (k.id == C_SCALE && k.value == "Whole tone (Messiaen 1)") return "Whole tone";
    if (!inside) return k.value;
    if (k.id == C_RANGE && k.value == "In key + outside") return "+ Outside";
    if (k.id == C_STRUM_LENGTH && k.value == "ONE STEP") return "STEP";
    if (k.id == C_TARGET) {
        const size_t p = k.value.find(" (");
        if (p != std::string::npos) return k.value.substr(0, p);
    }
    return k.value;
}
// Q159: every drop-down value is in capitals, in its box and in the list it opens. Device names are wholly in
// capitals; everything else keeps chord names in their own case (Am7, Cmaj7; Q154).
inline std::string choiceCaps(int id, const std::string& s) {
    return id == C_INPUT || id == C_OUTPUT ? upper(s) : capsKeepChords(s);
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

inline Rect sketchLiftRect(const View& v, const Layout& lay) {
    const int shadow = std::max(2, kGap / 2);
    const int w = std::min(kW - 2 * kMargin - shadow,
                           std::max(kTileW, labelW(v.sketchDragLabel) + 2 * kGap + gM.centrePad));
    const int h = kCtlH;
    const int x = std::clamp(v.sketchDragX - w / 2, kMargin, kW - kMargin - w - shadow);
    // Keep the pointer and destination visible beneath the floating cell.
    int y = v.sketchDragY - h - h / 2 - kGap - shadow;
    if (y < kMargin) y = v.sketchDragY + kGap;
    y = std::clamp(y, kMargin, lay.h - kMargin - h - shadow);
    return Rect{x, y, w, h};
}
inline void drawSketchLift(Canvas& c, const View& v, const Layout& lay) {
    if (!v.sketchDragging || v.sketchDragLabel.empty()) return;
    const Rect r = sketchLiftRect(v, lay);
    const int shadow = std::max(2, kGap / 2);
    c.fill(Rect{r.x + shadow, r.y + shadow, r.w, r.h}, R_LINE);
    drawBevel(c, r, false, true);
    c.frame(r, R_ACCENT);
    drawButtonLabel(c, r, 0, v.sketchDragLabel, R_TEXT, false, false);
}

inline int controlColourGroup(const View& v,int id) {
    switch(id){
        case C_KEY: case C_SCALE: case C_VOICING: case C_COLOUR: case C_RANGE: case C_TARGET:
        case C_FAMILY: case C_RESET_NOTE: case C_RESET_ALL: return 0;
        case C_LAYOUT: return v.mode==3?2:0;
        case C_SNAP: case C_BASS: return 0;
        case C_LATCH: case C_HUMANIZE: case C_STRUM_LENGTH:
        case C_STRUM_DIR: case C_STRUM_RATE: case C_SYNC: case C_STRUM: return 1;
        case C_STORE: case C_MEM_PREV: case C_MEM_NEXT: case C_MEM_UNDO:
        case C_MEM_LEFT: case C_MEM_RIGHT: case C_MEM_REDO: return 2;
        case C_PANIC: return 3;
        case C_KEEP: case C_UNDO: case C_CLEAR_PINS: return 2;
    }
    if(id>=C_MEM0&&id<C_MEM0+kMemCells)return 2;
    if(id>=C_BANK_TAB&&id<C_COUNT)return 2;
    if(id>=C_FIT0&&id<C_FIT0+kFitCells)return 0;
    return -1;
}
inline void tintControl(Canvas& c,const Control& k,const View& v){
    if(!v.controlColours||!k.enabled||!k.visible)return;
    const int group=controlColourGroup(v,k.id);
    const bool pin=v.mode!=0&&v.mode!=3&&k.id>=C_TRAIL0&&k.id<C_TRAIL0+kTrailCells&&v.trailOn[k.id-C_TRAIL0];
    if(group<0&&!pin)return;
    const Rect r=k.r;
    for(int y=r.y+1;y<r.y+r.h-1;++y)for(int x=r.x+1;x<r.x+r.w-1;++x){
        const uint8_t a=c.at(x,y);
        if(pin&&(a==R_TEXT||a==R_ACCENT)){c.set(x,y,R_PIN_ACCENT);continue;}
        if(group<0)continue;
        const int slot=a==R_FACE?0:a==R_FACE_HI?1:a==R_FACE_LO?2:-1;
        if(slot>=0)c.set(x,y,static_cast<uint8_t>(group==2&&k.kind==Kind::Picker&&slot==1?R_SKETCH_PICKER:16+3*group+slot));
    }
}
inline void drawControl(Canvas& c, const Control& k, const View& v) {
    if (k.id == C_SKETCH || k.id == C_BANK_INFO) {
        // Exception 18: the sketch header is dim text where a picker's text starts, like LAST PLAYED: and
        // FITS NEXT: in cell 0 of their rows, but over two cells (the state needs both).
        drawText(c, k.r.x + gM.boxTextDx, k.r.y + kTextDy, k.label, R_TEXT_DIM, k.r.w - gM.boxTextDx - gM.centrePad);
        return;
    }
    // An empty FITS NEXT row (all six disabled) is drawn as one dim line, not six blank boxes.
    if (k.id >= C_FIT0 && k.id < C_FIT0 + kFitCells && !v.fitEmpty.empty()) return;
    const bool pressed = v.pressed == k.id || (k.kind == Kind::Button && k.on);
    const uint8_t text = k.enabled ? R_TEXT : R_TEXT_DIM;
    const int dy = pressed ? 1 : 0;
    switch (k.kind) {
        case Kind::Button:
            drawBevel(c, k.r, pressed, k.enabled);
            // Saved and FITS NEXT cells hold chord names: one letter too many is squeezed, more is
            // cut with "...", so a cell never shows a shorter name that means another chord.
            drawButtonLabel(c, k.r, dy, k.label, text, k.on,
                            (k.id >= C_MEM0 && k.id < C_MEM0 + kMemCells) || (k.id >= C_FIT0 && k.id < C_FIT0 + kFitCells) || (k.id>=C_BANK0&&k.id<C_BANK0+kMemCells));
            break;
        case Kind::Radio: {
            drawBevel(c, k.r, pressed || k.on, k.enabled);
            // The lamp, a 3 px gap and the label are centred together (odd + even width in an odd box).
            const int gx = k.r.x + (k.r.w - (gM.lampTextDx + labelW(k.label))) / 2;
            const Rect led{gx, k.r.y + gM.lampDy, gM.lampS, gM.lampS};
            if (k.on) c.fill(led, R_ACCENT);
            else c.frame(led, R_FACE_LO);
            drawText(c, gx + gM.lampTextDx + dy, k.r.y + kTextDy + dy, k.label, k.on ? R_TEXT : text, k.r.w - gM.radioPad);
            break;
        }
        case Kind::Toggle: {
            drawBevel(c, k.r, pressed, k.enabled);
            // Standalone toggles centre their own contents; performance-grid toggles share the
            // anchor of the widest label, so every checkbox and label starts on the same vertical grid.
            const int width = labelW(k.alignedTick ? "SNAP TO KEY" : k.label);
            const int gx = k.r.x + (k.r.w - (gM.tickTextDx + width)) / 2;
            const Rect box{gx, k.r.y + gM.tickDy, gM.tickS, gM.tickS};
            c.fill(box, R_DISP_BG);
            c.frame(box, R_LINE);
            // Exception: the check mark is 4 rows tall in a 7-row box, so it has 1 row above and 2 below.
            if (k.on) drawGlyph(c, box.x + gM.checkDx, box.y + gM.checkDy, kGlyphCheck, k.enabled ? R_DISP_ON : R_DISP_MID);
            drawText(c, gx + gM.tickTextDx + (k.alignedTick ? 0 : dy), k.r.y + kTextDy + dy, k.label, text, k.r.x + k.r.w - gM.centrePad - gx - gM.tickTextDx - (k.alignedTick ? 0 : dy));
            break;
        }
        case Kind::Picker: {
            c.frame(k.r, R_LINE);
            const Rect in = inset(k.r, 1);
            // A working field is the lightest face (FACE_HI); a switched-off one is dithered.
            if (k.enabled) c.fill(in, R_FACE_HI);
            else c.dither(in, R_FACE, R_BG);
            c.hline(in.x, in.y, in.w, R_FACE_LO);
            // A 13 x 15 arrow button: the 5 x 3 arrow has 2 px of face each side and 6 px above and below.
            const Rect arrow{k.r.x + k.r.w - gM.arrowW, k.r.y, gM.arrowW, k.r.h};
            drawBevel(c, arrow, pressed, k.enabled);
            drawGlyph(c, arrow.x + gM.arrowDx + dy, k.r.y + kTextDy + dy, kGlyphDown, text);
            // The app's layout: the name, dimmed, then the value on the character grid after "NAME: ".
            const int pre = v.labelsInside
                                ? drawTextColon(c, k.r.x + gM.boxTextDx, k.r.y + kTextDy, boxName(k), R_TEXT_DIM) + gM.nameGap
                                : 0;
            drawText(c, k.r.x + gM.boxTextDx + pre, k.r.y + kTextDy, choiceCaps(k.id, boxText(k, v.labelsInside)), text,
                     k.r.w - gM.pickerPad - pre);
            break;
        }
        case Kind::Edit: {
            c.frame(k.r, R_LINE);
            const Rect in = inset(k.r, 1);
            c.fill(in, R_FACE_HI);
            c.hline(in.x, in.y, in.w, R_FACE_LO);
            const bool typing = v.focus == k.id;
            const int pre = v.labelsInside ? drawTextColon(c, k.r.x + gM.boxTextDx, k.r.y + kTextDy, k.label, R_TEXT_DIM) + gM.nameGap : 0;
            const int tx = k.r.x + gM.boxTextDx + pre;
            if (k.value.empty() && !typing) {
                drawText(c, tx, k.r.y + kTextDy, "type a name", R_TEXT_DIM, k.r.w - gM.editPad - pre);
                break;
            }
            // The end of the name stays in view, with room for the caret.
            const size_t room = static_cast<size_t>((k.r.w - gM.editRoomPad - pre) / kFontAdvance);
            std::vector<int> g = glyphs(k.value);
            if (g.size() > room) g.erase(g.begin(), g.end() - static_cast<std::ptrdiff_t>(room));
            c.mark(tx, k.r.y + kTextDy, k.value, false);
            for (size_t i = 0; i < g.size(); ++i)
                drawGlyph(c, tx + static_cast<int>(i) * kFontAdvance, k.r.y + kTextDy, g[i], R_TEXT);
            // The caret fills the inside of the field less 1 px top and bottom (rows 2..12).
            if (typing) c.vline(tx + glyphsW(g.size()) + 1, k.r.y + gM.caretDy, gM.caretH, R_ACCENT);
            break;
        }
        default: break;
    }
    tintControl(c,k,v);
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
        const int ci = gM.cornerIn, cl = gM.cornerLen;
        const int x0 = k.r.x + ci, y0 = k.r.y + ci, x1 = k.r.x + k.r.w - 1 - ci, y1 = k.r.y + k.r.h - 1 - ci;
        c.hline(x0, y0, cl, R_ACCENT); c.vline(x0, y0, cl, R_ACCENT);
        c.hline(x1 - cl + 1, y0, cl, R_ACCENT); c.vline(x1, y0, cl, R_ACCENT);
        c.hline(x0, y1, cl, R_ACCENT); c.vline(x0, y1 - cl + 1, cl, R_ACCENT);
        c.hline(x1 - cl + 1, y1, cl, R_ACCENT); c.vline(x1, y1 - cl + 1, cl, R_ACCENT);
    } else {
        drawBevel(c, k.r, v.pressed == k.id, true);
        // Item 12: OFF looks off: every tile is dotted and its text dim.
        if (!t.inScale || v.mode == 0) c.dither(inset(k.r, gM.tileDither), R_FACE, R_BG);
        if (v.mode == 0) note = chord = R_TEXT_DIM;
    }
    std::string head = t.note;
    if (pc == v.tonicPc) head += " \xE2\x96\xB2";  // up triangle = home note
    // Three text lines on a 13 px pitch, 5 px from the top; the 13 x 3 lamp ends 5 px from the bottom.
    // The tile is 53 px tall (three rows less one gap); the lamp has 11 px of face above it.
    // Exception 8 (second half): a 9-letter chord name is squeezed 1 px per letter as before, so its
    // width is even and it sits half a pixel left of centre.
    const int ty = k.r.y + gM.tileY0, tp = gM.tileLinePitch;
    drawCentred(c, k.r, ty, head, note);
    if(v.controlColours&&v.mode!=0&&v.mode!=3&&v.tilePinned[pc]&&v.tilePinLabel[pc])chord=R_PIN_ACCENT;
    drawCentredSqueezed(c, k.r, ty + tp, t.chord, chord);
    drawCentred(c, k.r, ty + 2 * tp, t.numeral, numeral);
    const Rect led{k.r.x + (k.r.w - gM.tLampW) / 2, k.r.y + k.r.h - gM.tLampUp, gM.tLampW, gM.tLampH};
    if (v.held[pc]) c.fill(led, R_ACCENT);
    else c.frame(Rect{led.x, led.y, led.w, led.h}, sel ? R_DISP_OFF : R_FACE_LO);
    // Exception 15: a key whose chord is pinned gets a 3 x 3 ACCENT square 3 px right of the lamp.
    if (v.tilePinned[pc]) c.fill(Rect{led.x + led.w + gM.pinGap, led.y, gM.pinS, gM.pinS}, v.controlColours&&v.mode!=0&&v.mode!=3?R_PIN_ACCENT:R_ACCENT);
}

// One scroll bar for every list (CHORDS FOR, the PRESET panel, the drop-down lists, HELP). Every list keeps
// scrollRoom() (one gap and scrollW) right of its rows, its frame line included. M78: the track (scrollT
// wide: 9, 11 and 12 pixels) sits centred in that room, scrollGap() (2, 2 and 4) clear of the rows on its
// left, of the frame line on its right and above and below; the thumb sits 1 px inside the track all round,
// a raised cap like a fader (a bevel and a grip, never the accent, which means "on"), at least thumbMin (two
// controls) long, the whole track when every row shows. The grip is centred in the thumb both ways.
inline int scrollRoom() { return gM.gap + gM.scrollW; }
inline int scrollGap() { return (scrollRoom() - 1 - gM.scrollT) / 2; }
inline Rect scrollTrack(Rect box) {
    const int g = scrollGap();
    return Rect{box.x + box.w - 1 - g - gM.scrollT, box.y + 1 + g, gM.scrollT, box.h - 2 - 2 * g};
}
inline Rect scrollThumb(Rect t, int total, int shown, int first) {
    const Rect in = inset(t, 1);
    if (total <= shown || in.h <= 0) return in;
    const int th = std::max(std::min(gM.thumbMin, in.h), in.h * shown / total);
    const int ty = in.y + (in.h - th) * std::clamp(first, 0, total - shown) / (total - shown);
    return Rect{in.x, ty, in.w, th};
}
// The mouse on a scroll bar (Q190), the same for every list. A press on the thumb drags it: the list follows
// the pointer with the grab point kept (the thumb never jumps to centre under it), clamped at both ends, and
// it keeps following while the button is held, wherever the pointer goes. A press on the track above or
// below the thumb scrolls a page (the rows shown less one) towards it; held, it pages again after
// kScrollFirstDelayMs, then every kScrollRepeatMs, until the thumb reaches the pointer (and not while the
// pointer is off the track sideways). Only the drawn track takes the press, at every size. None of it moves
// a list's cursor, its lit or chosen row, or the focus.
enum ScrollPart { kBarOff, kBarAbove, kBarThumb, kBarBelow };
constexpr unsigned kScrollFirstDelayMs = 200, kScrollRepeatMs = 50;  // Wine's and ReactOS's scroll bar timing
inline ScrollPart scrollPartAt(Rect track, Rect thumb, int x, int y) {
    if (track.w <= 0 || track.h <= 0 || x < track.x || x >= track.x + track.w || y < track.y || y >= track.y + track.h)
        return kBarOff;
    if (y < thumb.y) return kBarAbove;
    if (y >= thumb.y + thumb.h) return kBarBelow;
    return kBarThumb;
}
inline int scrollPage(int shown) { return std::max(1, shown - 1); }
// The first row whose thumb top is nearest top (scrollThumb backwards), clamped to the list: the first row
// whose thumb reaches top, or the one before it when that one's thumb is nearer. A top some row's thumb sits
// at exactly gives a row whose thumb sits there, so a dragged thumb keeps its grab point to the pixel.
inline int scrollFirstAt(Rect track, int total, int shown, int top) {
    if (total <= shown) return 0;
    const Rect in = inset(track, 1);
    const int room = in.h - scrollThumb(track, total, shown, 0).h, span = total - shown;
    if (room <= 0) return 0;
    const int d = std::clamp(top - in.y, 0, room);
    const int f1 = std::min(span, (d * span + room - 1) / room), f0 = std::max(0, f1 - 1);
    const int y1 = room * f1 / span, y0 = room * f0 / span;
    return y1 - d <= d - y0 ? f1 : f0;
}
// One press held on a bar: the part pressed, the grab point (the pointer's y less the thumb's top at the
// press) and where the pointer is now.
struct ScrollHold {
    ScrollPart part = kBarOff;
    int grab = 0, x = 0, y = 0;
    bool held() const { return part != kBarOff; }
    bool paging() const { return part == kBarAbove || part == kBarBelow; }
};
// While paging: the first row after one more page towards the pointer, or first when the thumb has reached it.
inline int scrollStep(const ScrollHold& h, Rect track, int total, int shown, int first) {
    if (!h.paging() || h.x < track.x || h.x >= track.x + track.w) return first;
    const Rect th = scrollThumb(track, total, shown, first);
    const int top = std::max(0, total - shown);
    if (h.part == kBarAbove && h.y < th.y) return std::clamp(first - scrollPage(shown), 0, top);
    if (h.part == kBarBelow && h.y >= th.y + th.h) return std::clamp(first + scrollPage(shown), 0, top);
    return first;
}
// A press at (x, y): h says what it took (kBarOff: not the bar); returns the first row now (a page moved).
inline int scrollPress(ScrollHold& h, Rect track, int total, int shown, int first, int x, int y) {
    const Rect th = scrollThumb(track, total, shown, first);
    h = ScrollHold{scrollPartAt(track, th, x, y), y - th.y, x, y};
    return scrollStep(h, track, total, shown, first);
}
// The pointer moved to (x, y) with the press held: the first row now (a drag moves it; paging only notes the
// pointer for the next repeat). The first row stays while its thumb already sits at the grab, so a press
// that does not move changes nothing.
inline int scrollMove(ScrollHold& h, Rect track, int total, int shown, int first, int x, int y) {
    h.x = x, h.y = y;
    if (h.part != kBarThumb) return first;
    const int top = y - h.grab;
    if (scrollThumb(track, total, shown, first).y == top) return first;
    return scrollFirstAt(track, total, shown, top);
}
// The thumb is flat (Q189 A, after M84, M86 and M87): a one-pixel dark outline round one face colour, with
// no bevel. A light left edge and dark right edge made any grip look off-centre in the light theme. The
// grip is a groove across the middle, its dark line on top and its light line below, both over the same x
// range: the inside less one face pixel at each end (thumb.w - 4 wide, from thumb.x + 2: 3, 5 and 6 px at
// 1X, 1.2X and 1.5X), so its width has the inside's parity and the face is equal left and right. Top to
// bottom the same: the two lines are adjacent when the inside's height is even and one face row apart when
// it is odd, so the face rows above and below the pair are equal. Returns the dark line's y; the light one
// is at scrollGripLo + scrollGripStep.
inline int scrollGripStep(Rect thumb) { return 1 + ((thumb.h - 2) & 1); }
inline int scrollGripLo(Rect thumb) { return thumb.y + 1 + (thumb.h - 3 - scrollGripStep(thumb)) / 2; }
inline int scrollGripX(Rect thumb) { return thumb.x + 2; }
inline int scrollGripW(Rect thumb) { return thumb.w - 4; }
// screen: the track on a list's green screen (R_DISP_OFF); false: sunk in the panel face (HELP's text).
inline void drawScrollBar(Canvas& c, Rect track, Rect thumb, bool screen = true) {
    c.fill(track, screen ? R_DISP_OFF : R_FACE_LO);
    if (thumb.w <= 0 || thumb.h <= 0) return;
    c.frame(thumb, R_LINE);
    c.fill(inset(thumb, 1), R_FACE);
    const int gy = scrollGripLo(thumb);
    c.hline(scrollGripX(thumb), gy, scrollGripW(thumb), R_FACE_LO);
    c.hline(scrollGripX(thumb), gy + scrollGripStep(thumb), scrollGripW(thumb), R_FACE_HI);
}

inline void drawList(Canvas& c, const View& v, const Layout& lay) {
    const Rect r = lay.list;
    c.frame(r, R_LINE);
    c.fill(inset(r, 1), R_DISP_BG);
    const int rowW = r.w - gM.listRowPad, ri = gM.listIn, td = gM.listTextDy;
    // Columns: the text starts kPanelTextDx into cells 0, 1, 2 and 4, like the display above it.
    // Exception 8 (first half): the current-row mark ">" sits in the 10 px before the first column.
    const int xName = cellX(0) + kPanelTextDx, xNum = cellX(1) + kPanelTextDx, xUse = cellX(2) + kPanelTextDx,
              xTag = cellX(4) + kPanelTextDx;
    const int n = static_cast<int>(v.rows.size());
    for (int i = 0; i < kListRows; ++i) {
        const int idx = v.listTop + i;
        if (idx >= n) break;
        const Row& row = v.rows[static_cast<size_t>(idx)];
        const int y = lay.listRow0 + i * kListRowH;
        const bool cursor = v.focusCues && v.focus == C_LIST && idx == v.listCursor;
        uint8_t col = row.current ? R_DISP_ON : R_DISP_MID;
        if (row.header) {
            c.fill(Rect{r.x + ri, y, rowW, kListRowH - 1}, cursor ? R_DISP_MID : R_DISP_OFF);
            drawText(c, xName, y + td, upper(row.name), cursor ? R_DISP_BG : R_DISP_ON, r.x + rowW - xName);
            continue;
        }
        if (cursor) {
            c.fill(Rect{r.x + ri, y, rowW, kListRowH - 1}, R_DISP_MID);
            col = R_DISP_BG;
        }
        if (row.current) drawText(c, r.x + gM.listMarkDx, y + td, ">", col);
        drawText(c, xName, y + td, row.name, col, cellsW(1));
        drawText(c, xNum, y + td, row.numeral, col, cellsW(1));
        drawText(c, xUse, y + td, row.purpose, col, cellsW(2));
        drawText(c, xTag, y + td, row.tones + (row.isDefault ? "  DEFAULT" : ""), col, r.x + rowW - xTag);
    }
    if (n == 0) drawText(c, xName, lay.listRow0 + td, "(NOTHING TO CHOOSE HERE)", R_DISP_MID);
    const Rect track = scrollTrack(r);
    drawScrollBar(c, track, scrollThumb(track, n, kListRows, v.listTop));
}

inline void setOutputPitches(View& v,const leia::PitchSet& pitches,bool known,const ChordRouter& r) {
    v.outputPitchesKnown=known;
    v.outputPitches.clear();
    if(known)for(unsigned n=0;n<128;++n)
        if(pitches.has(n))v.outputPitches.push_back(r.keyName(static_cast<uint8_t>(n)));
}
inline std::string outputPitchLabel(const View& v,int width) {
    if(!v.outOk||!v.outputPitchesKnown)return "OUT: ?";
    if(v.outputPitches.empty())return "OUT: --";
    std::string label="OUT:";
    for(size_t i=0;i<v.outputPitches.size();++i){
        const auto next=label+" "+v.outputPitches[i];
        const auto left=v.outputPitches.size()-i-1;
        const auto suffix=left?" +"+std::to_string(left):std::string();
        if(textW(next+suffix)>width)return label+" +"+std::to_string(v.outputPitches.size()-i);
        label=next;
    }
    return label;
}
inline void drawVfd(Canvas& c, const View& v, const Layout& lay) {
    const Rect r = lay.vfd;
    c.frame(r, R_LINE);
    c.fill(inset(r, 1), R_FACE_LO);
    c.fill(inset(r, gM.vfdIn), R_DISP_BG);
    // Text starts kPanelTextDx into a cell. The display is 72 px (four rows less one gap), so its text has
    // 3 px of dark above the capitals and 4 below. Left: two text lines with the dot-matrix chord name
    // between them; SENT starts in cell 2. Right, from cell 4: five lines on a 13 px pitch, values on
    // column 9 and the three mode words on columns 8, 9 and 10.
    const int x0 = cellX(0) + kPanelTextDx, x1 = r.x + r.w - kPanelTextDx;
    const int yTop = r.y + gM.vfdTop, yDots = r.y + gM.vfdDots, yBottom = r.y + gM.vfdBottom;
    const int xr = cellX(4) + kPanelTextDx, xv = xr + kColPitch, pitch = gM.readPitch, sx = cellX(2) + kPanelTextDx;
    const Tile& t = v.tiles[v.selKey];
    if (v.mode == 0) {
        drawText(c, x0, yTop, v.manualChord.empty() ? "CHORDS OFF" : v.manualIsNote ? "DETECTED NOTE" : v.manualChord == "?" ? "UNRECOGNIZED CHORD" : "DETECTED CHORD", R_DISP_MID);
        drawDots(c, x0, yDots, v.manualChord.empty() ? std::string("--") : v.manualChord, gM.dotCells);
        drawText(c, x0, yBottom, "OFF: KEYS PASS THROUGH UNCHANGED", R_DISP_MID);
    } else if(v.mode==3) {
        drawText(c,x0,yTop,v.sketchStatus.empty() ? v.memState : v.sketchStatus,R_DISP_MID,xr-x0-kPanelTextDx);
        drawDots(c,x0,yDots,v.sketchSound,gM.dotCells);
        drawText(c,x0,yBottom,v.sketchKeySequence+" = CELLS 1-8",R_DISP_MID,xr-x0-kPanelTextDx);
    } else {
        std::string line = "NOTE " + t.note;
        if (v.held[v.selKey]) line += "  PLAYING";
        drawText(c, x0, yTop, line, R_DISP_MID, sx - x0 - kGap);
        if (!v.sent.empty()) {
            const int lw = drawText(c, sx, yTop, "SENT", R_DISP_MID);
            drawText(c, sx + lw + gM.sentGap, yTop, v.sent, R_DISP_ON, xr - kPanelTextDx - (sx + lw + gM.sentGap));
        }
        drawDots(c, x0, yDots, t.chord, gM.dotCells);
        std::string fn = t.numeral.empty() ? std::string() : "FUNCTION " + t.numeral;
        if (t.custom) fn += fn.empty() ? "YOUR CHOICE" : "   YOUR CHOICE";
        if (!t.inScale) fn += fn.empty() ? "OUTSIDE THE SCALE" : "   OUTSIDE THE SCALE";
        drawText(c, x0, yBottom, fn, R_DISP_MID, xr - kPanelTextDx - x0);
    }
    // Right-hand readout. Lamps are 5 x 5, 1 px below the text top, so they centre on the capitals.
    static const char* const modes[]={"OFF","SMART","FREE","SKETCH"};
    drawText(c,xr,yTop,"MODE",R_DISP_MID);
    drawText(c,xv,yTop,modes[v.mode],R_DISP_ON,x1-xv);
    drawText(c, xr, yTop + pitch, "KEY", R_DISP_MID);
    drawText(c, xv, yTop + pitch, (v.keyText.empty() ? v.tonic : v.keyText) + " " + upper(v.scale), R_DISP_ON, x1 - xv);
    drawText(c, xr, yTop + 2 * pitch, "KEYS", R_DISP_MID);
    drawText(c, xv, yTop + 2 * pitch, v.mode==3 ? v.sketchKeyRange+" WHITE KEYS" : v.layoutShort, R_DISP_ON, x1 - xv);
    drawText(c, xr, yTop + 3 * pitch, "IN", R_DISP_MID);
    drawGlyph(c, xr + gM.inCheckDx, yTop + 3 * pitch, v.inOk ? kGlyphCheck : 'X', v.inOk ? R_DISP_ON : R_DISP_MID);
    drawText(c, xv, yTop + 3 * pitch, "OUT", R_DISP_MID);
    drawGlyph(c, xv + gM.outCheckDx, yTop + 3 * pitch, v.outOk ? kGlyphCheck : 'X', v.outOk ? R_DISP_ON : R_DISP_MID);
    // CLOCK IN's readout (strum-plan.md 2.5) under FREE: "CLOCK 120.0 BPM" bright while the host runs, else dim.
    if (!v.clockText.empty())
        drawText(c, xr + 2 * kColPitch, yTop + 3 * pitch, v.clockText, v.clockRunning ? R_DISP_ON : R_DISP_MID,
                 x1 - (xr + 2 * kColPitch));
    const bool active=v.outOk&&v.outputPitchesKnown&&!v.outputPitches.empty();
    c.fill(Rect{xr, yBottom + gM.modeLampDy, gM.modeLamp, gM.modeLamp}, active?R_DISP_ON:R_DISP_OFF);
    const int available=x1-(xr+gM.modeTextDx);
    drawText(c,xr+gM.modeTextDx,yBottom,outputPitchLabel(v,available),active?R_DISP_ON:R_DISP_MID,available);
}

// Item 8: the focus ring is a solid 2 px line in the TEXT colour, so the accent only ever means "on".
inline void drawFocus(Canvas& c, Rect r) {
    const Rect f = inset(r, -gM.focusOut);
    c.frame(f, R_TEXT);
    c.frame(inset(f, 1), R_TEXT);
}

// The HINT line: the control under the mouse, else the one with the focus (bug 6, item 3). A greyed control
// says why it is grey (item 2); a chord cell starts with its chord. Chord names keep their case (item 5).
inline std::string hintText(const View& v, const std::vector<Control>& cs) {
    if (v.sketchDragging) return v.sketchDragHint;
    if (!v.popupHint.empty()) return upper(v.popupHint);  // the open PRESET panel's lit row
    int id = v.hover;
    if (id < 0 || id >= C_COUNT || !cs[static_cast<size_t>(id)].visible || !cs[static_cast<size_t>(id)].focusable) id = v.focus;
    if (id < 0 || id >= C_COUNT) return std::string();
    const Control& k = cs[static_cast<size_t>(id)];
    if (!k.enabled && k.kind != Kind::Tile && k.kind != Kind::List && k.kind != Kind::Logo) return greyReason(v, id);
    if(id==C_BANK_TAB)return "BROWSE BANK; MIDI AND SHORTCUTS 1-8 STILL USE THE CURRENT SKETCH PAGE";
    if(id==C_SKETCH_TAB)return v.memState+". SHOW SKETCH; DOES NOT CHANGE MIDI ROUTING";
    if(id==C_BANK_SAVE)return "SAVE "+v.lastCaptureLabel+" TO BANK WITHOUT PLAYING OR ASSIGNING IT";
    if(v.bankAvailable&&id==C_STORE)return "ADD "+v.lastCaptureLabel+" TO SKETCH WITHOUT PLAYING IT";
    if(v.bankAvailable&&id==C_KEEP)return "ASSIGN LAST PERFORMED CHORD TO "+v.assignKeyTarget+"; RIGHT-CLICK FOR EXACT KEY PICKER";
    if(id==C_BANK_APPEND)return "ADD THE SELECTED BANK CHORD TO SKETCH WITHOUT PLAYING IT";
    if(id==C_BANK_LEFT||id==C_BANK_RIGHT)return "BROWSE BANK PAGES WITHOUT CHANGING SKETCH PAGE";
    if(id>=C_BANK0&&id<C_BANK0+kMemCells)return v.bankFull[id-C_BANK0]+". HOLD TO HEAR; RIGHT-CLICK FOR ACTIONS";
    if(v.memGlobalHistory&&id==C_MEM_UNDO)return "UNDO THE LAST BANK, ASSIGNMENT OR SKETCH EDIT";
    if(v.memGlobalHistory&&id==C_MEM_REDO)return "REDO THE LAST UNDONE MEMORY EDIT";
    std::string help = upper(controlHelp(id));
    if (k.kind == Kind::Picker && id != C_PRESET && id != C_INPUT && id != C_OUTPUT) help = "SCROLL TO CHANGE; CLICK TO OPEN. " + help;
    if (v.mode == 3 && id == C_LAYOUT) help = "CHOOSE THE FIRST OF EIGHT WHITE MIDI KEYS THAT PLAY THE CURRENT SKETCH PAGE";
    if (v.mode == 3 && id >= C_TRAIL0 && id < C_TRAIL0 + kTrailCells) help = "DRAG INTO SKETCH; PIN EDITING IS AVAILABLE IN SMART AND FREE";
    if (id >= C_TILE0 && id < C_TILE0 + 12 && !v.tilePins[id - C_TILE0].empty()) help = v.tilePins[id - C_TILE0] + ".  " + help;
    if (id == C_CLEAR_PINS || id == C_UNDO) help = v.pinned + ".  " + help;
    if (id >= C_TRAIL0 && id < C_TRAIL0 + kTrailCells && v.trailSet[id - C_TRAIL0])
        help = v.trailFull[id - C_TRAIL0] + ".  " + help;
    else if (id >= C_MEM0 && id < C_MEM0 + kMemCells && v.memSet[id - C_MEM0])
        help = v.memFull[id - C_MEM0] + ".  " + help;
    else if (id >= C_FIT0 && id < C_FIT0 + kFitCells && v.fitSet[id - C_FIT0])
        help = v.fitFull[id - C_FIT0];
    return help;
}

inline void render(const View& v, Canvas& c, const std::vector<Control>& cs) {
    c.fill(Rect{0, 0, c.w, c.h}, R_FACE);
    const Layout& lay = layout(v);
    // Title bar: the 16 px icon has 4 px above and below; the 14 px tall title capitals have 5.
    c.fill(Rect{0, 0, kW, kHeadH}, R_HEAD);
    c.hline(0, kHeadH, kW, R_LINE);
    drawIcon(c, kMargin, gM.iconY, v.mode == 3 ? 1 : v.mode, gM.titleIcon);
    drawText(c, kTitleX, gM.titleY, kTitle, R_HEAD_TEXT, -1, gM.titleScale);
    // Names, flush with the left edge of the box below them (none in variant D).
    for (const LayoutLabel& l : lay.labels) drawText(c, l.x, l.y, v.mode==3 && std::string(l.text)=="KEYS" ? "SKETCH KEYS" : l.text, R_TEXT_DIM);
    drawVfd(c, v, lay);
    for (const Control& k : cs) {
        if (!k.visible) continue;
        if (k.kind == Kind::Tile) drawTile(c, k, v);
        else if (k.kind != Kind::List && k.kind != Kind::Logo) drawControl(c, k, v);
    }
    // Leave a recessed vacancy where a saved cell was lifted, without changing
    // hit testing, MIDI ownership, the list, or the actual drop index.
    if (v.sketchDragging && v.sketchLiftCell >= 0 && v.sketchLiftCell < kMemCells) {
        const Rect a = lay.r[C_MEM0 + v.sketchLiftCell];
        drawBevel(c, a, true, false);
    }
    if (v.sketchDragging && v.sketchDrop >= 0 && v.sketchDrop < kMemCells) {
        const Rect a = lay.r[C_MEM0 + v.sketchDrop];
        c.frame(a, R_ACCENT);
        c.frame(inset(a, 1), R_ACCENT);
    }
    drawText(c, kMargin, lay.rowCaption + kTextDy,
             v.mode==0 ? "CHORD CONFIGURATION: OFF - MIDI KEYS PASS THROUGH UNCHANGED" : v.mode==3 ? "CHORD PALETTE: DRAG CHORDS INTO SKETCH; MIDI KEYS PLAY THE SKETCH" : "CHORD ON EACH NOTE  (\xE2\x96\xB2 = HOME NOTE, * = YOUR CHOICE, DOTTED = OUTSIDE THE SCALE)", R_TEXT_DIM,
             kContentW);
    drawText(c, kMargin, lay.rowListTitle + kTextDy, v.listTitle, R_TEXT, kContentW);
    drawList(c, v, lay);
    // Dim labels in cell 0 of the LAST PLAYED and FITS NEXT rows, where a picker's text starts.
    drawText(c, kMargin + gM.boxTextDx, lay.rowTrail + kTextDy, "LAST PLAYED:", R_TEXT_DIM, cellsW(1) - gM.boxTextDx);
    // Exception 16: 1 px rules in the gap between two rows, the content width, set the groups apart: above
    // the sketch header and between the sketch cells and FITS NEXT. Each sits gap / 2 above the row below it
    // (rounded down).
    auto rule = [&](int rowTop) { c.hline(kMargin, rowTop - (kGap + 1) / 2, kContentW, R_FACE_LO); };
    rule(lay.rowMemActions);
    rule(lay.rowFit);
    drawText(c, kMargin + gM.boxTextDx, lay.rowFit + kTextDy, "TRY NEXT:", R_TEXT_DIM, cellsW(1) - gM.boxTextDx);
    if (!v.fitEmpty.empty())
        drawText(c, cellX(1) + gM.boxTextDx, lay.rowFit + kTextDy, v.fitEmpty, R_TEXT_DIM, cellsW(5) - 2 * gM.boxTextDx);
    // Exception 4: LATEST and HINT on a 12 px pitch, the last line kMargin from the bottom edge.
    // Names on column 0, values on column 1.
    drawText(c, kMargin, lay.foot, "LATEST", v.statusOk ? R_TEXT_DIM : R_ERR);
    drawText(c, kFootValueX, lay.foot, v.statusOk ? v.lastLine : v.status, v.statusOk ? R_TEXT : R_ERR, kW - kMargin - kFootValueX);
    drawText(c, kMargin, lay.foot + kFootPitch, "HINT", R_TEXT_DIM);
    const int hintId = v.hover >= 0 ? v.hover : v.focus;
    const bool tryHint = hintId >= C_FIT0 && hintId < C_FIT0 + kFitCells;
    drawText(c, kFootValueX, lay.foot + kFootPitch, (v.statusOk || v.sketchDragging || tryHint) ? hintText(v, cs) : std::string("CLICK LATEST FOR CONNECTION HELP"), R_TEXT_DIM, kW - kMargin - kFootValueX);
    if (v.focusCues && v.focus >= 0 && v.focus < C_COUNT && cs[static_cast<size_t>(v.focus)].focusable &&
        cs[static_cast<size_t>(v.focus)].visible)
        drawFocus(c, cs[static_cast<size_t>(v.focus)].r);
    // Topmost paint pass: the lifted cell follows the pointer over every panel.
    drawSketchLift(c, v, lay);
}
inline void render(const View& v, Canvas& c) {
    const std::vector<Control> cs = controls(v);
    render(v, c, cs);
}
// ---- hit testing and keyboard focus ---------------------------------------------------------------
inline int hitTest(const std::vector<Control>& cs, int x, int y) {
    for (size_t i = cs.size(); i-- > 0;)
        if (cs[i].visible && cs[i].r.contains(x, y)) return cs[i].id;
    return -1;
}
// Row index under (x, y) in the list, or -1 (also -1 on the scroll bar).
inline int listRowAt(const View& v, int x, int y) {
    const Layout& lay = layout(v);
    if (!lay.list.contains(x, y) || x >= lay.list.x + lay.list.w - scrollRoom() || y < lay.listRow0) return -1;
    const int i = (y - lay.listRow0) / kListRowH;
    if (i >= kListRows) return -1;
    const int idx = v.listTop + i;
    return idx < static_cast<int>(v.rows.size()) ? idx : -1;
}
// Item 2: a greyed control still takes the focus (it says why on the HINT line); acting on it does nothing.
inline bool canFocus(const Control& c) { return c.focusable && c.visible; }

inline int tabNext(const std::vector<Control>& cs, int cur, bool back) {
    std::vector<int> order;
    for (const auto& c : cs) if (canFocus(c)) order.push_back(c.id);
    if (order.empty()) return cur;
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        const Rect x=cs[a].r, y=cs[b].r;
        return x.y!=y.y ? x.y<y.y : x.x!=y.x ? x.x<y.x : a<b;
    });
    const auto it=std::find(order.begin(),order.end(),cur);
    if (it==order.end()) return back?order.back():order.front();
    const int n=static_cast<int>(order.size()), i=static_cast<int>(it-order.begin());
    return order[(i+(back?n-1:1))%n];
}
// Arrow keys: the nearest control in that direction (centre to centre along the arrow) plus twice the
// sideways gap between the two controls' edges; controls more than 45 degrees off the arrow are skipped.
// A control level with the current one (same row for Left / Right, overlapping columns for Up / Down)
// beats one that is not, so Right from a wide picker reaches the button beside it, not the row below.
// Ties go to the control whose centre is closer sideways.
// The controls the mode greys out: the SMART row's in FREE, the FREE row's in SMART.
inline constexpr bool strumRowControl(int id) {
    return id == C_STRUM_RATE || id == C_SYNC || id == C_STRUM_DIR || id == C_STRUM_LENGTH || id == C_STRUM;
}
inline constexpr bool modeControl(int id) {
    return id == C_COLOUR || id == C_RANGE || id == C_TARGET || id == C_FAMILY || id == C_SNAP;
}
// Exception 13: a row whose every control the mode greys out. Up and Down step over it (Tab still stops there).
inline bool modeGreyRow(const std::vector<Control>& cs, int y) {
    bool any = false;
    for (const Control& c : cs) {
        if (!canFocus(c) || c.r.y != y || c.r.h != kCtlH) continue;
        if (c.enabled || !modeControl(c.id)) return false;
        any = true;
    }
    return any;
}
inline int arrowNext(const std::vector<Control>& cs, int cur, int dx, int dy) {
    if (cur < 0 || cur >= static_cast<int>(cs.size())) return tabNext(cs, -1, false);
    const Rect a = cs[static_cast<size_t>(cur)].r;
    const int ax = a.x + a.w / 2, ay = a.y + a.h / 2;
    int best = -1, bestScore = 0, bestCentre = 0;
    bool bestLevel = false;
    for (const Control& c : cs) {
        if (c.id == cur || !canFocus(c)) continue;
        if (dy && c.r.y != a.y && modeGreyRow(cs, c.r.y)) continue;
        const int cx = c.r.x + c.r.w / 2, cy = c.r.y + c.r.h / 2;
        const int primary = dx ? (cx - ax) * dx : (cy - ay) * dy;
        if (primary <= 0) continue;
        const int side = dx ? std::max(0, std::max(c.r.y - (a.y + a.h), a.y - (c.r.y + c.r.h)))
                            : std::max(0, std::max(c.r.x - (a.x + a.w), a.x - (c.r.x + c.r.w)));
        if (side > primary) continue;
        const int score = primary + 2 * side;
        // Equal scores: the control whose centre is closer sideways wins (then the earlier one in tab order).
        const int centre = dx ? std::abs(cy - ay) : std::abs(cx - ax);
        const bool level = side == 0;
        if (best < 0 || (level && !bestLevel) ||
            (level == bestLevel && (score < bestScore || (score == bestScore && centre < bestCentre)))) {
            best = c.id;
            bestLevel = level;
            bestScore = score;
            bestCentre = centre;
        }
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
// The degrees LEAD TO offers, in order: only steps whose own triad is major or minor (scale audit 06).
inline std::vector<unsigned> leadTargetDegrees(const SmartChordSettings& s) {
    std::vector<unsigned> out;
    for (unsigned d = 0; d < kMaxLeadTarget; ++d)
        if (SmartChordMap::leadTargetOffered(s, d)) out.push_back(d);
    return out;
}
// LEAD TO choice i (0 = Off) as the degree it stands for.
inline uint8_t leadTargetAt(const SmartChordSettings& s, int i) {
    const std::vector<unsigned> ds = leadTargetDegrees(s);
    return i <= 0 || i > static_cast<int>(ds.size()) ? kNoLeadTarget : static_cast<uint8_t>(ds[static_cast<size_t>(i - 1)]);
}
// The STRUM row's list words (strum-plan.md 1.1-1.3). Each DIRECTION says which pitch goes first.
inline constexpr const char* kStrumDirectionNames[] = {"UP: LOW TO HIGH", "DOWN: HIGH TO LOW", "ALTERNATE"};
inline constexpr const char* kStrumLengthNames[] = {"RING", "ONE STEP"};
static_assert(sizeof(kStrumDirectionNames) / sizeof(kStrumDirectionNames[0]) == static_cast<size_t>(StrumDirection::Count),
              "one DIRECTION name per value");
static_assert(sizeof(kStrumLengthNames) / sizeof(kStrumLengthNames[0]) == static_cast<size_t>(StrumLength::Count),
              "one LENGTH name per value");
// RATE's list: VELOCITY (the default, today's rule) first, then the gaps from the shortest.
inline std::string strumRateName(unsigned ms) {
    return ms == kStrumVelocity ? std::string("VELOCITY") : std::to_string(ms) + " MS";
}
inline unsigned strumRateAt(int choice) {
    return choice <= 0 || choice > static_cast<int>(kStrumRateCount) ? kStrumVelocity
                                                                     : kStrumRates[static_cast<size_t>(choice - 1)];
}
inline int strumRateChoice(unsigned ms) {
    for (unsigned i = 0; i < kStrumRateCount; ++i)
        if (kStrumRates[i] == ms) return static_cast<int>(i) + 1;
    return 0;
}
inline std::vector<std::string> choicesFor(int ctl, const ChordRouter* r = nullptr) {
    std::vector<std::string> out;
    auto add = [&](const char* const* names, unsigned n) {
        for (unsigned i = 0; i < n; ++i) out.push_back(names[i]);
    };
    switch (ctl) {
        case C_KEY: add(kTonicNames, 12); break;
        case C_SCALE: add(kScaleLongNames, static_cast<unsigned>(ScaleMode::Count)); break;
        case C_LAYOUT:
            if (r && !r->bypass && r->mode == ChordPlayMode::Sketch) {
                for (unsigned k : ChordRouter::sketchStarts())
                    out.push_back(noteNameOctave(static_cast<uint8_t>(k), r->middleC) + " - " +
                                  noteNameOctave(static_cast<uint8_t>(k + 12), r->middleC));
            } else add(kLayoutNames, static_cast<unsigned>(KeyLayout::Count));
            break;
        case C_COLOUR: add(kColourNames, static_cast<unsigned>(ChordColour::Count)); break;
        case C_RANGE: add(kRangeNames, static_cast<unsigned>(ChordRange::Count)); break;
        case C_VOICING: add(kVoicingNames, static_cast<unsigned>(VoicingStyle::Count)); break;
        case C_FAMILY: add(kChordFamilyNames, static_cast<unsigned>(ChordFamily::Count)); break;
        case C_TARGET:
            out.push_back("Off");
            if (r)
                for (unsigned d : leadTargetDegrees(r->map.settings())) out.push_back(targetChoiceText(r->map.settings(), d));
            break;
        case C_LEARN_FOR:
            for (int t = 0; t < kLearnTargets; ++t) out.push_back(learnTargetName(static_cast<LearnTarget>(t)));
            break;
        case C_STRUM_RATE:  // the note values while SYNC TO TEMPO is on (M132), else the ms list
            if (r && r->noteValuesShown()) {
                for (unsigned i = 0; i < kNoteValueCount; ++i) out.push_back(kNoteValues[i].list);
                break;
            }
            out.push_back(strumRateName(kStrumVelocity));
            for (unsigned i = 0; i < kStrumRateCount; ++i) out.push_back(strumRateName(kStrumRates[i]));
            break;
        case C_STRUM_DIR: add(kStrumDirectionNames, static_cast<unsigned>(StrumDirection::Count)); break;
        case C_STRUM_LENGTH: add(kStrumLengthNames, static_cast<unsigned>(StrumLength::Count)); break;
        default: break;
    }
    return out;
}
// The picked choice; C_LEARN_FOR's lives in the window (KnobLearn::target), so it is -1 here.
inline int currentChoice(int ctl, const ChordRouter& r) {
    const SmartChordSettings& s = r.map.settings();
    switch (ctl) {
        case C_KEY: return s.tonic;
        case C_SCALE: return static_cast<int>(s.scale);
        case C_LAYOUT:
            if (!r.bypass && r.mode == ChordPlayMode::Sketch) {
                const auto keys = ChordRouter::sketchStarts();
                const auto it = std::find(keys.begin(), keys.end(), r.sketchStart);
                return it == keys.end() ? -1 : static_cast<int>(it - keys.begin());
            }
            return static_cast<int>(r.layout);
        case C_COLOUR: return static_cast<int>(s.colour);
        case C_RANGE: return static_cast<int>(s.range);
        case C_VOICING: return static_cast<int>(r.style);
        case C_FAMILY: return static_cast<int>(r.family);
        case C_TARGET: {
            if (s.target == kNoLeadTarget) return 0;
            const std::vector<unsigned> ds = leadTargetDegrees(s);
            for (size_t i = 0; i < ds.size(); ++i)
                if (ds[i] == s.target) return static_cast<int>(i) + 1;
            return -1;
        }
        case C_STRUM_RATE:
            return r.noteValuesShown() ? static_cast<int>(r.strumRate < kNoteValueCount ? r.strumRate : kNoteValueDefault)
                                       : strumRateChoice(r.strumMs);
        case C_STRUM_DIR: return static_cast<int>(r.strumDir);
        case C_STRUM_LENGTH: return static_cast<int>(r.strumLength);
        default: return -1;
    }
}

// ---- CLOCK IN and TEMPO (strum-plan.md 2.1, 2.5, 2.7) -------------------------------------------------
// TEMPO's value: "120 BPM" (always a tempo, M134). Its list: 20-300 BPM in steps of 5 (index i: 20 + 5i).
inline std::string tempoValue(unsigned bpm) { return std::to_string(bpm ? bpm : kTempoDefault) + " BPM"; }
inline std::vector<std::string> tempoChoices() {
    std::vector<std::string> out;
    for (unsigned b = kTempoMin; b <= kTempoMax; b += 5) out.push_back(tempoValue(b));
    return out;
}
inline unsigned tempoAt(int choice) {
    return choice <= 0 ? kTempoMin : std::min(kTempoMax, kTempoMin + 5u * static_cast<unsigned>(choice));
}
inline int tempoChoice(unsigned bpm) {
    return static_cast<int>((std::clamp(bpm, kTempoMin, kTempoMax) - kTempoMin + 2) / 5);
}
// TAP: four clicks set TEMPO from the mean gap between them; a gap over 2 s starts again. tap() returns the
// tempo (20-300) once four clicks are in, else 0.
struct TapTempo {
    uint64_t t[4]{};
    unsigned n = 0;
    unsigned tap(uint64_t ms) {
        if (n && (ms < t[n - 1] || ms - t[n - 1] > 2000)) n = 0;
        if (n == 4) { for (int i = 0; i < 3; ++i) t[i] = t[i + 1]; n = 3; }
        t[n++] = ms;
        if (n < 4) return 0;
        const double gap = static_cast<double>(t[3] - t[0]) / 3.0;
        if (gap <= 0) return 0;
        const long bpm = std::lround(60000.0 / gap);
        return static_cast<unsigned>(std::clamp(bpm, static_cast<long>(kTempoMin), static_cast<long>(kTempoMax)));
    }
};
// A tempo to 0.1 BPM: "120.0".
inline std::string bpmText(double bpm) {
    char b[24];
    std::snprintf(b, sizeof b, "%.1f", bpm);
    return b;
}
// The display's CLOCK readout and whether it is bright. portOpen: CLOCK IN's port is open now.
inline std::string clockReadout(const ChordRouter& r, int64_t nowUs, bool portOpen, bool& running) {
    running = false;
    if (r.clockPort.empty()) return {};
    if (!portOpen) return "CLOCK X";
    switch (r.clock.show(nowUs)) {
        case midiclock::ClockShow::Tempo: running = true; return "CLOCK " + bpmText(r.clock.bpm()) + " BPM";
        case midiclock::ClockShow::Stopped: return "CLOCK STOPPED";
        default: return "CLOCK --";
    }
}
// The status line's full words: "CLOCK IN: Leia Clock, 120.0 BPM, RUNNING".
inline std::string clockStatusText(const ChordRouter& r, int64_t nowUs, bool portOpen) {
    if (r.clockPort.empty()) return "CLOCK IN: NONE";
    std::string s = "CLOCK IN: " + r.clockPort;
    if (!portOpen) return s + ", NOT FOUND";
    const midiclock::ClockShow sh = r.clock.show(nowUs);
    if (sh == midiclock::ClockShow::NoTempo) return s + ", NO TEMPO YET";
    return s + ", " + bpmText(r.clock.bpm()) + " BPM, " + (sh == midiclock::ClockShow::Tempo ? "RUNNING" : "STOPPED");
}

// ---- router -> view --------------------------------------------------------------------------------
inline std::string manualChordName(const ChordRouter& r, bool* isNote = nullptr) {
    if (isNote) *isNote = false;
    if (!r.bypass) return {};
    uint8_t notes[128]{};
    unsigned count = 0;
    for (unsigned n = 0; n < 128; ++n)
        if (r.rawKeyDown(n)) notes[count++] = static_cast<uint8_t>(n);
    if (!count) return {};
    if (count == 1) { if (isNote) *isNote = true; return memoryNoteName(notes[0], r.middleC); }
    const uint16_t mask = pitchClassMask(notes, static_cast<uint8_t>(count));
    if (!(mask & (mask - 1u))) { if (isNote) *isNote = true; return memoryNoteName(notes[0], r.middleC); }
    const auto id = identifyChord(notes, static_cast<uint8_t>(count));
    if (!id.found) return "?";
    char name[48]{};
    mpk225::formatChordName(name, sizeof(name), id.root, id.type, id.bass);
    return name;
}
inline void fillFromRouter(View& v, ChordRouter& r, int selKey, const KnobLearn& k) {
    v.protectInput = r.protectInput;
    const SmartChordSettings& s = r.map.settings();
    v.mode = modeIndex(r);
    v.sketchKeyRange = noteNameOctave(static_cast<uint8_t>(r.sketchStart), r.middleC) + "-" +
                       noteNameOctave(static_cast<uint8_t>(r.sketchStart + 12), r.middleC);
    v.sketchKeySequence.clear();
    for (unsigned n = r.sketchStart; n <= r.sketchStart + 12; ++n)
        if (ChordRouter::whiteSketchKey(n))
            v.sketchKeySequence += (v.sketchKeySequence.empty() ? "" : " ") + noteNameOctave(static_cast<uint8_t>(n), r.middleC);
    v.sketchSound = "--";
    v.sketchStatus.clear();
    v.manualChord = manualChordName(r, &v.manualIsNote);
    v.tonicPc = s.tonic;
    v.tonic = kTonicNames[s.tonic];  // the KEY picker's own list word
    v.keyText = r.keySpeller().text(static_cast<uint8_t>(s.tonic)).c_str();
    v.scale = kScaleLongNames[static_cast<unsigned>(s.scale)];
    v.chromaticScale = s.scale == ScaleMode::Chromatic;
    v.layout = kLayoutNames[static_cast<unsigned>(r.layout)];
    v.layoutShort = kLayoutShort[static_cast<unsigned>(r.layout)];
    v.colour = kColourNames[static_cast<unsigned>(s.colour)];
    v.range = kRangeNames[static_cast<unsigned>(s.range)];
    v.voicing = kVoicingNames[static_cast<unsigned>(r.style)];
    v.family = kChordFamilyNames[static_cast<unsigned>(r.family)];
    v.target = s.target == kNoLeadTarget ? std::string("Off") : targetChoiceText(s, s.target);
    if (v.target.empty()) v.target = "Off";
    v.snap = r.snap;
    v.bass = r.bassNote;
    v.latch = r.latch;
    v.humanize = r.humanize;
    v.bassChannel = r.bassChannel;
    v.strum = r.strum;
    v.strumRate = r.noteValuesShown() ? kNoteValues[r.strumRate < kNoteValueCount ? r.strumRate : kNoteValueDefault].box
                                      : strumRateName(r.strumMs);
    v.strumDir = kStrumDirectionNames[static_cast<unsigned>(r.strumDir)];
    v.strumLength = kStrumLengthNames[static_cast<unsigned>(r.strumLength)];
    v.selKey = selKey % 12;
    std::array<unsigned,22> harmonyKey{
        s.tonic, unsigned(s.scale), unsigned(s.colour), unsigned(s.range), s.target,
        unsigned(r.mode), unsigned(r.bypass), unsigned(r.snap), unsigned(r.family), unsigned(r.shape)
    };
    for (uint8_t d = 0; d < 12; ++d) {
        const auto choice = r.map.choice(d);
        harmonyKey[10 + d] = choice.custom ? 1u + 12u * unsigned(choice.type) + choice.rootOffset : 0u;
    }
    const bool harmonyChanged = !v.harmonyKeyValid || v.harmonyKey != harmonyKey;
    if (harmonyChanged) {
        v.harmonyKey = harmonyKey;
        v.harmonyKeyValid = true;
        for (uint8_t pc = 0; pc < 12; ++pc) v.tiles[pc] = computeTile(r, pc);
    }
    for (bool& held : v.held) held = false;
    v.playing = false;
    for (unsigned n = 0; n < 128; ++n) {
        const bool down = r.bypass ? r.rawKeyDown(static_cast<unsigned>(n)) : r.engine.isHeld(static_cast<uint8_t>(n));
        if (down && !r.bypass && v.mode != 3) v.held[r.targetKey(static_cast<uint8_t>(n)) % 12u] = true;
        if (down || r.sounding[n] || r.bassSounding[n]) v.playing = true;
    }
    v.sent.clear();
    if (!r.bypass && r.sentCount && r.sentKey >= 0 &&
        static_cast<int>(r.targetKey(static_cast<uint8_t>(r.sentKey)) % 12) == v.selKey)
        v.sent = noteNamesText(r.sentNotes, r.sentCount, r.middleC, r.sentSpeller);
    if (harmonyChanged || v.harmonyRowsPc != v.selKey) {
        v.rows = computeRows(r, static_cast<uint8_t>(v.selKey), v.listTitle);
        v.listTitle = capsKeepChords(v.listTitle);  // capitals, chord and note names as they are (item 5)
        for (Row& row : v.rows) {
            row.purpose = capsKeepChords(row.purpose);  // chord names keep their case (Q154)
            row.tag = upper(row.tag);
        }
        v.harmonyRowsPc = v.selKey;
    } else if (r.mode != ChordPlayMode::Free) {
        // Retain computeRows' documented last-list side effect even when the
        // rendered text and choice markers are already current.
        SmartChordMap::Selection selection;
        r.map.select(static_cast<uint8_t>(v.selKey), selection);
    }
    const int n = static_cast<int>(v.rows.size());
    if (v.listCursor < 0 || v.listCursor >= n || v.rows[static_cast<size_t>(v.listCursor)].header) {
        v.listCursor = currentRow(v.rows);
        if (v.listCursor < 0) v.listCursor = listMove(v.rows, -1, 1);
    }
    v.listTop = listTopFor(v.listTop, -1, n);
    v.lastLine = r.log.empty() ? std::string("PLAY A KEY: ITS CHORD SHOWS ABOVE.") : capsKeepChords(r.log.back());
    v.knobText = learnText(r, k);
    v.knobShort = learnShortText(r, k);
    v.tuningAny = r.tuning.any();
    v.clockIn = r.clockPort.empty() ? std::string("NONE") : r.clockPort;
    v.syncTempo = r.syncTempo;
    v.tempo = tempoValue(v.clockRunning ? r.clockBpmWhole() : r.tempo);  // the clock's while it runs (M134)
    v.learning = k.learning;
    v.learnTarget = static_cast<int>(k.target);
    // The Trail row (newest left) and the pin marks. A cell shows "C4 Am7", cut to the 17 characters a
    // cell holds; the FOCUS line gives the whole entry with its notes.
    for (int i = 0; i < kTrailCells; ++i) {
        v.trailSet[i] = i < r.trail.size;
        v.trailOn[i] = false;
        v.trail[i].clear();
        v.trailFull[i].clear();
        if (!v.trailSet[i]) continue;
        const TrailEntry& e = r.trail.newest(i);
        v.trail[i] = (r.keyName(e.key) + " " + e.name).substr(0, 17);
        v.trailFull[i] = r.keyName(e.key) + " PLAYS " + e.name + ": " + noteNamesText(e.notes, e.count, r.middleC, e.spell);
        v.trailOn[i] = r.pins.holds(e.key, e.notes, e.count);
    }
    // Bug 1: a pin belongs to one exact key, not to a note name. A tile shows the pin mark only when the key
    // last played on its note is pinned (C4 pinned, C3 played: no mark); its HINT names the pinned keys.
    for (bool& b : v.tilePinned) b = false;
    for (bool& b : v.tilePinLabel) b = false;
    for (std::string& pins : v.tilePins) pins.clear();
    bool seen[12] = {};
    for (unsigned i = 0; i < static_cast<unsigned>(r.trail.size); ++i) {
        const uint8_t key = r.trail.newest(i).key;
        const unsigned pc = r.targetKey(key) % 12u;
        if (seen[pc]) continue;
        seen[pc] = true;
        const auto* pin=r.pins.find(key);
        v.tilePinned[pc] = pin!=nullptr;
        const auto& tile=v.tiles[pc];
        v.tilePinLabel[pc]=pin&&!pin->name.empty()&&tile.chord==pin->name+(tile.custom?" *":"");
    }
    std::string pinned;
    for (unsigned key = 0; key < 128; ++key) {
        if (!r.pins.pinned(static_cast<uint8_t>(key))) continue;
        std::string& tp = v.tilePins[r.targetKey(static_cast<uint8_t>(key)) % 12u];
        tp += (tp.empty() ? "PINNED: " : ", ") + r.keyName(static_cast<uint8_t>(key)) + " " + r.pinLabel(static_cast<uint8_t>(key));
        pinned += (pinned.empty() ? "PINNED: " : ", ") + r.keyName(static_cast<uint8_t>(key)) + " " +
                  r.pinLabel(static_cast<uint8_t>(key));
    }
    v.anyPinned = !pinned.empty();
    v.pinned = v.anyPinned ? pinned : std::string("NO KEY IS PINNED");
    v.canKeep = v.mode != 3 && !r.trail.empty();
    v.canUndo = v.mode != 3 && !r.trail.empty() && r.pins.canUndo[r.trail.newest(0).key & 0x7Fu];
    if (!v.anyPinned || v.mode == 3) v.clearPinsArmed = false;
}

// ---- chord memory -> view ---------------------------------------------------------------------------
// The page of eight cells in view, the caption's state text, the buttons' states, and FITS NEXT: the
// best six chords of the current key and scale after the current item (or, before any is played, after
// what was played last). A cell shows as many characters of its label as a tile holds.
// Shared read-only browser: graph owns the records; paging and selection are editor-local.
// Only graph revisions/page changes rebuild the visible cells and usage counts.
template<class State,class Convert>
inline void fillBank(View& v,const State& s,uint64_t revision,Convert convert,unsigned middleC,bool canSave,bool sketchFull){
    v.bankAvailable=true;v.bankCount=unsigned(s.records.size());v.bankPages=std::max(1u,(v.bankCount+7)/8);
    v.bankPage=std::min(v.bankPage,v.bankPages-1);v.bankCanSave=canSave;
    const auto selected=std::lower_bound(s.records.begin(),s.records.end(),v.bankSelected,[](const auto& r,uint32_t id){return r.id<id;});
    if(selected==s.records.end()||selected->id!=v.bankSelected)v.bankSelected=0;
    v.bankCanAppend=v.bankSelected&&!sketchFull&&unsigned(selected-s.records.begin())/8==v.bankPage;
    if(v.bankRevision==revision&&v.bankCachedPage==v.bankPage&&v.bankCachedMiddleC==middleC)return;
    v.bankRevision=revision;v.bankCachedPage=v.bankPage;v.bankCachedMiddleC=middleC;
    for(int i=0;i<kMemCells;++i){
        const size_t n=size_t(v.bankPage)*8+unsigned(i);v.bankId[i]=0;v.bankItem[i]={};v.bankLabel[i].clear();v.bankFull[i].clear();v.bankKeys[i]=v.bankSteps[i]=0;
        if(n>=s.records.size())continue;
        const auto& record=s.records[n];v.bankId[i]=record.id;v.bankItem[i]=convert(record.item);
        for(auto k:s.keys)v.bankKeys[i]+=k==record.id;
        for(const auto& step:s.steps)v.bankSteps[i]+=step.record==record.id;
        v.bankLabel[i]=itemLabel(v.bankItem[i],middleC);
        std::string assigned;
        for(unsigned k=0;k<s.keys.size();++k)if(s.keys[k]==record.id){if(!assigned.empty())assigned+=", ";assigned+=noteNameOctave(uint8_t(k),middleC)+" ["+std::to_string(k)+"]";}
        v.bankFull[i]=v.bankLabel[i]+": "+(assigned.empty()?std::string("UNASSIGNED"):("KEYS "+assigned))+"; "+std::to_string(v.bankSteps[i])+" SKETCH USES; "+noteNamesText(v.bankItem[i].notes,v.bankItem[i].count,middleC);
    }
}
inline void chooseFitSource(View& v,const MemoryItem& item,unsigned sequence){
    if(!item.valid())return;
    v.fitPlayed=item;v.fitHasPlayed=true;v.fitFromItem=false;v.fitSeenPlayed=sequence;v.fitCacheValid=false;
}
inline bool isBankCell(int id){return id>=C_BANK0&&id<C_BANK0+kMemCells;}
inline bool isBankControl(int id){return id>=C_BANK_TAB&&id<C_COUNT;}
inline void fillMemory(View& v, const ChordMemory& m, const ChordRouter& r) {
    const unsigned middleC = r.middleC;
    v.assignKeyTarget=r.trail.empty()?std::string():r.keyName(r.trail.newest(0).key);
    v.lastCaptureLabel=r.lastPlayed.valid()?itemLabel(r.lastPlayed,middleC)+(r.lastHeard?" (PREVIEW)":" (PLAYED)"):"NO CHORD";
    for (int c = 0; c < kMemCells; ++c) {
        const int i = m.cellIndex(c);
        const MemoryItem* it = m.at(i);
        v.memSet[c] = it != nullptr;
        v.memOn[c] = it && (v.mode == 3 ? r.sketchCellPlaying(i, *it) || (r.auditionCount && r.lastHeard && i == m.cursor() && r.lastPlayed == *it) : i == m.cursor());
        v.mem[c].clear();
        v.memFull[c].clear();
        if (!it) continue;
        const std::string label = itemLabel(*it, middleC);
        v.mem[c] = label;  // drawn squeezed, then cut with "..." (never a shorter, different name)
        v.memFull[c] = std::to_string(i + 1) + " OF " + std::to_string(m.size()) + ", " + label + ": " +
                       noteNamesText(it->notes, it->count, middleC);
        if (v.mode == 3) {
            for (unsigned key = r.sketchStart; key <= r.sketchStart + 12; ++key)
                if (r.sketchCell(key) == c)
                    v.memFull[c] = "MIDI " + noteNameOctave(static_cast<uint8_t>(key), middleC) + ": " + v.memFull[c];
        }
    }
    v.sketchCount=unsigned(m.size());v.sketchPage=unsigned(m.page());v.sketchPages=unsigned(m.pageCount());
    v.memAny = !m.empty();
    v.memWrap = m.wrap();
    // The header is two cells (about 35 letters at every size), so its text is short: the chord name
    // comes before the page, and a long name pushes the page out (cut with "...") before itself.
    const std::string pages =
        m.pageCount() > 1 ? ", PAGE " + std::to_string(m.page() + 1) + "/" + std::to_string(m.pageCount()) : "";
    if (m.empty())
        v.memState = "SKETCH EMPTY: PLAY, THEN ADD";
    else if (m.cursor() < 0) v.memState = "SKETCH: " + std::to_string(m.size()) + (m.size() == 1 ? " CHORD" : " CHORDS") + pages;
    else
        v.memState = "SKETCH " + std::to_string(m.cursor() + 1) + "/" + std::to_string(m.size()) + ": " +
                     itemLabel(*m.at(m.cursor()), middleC) + pages;
    if (v.mode == 3) {
        const auto* h = r.latestSketchHold();
        if (r.auditionCount && r.lastHeard && r.lastPlayed.valid()) {
            v.sketchSound = itemLabel(r.lastPlayed, middleC);
            v.sketchStatus = "AUDITIONING";
        } else if (h) {
            v.sketchSound = itemLabel(h->item, middleC);
            const auto* current = m.at(h->index);
            v.sketchStatus = "PLAYING MIDI " + noteNameOctave(static_cast<uint8_t>(h - r.sketchHolds), middleC);
            if (current && *current == h->item)
                v.sketchStatus += " / PAGE " + std::to_string(h->index / kMemCells + 1) + " CELL " + std::to_string(h->index % kMemCells + 1);
        } else {
            v.sketchSound = "--";
            v.sketchStatus = "PAGE " + std::to_string(m.page()+1) + "/" + std::to_string(m.pageCount()) + (r.sketchSustain ? " / SUSTAIN DOWN" : " / READY");
        }
    }
    v.memCanLeft = m.page() > 0;
    v.memCanRight = m.page() + 1 < m.pageCount();
    v.memCanStore = r.lastPlayedCount > 0 && r.lastPlayed.valid() && m.size() < ChordMemory::kMaxItems;
    v.memCanStep = !m.empty();
    v.memCanUndo = m.canUndo();
    v.memCanRedo = m.canRedo();
    // FITS NEXT, from whichever happened last: a chord played, or a saved item chosen (UNDO, a
    // loaded list, a click that only selects). While anything is held to be heard the row stays still, so
    // it does not re-rank under the pointer.
    // Bug 2: a chord only heard (a sketch cell or a suggestion held) is not ranked from, so on release the
    // five suggestions stay where they are; the row ranks from the last chord really played instead.
    if (r.auditionCount > 0) return;
    if (r.lastPlayedCount != v.fitSeenPlayed && !r.lastHeard && r.lastPlayed.valid()) {
        v.fitFromItem = false;
        v.fitPlayed = r.lastPlayed;
        v.fitHasPlayed = true;
    } else if (!v.memGlobalHistory&&m.cursor() != v.fitSeenCursor) v.fitFromItem = m.cursor() >= 0;
    v.fitSeenPlayed = r.lastPlayedCount;
    v.fitSeenCursor = m.cursor();
    const MemoryItem* prev = v.fitHasPlayed ? &v.fitPlayed : nullptr;
    if (!v.memGlobalHistory&&(v.fitFromItem || !prev) && m.current()) prev = m.current();
    const auto& s = r.map.settings();
    const uint32_t key=uint32_t(s.tonic)|(uint32_t(s.scale)<<8)|(uint32_t(s.colour)<<16)|(uint32_t(s.range)<<24);
    const MemoryItem source=prev?*prev:MemoryItem{};
    if(v.fitCacheValid&&v.fitCachedContext==key&&v.fitCachedMiddleC==middleC&&
       v.fitCachedVelocity==r.lastVelocity&&v.fitCachedPrev==source)return;
    v.fitCacheValid=true;v.fitCachedContext=key;v.fitCachedMiddleC=middleC;
    v.fitCachedVelocity=r.lastVelocity;v.fitCachedPrev=source;
    FitSuggestion fits[kFitCells];
    unsigned n = 0;
    if (prev) {
        FitContext ctx;
        ctx.tonic = s.tonic;
        ctx.scale = s.scale;
        ctx.colour = s.colour;
        n = rankNextExploration(ctx, *prev, s.range, fits, kFitCells);
    }
    v.fitEmpty = n ? std::string()
             : prev ? "NO SUGGESTION FOR " + itemLabel(*prev, middleC)
                    : std::string("PLAY A CHORD TO SEE SUGGESTIONS");
    for (int i = 0; i < kFitCells; ++i) {
        v.fitSet[i] = static_cast<unsigned>(i) < n;
        v.fit[i].clear();
        v.fitFull[i].clear();
        v.fitItem[i] = MemoryItem{};
        if (!v.fitSet[i]) continue;
        const FitSuggestion& f = fits[i];
        v.fit[i] = f.numeral.empty() ? f.name : f.name + " " + f.numeral;  // name first ("Dm7 ii"); squeezed, then "..."
        v.fitFull[i] = "AFTER " + itemLabel(source, middleC) + ": " + f.name + (f.numeral.empty() ? "" : " " + f.numeral) +
                       (f.purpose.empty() ? std::string() : ", " + capsKeepChords(f.purpose)) +
                       ". HOLD TO HEAR; RIGHT-CLICK TO ADD TO SKETCH OR ASSIGN TO KEY. " +
                       noteNamesText(f.notes, f.count, middleC) + ", " + std::to_string(f.shared) +
                       (f.shared == 1 ? " NOTE" : " NOTES") + " SHARED, " + std::to_string(f.motion) +
                       (f.motion == 1 ? " SEMITONE" : " SEMITONES") + " OF MOTION" +
                       (f.outside ? ", " + std::to_string(f.outside) + " OUTSIDE THE SCALE" : std::string());
        v.fitItem[i] = f.item(r.lastVelocity);
    }
}

// The chord memory lines of a settings file (memwrap=, memitem=...) are the memory's own: ChordMemory
// reads them from the whole text, and they are taken out of what the router's loadIni sees.
inline std::string withoutMemLines(const std::string& text) {
    std::string out, line;
    size_t i = 0;
    while (i <= text.size()) {
        const size_t e = text.find('\n', i);
        line = text.substr(i, e == std::string::npos ? std::string::npos : e - i);
        size_t a = 0;
        while (a < line.size() && (line[a] == ' ' || line[a] == '\t')) ++a;
        const bool mem = line.size() >= a + 3 && (line[a] == 'm' || line[a] == 'M') &&
                         (line[a + 1] == 'e' || line[a + 1] == 'E') && (line[a + 2] == 'm' || line[a + 2] == 'M') &&
                         line.find('=') != std::string::npos;
        if (!mem) out += line + (e == std::string::npos ? "" : "\n");
        if (e == std::string::npos) break;
        i = e + 1;
    }
    return out;
}

// ---- window-only settings in the .ini ---------------------------------------------------------------
// theme=dark|light, zoom=1|2|3|4 (older 1.1, 1.2, 1.3, 1.5 are read as the nearest size), knobname=K5 (CHORD SELECT's name, empty for none), knobwait=0|1,
// preset=<name of the last preset loaded or saved> (empty for none).
// The two MENU options: remember=on|off (default on), trayclose=on|off (default off).
// The router's loadIni counts unknown keys as errors, so these lines are split off before it runs.
// The play pad (PC keyboard play, docs\QWERTY_MODE_DESIGN.md section 4.8): keys=off|pad (pad: open the
// pad with PLAY KEYS on at start), keyslayout=piano, keysoctave=0-8, keysvelocity=1-127,
// keysaccent=1-127|off (Shift), keyspanic=<key>, keyspanic2=<key>|none. The pad's KEYS switch
// (PlayAnywhere.h): keysarm=f9|f8|scrolllock|none (the key that flips PAD IN FRONT / ALL WINDOWS from any
// window, F9 unless changed); Leia always starts with PAD IN FRONT. Older lines (keystarget, keys=hook,
// keysanywhere=) are read and dropped; nothing here goes into a preset.
struct KeysPrefs {
    bool pad = false;
    int octave = mpk225::QwertyKeys::kOctaveDefault;
    uint8_t velocity = mpk225::QwertyKeys::kVelocityDefault, accent = mpk225::QwertyKeys::kAccentDefault;
    uint8_t panic = mpk225::vk::kPause, panic2 = mpk225::vk::kEscape;  // an ini line keyspanic2= wins
    bool droppedScrollLock = false;  // keyspanic(2)=scrolllock was read and dropped (Scroll Lock is never a panic key)
    uint8_t arm = mpk225::vk::kF9;  // the KEYS switch's key (0: none)
};
inline int parseSmallInt(const std::string& s, int lo, int hi, int fallback) {
    if (s.empty() || s.size() > 3) return fallback;
    int n = 0;
    for (char ch : s) {
        if (ch < '0' || ch > '9') return fallback;
        n = n * 10 + (ch - '0');
    }
    return n < lo || n > hi ? fallback : n;
}
// One keys* line; false if the key is not a keys* key at all.
inline bool parseKeysLine(const std::string& key, const std::string& value, KeysPrefs& k) {
    if (key.rfind("keys", 0) != 0) return false;
    if (key == "keys") {
        k.pad = value == "pad";
    } else if (key == "keysoctave") {
        k.octave = parseSmallInt(value, mpk225::QwertyKeys::kOctaveMin, mpk225::QwertyKeys::kOctaveMax, k.octave);
    } else if (key == "keysvelocity") {
        k.velocity = static_cast<uint8_t>(parseSmallInt(value, 1, 127, k.velocity));
    } else if (key == "keysaccent") {
        k.accent = value == "off" ? uint8_t{0} : static_cast<uint8_t>(parseSmallInt(value, 1, 127, k.accent));
    } else if ((key == "keyspanic" || key == "keyspanic2") && value == "scrolllock") {
        k.droppedScrollLock = true;  // an older file: the key is kept as it was (bug 10)
    } else if (key == "keyspanic") {
        uint8_t code = k.panic;
        if (mpk225::panicKeyFromName(value, code) && code != 0) k.panic = code;
    } else if (key == "keyspanic2") {
        (void)mpk225::panicKeyFromName(value, k.panic2);
    } else if (key == "keysarm") {
        (void)mpk225::anywhereToggleFromName(value, k.arm);
    }  // keyslayout (piano is the only layout), keystarget, keysanywhere: read and dropped
    return true;
}
inline std::string keysIni(const KeysPrefs& k) {
    std::string o = "# Play pad: keys=off|pad (open at start), layout, octave of Z (0-8), velocity, Shift velocity "
                    "(or off), all-notes-off keys\n";
    o += std::string("keys=") + (k.pad ? "pad" : "off") + "\n";
    o += "keyslayout=piano\n";
    o += "keysoctave=" + std::to_string(k.octave) + "\n";
    o += "keysvelocity=" + std::to_string(k.velocity) + "\n";
    o += "keysaccent=" + (k.accent ? std::to_string(k.accent) : std::string("off")) + "\n";
    o += std::string("keyspanic=") + mpk225::panicKeyName(k.panic) + "\n";
    o += std::string("keyspanic2=") + mpk225::panicKeyName(k.panic2) + "\n";
    o += "# KEYS switch key: flips the play pad's KEYS, PAD IN FRONT / ALL WINDOWS, from any window (f9, f8, scrolllock, none)\n";
    o += std::string("keysarm=") + mpk225::kAnywhereToggles[mpk225::anywhereToggleIndex(k.arm)].name + "\n";
    return o;
}

// MENU > SKETCH > EXPORT: the file's tempo, one step per sketch chord, and the MIDI channel.
// Settings file line export=<bpm 20-300>,<beats per step 1-16>,<channel 1-16>; missing or broken: 120,4,1.
inline constexpr int kExportSteps = 6;
inline constexpr unsigned kExportStepBeats[kExportSteps] = {1, 2, 3, 4, 8, 16};
inline const char* const kExportStepNames[kExportSteps] = {"1 BEAT", "2 BEATS", "3 BEATS", "1 BAR", "2 BARS", "4 BARS"};
struct ExportPrefs {
    unsigned bpm = 120;
    unsigned beats = 4;  // one of kExportStepBeats
    uint8_t channel = 0; // 0-15
    bool operator==(const ExportPrefs& o) const { return bpm == o.bpm && beats == o.beats && channel == o.channel; }
};
inline int exportStepIndex(unsigned beats) {
    for (int i = 0; i < kExportSteps; ++i)
        if (kExportStepBeats[i] == beats) return i;
    return 3;
}
inline std::string exportIniValue(const ExportPrefs& e) {
    return std::to_string(e.bpm) + "," + std::to_string(e.beats) + "," + std::to_string(e.channel + 1u);
}
// False (and e unchanged) unless the value is three numbers in range, the step one of the six.
inline bool parseExportIni(const std::string& value, ExportPrefs& e) {
    unsigned n[3] = {0, 0, 0};
    int part = 0, digits = 0;
    for (char c : value) {
        if (c == ',') {
            if (digits == 0 || ++part > 2) return false;
            digits = 0;
        } else if (c >= '0' && c <= '9' && digits < 3) {
            n[part] = n[part] * 10 + static_cast<unsigned>(c - '0');
            ++digits;
        } else {
            return false;
        }
    }
    if (part != 2 || digits == 0 || n[0] < 20 || n[0] > 300 || n[2] < 1 || n[2] > 16) return false;
    bool stepOk = false;
    for (unsigned b : kExportStepBeats) stepOk = stepOk || b == n[1];
    if (!stepOk) return false;
    e.bpm = n[0];
    e.beats = n[1];
    e.channel = static_cast<uint8_t>(n[2] - 1);
    return true;
}

struct GuiPrefs {
    ExportPrefs exportPrefs;
    bool light = false, themeSet = false;
    bool controlColours = true;
    int zoom = kZoomDefault;
    bool zoomSet = false;  // a zoom= line was read: a size the player picked
    bool knobWaitSet = false;
    bool remember = true, trayOnClose = false;
    std::string preset;  // last preset loaded or saved (shown in the PRESET picker on start)
    KeysPrefs keys;
    // window=x,y and padwindow=x,y: where the main window and the play pad were last put (top left, screen
    // pixels). Missing or broken: not set, so Windows places the window and the pad goes under it.
    bool winSet = false, padSet = false;
    int winX = 0, winY = 0, padX = 0, padY = 0;
};

// "x,y" with optional minus signs (a screen left of or above the main one); false when it is not that.
inline bool parseXY(const std::string& s, int& x, int& y) {
    const size_t comma = s.find(',');
    if (comma == std::string::npos || comma == 0 || comma + 1 >= s.size()) return false;
    auto num = [](const std::string& t, int& out) {
        size_t i = 0;
        bool neg = false;
        if (i < t.size() && (t[i] == '-' || t[i] == '+')) neg = t[i++] == '-';
        if (i >= t.size() || t.size() - i > 6) return false;
        int v = 0;
        for (; i < t.size(); ++i) {
            if (t[i] < '0' || t[i] > '9') return false;
            v = v * 10 + (t[i] - '0');
        }
        out = neg ? -v : v;
        return true;
    };
    int a = 0, b = 0;
    if (!num(s.substr(0, comma), a) || !num(s.substr(comma + 1), b)) return false;
    x = a;
    y = b;
    return true;
}

// The window places, written after the window lines; an unset place writes no line.
inline std::string placesIni(bool winSet, int winX, int winY, bool padSet, int padX, int padY) {
    std::string o = "# Places: window=x,y and padwindow=x,y, the top left corners last used (kept on a screen at start)\n";
    if (winSet) o += "window=" + std::to_string(winX) + "," + std::to_string(winY) + "\n";
    if (padSet) o += "padwindow=" + std::to_string(padX) + "," + std::to_string(padY) + "\n";
    return o;
}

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
        if (t.rfind("# Window:", 0) == 0 || t.rfind("# Options:", 0) == 0 || t.rfind("# Play pad:", 0) == 0 ||
            t.rfind("# Places:", 0) == 0 || t.rfind("# Export:", 0) == 0 || t.rfind("# PLAY ANYWHERE:", 0) == 0 ||
            t.rfind("# KEYS switch key:", 0) == 0) {
        } else if (key == "window") {
            p.winSet = parseXY(value, p.winX, p.winY);
        } else if (key == "padwindow") {
            p.padSet = parseXY(value, p.padX, p.padY);
        } else if (parseKeysLine(key, value, p.keys)) {
        } else if (key == "remember") {
            p.remember = value != "off" && value != "0";
        } else if (key == "trayclose") {
            p.trayOnClose = value == "on" || value == "1";
        } else if (key == "controlcolours") {
            p.controlColours = value != "off" && value != "0";
        } else if (key == "theme") {
            p.light = value == "light";
            p.themeSet = value == "light" || value == "dark";
        } else if (key == "zoom") {
            const int z = zoomFromWord(value, -1);
            if (z >= 0) {  // a bad value is ignored: not a size picked
                p.zoom = z;
                p.zoomSet = true;
            }
        } else if (key == "drawer") {
            // Q230: an old drawer=open|closed line (the sketch could be shut) is read and dropped: always shown.
        } else if (key == "export") {
            (void)parseExportIni(value, p.exportPrefs);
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
inline std::string guiIni(bool light, int zoom, const KnobLearn& k, const std::string& preset = std::string(), bool controlColours=true) {
    std::string o = std::string("# Window: theme=dark|light, zoom=") + kZoomWordList +
                    "; CHORD SELECT name, whether it still waits for K5; last preset\n";
    o += std::string("theme=") + (light ? "light" : "dark") + "\n";
    o += std::string("controlcolours=")+(controlColours?"on":"off")+"\n";
    if (zoom >= 0) o += std::string("zoom=") + kZoomWords[zoomIndex(zoom)] + "\n";  // -1: never picked, not written
    o += "knobname=" + k.name + "\n";
    o += std::string("knobwait=") + (k.awaitK5 ? "1" : "0") + "\n";
    o += "preset=" + preset + "\n";
    return o;
}
inline std::string exportIni(const ExportPrefs& e) {
    return "# Export: export=tempo (BPM),beats per saved chord,MIDI channel\nexport=" + exportIniValue(e) + "\n";
}
// The two MENU options, written last in the settings file.
inline std::string optionsIni(bool remember, bool trayOnClose) {
    return std::string("# Options: remember=on|off (load these settings at start), trayclose=on|off (close hides to the tray)\n") +
           "remember=" + (remember ? "on" : "off") + "\ntrayclose=" + (trayOnClose ? "on" : "off") + "\n";
}
// With Remember settings off, only the option lines change: `kept` (the file as it was) keeps every other
// line as it is, its old option lines are dropped and the current ones added at the end.
inline std::string replaceOptionsIni(const std::string& kept, bool remember, bool trayOnClose) {
    std::string o, line;
    size_t start = 0;
    while (start < kept.size()) {
        size_t end = kept.find('\n', start);
        if (end == std::string::npos) end = kept.size();
        line = kept.substr(start, end - start);
        start = end + 1;
        size_t a = 0;
        while (a < line.size() && (line[a] == ' ' || line[a] == '\t')) ++a;
        std::string key = line.substr(a, line.find('=', a) == std::string::npos ? 0 : line.find('=', a) - a);
        while (!key.empty() && (key.back() == ' ' || key.back() == '\t')) key.pop_back();
        for (char& ch : key) ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
        if (key == "remember" || key == "trayclose" || line.compare(a, 10, "# Options:") == 0) continue;
        o += line;
        o += '\n';
    }
    return o + optionsIni(remember, trayOnClose);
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
// Binary files (PNG mockups, MIDI exports): the same UTF-8 path and safe replace as the text files.
inline bool writeFile(const std::string& path, const std::vector<uint8_t>& bytes) {
    return ::writeFile(path, std::string(bytes.begin(), bytes.end()));
}
inline bool writeViewPng(const std::string& path, const View& v) {
    Canvas c(kW, layout(v).h);
    render(v, c);
    return writeFile(path, encodePng(c, palette(v.light), kPaletteCount));
}

// ---- demo states (mockups, --snapshot, tests) ------------------------------------------------------
struct NullSend {
    void operator()(uint32_t) const {}
};
inline constexpr int kDemoCount = 10;
inline constexpr const char* kDemoStates[kDemoCount] = {"smart-list", "free",         "off",      "focus", "playing",
                                                        "disconnected", "learning", "presets", "keep",  "memory"};
inline constexpr const char* kDemoTitles[kDemoCount] = {
    "SMART, chord list for A", "FREE, minor shapes", "OFF: everything passes through", "Keyboard focus in the chord list",
    "A note playing",          "Keyboard disconnected", "Pedal learning (MENU > MIDI > MIDI CC)",
    "Preset loaded: PRESET in the title bar", "Last chords, two keys pinned, PIN LAST on CC 64",
    "Eleven sketch chords on two pages, chord 3 held, fits next"};

inline void buildDemo(int state, bool light, View& v) {
    ChordRouter r;
    applyAppDefaults(r);
    KnobLearn k;
    ChordMemory mem;
    NullSend ns;
    v = View{};
    v.light = light;
    v.input = "USB MIDI Keyboard";
    v.output = "Leia";
    // The words the app writes (tools/leia_app_win.cpp, the RUNNING line) with these two ports.
    v.status = "RUNNING: USB MIDI KEYBOARD  ->  CHORDS  ->  LEIA.  IN YOUR MUSIC PROGRAM, USE LEIA AS THE MIDI INPUT.";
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
            v.input = "USB MIDI Keyboard (MISSING)";
            v.inOk = false;
            v.statusOk = false;
            v.status = "KEYBOARD IN MISSING: USB MIDI KEYBOARD NOT FOUND. PLUG IT IN, OR PICK ANOTHER IN KEYBOARD IN";
            break;
        case 6: knobStartLearn(k); v.focus = C_MENU; break;  // the readout is in MENU > MIDI > MIDI CC
        case 8: {
            // Six chords played one after another, then the newest and the third newest pinned.
            static const uint8_t kKeys[6] = {57, 60, 62, 64, 67, 69};
            for (uint8_t key : kKeys) {
                r.consume(0x90u | (uint32_t(key) << 8) | (100u << 16), 0, ns);
                r.consume(0x80u | (uint32_t(key) << 8), 0, ns);
            }
            r.pinTrail(0);
            r.pinTrail(2);
            r.actions.keep.cc.cc = 64;
            r.actions.keep.cc.channel = 0;
            k.target = LearnTarget::KeepLast;
            sel = r.targetKey(69) % 12;
            v.focus = C_TRAIL0;
            break;
        }
        case 9: {
            // Eleven chords played and stored one after another; item 3 held from its cell.
            static const uint8_t kKeys[11] = {57, 62, 64, 57, 65, 67, 60, 64, 62, 67, 69};
            for (uint8_t key : kKeys) {
                r.consume(0x90u | (uint32_t(key) << 8) | (100u << 16), 0, ns);
                r.consume(0x80u | (uint32_t(key) << 8), 0, ns);
                mem.store(r.lastPlayed);
            }
            mem.setPage(0);
            mem.select(2);
            r.auditionOn(*mem.current(), ns);
            sel = r.targetKey(64) % 12;
            v.focus = C_MEM0 + 2;
            break;
        }
        default: break;
    }
    fillFromRouter(v, r, sel, k);
    fillMemory(v, mem, r);
    if (state == 7) {
        v.preset = "Ballad in A";
        v.presetName = "Ballad in A";
        v.presetNameOk = v.presetExists = true;
        v.focus = C_PRESET;
    }
    if (state == 3) v.listCursor = listMove(v.rows, v.listCursor, 2), v.focusCues = true;  // as after an arrow key
    v.listTop = listTopFor(0, v.listCursor, static_cast<int>(v.rows.size()));
}

inline void blit(Canvas& dst, const Canvas& src, int x, int y, uint8_t offset) {
    for (int sy = 0; sy < src.h; ++sy)
        for (int sx = 0; sx < src.w; ++sx) dst.set(x + sx, y + sy, static_cast<uint8_t>(src.at(sx, sy) + offset));
}

// Every demo state in both themes side by side, then the icon at 16, 32, 64 and 256 px.
// Indices 0-15 are the dark palette, 16-31 the light one (contactPalette()).
inline std::vector<uint32_t> contactPalette() {
    std::vector<uint32_t> p(kFullDark.begin(),kFullDark.end());
    p.insert(p.end(),kFullLight.begin(),kFullLight.end());
    return p;
}
inline Canvas contactSheet() {
    const int pad = 16, label = 16, cellH = kH + label + pad, iconH = 256 + label + pad;
    const int W = pad * 3 + kW * 2, H = pad + 28 + kDemoCount * cellH + 2 * iconH;
    Canvas sheet(W, H, R_BG);
    drawText(sheet, pad, pad, "Leia  -  GUI STATES  (LEFT DARK, RIGHT LIGHT)", R_TEXT, -1, 2);
    int y = pad + 28;
    for (int s = 0; s < kDemoCount; ++s) {
        for (int t = 0; t < 2; ++t) {
            View v;
            buildDemo(s, t == 1, v);
            Canvas c;
            render(v, c);
            const int x = pad + t * (kW + pad);
            drawText(sheet, x, y, std::string(kDemoStates[s]) + (t ? "-light: " : "-dark: ") + kDemoTitles[s], R_TEXT_DIM);
            blit(sheet, c, x, y + label, static_cast<uint8_t>(t * kPaletteCount));
        }
        y += cellH;
    }
    static const char* const kModes[3] = {"OFF", "SMART", "FREE"};
    for (int t = 0; t < 2; ++t) {
        const uint8_t off = static_cast<uint8_t>(t * kPaletteCount);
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

// "" for 1X, "-1.2x" and "-1.5x" for the redrawn sizes: the part of a picture's file name that says its size.
inline std::string sizeTag(int size) {
    std::string tag = size > 0 && size < kMetricsCount ? std::string("-") + kMetrics[size].name : std::string();
    for (char& ch : tag)
        if (ch == 'X') ch = 'x';
    return tag;
}
// Draws with one size's numbers for as long as it lives, then puts back the size that was in use.
struct UseSize {
    int was = gM.id;
    explicit UseSize(int size) { useMetrics(size); }
    ~UseSize() { useMetrics(was); }
    UseSize(const UseSize&) = delete;
    UseSize& operator=(const UseSize&) = delete;
};
// Writes chords-<state>-dark.png / -light.png for every demo state and chords-contact-sheet.png into dir.
// size 1 or 2: the same pictures redrawn at 1.2X or 1.5X, as chords-<state>-1.2x-dark.png (no contact sheet).
inline bool writeMockups(const std::string& dir, std::string& error, int size = 0) {
    const UseSize use(size);
    for (int s = 0; s < kDemoCount; ++s)
        for (int t = 0; t < 2; ++t) {
            View v;
            buildDemo(s, t == 1, v);
            const std::string path = dir + "/chords-" + kDemoStates[s] + sizeTag(size) + (t ? "-light.png" : "-dark.png");
            if (!writeViewPng(path, v)) { error = "could not write " + path; return false; }
        }
    if (size) return true;
    const std::vector<uint32_t> pal = contactPalette();
    const std::string path = dir + "/chords-contact-sheet.png";
    if (!writeFile(path, encodePng(contactSheet(), pal.data(), static_cast<int>(pal.size())))) { error = "could not write " + path; return false; }
    return true;
}

// ---- grid overlay and variant D (review images only; never committed as mockups) -------------------
// Draws the twelve column edges (accent) and every row top and bottom (OK green) as dotted lines over a
// rendered window, so the alignment can be checked by eye.
inline void drawGridOverlay(Canvas& c, const Layout& lay) {
    for (int k = 0; k < 12; ++k)
        for (int y = 0; y < c.h; y += 2) {
            c.set(colX(k), y, R_ACCENT);
            c.set(colX(k) + kColW - 1, y, R_ACCENT);
        }
    for (int y0 : lay.rows)
        for (int x = 0; x < c.w; x += 2) {
            c.set(x, y0, R_OK);
            c.set(x, y0 + kCtlH - 1, R_OK);
        }
}
// Writes chords-overlay-F-<theme>.png and chords-overlay-D-<theme>.png (the smart-list state) and
// chords-<state>-F-<theme>.png (variant F, names above) for every demo state into dir.
inline bool writeReviewImages(const std::string& dir, std::string& error) {
    for (int d = 0; d < 2; ++d)
        for (int t = 0; t < 2; ++t) {
            View v;
            buildDemo(0, t == 1, v);
            v.labelsInside = d == 1;
            const Layout& lay = layout(v);
            Canvas c(kW, lay.h);
            render(v, c);
            drawGridOverlay(c, lay);
            const std::string path =
                dir + "/chords-overlay-" + (d ? "D" : "F") + (t ? "-light.png" : "-dark.png");
            if (!writeFile(path, encodePng(c, palette(v.light), kPaletteCount))) { error = "could not write " + path; return false; }
        }
    for (int s = 0; s < kDemoCount; ++s)
        for (int t = 0; t < 2; ++t) {
            View v;
            buildDemo(s, t == 1, v);
            v.labelsInside = false;
            const std::string path = dir + "/chords-" + kDemoStates[s] + (t ? "-F-light.png" : "-F-dark.png");
            if (!writeViewPng(path, v)) { error = "could not write " + path; return false; }
        }
    return true;
}

}  // namespace chordsgui
