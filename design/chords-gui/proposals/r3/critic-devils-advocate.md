# Round 3 critic: devil's advocate

**Verdict: No. The height problem is fixed, but three of my six round-2 objections stand, and the OFF picture shows controls that look live.**

## SERIOUS
1. **The bands are still off the 19 px pitch, and the reason for that is gone.** Row tops are 143 and 162, then 193, 224 and 255 (31 px apart). The spec (line 10) puts this off to a DESIGN.md exception that is not written yet, and the drawer already breaks "one band height" at 1.5X: 6+18 with a 29 px pitch (report lines 33 and 39). Thin bands were only needed to fit 1.2X on a 768 px screen, which Q258 A dropped. Fix: make each band one full pitch (19 / 22 / 29). That adds 15 px at 1X (627, or 666 with the frame, under 728) and 20 px at 1.2X (729).
2. **Labels still head no group.** In r3-smart-1x-dark the groove at y184-185 is exactly 7 px below the row above (which ends at y176) and 7 px above the row below (which starts at y193). The same holds at y215 and y246. PLAY and STRUM each head a single row, so three rules 31 px apart read as lined paper. The first block (y143-176) has no band, which contradicts the spec's own rule (line 9: "every block between them gets one"). Fix: inside the full-pitch band, put the label low (4 px above its row). Merge PLAY and STRUM under one band, or give rows a and b a band too.
3. **The bottom is grouped against function.** The SKETCH band (y517) cuts LAST PLAYED (y495) off from ADD TO SKETCH (y526), although LAST PLAYED is what the sketch takes in (DESIGN.md 121 and 378, "INSERT LAST PLAYED HERE"). ALL NOTES OFF and RESET ALL now sit under "CHORDS FOR A". Fix: put the SKETCH band between the note-and-pin row and LAST PLAYED.
4. **Repeated words are not answered.** In r3-off-grey-1x-dark the pass-through sentence shows three times: in the display (y128), in the strip (y168) and in LATEST (y586). CHORD(S) appears three times between y246 and y331, and the list header "MAIN: CHORDS BUILT ON THIS NOTE" is a second heading only 16 px under the CHORDS FOR A band. SKETCH heads three buttons that each end in "SKETCH". The FREE strip just restates the SNAP TO KEY tick. Fix: the display says only "CHORDS OFF"; LATEST stays silent when OFF is entered; the CHORD ON EACH NOTE band becomes "NOTES" (the round-2 whole-window fix); the buttons become ADD / UNDO / REDO.
5. **The OFF greying is incomplete.** In both themes tile C stays lit (72F2D2 on display green, with orange focus corners, at x8-62, y255-307) and the STRUM tick stays bright and ticked (x338-348, y210-221). In light, greyed text (45423B) hardly differs from live text (18181A). Fix: grey the tick and the tiles, move focus off them, and use a lighter greyed text colour in light.

## MINOR
- Left captions (LAST PLAYED:, EMPTY:, FITS NEXT:, LATEST, HINT) still sit under centred bands. Declare them field labels in DESIGN.md.
- FITS NEXT now shows five blank boxes and has lost today's "PLAY A CHORD TO SEE FITS NEXT" (ChordsGui.h 836, 2078). This is a step back from today.
- The tile legend (▲ = home note, * = your choice, dotted = outside the scale) now shows only on hover or focus, and HINT has one line, shared with the control's own help (ChordsGui.h 1593-1609).
- BASS (cell 6) is the only tick box outside cell 3.
- STRUM unticked is not drawn, and it may look the same as OFF.

## Round-2 findings in this lens
- Holes: resolved in geometry (every row ends at x711), but the FREE strip fills its hole with words that say nothing new.
- Repeated words: SMART and STRUM fixed; the OFF sentence and CHORD(S) not.
- Labels heading no group: not resolved.
- Off-pitch bands: not resolved (put off, and 1.5X already disagrees with the spec).
- Two marking systems: half resolved (the upper window is consistent; the bottom still mixes styles).
- Height: resolved (612 against 609 at 1X, 709 against 705 at 1.2X).
