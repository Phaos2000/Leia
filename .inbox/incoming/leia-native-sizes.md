# leia-native-sizes

[ASK later] Leia window sizes 1.2X and 1.5X are now drawn at their own size (not stretched): do they look right to you?
Options: A = keep as they are | B = something looks off (say what, and at which size)

What changed: MENU > ZOOM now lists 1X, 1.2X, 1.5X, 2X, 3X, 4X. 1.2X (844 x 676) and 1.5X (1088 x 889) are
redrawn on the same grid rules with their own fonts; 2X to 4X show each 1X pixel as a block. Nothing is smoothed.
On your 1024 x 768 screen 1X and 1.2X fit; a fresh start with no saved size opens at 1.2X (your saved size is kept).

To look:
- Test build (close your running Leia first, or it only brings that one to the front):
  D:\000 software projects\MPK225 OpenKlave\local-test\Leia-resize.exe
- 1.2X on your screen, as a picture:
  D:\000 software projects\MPK225 OpenKlave\local-testsnap\resize-preview\leia-on-your-screen-1024x768-at-1.2x.png
- Other screens (1366 x 768, 1080p, 1440p, 4K) and one diagram of all of them:
  D:\000 software projects\MPK225 OpenKlave\local-testsnap\resize-preview\
- Every picture of the two new sizes, dark and light, play pad included:
  D:\000 software projects\MPK225 OpenKlave\local-testsnap\native-sizes\

[ASK later] The grey of tiles outside the scale: should 1X (and 2X to 4X, which show the 1X drawing) get the same tidy checkerboard as 1.2X and 1.5X?
Options: A = leave 1X as it is (its pictures stay exactly as you approved them) | B = align it at 1X too (every tile gets the same pattern; the 1X pictures change by single grey pixels)

What changed (commit dd7f79e): the grey checkerboard was already drawn one pixel per square at every drawn size, never
a stretched copy; the ugliness you saw at 1.1X came from the old build stretching it, and that size no longer exists.
At 1.2X and 1.5X the checkerboard now starts from each tile's own corner, so every greyed tile and greyed control wears
the same pattern and a tile's left and right edges match. A new test checks at each drawn size that the grey changes
colour at every single pixel, across and down, on every out-of-scale tile in every screen state.
One limit: at 1.2X a tile's grey area is 58 pixels tall (an even number), so its top and bottom rows cannot both start
on the same colour; left and right always match.
- Three greyed and plain tiles at 1.2X, enlarged 4 times to show the pixels:
  D:\000 software projects\MPK225 OpenKlave\local-testsnap\native-sizes\zoomed-in-grey-tiles-1.2x.png
- The test build and the pictures listed above are refreshed with this change.
