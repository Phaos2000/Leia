# 07 presets-vs-list: the mental model of keeping things

Images: `design\chords-gui\mockups\chords-memory-dark.png`, `chords-presets-dark.png`, `chords-keep-dark.png`, owner's `img-M54-1.png`.

## 1. Findings (ranked)

**F1 BLOCKS: SAVE and SAVED LIST sit one row apart and are unrelated.** A new user concludes SAVE fills the SAVED LIST, or that the list holds saved presets (the owner asked exactly this). The list is actually filled by STORE, a third word meaning the same in plain English. Decision D4 ("one name SAVED LIST everywhere") made the naming consistent but picked the name that collides with SAVE. Fix: rename the list **PROGRESSION**, STORE becomes **ADD**, PRESET becomes **SONG**, SAVE becomes **SAVE SONG**.

**F2 BLOCKS: three rows of identical-looking chord cells do three different things.** A trail cell (`A4 Am7`) pins silently on click. A saved cell plays while held. A WHAT FITS NEXT cell plays while held and is not kept. All look alike. A new user clicks a trail cell to hear it, hears nothing, and has unknowingly pinned a key. Fix: remove the trail (see F4).

**F3 BLOCKS: a preset does not keep what a musician thinks of as "the song".** It keeps the setup and chosen chords, but not the pins and not the list (guide lines 53, 109, 129). Pins made for another song override a loaded song's chords, and the only sign is a small tile mark. The progression built for "Ballad in A" is not in its file. Fix: a SONG keeps setup, choices, pins and the progression. Loading replaces the list; UNDO LIST brings the old one back. This reverses an earlier choice (pins "belong to the keyboard"), so the owner decides.

**F4 CONFUSES: two ways to set a key's chord, with no visible difference.** Clicking a list row sets that note's chord (`*`). A pin freezes exact notes (small square). Nothing says that a choice follows key, scale and voicing while a pin does not. Fix: put pin actions on the key's own tile. Right-click a tile for **PIN WHAT THIS KEY LAST PLAYED (Em7: E4 G4 B4 D5)**, **UNPIN** and **BACK TO DEFAULT**. FOCUS help on a pinned tile: `PINNED: SAME NOTES WHATEVER KEY, SCALE OR VOICE`. The existing 64-chord history already knows each key's last chord, so this replaces the trail.

**F5 CONFUSES: after a preset load, UNDO PIN turns into UNDO LOAD** (guide line 53). Nobody looks for "undo song load" on a pin button, and Leia has three undos (pin, list, load). Fix: make UNDO LOAD the top item of the SONG drop-down while it applies, and let UNDO PIN only undo pins.

**F6 CONFUSES: nothing says what is kept without pressing anything.** The list, pins and settings save themselves; only presets need SAVE. Seeing one SAVE button, a user assumes everything else is lost. Also, with REMEMBER SETTINGS off, pins are lost but the list is kept (guide line 51). Fix: FOCUS help on SAVE SONG reads `ALL WORK IS KEPT BY ITSELF; SAVE SONG MAKES A NAMED COPY`. Pins count as work and are always kept.

**F7 CONFUSES: `PRESET: (none)` and `NAME: type a name` never say of what.** SAVE also silently turns into OVERWRITE. Fix: `SONG: NEW, NOT SAVED`, `SONG NAME: TYPE ONE`, `SAVE SONG` / `SAVE OVER`, and `DELETE SONG` so it cannot be read as deleting a list cell.

**F8 POLISH: LAST means four things.** It appears in PIN LAST, LAST CHORDS, the status label LAST and INSERT LAST PLAYED HERE. Rename the status label to **NOW**.

**F9 POLISH: rename With KEY / Without KEY** to **KEEP KEY C** / **USE CURRENT KEY**.

## 2. Proposed lower panel

The model, as one line for HELP: *Each KEY plays a chord (choose it, or PIN it to freeze the notes); the PROGRESSION collects chords in order; a SONG keeps both under a name.*

Today, list open, 8 rows: RESET/PIN buttons, LAST CHORDS caption, trail, PEDAL OR KNOB, PRESET, list header, cells, fits. Shut: 6 rows.

| # | Row | Contents (6-column grid; the cell row keeps its 10 slots) |
|---|-----|---------|
| 1 | Key actions | RESET NOTE, RESET ALL, PIN LAST, UNDO PIN, CLEAR PINS, PANIC (PANIC moved to the end; others may place it) |
| 2 | Pedal or knob | unchanged (MENU > MIDI would save one more row; outside my angle) |
| 3 | Song | `SONG: Ballad in A ▼` (2 col; drop-down: names, UNDO LOAD) · `SONG NAME: TYPE ONE` (2 col) · `SAVE SONG` · `DELETE SONG` |
| 4 | Header | `▼ PROGRESSION 3/11: Em7, PAGE 1/2` (2 col) · PREVIOUS · NEXT · UNDO LIST · REDO LIST |
| 5 | Cells | `<` 8 cells `>` · **ADD** (Insert; help `ADD THE CHORD YOU JUST PLAYED`) |
| 6 | Fits | `WHAT FITS NEXT AFTER Em7: HOLD TO HEAR` + 6 cells |

`PINNED: E4 Em7, A4 Am7` moves to a `PINS E A` line under PLAYING in the display's status column, which has a free row there.

**Total: 6 rows open (was 8), 4 shut (was 6): the two rows 1.2X needs at 1024 x 768**, from removing the caption and trail alone.

MENU > SAVED LIST becomes MENU > PROGRESSION (WRAP AT THE ENDS, CLEAR, EXPORT .MID, EXPORT SHEET, OPEN EXPORTS FOLDER).

## 3. Remove or hide

- **The trail row and its caption `LAST CHORDS, NEWEST LEFT: CLICK TO PIN OR UNPIN`.** These cells look playable but are silent, and the tile right-click menu does their job.
- **The word SAVED everywhere except SAVE SONG**: the header, the menu group, guide headings and the export file name (`progression-<date>`).
- **STORE**: becomes ADD everywhere, including the learn job `ADD TO PROGRESSION`. The ini key `storecc=` stays for compatibility.
- **The guide section "Keeping chords you like"**: replace it with three sections in the model's order: Keys and pins, Progression, Songs.
