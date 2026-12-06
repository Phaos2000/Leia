## [TRY] Lists you pick from look like CHORDS FOR; buttons stay buttons (commit 86589ae; Q175)

Start D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe (SHA256 DB7A075099D0457871C6EBF0C19D64DD982D5951D3F4A2253CAFBCCA525E9B12; the build before it, fd7cb35, is kept as Leia.previous.exe, SHA256 3633454A5FFF0F0B58E525E79A25B297B44CD2B2CB5411274FD4C39DE2638EFB). Open PRESET, any drop-down (KEY, SCALE, VOICE ...) and MENU > HELP. Try at 1X, 1.2X and 1.5X, dark and light.

The rule you chose (Q175 A): anything you pick from a list (PRESET, every drop-down, HELP's part list) now has the CHORDS FOR list's look: plain rows on the green screen. Anything you press (MENU, the tray menu, the sketch and saved-cell menus) keeps its framed buttons. What changed (the ten agreed fixes):
- Headings in PRESET (MAJOR, DORIAN ...) are the same bands as in CHORDS FOR. The chosen group on the left is a tab in the screen's colour that opens into the screen; it is not a band.
- The cursor moved by the keys is the usual focus ring. The mouse's cursor is a thin outline, so hovering looks different. Moving the mouse switches to the outline; pressing a key switches back.
- Every preset row and heading starts at one left edge (no indent under a heading).
- The extra edge line down the presets is gone; the screen's frame is the edge.
- One scroll bar everywhere (CHORDS FOR, PRESET, drop-downs, HELP): the same width at each size, inside the screen's right edge, a raised grey thumb with a grip line (no longer orange), at least two rows long.
- GROUPS and PRESETS IN are captions like MENU's, with a visible etched line after them. The same line now shows on MENU's labels too.
- The loaded preset and its group are marked with ">".
- Scrolled into a section, its heading stays in the top row, so you always see which section you are in. (Also fixed: moving up with the keys could hide the lit preset under that heading.)
- Drop-downs and HELP's part list are plain lists: the current choice has ">", the lit one is a bright band. HELP's text starts a little in from its edge, and its scroll bar is always there.
- The self-test now checks all of this at every size, and there are new pictures of a loaded preset and an open drop-down.

A) Works
B) Something is wrong (say what)
