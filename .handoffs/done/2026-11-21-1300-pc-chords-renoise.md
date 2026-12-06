[WORK:pc-chords-renoise]

# Task: Make the PC-side SMART/FREE chord program ready for everyday use with Renoise

## Goal
The user owns an MPK225, has no ST-Link and cannot solder, so the firmware route is paused: we keep Akai's stock firmware (no brick risk) and do the chords on the PC. The user's DAW is **Renoise**. They rejected a plugin, because a plugin is a fixed instrument or track and would need re-routing each time. The chosen route is a **background program plus a virtual MIDI port**. Renoise then takes chord-processed MIDI from the virtual port and plays it into whatever track or instrument is selected, exactly as if it came from the keyboard.

Original request, still the spec:
- **SMART mode:** one key plays one harmonic chord, a knob changes the chord of the last-touched key, and the chord list is wide but always harmonic.
- **FREE mode:** jazz and other chords.
- Many scales.
- Clever, logical, simple and obvious UX.

## Added by the user (2026-11-21, relayed from the audit session)
- "build a front end for it. lets really nail the smart chords idea." The program needs a proper graphical front end, not just a tray icon and command-line options. It should show and let the user change mode, key, scale, the chord on each key, and the last-touched key's chord list. SMART chords are the centrepiece: make them genuinely musical and easy.
- Study **Harmony Improvisator** for ideas. It is installed at `C:\Program Files (x86)\VstPlugins\Harmony Improvisator full\`; use the manual `Manual Harmony Improvisator VST.pdf` and `embedding notes.htm`. Its licence forbids decompiling, disassembling and reverse engineering, so use **only** the manual, the notes and behaviour you can observe. Never disassemble, decompile or hex-dump `Improvisator.dll`, never load it into a debugger, and do not copy its text, names or artwork. Write a short ideas summary in your own words in `docs\SMART_CHORDS_IDEAS_FROM_HARMONY_IMPROVISATOR.md`, saying which ideas we adopt and why.
- **Update (user's Review answer Q22):** a study already exists at `D:\000 software projects\MPK225 OpenKlave\research\harmony-improvisator\STUDY_NOTES.md`; section 5 lists 8 ideas for this program. The user allows using those ideas, **in our own words only**. Copy no code, tables, strings or names from the plugin. Never commit anything under `research\`: it holds disassembly dumps and is in `.git\info\exclude`. Do not open `disasm.txt`, `strings.txt` or `data-strings.txt`. Write your own ideas doc (named above) from STUDY_NOTES.md and the manual, without redoing the study.
- Front-end technology is your call: a small native Win32 or Dear ImGui window keeps it a single .exe with no install. Put any real choice, with options, in the asks file.
- This is large. If it does not fit one session, finish a working, tested first version (pass-through, virtual port route, basic front end), commit it, and write the rest as a follow-up brief in `.handoffs\`. Record that with `work.js owes`.

## Done when
1. **Virtual port chosen and documented.** Find the simplest reliable way on **Windows 10 Pro 22H2 (build 19045)** for Renoise to receive the program's output, and record the choice and its reasons in the doc from item 6.
   - Windows 10 has no built-in virtual MIDI port, and Windows MIDI Services needs Windows 11.
   - Candidates:
     - loopMIDI or the teVirtualMIDI driver (free, by Tobias Erichsen; the program can create its own port through the driver's API);
     - loopBe1;
     - Renoise's built-in OSC server, whose note triggers may follow the selected track. Check whether they record in edit mode, what the latency is, and whether velocity is kept;
     - a Renoise tool (.xrnx, Lua `renoise.Midi`).
   - Cite your sources.
   - If the choice needs a third-party driver, do **not** download or install it. Write the install step as an ask for the user.
2. **Everything passes through.** Messages the chord logic does not use are passed through unchanged to the same output: pads (notes 36-43 on channel 10 plus channel pressure), knobs K1-K4 (CC 7, 8, 14, 15 on channel 1, except a knob the chord logic uses), pitch bend, mod wheel, sustain, transport, and so on. Renoise must lose nothing compared with opening the MPK225 directly.
   - WinMM MIDI inputs on Windows 10 are exclusive, so Renoise must stop opening the MPK225 input. Document this.
3. **Background use.** The program runs quietly in the background: a tray icon, or a minimal window that can be minimised.
   - It must be easy to see and switch mode (OFF / SMART / FREE), key and scale.
   - It must survive the keyboard being unplugged and plugged back in.
   - It must start from one shortcut, and remember its settings (the .ini already exists).
   - UX choices must be simple and obvious. Put any choice the user must make in the asks file; do not ask the user directly.
4. **Controls on the stock keyboard**, without firmware changes, for switching mode and scale and for changing the last-touched key's chord.
   - Use only what stock firmware sends: confirmed are pads 36-43 on channel 10 and K1-K4 CC 7/8/14/15 on channel 1; the data knob sends no MIDI.
   - Don't steal controls the user needs in Renoise without an ask. Offer it as an option.
5. **Tests.** Tests for the routing and pass-through logic (host-side, MSVC). The existing suite still passes. The program has a `--selftest` that passes.
6. **Docs.** `D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_RENOISE.md` gives the user setup in plain words: install steps, Renoise MIDI preferences, how to use it, troubleshooting. Update README.md to state that PC chords are the recommended route and the firmware is paused.
7. **Build.** Build the .exe into `D:\000 software projects\MPK225 OpenKlave\local-test\`.
8. **Commit and report.** Commit locally on branch `development/v0.2-chord-pipeline`; never push (the user said no push for now). Write `.inbox/incoming/pc-chords-renoise.md` with short tagged asks: [decision], [install], [try it]. Run `node "C:/Users/Admin tempt/.claude/tools/work.js" done pc-chords-renoise "<summary>"`, then send the parent one line.

## Absolute rules
- The program must never send anything to the MPK225: no MIDI out to its port, no SysEx. It only reads the MPK225's input. This is already the rule in `tools\mpk225_live_chords_win.cpp`; keep it.
- No firmware work: never flash, never build installable images, never push.
- Do not download or install third-party drivers or software. If one is needed, write it as an ask that names the file, its source and its size.
- Run heavy jobs one at a time (the user asked us to go easy on memory): builds and test runs in series, and no parallel subagents.
- Minimise PowerShell calls (each one opens a visible window). Close or hide any test windows you open.

## Context
- **Existing PC program:** `D:\000 software projects\MPK225 OpenKlave\tools\mpk225_live_chords_win.cpp`, about 1700 lines, using WinMM. It already has:
  - SMART, FREE and FIXED modes, with K1 changing the last-touched key's chord;
  - scales and families, voicings and layouts;
  - pads and knob options, an .ini file, `--list`, `--monitor`, `--learn` and `--selftest`.
  - It sends to a chosen MIDI output (`--output`).
  - Built copy: `local-test\MPK225-Live-Chords.exe`.
  - Docs: `docs\LIVE_STOCK_MPK225_TEST.md`, `docs\SMART_CHORDS_UX_DESIGN.md`, README.md.
- **Shared chord logic:** `include\ChordEngine.h`, `ChordFamilies.h`, `SmartChordMap.h`, `SmartHarmony.h`, `VoicingPlanner.h`, `SmartChordDisplay.h`. These have tests in `tests\`.
- **User facts:** always works on the computer; DAW is Renoise; Windows 10 Pro 19045. Firmware decisions are paused.
- **Style:** plain words, no codenames or shorthand, full absolute paths, concise.
- **Wiki:** check TECH-WIKI (`D:\000 software projects\TECH-WIKI\INDEX.md`, technical-wiki skill) for MIDI and Windows notes first. Record new sourced findings there, such as virtual MIDI ports on Windows 10 and the Renoise OSC and MIDI facts.

## Gotchas
- **MSVC builds:** the suite script is `cmd //c "C:\\Users\\ADMINT~1\\AppData\\Local\\Temp\\claude\\f33eca1f7fec0777\\e0b5a1e1-8731-450d-9fb3-1fd970dc577e\\scratchpad\\verify_tests.bat"`. It calls vcvars64 from VS 18 Community and builds `tests\test_*.cpp` plus the SMART variants into `scratchpad\tbuild`. If the scratchpad has been cleared, write your own script in your own scratchpad. Check how the existing exe was built (README or docs) and reuse its flags.
- **Scripts:** the `py` launcher is broken and there is no Python 3; use node for scripting.
- **Commits:** `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, with the trailer `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- **Don't assume Renoise is installed.** Use it read-only if present, and do not change its settings; describe the settings in the doc instead.
