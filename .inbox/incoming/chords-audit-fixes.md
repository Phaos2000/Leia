# chords-audit-fixes: done (2026-11-21)

Branch development/v0.2-chord-pipeline, local commits only, not pushed.

Fixed, one commit each: P1 d9ca421, P3 a040138, P2 81a3eb0, P8 21bb1b1, P10 1666dd6, P11 7e0c334,
P12 08041e3, P7 3d282c1, P9 9abe289, P4 8771184, P5 b62d42e. Docs: 7fa3cf5 (audit file marks each fixed,
summary 20 fixed / 1 not changed).

Skipped: P6 (cache tiles and chord rows). Optional per the audit; saves ~70-130 us of ~600 us per refresh,
and every input that changes tiles or rows would need to bump a version counter; one missed bump shows a
stale list. Not worth the risk now.

Checks after every commit: build /W4 /WX, 12 unit tests, GUI test, app --selftest, palette check: all pass.
P5's new self-test (section 29) was confirmed to fail if the pixel alignment is removed.

Behaviour change to know about (P10): a pad note pressed while OFF is now released raw after OFF ends.

Exe copied (app was not running): D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Chords.exe
(sha256 starts bbad98da41057e75). Not tried against real devices.

Questions for the user: none.
