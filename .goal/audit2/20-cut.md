# 20 - cut: devil's advocate for radical simplification

Angle: what a brand-new user can understand in ten seconds. Evidence: chords-memory-dark.png, chords-memory-closed-dark.png, chords-keep-dark.png, chords-menu-dark.png, img-M54-1.png; rows from `include\ChordsGui.h:339-346`.

Today the lower part is 8 rows with the list open (actions, trail caption, trail, pedal-or-knob, presets, saved-list header, cells, WHAT FITS NEXT) and 6 rows with it shut. Only the last three are about the saved list. The other five are four different jobs on top of each other.

## 1. Findings, ranked

1. **BLOCKS: three ways to keep a chord, using four different verbs, all on screen together.** PIN LAST and the trail (a key always plays this chord), SAVE (a preset), STORE (the saved list), plus UNDO PIN, UNDO LIST and REDO LIST. A new user cannot tell which one keeps what, and that is what the owner meant by "save is not clear". Fix: give each concept one verb and keep it in one place. PIN = a key always plays this chord. SAVE SETUP = a preset. ADD = add to the saved chords. Every row below uses only its own verb.
2. **BLOCKS: the PEDAL OR KNOB FOR / readout / LEARN / CLEAR row (row 504) looks like an everyday control, but you set it up once.** Its default value, CHORD SELECT, means nothing to a new user, and CLEAR sits right above DELETE in the presets row, so it reads as "clear the preset". Fix: move the whole row to MENU > MIDI as a third line, PEDAL OR KNOB FOR [picker] [readout] [LEARN] [CLEAR], where the MIDI channels already live. Also, right-clicking any learnable button (PIN LAST, UNDO PIN, ADD LAST CHORD, PREVIOUS, NEXT, the two page arrows) opens a menu with LEARN PEDAL OR KNOB and FORGET PEDAL OR KNOB. This saves 1 row.
3. **CONFUSES: the trail costs two rows (caption and cells) only to offer "pin an earlier chord".** The caption "LAST CHORDS, NEWEST LEFT: CLICK TO PIN OR UNPIN" is an instruction, not a label. Six cells of old chords look like a second saved list. Fix: replace both rows with one picker, PIN EARLIER, in the pin row. It drops down the last six chords, newest first, with pinned ones lit, and a click pins or unpins one (the same behaviour as today). The pinned keys are already marked on the note tiles, so the "PINNED: E4 Em7, A4 Am7" caption is not needed. Add PIN THIS NOTE and UNPIN THIS NOTE to a right-click on a tile, so any pinned key can be unpinned even after it has left the trail. This saves 2 rows.
4. **CONFUSES: the actions row (row 447) mixes three jobs.** RESET NOTE and RESET ALL change the chord choices, PANIC is an output emergency, and PIN LAST, UNDO PIN and CLEAR PINS handle pins. Fix: move PANIC to the right end of the status line (row 48, "Running: IN -> chords -> OUT"), which is about output and has empty space there. The row then holds only chord choices and pins (see row 1 below).
5. **CONFUSES: STORE, the only way into the saved list, sits at the far end of the cells row and disappears when the list is shut** (chords-memory-closed-dark.png). Fix: rename it ADD LAST CHORD and put it in the header row, so it shows whether the list is open or shut.
6. **CONFUSES: the saved-list header is a two-cell button that reads like a sentence** ("SAVED LIST 3/11: Em7, PAGE 1/2"). Fix: "▾ SAVED CHORDS 3/11: Em7". The page arrows already show where the page is.
7. **CONFUSES: UNDO PIN turns into UNDO LOAD after a preset loads.** One button that changes meaning is a trap. Fix: make UNDO LOAD the first item in the SETUP drop-down, shown only right after a load. UNDO PIN then always means undo pin.
8. **CONFUSES: "PRESET: (none)" with "NAME: type a name", SAVE and DELETE look like they save everything, the saved list included.** Fix: label the picker SETUP, the edit field SETUP NAME, and the buttons SAVE SETUP and DELETE SETUP. Explain in the FOCUS line that a setup keeps the chord settings, not the saved chords or pins.
9. **POLISH: the HELP foot line never changes** ("Tray icon = mode ..."). MENU > HELP has already been decided, so remove that line. This saves one foot line.
10. **Outside my angle (CONFUSES): the upper display repeats what the controls already show.** The right-hand lamps repeat OFF/SMART/FREE, KEY C MAJOR and KEYS. FAMILY and SNAP TO KEY only matter in FREE, but they show in SMART. No row is saved, but there is less to read: show only the current mode's own controls in row 5.

## 2. Proposed lower panel (list open), top to bottom, 6-cell grid

1. **[RESET NOTE] [RESET ALL] | [PIN LAST] [PIN EARLIER ▾] [UNDO PIN] [CLEAR PINS]**: chord choices, then pins.
2. **[SETUP: (none) ▾] (2 cells) [SETUP NAME: type a name] (2 cells) [SAVE SETUP] [DELETE SETUP]**
3. **[▾ SAVED CHORDS 3/11: Em7] (2 cells) [ADD LAST CHORD] [PREVIOUS] [NEXT] [UNDO LIST]**: REDO LIST moves to Ctrl+Y and to the saved-chord right-click menu.
4. **[<] ten cells [>]**: the columns STORE used to take become two more cells, played by keys 1-9 and 0. To keep 8 cells instead, widen < and > to 2 columns each.
5. **WHAT FITS NEXT**: six cells, unchanged.

**Total: 5 rows open (today 8, saves 3); 3 rows shut (today 6).** At 1.2X: 741 - 3 x 22 = 675 canvas + 29 title bar = 704 ≤ 728, with 24 px to spare (removing only two rows would leave 2 px). Dropping the HELP foot line adds more room.

Every feature is still reachable:

- the pedal and knob jobs: MENU > MIDI, or right-click on a button
- the trail: PIN EARLIER ▾
- unpinning a key: PIN EARLIER, or right-click on its tile
- PANIC: the status line
- REDO LIST: Ctrl+Y or the right-click menu
- UNDO LOAD: the SETUP drop-down
- STORE: ADD LAST CHORD, or the Insert key as today

## 3. Remove or hide entirely

- **The trail caption row and the pinned-keys caption**: they are instructions and repeat the tile marks.
- **The six-cell trail as a permanent row**: it is history, not a control, and it looks like a second saved list. It goes behind PIN EARLIER.
- **The PEDAL OR KNOB row in the main window**: a once-only setup belongs in MENU > MIDI.
- **REDO LIST as a button**: a rare action next to a common one. Ctrl+Y and the right-click menu cover it.
- **The HELP foot line**: MENU > HELP replaces it.
- **The SMART-only and FREE-only controls of the other mode** (outside my angle): hide them rather than grey them out.
