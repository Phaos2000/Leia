[WORK:qwerty-mode-research]
# Task: Research and design a QWERTY keyboard input mode for Leia (no code), with an independent review

## Goal
The user asks, typed in chat: "how safely could we do a qwerty keyboard mode? so that keyboard can be used as an input? i like to play chords in my tracker (renoise). please explore the potential complications of stealing focus and come up with the most feasible logical approach while noting potential trade-offs."
Leia is a Windows tray MIDI chord app in this repo. It takes MIDI from the MPK225 (or any input port), turns notes into chords and sends them to a loopMIDI port, which Renoise records. The user wants to play chords from the PC keyboard as well, ideally while Renoise is the focused window.

## Done when
- `D:\000 software projects\MPK225 OpenKlave\docs\QWERTY_MODE_DESIGN.md` exists. It is written in plain words (no jargon without explanation) and covers:
  1. The problem: Renoise reads the keyboard itself when it has focus (its own note entry and shortcuts). Leia would need keys while another app has focus. Explain exactly where the conflict is.
  2. Every candidate approach, each with how it works, safety and stability risks, and trade-offs. At least:
     - (a) Focus-only: keys count only while Leia's own window is focused; Renoise records loopMIDI in the background. Check whether Renoise records MIDI and keeps playing while not focused.
     - (b) Raw Input with RIDEV_INPUTSINK: Leia hears keys in the background but cannot block them, so Renoise also gets them (double notes, stray shortcuts) unless Renoise's own keyboard note entry is off. Look at what Renoise lets you turn off.
     - (c) A low-level keyboard hook (WH_KEYBOARD_LL) that swallows the mapped keys only while Renoise (or a chosen app) is in front and the mode is armed. Cover the risks: stuck or eaten keys if Leia hangs, the LowLevelHooksTimeout silent unhook, elevated apps (UIPI), antivirus and anti-cheat flags, key repeat, modifiers, Alt-Tab and Win-key safety, keys held during a focus change, and IME/keyboard-layout differences (scan codes vs virtual keys).
     - (d) RegisterHotKey per key (likely unsuitable; say why).
     - (e) Anything better you find, e.g. a small always-on-top Leia "play pad" window that takes focus while Renoise records in the background.
  3. A recommended approach with a clear rationale, plus:
     - an arm/disarm toggle and a visible indicator
     - a panic/escape key
     - a key map (piano-row layout like trackers use, octave keys, which keys pick the chord, chord-select keys)
     - velocity (fixed, or set by a key)
     - note-off on focus loss
     - how it fits Leia's existing router (input source alongside MIDI in)
     - settings and ini entries
     - tests using fakes only
     - a rough implementation plan in stages
  4. Open questions for the user, as short A/B/C choices.
- An independent review was done (the user said "spawn review"). Spawn a reviewer subagent with the Agent tool. Have it critique the draft hard, especially on safety, Windows hook behaviour, Renoise behaviour, and anything missed. Add a "Review notes" section listing each point and how the design changed (or why not).
- Sourced findings worth keeping are recorded in TECH-WIKI (`D:\000 software projects\TECH-WIKI`, via the technical-wiki skill; consult its INDEX.md first, since it may already cover Windows input hooks or Renoise).

## Context
- Read-only research plus one new doc. Make NO code changes. Another session (chords-title-menu) is editing `include\ChordsGui.h`, `tools\leia_app_win.cpp`, tests, `design\chords-gui\DESIGN.md` and `docs\PC_CHORDS_RENOISE.md` in this same checkout right now. Do not touch those files. Do NOT git commit or stage anything; the parent commits the doc later.
- Useful code to read: `tools\leia_app_win.cpp` (app, router `g.router`, MIDI in/out, tray, window), `include\` (chord engine, router `PcChordRouter`-style code, ChordsGui.h layout), `docs\PC_CHORDS_RENOISE.md` (how the user records in Renoise via loopMIDI).
- Web research is fine: Microsoft docs on SetWindowsHookEx/WH_KEYBOARD_LL, LowLevelHooksTimeout, Raw Input, UIPI; Renoise manual on computer keyboard note entry, MIDI input while unfocused, and keyboard preferences. No downloads or installs. Don't run vendor .exe files.
- Wording: plain, no DAW branding in the app's UI text (naming Renoise in the doc is fine). Ideas from other products only in our own words.
- Hard rules: never send MIDI or SysEx to the keyboard, never flash, never push. Bash is broken on this machine; use PowerShell sparingly, plus Read, Grep, Glob and WebFetch/WebSearch.

## Finish
Write asks (the open questions, short) to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\qwerty-mode-research.md`, then `node "C:/Users/Admin tempt/.claude/tools/work.js" done qwerty-mode-research "<summary>"`, then message parent mpk225-main in one line. No own artifacts and no Review asks; the parent relays to the user.
