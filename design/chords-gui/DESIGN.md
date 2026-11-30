# Leia window: design

The window of `Leia.exe` (`tools/leia_app_win.cpp`) is one hand-drawn pixel canvas,
drawn by `include/ChordsGui.h`. No Windows controls, no system fonts, no images from other products:
every pixel is placed by our own code, from our own font and our own icon grids. The same code draws the
live window, the mockups in `mockups/` and the self-test snapshots, so the mockups are what you get.

## Canvas and grid

- 720 x 640 canvas pixels at 1X, 16 colours (indexed). Six window sizes, in MENU: 1X, 1.2X, 1.5X, 2X,
  3X and 4X (saved as `zoom=1|1.2|1.5|2|3|4` in the settings file; an old in-between value such as 1.3
  opens at the nearest size). Nothing is ever stretched or smoothed: 1X, 1.2X and 1.5X are three drawings
  of the same design, each on its own whole-pixel grid with its own font ("Sizes" below), shown pixel for
  pixel; 2X, 3X and 4X show the 1X drawing with every pixel as a 2 x 2, 3 x 3 or 4 x 4 block. The app opens
  at the biggest size whose window fits the screen's work area (when the setting is unset, and when a saved
  size no longer fits). MENU lists every size, lights the current one and greys those that do not
  fit. Dragging the window's left, right or bottom edge or a bottom corner snaps it to the nearest size
  that fits (the play pad's edges too); the LAST line names the new size. With its frame the window is 736 x 648 at 1X,
  860 x 744 at 1.2X, 1104 x 967 at 1.5X, 1456 x 1257 at 2X, 2176 x 1866 at 3X and 2896 x 2475 at 4X. On a
  1024 x 768 screen (728 px usable) only 1X fits (exception 22); a 1080p screen takes up to 1.5X, 1440p
  up to 2X, 4K up to 3X.
- Layout D, "six cells on the twelve columns, names inside" (chosen 2026-11-22). One declared grid, the
  constants at the top of `include/ChordsGui.h`; `buildLayout()` places every box on it and `controls()`
  takes each control's box from `layout()`. Rules (TECH-WIKI
  `design/EURYTHMY_DESIGN_NECESSITY_20261121.md` and
  `design/USER_DESIGN_PRIORITIES_ERA_GRID_UX_20261101.md`, section 2): like goes with like, one grid,
  text exactly centred, every row filled edge to edge with equal gaps, equal margins, no 1 px drift.
  Every departure is one of the numbered exceptions below and is marked "Exception n:" in the code.

Columns. The twelve note tiles set them: a column is one tile, 55 px wide, every 59 px.

| Number | Value | Meaning |
|--------|-------|---------|
| kMargin | 8 | Left, right and bottom margin; content runs from x 8 to x 711 (704 wide) |
| colX(k) | 8 + 59k | Left edge of column k, k = 0..11 (8, 67, 126, ... 657) |
| kColW | 55 | Column width; 12 x 55 + 11 x 4 = 704 |
| cellX(k) | colX(2k) | A cell is two columns: 8, 126, 244, 362, 480, 598 |
| cellsW(n) | 114n + 4(n-1) | Width of n cells side by side: 114, 232, 350, ... 704 |
| kGap | 4 | Between boxes side by side, between rows, between tiles |
| kCtlH | 15 | Every control's height; capitals at y+4 (kTextDy) have 4 px above and 4 below |
| rowY(k) | 29 + 19k | Top of grid row k (kPitch 19 = 15 + 4) |
| kHeadH | 24 | Title bar rows 0-23, a line at y 24 |
| kLabelGap | 6 | From a lamp to its text, from the icon to the title |
| kPanelTextDx | 10 | Text in the display and the list starts 10 px into a column |
| kFootPitch | 12 | The three footer lines |
| Font | 5 x 9, 6 px advance | Text is 6n-1 px wide (always odd) |

Every box is one or more whole cells (a tile is one column). Every row is six cells: the first box starts
on the left margin, the last ends on the right margin, gaps are kGap. A picker or the name field shows its
name inside the box, in TEXT_DIM, then the value one character after the colon ("KEY: C", "SCALE: Major");
buttons, radios and tick boxes carry their own words. There are no label rows, so the rows follow one
another on the 19 px pitch.

Sizes. The numbers above and the rows below are the 1X drawing. 1.2X and 1.5X are drawn again on the same
rules (twelve columns, six cells, one gap, one row pitch, every edge on the grid, the same exceptions) with
the numbers below. Every number of every size is in one table, `kMetrics` in `include/ChordsGui.h`;
`gridOk()` there and `tests/test_chords_gui.cpp` check the rules at each size.

| Number | 1X | 1.2X | 1.5X |
|--------|----|------|------|
| Canvas | 720 x 640 | 844 x 741 | 1088 x 975 |
| Margin | 8 | 10 | 13 |
| Column width, every | 55, 59 | 65, 69 | 83, 89 |
| Cell width | 114 | 134 | 172 |
| Gap | 4 | 4 | 6 |
| Control height, row pitch | 15, 19 | 18, 22 | 23, 29 |
| Top of grid row k | 29 + 19k | 33 + 22k | 43 + 29k |
| Title bar height, icon | 24, 16 | 28, 20 | 36, 24 |
| Font, letter step | 5 x 9, 6 | 6 x 10, 7 | 7 x 13, 9 |
| Capital, width x height | 5 x 7 (0.71) | 6 x 8 (0.75) | 7 x 10 (0.70) |
| Lowercase height | 5 | 6 | 7 |
| Rows below the baseline | 2 | 2 | 3 |
| Width of n letters | 6n - 1 | 7n - 1 | 9n - 2 |
| Footer line pitch | 12 | 14 | 18 |
| Dot of the chord name | 2 x 3 | 3 x 4 | 4 x 5 |
| Play pad canvas | 372 x 236 | 448 x 275 | 548 x 360 |

