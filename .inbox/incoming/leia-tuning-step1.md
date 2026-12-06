# leia-tuning-step1 (done under [WORK:leia-queue-2]), 2026-11-29

Commit 4c11787 on development/v0.2-chord-pipeline (not pushed).
Build to try: D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-4c11787.exe (SHA-256 695DF789D339BA1F47D6D6A05CDBC87DE602A589D96A0A4DA903B3EBC230E050)

## What changed
- MENU > MIDI: TUNING: OFF | SYNTH (full width, drop-down), then LOAD .SCL... | SAVE .SCL (greyed while OFF).
- New D:\000 software projects\MPK225 OpenKlave\include\Tuning.h: twelve offsets in cents per scale key; reads and writes Scala .scl and .kbm; a file that does not read changes nothing and the status line says why.
- SAVE .SCL writes a .scl and a .kbm with the first note on KEY, for the synth. Leia still sends ordinary notes: no MPE, no MTS, nothing sent to any device.
- Presets store tuningname= and tuningkeys= (not the OFF/SYNTH mode). New built-ins Rast, Bayati, Saba (quarter-tone tables); the six thaats carry just-intonation tables. 129 built-ins.
- While TUNING is SYNTH with a table, the PRESET picker drops "(approx.)" from the name.
- Docs: PC_CHORDS_GUIDE.md, PRESET_LIBRARY.md, design\chords-gui\DESIGN.md; 18 pictures regenerated.

Tests: new test_tuning; 48 test programs pass, test_leia_midi_driver fails as before (needs the real driver). --selftest passes on the scratch build.

Note: earlier selftest runs left a stray file D:\selftest-load.scl (a tiny test scale). I did not delete it; the user may delete it. The selftest now uses a temporary folder and cleans up.

No ask.
