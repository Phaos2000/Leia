# Chord block in sections, round 2 spec (2026-11-29)

The user's diagnosis (Q255): "nothing is demarcated. its a bunch of different and sometimes related sometimes unrelated functions all stuck in the same area". Layouts A to D are superseded. This spec comes from round 1 (grid, flow, sizing and visual-weight critics). Pictures only: no commit, no change to Leia.

## Sections (top to bottom)
Every section has a label and holds one job. Columns 1 to 6 are the 114 px cells. Every row breaks after cell 3 (a straight centre split runs the full height).

1. CHORDS: OFF[1] SMART[1] FREE[1] | KEY[1] SCALE[2]
   The mode comes first; KEY comes before SCALE, the way musicians say it ("C major").
2. The mode's own section. Its label is the name of the lit mode, and it sits directly under the buttons that pick it.
   - SMART: EXTENSIONS[2] RANGE[1] | LEAD TO[2] (cell 6 empty, or LEAD TO[3] if that reads better: draw the better one and say which)
   - FREE: FAMILY[2] SNAP TO KEY[1, switch] | one dim hint line across cells 4-6 (for example "SNAP TO KEY KEEPS CHORDS IN THE KEY")
   - OFF: one dim line across all six cells: "KEYS PASS THROUGH UNCHANGED. PICK SMART OR FREE."
   The section has the same height in every mode, so the window never jumps.
3. PLAY: VOICING[2] BASS[1, switch] | KEYS[2] LATCH[1, switch]
4. STRUM: DIRECTION[2] STRUM[1, switch] | LENGTH[1] RATE[1] SYNC TO TEMPO[1, switch]

Columns 3 and 6 hold the on/off switches in PLAY and STRUM (and SNAP TO KEY in FREE), so switches line up vertically.

## Sizing rules
- Narrow every drop-down's right margin from 21 px to the arrow plus 4 px (17 px at 1X). That adds one character at every size, so RANGE (9 characters) fits in 1 cell, and CHROMATIC, ONE STEP and DOMINANT fit too.
- RATE is 1 cell (longest value VELOCITY, 8 characters).
- Each drop-down gets the fewest cells that fit its longest real value. If one does not fit the cells above, report it with the numbers rather than widening it.
- Tick boxes and lamps sit at the cell's left edge + 10 px, with the label after them, never centred.
- Unlit lamps look the same everywhere.

## How the sections are marked: three candidates, one per picture set
Use exactly one device per set; never mix them.
- X, caption row: a 19 px grid row before each section, holding a dim left caption at x 8 (drawn like LAST PLAYED:) and a 1 px rule from 4 px after the caption to the right edge. About +76 px at 1X.
- Y, centred group label: a 12 px band in place of the 4 px gap before each section, holding "---- STRUM ----" exactly like the pop-up menus' group label (DESIGN.md lines 466-469). Draw the line in the bevel's dark and light edge colours, not black. About +48 px at 1X.
- Z, frame with title in its top line: a 1 px frame drawn in the existing gaps around each section, the label set into the top edge. About +44 px at 1X.

## Pictures wanted (whole window, not the block alone)
In D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\r2\
- For each of X, Y and Z: SMART, FREE and OFF, at 1X dark: 9 pictures, named r2-<X|Y|Z>-<smart|free|off>-1x-dark.png.
- For the one you think is best: the same three modes at 1X light and 1.2X dark too.
- In the SMART pictures, show SYNC TO TEMPO on (RATE: 1/16); in the FREE ones, SYNC TO TEMPO off with RATE at VELOCITY.
- In OFF, PLAY and STRUM stay live, as DESIGN.md line 181 says today. (Greying them in OFF is a later user choice.)
- Report the window height at 1X and 1.2X for each candidate, and whether 1.2X fits a 728 px usable screen.

## Not changing
- CLOCK IN, TEMPO and TAP stay in MENU > MIDI.
- SMART and FREE share one section (Q242 A).
- Names stay as today (KEYS stays KEYS).
