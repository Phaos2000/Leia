[WORK:play-keys-build]
# Task: Build PC-keyboard play in Leia (focus-only "play pad", Step 1), host-neutral

## Goal
Let the user play Leia's chords from the PC keyboard. The design is in `D:\000 software projects\MPK225 OpenKlave\docs\QWERTY_MODE_DESIGN.md` (commit 3afe332). Build its Step 1: focus only, with no system-wide hook. The keys play only while Leia's pad has focus, and the DAW or tracker behind it records Leia's MIDI output.

## User decisions (Review)
- Q84, user's words: "make sure it is not renoise specific in anyway - this should be for all users and their hosts. it just means that keyboard input sends midi." So nothing in the UI, the code, the ini or the user docs may assume Renoise or any particular host. The feature simply means "PC keyboard input sends MIDI through Leia". In the design doc, Renoise may stay only as one example of a host, never as a requirement. Rewrite the doc's Renoise-centred parts in neutral terms ("your DAW or tracker"). The hook-mode target becomes a user-chosen window/program, with no default program name; `keystarget=renoise.exe` goes.
- Q79 = A: the host keeps recording MIDI while another window is in front, so focus-only works.
- Q81 = A: piano rows (bottom row Z X C V ... with black keys on S D G H J L ;, top row Q W E R ... with black keys on 2 3 5 6 7 9 0 =), mapped by scan code plus the extended-key flag so every keyboard layout gets the same shape.
- Q82 = B: fixed velocity (default 100, settable 1-127) plus hold Shift for an accent velocity (default 127).
- Q85 = C: Space/F-key transport messages are decided later. Do not build them.
- Hook mode (Step 2) is NOT built now. Leave the design for it in the doc.
- What takes the keys: the design's recommendation, a small floating always-on-top pad window, plus a PLAY KEYS on/off. The user didn't pick between the pad and a switch in the main window, so choose what reads best within Leia's grid design. A good fit: the pad is a compact view of Leia, opened from MENU ("Play pad"), showing the key layout, the octave and the chord now sounding. Explain your choice in DESIGN.md.

## Done when
- A pure core header (e.g. `include\QwertyKeys.h`) with the key map, octave (numpad - / + while focused), velocity and accent, the repeat filter, the "notes sounding" set with the played note stored per key, and `releaseAll()`. All tested with fakes.
- The router is source-aware, as in design section 4.7: a source argument, two held bits per key (MIDI and PC), a second press from the other source does nothing, raw-held notes per source for OFF pass-through, and a "release one source" call used by `closeInput()`. All tested.
- The pad window works. Focus loss (WM_KILLFOCUS / WA_INACTIVE) releases every sounding note. Key-ups with Alt held (WM_SYSKEYUP) end the chord. Mapped keys don't produce WM_CHAR in text fields, and Alt+letter doesn't beep. A panic key (Pause, plus a settable second key) sends all-notes-off. Latch, pins, CHORD SELECT, Trail, SMART, FREE and OFF all work from PC keys exactly as from MIDI keys.
- ini lines `keys*` as in design section 4.8, made host-neutral. They round-trip and are honoured by "Remember settings" like the other settings.
- All tests pass. Leia.exe builds with /W4 /WX. `--selftest --no-ini --snapshot` exits 0, with a new step driving fake key events through the pad and checking the MIDI capture. `check_palette.js` passes.
- Grid symmetry and eurythmy are kept, which is paramount (`D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`). `design\chords-gui\DESIGN.md`, `docs\PC_CHORDS_RENOISE.md` (add a host-neutral section; rename the file only if that is cheap and safe) and the mockups are updated.
- The build is copied to `D:\000 software projects\MPK225 OpenKlave\local-test\Leia-keys.exe`.
- Small commits on `development/v0.2-chord-pipeline`, in this checkout. Never push.

## Context
- Leia is a Windows tray MIDI chord app: `tools\leia_app_win.cpp`, `include\ChordsGui.h`, `include\PcChordRouter.h`, `include\ChordEngine.h`, tests in `tests\`. Today it sends to a loopMIDI port. Another session is researching Leia's own virtual MIDI port as a replacement, but don't touch MIDI output code for that. Keep output port handling as it is.
- The latest work is commits 1456f4a and 567562c: the title bar is now the logo plus a MENU holding THEME, ZOOM, Remember settings and Stay in tray when closed. A "Play pad" item can join that menu.
- Plain wording in the UI. No DAW branding. Ideas from other products only in our own words.

## Gotchas
- Build script to copy and adapt (change its output folder to your scratchpad): `C:\Users\ADMINT~1\AppData\Local\Temp\claude\f33eca1f7fec0777\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\scratchpad\buildmerge.bat`. It runs vcvars64 (`C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat`), the 6 tests, rc, the app build, the self-test and the palette check. If you add a test file, add it to the list.
- Compiler "out of heap space" (C1002/C1060) means the machine is low on memory (Pro Tools may be running). Wait and retry. Never close the user's apps.
- The Bash tool is broken here. Use PowerShell (batched into few calls) plus Read, Grep, Glob and Edit.
- Commit with `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`. The message ends with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Never commit or open `research\`. Never commit `.handoffs/`, `.inbox/`, `device-backup/`, `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`, `local-test/`, `local-testsnap/`, `vendor-downloads/` or `docs/LEIA_MIDI_PORT_RESEARCH.md` (the other session's file).
- Never send MIDI or SysEx to the hardware keyboard, never flash, never run vendor .exe files. Tests and the self-test use fakes or the capture sender only. Never install a real system-wide hook.
- If the job grows past about 150k context, use the handoff skill to continue in a fresh session.
- Finish: write asks (or "none") to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\play-keys-build.md`, run `node "C:/Users/Admin tempt/.claude/tools/work.js" done play-keys-build "<summary>"`, then message parent mpk225-main in one line. No artifacts of your own and no Review asks.
