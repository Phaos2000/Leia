# 13 - menus: MENU, PRESET drop-down, tray menu, saved-cell menu

Images: `design\chords-gui\mockups\chords-menu-dark.png`, `chords-preset-menu-dark.png`, `chords-tray-menu-dark.png`, `chords-saved-cell-menu-dark.png`. Code: `include\PopupMenuGui.h`, `include\PresetMenu.h`, `include\ChordsGui.h`.

## 1. Findings, ranked

1. **BLOCKS - the saved-cell menu header changes the chord.** The header `3 OF 12: AM7` (PopupMenuGui.h:291) prints the cell's `Am7` in capitals. To a musician, AM7 means A MAJOR 7, a different chord. Fix: chord names are the one exception to all capitals, everywhere they appear (menu header, status line, export sheet). The window cells already show `Am7`.
2. **BLOCKS - preset saving is hidden in plain sight and uses the overloaded word SAVE.** The row `PRESET: (none) | NAME: type a name | SAVE | DELETE` sits right above `SAVED LIST ... STORE`. A new user can't tell which SAVE fills which list. Nothing tells them what a preset keeps (it does not keep pins, the saved list, channels or the pedal/knob setup: guide lines 83, 109, 129) or that the KEY is optional (ChordsGui.h:1102). Fix: move SAVE, DELETE and NAME into the PRESET drop-down (section 2).
3. **CONFUSES - the PRESET drop-down mixes four kinds of group.** It has genres (JAZZ, GOSPEL, BOSSA, HIGHLIFE, FLAMENCO, KLEZMER, CELTIC), moods (SAD, DREAM), traditions (HYMN, CHANT, BYZANTINE, MAQAM, RAGA, GAMELAN, JAPANESE, ETHIOPIAN) and engine terms (sub-lists `LEAD-INS`, `PARALLEL CHORDS`). Like does not go with like. `USER (2)` has no header, while the rest sit under `BUILT-IN`. Fix: use `MY PRESETS (2)` (empty: `NONE YET`), then three headers: `STYLES`, `MOODS`, `TRADITIONS`. Rename the sub-lists `PARALLEL CHORDS` to `FREE MODE` and `LEAD-INS` to `LEAD TO`, so they match the control names. When the mouse rests on a preset, the status line says what it sets (`DORIAN, VOICE CLOSE, LEAD TO OFF, KEY NOT CHANGED`).
4. **CONFUSES - the saved-cell menu is invisible and vague.** Nothing tells you right-click exists, except the FOCUS hint when a cell has focus. `INSERT LAST PLAYED HERE` really puts the chord *before* the cell (test at leia_app_win.cpp:4946), and neither item names the chord. Fix: `PUT CMAJ7 BEFORE THIS` and `REPLACE WITH CMAJ7`, using the real chord in its own case. When nothing has been played yet, these two read `PLAY A CHORD FIRST` (still greyed). Add `RIGHT-CLICK A CHORD FOR MORE` to the saved-list header once the list is not empty.
5. **CONFUSES - MIDDLE C NAME exists only in the tray** (guide line 39). Someone who never opens the tray can't fix note names that disagree with their music program. Fix: put it in MENU > VIEW as a captioned row `MIDDLE C IS: C3 | C4 | C5`, and keep the same row in the tray.
6. **CONFUSES - MENU labels.**
   - The size row and the theme row have no captions, but the tray uses captions (KEY, SCALE). Add `COLOURS` and `WINDOW SIZE`.
   - `SEND CHANNEL SAME`: same as what? Use `SEND ON CHANNEL: SAME AS PLAYED`, and change `KEYBOARD CHANNEL 1` to `LISTEN ON CHANNEL 1`.
   - `X HIDES TO TRAY`: X reads as a letter. Use `CLOSE BUTTON HIDES TO TRAY`.
   - `WRAP AT THE ENDS`: use `AFTER THE LAST, BACK TO THE FIRST`.
   - `EXPORT .MID` and `EXPORT SHEET`: use `EXPORT MIDI FILE...` and `EXPORT TEXT SHEET...` (the "..." says a panel follows).
   - TOOLS holds one item. Rename the group `PLAY` to match the play-anywhere decision (section 2).
