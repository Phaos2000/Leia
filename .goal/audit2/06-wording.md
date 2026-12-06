# 06 - Wording

Room in characters (same at every size; `include\ChordsGui.h` Metrics and `drawControl`): one-cell button 17, tick box 16, tile cell 8, picker name+value 13 / 33 / 53 (one / two / three cells), two-cell edit 35, saved-list header 35, trail caption 58, status line 115, foot value 107. Every replacement below is counted against these.

## 1. Findings, ranked

**F1 BLOCKS - three "save" words.** SAVE (presets) and SAVED LIST are unrelated; STORE is a third word for "add to the saved list", one row below SAVE (`ChordsGui.h:1013, 1024`). This is the owner's "does it save presets?". Rename the saved list **PROGRESSION** and make every button name its object:

| Today | New |
|---|---|
| SAVE / OVERWRITE | SAVE PRESET / REPLACE PRESET |
| DELETE / CONFIRM | DELETE PRESET / CONFIRM DELETE |
| PRESET: (none) | LOAD PRESET: NONE |
| NAME: type a name | PRESET NAME: TYPE ONE |
| STORE | ADD LAST PLAYED |
| UNDO LIST / REDO LIST | UNDO PROGRESSION / REDO PROGRESSION (16) |

Header: PROGRESSION EMPTY: PLAY, THEN ADD (33); shut: PROGRESSION EMPTY: CLICK TO SHOW (32); filled: PROGRESSION 3/11: EM7, PAGE 1/2 (31).

**F2 BLOCKS - the first-run "loopMIDI missing" message is cut off.** `leia_app_win.cpp:519-522` is 138 characters; the line holds 115, so the fix ("pick another port in SEND TO") falls off, and it names a brand. New: NO OUTPUT: <PORT> NOT FOUND. INSTALL A VIRTUAL MIDI CABLE (MENU > HELP) OR PICK ANOTHER IN SEND TO (105). With two problems, show the first; the rest go to LATEST. KEYBOARD IN IN USE (`:512`) becomes KEYBOARD BUSY.

**F3 BLOCKS - PREVIOUS / NEXT / < / > have no object.** They look like browsing but play a chord or turn a page. New: PLAY PREVIOUS (13), PLAY NEXT (9), PAGE < / PAGE > (6, already the learn names in `MidiLearn.h:49-50`).

**F4 CONFUSES - WHAT FITS NEXT loses its caption once filled** (`ChordsGui.h:1416`); six cells under the saved cells look like more saved cells. Cell 0 becomes a dim label FITS NEXT:, then 5 suggestions.

**F5 CONFUSES - "pin" is never explained.** PIN LAST becomes PIN LAST PLAYED (15); CLEAR PINS becomes UNPIN ALL KEYS (14), confirm CONFIRM UNPIN; UNDO LOAD becomes UNDO PRESET LOAD (16). If the caption stays: LAST PLAYED (NEWEST LEFT): CLICK TO PIN TO ITS KEY (50).

**F6 CONFUSES - learn row jargon.** PEDAL OR KNOB FOR: CHORD SELECT becomes KNOB OR PEDAL FOR: STEP THROUGH CHORDS (36 of 53). LEARN becomes SET CONTROL; CLEAR becomes REMOVE CONTROL. Readouts: LEARNING becomes MOVE IT NOW; NONE becomes NOT SET; OFF: PASSES becomes PASSES THROUGH. Target list uses the new button names.

**F7 CONFUSES - KEY and KEYS** (musical key vs keyboard layout) sit one row apart. KEYS becomes LAYOUT: EVERY KEY ITS OWN NOTE / WHITE KEYS = SCALE (28).

**F8 CONFUSES - action names.** RESET NOTE becomes RESET THIS NOTE; RESET ALL becomes RESET ALL NOTES; PANIC becomes ALL NOTES OFF (the pad legend already says so).

**F9 CONFUSES - foot lines.** FOCUS becomes HINT; LAST (a third "last") becomes LATEST. The HELP line is a tray-icon legend; make it MENU > HELP EXPLAINS EVERY CONTROL. TAB/ARROWS MOVE, ENTER/SPACE PRESS. and move the legend to the help window. The MENU hint (`:1069`, 128) and saved-cell hints exceed 107 and are cut; shorten them.

**F10 CONFUSES - misleading picker names.** RANGE suggests pitch: OFFER: IN KEY / SPICE / ANYTHING. COLOUR: SIZE: TRIADS / 7THS / 9THS / LUSH. LATCH: HOLD CHORDS. NEVER SEND TO THE INPUT KEYBOARD: NEVER SEND BACK TO THE KEYBOARD (31).

**F11 POLISH - mixed case** breaks the all-capitals rule. It appears in the status line, list title, headers, tags ("playing (default)"), "(nothing to choose here)", picker values, foot lines (`ChordsGuiModel.h:78-125, 340-384`), the tray caption (`PopupMenuGui.h:243`) and the pad legend. Pass every runtime string through `upper()`. Status: WORKING: <IN> -> CHORDS -> <OUT>. IN YOUR MUSIC PROGRAM, CHOOSE <OUT> AS MIDI INPUT. (cut long port names, never the instruction). Self-tests that match text (`leia_app_win.cpp` ~3994-4293) must change with it.

**F12 POLISH - MENU.** WRAP AT THE ENDS becomes LOOP TO THE START; EXPORT .MID becomes SAVE AS MIDI FILE; EXPORT SHEET becomes SAVE AS CHORD SHEET; X HIDES TO TRAY becomes CLOSING HIDES TO TRAY; SEND CHANNEL SAME becomes SEND CHANNEL AS PLAYED. The section SAVED LIST becomes PROGRESSION. Put a SIZE caption before 1X.

## 2. Proposed lower panel

Today: 8 rows (actions, trail caption, trail, learn, presets, list header, cells, fits).

| Row | Contents |
|---|---|
| 1 | RESET THIS NOTE, RESET ALL NOTES, ALL NOTES OFF, PIN LAST PLAYED, UNDO PIN, UNPIN ALL KEYS |
| 2 | dim label LAST PLAYED:, then 5 trail cells (click to pin). No caption row; pinned keys already show as squares on the tiles. |
| 3 | rule; ▸ PROGRESSION 3/11: EM7 (2 cells), PLAY PREVIOUS, PLAY NEXT, UNDO PROGRESSION, REDO PROGRESSION |
| 4 (open) | PAGE <, 8 cells, PAGE >, ADD LAST PLAYED |
| 5 (open) | dim label FITS NEXT:, then 5 suggestions |

Moved out:
- **Presets go to the title bar** (cells 2-4 are empty there today): LOAD PRESET: NONE beside MENU. Its pop-up gains SAVE PRESET..., a small Leia dialog with PRESET NAME, SAVE PRESET and DELETE PRESET.
- **The learn row goes to MENU** (section KNOB OR PEDAL, same four controls). You set it up once; you do not use it while playing.

Result: open, 5 rows instead of 8, **three fewer**. At 1.2X that is 741 - 66 = 675 + 29 = 704, which fits under 728. Shut, 3 rows instead of 6. Keep the presets row (with the new labels) to save exactly two.

## 3. Remove or hide
- The trail caption row and "PINNED: ...": the tile squares and the LAST PLAYED: label carry it.
- The tray legend on the HELP line: it belongs in the help window.
- The learn row from the main window: into MENU.
- The bare CONFIRM: each confirm names its action.
