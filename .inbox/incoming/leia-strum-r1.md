# leia-strum-r1 (from leia-strum-r1, child of mpk225-main)

STRUM release 1 (D:\000 software projects\MPK225 OpenKlave\.goal\strum-plan.md sections 1.1-1.12, Q218 = A, Q221 = A) is built. Commit eab5e10 on development/v0.2-chord-pipeline, not pushed. Deployed to D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe; the build before it is D:\000 software projects\MPK225 OpenKlave\local-test\Leia.previous-dbbabd9.exe (also Leia.previous.exe).

## What changed
- New STRUM row under the FREE row, on the 6-cell grid: RATE (cells 1-2), DIRECTION (3-4), LENGTH (5), STRUM (6). Boxes show short forms ("LENGTH: STEP"), the lists show full words.
- RATE: VELOCITY (as before: hard hits 5 ms apart, soft 25 ms) or one of 20 fixed gaps from 2 to 2000 ms.
- DIRECTION: UP, DOWN or ALTERNATE. ALTERNATE flips on every new chord and goes back to UP after 500 ms with no chord key down, and on STRUM on, panic and preset load.
- LENGTH: RING (as before) or ONE STEP (each note stops when the next starts; a note another held key still uses keeps sounding).
- A new chord drops the old chord's notes that have not played yet; a released key's waiting notes never sound; a note shared with another held key gets exactly one note-off (this fixes the old hang).
- Notes are sent at their exact time by a timer per note, not by the window's clock.
- STRUM button, pad 7 and settings switch it the same way: off drops waiting notes, sounding notes ring until their keys go up.
- With STRUM on, ALL NOTES OFF (CC 123), ALL SOUND OFF (CC 120) on the chord channel, or a reset (0xFF) passed through from the input drops the waiting notes, and Leia sends no second note-off for them. With STRUM off Leia behaves exactly as before.
- DIRECTION and LENGTH are saved in presets; RATE is not (it stays as you set it). A preset without them plays UP, RING.
- HELP has a new part, "Strum".
- Every empty cell is declared in D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md (SMART row cell 6, FREE row cells 4-6).

## Tests
- Build clean (only the old C4459 and C4456 warnings), self-test passed. STRUM timing in the self-test: 18 notes, at most 1.17 ms late, 0.14 ms on average, 0 while drawing.
- 47 of 48 test programs pass (the two new STRUM tests build with no warnings); test_leia_midi_driver fails as it did before this change.
- STRUM off sends exactly what 579f7a0 sent: 660,000 random steps against a frozen copy of the 579f7a0 router (D:\000 software projects\MPK225 OpenKlave\tests\legacy\PcChordRouter_579f7a0.h), with the new STRUM settings set to other values.
- STRUM on: 10,000 random sequences (1,969,782 messages), sent both by the window's clock and by the new note sender. Never a second note-on, never a stray note-off; every sequence ends, before any panic, with nothing sounding and nothing left waiting.
- Pictures at 1X, 1.2X and 1.5X, dark and light, checked.

## TRY (by ear)
1. STRUM on, RATE: VELOCITY: chords sound as they did before.
2. RATE 500 ms, DIRECTION DOWN: hold a chord, and halfway through press a new one. The old chord's top notes never sound; the new chord starts from its top.
3. LENGTH ONE STEP, RATE 300 ms: one chord plays as a clean tune, one note at a time, no overlap.
4. RATE 2000 ms: start a strum and send ALL NOTES OFF from the synth or DAW while it plays. Nothing keeps sounding and no late notes arrive.

## Notes
- The clearing in the last change point happens only with STRUM on, so STRUM off stays byte for byte as before.
- With the new row, 1.2X with SKETCH open is 705 pixels tall and no longer fits a 1024 x 768 screen (728 usable); 1.2X with SKETCH shut (661) fits. ZOOM stays at 1X on such a screen.
- From STRUM, the Right arrow goes to the last chord tile (the 45-degree rule in Exception 13).

## [ASK] leia-strum-r1-1
A pin can hold 6 notes, but a strummed chord holds 5 (the sixth would write past the end). What should Leia do with a 6-note pin?
- A: play the lowest 5 notes (recommended)
- B: refuse 6-note pins when they are loaded
- C: leave it as it is
