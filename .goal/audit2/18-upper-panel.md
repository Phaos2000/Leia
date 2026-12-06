# 18 - Upper panel (reviewer 18)

Images: chords-memory-dark.png, chords-free-dark.png, chords-off-dark.png, chords-disconnected-dark.png, chords-smart-list-closed-dark.png. Code: include\ChordsGui.h. Today's 1X rows (ChordsGui.h:131-151): 0 ports, 1 status, 2-5 display, 6 KEY/MODE, 7 VOICE/PLAY, 8 COLOUR...SNAP, 9 tile caption, 10-12 tiles, 13 list title, 14-21 list (8 rows), lower part from 22.

## 1. Findings, ranked

1. **CONFUSES - the status row repeats what the display already says, and names a thing that does not exist.** Row 1 says "Running: IN -> chords -> OUT. In your music program, use OUT as the MIDI input." No control or port is called OUT; the port is named in SEND TO ("loopMIDI Port"). The display's right block already shows IN and OUT ticks. It is mixed case, against the all-capitals rule. Fix: remove the row (frees 1 row, see section 2). Put a lamp plus a short state in cells 4-5 of the ports row: "READY", "KEYBOARD MISSING", "PORT MISSING". The full sentence goes on the LAST line of the foot: "KEYBOARD IN MISSING: PLUG IT IN OR PICK ANOTHER". The first-run hint, rewritten as "IN YOUR MUSIC PROGRAM, RECORD FROM THE PORT IN SEND TO", goes in HELP.

2. **CONFUSES - "NEVER SEND TO THE INPUT KEYBOARD" takes two cells of the top row for a safety setting that should never be changed.** A new user reads it as a warning they must act on. Fix: move it to MENU > MIDI as a ticked item. The tick stays on by default and its behaviour is unchanged. This frees cells 4-5 for the status in finding 1.

3. **CONFUSES - the list title is a row of its own, and the list repeats one phrase on every line.** Row 13 says "Chords for E: click one to make it E's chord." Every MAIN line then says "soft stand-in for home" (eleven times in chords-memory-dark.png, "home" in chords-off-dark.png). It repeats because purposeOf (ChordFunctionLabel.h:103) depends on the note, not on the chord. The phrase is also jargon. Fix: delete row 13. Make the list's first line, pinned in place and in heading colour, "CHORDS FOR E - iii: CAN REPLACE THE HOME CHORD, SOFTER - CLICK ONE TO USE IT". Drop the purpose column from MAIN lines and keep it only for BASS and LEAD lines, where it changes from line to line. This frees 1 row.

4. **CONFUSES - row 8 always shows controls for both modes, and half of them are greyed.** In SMART, FAMILY and SNAP TO KEY are grey. In FREE, COLOUR, RANGE and LEAD TO are grey. Nothing says why. Fix: show only the current mode's group in cells 0-2:
   - SMART: COLOUR, RANGE, LEAD TO.
   - FREE: FAMILY (2 cells), SNAP TO KEY.
   - OFF: dim text "OFF: NO CHORD SETTINGS".

   Cells 3-5 stay empty, and the controls that change with the mode sit together.

5. **CONFUSES - OFF still looks live (earlier audit C11 not done).** chords-off-dark.png shows "OFF: KEYS PASS THROUGH UNCHANGED", yet all 12 tiles show bright chords, the list lists chords, and VOICE, BASS and the rest look enabled. Fix: dim the tiles and the list in OFF, and disable the chord controls.

6. **CONFUSES - RANGE suggests the pitch range of the notes.** To a musician, "RANGE: Spice" reads as an octave or register setting. It actually chooses which chords SMART offers. Fix: rename it ALLOW, with values IN KEY / KEY + SPICE / ANYTHING.

7. **CONFUSES - KEY and KEYS sit one above the other in the same column.** "KEY: C" is stacked on "KEYS: Every key plays its own note". Fix: rename KEYS to KEYS PLAY, with values OWN NOTE / SCALE (WHITE). It sets how the keyboard is read, so it could also move next to KEYBOARD IN.

8. **CONFUSES - LEAD TO shows only a numeral or "Off".** Exception 14 cuts its value to the numeral. "LEAD TO: III" or "LEAD TO: Off" tells a newcomer nothing. Fix: show the chord name ("LEAD TO: G"). The focus help should read "ADDS CHORDS THAT LEAD INTO G TO EVERY NOTE'S LIST".

9. **POLISH - the mode appears in four places:** the title icon, the display lamps, the OFF/SMART/FREE buttons and the tile states. KEY C MAJOR and KEYS ALL KEYS in the display copy the pickers directly below them. The display lamps look clickable but are not. Fix: drop the mode lamps, the KEY line and the KEYS line from the display's right block. Use that space for the full IN and OUT port names with their ticks, plus PLAYING.

10. **POLISH - mixed case.** The status text, the list title, the list text ("playing (default)") and the picker values ("Close", "Spice", "Off") break the all-capitals rule.

11. **POLISH - the tile legend line is long and slightly wrong.** The tiles show "^", but the legend explains a filled triangle. Fix: shorten it to "CHORD ON EACH NOTE (^ HOME  * YOUR CHOICE  DOTTED: OUTSIDE THE SCALE)", using the glyph the tiles actually draw.

## 2. Proposed layout of the upper part (the lower part starts higher)

| Row | Contents |
|---|---|
| 0 | KEYBOARD IN (cells 0-1), SEND TO (cells 2-3), status lamp with READY / KEYBOARD MISSING / PORT MISSING (cells 4-5) |
| 1-4 | Display. Left: NOTE, chord in dot matrix, FUNCTION. Right: IN and OUT port names with ticks, PLAYING |
| 5 | KEY, SCALE (2 cells), OFF, SMART, FREE |
| 6 | VOICE, KEYS PLAY (2 cells), BASS, LATCH, STRUM |
| 7 | Current mode only: COLOUR, ALLOW, LEAD TO (SMART), or FAMILY (2 cells) and SNAP TO KEY (FREE). Cells 3-5 empty |
| 8 | Tile caption (shortened) |
| 9-11 | 12 note tiles |
| 12-18 | List, 7 rows. First line is the pinned title from finding 3 (about 10 chord lines show; it scrolls) |
| 19+ | Lower part, unchanged by this reviewer |

The rows saved:
- the status row (findings 1 and 2);
- the list title row, moved inside the list (finding 3);
- one list row (8 rows down to 7).

That is 3 rows, which brings the 1.2X canvas from 741 to 675; with the 29 px title bar that is 704, under 728. The first two alone give 697 + 29 = 726, which also fits. So the upper part can hand the lower part its two rows. The third row is slack, or gives back one lower row that another reviewer wants to keep.

Optional fourth row: merge KEY and SCALE into one 2-cell "KEY: C MAJOR" picker (the display already shows them that way), and move KEYS PLAY up beside KEYBOARD IN. Then the remaining controls fit in 12 cells across two rows:
- KEY (2 cells), VOICE, OFF, SMART, FREE;
- BASS, LATCH, STRUM, then the current mode's group directly under the mode buttons.

The cost is a two-level KEY menu, and the status would need another place.

## 3. Remove or hide

- **The status row:** its content goes to the ports row, the foot and HELP.
- **NEVER SEND TO THE INPUT KEYBOARD:** moves to MENU > MIDI (still ticked by default).
- **The separate list-title row:** becomes the list's own first line.
- **The repeated purpose text on MAIN list lines:** shown once in the title.
- **The greyed half of row 7 (today row 8):** hidden instead of greyed.
- **The duplicate mode lamps, KEY line and KEYS line in the display:** already shown on the controls below.
