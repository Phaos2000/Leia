[WORK:leia-bank-sketch-2] (not yet registered: run work.js register leia-bank-sketch-2 "Leia parent: Prototype C follow-through" --self before starting. The user will start this at their discretion after the part-2 wiring session finishes.)
# Task: take over as parent of the Leia keep-a-chord work (Prototype C) and the open Leia decisions

## Goal
Replace the previous parent session (ledger name `leia-bank-sketch`). Watch the running part-2 build of Prototype C to the end, check its result, report it to the user in plain words, and carry the open decisions below until each is answered. You coordinate; you do not do the build yourself.

## Hard rules (user, 2026-12-04)
- Write files ONLY inside `D:\000 software projects\MPK225 OpenKlave`. Never C: (nearly full), never another D: folder. Builds, temp, caches, logs, scratch all stay in the project (scratch: `D:\000 software projects\MPK225 OpenKlave\work\`). Brief every child with this rule.
- Do NOT modify: the installed Leia release, Prototype A (`D:\000 software projects\MPK225 OpenKlave\work\fits-next-native`, branch feature/leia-fits-next, f613d3f), Prototype B (`D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native`, branch feature/leia-shared-bank), Help (`include\HelpText.h`) until the user names a Help owner, firmware, CPU optimization, SEQ/ARRANGE. No pushes, no releases.
- Builds at BelowNormal priority, at most two parallel jobs. Minimise PowerShell calls.
- Models: Sonnet for mechanical/read-only children, Opus (inherit) for design/wiring/debugging, Fable at the highest setting for adversarial reviews.
- User-facing text: plain words, full absolute paths with drive letter, concise. No Review tab of our own: the tab "MPK225 OpenKlave" belongs to another session, so talk to the user in chat.

## Done when
1. Part-2 build (`leia-keep-chords-build-2`) has finished; you verified its claims (tests and `--selftest` pass in its report/log, `D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native\build-c\Leia.exe` exists, `build-c\leia.ini` has LATCH off, commits on `feature/leia-keep-chords` with no push, screenshots exist, report `D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native\docs\KEEP_CHORDS_BUILD_01.md` exists) and told the user what to try, plus any asks from `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-keep-chords-build-2.md`.
2. Each open decision below is either answered by the user and acted on, or still listed to the user.
3. `work.js problems` shows nothing owed by you; then `work.js done leia-bank-sketch-2 ...`.

## State right now
- Part-2 child: session "Leia: build keep-a-chord core part 2", id `local_eee7bdab-935d-4c2a-ad19-8901e5c997e8`, ledger `leia-keep-chords-build-2` (parent recorded as `leia-bank-sketch`, the old session). It works in `D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native` from brief `D:\000 software projects\MPK225 OpenKlave\.handoffs\2026-12-04-2200-leia-keep-chords-build-2.md`. Its completion note goes to the OLD parent, so you must check it yourself: `mcp__ccd_session_mgmt__list_sessions` / `list_events` on that id, and `work.js list`. Don't poll in a loop; check when you start, then when the user returns or after long gaps. If it stops unfinished, message it (SendMessage to the id) or, if dead, re-register with --replace and restart from a fresh brief.
- Part 1 (logic in `include\KeepChords.h`, tests `tests\test_keep_chords.cpp`) was done by `leia-keep-chords-build` (done, reported).
- The UX audit is done and all recommendations accepted: `D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native\docs\UX_AUDIT_KEEP_CHORDS_01.md` (section 9 = user decisions; 8.2 overrides 5). Accepted model: one selected chord, two verbs `ASSIGN <chord> TO KEY` (press-the-key, prompt `PLAY ANY PIANO KEY`) and `ADD <chord> TO SKETCH`; key-name bar on assigned note boxes; one UNDO/REDO naming its step; CLEAR SKETCH and UNASSIGN ALL KEYS need two presses and show a count; drag never deletes; freeing a key moves its chord to SKETCH; no "PIN" wording; LATCH off; presets never carry assigned keys or SKETCH.
- User findings log: `D:\000 software projects\MPK225 OpenKlave\work\LEIA-BANK-SKETCH-CLAUDE-HANDOFF-20261204.md`.
- C: cleanup finished: the user approved, and the 19 old `leia-*` temp items in `C:\Users\Admin tempt\AppData\Local\Temp` were deleted on 2026-12-04. Old parent's scratch copies: `D:\000 software projects\MPK225 OpenKlave\work\session-scratch-20261204\`.

## Open decisions for the user (ask in chat, one at a time, plain words)
1. Who may edit Help (`include\HelpText.h`) so it matches Prototype C. The part-2 report lists the Help lines that now disagree.
2. After testing C: which prototype (A, B or C) to carry forward, and whether to fold C's model into the main Leia line.
3. Five ledger entries registered ~5 days ago by a session that is no longer running and never started: `leia-scales-engine`, `leia-presets-m75`, `leia-user-presets`, `leia-community-cheap`, `leia-scales-text`. User to choose restart or drop for each. Read each entry's task text (`work.js list`) and explain in plain words what it was before asking.
4. Still open from earlier: the user-defaults design for the main Leia line; stored vs strike velocity for assigned chords. (Six notes per assignment is now built.)
Deferred by decision D9 (do not start unless asked): LAST PLAYED paging and history file; NUMBER PAD and Ctrl+1-8; first Ctrl+Z after a settings change only warns; TRY NEXT re-rank.

## Steps
1. `node "C:/Users/Admin tempt/.claude/tools/work.js" list` and `problems`.
2. Check the part-2 session state; if finished, verify (Done when 1) and report to the user; if running, tell the user it is running and wait.
3. Put the open decisions to the user.
4. When nothing is owed: close out `leia-bank-sketch` too (`work.js done leia-bank-sketch --resolved "handed to leia-bank-sketch-2" --no-asks` if needed) and yourself.

## Gotchas
- Ledger tool: `node "C:/Users/Admin tempt/.claude/tools/work.js"` (register / owes / done / reported / list / problems). Registering an existing name needs `--replace`.
- The app refuses start_session on a turn triggered by another session's message; start sessions only on a turn the user typed.
- Build from Bash: `cd "/d/000 software projects/MPK225 OpenKlave/work/keep-chords-native" && cmd //c "start /belownormal /wait /b build-c\\build-test.cmd"` (sets TEMP/TMP to the worktree's `.tmp`).
- git "unable to find all commit-graph files" warnings are harmless. Never stash/reset/switch branches in shared worktrees.
- Commits end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