7. **CONFUSES - the tray menu lacks what a hidden-window user needs most:** PRESET, HELP and play-anywhere on/off. It has `PLAY PAD`, which is about to become a strip. Fix in section 2.
8. **POLISH - MENU and tray group order differ** (MENU: VIEW, TOOLS, SAVED LIST, MIDI, APP; tray: MODE, MUSIC, TOOLS, APP). Groups they share should keep the same names and order, with APP last in both and QUIT last in APP.
9. **POLISH - the MENU tooltip** (ChordsGui.h:1069) and the PRESET tooltip (1100, "USER (your saved ones)") are mixed case and will be stale after these moves. Rewrite both.
10. **Outside my angle, severe:** guide line 149 still allows `scrolllock` as a panic key, which clashes with the decided Scroll Lock play toggle. Remove it from the panic choices.

## 2. Where things go, and the proposed lower panel

**MENU** (Leia-drawn, top to bottom, 6-cell grid):
- `HELP`: `HOW LEIA WORKS` | `CONNECT TO A MUSIC PROGRAM`. Both open the decided help window, the second at the virtual-cable setup steps. HELP goes first because it is what a new user opens MENU for.
- `VIEW`: COLOURS `DARK | LIGHT`; WINDOW SIZE `1X ... 4X`; MIDDLE C IS `C3 | C4 | C5`.
- `PLAY`: `PLAY FROM PC KEYS (SCROLL LOCK)` | `SHOW PLAY STRIP`.
- `SAVED LIST`: as today, with the renames above.
- `MIDI`: the two channel rows, then `PEDALS AND KNOBS...` spanning 6 cells. It opens a Leia-drawn panel that lists all eight jobs at once (JOB 2 cells | CONTROL readout 2 cells, live as today | LEARN | CLEAR). That beats today's picker, which shows one job at a time. The MPK225 first-run prompt `TURN K5` moves to the status line.
- `APP`: as today, with the rename.

**PRESET drop-down**, new top section:
- `SAVE THESE SETTINGS AS A PRESET...` opens a small Leia-drawn panel, built like the export panel. It holds a NAME box, a `KEEP THE KEY` toggle and one line: `KEEPS MODE, SCALE, VOICE, KEYS, COLOUR, RANGE, LEAD TO, FAMILY. NOT PINS, SAVED LIST OR MIDI SETUP`. The buttons are `SAVE | CANCEL`, and SAVE becomes `REPLACE` when the name exists.
- When one of your own presets is loaded, the next items are `UPDATE "MY SONG"`, `RENAME "MY SONG"...` and `DELETE "MY SONG"...` (two-step confirm, as today).
- Right-clicking one of your presets in the list gives the same RENAME and DELETE.
- A line, then `MY PRESETS`, then the built-in groups.

**PRESET picker itself** moves to the title bar, cells 3-4, left of MENU (cell 5). This is where plug-in windows keep their preset bar. Cells 0-2 stay free for dragging.

**Tray**: `MODE`, `MUSIC` (KEY, SCALE, MIDDLE C IS), `PRESET` (the same tree, cascading), `PLAY` (`PLAY FROM PC KEYS`, `PANIC`), `APP` (`SHOW WINDOW | HELP | QUIT`).

**Lower panel** (rows of 22 px at 1.2X):
1. `RESET NOTE | RESET ALL | PANIC | PIN LAST | UNDO PIN | CLEAR PINS` (unchanged)
2. Caption: `LAST CHORDS, NEWEST LEFT: CLICK TO PIN OR UNPIN`
3. Pin cells
4. `SAVED LIST 3/11 ... | PREVIOUS | NEXT | UNDO LIST | REDO LIST`
5. `< | saved cells | > | STORE`
6. WHAT FITS NEXT caption
7. Hint lines LAST and FOCUS. The third line, `HELP Tray icon = mode...`, moves into the help window.

That is 6 rows plus 2 hint lines, against today's 8 rows plus 3. **The layout saves two full rows** (the pedal-or-knob row and the presets row) and one text line, which meets the 1.2X target on a 1024 x 768 screen with the list open.

## 3. Remove or hide

- The `NAME: type a name` box in the window. A permanent text field for a rare action is the biggest source of the "does it save presets?" confusion.
- The window's `SAVE` and `DELETE` buttons. Moved, as above.
- The `PEDAL OR KNOB FOR` row. It is set up once, not used while playing, so it belongs in a settings panel.
- The `PLAY PAD` toggle in both menus, replaced by the play-anywhere items.
