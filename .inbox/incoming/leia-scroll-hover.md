## [TRY] Scroll grip centred (commit 73ebfec; M84)

Start D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe (SHA256 0425B133022733B8F7C29D479468FCFAF765E8596BECD3A8AE8C2A37CAAEE629). The cef384b build is kept as Leia.previous.exe (SHA256 E16F0C482377AAA753A61D961F3E30B31864E8DB2755509789962BA4055EE7C7); the 449f528 build was renamed to Leia.previous-449f528.exe, nothing deleted. Look at the scroll bar in CHORDS FOR, PRESET, a long drop-down and HELP at 1X, 1.2X and 1.5X, dark and light.

What changed: the two grip lines on the scroll thumb now cover exactly the same width and stop one pixel short of the thumb's light left edge and dark right edge, with the same gap on both sides. Before, the dark line ran into the right edge and the light line into the left edge, so the mark looked pushed right on top and left below. The grip is 1, 3 and 4 pixels wide at 1X, 1.2X and 1.5X; at 1X it is therefore a small dark dot above a light dot, because the thumb is too narrow for a wider mark with a gap on both sides.

A) Works
B) Something is wrong (say what)

## [TRY] HELP text one gutter after the part list (commit cef384b; Q182), with scroll bars and hover (commit 449f528; M78, M79)

Start D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe (SHA256 E16F0C482377AAA753A61D961F3E30B31864E8DB2755509789962BA4055EE7C7). The 449f528 build is kept as Leia.previous.exe (SHA256 79E7BA41D4FA2C7E1D21D8E2DA94D4339243B43419B352B165C95D323B4E7BF7); the older 0214003 build was renamed to Leia.previous-0214003.exe, nothing deleted. Try at 1X, 1.2X and 1.5X, dark and light.

What changed:
- HELP (Q182): the text starts one normal gutter after the part list, the same gap as between PRESET's groups and its presets. The part title (for example "Presets") and the body text start on the same left edge. The text column took the freed width, but lines still wrap at no more than 75 letters so they stay easy to read; at 1.2X and 1.5X a line may therefore end a little before the scroll bar.
- Scroll bars (M78, in 449f528): in CHORDS FOR, PRESET, every drop-down and HELP the track has the same gap of background on all four sides, the thumb sits centred in it, and the grip lines are in the middle of the thumb.
- Hover (M79, in 449f528): the mouse draws only a thin outline around a row, with no fill and no change of text colour. The bright band marks only the row the arrow keys are on or the one just clicked; ">" marks the current choice.

A) Works
B) Something is wrong (say what)
