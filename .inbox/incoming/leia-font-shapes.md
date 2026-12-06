# leia-font-shapes

[ASK later] Leia 1.2X and 1.5X: the letters are redrawn to keep the 1X shape. Do they look right now?
Options: A = yes, keep | B = something still looks off (say which letters, and at which size)

What changed (commits ba64249 code, fonts and tests; 1562f9c design notes; not pushed):
- 1X capitals are 5 wide and 7 tall. The 1.2X capitals were 5 x 9 and the 1.5X capitals 7 x 11, so the text was
  taller than at 1X. They are now 6 x 8 at 1.2X and 7 x 10 at 1.5X: the same width to height as 1X to within 0.05.
  Lowercase letters keep the same share of a capital (5, 6 and 7 tall). Strokes stay 1 pixel. 1X is untouched
  (all 21 of its pictures are identical to before, byte for byte).
- The catch you were told about at 1.2X: a 6-wide letter has no middle column. I, T, Y, 1, i, l, m, w and the marks
  ! ' + | are drawn as the 5-wide 1X letter with one empty column to its right, so their stem is straight and the
  letter is symmetric. The two other ways were drawn and rejected: a stem one pixel off-centre under a full-width
  bar looks slanted, and a 2 pixel stem looks bold beside the 1 pixel strokes. Where such a letter ends a centred
  label (CHORD SELECT, KEEP LAST), its empty column is not counted, so the label still sits centred as at 1X.
- Text sits centred in every control by one rule at all three sizes (by its capitals; a spare pixel goes below).
  The rule is checked when the program is compiled.
- The letter box is one row shorter, so the pictures are one row shorter: 1.2X is now 844 x 675 (was 844 x 676),
  1.5X is 1088 x 888 (was 1088 x 889), the 1.5X play pad 548 x 360 (was 548 x 361). With the window frame:
  860 x 714 and 1104 x 927. The grid (columns, rows, gaps) did not move; only the footer line height follows the font.
- A test now checks, for every drawn size, the capital width to height, the lowercase height and the 1 pixel stroke.
- All 7 tests, the self-test and the colour check pass.

To look:
- Before and now, the same text at 1X, old 1.2X, new 1.2X, old 1.5X, new 1.5X, each at real size and enlarged 3 times:
  D:\000 software projects\MPK225 OpenKlave\local-testsnap\native-sizes\letter-shapes-before-and-now.png
- Test build (close your running Leia first, or it only brings that one to the front):
  D:\000 software projects\MPK225 OpenKlave\local-test\Leia-resize.exe
- 1.2X on your 1024 x 768 screen, as a picture:
  D:\000 software projects\MPK225 OpenKlave\local-testsnap\resize-preview\leia-on-your-screen-1024x768-at-1.2x.png
- Every picture of the two sizes, dark and light, play pad included (all refreshed):
  D:\000 software projects\MPK225 OpenKlave\local-testsnap\native-sizes
