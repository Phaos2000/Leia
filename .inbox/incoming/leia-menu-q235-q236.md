# leia-menu-q235-q236 (done under [WORK:leia-queue-2]), 2026-11-29

Commit 6e81536 on development/v0.2-chord-pipeline (not pushed).
Build to try: D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-6e81536.exe
(SHA-256 19B7BB17142157FC80CF8FAF30B376781441175723080B9DCF6F6279FF2A8DDC)

## What changed
- Q235: MENU > APP > START WITH WINDOWS is now OPEN LEIA ON STARTUP. Wording only; it works the same and
  is still off by default.
- Q236 A: MENU has no HELP group label. HELP and QUIT sit side by side on the last row, under OPEN LEIA ON
  STARTUP, like the tray menu's SHOW WINDOW | HELP | QUIT row. Both work as before.
- Six MENU pictures redrawn (design\chords-gui\mockups\chords-menu-*.png). DESIGN.md and the guide updated.
- Q240 is on hold as asked: the 18 old pictures are kept, nothing removed.
- Tests: 47 pass, 1 fails (test_leia_midi_driver, the same known failure). Selftest passes.

No ask.
