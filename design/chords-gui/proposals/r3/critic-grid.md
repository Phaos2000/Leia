# Critic: grid, proportion, eurythmy (round 3)

**Verdict: No, not ready to build: 2 SERIOUS, 5 MINOR. Everything else on the grid passes.**

The drawer's y table matches the pixels at all three sizes. Every control row lands on the six cells (1X 8/126/244 | 362/480/598, right edge 711; 1.2X right edge 833; 1.5X right edge 1074). No control crosses the centre gap except the STRUM tick box (see MINOR 1). All five bands are equal (16 / 18 / 24). Band labels have equal gaps left and right (6 / 7 / 9) and sit on the split within 0.5 px. Light geometry is identical to dark.

## SERIOUS
1. **The band line and label sit at different heights at each size.** At 1X, in the PLAY band y177-192, the groove is y184-185 (7 px above, 7 below) and the text is y181-187 (4 / 5). At 1.2X (r3-smart-1.2x-dark, PLAY band y205-222), the groove is y214-215 (9 / 7): 1 px low in every band. At 1.5X (r3-smart-1.5x-dark, PLAY band y269-292), the text is y275-284 (6 / 8): 1 px high. The STRUM tick box there, y321-332, is 5 / 7. Fix: one rule at every size. Groove top = band top + (bandH - 2) / 2. Text top = band top + (bandH - capital height) / 2, with any spare pixel below. That gives a 1.2X groove at 213-214, and at 1.5X text at 276-285 and the tick box at 322-333.
2. **Lamp and tick buttons are pushed off centre by snapping to the letter grid.** In r3-smart-1x-dark, the row a and STRUM row text starts at OFF 60, SMART 172, FREE 290, LATCH 290, SYNC 266 and BASS 644. Distances from true centre are -0.5, -0.5, -3.5, -2.5, -2.5 and -5.5 px. At 1.5X they grow to -8.5 (BASS) and -6.5 (FREE). Each cell's letter grid is out of step with the next cell's ((cell + 4) mod 6 = 0, 4, 2), so the grid cannot be seen across cells, but uneven centring can. Plain buttons are centred. Today's code centres these too (ChordsGui.h:1282-1293). Fix: centre exactly and exempt centred labels from the letter grid, as band labels already are. If the grid must win, round to the nearest step (BASS 650, FREE 296).

## MINOR
1. STRUM tick box (1X x339-347, y211-219) is 3 px below the PLAY row against the 4 px control gap. A 2 px focus ring would leave 1 px. Focus is not drawn. It is the one control that is off the cells and crosses the centre gap: declare it as an exception in SECTIONS-SPEC-r3.md.
2. Two read-out strips line up two ways. In FREE the text starts at the left (1X x366). In OFF it is centred (x171-547, centre 359). Pick one.
3. Column 1 mixes two text colours. LAST PLAYED: and FITS NEXT: are caption A8ACB0, but the sketch header between them is quiet 8A8E94.
4. The drawer's report says FITS NEXT has "six empty cells". Five are drawn (x126-711), which matches kFitCells = 5 (ChordsGui.h:686). Only the report is wrong.
5. The STRUM band text starts at x351. The other band labels start at x mod 6 = 0 (348, 306, 324, 342). The spec allows this, but it is the only one out of step.

## Round 2, my lens
- Resolved: ragged right edge (LEAD TO is 3 cells; strips at 362-711 and 8-711).
- Resolved: block bottom edge (bands now mark it).
- Resolved: band declared as 4+12 / 4+14 / 6+18.
- Resolved: free text starts at x8 (LAST PLAYED:, FITS NEXT:, sketch header).
- Not resolved: 1.2X band line 1 px low (round-2 MINOR "draw at 169-170"). It is still low, now in every band (SERIOUS 1).
- Noted: the 1.5X row pitch is 29 because the gap is the code's 6, not 4. This is consistent with kGap, so it is accepted.