Rules that hold at every size: a lamp is the capital height less 2 and sits centred on the capitals; a
tick box is the capital height plus 2; the status lamp is the capital height; a value starts one whole
letter step after its "NAME:"; the title icon is centred in the title bar; the lamp and the tick box keep
one gap to their label. Text is centred by its capitals: in a control, in the title bar, the five lines of
the display, the two lines of the play pad's display; where the room is an odd number of pixels the spare
pixel goes below the text. The canvas height is the last footer line plus the letter box plus the margin.
The big chord name keeps the 5 x 9 letter shapes at every size and grows by its dots. With their frames
the windows are 736 x 622, 860 x 714, 1104 x 927, 1456 x 1205 (2X), 2176 x 1788 (3X) and 2896 x 2371 (4X).

The letters keep one shape at every size (redrawn 2026-11-28). A 1X capital is 5 wide and 7 tall. The first
1.2X and 1.5X fonts had capitals of 5 x 9 and 7 x 11: the same width as 1X or nearly, but taller, so the
text looked stretched upward. The capitals are now 6 x 8 and 7 x 10, within 0.05 of the 1X width to height
of 0.71, the lowercase letters are the same share of a capital, and strokes stay 1 px;
`tests/test_chords_gui.cpp` checks all three for every drawn size. The letter box lost one row (10 rows
for 11, 13 for 14), so the canvases are one row shorter than before (675 for 676, 888 for 889, the 1.5X
play pad 360 for 361): the height rule above is kept and the number follows it.

The even width at 1.2X: a 6-wide letter has no middle column, so a letter with a centre stem (I, T, Y, 1,
i, l, m, w, and ! ' + |) cannot be symmetric at full width. Those letters are drawn as the 5-wide 1X form
in the first five columns, with the stem on the third and the sixth column left empty. The other two ways
were drawn and rejected: a stem one pixel off-centre under a full-width bar reads as a slanted letter, and
a 2 px stem reads as bold next to the 1 px strokes. The empty sixth column is not part of the letter:
where such a letter ends a centred label it is left out of the label's width (`spareColumn()` in
`include/ChordsGui.h`), so "CHORD SELECT" sits centred as it does at 1X.

