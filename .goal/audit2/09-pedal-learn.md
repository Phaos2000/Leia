# 09 pedal-learn: the PEDAL OR KNOB FOR row

Sources: chords-learning-dark.png, chords-memory-dark.png, chords-menu-dark.png; `include\ChordsGui.h:620-621, 901-904, 1005-1007, 1092-1096, 1413, 1418-1434`; `include\ChordsGuiModel.h:220-408`; `include\MidiLearn.h`; `include\PopupMenuGui.h:98-216`; `tools\leia_app_win.cpp:959-985`.

## 1. Findings (ranked)

1. **BLOCKS: you can see only one of eight jobs at a time.** The picker (`ChordsGui.h:1005`) shows a single job, and the readout shows only that job's control. To find out which pedal does NEXT, you have to step the picker through all eight jobs. A new user cannot get an overview, and nothing on screen says the picker holds eight jobs rather than one.
2. **CONFUSES: "CHORD SELECT" names nothing else on screen.** No button, list or caption is called CHORD SELECT. The list it steps is titled "Chords for C: click one to make it C's chord". The other seven jobs are verbs named after real buttons (PIN LAST, STORE, NEXT); this one is a noun.
3. **CONFUSES: "TURN K5" sits in the main window from the first launch** (chords-memory-dark.png). Someone without an MPK225 sees NONE; someone with one sees an order with no reason given. When K5 is taken, the status line says "no longer reaches the output" (`leia_app_win.cpp:972`) but not where to undo it.
4. **CONFUSES: the only full explanation is cut off.** While learning, the FOCUS line reads "...Press, then move any knob, slider, lever or pedal; Esc or LEARN..." and stops at the edge (chords-learning-dark.png at 1X), because `knobText` is put in front of the help text (`ChordsGui.h:1433-1434`).
5. **CONFUSES: a played key can be learned without warning.** For the seven button jobs, LEARN also takes a key on the music keyboard (`ChordsGuiModel.h:283-287`). A new user who presses LEARN for NEXT and then plays a key loses that key for playing. Nothing says so beforehand.
6. **CONFUSES: CLEAR appears three times.** CLEAR here is one row below CLEAR PINS, and MENU has CLEAR LIST. The label CLEAR beside LEARN does not say what it clears. Its help text already says "Forget the control".
7. **POLISH: technical readouts.** "CC 16 CH 1 =100" and "OFF: PASSES" use MIDI shorthand ("CC" means control change) and a bare number. The "=100" value only matters while you are setting the control up.
8. **POLISH: a stale code comment.** "chosen by the three radios" (`ChordsGui.h:1419`) describes the old three-option control; it has been a picker for some time.

## 2. Proposal: a PEDALS AND KNOBS panel in MENU's place

**Opening it:** MENU > MIDI gets a third row: **PEDALS AND KNOBS**, one cell 6 columns wide, under the two channel rows. It uses no "..." because EXPORT .MID opens a panel the same way without one. The panel is built like `exportPopup`: six columns under the title bar, the window's own rows and columns.

**The panel, top to bottom (one row = one pitch; 15 rows, the same height as MENU):**

| Row | Contents |
|---|---|
| 1 | Label: PEDALS AND KNOBS |
| 2 | Caption: PRESS LEARN, THEN MOVE A PEDAL OR KNOB, OR HIT A PAD. |
| 3 | Caption: IT THEN WORKS LEIA AND NO LONGER REACHES THE OUTPUT. |
| 4 | Label: CHORD LIST |
| 5 | STEP CHORD LIST (cols 0-1) / readout (cols 2-3) / LEARN (col 4) / FORGET (col 5) |
| 6 | Label: PINS |
| 7-8 | PIN LAST; UNDO PIN (same four cells) |
| 9 | Label: SAVED LIST |
| 10-14 | STORE; PREVIOUS; NEXT; PAGE <; PAGE > |
| 15 | FORGET ALL (cols 0-2, asks CONFIRM like CLEAR PINS) / DONE (cols 3-5) |

All job names fit in 2 columns (18 characters at 1X). The jobs are grouped under the same names as their sections in the window: like goes with like.

**Readout (cols 2-3):** NONE, K5, CONTROL 64 CH 1, NOTE 36 CH 10, TURN K5. A lamp at the start of the readout flashes each time that control arrives. This replaces "=100": you can see the control working without reading a number. In OFF mode, a caption takes row 3: "CHORDS ARE OFF: EVERY CONTROL GOES STRAIGHT TO THE OUTPUT."

**While learning:**
- That row's LEARN is lit, and its readout says MOVE IT NOW with the ACCENT lamp.
- For button jobs, row 2 changes to "A KEY WORKS TOO, BUT IT WILL STOP PLAYING NOTES." (fixes finding 5).
- Pressing LEARN on another row switches to that row. Pressing LEARN again, or the first Esc, cancels learning; the second Esc closes the panel.
- **Closing the panel always cancels learning**, so LEARN can never be left waiting where you cannot see it.

**What the main window still shows:** no row. Each learned job shows its effect where it already appears: the chord changes in the display, a pin lamp lights, the saved-cell lamp moves. When a learned control is used, the LAST line adds its name, e.g. "NEXT (PEDAL): Am7". When something is learned (including K5 being taken automatically), the status line ends with "CHANGE IT: MENU > PEDALS AND KNOBS".

**How a new user finds it:**
1. **Right-click** on PIN LAST, UNDO PIN, STORE, PREVIOUS, NEXT, < and >, and on the chord list's title, opens a small menu: **SET A PEDAL OR KNOB**. It opens the panel with that row's LEARN already on. A right-click menu on saved cells already exists, so this follows a pattern users will have met.
2. The FOCUS help for those eight controls ends with "A pedal can do this: right-click."
3. The HELP window (already decided) gets a PEDALS AND KNOBS section, and the guide (`docs\PC_CHORDS_GUIDE.md:95-102`) says the same.
4. On an MPK225, the first time K5 is turned the status line explains it (finding 3).

## 3. Lower panel, row by row (open list)

| Today | Proposed |
|---|---|
| 22 RESET NOTE ... CLEAR PINS | 22 the same |
| 23 trail caption + NO KEY IS PINNED | (removed, see below) |
| 24 trail cells | 23 trail cells; when empty they read LAST CHORDS APPEAR HERE: CLICK ONE TO PIN IT |
| 25 PEDAL OR KNOB FOR | (moved to MENU) |
| 26 PRESET | 24 PRESET |
| 27 saved list header | 25 saved list header |
| 28 saved cells | 26 saved cells |
| 29 WHAT FITS NEXT | 27 WHAT FITS NEXT |

This is **8 rows down to 6: two rows fewer**. My angle supplies one of them, by moving the PEDAL OR KNOB FOR row; the group rule above it (`ChordsGui.h:1413`) also goes. The second row comes from the trail caption. It uses the same empty-text pattern as WHAT FITS NEXT. "NO KEY IS PINNED" moves to the FOCUS line of the trail cells, or a pinned count goes on the CLEAR PINS label. That second row belongs to the pins reviewer's angle; I name it because it is the cheapest one.

## 4. Remove or hide

- **The PEDAL OR KNOB FOR picker, the readout, LEARN and CLEAR** from the main window: you set these up once and look at them rarely.
- **The mouse wheel stepping the picker:** there is nothing left to step.
- **"CHORD SELECT"** as a word anywhere in the interface: replace it with STEP CHORD LIST. Keep `knobs=` in the settings file unchanged.
- **The "=value" number:** the activity lamp replaces it.
