[WORK:leia-keep-chords-build-4]
# Task: Finish the Leia keep-chords build (Prototype C): fix tests and self-test, screenshots, report, commit

phaos has approved finishing Prototype C (2026-12-05). This continues leia-keep-chords-build-3, which ran low on context. The full brief (hard rules, user decisions D1-D9, steps 4-10, report contents, gotchas) is in
`D:\000 software projects\MPK225 OpenKlave\.handoffs\done\2026-12-04-1520-leia-keep-chords-build-3.md`. Read it first and follow it, with the state below. The thread reports go to the Leia project thread via hearthbot post_message (if available); otherwise reply in chat.

## State on 2026-12-05 10:50
- Worktree `D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native`, branch `feature/leia-keep-chords`, nothing committed yet.
- Two compile errors fixed (forward declarations of assignKey/cancelAssign before assignCapture in `tools\leia_app_win.cpp`; shadowed loop variables renamed tk/tc in `include\ChordsGui.h` ~2441). **`build-c\Leia.exe` now compiles** (10:38). It is the new code but its self-test fails.
- Tests:
  - PASS test_pc_chord_router, test_chord_memory, test_qwerty_keys.
  - FAIL test_chords_gui: 382 failures, all old-layout assertions (lines ~249, 277, 290, 306-308, 403, 2273-2340, 2738). Update them to the new layout and keyboard order (CLEAR_PINS label is now "UNASSIGN ALL" / "CONFIRM: N KEYS"; UNDO label is "UNDO: <step name>" or "UNDO").
  - FAIL test_keep_chords: only testNoPinWords, on self-test strings in `tools\leia_app_win.cpp` at ~8874, 8879, 8999, 9002 (words UNDO PIN, CLEAR PINS, PIN LAST). Reword those strings.
  - Self-test: first failure is `FAIL 22: after a preset load UNDO PRESET LOAD should be ready and UNDO ASSIGN keep its name` (~6206). Then expect the items in step 4 of the old brief (CONFIRM CLEAR -> TwoPressConfirm with `g.clearKeys.at -= 1000` before the second press, C_MEM_UNDO focus, drag lift centred, tile/list clicks no longer pin/apply).
- Running things: build-test.cmd's `start "" /wait` self-test step hung when launched from a nested cmd; run the self-test with PowerShell instead:
  `$d='...\build-c'; $p=Start-Process "$d\Leia.exe" --selftest -WorkingDirectory $d -PassThru -RedirectStandardOutput "$d\selftest.log" -RedirectStandardError "$d\selftest.err"; if(-not $p.WaitForExit(120000)){$p.Kill()}`
  `.tmp\rest.cmd` compiles and runs the three small tests. The app compile takes ~10 minutes: batch many self-test fixes per compile (read ahead through the self-test, fix every stale expectation you can see, not one at a time).
- A Koblo Studio9000 cl.exe may be running; it is not ours, leave it.

## Done outside the worktree (keep)
- `D:\000 software projects\MPK225 OpenKlave\Leia prototypes\` holds three shortcuts (A, B, C) to each Leia.exe, working folder = the exe's folder. phaos asked for shortcuts, not copies.

## Still to do besides the brief
- Update `D:\000 software projects\MPK225 OpenKlave\LEIA-PROTOTYPES-TEST.md`: point at the shortcuts folder, remove "C NOT READY", give C's test steps (keep A's LATCH-on note). phaos allowed C: writes, so also copy it to the desktop (`C:\Users\Admin tempt\Desktop`) and put a shortcut to the prototypes folder there.
- Ship with LATCH off (build-c\leia.ini already has latch=off).
- Commit locally, never push. Report the exe path and a short what-to-try list for C.
