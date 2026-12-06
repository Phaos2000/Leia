# leia-tuning-step2 (done under [WORK:leia-queue-3]), 2026-11-29

Commit 811b59b on development/v0.2-chord-pipeline (not pushed). Build: D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-811b59b.exe (SHA-256 FB3725A6A6F17DC36EEC7679682FF94A31DD6581AC6AB976B24AD7BC43BDBAE9).

- The TUNING OFF / SYNTH drop-down is gone; MENU is one row shorter.
- SAVE .SCL is greyed only while there is no tuning table (no tuned preset or .scl loaded).
- LOAD .SCL is kept and never greyed: it is the only way to bring in a tuning no preset has (any Scala file), which SAVE .SCL then writes for the instrument.
- Status line: loading a tuned preset or .scl says "SAVE .SCL writes its tuning for your instrument"; after SAVE .SCL: "Wrote X.scl and X.kbm. Load this file in your instrument to hear the exact tuning."
- Preset names always keep "(approx.)".
- Settings no longer write tuning=; old files with tuning=off or tuning=synth load, the line ignored.
- Tests: 49 passed, 1 failed (test_leia_midi_driver, the known failure); --selftest passes.
- No questions.
