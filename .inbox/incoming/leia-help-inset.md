## [TRY] Scroll grip centred on the thumb's light area (commit 61aa48e; M86)

Not yet in place: Leia was open, so the new build was not swapped in. It is waiting as D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-61aa48e.exe (SHA256 C7204FFE2E315145B39273D2D697F55B324E347D06E73FF23E166E8F3034FB3E). Once Leia is closed it goes in as Leia.exe: Leia.previous.exe (73ebfec) becomes Leia.previous-73ebfec.exe, Leia.exe (a0a2f49, the M85 build) becomes Leia.previous.exe; nothing deleted. Then look at the scroll bar in CHORDS FOR, PRESET, a long drop-down and HELP at 1X, 1.2X and 1.5X, dark and light.

What changed: the thumb's thin light left edge is nearly the colour of its face, so the eye sees the two as one light patch, and the grip was centred on the face only, which looked pushed right. The grip is now centred on that whole light patch: exactly one light pixel left and right of the dark line at every size, and as many light rows above the grip as below it. The grip is 2, 4 and 5 pixels wide at 1X, 1.2X and 1.5X (at 1X a short dash instead of a dot). One side effect: the light line under the dark one now touches the thumb's light left edge, so in the light theme it can look one pixel longer on the left.

A) Works
B) Something is wrong (say what)

## [TRY] HELP text has room after the part list (commit a0a2f49; M85)

Start D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe (SHA256 A2C9C71B4B591188010B62DACDA6FD9D4C32F21D75794D18A635CAD7D19BAEF8). The 73ebfec build is kept as Leia.previous.exe (SHA256 0425B133022733B8F7C29D479468FCFAF765E8596BECD3A8AE8C2A37CAAEE629); the cef384b build was renamed to Leia.previous-cef384b.exe, nothing deleted. Open HELP at 1X, 1.2X and 1.5X, dark and light.

What changed: the part's title (for example "Start here") and its text now start a clear space after the part list instead of right against its edge: the same space Leia leaves before a panel's labels (10, 12 and 15 pixels at 1X, 1.2X and 1.5X), on top of the usual gutter. The title and the text still share one left edge, and the text stops at least the same space before the scroll bar. Lines still wrap at no more than 75 letters, so at 1X a line holds a few letters fewer than before.

A) Works
B) Something is wrong (say what)
