# leia-stage0-memory-gui: asks

Built: Phase A (cd5206e, Leia port stage 0) and Phase B (e6d64a0, the saved list in the Leia window).
Test build: D:\000 software projects\MPK225 OpenKlave\local-test\Leia-memory.exe (Leia.exe untouched).
Each ask: A is what was built (the plainest choice that keeps the grid), B is the alternative.

1. [layout] The window grew by three rows (640 px at 1X), so 1.2X no longer fits a 1024 x 768 screen.
   A: keep as built.  B: a VIEW > MEMORY toggle that hides the three rows (and gives 1.2X back).
2. [clear] WRAP AT THE ENDS and CLEAR LIST live in MENU > MEMORY; CLEAR LIST has no CONFIRM because UNDO restores it.
   A: keep as built.  B: put them on the window as buttons, CLEAR LIST with CONFIRM.
3. [export] EXPORT .MID / EXPORT SHEET use fixed choices (one 4/4 bar per item, 120 BPM, channel 1) and write
   timestamped files into an exports folder next to leia.ini.
   A: keep as built.  B: a save dialog plus choices for step length, tempo, gate and channel.
4. [store] STORE adds the chord at the end of the list.
   A: at the end.  B: right after the current item.
5. [sound] Items, fit cells, NEXT and PREVIOUS sound only while held.
   A: while held.  B: latch: the chord keeps sounding until the next item is played.
6. [learn] No MIDI learn for STORE, NEXT, PREVIOUS, page < and >.
   A: leave for later.  B: add them as learn targets now (pedal or pad for NEXT).
7. [edit] Editing is Delete and Ctrl+Left/Right on a focused cell; drag to move, right-click menu and RENAME are not built.
   A: keep keys only.  B: add drag to move and a right-click menu (insert here, replace with last, rename, delete).
8. [undo keys] Ctrl+Z / Ctrl+Y undo and redo the saved list (not UNDO PIN).
   A: the saved list.  B: Ctrl+Z goes to UNDO PIN, the list keeps its UNDO / REDO buttons only.
9. [fit labels] WHAT FITS NEXT cells show numeral + name cut to fit (for example "VII quartal Bquart").
   A: keep.  B: the chord name only, numeral on the FOCUS line.
10. [play pad keys] Keys 1-8 work in the main window only; numpad 1-8 in the play pad are not built.
    A: leave for later.  B: add numpad 1-8 in both windows now.
