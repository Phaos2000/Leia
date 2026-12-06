# 05 - Grouping (information architecture)

Sources: mockups chords-memory, -memory-closed, -keep, -presets, -learning, -free, -menu (dark); rows `include\ChordsGui.h:327-346`; guide lines 40-129.

## Inventory by function

| Function | Controls (current place) |
|---|---|
| PLAY | PANIC (actions row); PREVIOUS, NEXT (list header row); 8 saved cells, < > (cells row); WHAT FITS NEXT (last row); MENU > PLAY PAD |
| SHAPE | OFF/SMART/FREE, BASS/LATCH/STRUM, KEY, SCALE, VOICE, KEYS, COLOUR, RANGE, LEAD TO, FAMILY, SNAP TO KEY; note tiles; chord list; RESET NOTE, RESET ALL (actions row) |
| KEEP | PIN LAST, UNDO PIN, CLEAR PINS (actions row); trail cells; NAME, SAVE, DELETE (presets row); STORE (cells row); UNDO LIST, REDO LIST (header row); cell menu; MENU > SAVED LIST |
| RECALL | PRESET picker; UNDO LOAD (inside UNDO PIN); SAVED LIST header |
| SET UP ONCE | KEYBOARD IN, SEND TO, NEVER SEND tick (top); PEDAL OR KNOB FOR, readout, LEARN, CLEAR (row 504); MENU > VIEW, MIDI, APP |

## 1. Findings, ranked

1. **BLOCKS: row 447 (RESET NOTE, RESET ALL, PANIC, PIN LAST, UNDO PIN, CLEAR PINS, `ChordsGui.h:339`) is three jobs in six identical boxes.** RESET edits the chord list above, PANIC is an emergency, PIN acts on the trail below. A new user reads one row as one group. UNDO PIN also silently becomes UNDO LOAD after a preset load: a preset action hidden among pins.
2. **BLOCKS: three kinds of "keep" in four stacked identical rows, three verbs, one misleading noun.** PIN (one key's chord), SAVE (the sound setup as a preset), STORE (a chord into a list), and the list is called SAVED LIST, which SAVE does not save to. This is the owner's "does it save presets? and then there is saved list". No boundary separates the groups.
3. **BLOCKS: the preset row (523) sits 18 rows from what it recalls** (KEY, SCALE, VOICE, mode, COLOUR, RANGE, LEAD TO, FAMILY, BASS, LATCH, STRUM, per-note chords). Down here it reads as part of the saved list.
4. **CONFUSES: PEDAL OR KNOB FOR (504) is set-up-once inside the keep block.** Its siblings (the two MIDI channels) are in MENU > MIDI; its job list names buttons from other rows, so it looks like it controls them.
5. **CONFUSES: saved-list rows mix play and edit, and shutting hides the wrong button.** Header: PREVIOUS, NEXT (play) beside UNDO LIST, REDO LIST (edit). Cells: play cells beside STORE. Shut, STORE vanishes while UNDO LIST still undoes stores and Insert still stores.
6. **CONFUSES: PANIC** looks like every undoable button, mid-window. An emergency control needs one fixed, always-visible place apart from editing.
7. **CONFUSES: set-up-once is spread over three places** (top row, row 504, MENU); MENU > SAVED LIST governs a block on the face.
8. **POLISH: the HELP footer line never changes.** HELP is now a MENU item; the line is dead height.
9. **POLISH: in FREE, RESET NOTE / RESET ALL have nothing to reset** but stay live.

## 2. Proposed window, block by block

Six-column grid unchanged; half-columns where cells already use them. Order of use: connect, shape, pin, store.

Title bar: `Leia ... [PANIC] [MENU]`. PANIC always visible, no row cost (also in tray).

A. CONNECT: KEYBOARD IN / SEND TO / NEVER SEND tick; status line (as today).

B. SOUND (shape + recall):
- display
- presets, moved up: `PRESET: Ballad in A` (2 cols) | `NAME: ...` (2) | `SAVE PRESET` | `DELETE PRESET`. UNDO LOAD becomes the first item of the PRESET drop-down.
- the three picker/mode rows, tile caption, tiles (as today)
- caption row: `CHORDS FOR E: CLICK ONE TO USE IT` (4 cols) | `RESET NOTE` | `RESET ALL` (moved beside the list they edit; greyed in FREE, whose caption shortens to `FREE: CLICK A SHAPE; EVERY KEY PLAYS IT`)
- chord list

C. PINS, 2 rows (today 3):
- `PINNED: E4 Em7, A4 Am7` / `NO KEY IS PINNED` (3 cols) | `PIN LAST` | `UNDO PIN` | `CLEAR PINS`
- six last-chord cells; "click to pin or unpin" moves to the FOCUS line.

D. STORED CHORDS (renamed from SAVED LIST: noun matches the verb STORE):
- `> STORED CHORDS 3/11: Em7, PAGE 1/2` (2) | `STORE` | `PREVIOUS` | `NEXT` | `UNDO` (half) `REDO` (half). Shown open or shut, so STORE never hides.
- open only: `<` (half) | 8 cells | `>` (half) | `LIST...` (opens today's MENU > SAVED LIST group: WRAP, CLEAR, EXPORT, EXPORTS FOLDER)
- open only: WHAT FITS NEXT

E. Footer: LAST, FOCUS.

PEDAL OR KNOB FOR row moves to MENU > MIDI as `PEDALS AND KNOBS: [job] [readout] [LEARN] [CLEAR]` under the channel readouts; LEARNING still shows in the status line.

Row count, actions row downward: today open 8, shut 6. Proposed open 5, shut 3, plus the preset row moved up. **Net two rows fewer, open and shut**: 44 px at 1.2X, 741 to 697 canvas + 29 title = 726 of 728, plus about 14 px margin from dropping the HELP line.

## 3. Remove or hide

- PEDAL OR KNOB FOR from the face: set up once, never touched while playing.
- HELP footer line: replaced by MENU > HELP.
- UNDO PIN's hidden UNDO LOAD role: one button, one meaning.
- The word SAVED for the list: it collides with SAVE (presets) and REMEMBER SETTINGS. Use STORED CHORDS in UI and guide.
