## [TRY] HELP in plain words, hover only lights, HELP opens at Start here (commit 0214003; Q176, M76)

Start D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe (SHA256 FBEA8B2EC73D78C9A0CAC13D3F7A2C0CC270234C4DA4DAAA46480C0FCAC09593). The build before it, 86589ae, is kept as Leia.previous.exe (SHA256 DB7A075099D0457871C6EBF0C19D64DD982D5951D3F4A2253CAFBCCA525E9B12); the older fd7cb35 build was renamed to Leia.previous-fd7cb35.exe, nothing deleted. Try at 1X, 1.2X and 1.5X, dark and light.

What changed:
- HELP's part list (Q176): plain rows with no boxes, in a narrower column sized to the longest part name, then one empty grid column before the text.
- Hover (M76): in PRESET, every drop-down, HELP's part list, MENU and the tray menu, the mouse only lights the row under it, and the light goes the moment the pointer leaves the row. Hovering never moves the keyboard ring or the focus. The choice changes only on a click or Enter. The ring shows only after you press an arrow key. To test: open a list, move the mouse over rows and off the list (the light should follow and then vanish), then press Down (the ring appears where the keys left it, not where the mouse was).
- MENU > HELP and the tray menu's HELP open at the first part, Start here. A click on the status line still opens the part that matters now.
- Every HELP part rewritten for someone new to Leia who knows little about MIDI: short sentences, steps in the order you do them, and every technical word explained where it first comes in (MIDI, port, octave, root, scale step, MIDI channel, middle C names, the tray, menu paths such as MENU > TOOLS > PLAY PAD). Nothing refers to a control before it is explained. The part "Connect to a music program" is now "Connect a music program". The written guide (D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md) says the same.

A) Works
B) Something is wrong (say what)

## [TRY] Scroll thumb centred, hover is an outline only (commit 449f528; M78, M79)

Start D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe (SHA256 79E7BA41D4FA2C7E1D21D8E2DA94D4339243B43419B352B165C95D323B4E7BF7). The 0214003 build is kept as Leia.previous.exe (SHA256 FBEA8B2EC73D78C9A0CAC13D3F7A2C0CC270234C4DA4DAAA46480C0FCAC09593); the older 86589ae build was renamed to Leia.previous-86589ae.exe, nothing deleted. Try at 1X, 1.2X and 1.5X, dark and light.

What changed:
- Scroll bars (M78) in CHORDS FOR, PRESET, every drop-down and HELP: the track has the same gap of background on its left, right, top and bottom (2 px at 1X, 3 px at 1.2X, 4 px at 1.5X), the thumb sits 1 px inside the track on both sides, and the grip lines sit in the middle of the thumb both ways. Look closely at any long list's scroll bar at each size.
- Hover (M79): moving the mouse over a row draws only a thin outline around it; the row is not filled and its text does not change colour. The bright band marks only the row the arrow keys are on, or the row you just clicked; ">" marks the current choice. Tests now check this at every size, and that the light is gone once the pointer leaves, including on the sketch cell menu.

A) Works
B) Something is wrong (say what)
