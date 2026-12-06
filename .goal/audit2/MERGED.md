# Leia lower panel: merged review (20 reports)

Sources: D:\000 software projects\MPK225 OpenKlave\.goal\audit2\01-first-minute.md to D:\000 software projects\MPK225 OpenKlave\.goal\audit2\20-cut.md, checked against D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h, D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h, D:\000 software projects\MPK225 OpenKlave\include\PopupMenuGui.h, D:\000 software projects\MPK225 OpenKlave\include\QwertyKeys.h and D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp. Nothing was built or run.

## Settled questions

- **704 px.** Reviewers 06, 18 and 20 give 704 for the whole window: a 675 px canvas plus the 29 px title bar. The canvas limit is 699, so a three-row cut passes easily. A two-row cut gives 697, which passes with 2 px to spare.
- **Reviewer 12's numbers are right.** At 1.2X the row pitch is 22 (control 18 + gap 4). The canvas is 741 open and 697 shut (finishMetrics; asserts at ChordsGui.h:285-291).
  - Height = footY + 2 x 14 + 10 + 10, with footY = 33 + 30 x 22 = 693.
  - Each row removed saves 22 px. Dropping one foot line saves 14 px.
- **Reviewer 11's key clash is real, but only on five keys.** The pad's top note row is 2 3 5 6 7 9 0 = (QwertyKeys.h:53). In the main window, keys 1-8 play saved cells (help text at ChordsGui.h:1047-1054). With play anywhere on, the note keys work in every window, so 2, 3, 5, 6 and 7 play notes and only 1, 4 and 8 still pick cells.

## 1. Consensus (number of reviewers out of 20)

| Point | Count |
|---|---|
| The SAVE / SAVED LIST / STORE word family confuses; rename the list and name each button's object | 19 |
| Remove the last-chords caption row (fold it into the trail row or into empty-cell text) | 15 |
| Move the pedal-or-knob row to MENU (only 19 explicitly keeps it) | 12 |
| Drop or replace the fixed HELP foot line (01, 04, 05, 06, 12, 13, 14, 16, 20) | 9 |
| ADD (today STORE) must stay visible while the list is shut (02, 05, 08, 11, 14, 20) | 6 |
| Remove mixed case from runtime text (01, 06, 14, 16, 18, 19) | 6 |
| UNDO LOAD leaves UNDO PIN and moves to the preset drop-down (02, 05, 07, 08, 20) | 5 |
| Give the fit row a label, and put the chord name first in each cell (01, 03, 06, 10) | 4 |
| PREVIOUS / NEXT become PLAY PREVIOUS / PLAY NEXT (01, 02, 06) | 3 |
| Presets go up into the title strip (02, 06, 13) | 3 |
| Remove the status row (14, 16, 18) | 3 |
| New name for the list: PROGRESSION (02, 06, 07); CHORD LIST (11, 17); STORED CHORDS (05); SAVED CHORDS (20); CHORD SHEET (01) | split |

Every report finds a way to cut at least two rows. Two reports cut three (06, 20). Report 02 cuts four.

## 2. Real bugs (code faults, apart from layout ideas)

Confirmed in code:

1. **The pin mark shows on every octave.** Pins belong to one exact key (`pins.set(e.key, ...)`, PcChordRouter.h:354). The tile mark, though, is set by note name only (`tilePinned[targetKey(key) % 12u]`, ChordsGui.h:1657). Pin C4 and the C tile shows pinned, but C3 still plays its normal chord.
2. **The fit row re-ranks after you hear a suggestion.** It does not re-rank while you hold it: ChordsGui.h:1708 returns early while something is held. But `auditionOn` makes the suggestion the last chord played (PcChordRouter.h:743-744). So on release the row is ranked again around it (ChordsGui.h:1709, 1714), and the five other suggestions jump under the pointer. Reviewer 10's wording ("holding re-ranks") is slightly off: the shuffle happens on release.
3. **The saved-cell menu header changes chord names to capitals.** The label is upper-cased at leia_app_win.cpp:2632, and again by `label()` at PopupMenuGui.h:73. The header is built at PopupMenuGui.h:291. Am7 shows as AM7, which reads as A major 7.
4. **Focus jumps when the focused control greys out.** leia_app_win.cpp:1191-1192 moves focus to the next control. The next Enter then redoes, shuts the list or re-pins (report 04 gives the cases).
5. **Insert is promised but not handled in the main window.** The message at leia_app_win.cpp:2408 says Insert stores. The only Insert handling is on the pad (self-test at leia_app_win.cpp:4636). The main window's key code has no Insert case.
6. **The help line ignores the mouse.** WM_MOUSEMOVE at leia_app_win.cpp:3054 is used only to drag the window edge.
7. **The message when the send-to port is missing gets cut off.** The text at leia_app_win.cpp:519-522 is about 137 characters with the default port name. The status line holds 115, so "or pick another port in SEND TO" is lost. It also names a third-party program.
8. **UNDO PIN turns into UNDO LOAD.** After a preset load, the same button undoes something else (ChordsGui.h:996). This is one button with two meanings.
9. **Ctrl+Z and Ctrl+Y always act on the saved list.** This happens whatever has focus, and even while the list is shut. Only the NAME field is excluded (leia_app_win.cpp:2826).
10. **Scroll Lock is offered as a panic key** (QwertyKeys.h:63). Scroll Lock is also the agreed play-anywhere switch, so one press would do both.
11. **The MENU help text is cut off.** It is about 139 characters (ChordsGui.h:1069), but the foot line holds 107.

