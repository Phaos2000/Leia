# leia-tempo-merge — done (commit 96c51de, not pushed)

What changed: WITHOUT CLOCK removed (its ms value is RATE's ms value). New SYNC switch picks RATE's unit (on: note values at the clock's tempo, else TEMPO; off: ms). TEMPO is always a BPM, 20..300 in steps of 5. MENU > MIDI is one row CLOCK IN (3 cells) | TEMPO (2) | TAP (1); while the clock runs TEMPO and TAP are greyed and TEMPO shows the clock's BPM; on stop or loss TEMPO keeps the last clock tempo. HELP, docs\PC_CHORDS_GUIDE.md and design\chords-gui\DESIGN.md updated. All unit tests pass (test_leia_midi_driver needs --dll arguments, not run), app --selftest passes on a scratch build, 67 mockups regenerated.

Choices I made (tell me if any should differ):
- The switch reads "SYNC", one cell, at cell 4 of the strum row (marked INTERIM PLACE in code and DESIGN.md). RATE shrank to one cell. "RATE: 1/128T" and "RATE: VELOCITY" fit at all sizes (tests check it).
- Picking CLOCK IN in MENU does not switch SYNC on by itself.
- Old settings file with clockin=<port> and tempo=off loads with SYNC on (the clock was in use); tempo=off without a port loads 120 BPM, SYNC off.
- The kept clock tempo is saved with the next settings save.
- Arrow keys: Down from TARGET reaches RATE or SYNC (geometry); Up from SYNC reaches TARGET.
- The random strum soak test now switches SYNC on and off and changes TEMPO instead of setting TEMPO to OFF.

No asks for the user.
