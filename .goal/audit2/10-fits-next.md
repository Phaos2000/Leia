# 10 - WHAT FITS NEXT (reviewer 10, slug fits-next)

Angle: does a new user understand what the six chords are, why these, how to use them, and how they relate to STORE and the saved list.

## 1. Findings, ranked

**F1 BLOCKS - the row loses its only label exactly when it becomes useful.** Empty, the row reads `PLAY A CHORD TO SEE WHAT FITS NEXT` (ChordsGui.h:1416-1417, 1726-1728). Once a chord is played that line is replaced by six unlabelled buttons (`V G`, `vi Am` ...) directly under the eight saved cells (ChordsGui.h:930, 1025). A new user reads them as more saved chords, or as page two of the list. Nothing on screen says "suggestion", "after what", or "in which key". The earlier drawer review decided a first-cell caption `WHAT FITS NEXT AFTER Am7: HOLD TO HEAR` (.goal\audit\DRAWER_REVIEW.md:43, item 21); it was never built.

**F2 BLOCKS - the row changes as soon as you let go of a suggestion, so you cannot compare them.** Holding a fit cell calls `auditionOn`, which sets `lastPlayed` and adds one to `lastPlayedCount` (PcChordRouter.h:743-744). On release, `fillMemory` sees a new played chord, sets `fitFromItem = false` and ranks again from the suggestion you just heard (ChordsGui.h:1708-1715). Try suggestion 1 and the other five are gone, replaced by what fits after suggestion 1. The natural "hear three, keep the best" never works; the row looks random. No test covers this.

**F3 BLOCKS (finding it) - on first run the row does not exist.** The drawer starts shut (`drawer=` missing means shut, guide line 115), and WHAT FITS NEXT lives inside it. A new user never sees it unless they open a header that says `SAVED LIST EMPTY: CLICK TO OPEN`, which mentions nothing about suggestions.

**F4 CONFUSES - how a suggestion reaches the saved list is said two opposite ways.** FOCUS help: "Hold to hear this chord; it fits after the current one. STORE then saves it" (ChordsGui.h:1058). Guide line 121: "it is not stored until you play it and press STORE". The code agrees with the help (holding makes it the last played chord, STORE saves it), but "play it" in the guide makes a user go back to the keyboard and look for it.

**F5 CONFUSES - "after the current one" hides what it is ranked from.** The rule is "whichever happened last: a chord played or a saved item chosen" (ChordsGui.h:1705-1715). Nothing shows which chord that is. With a saved cell lit and a different chord just played, the user cannot tell which one the six follow.

**F6 CONFUSES - "why these" uses jargon.** The FOCUS text per cell is e.g. `V G, strong pull home: G3 B3 D4, 2 notes shared, 3 semitones of motion` (ChordsGui.h:1737-1742). "Semitones of motion" is jargon; the key and scale that limit the choice (ChordFit.h:12, settings `tonic/scale/colour`) are never named, so "change SCALE to see other ideas" (the whole point, guide line 113) cannot be discovered.

**F7 POLISH - roman numeral first.** `iii Em` puts the least familiar part first. The name is what the user recognises; the numeral matches the tiles above, so keep it, second.

**F8 POLISH - mockups never show the row working.** chords-memory-dark.png and the 1.2x version are captioned "what fits next" (ChordsGui.h:2168) but show the empty line, because the demo holds a cell and `fillMemory` returns early while anything is held (ChordsGui.h:1708). The guide image likely shows the same. Render the demo with nothing held.

## 2. Proposed fit row (and one row saved)

Fixes in behaviour:
- **Anchor**: keep a `fitAnchor` item in the View. Replace it only on a chord played from a keyboard, STORE, choosing a saved cell, UNDO/REDO LIST, or a KEY / SCALE / COLOUR change. Holding a fit cell still sets `lastPlayed` (so STORE saves it) but does not move the anchor. Result: hear any of the six, as often as you like; STORE the one you want; the stored chord becomes current and the row moves on to what fits after it. That makes the walk "hear, STORE, next six" visible and teaches the STORE link by itself.

Fit row layout (one row, six columns, the same grid as today):
- Column 0: a flat caption cell (drawn like the label text, not a button): `NEXT AFTER Em7` (squeezed, "..." only if needed). Single note: `NEXT AFTER NOTE D4`.
- Columns 1-5: five suggestions, name first: `G  V`, `Am  vi`. Five is enough; the sixth is the weakest.
- Empty: `PLAY A CHORD: CHORDS THAT COULD COME NEXT IN C MAJOR SHOW HERE. HOLD ONE TO HEAR IT, STORE KEEPS IT` (about 95 characters, fits 1X).
- Nothing fits: `NOTHING IN C MAJOR FITS AFTER Em7: TRY ANOTHER SCALE`.
- FOCUS help per cell: `G (V), STRONG PULL HOME: G3 B3 D4. KEEPS 2 NOTES, SMALL MOVE. COULD FOLLOW Em7 IN C MAJOR. HOLD TO HEAR; LET GO AND PRESS STORE TO ADD IT TO THE SAVED LIST.` Replace "N semitones of motion" with SMALL / MEDIUM / BIG MOVE (0-4, 5-8, 9+).
- FOCUS help on the caption cell: `SUGGESTIONS ONLY, NOT SAVED. RANKED BY NOTES KEPT, SMALL MOVES AND THE PULL HOME, USING ONLY CHORDS IN KEY AND SCALE. CHANGE SCALE AT THE TOP FOR OTHER IDEAS.`
- Shut header text names the feature: `SAVED LIST EMPTY: CLICK TO OPEN (STORE, NEXT-CHORD IDEAS)`, or for a filled list keep the count and let FOCUS help say it.

Row saving, like with like: the LAST CHORDS strip and the fit strip are the same thing (six chord cells derived from what you just played), one looking back, one looking forward. Give both the same in-row caption pattern and drop the separate caption row:
1. RESET NOTE / RESET ALL / PANIC / PIN LAST / UNDO PIN / CLEAR PINS (unchanged)
2. `LAST (CLICK TO PIN)` caption cell + five last chords (replaces caption row + six cells; "NO KEY IS PINNED" moves to the FOCUS help of PIN LAST and the status line)
3. PEDAL OR KNOB row
4. PRESET row
5. SAVED LIST header row
6. < eight cells > STORE
7. `NEXT AFTER Em7` caption cell + five suggestions

7 rows open against 8 today: one row saved from my angle; the second must come from the pedal/preset rows (others' angles).

## 3. Remove or hide

- Remove the sixth suggestion (room for the caption).
- Remove "semitones of motion" and "notes shared" wording from the UI.
- Do not add a separate "WHAT FITS NEXT" caption row: it costs a row and splits the caption from its cells.
- Rejected: moving the suggestions into the big chord list. Clicks there mean "make it this note's chord"; mixing "hear a suggestion" into it would make one list do two opposite things.
