[WORK:leia-midi-driver]
# Task: Leia MIDI port stage 1, the WinMM user-mode driver prototype (build and test only, no install)

## Goal
Leia should have its own MIDI port named "Leia" that music programs open, with no loopMIDI and no outside dependencies ("our own leia driver, no external dependencies"). The user chose the free user-mode route (Q90 = C, staying on Windows 10, Q92). Stage 1 in D:\000 software projects\MPK225 OpenKlave\docs\LEIA_MIDI_PORT_RESEARCH.md (section 3 and the Review notes at the end, which correct the text above them): a WinMM user-mode .drv DLL, 64-bit and 32-bit, that shows one output "Leia" (Leia writes to it) and one input "Leia" (hosts read from it), with a loopback between them across processes.

## Done when
- New folder 	ools\leia_midi_driver\ holds the driver source (one .cpp plus a .def exporting DriverProc, modMessage, midMessage), a build script that makes leiamidi64.drv and leiamidi32.drv (vcvars64 and vcvars32), and install and uninstall scripts (.ps1) that the user or the parent runs later. The install script must first export a backup of HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Drivers32 and the WOW6432Node copy, use a free midiN slot, never overwrite an existing value, and print what it changed; uninstall removes exactly that.
- Loopback works across processes (shared memory ring plus a named event or similar, per-process safe, several hosts reading the input at once as the research says), running status and SysEx handled, short messages and long (SysEx) buffers both, timestamps in milliseconds since midiInStart.
- Robust: the DLL is loaded into every program that lists MIDI devices, so it must never crash or block a host: no heavy work in DllMain, no static C++ runtime surprises (link statically, /MT), every message code handled or answered MMSYSERR_NOTSUPPORTED, all callbacks (CALLBACK_FUNCTION, CALLBACK_WINDOW, CALLBACK_EVENT, CALLBACK_THREAD, CALLBACK_NULL) supported.
- 	ests\test_leia_midi_driver.cpp loads the built DLL with LoadLibrary (no registry, no install) and drives modMessage/midMessage directly: open, send short and SysEx, receive on one or two input opens, reset, close, bad arguments, a second process (spawn the test exe itself with a flag) receiving across processes. Both 64- and 32-bit builds pass.
- docs\LEIA_MIDI_DRIVER.md: what it is, how it works, how to install and remove it, the risks (it is loaded into music programs; a bug can crash a music program, not Windows), how Leia will use it (stage 0 makes Leia's output switchable; that wiring is a later task, not yours).
- Committed (your new files only), not pushed, not installed.

## Context
- Q93 = A plus the user's chat yes: the parent installs it later, only after a Drivers32 registry backup and a Windows restore point, announced in Review. You never install it and never touch the registry.
- Stage 0 (Leia's switchable output, struct MidiApi / kRealMidi in 	ools\leia_app_win.cpp) is a later task; do not edit the app.
- Check the TECH-WIKI first: D:\000 software projects\TECH-WIKI\INDEX.md (MIDI, Windows sections); record new sourced findings about WinMM user-mode drivers there as a new note.

## Shared rules (read all)
- Project `D:\000 software projects\MPK225 OpenKlave`, branch `development/v0.2-chord-pipeline` (shared checkout, no worktree). Never push, never switch branch, never merge.
- Another session (leia-drawn-menus) is editing `tools\leia_app_win.cpp`, `include\ChordsGui.h`, `include\PcChordRouter.h`, `include\ChordsGuiModel.h`, `tests\test_chords_gui.cpp`, `tools\chords_gui\*`, `docs\DESIGN.md`, `docs\PC_CHORDS_GUIDE.md`. Do NOT edit any existing file. Create only the new files named in your brief. Read anything.
- Commit only your own files: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -m "<msg>" -- <your paths>` (stage with `git add -- <your paths>` first). Message ends with a blank line and `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. If `.git\index.lock` exists, wait a moment and retry; never delete it while another session may be committing.
- Never commit `.goal/ .handoffs/ .inbox/ device-backup/ local-test/ local-testsnap/ vendor-downloads/ research/` or `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`.
- Build with MSVC: `call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"` then `cl /nologo /std:c++17 /EHsc /Od /W4 /WX /MT /Iinclude ...`. Output to your own scratchpad, never into the repo. The PC is near its memory limit: use /Od, compile one file at a time; C1002 "out of heap" is the environment, retry later, not a code error.
- The Bash tool may fail with a profile error (line 74); use PowerShell. Minimise PowerShell calls (each opens a console).
- Tests use fakes only. Never send MIDI or SysEx to the keyboard. Never run vendor .exe files. Never install anything, never write the registry, never download.
- Plain wording, full absolute paths, host-neutral (no DAW names in code, UI or docs). Grid symmetry and eurythmy for anything visual.
- User decisions go to `.inbox\incoming\<your name>.md` as short `[ASK now|later] <question>` lines with `Options: A = ... | B = ...`. Do not ask the user directly.
- Finish: `node "C:/Users/Admin tempt/.claude/tools/work.js" done <your name> "<summary with commit ids>"`, then message mpk225-main (local_b02f82b2-b942-4259-9357-f7605535373a) in one line with the commit ids. Final message 1-2 lines.