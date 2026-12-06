# 08 pins-trail: the LAST CHORDS row and pins

Material: chords-keep-dark.png, chords-memory-dark.png, chords-memory-closed-dark.png, img-M54-1.png; include\ChordsGui.h, include\PcChordRouter.h:347-381, docs\PC_CHORDS_GUIDE.md:104-109.

## 1. Findings, ranked

**F1 BLOCKS: three rows of identical chord cells, three different click rules.** Trail cells (row 24), saved cells (row 28) and WHAT FITS NEXT cells (row 29) all look the same: raised buttons with a chord name. Holding a saved or fit cell plays it. Clicking a trail cell plays nothing and quietly changes how a key behaves from then on (ChordsGui.h:1044, guide:106). A new user clicks "A4 Am7" to hear it, hears nothing, and now has a pinned key without knowing it. This breaks the rule that like things work alike.

**F2 BLOCKS: "pin" is never explained in the window, and it is a third way to fix a key's chord.** The chord list says "click one to make it A's chord" (your choice, marked *, for every A, and it follows key, scale and voicing). A pin freezes the exact notes on one physical key (A4 only) and ignores every setting. RESET NOTE sits beside PIN LAST but resets the choice, not the pin. Nothing on screen says how a pin differs from a choice, so a new user cannot tell which one they need.

**F3 BLOCKS: a pin covers one octave, but the mark covers the whole note.** The square is drawn on the tile by note name (ChordsGui.h:1657, `tilePinned[... % 12]`), but the pin lives on a single key (PcChordRouter.h:354). In chords-keep-dark.png the A tile carries the pin mark, yet A3 and A5 play A's normal chord, and the list for A still says "playing (default)". The window contradicts itself.

**F4 CONFUSES: "A4 Am7" reads as two chords.** In chord symbols "A4" often means A suspended 4th. The octave number of the key that was pressed is not something a new user expects to see on a chord cell.

**F5 CONFUSES: the two rows run in opposite directions.** The trail puts the newest on the LEFT, but STORE adds to the RIGHT end of the saved list. The two rows sit four rows apart and both mean "chords I played".

**F6 CONFUSES: three undo buttons in the lower panel, and one of them changes job.** UNDO PIN (row 22), UNDO LIST (row 27), and UNDO PIN turning into UNDO LOAD after a preset loads (ChordsGui.h:996). Undoing a preset load has nothing to do with pins.

**F7 CONFUSES: the buttons repeat the row.** PIN LAST does the same as clicking trail cell 1. In almost every case UNDO PIN does the same as clicking that cell again. CLEAR PINS is a rare, destructive action that takes a full-size button on the main face.

**F8 CONFUSES: row 22 mixes three jobs.** It holds chord-list resets (RESET NOTE, RESET ALL), an emergency button (PANIC) and pin actions. The pin buttons are cut off from their own trail by a caption row.

**F9 POLISH: the trail remembers 64 chords but shows 6.** It has no way to page back, so 58 of them can never be seen.

**F10 POLISH: one mark, two meanings.** A lit trail cell uses the same orange lamp as the selected mode button (SMART).

**Outside my angle (severe):** STORE sits on the saved-cells row (row 28), so it disappears when the list is shut, even though storing still works through the Insert key. The guide admits this ("lights the triangle for a second").

**Verdict on pinning:** the feature is real but narrow: it freezes one exact voicing on one key against later changes, and a pedal can do it hands-free. That does not justify two rows plus three buttons. The trail and the saved list should be one thing: chord cells that you hold to hear and right-click to act on.

## 2. Proposed lower panel (list open)

Today: rows 22-29 make 8 rows above the footer. Proposed: 6 rows, which saves the **two rows** the 1.2X target needs.

| Row | Contents (6 two-column cells per row, one grid) |
|---|---|
| 22 ACTIONS | RESET NOTE · RESET ALL · PANIC · **PIN LAST TO KEY** (when the newest chord is already pinned, the label reads **UNPIN LAST**) · **STORE LAST** (moved up, so it is visible whether the list is open or shut) · one free cell for another reviewer's needs |
| 23 PEDAL OR KNOB FOR | unchanged (old row 25). The learn jobs PIN LAST and UNDO PIN become PIN OR UNPIN LAST |
| 24 PRESET | unchanged (old row 26). UNDO LOAD moves into the PRESET drop-down as its first item, "UNDO LOAD: BACK TO BEFORE <name>", and appears only after a load |
| 25 SAVED LIST header | unchanged (old row 27) |
| 26 cells | < · 8 cells · >. The cell freed by STORE gives the names more width. Paging left from page 1 reaches a **RECENT** page: the last chords played, **newest on the right** like the saved list, hatched to show they are not saved, and the header reads "RECENT: LAST 64 PLAYED, NOT SAVED". Hold to hear, as on every other cell. Right-click gives **STORE IN SAVED LIST** and **PIN TO A4 / UNPIN A4** |
| 27 WHAT FITS NEXT | unchanged |

With the list shut, rows 26-27 fold away as they do today, and STORE LAST and PIN LAST stay visible in row 22.

How pins become visible and explained, without a row of their own:
- The chord list for a note with a pin gets a first line in its own colour: `A4 PINNED: Am7 (E4 G4 B4 D5). OTHER A KEYS PLAY THE CHOICE BELOW. CLICK TO UNPIN`. This fixes F2 and F3 in the place the user is already looking.
- The tile mark stays, and the FOCUS line on a tile names the pinned key or keys ("A4 PINNED").
- The help text for PIN LAST TO KEY reads: "Freeze the chord you just played on that one key; changing key, scale or voicing will not change it."
- Trail and pin labels drop the octave number unless a pin is involved, where they say "A4 KEY" (fixes F4).

## 3. Remove or hide

- **Trail caption row and trail row** (rows 23-24): replaced by the RECENT page and the right-click menu.
- **UNDO PIN button**: PIN LAST becomes a toggle, and Ctrl+Z after a pin should undo it (one undo for everything).
- **CLEAR PINS button**: moves to a new MENU > PINS with UNPIN ALL (keeping the CONFIRM step) and a list of the pinned keys, each with UNPIN. It is rare and destructive and does not belong on the main face.
- **"PINNED: E4 Em7, A4 Am7" caption**: replaced by the pinned line in the chord list and MENU > PINS.
- **Clicking a cell that pins without sound**: no chord cell should change state on a plain click.
