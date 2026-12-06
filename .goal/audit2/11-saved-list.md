# Reviewer 11: the saved list (drawer header, PREVIOUS, NEXT, UNDO LIST, REDO LIST, cells, < >, STORE, cell menu, keys 1-8, export)

Images: design\chords-gui\mockups\chords-memory-dark.png (open), chords-memory-closed-dark.png (shut), chords-saved-cell-menu-dark.png, C:\Users\Admin tempt\.claude\review\MPK225\img-M54-1.png.

## 1. Findings, ranked

**F1 BLOCKS - On first run the one button that fills the list is hidden.** The drawer starts shut (`drawer=` missing means shut, PC_CHORDS_GUIDE.md:115). Shut, the row shows `SAVED LIST EMPTY: CLICK TO OPEN` plus PREVIOUS, NEXT, UNDO LIST, REDO LIST, all four greyed because there is nothing to step or undo. STORE, the only way in, lives inside the drawer (ChordsGui.h:928). A new user sees four dead buttons that use the list and none that fills it. Play, then store, then play back is shown backwards: the back end is always visible, the front end is hidden.
Fix: the add button is always visible; the step and undo buttons are not the ones that stay.

**F2 BLOCKS - "SAVE" sits directly above "SAVED LIST".** The preset SAVE (ChordsGui.h:911) is one row above a header that starts `SAVED LIST`. Anyone would think SAVE puts something into SAVED LIST. This is the owner's own complaint: "does it save presets? and then there is saved list". The rename to "STORE" (decision D4) did not help, because the list is still called SAVED.
Fix: the list's words share no root with "save". Name it **CHORD LIST** and call STORE **ADD**. "Save" then belongs only to presets.

**F3 CONFUSES - PREVIOUS and NEXT read as preset controls.** They sit in the same six-cell grid as the PRESET row directly above them, PREVIOUS and NEXT under NAME and UNDO LIST under SAVE (chords-memory-dark.png). No rule separates the two groups, so the eye reads one table: "next preset", "undo the preset delete". Nothing says that they *play* sound, or only while held. There is also a second previous/next pair (`<` `>`) two rows lower that does something different (turns the page without playing).
Fix: one pair only. `<` and `>` beside the cells step to the previous or next chord and play it while held; the page follows the current chord on its own. The mouse wheel over the cells pages without playing.

**F4 CONFUSES - Keys 1-8 are not shown anywhere and clash with Play anywhere.** The cells carry no numbers. Only the FOCUS line says "press key 3". Worse, Play anywhere (a decided item) gives the PC keyboard's number row to the upper note row: 2 3 5 6 7 9 0 = are black keys (guide:136). With Leia in front, `3` cannot be both D#4 and saved chord 3.
Fix: saved chords on **F1-F8** and number pad 1-8 everywhere (main window, pad, Play anywhere), never the top-row digits. Each cell shows its key in dim text before the name: `F1 Am7`.

**F5 CONFUSES - STORE does not say what it will store.** It stores the *last played* notes, which may be a stray single note played after the chord the user meant.
Fix: a live label. `ADD: PLAY FIRST` (greyed), then `ADD Em7`, `ADD NOTE D4`. The flow then explains itself: play, the button shows the chord, press it, the cell fills and lights.

**F6 CONFUSES - The header does three jobs badly.** It is a title, a status readout and an open/shut toggle at once. The 8 px triangle is the only sign that it is a button. `3/11` and `PAGE 1/2` are two fractions in a row. Earlier audit decision 18 asked for `3 OF 12` and was not followed. The cell menu says `3 OF 12` while the header says `3/11` (two formats, and counts that disagree in the demo).
Fix: drop the header (see section 2). The position goes in the LAST status line: `CHORD LIST 3 OF 11: Em7`.

**F7 CONFUSES - Three UNDOs in the lower panel** (UNDO PIN, UNDO LIST, and UNDO LOAD when UNDO PIN changes after a preset load), with REDO LIST taking prime space for a rare action.
Fix: take UNDO LIST and REDO LIST off the panel. Keep Ctrl+Z and Ctrl+Y. Add **UNDO LIST CHANGE** and **REDO LIST CHANGE** to the cell menu and to MENU > CHORD LIST. The status line after every list change already ends "CTRL+Z BRINGS IT BACK".

**F8 CONFUSES - The cell menu is ambiguous.** Its title `3 OF 12: AM7` puts the chord name in capitals, and `AM7` reads as A major 7 (the chord is A minor 7). `INSERT LAST PLAYED HERE` does not say before or after, or what will go in.
Fix: keep the chord's own case in the title. Name the chord in each item: **ADD Em7 BEFORE THIS**, **REPLACE WITH Em7**, **MOVE LEFT**, **MOVE RIGHT**, **DELETE**, then the two undo items.

**F9 CONFUSES - Export, the reason to build a list, is out of sight** (MENU > SAVED LIST only). `EXPORT .MID` uses a file extension as its name.
Fix: add **EXPORT...** to the cell menu as well, and rename the items **EXPORT AS MIDI FILE...** and **EXPORT AS TEXT SHEET...**. The panel itself (tempo, step, channel) is fine.

**F10 POLISH - Shut, keys and pedals play chords you cannot see** (guide:115). This goes away with no drawer.

**F11 POLISH - Grid.** The header row repeats the preset row's six-cell rhythm, so the two groups merge. The cells row uses one-tile cells (exception 15). One row on the tile grid is enough.

## 2. Proposed saved-list block (top to bottom)

Today, list open: header row + cells row + WHAT FITS NEXT row = **3 rows** (shut: 1).

Proposed, the same open and shut, with **no drawer**:

| Row | Columns (12 tile columns, 1X tile grid) |
|---|---|
| A: CHORD LIST | cols 0-1 `ADD Em7` (accent, also Insert) - col 2 `<` (hold: play previous) - cols 3-10 eight cells `F1 Am7` ... `F8 Em7`, current one lit - col 11 `>` (hold: play next) |
| B: WHAT FITS NEXT | unchanged (6 two-column cells), 1 px rule above |

- **2 rows**, one fewer than today with the list open, and always "open". The position readout moves into the LAST status line. Paging: the mouse wheel over the cells, or Page Up / Page Down while a cell has focus. A `<` or `>` at the list's end shows hatched (wrap off) or wraps (wrap on).
- First-run state: `ADD: PLAY FIRST` greyed, eight dim cells showing only `F1`...`F8`. That screen alone teaches play, add, play back.
- A 1 px rule above row A separates it from PRESET.
- With no drawer, the "opening drops to 1X" rule is never triggered. If the owner still wants to hide the list, hide both rows from MENU > VIEW > **SHOW CHORD LIST** (tick), not with a header row.

This saves **one** row. Merging the header into the cells row is the most my angle can take. The second row has to come from elsewhere. Outside my angle, the cheapest source is the PEDAL OR KNOB FOR row: it is set once per keyboard, so it can move into MENU > MIDI as a small learn panel like the export panel. It could also go on the trail caption row, `LAST CHORDS, NEWEST LEFT...`, which another reviewer may cut.

## 3. Remove or hide

- **The drawer and its header**: three jobs in one control; its text and the hidden state cause F1, F6 and F10.
- **PREVIOUS / NEXT buttons**: replaced by `<` `>`, which play (one pair, not two).
- **UNDO LIST / REDO LIST buttons**: keyboard and menus only (F7).
- **Top-row 1-8 for saved chords**: replaced by F1-F8 and the number pad (F4).
- **The word SAVED in the list's name**: "save" is left to presets only (F2).
