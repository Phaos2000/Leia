[WORK:leia-preset-headings]

# Task: PRESET panel: real section headings for sub-types, and a much bigger scroll bar (Leia, MPK225 OpenKlave)

## Goal
The user tried the PRESET panel (commit de42f47) and asked, through the parent session mpk225-main, for two fixes:

1. **Groups and sub-types must look clearly different.** In the right pane of the PRESET panel the sub-type rows (MAJOR, DORIAN, LEAD-INS ...) read too much like presets. Make each one a real section heading:
   - a filled band in a heading colour taken from the 16-colour palette (not dim text);
   - the full pane width, on the row grid;
   - its presets indented under it by one fixed step;
   - a heading cannot be lit or chosen, and Up/Down (and PgUp/PgDn/Home/End, typed letters) skip it;
   - the chosen group in the left pane stays marked even while the pointer is over the right pane.
2. **The scroll bar must be much easier to see and larger**, in the PRESET panel and in `listPopup` (the shared list code, so drop-down lists and the help window's text get it too):
   - at least double today's width at every size, scaled by the zoom metrics;
   - a thumb in a strong contrasting colour on a visible track;
   - a minimum thumb length;
   - wheel and drag behaviour unchanged.

Both must stay on the grid (eurythmy: every part on one declared grid and proportion, like goes with like; see `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`).

## Done when
- Both fixes are drawn at 1X, 1.2X and 1.5X (and look right at 2X-4X), in dark and light looks, using only each look's 16 colours.
- `tests\test_chords_gui.cpp` (or the test that covers the preset panel; find it) checks: heading rows are not selectable, keys skip them, presets are indented by the fixed step, the left group stays marked, scroll bar width is at least 2x the old width at each size, thumb length is at least the minimum, wheel/drag unchanged.
- `--selftest` draws the preset panel with headings and the new scroll bar; it exits 0 on your scratch build.
- All `tests\test_*.cpp` pass (a RUN-FAIL of `test_leia_midi_driver` without `--dll` is expected and fine).
- The work is in the **same commit** as 7b6a5b9 (see Steps), never pushed.
- The new exe is in local-test, and two lines are added to the [TRY] ask.

## Context
- Branch `development/v0.2-chord-pipeline`. HEAD should be `7b6a5b9 MENU > HELP: a help window drawn by Leia, and the guide rewritten (Q147 A)`, made by session leia-help, never pushed.
- GUI: header-only C++17, drawn on a Canvas. Pixel font, 16-colour palette, capitals (chord names keep their case), no native dialogs, no DAW branding. `UseSize use(size)` switches the metrics (kMetricsCount = 3): 1X margin 8 / gap 4 / control height 15 / head 24 / row pitch 19 / column pitch 59; 1.2X 10/4/18/28/22/69; 1.5X 13/6/23/36/29/89.
- Help window (new in 7b6a5b9) uses the same text/track scroll code; keep it working (its test `testHelpWindow` checks the track is inside the frame).
- Palette check: `node tools\chords_gui\check_palette.js DIR` after `--selftest --snapshot DIR`.

## Relevant files
- `D:\000 software projects\MPK225 OpenKlave\include\PopupMenuGui.h`: popups, `listPopup`, the preset panel, the help window, the scroll track.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`: window metrics (gM), palette, drawing helpers.
- `D:\000 software projects\MPK225 OpenKlave\include\BuiltinPresets.h`: built-in presets with group and sub-type.
- `D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp`: the app and `--selftest` (final PASS printf lists what it covered).
- `D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp`: GUI layout and keys tests (`using namespace chordsgui; using namespace leiahelp;`).
- `D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md` and `include\HelpText.h`: update the Presets wording only if it describes the sub-type rows or scroll bar.
- `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-help.md`: existing [TRY] ask; add one line per fix to its Try paragraph.
- Build scripts (copy them into your own scratchpad and fix the OUT path): `C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\b544e054-c8d9-4169-a94d-621ba4cbf8bd\scratchpad\buildapp.bat` (builds app, runs --selftest, prints BUILD=/SELFTEST=), `...\scratchpad\alltests.bat` (compiles and runs every tests\test_*.cpp, prints PASSED=/FAILED=), `...\scratchpad\onetest.bat <name>` (one test).

## Steps / plan
1. Read the preset panel and listPopup code in PopupMenuGui.h; find the current scroll-bar width and the sub-type rows.
2. Implement fix 1 (headings), then fix 2 (scroll bar), both on the grid, scaled by zoom.
3. Update tests and the self-test drawing; build in your scratchpad; run all tests and --selftest; check the palette on a snapshot.
4. Commit into 7b6a5b9: first check `git log --oneline -1` is still 7b6a5b9 and `git status` shows only your files changed besides the untracked folders. Then `git add -- <your files>` and `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit --amend -q -F <msg file> -- <your files>` where the message is 7b6a5b9's message (`git log -1 --format=%B`) with two added bullets for these fixes, still ending "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>". If HEAD is no longer 7b6a5b9, make a new commit instead and say so. Never push.
5. Exe: check the process list for Leia. If Leia is not running: copy local-test\Leia.exe over local-test\Leia.previous.exe? NO: keep Leia.previous.exe as the de42f47 build (SHA256 5459C72D...B799) as it is; copy the new exe over `local-test\Leia.exe` and over `local-test\Leia.next.exe` (the parent has a background swap script that copies Leia.next.exe in), and verify SHA256. If Leia is running: do not close it; copy the new exe only over Leia.next.exe. Overwrite, never delete.
6. Add two lines to `.inbox\incoming\leia-help.md` (one per fix) and update the SHA256 there.
7. `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-preset-headings "<summary>"` (asks are in .inbox/incoming/leia-help.md; pass `--no-asks` if the tool requires a file named after you, or write a one-line .inbox/incoming/leia-preset-headings.md pointing at leia-help.md).
8. SendMessage one line to the parent mpk225-main (local_b02f82b2-b942-4259-9357-f7605535373a); load SendMessage via ToolSearch "select:SendMessage".

## Gotchas
- Hard limits: never push; never download or install anything; never send MIDI or SysEx to the keyboard; never run vendor .exe files; never launch the user's real Leia (local-test\Leia.exe); --selftest only on your own scratch build; do not close the user's apps; never delete files.
- Never commit .goal/, .handoffs/, .inbox/, device-backup/, local-test/, local-testsnap/, vendor-downloads/, docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md, or anything in research\ (never open research\).
- Use PowerShell in few, batched calls; the Bash tool breaks on quotes. In PowerShell, avoid `\"` inside git grep patterns (parse error); use the Grep tool.
- git prints LF/CRLF and commit-graph warnings and may exit 255: harmless.
- No artifacts (child session). Full absolute paths, concise, no emojis.
