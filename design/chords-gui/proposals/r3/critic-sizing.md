# Round 3 critic: sizing

## 1. Verdict
No. Heights are right and nothing is cut, but four text and size points need fixing first.

## 2. SERIOUS
1. **LEAD TO uses 3 cells; its longest value needs 2** (r3-smart-1x-dark x362-711, y162-176). Worst value "bVII (Bbquartal)" is 95 px; 2 cells give 157. As drawn, about 215 px of empty box sits between text end (x483) and arrow (x699). Breaks DESIGN.md:208 ("only three-cell picker"). Fix: 2 cells, cell 6 empty as in exception 21, or a numbered exception "3 cells only to close the row".
2. **FREE strip starts "OFF:"** (r3-free-1x-dark x366-537, y168), the name of the mode button 19 px above and the display's OFF prefix (ChordsGui.h:1545); it reads as "mode OFF" and repeats the tick. Fix: "CHORDS CAN LEAVE THE KEY" / "CHORDS STAY IN THE KEY".
3. **OFF says "pass through" four times, three wordings** (r3-off-grey-1x-dark): display y128 (ChordsGui.h:1545), strip y168, LATEST y586 "EVERYTHING PASSES THROUGH", and OFF's HINT (ChordsGui.h:1183), against SECTIONS-SPEC-r3.md:20. Fix: strip "PICK SMART OR FREE TO MAKE CHORDS." only; LATEST and HINT use the display's words or say something new.
4. **Tile legend does not fit HINT.** HINT holds 107 letters (ChordsGui.h:1150); tile help 68 (1153) + legend 57 (1636) = 127. Fix, 97 letters: "Note tile: click or Enter lists its chords. ▲ HOME NOTE, * YOUR CHOICE, DOTTED: OUTSIDE THE SCALE".

## 3. MINOR
1. "RING OUT" is drawn; list (ChordsGui.h:1776), help (1211) and DESIGN.md:193 say "RING". Rename together.
2. DESIGN.md out of date: 18-20 and 218-222 (heights; 1.2X is now 20 px too tall, not 16), 170 (exception 11), 187-193 ("Spice"; code says "Chromatic", ChordsGui.h:1230; r3 says "IN KEY+").
3. SECTIONS-SPEC-r3.md:10 gives 1.5X pitch 28, gap 4; code and pictures use 29 and 6. Drawer is right; fix the spec.
4. Non-empty sketch header form ("3/11: Am7, PAGE 1/2", DESIGN.md:201) not specified; it fits 2 cells.
5. 1.5X STRUM tick box y321-332 in gap y316-339: 5 px above, 7 below, 1 px off centre.

## 4. Round-2 findings
- Resolved: RANGE no longer cut; "ANYTHING" 47/51 px at 1X, 55/61 at 1.2X, 70/78 at 1.5X.
- Resolved: LEAD TO shows the full value. Not resolved: 3 cells, which round 2 rejected (SERIOUS 1).
- Resolved: RATE fits 1 cell after SYNC: "VELOCITY" 47/57, 54/68, 70/87; note values max "1/256T" 35 px.
- Resolved: LENGTH correctly 2 cells ("ONE STEP" 47 px vs 45 for 1 cell at 1X).
- Resolved: DIRECTION, KEYS (167/175), SYNC TO TEMPO (77/98) and both strips fit at all three sizes.
- Resolved: heights match the pictures: canvas 612/709/931, with 39 px frame 651 (fits 728)/748/970.
- Not resolved: FREE strip and OFF wording (SERIOUS 2, 3).