Not confirmed (cited by one reviewer, not re-checked):

- the next note erases earlier results on the status line (14)
- the list-full message is wrong (14, leia_app_win.cpp:2506)
- port-name guessing picks the wrong port (16, PcChordRouter.h:1410, 1423, 2360)
- a readout is drawn like a button (19, ChordsGui.h:1422)
- the LEARN text is cut off (09)
- the "behind" text sends the user the wrong way (15, PlayPadGui.h:172)
- the dark-theme rules are invisible at 1.3:1 contrast (19)

## 3. Owner decisions

1. **Name of the saved list.**
   - (a) PROGRESSION: 02, 06, 07. It fits as UNDO PROGRESSION (16).
   - (b) CHORD LIST: 11, 17. It clashes with the existing list of chords for the chosen note.
   - (c) STORED CHORDS (05) or SAVED CHORDS (20).
   - Lean: (a).
2. **What a preset holds.**
   - (a) As today, and SAVE PRESET says so: "KEY, SCALE AND SOUND; NOT PINS OR LIST" (14).
   - (b) Also pins and the list (07, 17).
   - (c) Ticks in the drop-down to choose what loads (17).
   - Lean: (a) now, then (b) or (c) later.
3. **Where presets live.**
   - (a) Their own panel row (layout A).
   - (b) A drop-down in the title strip that also holds NAME, SAVE, DELETE and UNDO PRESET LOAD (02, 06, 13, 20; layout B).
   - (c) Moved up beside the sound controls (05).
   - Lean: (b).
4. **The last-chords trail.**
   - (a) Keep it, with a label cell and no caption row (04, 06, 17).
   - (b) Remove it; pin from a tile's right-click menu (02, 07).
   - (c) Make it a RECENT page of the list (08).
   - Lean: (a).
5. **The HELP foot line.**
   - (a) Keep it.
   - (b) Drop it; its text moves to the HELP window (9 reviewers).
   - (c) Show the keys for the focused group instead (04).
   - Lean: (b) or (c).
6. **Capital letters in chord names.**
   - (a) Chord names keep their own case (Am7, Cmaj7) as the one exception to all-capitals (08, 11, 13, 15).
   - (b) Everything in capitals.
   - Lean: (a). In capitals, minor and major 7 look alike.
7. **What Ctrl+Z undoes.**
   - (a) The saved list only while focus is in the list group, and the status line says so elsewhere (04).
   - (b) The last change of any kind.
   - (c) As today.
   - Lean: (a).
8. **Saved-cell keys under play anywhere.**
   - (a) The number pad 1-8 always; the top-row digits only while play anywhere is off (04, 15).
   - (b) F1-F8 (11).
   - Lean: (a).
9. **Where ALL NOTES OFF lives.**
   - (a) It stays in the actions row, renamed from PANIC.
   - (b) The title strip, always visible (05).
   - (c) The status line (20).
   - Lean: (a), because it costs no row either way.

## 4. Two lower-panel layouts

Shared rules:
- One grid: 12 columns making 6 cells. The pitch is 19 px at 1X and 22 px at 1.2X, unchanged.
- Character room, the same at every size: one-cell button 17 letters (with an on lamp), two-cell picker name plus value 33, two-cell edit 35, list header 35, tile-width column 8.
- The rules between groups (Exception 16) move with their groups.
- The asserts at ChordsGui.h:285-291 and the row numbers in buildLayout must follow.
- Chord names follow decision 6(a).
- The list is called PROGRESSION in both layouts (decision 1).

