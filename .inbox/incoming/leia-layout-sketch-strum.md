# leia-layout-sketch-strum (done under [WORK:leia-queue-2]), 2026-11-29

Commit 957a982 on development/v0.2-chord-pipeline (not pushed).
Build to try: D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-957a982.exe

## What changed
- Q230 A: SKETCH is always shown. No show/hide button, key, menu item or setting. The header is dim text
  ("SKETCH 3/11: Em7, PAGE 1/2"), not a button. An old `drawer=closed` line loads with the sketch shown.
- One window height per size: 609 px at 1X, 705 at 1.2X, 928 at 1.5X.
- M109: the STRUM row is now LENGTH, DIRECTION, RATE, STRUM (switch last, beside RATE), with Tab in the
  same order. Why: BASS and LATCH end the play row the same way (settings first, switch on the right), and
  STRUM stays in cell 5 under LATCH and MENU.
- Tests: 47 pass, 1 fails (test_leia_midi_driver, the same known failure as before). Selftest passes.

## For the user to know
- 1.2X no longer fits a 1024 x 768 screen. Measured with Windows' own frame calculation: the window is 744
  px tall with its frame; 728 px are usable above a 40 px taskbar, so it is 16 px too tall. 1X (648 px)
  fits. On such a screen the app opens at 1X and MENU greys 1.2X.

## Left as they are (not deleted)
Old committed pictures that the tests no longer make (still in
D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups):
- the sketch-shut ones: chords-memory-closed-dark/-light, chords-memory-1.2x-closed-dark/-light,
  chords-memory-1.5x-closed-dark/-light, chords-smart-list-closed-dark/-light,
  chords-smart-list-1.2x-closed-dark/-light, chords-smart-list-1.5x-closed-dark/-light (12 files)
- older, not from this change: pad-off-dark/-light, pad-off-1.2x-dark/-light, pad-off-1.5x-dark/-light (6 files)
- The 12 untracked chords-dropdown-* and pad-allwindows-* pictures stay uncommitted.

ASK (optional): delete the 18 old pictures above in a later commit? A = yes, B = keep them.
