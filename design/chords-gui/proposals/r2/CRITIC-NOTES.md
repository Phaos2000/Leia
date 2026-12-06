# Round 2 critic notes (parent's running summary)

## Devil's advocate
- Verdict: grouping better than today, but the picture is not clearly better (lined paper, +29 px). Y is the best marker; a two-column layout beats all three.
- SERIOUS:
  - holes on the right of the mode row (SMART cell 6 empty, FREE hint ends at x 576, OFF line ends at x 298);
  - repeated words (the SMART label under the SMART button, STRUM over the STRUM switch, OFF text 3 times);
  - centred labels sit on the centre split and head no group;
  - 12 px bands knock rows off the 19 px pitch;
  - two marking systems (centred labels against left captions below);
  - height.
- PROPOSAL: two columns of sections using the centre split:
  - left: CHORDS (OFF SMART FREE / KEY SCALE[2]), then SMART (EXTENSIONS[2] RANGE[1] / LEAD TO[2]);
  - right: PLAY (VOICING[2] BASS / KEYS[2] LATCH), then STRUM (DIRECTION[2] STRUM / LENGTH RATE SYNC);
  - two caption rows of a full 19 px pitch in the left-caption style, so it is back on the grid;
  - switches all in column 6;
  - about 628 px at 1X and about 727 px of canvas at 1.2X.
- 1.2X can only fit 728 if the chord list loses about 2 rows.
- Must keep: one job per section; the mode's controls under the mode buttons.

## Musician workflow
- Verdict: clearly better for a player; Y wins.
- SERIOUS:
  - OFF shows live controls that do nothing (PcChordRouter.h 1171-1177: OFF passes the notes straight through), so grey PLAY and STRUM in OFF, or at least say so; show the OFF text once only.
  - The STRUM switch sits mid-row and STRUM is said twice: put the tick in the section label ("[x] STRUM", a group-box checkbox), which frees cell 3 so RATE can come first.
  - KEY sits directly above KEYS (confusable): swap the PLAY halves to KEYS[2] LATCH | VOICING[2] BASS.