### Layout A, conservative: 6 rows open and 4 shut (today 8 and 6)

| Row | Cells (character count / room) |
|---|---|
| A1 actions | RESET NOTE (10/17), RESET ALL (9/17), ALL NOTES OFF (13/17), PIN LAST (8/17), UNDO PIN (8/17), UNPIN ALL (9/17); while armed: CONFIRM UNPIN (13/17) |
| A2 last played | cell 0 is a dim label, LAST PLAYED: (12/17); cells 1-5 hold the last five chords, "C4 Am7" (up to 17); a pinned chord has its lamp lit; the first empty cell reads PLAY A CHORD (12/17) |
| rule | |
| A3 presets | PRESET: NONE (2 cells, 12/33), NAME: TYPE ONE (2 cells, 14/35), SAVE PRESET (11/17) or REPLACE PRESET (14/17), DELETE PRESET (13/17) or CONFIRM DELETE (14/17) |
| rule | |
| A4 list header | header (2 cells): PROGRESSION 3/11: Em7, PAGE 1/2 (31/35), or PROGRESSION EMPTY: PLAY, THEN ADD (33/35), or, shut, PROGRESSION EMPTY: CLICK TO SHOW (32/35); then ADD LAST PLAYED (15/17), PLAY PREVIOUS (13/17), PLAY NEXT (9/17), UNDO LIST (9/17) |
| A5 cells, open only | PAGE < (6/8, 1 column), 8 cells (1 column each), PAGE > (6/8, 1 column), REDO LIST (9/17, cell 5) |
| rule | |
| A6 fits, open only | cell 0 is a dim label, FITS NEXT: (10/17); cells 1-5 hold suggestions, name first: "Dm7 ii" |

- Moved to MENU: the pedal-or-knob row, as MENU > MIDI > PEDALS AND KNOBS (same picker, readout, LEARN, CLEAR).
- Removed: the caption row; its job goes to the A2 label cell and the hint line.
- UNDO LOAD becomes UNDO PRESET LOAD (16), the first item of the PRESET drop-down.
- REDO LIST hides when the list is shut; Ctrl+Y still works.

Heights (two rows fewer):
- 1.2X open: footY = 33 + 28 x 22 = 649; 649 + 28 + 10 + 10 = **697 ≤ 699**.
- 1.2X shut: 697 - 44 = **653**.
- 1X: 602 open, 564 shut.
- If the HELP foot line is also dropped: 683 / 639 at 1.2X.

### Layout B, bolder: 5 rows open and 3 shut, and 2 foot lines (today 8 and 6, and 3 foot lines)

| Row | Cells |
|---|---|
| Title strip | LEIA, then PRESET: NONE (2 cells, 12/33), then MENU. Its drop-down lists the presets and holds NAME: TYPE ONE, SAVE PRESET, DELETE PRESET and UNDO PRESET LOAD, each in 6 columns of room (PopupMenuGui uses colsW(6)). |
| B1 actions | as A1 |
| B2 last played | as A2 |
| rule | |
| B3 list header | as A4 |
| B4 cells, open only | as A5 |
| rule | |
| B5 fits, open only | as A6 |
| Foot | LATEST (was LAST) and HINT (was FOCUS); the hint follows the mouse, else the focus. The HELP line goes. |

- Moved to MENU: the pedal-or-knob row (as A).
- Moved to the title strip: the whole preset row.
- Moved to the HELP window: the tray-icon legend from the HELP line.
- Check before building: reviewer 06 says title cells 2-4 are empty today. This was not re-checked.

