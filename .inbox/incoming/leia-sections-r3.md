# leia-sections-r3 — done (pictures only, nothing committed)

11 pictures in D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\r3\ (r3-smart|free|off-grey at 1x-dark, 1x-light, 1.2x-dark; r3-smart-1.5x-dark; r3-free-snap-1x-dark). Drawing program (scratch): C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\b544e054-c8d9-4169-a94d-621ba4cbf8bd\scratchpad\proposals\draw3.cpp, built and run by b3.bat beside it.

## Canvas heights (same for every mode)
| Size | Canvas | With +39 frame | Today |
|---|---|---|---|
| 1X | 612 | 651 (limit 728: fits) | 609 |
| 1.2X | 709 | 748 | 705 |
| 1.5X | 931 | 970 | 928 |
13 chord-list rows kept (the list slab is today's, unchanged).

## Band and row tops (band = the y where the band starts, i.e. the row bottom above it)
| | 1X | 1.2X | 1.5X |
|---|---|---|---|
| Row a (OFF SMART FREE, KEY, SCALE) | 143 | 165 | 217 |
| Row b (mode row) | 162 | 187 | 246 |
| Band PLAY | 177 | 205 | 269 |
| PLAY row | 193 | 223 | 293 |
| Band [x] STRUM | 208 | 241 | 316 |
| STRUM row | 224 | 259 | 340 |
| Band CHORD ON EACH NOTE | 239 | 277 | 363 |
| Tiles | 255 | 295 | 387 |
| Band CHORDS FOR A | 308 | 357 | 468 |
| List | 324 | 375 | 492 |
| Note-and-pin row | 476 | 551 | 724 |
| LAST PLAYED | 495 | 573 | 753 |
| Band SKETCH | 510 | 591 | 776 |
| Sketch header | 526 | 609 | 800 |
| Sketch cells | 545 | 631 | 829 |
| FITS NEXT | 564 | 653 | 858 |
| Footer (LATEST) | 583 | 675 | 887 |
Band height (gap + band): 1X 4+12, 1.2X 4+14, 1.5X 6+18 (1.5X's gap is the code's kGap, 6).

## Values that do not fit
None. Every picker value, strip text, tick-box label and the sketch header were measured at all three sizes; all fit (incl. LEAD TO: VII° (BDIM), RANGE: IN KEY+, DIRECTION: HIGH TO LOW, LENGTH: RING OUT).

## Rules not met, or read my own way
- 1.5X pitch is 29 px, not 28 (the code's kCtlH + kGap at 1.5X); I kept the code's value.
- Letter grid: I snapped each tick box and lamp so its text starts on the 6 px grid counted from the box's own text column (box left + boxTextDx, where picker names start). The STRUM band label is centred exactly on x359/x421 instead (centring wins there, it can be off the grid by up to 5 px).
- FREE with SNAP off: the spec only gives the ON text, so the strip reads "OFF: CHORDS CAN LEAVE THE KEY".
- Note-and-pin row: RESET NOTE | RESET ALL | PIN LAST || UNDO PIN | UNPIN ALL | ALL NOTES OFF.
- FITS NEXT: the six empty cells are drawn as greyed boxes; the old one-line message is gone.
- The real window's two thin rules (above the sketch header and above FITS NEXT) are dropped: the SKETCH band replaces the first, and the second would be a second kind of mark.
- Quiet colour (8A8E94 / 55524A) used for the strip texts and the sketch header; LAST PLAYED: and FITS NEXT: keep the caption colour as labels.
- Light lit lamp D85A1C on the mode lamps only; tile corner marks and held-note lamps still use the theme's accent.
- HINT is empty in every picture (no control has focus), so the tile legend and "CLICK ONE..." do not show. In OFF the LATEST line still says "OFF: EVERYTHING PASSES THROUGH UNCHANGED" (the app's own message), close to the strip's sentence; HINT does not repeat it.
- STRUM unticked (greyed row) is not drawn: no picture asked for it.

No asks for the user.
