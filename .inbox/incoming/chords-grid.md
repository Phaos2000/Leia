# chords-grid: done, commit 3498baf

Status: DONE. One local commit on development/v0.2-chord-pipeline (not pushed):
3498baf "Chords app: one layout grid, centred text".
Build with /W4 /WX, all test suites, test_chords_gui, the app self-test and the palette check pass.

## What changed
- One declared grid in D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h: margin 8, gap 4,
  control height 15, row pitch 19, 12 px before a label, 6 px from a label to its box. layout() builds
  all 7 control rows, each justified edge to edge; controls() takes every box from it.
- One width per kind: buttons 71, check-box toggles 91, OFF/SMART/FREE 45 (all odd, so text centres exactly).
  Radio lamps and toggle boxes are centred together with their label.
- Canvas 720 x 542 -> 720 x 536; bottom margin now equals the side margins (8).
- Before: rows on uneven y values, mixed button widths, edges that missed each other by 1-2 px.
  After: every row ends on both margins, neighbouring rows' edges line up or are at least 4 px apart.
- Tests: checkGrid at 1x and 2x, and testCentred (pixel check that text and marks are centred inside
  every enabled button). Mockups in D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups
  and D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md updated.

## Documented exceptions (marked "Exception:" in the code)
- Title-bar buttons: 15 px in the 24 px bar, 4 px above and 5 below.
- Check mark in the 9 x 9 box: 1 px above, 2 below.
- 9-letter tile names squeezed to fit 55 px.
- 1.5x zoom: nearest-neighbour rounding moves odd edges by up to 1 px.

## Question for the user (decided for now, can be overruled)
- PAD CONTROLS moved from the knob row to the end of the tools row (after LEAD TO), because with one
  toggle width the knob box had no room for "K5: turn it once to learn". Tab order and behaviour are
  unchanged. Keep it there, or put it back and shorten the knob text instead?
- To keep arrow keys sensible after that move, arrows now prefer a control level with the current one,
  then the closer centre (Right from LEAD TO -> PAD CONTROLS, Down from PAD CONTROLS -> STRUM).