Heights (three rows and one foot line fewer):
- 1.2X open: footY = 33 + 27 x 22 = 627; 627 + 14 + 10 + 10 = **661 ≤ 699**.
- 1.2X shut: **617**.
- 1X: 571 open, 533 shut.
- With the HELP line kept: 675 / 631 at 1.2X (reviewer 06's 704 window).

Grouping in both layouts, top to bottom:
- notes and pins (A1-A2)
- recall (presets)
- the progression (header, cells, fits)

Like goes with like, and each group sits under one rule.

## 5. Other fixes for the same build, ranked

1. Status text fits in 115 characters. With several problems, show the first and send the rest to LATEST. Name no third-party program. Example: "NO OUTPUT: <PORT> NOT FOUND. INSTALL A VIRTUAL MIDI CABLE (MENU > HELP) OR PICK ANOTHER IN SEND TO" (06, 14, 16).
2. Greyed controls take focus and say why they are grey, for example "ADD: PLAY A CHORD FIRST" (04). This also fixes bug 4.
3. The hint line follows the mouse pointer (01, 04). This fixes bug 6.
4. Every confirm names its action: CONFIRM DELETE, CONFIRM UNPIN.
5. Runtime text goes through upper() except chord names. This covers the status line, list title, tags, foot lines and tray caption (06, ChordsGuiModel.h:78-125 per reviewer). The self-tests that match text change with it.
6. Shorten the MENU help and the saved-cell help to 107 characters or fewer. Say NUMBER PAD 3, not key 3, once play anywhere exists.
7. Escape in the main window cancels CONFIRM, learning and name typing (04).
8. Focus ring: a solid 2 px line in TEXT colour, so amber means only "on" (04, 19).
9. KEY vs KEYS: rename KEYS to LAYOUT (03, 06). Other renames: LATCH to HOLD CHORDS; RANGE to OFFER (06). Owner's taste.
10. SAVE PRESET's message says pins and the list are not included (14).
11. The status lamp gets the tick or cross glyph the display already uses, not colour alone (04).
12. OFF should look off: dim the panel (18).
13. Later builds: Tab moves group to group and arrows move inside a group (04, about 73 Tab stops down to 22); a screen-reader interface (04).

## 6. Rules for the play-anywhere build (15, 04, 13, 11)

1. Never on at start. If the Scroll Lock lamp is lit when Leia starts, put it out.
2. The switch is Scroll Lock, plus MENU > TOOLS > PLAY ANYWHERE and the tray menu (many laptops have no Scroll Lock). Both menus show a tick while it is on.
3. Scroll Lock (or whichever switch key is chosen) is never a panic key. The settings reader drops it and says so on the status line (bug 10).
4. Only plain keys and Shift play. With Ctrl, Alt or Win held, the key passes through, so the music program's shortcuts keep working.
5. The keys taken are Z to /, S D G H J L ;, Q to ], and 2 3 5 6 7 9 0 =. Name them all on first use and in HELP.
6. The strip never takes focus: WS_EX_NOACTIVATE and MA_NOACTIVATE, as the pop-up menus already do.
7. The strip is shown whenever play anywhere is on. Hiding it is opt-in, and while hidden each toggle flashes ON or OFF for 2 s.
   - Strip cells: PLAY ANYWHERE (2 columns), OCTAVE -, OCTAVE +, and a readout (2 columns).
   - Size: 552 x 31 at 1X, 664 x 38 at 1.2X.
8. Remove the pad's PLAY KEYS switch, since PLAY ANYWHERE replaces it.
9. Turning play anywhere off sends note-off for every note the PC keys are holding.
10. While it is on, only the number pad picks saved cells. A Leia text field with focus still types.
11. Ignore key auto-repeat, and ignore a second switch press within 300 ms.
12. The pad's "behind" text becomes "BEHIND ANOTHER WINDOW. SCROLL LOCK PLAYS ANYWHERE" (49 characters).

## 7. Points for the HELP window and the guide rewrite

- Use one verb per idea and say what each keeps:
  - PIN: one chord on one key, kept in settings.
  - PRESET: key, scale and sound.
  - PROGRESSION: chords in order.
- Show the pin mark rule: a mark means that exact key, not every octave (after bug 1 is fixed).
- Say what a preset does and does not bring back (decision 2).
- Show the pad's key picture with every taken key. Explain play anywhere, its switch, and the note-off on switching it off.
- List the keys for each group: Enter, Space, number pad 1-8, Insert or Ctrl+Enter for ADD, Ctrl+Z / Ctrl+Y and their scope, Delete, Ctrl+arrows to move, Shift+F10 or the menu key. Insert is also a screen-reader key, hence the second ADD key (04).
- Move the tray-icon legend here from the HELP line.
- Explain the fit suggestions: what "fits" means, and that the row shows the name first, then the numeral. Say what the numerals mean, or hide them (03).
- Explain what MISSING and IN USE mean for a port, and how to set up a virtual MIDI cable, without brand names (16).
- Explain the empty states: what to play first, and why a control is grey.
- Make the guide's wording match the new labels exactly: no SAVED LIST or STORE anywhere.
