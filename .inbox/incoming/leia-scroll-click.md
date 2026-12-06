## [TRY] Every scroll bar takes the mouse: drag the thumb, click the track (commits c6ed265 and 34034a5; Q190, M90)

Start D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe (34034a5, SHA256 416BFACFD1D70A8D2D8F09E44F05FC08431B9649021D6A282378FC0829C9196B). The c6ed265 build is kept as Leia.previous.exe (SHA256 DBF2DA9AE432F778302FD1212A6A43B8C6B589BE9154DF93D82628356141F09F); the 59eb3f3 build was renamed to Leia.previous-59eb3f3.exe; nothing deleted.

M90 ("did you fix the other scroll bars too?"): yes. Leia has only two kinds of scroll bar, CHORDS FOR's own and the pop-up window's, and c6ed265 gave both the mouse, so every bar already had it. 34034a5 adds no new behaviour; it makes the self-test also drag and page MENU's lists and confirm the pop-ups below have no bar.

Every scroll bar, by window, to check:
1. CHORDS FOR - the chord list in the main window.
2. PRESET - the preset list.
3. PRESET's SAVE list.
4. HELP - the text on the right.
5. The drop-down lists in the main window: KEY, SCALE, VOICE, KEYS, COLOUR, RANGE, LEAD TO, FAMILY, KEYBOARD IN, SEND TO. Most are short enough to show whole; a bar appears only when a list is longer than the room under (or above) its box.
6. MENU's lists: ANYWHERE KEY, CONTROL (LEARN), KEYBOARD CHANNEL, SEND CHANNEL. These show whole on a normal screen; they get a bar only when the screen is short (e.g. Leia near the bottom of the screen, or at 1.5X).

No bar, because they never scroll: MENU itself, the tray menu, a sketch cell's menu, EXPORT.

On each bar, at 1X, 1.2X and 1.5X, light and dark:
- Press on the thumb and drag: the list follows the pointer from the spot you grabbed (the thumb does not jump), stops at the top and bottom, and keeps following if the pointer leaves the bar or the window while the button is down.
- Click the track above or below the thumb: one page (the rows shown, less one) that way. Hold the button: after a short pause it keeps paging until the thumb reaches the pointer.
- The chosen row, the lit preset, HELP's part and the keyboard cursor stay as they were; a drop-down stays open; the wheel works as before; the thumb looks the same as in 59eb3f3 (all 129 self-test pictures are identical).

Timing: the pause before repeating is 200 ms, then a page every 50 ms. These are the figures Wine and ReactOS use for Windows' own scroll bars; Microsoft's own number is not published that I could confirm. Say if it feels too fast or slow.

A) Works
B) Something is wrong (say which window and what)
