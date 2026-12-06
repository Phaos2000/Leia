# Critic: build feasibility (round 3)

1. Verdict: No, not ready to build: five build rules (grid, focus, tab order, STRUM tick, LEAD TO width) are undefined or contradict the code and tests.

2. SERIOUS
- S1 Grid formula (all pictures, every row from y177 at 1X). Rows follow row0 + k*pitch + n*bandH (n = bands above; matches all 17 drawer y values). rowY (include\ChordsGui.h:326), onRow (tests\test_chords_gui.cpp:183) and finishMetrics 118-168 use row0 + k*pitch. Fix: add bandH {12,14,18} and band text offset to Metrics, one rowTop(k,n) used by finishMetrics, buildLayout and onRow; new gridOk rule; H 612/709/931, kRowStrum 224/259/340 (static_asserts 280-294; tests 206, 281-314, 326-344). Variant F (labels above, HAbove, test 316, 337-344) has no r3 form: delete or redefine.
- S2 Hidden SMART/FREE row b (r3-smart/free). The unlit set must be visible=false (test 197 breaks). Focus or hint can sit on a hidden control: hintText 1596 does not check visibility; Enter would open a hidden picker. Fix: on every mode change (click, preset, MIDI) move focus to the mode radio and close any open drop-down. greyReason 1129-1133 and modeGreyRow 1700-1708 go dead; redefine for OFF and STRUM-off. Strips (FREE x362-711, OFF x8-711) need a non-focusable readout kind or row-fill test 254-274 fails.
- S3 Tab order (all). New order (OFF SMART FREE KEY SCALE; KEYS LATCH VOICING BASS; STRUM; DIRECTION SYNC RATE LENGTH; ... ALL NOTES OFF last) is not enum order (665-683; tabNext 1679). Fix: an explicit tab table; rewrite testFocus 2145-2214, 2229-2236.
- S4 "[x] STRUM" in the band (r3-off-grey-1x-dark y208-223). Not a cell: breaks checkGrid 201-207, 232, 300 and testCentred 451; drawControl Toggle draws a bevel. Hit rect must be tick-box height (about 10 px at 1X) and focus ring (focusOut 2/2/3) must stay inside the band: 1X clears STRUM row by 1 px only. Picture draws the tick box lit in OFF (draw3.cpp:94 passes true) though OFF greys STRUM. Fix: new band-toggle kind with its own tests; grey it in OFF.
- S5 LEAD TO 3 cells (r3-smart, x362-711 row b). Breaks "nothing 3 cells" (ChordsGui.h:39) and Picker 1-or-2 test 235. Fix: numbered exception plus test; boxText 1228-1237 and testPickerFit 967 re-measured for full values.
- S6 Lamps and tick boxes snapped off-centre to the letter grid (draw3.cpp:31-35). drawControl centres them (1283, 1293); testCentred 438-470 fails. Fix: keep centring, drop the snap.

3. MINOR
- Spec line 10 says 1.5X pitch 28, gap 4; code is 29, gap 6. Correct the spec.
- draw3.cpp:20 cap = fontH-2 gives 11 at 1.5X (real 10): band label 6 px above, 8 below. Use font cap.
- Five new colour roles: palette exceeds 16 (comment 355, testPalettes 110-112); the menu labels' groove (PopupMenuGui.h:871-875) must change too, and their spare pixel goes to the right gap, not the right rule.
- Centred-label code (PopupMenuGui.h 776-879) assumes a kCtlH slot; band needs a height parameter.
- Spec line 55 lists SYNC TO TEMPO as to-do; it exists (commit 96c51de).

4. Round 2
- Bands off the 19 px grid: resolved as a formula, not yet in rowY/onRow.
- Rows in two places: not resolved (build work).
- Tab order: not resolved.
- Hidden mode focus: not resolved.
- No 1.5X band: resolved (18 px).
