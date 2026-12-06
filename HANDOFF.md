# HANDOFF: Leia / MPK225 OpenKlave (written 2026-12-06)

This file lets a new AI assistant, with no memory of earlier work, pick up this project safely. Read all of it before doing anything. Everything below was checked against the real state of the folder on 2026-12-06 (git, the handoff folders, the project threads), not from memory.

## 1. What this project is

- **Leia** is a Windows app (one `.exe`, "standalone") plus an experimental VST3/AU plugin version. It sits between a MIDI keyboard (the owner's Akai MPK225) and a music program. You press one key and Leia sends a whole chord.
  - SMART mode: every key plays a chord that fits a chosen key and scale. FREE mode: one chord shape on every key.
  - MIDI is the signal keyboards and music programs use to send notes. A "MIDI port" is a named channel programs connect to. Leia sends to a virtual port made by the free tool **loopMIDI** (a homemade Leia port was tried and abandoned: Windows reset it on restart).
- The folder is named "MPK225 OpenKlave" because it began as custom firmware (the keyboard's internal software) for the MPK225. **Firmware work is paused. Never flash anything to the keyboard.** The owner has no hardware recovery tools, so a bad flash could ruin it.
- GitHub repository: `https://github.com/Phaos2000/Leia` (public, **no pull requests**). The local git "remote" (the saved address for pushing) is `origin` = `https://github.com/Phaos2000/Leia.git`. On 2026-12-06, with the owner's yes, every local branch and four "snapshot" branches of uncommitted work were pushed there, so GitHub matches this PC (see section 5). Nothing was merged. Further pushes still need the owner's yes.

## 2. Goal and priorities right now

1. **Pick one of three test versions ("prototypes") of the "keep a chord" feature**: a way to save a chord you like and play it again from one key or from a list called SKETCH. The owner is to try A, B and C and choose. C is recommended.
2. Finish Prototype C's automated checks, screenshots and report, then commit it locally. **Paused by the owner on 2026-12-05. Needs the owner's go-ahead to resume.**
3. Then fold the chosen model into the main Leia line, and decide the other open questions in section 7.
4. Publishing (push, release) only when the owner explicitly says so.

## 3. The owner's rules (must follow)

- **Nothing is pushed, merged, published or released without the owner's typed "yes".** (The one-time push of 2026-12-06 was approved; that approval does not carry over.) Committing locally is fine when a task calls for it. "Merge" means combining one branch's work into another; ask first.
- **Git identity**: commits are by `Phaos <198654460+Phaos2000@users.noreply.github.com>`. This identity is **not** saved in git config on this PC; earlier sessions passed it per commit. Do the same and do not change git config:
  `git -c user.name="Phaos" -c user.email="198654460+Phaos2000@users.noreply.github.com" commit ...`
- **Privacy**: never put the owner's name, email or project details into requests to outside services. The noreply address above is the only email used in commits.
- **Where to write**: only inside `D:\000 software projects\MPK225 OpenKlave`. Drive C: is nearly full. Point TEMP/TMP and build folders into the project (for example `<worktree>\.tmp`, `<worktree>\build-c`). Scratch files go in `D:\000 software projects\MPK225 OpenKlave\work\`. The owner said on 2026-12-04 that writing to C: is OK, but the written rules and a safety check still block it, so treat C: as off limits unless the owner says so again in your session. Reading anywhere is fine.
- **Do not touch** (unless the owner says otherwise): the installed Leia release; Prototype A and B folders (section 5); `include\HelpText.h` (the in-app Help text) until the owner names who may edit Help; firmware; the CPU optimization work; the SEQ/ARRANGE sequencer work.
- **Another tool's unfinished work is in the main folder.** `D:\000 software projects\MPK225 OpenKlave` (branch `development/v0.2-chord-pipeline`) has about 40 changed files staged or unstaged, most likely from the OpenAI Codex app (December 1-4), plus a plugin build in `work\release-review-20261203-25`. Leave it all. Do not commit, stash, reset, or switch branches there. When you commit something of your own there, name the file explicitly (`git commit -- <file>`), so nothing else goes in.
- **The PC is limited**: Windows 10, two small screens (1024x768). Build at below-normal priority, at most two compile jobs at once. The main app compile takes about 10 minutes. Each PowerShell call opens a visible window, so batch commands and do not poll in loops. Close or hide any test windows you open.
- **Design rule ("eurythmy")**: every screen and document must read as one well-proportioned whole: every button and readout lines up on one grid, like things look alike, parts are grouped by what they do. This is a requirement, not polish. Background: `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`.
- **Wording**: plain words, standard music terms, no music-program brand names in the app. To the owner: concise, plain language, full paths with drive letter, explain technical terms.
- Reference library for music and MIDI research: `D:\000 software projects\TECH-WIKI` (start at `INDEX.md`).

## 4. Architecture and key files

All code is C++17, mostly header files ("header-only": the code lives in `.h` files included by the app and the tests).

| File | What it does |
|---|---|
| `tools\leia_app_win.cpp` | The Windows app: window, drawing, MIDI in/out, tray icon, and a built-in self-test (`Leia.exe --selftest`). About 9,000 lines. |
| `include\ChordsGui.h`, `include\ChordsGuiModel.h` | Screen layout and on-screen controls (drawn by Leia in its own pixel font, 720x583 canvas, sizes 1X/1.2X/1.5X/2X+). |
| `include\PcChordRouter.h` | Turns incoming keyboard notes into outgoing chords (the core "router"). |
| `include\SmartChordMap.h`, `ChordFamilies.h`, `SmartHarmony.h`, `ChordEngine.h`, `VoicingPlanner.h` | Which chord each key plays, and how its notes are spread. |
| `include\ChordMemory.h`, `ChordFit.h`, `MidiFileExport.h` | Saved chord list, "what fits next" suggestions, export to a `.mid` file. |
| `include\KeepChords.h` (only in Prototype C's folder) | Logic for assigning chords to keys and SKETCH. |
| `include\ChordPresets.h`, `BuiltinPresets.h` | Presets (saved settings), 16 groups. |
| `include\HelpText.h` | The in-app HELP text. Locked (see rules). |
| `tests\*.cpp` | One test program per area (66 files). |
| `plugin\` | VST3/AU plugin; see `plugin\README.md`, `plugin\DAW_MIDI_ROUTING.md`. |

Existing docs (read these instead of copies here):
- `README.md`: project overview and safety notice.
- `docs\PC_CHORDS_GUIDE.md`: user guide, including loopMIDI setup.
- `docs\PRESET_LIBRARY.md`, `docs\CHORD_MEMORY_STAGES_2_4.md`, `docs\QWERTY_MODE_DESIGN.md`, `docs\SMART_CHORDS_UX_DESIGN.md`, `docs\AUDIT_2026-11-28.md`.
- `D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native\docs\UX_AUDIT_KEEP_CHORDS_01.md`: the agreed design for keeping chords (section 9 = owner decisions; 8.2 overrides 5).
- `D:\000 software projects\MPK225 OpenKlave\work\LEIA-BANK-SKETCH-CLAUDE-HANDOFF-20261204.md`: the owner's findings while testing.
- `.goal\GOAL.md`: long history of decisions (question numbers like Q213 = an answered question).
- `LEIA-PROTOTYPES-TEST.md`: the owner's 5-minute test sheet for A, B and C.

## 5. State of every branch and work folder

"Branch" = a separate line of work in git. "Worktree" = an extra folder checked out on its own branch, so several branches can be open at once.

| Branch | Folder | State |
|---|---|---|
| `development/v0.2-chord-pipeline` (current) | `D:\000 software projects\MPK225 OpenKlave` | Main local line. Last code commit `b5913f4` (TEMPO/TAP greyed when CLOCK IN is a port); after it only the HANDOFF.md commits. Not merged into `main`. Pushed 2026-12-06. Has the other tool's uncommitted work (see rules). |
| `main` | (none) | The public GitHub front page: `0ff01fc` "Present Leia and public binary downloads" (README, license, screenshots, download notes), made by the owner on GitHub on 2026-12-02. It does not share history with the other branches (its own starting commit), so nothing can be merged into it without the owner deciding how. The old local `main` (`9c96329`, first commit) was moved to match GitHub on 2026-12-06; `9c96329` is still the start of every other branch. |
| `feature/leia-keep-chords` = **Prototype C** | `D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native` | Based on `f613d3f`. **All of C's work is uncommitted**: 13 changed files (+797/-331) plus new `include\KeepChords.h`, `tests\test_keep_chords.cpp`, `build-c\`, `sketch-previews\`, `.gitignore`. Built app: `build-c\Leia.exe` (2026-12-05 12:23), LATCH off in `build-c\leia.ini`. Paused. |
| `feature/leia-fits-next` = **Prototype A** | `D:\000 software projects\MPK225 OpenKlave\work\fits-next-native` | Commit `f613d3f`. App: `fits-evidence\assignment-a\Leia.exe` (LATCH starts on). Do not modify. |
| `feature/leia-shared-bank` = **Prototype B** | `D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native` | Commit `d2fb481`, 5 uncommitted files. App: `build-bank-desktop\Leia.exe`. One test crashed and was never rechecked. Do not modify. |
| `feature/leia-sequencer-v4` | `D:\000 software projects\MPK225 OpenKlave\work\sequencer-v4-native` | `d809f2a`, 263 uncommitted changes. Sequencer and CPU work, not ours. Do not touch. |
| `optimization/leia-profile-20261203` | `...\work\cpu-optimization-20261203\commit-checkpoint-20261203` | `d809f2a`. CPU work, not ours. Do not touch. |
| `chords-grid-rework`, `claude/chords-*` (5 branches) | some under `.claude\worktrees\` | Old, finished November work. Candidates for cleanup, only with the owner's yes. |

All 13 branches above are on GitHub as of 2026-12-06 (they hold only their committed work).

**Snapshot branches** (on GitHub, 2026-12-06). Uncommitted work cannot be pushed, so each worktree's uncommitted files were copied into a separate commit on a `snapshot/...` branch, on top of that worktree's last commit. The working folders and their staged files were not changed. They are copies for safekeeping, not finished work: do not merge them. To look at one: `git diff <its base> <snapshot branch>`.

| Snapshot branch | Copy of | Base |
|---|---|---|
| `snapshot/main-folder-uncommitted-20261206` | The other tool's uncommitted work in the main folder (about 40 tracked files) plus the untracked notes, designs, tests, `.goal`, `.handoffs`, `.inbox`, `Leia prototypes\`, `LEIA-PROTOTYPES-TEST.md`, `.github\workflows\leia-vst3.yml`. | `010b19b` on `development/v0.2-chord-pipeline` |
| `snapshot/prototype-c-uncommitted-20261206` | All of Prototype C's unfinished code (13 files plus `KeepChords.h`, `test_keep_chords.cpp`, `.gitignore`, `sketch-previews\`). | `f613d3f` (`feature/leia-keep-chords`) |
| `snapshot/prototype-b-uncommitted-20261206` | Prototype B's UX audit (`docs\UX_AUDIT_KEEP_CHORDS_01.md`, `docs\review-ux-01\`). | `d2fb481` (`feature/leia-shared-bank`) |
| `snapshot/sequencer-v4-uncommitted-20261206` | The sequencer branch's 30 changed tracked files. | `d809f2a` (`feature/leia-sequencer-v4`) |

**Left out of GitHub on purpose (only on this PC):** built programs and build folders (`build*\`, `*.exe`, `*.obj`); the scratch and test folders `work\` (apart from the four worktree snapshots above), `local-test\`, `tmp\` and `sequencer-evidence\`; Akai's downloaded firmware and manuals (`vendor-downloads\`: copyrighted, and the repository is public); this PC's registry and keyboard backups (`device-backup\`). This includes the owner's test findings file `D:\000 software projects\MPK225 OpenKlave\work\LEIA-BANK-SKETCH-CLAUDE-HANDOFF-20261204.md`. A snapshot goes out of date as soon as anyone edits its folder again. To refresh one, repeat the method (temporary git index, `git commit-tree`, `git update-ref`) and push only with the owner's yes.

Shortcuts to all three prototypes: `D:\000 software projects\MPK225 OpenKlave\Leia prototypes\`. The owner's everyday copy: `D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe` (desktop shortcut points to it).

**Pull requests**: none on `Phaos2000/Leia` (checked with `gh pr list --repo Phaos2000/Leia --state all`).

## 6. Done, half-done, blocked

**Done**: SMART/FREE chords, presets (16 groups), chord memory and export, play pad and "play anywhere", resizing, Leia-drawn menus, HELP window, strum with tempo and MIDI clock, tuning, the keep-chords design audit, Prototypes A and B built, C compiled.

**Half-done: Prototype C** (paused by the owner 2026-12-05 17:29 UTC). Remaining, from its last report:
1. `test_chords_gui` still checks the old button layout (about 382 failures, all old-layout expectations). Update them: the clear button is now "UNASSIGN ALL" / "CONFIRM: N KEYS"; undo reads "UNDO: <step name>" or "UNDO".
2. `test_keep_chords` fails only `testNoPinWords`: self-test strings in `tools\leia_app_win.cpp` (around lines 8874, 8879, 8999, 9002) still say UNDO PIN, CLEAR PINS, PIN LAST. Reword them. One fix was waiting for a rebuild.
3. The app self-test stops at check 22 (around line 6206, "after a preset load UNDO PRESET LOAD should be ready"). Further expected fixes: two-press confirm for clearing (`g.clearKeys.at -= 1000` before the second press), focus on undo, drag lift centred, clicks on tiles/list no longer assign.
4. Screenshots light and dark; report `work\keep-chords-native\docs\KEEP_CHORDS_BUILD_01.md`; local commit on `feature/leia-keep-chords` (no push).
Full brief: `.handoffs\parked\2026-12-05-1050-leia-keep-chords-build-4.md`, which points to `.handoffs\done\2026-12-04-1520-leia-keep-chords-build-3.md` (rules and owner decisions D1-D9).

**Blocked / waiting on the owner**:
- Prototype C finishing: waiting for "resume".
- "Continue Leia parent session" thread: the coordinator role for C; also paused. Its brief: `.handoffs\parked\2026-12-04-2330-leia-parent-continue.md`. It mentions a "part 2 wiring" build session (`local_eee7bdab-...`) that reports only to an old session that no longer runs; that work is the C state above, so nothing else is waiting on it.
- Main folder: frozen until the other tool's uncommitted work is committed by its owner (`.goal\GOAL.md` line 1).
- Five old tasks, queued about 2026-12-01 and never started, parked until A/B/C is chosen: `leia-scales-engine` (more scales), `leia-presets-m75` (new presets), `leia-user-presets` (user preset files), `leia-community-cheap` (sharing presets cheaply), `leia-scales-text` (scale label fixes). Spec: `.goal\m75\BUILD_SPEC.md`.

## 7. Open decisions for the owner

1. Who may edit Help (`include\HelpText.h`) so it matches the chosen prototype.
2. Which prototype, A, B or C, to carry forward (and whether to fold it into the main line).
3. Restart or drop each of the five old tasks above.
4. The "user defaults" design for the main line (what settings a new user starts with).
5. Velocity for assigned chords: play at the loudness saved with the chord ("stored"), or at how hard the key is hit ("strike")?

## 8. Next steps, in order

1. Check what changed since this handoff (section 9) and tell the owner before acting.
2. Ask the owner the decisions in section 7, starting with "have you tried A, B and C?" and "resume Prototype C?".
3. Only after "resume": finish C (section 6). Commands (Git Bash; the build script sets TEMP/TMP to `<worktree>\.tmp`):
   - Compile and run the small tests only:
     `cd "/d/000 software projects/MPK225 OpenKlave/work/keep-chords-native" && cmd //c "start /belownormal /wait /b build-c\\build-test.cmd tests"`
   - Full build (about 10 minutes) and tests:
     `cmd //c "start /belownormal /wait /b build-c\\build-test.cmd x"` (any argument skips the self-test, which hangs when started from a nested cmd).
   - Self-test from PowerShell:
     `$d='D:\000 software projects\MPK225 OpenKlave\work\keep-chords-native\build-c'; $p=Start-Process "$d\Leia.exe" --selftest -WorkingDirectory $d -PassThru -RedirectStandardOutput "$d\selftest.log" -RedirectStandardError "$d\selftest.err"; if(-not $p.WaitForExit(120000)){$p.Kill()}`
   - Fix many self-test expectations per compile, not one at a time.
   - Commit only in that worktree, with the identity in section 3.
4. Fix the test sheet `LEIA-PROTOTYPES-TEST.md`: its shortcuts-folder path lost its backslashes; it should read `D:\000 software projects\MPK225 OpenKlave\Leia prototypes`.
5. After the owner picks a prototype: plan folding it into `development/v0.2-chord-pipeline` (only after the other tool's work there is resolved), then the five old tasks as the owner decides.

## 9. How to check what changed after this handoff

```
cd "D:\000 software projects\MPK225 OpenKlave"
git log --oneline -15
git log --oneline --all --since="2026-12-06"
git branch -a -vv
git worktree list
git status --short
git -C work\keep-chords-native status --short
gh pr list --repo Phaos2000/Leia --state all
```
Also look for files newer than this one in `.handoffs\`, `.handoffs\parked\`, `.goal\`, `docs\`, and `work\`. Harmless noise: "unable to find all commit-graph files" and "LF will be replaced by CRLF" warnings.