- MINOR:
  - PLAY is a vague name (SOUND or VOICING would be clearer);
  - FREE could become "SAME SHAPE" (the user's call);
  - for RANGE, CHROMATIC could become COLOUR or CHROMA, or RANGE gets 2 cells;
  - KEY and SCALE under CHORDS is fine, and so is BASS beside VOICING;
  - 1366x768 laptops don't fit 1.2X.
- Must keep: the mode's section under the lit mode, named after it.

## Demarcation
- Verdict: all three beat today; X wins on this lens, Y second, Z last.
- SERIOUS:
  - Y's label sits midway between rows and belongs to neither; it is off the grid and read last, at x 360. If Y stays: a full 19 px band with the label low in it.
  - Z's frames merge with the control outlines, and its titles touch the controls.
  - X looks like a striped ladder and is tallest: drop the mode caption (it repeats the lit button) and the STRUM caption.
  - The STRUM switch is in the wrong place: make "[x] STRUM" the caption tick box (2nd vote).
- MINOR:
  - give CHORD ON EACH NOTE the same heading and rule;
  - LEAD TO across 3 cells, so the right edge is flush;
  - dim the FREE hint;
  - indent the OFF sentence to x 18;
  - grey KEY and SCALE in OFF.
- Must keep: every section break on the 19 px grid.

## Whole window
- Verdict: Y beats X and Z, but the window is half organised: centred labels from y 146 to 255, then left captions or nothing.
- SERIOUS:
  - "CHORD ON EACH NOTE" reads as the tail of STRUM: make it a band "NOTES", legend to HINT and HELP. "CHORDS FOR A: CLICK ONE..." becomes a band "CHORDS FOR A" (changes with the note), instruction to HINT.
  - The bottom (y 521-597: note and pin row, LAST PLAYED, sketch rows, FITS NEXT) has no marks: one band "SKETCH", header shortened to "EMPTY: PLAY, THEN ADD".
  - The band must look exactly like the menus' centred group label. Height: full 19 px rows (666 px), or declare "text-only lines use the footer's 12 px pitch" (recommended).
  - The SMART band repeats the lit button: drop it; first band "MODE" (tray word; CHORDS appears 4 times within 200 px).
  - With all fixes: about 616 px at 1X, about 713 canvas at 1.2X.
- MINOR: declare that the head (ports, status, display) and footer carry no label; KEY/SCALE sit under MUSIC in the tray; OFF has 4 wordings; draw the empty FITS NEXT cells; ALL NOTES OFF to cell 6 or MENU > MIDI.
- Must keep: one kind of section mark, drawn like the menus' label, with a declared rule for where marks start and stop.

## Mode states
- Verdict: clearly better; nothing jumps between modes (checked by eye). Y wins; OFF is weakest.
- SERIOUS:
  - OFF pretends PLAY, STRUM, KEY, SCALE work (STRUM ticked, tiles live, "CLICK ONE TO MAKE IT C'S CHORD"); PcChordRouter.h line 359: everything passes through. The spec's DESIGN.md line 181 citation is wrong (it is about arrow keys skipping greyed rows). Interim text: "KEYS PASS THROUGH UNCHANGED. KEY, SCALE, PLAY AND STRUM WAIT FOR SMART OR FREE."
  - The OFF line looks like filler (x 12) and is the 4th place saying it; label "CHORDS OFF" like the display.
  - Mode label tied to its buttons only by the word: show the orange lamp before it.
  - SMART cell 6 empty: LEAD TO in 3 cells.
- MINOR: FREE hint repeats the switch; CHROM... cut; HINT row blank in all pictures; FREE hint and OFF line start at different x.
- Must keep: mode section same height in every mode.
- Not drawn: FREE with SNAP on; focus per mode; open drop-down over PLAY; mode changed from outside with a drop-down open; OFF with held key, LATCH, learning; OFF/FREE 1.2X light; 1.5X; pinned tiles in OFF.

## Screen fit
- Verdict: Y best for height; keep bands thin. The drawer's fit is wrong: frame is +39 (DESIGN.md 18-20, 214-217), so 728 allows 689 canvas. Y 1.2X (739) is 50 over; today (705) is 16 over, accepted as exception 22.
- SERIOUS:
  - Bands cannot get thinner and still read as headings.
  - Full-row bands add 28/32 px and look like the rejected label rows; off-grid rows are invisible since every row is full width; 19 is prime, so no smaller band restores the grid. Declare a numbered exception (bands 16 px at 1X, 18 at 1.2X) and test that all bands are equal.
  - Two marking styles: captions to bands (saves 14/16).
  - Savings: captions to bands 14/16; chord list 13 to 11 rows 19/22; LATEST into the top status line 12/14; drop the CHORDS band 12/14. First three: 593 at 1X, 687 at 1.2X (726 with frame).
  - Decide first whether 1.2X on 768 is a goal (today it is not).
- MINOR: 1.2X band line 1 px low (draw at 169-170); 1.5X undrawn (estimate 967 with frame); Z 1.2X undrawn.
- Must keep: one band height everywhere, labels centred between equal gaps.

## Sizing and text fit
- Verdict: better; RATE 1 cell; every drop-down at its minimum; Y wins.
- SERIOUS:
  - RANGE cut ("CHROM...") and CHROMATIC is also a SCALE value: box shows "IN KEY+" (ChordsGui.h line 1223): IN KEY / IN KEY+ / ANYTHING.
  - LEAD TO is the new oversized box: 2 cells showing only the numeral (ChordsGui.h 1225-1228). Show the full value (about 89 px max, fits 157). Reject 3 cells.
- MINOR: SMART cell 6 notch acceptable (FREE also ends in cell 5), or LEAD TO in cells 5-6; FREE hint "ON: CHORDS STAY IN THE KEY"; OFF line "PICK SMART OR FREE TO MAKE CHORDS."; DIRECTION values "LOW TO HIGH" etc. (still 2 cells); RANGE in the switch column is a noted exception.
- Fine: KEY, SCALE, EXTENSIONS, FAMILY, VOICING, DIRECTION minimal; KEYS 167/175; LENGTH needs "STEP"; RATE fits.
- Must keep: fewest cells for the longest box text (after short forms), right margin arrow + 4.

## Build feasibility
- Verdict: clearly better, Y wins, but Y as drawn breaks the one-grid rule.
- SERIOUS:
  - 12/14 px bands take every later row off rowY(k) (ChordsGui.h 326; test onRow test_chords_gui.cpp 183). Either band + gap = one pitch, or a per-section grid taught to gridOk (250-282) and onRow. Drop the CHORDS band to win height.
  - Row positions live in two places (finishMetrics 53-168 with asserts 287-293, and the k counter in buildLayout 864-1004): derive one from the other.
  - Tab order is enum order (665-682, tabNext 1672), no longer the visual order: reorder or add a tab table; rewrite tests 2111-2206. arrowNext is geometric and follows by itself.
  - Hiding the unlit mode: focus may sit on a hidden control (move it on mode switch); modeControl/modeGreyRow (1686-1701) and "SMART MODE ONLY" greyReason texts (1118-1140) go dead; test line 197 breaks.
  - No band size for 1.5X; add a band field to Metrics for all sizes with a gridOk rule.
- MINOR: the centred-label code lives in PopupMenuGui.h 776-879 (which includes ChordsGui.h) and assumes a full slot: move it into ChordsGui.h with a band-height parameter; two kinds of rule (render 1638 single colour vs etched); lamps/ticks at left + 10 (drawControl 1276, 1286) break testCentred and the 6 px letter grid; RANGE; SYNC TO TEMPO needs enum, controls(), help, router state.
- Must keep: one declared grid, every row top from one formula, checked by a test. Drag-to-resize unaffected.

## Themes and legibility
- Verdict: all better; Y wins, but only fully in light: dark lines nearly vanish.
- SERIOUS:
  - Y dark groove 0A0B0D over 3A3F47 on 1F2227 is about 1.2-1.5:1 (light about 2.6:1); labels float as lone words. Fix: dark groove lighter edge about 5A606A (about 2.4:1) under a black shadow.
  - X and Z in dark use the same invisible 1 px line; Z's frames vanish, titles 2-3 px above buttons, double lines 3-4 px apart.
  - "Dim" text is not dim: FREE hint, OFF line and "CHORD ON EACH NOTE" use the label colour A8ACB0 / 45423B, while the bottom hint is bright D8DCE0: two hint styles. Fix: one quieter hint colour (about 8A8E94 dark, 55524A light), or match the bottom hint.
- MINOR: unlit lamp outline invisible in dark (use 5A606A); light unticked box filled display green like ticked (use face colour); lit lamp 7.4:1 dark vs 3.1:1 light (light lamp about D85A1C); drop-down prefixes 4.6:1 dark vs 8:1 light; band lettering only 3 px clear.
- Must keep: labels in the caption colour on a groove in the bevel's own colours; fix only the dark groove strength.

## Grid, proportion and eurythmy
- Verdict: Y clearly better and wins, if the mode section's right edge is fixed.
- SERIOUS:
  - Ragged right edge of the mode section (SMART ends x593, FREE hint x574, OFF line x12-292): LEAD TO 3 cells; FREE hint and OFF line in sunken read-out strips (x362-711, x8-711); at least centre the OFF line on x359.5.
  - The block has no bottom edge (STRUM ends y262, then a left caption at y271): a 2 px etched rule at y265-266, x8-711, no extra height.
  - Z breaks the column grid (frames at x4/x715, titles at x12, uneven insides, doubled lines 6 px apart): reject Z.
- MINOR: Y's 31 px section pitch drift is invisible; declare 4 px gap + 12 px band (14 at 1.2X) in DESIGN.md as the one section spacing; labels sit halfway between rows (move label and rule 2 px down); right half splits differently per row (accept, add no more); column 3 is not purely switches (RANGE); free text should start at x8 / x362, not x12 / x366.
- Must keep: every control edge on the six cells; the centre gap x358-361 (x420-423 at 1.2X) never crossed; labels centred on it; section spacing four times the control gap (16 against 4).

## Tally
- Marker: Y 8, X 1 (demarcation), two-column 1 (devil's advocate). Z rejected by 4.