Rows, top to bottom (y of the row's top edge):

| y | Row | Cells |
|---|-----|-------|
| 0-24 | Title bar | icon and title over cells 0-1; MENU one cell in cell 5 (its pop-up drops from the bar's bottom line; see "Pop-up menus"); cells 2-4 empty |
| 29 | Ports | KEYBOARD IN 2, SEND TO 2, NEVER SEND tick box 2 |
| 48 | Status line | lamp and text |
| 67-138 | Display | 72 px (four rows less a gap): chord name, function, SENT; mode, key, keys, ports, PLAYING from cell 4 |
| 143 | Key row | KEY 1, SCALE 2, OFF 1, SMART 1, FREE 1 |
| 162 | Play row | VOICING 2, KEYS 2, BASS 1, LATCH 1 |
| 181 | SMART row | EXTENSIONS 2, RANGE 2, LEAD TO 1; cell 5 empty (exception 21) |
| 200 | FREE row | FAMILY 2, SNAP TO KEY 1; cells 3-5 empty (exception 22) |
| 219 | STRUM row | LENGTH 1, DIRECTION 2, RATE 1, SYNC 1 (interim place, M132), STRUM 1 (exception 13) |
| 238 | Caption line | |
| 257-309 | Note tiles | twelve tiles, 55 x 53 (three rows less a gap), one per column |
| 314 | List title | |
| 333-480 | Chord list | 704 x 148 (eight rows less a gap): 13 rows of 11 px, 10 px scroll bar |
| 485 | Actions | RESET NOTE, RESET ALL, PANIC, PIN LAST, UNDO PIN (UNDO LOAD after a preset load), CLEAR PINS: one cell each |
| 504 | Last played | LAST PLAYED: (dim text) in cell 0, the last five chords in cells 1-5 |
| 523 | Sketch actions | the sketch header text 2 (exception 18), ADD TO SKETCH 1, PLAY PREVIOUS 1, PLAY NEXT 1, UNDO 1 |
| 542 | Sketch cells | `<` one column, eight cells one column each, `>` one column, REDO 1 |
| 561 | FITS NEXT | FITS NEXT: (dim text) in cell 0, five suggestions in cells 1-5 |
| 580-600 | Footer | LATEST and HINT on a 12 px pitch, names on column 0, values on column 1; bottom margin 8 |

The window is 609 px tall at 1X, and one height at every size: the sketch is always shown (Q230 A).

Columns line up down the window: SAVE sits under LEARN; MENU heads the right-hand column, over FREE, LATCH,
STRUM, CLEAR PINS, CLEAR and DELETE, so the title bar's one button ends on the right margin like
every row below it, and the title on the left and MENU on the right frame the bar; the mode
words in the display sit on columns 8, 9 and 10; the list's name, function, use and tag columns start
10 px into cells 0, 1, 2 and 4, like the display above it.

- Labels inside buttons, radios (lamp + label) and toggles (check box + label) are centred as a group.
- Arrow keys pick the nearest control in that direction (centre to centre along the arrow, plus twice the
  sideways gap), skip anything more than 45 degrees off the arrow, and prefer a control level with the
  current one. Tab order is the `Ctl` enum order, row by row.
- Buttons are 1 px LINE outline with a 1 px bevel (FACE_HI top-left, FACE_LO bottom-right; swapped when
  pressed). Disabled controls are a FACE/BG checker dither: single pixels that change colour at every
  pixel across and down, drawn afresh at each drawn size (at 2X to 4X each one is a whole block, like every
  other pixel). At 1.2X and 1.5X the checker starts from each box's own corner, so every tile and control
  wears the same pattern and a tile's left and right edges match (`testDither`); 1X keeps its checker
  on the canvas's own pixels. Radios show a 5 x 5 lamp, toggles a 9 x 9 check
  box (the check mark has an even height: 1 px above, 2 below).
- Keyboard focus is a marching 2-on/2-off ACCENT/LINE rectangle 2 px outside the control, always drawn,
  and the FOCUS line at the bottom says what the focused control does.

### Exceptions

1. Title bar: 24 px tall; its one 15 px button, MENU, sits at y 4 (4 px above, 5 below), not on a grid row.
   The bar is the only row not filled edge to edge: it holds the title and one button, nothing in cells 2-4.
2. The title starts at x 30, after the 16 px icon and a label gap, not on a column.
3. Status line: the 7 x 7 lamp sits on column 0; its text follows at x 21, not on a column.
4. Footer lines use a 12 px pitch and list rows 11 px, not the 19 px row pitch.
5. One- and two-cell boxes are even widths (114, 232) and text is always odd, so centred text cannot be
   exact: the spare pixel goes to the right of the text.
6. The NEVER SEND TO THE INPUT KEYBOARD tick box is the only two-cell toggle. It is on by default and saved
   as `protectinput=on|off` (a bad value or a missing line means on). Its tests cover on, off, a bad value
   and a missing key.
7. Pickers are one or two cells wide, not one size per kind: the wider ones hold long values.
8. The list's current-row mark ">" sits at x 11, in the 10 px before the first text column; tile names of
   9 letters are squeezed 1 px per letter to fit 55 px.
9. The list box is eight grid rows, but shows 13 rows of 11 px.
10. The MIDI readout is one sunken cell of short text for the control the PEDAL OR KNOB FOR picker
    chooses; the picker beside it names the job, so the cell has no label of its own. It shows the control and its
    last value ("K5", "CC 20 CH 2 =100", "TURN K5", "LEARNING", "NONE"), or "OFF: PASSES" in OFF,
    where every control goes to the music program. The long description moves to the FOCUS line when
    LEARN, CLEAR or the picker has the focus.
11. LEAD TO is a one-cell picker; its box shows only the numeral (exception 14).
12. From 2X up the window (1456 x 1257 with its frame at 2X) is taller than a 1080p screen less its
    taskbar; those sizes are greyed in MENU there and the app opens at 1.5X. At 1.5X a control is
    23 px and its capitals 10, so they have 6 px above and 7 below (the spare pixel goes below, as in the
    1X title bar); at 1X and 1.2X the capitals are exactly centred.
13. Arrow and Tab order follow the rows: MENU (the title bar) comes first, then row by row; STRUM has its
    own row under the FREE row (LENGTH, DIRECTION, RATE, SYNC, STRUM), so Tab goes SNAP TO KEY, LENGTH,
    DIRECTION, RATE, SYNC, STRUM, then the tiles. SYNC (SYNC TO TEMPO, M132) picks RATE's unit: on, note values at
    the clock's tempo or TEMPO's; off, milliseconds. Rule: TEMPO and TAP are the internal clock; Leia sends no
    clock. With CLOCK IN set to any port they are greyed (M132, M136), whether or not its clock runs; they are
    editable only with CLOCK IN at NONE. While greyed, TEMPO shows the clock's BPM while it runs and the last
    clock tempo after it stops or is lost (Q219). Its cell 4 is an interim place until the sections layout
    (proposals r2) is decided. The STRUM switch sits last, beside SYNC, the way BASS and LATCH end the play row
    and LEAD TO the SMART row: a row's settings come first and its on/off switch closes it on the right, and
    STRUM stays in cell 5 under LATCH and MENU (M109). Up and Down step over a row whose every control the mode greys out (the
    FREE row in SMART, the SMART row in FREE), so Down from EXTENSIONS reaches RATE in SMART and Up from
    FAMILY reaches VOICING in FREE; Tab still stops on the greyed controls. OFF greys neither row.
14. Short forms in the boxes. With the name inside, a one-cell picker has room for 8 characters after
    "RANGE:" and 6 after "LEAD TO:", so three values have a short form in the box; the menu that opens
    from the box keeps the full text:
    - VOICING is named "VOICE" in its box ("VOICE: Rootless"); the control and its help keep "VOICING".
    - RANGE "In key + spice" shows "Spice" ("In key" and "Anything" fit as they are).
    - LEAD TO shows the numeral only ("LEAD TO: III" for "III (F#quartal)"); the chord stays in the menu.
    - STRUM LENGTH "ONE STEP" shows "STEP" ("LENGTH: STEP", Q221 A); "RING" fits as it is.
15. A note tile whose key is pinned gets a 3 x 3 ACCENT square 3 px right of its lamp, off the grid: it is
    a mark on the tile, not a control.
16. The Trail caption is one text row split in two halves on column 6: the Trail's description on cells
    0-2 in TEXT_DIM, the pinned keys ("PINNED: E4 Em7, A4 Am7") on cells 3-5, cut to fit.
17. The pop-up menus have their own exceptions, listed under "Pop-up menus" below.
18. The sketch header is dim text over cells 0-1, like LAST PLAYED: and FITS NEXT:, not a control: it
    takes no focus, Tab and the arrows pass it by, and a click on it does nothing. It says where the sketch
    stands in text that fits two cells: "SKETCH EMPTY: PLAY, THEN ADD" or "SKETCH 3/11: Am7, PAGE 1/2" (a
    long chord name cuts the page off with "..."). The sketch is always shown (Q230 A): there is no
    show/hide button, key, menu item or setting, the window has one height at every size, and an old
    `drawer=` line in the settings file is read and dropped, so `drawer=closed` loads with the sketch
    shown. With no suggestion, the FITS NEXT row is one dim line ("PLAY A CHORD TO SEE WHAT FITS NEXT") in
    place of five blank cells. The sketch cells and the two page arrows are one column wide each (a note
    tile's width), so `<`, eight cells and `>` fill columns 0-9 and REDO takes cell 5.
19. PEDAL OR KNOB FOR is the only three-cell picker: its name with its longest value ("PEDAL OR KNOB
    FOR: CHORD SELECT") needs three cells. It replaced three radios, so the MIDI row still ends with the
    readout, LEARN and CLEAR one cell each. The mouse wheel steps it.
20. A saved cell's name is squeezed 1 px per letter when too long, and cut with "..." only when squeezing
    is not enough; WHAT FITS NEXT cells do the same.
21. The SMART row leaves cell 5 empty: EXTENSIONS and RANGE need two cells each for their longest values
    and LEAD TO one, and STRUM, which had that cell, moved to its own row (strum-plan.md 1.9). The empty
    cell keeps the row on the grid; nothing is stretched to fill it.
22. The FREE row leaves cells 3-5 empty: it holds only FAMILY (two cells) and SNAP TO KEY (one). The STRUM
    controls are not put there, because the FREE row is greyed in SMART and STRUM works in every mode.
    The STRUM row costs one row step (19 px at 1X): the window is 609 px at 1X, 705 at 1.2X and 928 at
    1.5X. With its title bar and borders (Windows `AdjustWindowRect`, measured 2026-11-29 at 100% scaling)
    it is 648, 744 and 967 px tall outside, so on a 1024 x 768 screen (728 px usable under a 40 px
    taskbar) 1X fits and 1.2X is 16 px too tall: MENU greys 1.2X there and the app opens at 1X; a 1.2X
    picked on a bigger screen is still shown, and the LAST line says how much too tall it is.

### Variant F (mockup only)

`View.labelsInside = false` draws variant F, "labels above": each named row gets a label row above it, the
names sit flush with the left edge of their boxes in TEXT_DIM, the boxes show the full values, and the
window is 735 px tall (five label rows more). It exists only for comparison images; the app always draws
D. Its rows: ports 48 (labels at 29), status 67, display 86, key 181, play 219, mode 257, caption 276,
tiles 295, list title 352, list 371, actions 523, Trail caption 542, Trail 561, MIDI 580, presets 618,
memory actions 637, memory cells 656, WHAT FITS NEXT 675, footer 694.

- `tests/test_chords_gui.cpp` checks all of this in both layouts at each drawn size (1X, 1.2X, 1.5X) and each multiple, 1 to 4 (`checkGrid`): every box
  on a column edge and a grid row, kinds at their declared sizes, rows filled with kGap gaps, labels flush
  above their boxes (F), the exceptions above, text on the column positions (`testTextGrid`), centred text
  by pixels (`testCentred`), and every value of every picker with a fixed list fitting its box over every
  key and scale, with the short forms in D (`testPickerFit`). Port and preset names are the system's or
  the user's, so no width is promised for them.

## Palettes

Each theme has exactly 16 colours; every pixel of a theme uses only that theme's 16
(`tools/chords_gui/check_palette.js` enforces it on the mockups and on the app's snapshots).

| # | Role | Dark | Light | Used for |
|---|------|------|-------|----------|
| 0 | LINE | `#000000` | `#141414` | outlines |
| 1 | BG | `#101215` | `#b4b0a4` | window background |
| 2 | FACE | `#1f2227` | `#c9c4b6` | button faces, panels |
| 3 | FACE_HI | `#3a3f47` | `#eae6da` | bevel light edge, inside of working pickers and fields |
| 4 | FACE_LO | `#0a0b0d` | `#7a766a` | bevel dark edge |
| 5 | TEXT | `#d8dce0` | `#18181a` | labels |
| 6 | TEXT_DIM | `#a8acb0` | `#45423b` | hints, disabled text |
| 7 | HEAD | `#5c1812` | `#24306a` | title bar, list group headers |
| 8 | HEAD_TEXT | `#f0ece4` | `#f2eee2` | text on HEAD |
| 9 | DISP_BG | `#050807` | `#a8b86a` | display background |
| 10 | DISP_OFF | `#102620` | `#98a85e` | unlit display dots |
| 11 | DISP_MID | `#2f9c84` | `#3c4621` | dim display text |
| 12 | DISP_ON | `#72f2d2` | `#1c2410` | lit display text |
| 13 | ACCENT | `#f0a032` | `#b44817` | focus ring, lamps ("on"), caret, selected key |
| 14 | OK | `#58d068` | `#287933` | status LED: running |
| 15 | ERR | `#ff4a36` | `#b82418` | status LED: problem |

Contrast (`check_palette.js` checks it too, sRGB relative luminance as in WCAG 2): text at least 4.5 to 1 on
BG, FACE and FACE_HI (TEXT, TEXT_DIM), on HEAD (HEAD_TEXT) and on the display (DISP_ON, DISP_MID); lamps
(ACCENT, OK, ERR) at least 3 to 1 on FACE. ACCENT is never used for letters: an "on" button is sunken
with an ACCENT lamp before its label (left out when lamp and label do not fit), and the label stays TEXT.

Dark is a graphite panel with an oxblood title bar and a teal vacuum-fluorescent display. Light is a
warm grey panel with a navy title bar and a green reflective LCD. The Windows title bar follows the theme
(DWM dark-mode attribute). First run follows Windows' own app theme (`AppsUseLightTheme`); after the user
switches, the choice is saved as `theme=dark|light`.

## Type

- One font per drawn size, the same letter shapes: `font/font-5x9.txt` for 1X (and 2X to 4X),
  `font/font-6x10.txt` for 1.2X (7 px advance, capitals 6 x 8) and `font/font-7x13.txt` for 1.5X (9 px
  advance, capitals 7 x 10). The 1X font: 5 x 9 glyphs on a 6 px advance (7 rows above the baseline, 2 below),
  codes 32-126 plus five app glyphs (127 degree, 128 half-diminished o-slash, 129/130 triangles,
  131 check). Drawn by hand for this project on 2026-11-21, not derived from any other font; licence: the
  project's own. `tools/chords_gui/gen_font.js` turns it into `include/ChordsGuiFont.h`.
- Big display text reuses the same glyphs as a dot matrix: each font pixel becomes a 2 x 3 dot on a 3 x 4
  pitch (18 px per character, 36 px tall), and unlit dots are drawn in DISP_OFF like a real tube. 1.2X and
  1.5X keep the 5 x 9 shapes and use bigger dots (3 x 4 on a 4 x 5 pitch, 4 x 5 on a 5 x 6 pitch).

## Icon

No letters: the mode is the shape. The icon is a stylized chord glyph, noteheads stacked on one stem in a
display-coloured frame. SMART = a triad on one stem plus a sparkle at top left (the app icon), FREE = the
same triad without the sparkle, OFF = a single dim note on its stem.
Hand-drawn grids at 16, 24 and 32 px in `icon/icon-<mode>-<size>.txt`; `tools/chords_gui/gen_icon.js`
builds the PNGs in `icon/png/` (`icon-<mode>-<px>-<light|dark>.png`, and `icon-preview.png` with four bands: light icons on the
light and on the dark background, dark icons on the dark and on the light background), one .ico per mode and
theme in `tools/chords_gui/` (`leia-<mode>-<theme>.ico`, 16, 24, 32, 48, 256 px) and `include/ChordsGuiIcon.h` (the logo in the
title bar). `tools/chords_gui/leia.rc` puts them in the exe as icons 1 to 3 (SMART, OFF, FREE in the light
colours) and 4 to 6 (the same in the dark colours). The exe, the window, the taskbar and any shortcut
to the exe use icon 1, the light SMART icon. The tray icon follows the app's light or dark setting
(icons 1 to 3 or 4 to 6), swaps with the mode and switches at once when the theme changes.

## Controls

| Control | What it does |
|---------|--------------|
| Logo | Switch between the dark and the light theme (the same as MENU > DARK / LIGHT) |
| MENU | A pop-up Leia draws itself ("Pop-up menus" below) in three groups. VIEW: DARK or LIGHT, then the window sizes 1X, 1.2X, 1.5X, 2X, 3X and 4X (the current one lit, sizes too big for the screen greyed). TOOLS: PLAY PAD (ticked while the play pad is open; see "Play pad" below). APP: two options ticked while on, REMEMBER SETTINGS (on by default: the settings file is loaded at start and saved; off: the next start uses the defaults and only the two option lines are written) and STAY IN TRAY (off by default: the close button quits; on: it hides to the tray and the chords keep running; the tray icon or its SHOW WINDOW brings it back, its QUIT quits) |
| KEYBOARD IN | The keyboard to read (MIDI input) |
| SEND TO | Where chords go: the loopMIDI port your music program reads (never offers the input keyboard while NEVER SEND is ticked) |
| OFF | Every key and control passes through unchanged |
| SMART | Each note plays a chord that fits the key and scale |
| FREE | Every key plays the same chord shape on its own note |
| KEY | Home note of the key |
| SCALE | Scale the SMART chords come from |
| KEYS | Every key plays its own note, or the white keys play the scale |
| COLOUR | How rich SMART chords are: triads, 7ths, 9ths or lush (SMART only) |
| RANGE | Which chords SMART offers: in key, with spice, or anything (SMART only) |
| VOICING ("VOICE" in its box) | How the chord notes are spread |
| FAMILY | FREE: the family of chord shapes |
| SNAP TO KEY | FREE: move notes outside the key onto the nearest key note |
| Note tiles | Show each note's chord and function; click or Enter to list its chords below |
| Chord list | Chords for the chosen note, grouped; Up/Down to move, Enter or click to choose |
| RESET NOTE | The chosen note plays its default chord again |
| RESET ALL | Every note plays its default chord again |
| PANIC | Stop every sounding note |
| LEAD TO | SMART: add chords that lead into this chord of the key to each note's list |
| PIN LAST | Pin the last chord you played to its key: that key then always plays exactly those notes |
| UNDO PIN | The last chord's key goes back to what it had before its last pin or unpin (one step) |
| CLEAR PINS / CONFIRM | Unpin every key: the first press turns it into CONFIRM, the second unpins; any other button cancels |
| Trail cells | The last six chords played, newest on the left. Click (or Enter/Space) pins that chord to its key and plays nothing; on a cell whose chord is pinned it unpins. Pinned cells are drawn lit |
| PEDAL OR KNOB FOR | Which of the eight jobs (CHORD SELECT, PIN LAST, UNDO PIN, STORE, NEXT, PREVIOUS, PAGE <, PAGE >) the MIDI readout, LEARN and CLEAR are about |
| MIDI readout | The control learned for the chosen job and the last value it sent, short: "K5 =100", "CC 64 CH 1 =127" or "NONE"; "OFF: PASSES" while chords are OFF, because then every control goes straight to your music program. The FOCUS line gives the full text |
| LEARN | Press, then move any knob, slider, wheel or pedal: it does the chosen job (Esc or LEARN again cancels) |
| CLEAR | The chosen job has no control: that control goes to your music program again |
| BASS | Add the root an octave below |
| LATCH | Chords keep sounding after you let go, until the next one |
| STRUM | Play chord notes one after another (RATE, DIRECTION, LENGTH); RATE is in note values with SYNC (SYNC TO TEMPO) on, at the clock's tempo or TEMPO's, else in milliseconds |
| PRESET | Load a preset: USER (the saved ones) or a built-in group, each a list of at most 24 that Leia draws itself ("Pop-up menus" below; docs\PRESET_LIBRARY.md, "The PRESET picker"); the wheel steps through them |
| NAME | Type a preset name; Enter saves |
| SAVE / OVERWRITE | Save under the typed name, With KEY or Without KEY (a small menu asks; Enter in NAME saves the ticked way); reads OVERWRITE when that name is already saved, and only then replaces it |
| DELETE / CONFIRM | Delete the preset of the typed name: the first press turns it into CONFIRM, the second deletes; any other button cancels |

Keyboard: Tab / Shift+Tab move through every control, arrows move to the nearest control in that
direction (Up/Down move inside the list when it has focus), PgUp/PgDn/Home/End page the list,
Enter or Space presses. Mouse wheel scrolls the list or steps a picker (not KEYBOARD IN or SEND TO); over PRESET it loads the next or previous preset.
In the NAME field, keys type the name (letters, digits, spaces and most punctuation; not `< > : " / \ | ? *`),
Backspace deletes, Space types a space and Enter saves.

The NAME field is the one edit box: an inset box like the knob readout, the name's last characters always
visible, an ACCENT caret when focused, and a TEXT_DIM placeholder "type a name" when empty.

## Chord memory: Trail and pins

The Trail is the last 64 chords played, kept in memory only (`include/ChordTrail.h`); the window shows
the newest six. The same chord twice in a row is one entry. A pin (`include/ChordPins.h`) ties exact
notes to one key: in SMART and in FREE that key then plays those notes and nothing changes them, not the
key, scale, voicing, BASS, family, shape or CHORD SELECT. Every key has one level of undo. Pins are saved
in the settings file as `pin=<key>:<notes>` lines (MIDI note numbers) with an optional
`pinname=<key>:<name>`; a line that does not read correctly is skipped. Presets do not keep pins.

There is no "hold a key to pin" gesture: holding a chord is normal playing and would pin by accident,
and PIN LAST already pins with one press.

## Saved list

The saved list (`include/ChordMemory.h`, stages in `docs/CHORD_MEMORY_STAGES_2_4.md`) keeps chords in
order, up to 9999; an item is exactly the notes that were played. The window shows one page of eight.

- **STORE** appends the chord played last. `<` and `>` turn the page; a hatched arrow has no page that way.
- **Sounding.** A memory cell, a WHAT FITS NEXT cell, PREVIOUS and NEXT sound only while held: mouse down
  to mouse up, or Enter/Space down to up on the focused control. Keys 1-8 (main window only) hold the
  cells in view; a key's auto-repeat never retriggers. The hold also ends when the window loses the
  mouse capture or the focus, so nothing is left sounding. Holding a memory cell, PREVIOUS or NEXT makes
  that item current (lit); a WHAT FITS NEXT cell sounds and stores nothing.
- **PREVIOUS / NEXT** step the current item and turn the page with it; they wrap at the ends unless
  MENU > SAVED LIST > WRAP AT THE ENDS is off.
- **Always shown.** The sketch cells and FITS NEXT are always in the window (Q230 A); the header
  (exception 18) is text that says where the sketch stands, not a button.
- **Editing.** Right-click (or the menu key on) a saved cell opens its menu, titled "<n> OF <count>:
  <chord>": INSERT LAST PLAYED HERE, REPLACE WITH LAST PLAYED, MOVE LEFT, MOVE RIGHT, DELETE. On a focused
  cell Delete removes the item and Ctrl+Left / Ctrl+Right move it one place, the focus following. UNDO
  LIST and REDO LIST (Ctrl+Z, Ctrl+Y outside the NAME field) step through stores, inserts, replaces,
  deletes, moves and clears. Nothing asks first, because everything can be undone.
- **WHAT FITS NEXT** ranks six chords of the current key, scale and colour after whichever happened
  last: the chord played, or the saved item chosen. Each cell shows its numeral and name (exception 20).
- **Settings.** `memitem=` lines (one per item) and `memwrap=on|off` in the settings file; presets never
  read or write them, and loading a preset leaves the list alone.
- **Export.** MENU > SAVED LIST > EXPORT .MID and EXPORT SHEET (a text chord sheet) open the export
  panel in MENU's place: TEMPO (-10, -1, +1, +10; 20-300 BPM), STEP (EACH SAVED CHORD) (1, 2 or 3 beats,
  1, 2 or 4 bars), MIDI CHANNEL 1-16 (greyed for the sheet), SAVE AS... and CANCEL. SAVE AS... opens
  Windows' save dialog in `exports` next to the settings file with `saved-list-<yyyymmdd>-<hhmmss>`
  filled in. The options are kept as `export=` in the settings file (not while REMEMBER SETTINGS is
  off), never in presets. The LAST line names the file written.

## Learned pedals and knobs

Each job can be given any one MIDI control (a knob, slider, wheel or pedal), and one control does one
job. CHORD SELECT (`include/MidiLearn.h`) is never guessed. On a fresh start it waits for K5: the first
knob CC that is not one of the stock K1-K4 CCs (7, 8, 14, 15 on channel 1) or a standard controller
(bank, mod wheel, breath, volume, pan, expression, sustain and the other pedals, data entry, RPN/NRPN,
channel mode) is taken as K5. LEARN takes the next control that moves, of any kind. That one learning
move still passes through to your music program; after it, CHORD SELECT no longer reaches it. A control
that only ever sends 0 and 127 is a switch pedal: each press steps the chord once. Any value in between
shows it is a knob, and from then on it steps by travel. A relative (endless) encoder is found from
its values, since an ordinary knob never sends the same value twice in a row except at 0 and 127: a
repeated 1-15 means two's complement (1 = one click clockwise, 127 = one click counter-clockwise), a
repeated 49-79 means offset 64 (65 clockwise, 63 counter-clockwise). It then steps once every two
clicks. Until the repeat is seen, a counter-clockwise two's complement turn (127, 127, ...) looks like
a knob held at its top and steps the wrong way once. Relearning or CLEAR starts again as an ordinary knob.

The seven button jobs work like buttons: a value above 63 is a press. Their learning move and every
later move are kept from your music program, except in OFF, where everything passes through.
The learned controls are saved in the settings file (`keepcc=<cc>,<channel>`, `undocc=`), not in presets.

## Presets

A preset is the chord setup in the settings file's own lines, saved as `presets\<name>.ini` next to the
settings file (`include/ChordPresets.h`): key, scale, colour, range, voicing, LEAD TO, mode, family and
shape, snap, keys layout, bass, latch, strum, every note's chosen chord. Not CHORD SELECT, the learned pedals and knobs, PIN LAST, UNDO PIN or the pads, which belong to the keyboard, and not the pins. Left out on purpose: the MIDI ports and OFF (a preset never changes where notes come
from or go to, and never switches the chords on or off) and the window lines (theme, zoom). Names are
made file-safe (forbidden characters dropped, spaces and trailing dots trimmed, at most 32 characters,
Windows device names such as CON or NUL refused). Loading first releases every sounding and latched
note on the window thread, so nothing hangs. The settings file remembers the last preset as
`preset=<name>`; it is shown again at start if the file still exists.

## Play pad

MENU > PLAY PAD opens a second, small window, "Leia play pad" (`include/PlayPadGui.h`, behaviour in
`docs\QWERTY_MODE_DESIGN.md`, Step 1): while it is the window in front, the PC keyboard plays notes into
the chords exactly as the MIDI keyboard does, for any music program. It is always on top, has the normal
Windows title bar and close button, opens under the main window's left edge, follows THEME and ZOOM, and
is reopened at start when it was open at quit (`keys=pad`), except when Leia starts in the tray.

- **Grid.** The pad keeps the main window's rows (15 px controls on a 19 px pitch, 4 px gaps, 8 px
  margins) and declares one column unit of its own: the key cap, 26 px wide on a 30 px pitch, twelve
  across (the upper row's white keys), so the pad is 372 x 236 canvas pixels. Black keys sit half a pitch
  (15 px) right of the white key below them, as the number row sits over the letter row on a PC keyboard.
  Its three buttons each span three key pitches (86 px; PLAY KEYS spans two of those), so every edge lies
  on the key grid. The same 16-colour palettes; mockups `pad-playing-*`, `pad-behind-*`.
- **Rows.** Row 0: PLAY KEYS (switch), OCTAVE -, OCTAVE +. Rows 1-2: a display box like the main one,
  with the last chord and its notes, then the first note of each row, the velocity, the Shift velocity
  and LATCH. Rows 3-8: a caption and the two key rows, upper (Q to ], black keys 2 3 5 6 7 9 0 =) and
  lower (Z to /, black keys S D G H J L ;). A sounding key is drawn pressed with an ACCENT letter.
- **Key help.** From row 9's text slot, a table of two columns (six key pitches each) and four lines
  on the main window's 12 px foot pitch. Each entry is the key in full-contrast TEXT with a colon, then
  what it does in TEXT_DIM, starting three key pitches into the column, so keys and descriptions each
  start on one grid line. Both are the normal weight: a doubled-pixel bold was tried and was too heavy.
  Lines are grouped by job: choosing a chord (UP/DOWN, LEFT/RIGHT), pins (ENTER, BACKSPACE), playing
  (SHIFT, NUM -/+), stopping (the panic key, ALT+F4).
- **Keys.** Keys count only while the pad is in front; nothing listens system-wide. Mapped keys type
  nothing (`WM_CHAR` swallowed) and Alt+letter neither beeps nor opens a menu, but Alt+F4 and Alt+Space
  stay Windows' own. Losing focus, an Alt key-up, PLAY KEYS off and closing the pad end every note the
  keys started. Up/Down step CHORD SELECT, Left/Right the list group, Enter is PIN LAST, Backspace UNDO
  PIN, numpad -/+ the octave, Shift the accent velocity, Pause (and an optional second key) all notes off.
- **Settings.** `keys=off|pad`, `keyslayout=piano`, `keysoctave=0-8` (3: Z is MIDI note 48),
  `keysvelocity=1-127` (100), `keysaccent=1-127|off` (127), `keyspanic=` and `keyspanic2=` (a key name:
  pause, scrolllock, escape, insert, delete, home, end, pageup, pagedown, f1-f12; `none` for the second).
  Written with the window lines, kept only with Remember settings on, never in presets.

## Pop-up menus

MENU, the PRESET picker and the tray icon's right-click menu are drawn by Leia itself
(`include/PopupMenuGui.h`), not by Windows: the same 16 colours, pixel font, bevels, lamps and tick boxes
as the window, at every size from 1X to 4X, so `check_palette.js` checks their pictures like any other.
The app shows each in a borderless window of its own (`tools/leia_app_win.cpp`, `runMenu`) that holds the
mouse while it is open.

- **One panel rule.** A raised bevel (the window's frame line, a light top-left edge, a dark bottom-right
  edge) around the face colour. Rows sit on the window's row pitch and columns on its column pitch,
  counted from the panel's content corner. The free sides have the window's margin inside; the side
  that meets what opened it (the title bar for MENU, the PRESET button) shares that line, and the first
  row sits one gap inside it, so the menu's rows land on the window's own rows.
- **Text.** Everything in capitals. A group label is TEXT_DIM centred between two equal etched rules
  that reach its slot's edges, "---- VIEW ----" (M106: VIEW, TOOLS, APP; MODE, MUSIC, TOOLS, APP; PRESET's
  GROUPS and PRESETS IN; HELP's titles); each gap is the label gap, the spare odd pixel goes into the right
  gap, and a label too long for two rules of at least one gap keeps the old form, text left and one rule to
  the right. List headings (bands over a list's rows: PRESET's groups, HELP's parts, CHORDS FOR) keep their
  text left, on the rows' text column; a caption is TEXT_DIM alone (KEY, SCALE,
  MIDDLE C NAME, and the line saying what OFF does).
- **MENU.** Under the title bar, flush with the window's right edge, six columns wide (the window's last
  six), so its columns are the window's columns 6 to 11. VIEW: DARK | LIGHT, then the six sizes. TOOLS:
  PLAY PAD. SAVED LIST: WRAP AT THE ENDS | CLEAR LIST, EXPORT .MID | EXPORT SHEET (the last three greyed
  while the saved list is empty), OPEN EXPORTS FOLDER. MIDI: `-` KEYBOARD CHANNEL n|ANY `+`, `-` SEND
  CHANNEL n|SAME `+`, then CLOCK IN (3 cells) | TEMPO (2) | TAP (1), then LOAD .SCL... | SAVE .SCL
  (SAVE greyed while there is no tuning table; Q237, Q252). APP: REMEMBER SETTINGS | X HIDES TO TRAY, OPEN LEIA ON STARTUP (the full width), then
  HELP | QUIT, the closing row, with no group label of its own, like the tray's APP row (Q236). A setting
  keeps it open (below); PLAY PAD, CLEAR LIST, OPEN EXPORTS FOLDER and QUIT close it, and the two
  exports open the export panel in its place.
- **Export panel.** The same six columns in MENU's place: TEMPO (-10, -1, the BPM readout, +1, +10),
  STEP (EACH SAVED CHORD) (six choices), MIDI CHANNEL (`-` n `+`, "NOT IN A SHEET" for the sheet), then
  SAVE AS... | CANCEL. Esc or a click outside closes it.
- **Saved-cell menu.** Right-click or the menu key on a saved cell: a title row "<n> OF <count>: <chord>",
  then INSERT LAST PLAYED HERE, REPLACE WITH LAST PLAYED, MOVE LEFT, MOVE RIGHT, DELETE (greyed where they
  cannot act), opened at the pointer or under the focused cell.
- **PRESET.** Cascading lists, each as wide as the PRESET button (two cells). A row is a lamp (lit along
  the path to the current preset), the name, and an arrow on a group. The first list opens under the
  button (above it when there is no room), sharing the button's edge line, flush with the window's left
  edge. A group's list opens beside it, to the right, or to the left where the screen ends, sharing the
  frame line, its first row level with the group's row and moved up by whole rows to stay on the screen.
  Hovering a group opens it; clicking a preset loads it.
- **Tray menu.** Six columns wide. MODE: OFF | SMART | FREE, then "OFF PASSES NOTES STRAIGHT THROUGH".
  MUSIC: KEY (the twelve notes), SCALE (the twelve scales), MIDDLE C NAME (C3 | C4 | C5). TOOLS: PLAY PAD
  | PANIC. APP: SHOW WINDOW | QUIT. It opens with its bottom-left corner at the pointer, moved to stay
  inside the screen's work area (at a smaller size when it would not fit), and closes on a click anywhere
  else.
- **Keys and mouse.** Arrows move to the nearest enabled cell (the same rule as the window: `arrowNext`),
  Enter or Space picks, Esc closes; in PRESET, Right opens a group and Left goes back a list. The mouse
  lights the cell under it. A click picks exactly the drawn cell: its corner pixels hit, the pixel past
  any edge does not. A greyed cell and the panel's frame pick nothing; a click outside every panel
  closes the menu.
- **Settings stay open.** A setting cell (MENU: DARK, LIGHT, a size, WRAP AT THE ENDS, a channel step, REMEMBER SETTINGS, X HIDES TO TRAY, OPEN LEIA ON STARTUP;
  tray: a MODE, KEY, SCALE or MIDDLE C NAME) applies at once and the menu stays open, drawn again with the
  new state lit and the same cell lit for the pointer and the keys. After a size change MENU is drawn at the
  new scale, still flush under the title bar at the window's right edge, and the pointer moves with the
  picked cell. An action closes the menu after it runs: PLAY PAD, PANIC, SHOW WINDOW, QUIT and a preset.
  Esc, a click outside and MENU again close it too. (`titleMenuKeeps`, `trayMenuKeeps` and `keepOpen` in
  `tools/leia_app_win.cpp`; the self-test changes the theme and the size in one open MENU and a MODE in one
  open tray menu, then closes each with Esc.)

### Pop-up exceptions

1. MENU's cells are three columns wide (half the menu), not one or two cells, so two options share a row.
2. The six sizes in MENU and the twelve notes in the tray's KEY are one column wide each, the width of a
   note tile.
3. The PRESET lists keep their own column grid: each list is two cells wide and starts where its parent
   ends (sharing the frame line), so from the second list on its columns are not the window's.
4. Flat note names keep a lowercase `b` (`Eb`, `Ab`, `Bb`) in otherwise capital text, as in the window.

## Names, ports and settings

- The app is called Leia everywhere the user can see: window title, tray, `Leia.exe`, the settings file `leia.ini`, the window class, the single-copy lock, the icons and the docs.
- **Default input.** With no saved choice the app takes the first MIDI input that is not loopMIDI and not
  the chosen output, or shows "No input chosen: pick a keyboard in KEYBOARD IN" when there is none. No
  keyboard model is built in. SysEx from any input passes through unchanged.
- **NEVER SEND TO THE INPUT KEYBOARD** (exception 6): on by default. While ticked, an output with the same
  name as the input (ignoring an "N- " prefix and upper or lower case) is refused and is not offered in
  SEND TO. Saved as `protectinput=on|off`; a bad value or a missing line means on. Presets never store it.
- **Old settings.** If `leia.ini` is missing and `mpk225-chords-app.ini` (the file of the earlier version) is next to the
  exe, it is loaded once and saved as `leia.ini`; the old file is kept. The `presets` folder sits next to the
  settings file under both names, so presets need no move.
- **MENU options** (REMEMBER SETTINGS, X HIDES TO TRAY). `remember=on|off` (on when missing) and `trayclose=on|off` (off when missing), written last
  under `# Options:`. The defaults keep the behaviour from before the options existed: settings are loaded and
  saved, and the close button quits. With `remember=off` a start reads only these two lines and keeps the
  defaults; saving then rewrites only these two lines and leaves every other line as it was, so Stay in tray
  when closed is never lost. Turning Remember settings off first saves the settings as they are at that moment.
  Stay in tray when closed hides with `SW_HIDE` when there is a tray icon and minimises when there is none
  (the same rule as minimise); the tray menu's Quit always quits.
- **Shared engine keeps its old namespace.** The engine headers shared with the firmware (`SmartHarmony.h`,
  `ChordEngine.h`, `VoicingPlanner.h` and similar) keep `namespace mpk225`; the app files say
  `using namespace mpk225;` once and show the name nowhere to the user.

## Checking

- `Leia.exe --selftest --snapshot DIR` writes every mockup plus `chords-live-dark.png` and
  `chords-live-light.png` (the real window after the self-test's steps) into DIR.
- `node tools/chords_gui/check_palette.js DIR` checks each file against its theme's 16 colours.
- The saved list: the mockups `chords-memory-*` show eleven items on two pages with item 3 held and
  WHAT FITS NEXT filled; every other mockup shows the empty list. Self-test step 34 drives STORE, the
  pages, holds by mouse and by key, NEXT and PREVIOUS with and without wrapping, Delete, UNDO and REDO,
  a WHAT FITS NEXT hold, the settings lines, a preset, both exports (into a temporary folder) and CLEAR
  LIST.
- `tests/test_chords_gui.cpp` tests the drawing, layout, focus order, list, settings lines and knob learn
  without Windows. `test_chords_gui.exe MOCKUPDIR REVIEWDIR` also writes the mockups and, into REVIEWDIR,
  every state in variant F plus `chords-overlay-D-*.png` and `chords-overlay-F-*.png`, the window with its
  12 column lines and its row lines drawn over it.
- The pop-up menus: `test_chords_gui` checks, at 1X, 1.2X and 1.5X, every cell's label (capitals, fits its
  room), its place on the grid, the hit at its corner pixels and the miss just past each edge, the keys
  (arrows, Enter, Esc, Right and Left in PRESET), a greyed size, the tray's contents and a PRESET list
  opening to the left at the screen's edge. The mockups are `chords-menu-*`, `chords-preset-menu-*` and
  `chords-tray-menu-*`. The self-test drives the real menu window off the screen with posted keys and
  clicks (MENU and PRESET).
- The play pad: `test_chords_gui` checks its key grid, its controls on that grid, that every text and
  every key-help entry fits its column, and the `keys*` settings lines; the mockups are `pad-playing-*`
  and `pad-behind-*`. Self-test step 33 drives the real pad window with the capture sender
  (focus, keys, autorepeat, Alt, latch, panic, OFF and FREE, settings, closing).
