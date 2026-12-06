# leia-resize-build

Result (font redraw, after the user saw that the 1.2X letters were too tall): the 1.2X and 1.5X letters now keep
the 1X shape. Capitals are 6 wide x 8 tall at 1.2X (were 5 x 9) and 7 wide x 10 tall at 1.5X (were 7 x 11);
1X capitals are 5 x 7. Commits ba64249 (fonts, sizes, tests) and 1562f9c (design notes) on
development/v0.2-chord-pipeline, not pushed. Rebuilt and checked from 1562f9c: all 7 tests, the self-test and
the colour check pass; the 21 pictures of the 1X size are identical, byte for byte, to before.
The pictures are one row shorter: 1.2X is 844 x 675, 1.5X is 1088 x 888.

The one question for the user is in the file below; ask it once, from there:
  D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-font-shapes.md

One thing to point out with it: at 1.2X the letters with a centre stroke (I, T, Y, 1, i, l) are drawn 5 wide
with an empty column on their right, so the gap after them is 2 pixels where other letters have 1.

Not tried by hand: dragging a window edge and the ZOOM menu in the real window (a second Leia cannot open while
the user's own Leia is running).

To look:
- Before and now, side by side:
  D:\000 software projects\MPK225 OpenKlave\local-testsnap\native-sizes\letter-shapes-before-and-now.png
- Test build (close the running Leia first): D:\000 software projects\MPK225 OpenKlave\local-test\Leia-resize.exe
