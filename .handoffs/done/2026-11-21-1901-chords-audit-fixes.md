[WORK:chords-audit-fixes]
# Task: MPK225 Chords app: fix audit items P1-P12, bugs first

## Goal
The user said "finish": do every proposed fix in `D:\000 software projects\MPK225 OpenKlave\docs\CHORDS_APP_CODE_AUDIT_2026-11-21.md` section "Proposed (not changed)", items P1-P12 (P13 is already done). Bugs first, in this order: P1, P3, P2, P8, P10, P11; then P12 (settings-file fuzz test), P7 (flaky speed check), P9, then performance P4, P5, P6. One local commit per item. Read the item text in the audit doc for the evidence and the suggested fix.

## Done when
- Each item fixed with a test or self-test check where it can be tested, one commit each; the audit doc moves each item to "Fixed" with the commit.
- Keep the "Checked, not a problem" invariants in that doc (note-off reference counts, latch, MIDI only on the UI thread).
- Do not undo the grid layout committed just before you (layout test must keep passing); P5/P6 must not change what is drawn.
- All four checks pass with /W4 /WX after every commit (build tests, test_chords_gui, app `--selftest`, `node tools/chords_gui/check_palette.js design/chords-gui/mockups`).
- If an item cannot be done safely, skip it and say why in the inbox note.
- Exe copied to `D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Chords.exe` only if `tasklist` shows MPK225-Chords.exe is not running.
- Inbox note `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\chords-audit-fixes.md`, `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-audit-fixes "<summary>"`, one-line message to the session that started you, final message 1-2 lines. If context runs low, hand the rest off with the handoff skill.

## Gotchas
Everything in `D:\000 software projects\MPK225 OpenKlave\.handoffs\done\2026-11-21-1834-chords-presets.md` "Gotchas" applies (build scripts `D:\000 software projects\MPK225 OpenKlave\.handoffs\chords-build-full.bat` and `chords-build-extra.bat`, commands, never run against real devices or open an MPK225 port, never flash, files never to commit, commit identity, no push, child rules). Read it. Device/unplug bugs (P1, P2, P10) must be tested with fakes in tests or self-test, never with the real keyboard.
