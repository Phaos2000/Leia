## [TRY] Flat scroll thumb, grip centred (commit 59eb3f3; Q189 A, after M87)

Start D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe (SHA256 3B74A1E610DA29DBFCA65FE79C410E01F2D3A5482CF4909A67908213BFECAB1B). The 61aa48e build (M86) is kept as Leia.previous.exe (SHA256 C7204FFE2E315145B39273D2D697F55B324E347D06E73FF23E166E8F3034FB3E); the a0a2f49 build was renamed to Leia.previous-a0a2f49.exe; nothing deleted. Look at the scroll bar in CHORDS FOR, PRESET, a long drop-down and HELP at 1X, 1.2X and 1.5X, light theme first, then dark.

What changed: the thumb no longer has the inner light left edge and dark right edge that made one side look wider. It is now flat: the thin dark outline round one even face colour. The grip (a dark line over a light line) has exactly one face pixel left and right of it at every size: 3, 5 and 6 pixels wide at 1X, 1.2X and 1.5X. The two lines touch when the thumb's inside height is even and have one face row between them when it is odd, so there are always as many face rows above the grip as below. Checked from the pictures' pixels in every scrolling view, both themes, all three sizes.

A) Works
B) Something is wrong (say what)
