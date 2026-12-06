[WORK:chords-feature-review]
# Task: Review the MPK225 Chords app's features and propose improvements (chord vocabulary, jazz chords, workflow)

## Goal
The user asked for a separate review of the app's features: what it does well, what is missing, and how it can be improved. They asked in particular:
- "do we have jazz chords of many types? are there more chord types we could include?"
- whether Scala (.scl) or .tun tuning import makes sense (their guess: it doesn't, since the app sends plain MIDI notes to a DAW).
- what the Harmony Improvisator study showed and which of its ideas are still open.
This is a read-and-write-up task. Do not change code.

## Done when
- `D:\000 software projects\MPK225 OpenKlave\docs\CHORDS_FEATURE_REVIEW_2026-11-21.md` exists, in plain words, containing:
  1. What the app does today (short): modes OFF / SMART / FREE, the list and groups, chord knob, latch, voicing, settings. Base this on the code, not on old docs.
  2. Chord vocabulary audit: every ChordType in `include\ChordEngine.h` (51 types, 3-5 voices, `semitone[5]`) and how `include\ChordFamilies.h` groups them for FREE mode. Mark which common jazz chords are present and which are missing, with intervals for each missing one. Candidates to judge: 11, 13sus4, 7b9sus4, 7alt / 7b9b13 / 7#9#5 / 7b5b9, aug9 (9#5), 13#11, maj9#11, maj13, m11b5, m(maj9) present?, dim(maj9), 6/9#11, 7b9#11, so-what voicing, upper-structure triads, rootless "A/B" voicings, drop-2 / drop-3 / spread voicings. Say which need more than 5 voices (the current limit) and what raising it would cost (`VoicingPlanner.h`, voice-leading, the embedded firmware sharing `ChordEngine.h`).
  3. Voicing review: voice leading, inversions, register/spread, bass note handling. Is there room for voicing styles (close, open, drop-2, rootless) as a separate choice from the chord type?
  4. Tuning (.scl/.tun): a clear yes/no recommendation with the reason. Facts to check and state carefully: the app outputs 12-note MIDI note numbers to a loopMIDI port; microtuning is normally done inside the synth (many synths load .scl/.tun themselves) or via MIDI Tuning Standard SysEx / MPE pitch bend, which needs synth support. Check whether Renoise supports Scala tuning in its instruments (search the web; cite the source) since the user uses Renoise. Only mention a tuning feature if there is a real use (for example: just choosing which scale degrees count as "in key").
  5. Harmony Improvisator: summarise what `docs\SMART_CHORDS_IDEAS_FROM_HARMONY_IMPROVISATOR.md` says was adopted and what is open, and relate it to the pending brief `.handoffs\2026-11-21-1500-smart-chords-followups.md` (target-aimed leading chords, follow the scale, progression timeline). Ideas only, in our own words; never open or examine the Harmony Improvisator program or anything in `research\`.
  6. Ranked improvement list: each item with user benefit, rough size (small/medium/large), risk, and which files it touches. Include workflow ideas (for example: favourites, per-song presets, chord history/undo, MIDI learn for other knobs, showing the notes being sent, strum/arpeggio, velocity per voice), but rank honestly; say "not worth it" where true.
- Short note written to `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\chords-feature-review.md` (3-6 lines: the top 5 proposals, the tuning verdict, the jazz-chord answer). Then `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-feature-review "<summary>"`, then one-line send_message to the parent session (mpk225-main).

## Rules (absolute)
- Do not change code and do not commit anything. The parent will commit your doc. Another session (chords-code-audit) is editing code and committing in this same folder at the same time; only write your doc and your inbox note.
- Never send any MIDI or SysEx to the MPK225, never flash, never run firmware scripts, never run vendor .exe files, never open `research\`, never download or install anything.
- You may run the already-built app's self-test only if useful; otherwise reading the code is enough.
- Minimise PowerShell calls; prefer Bash/Read/Grep. Do not ask the user anything directly; questions go in your inbox note.
- Optional reference: `D:\000 software projects\TECH-WIKI` (INDEX.md) for music theory/MIDI notes; record new sourced findings there if you find any.

## Relevant files
- `D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h` - ChordType enum and kChords voicing table.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordFamilies.h` - FREE mode families.
- `D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h`, `SmartHarmony.h`, `ChordFunctionLabel.h` - SMART candidate lists, numerals, purposes.
- `D:\000 software projects\MPK225 OpenKlave\include\VoicingPlanner.h` - voicing.
- `D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h`, `tools\mpk225_chords_app_win.cpp`, `include\ChordsGui.h`, `include\ChordsGuiModel.h` - app behaviour and UI.
- `D:\000 software projects\MPK225 OpenKlave\docs\SMART_CHORDS_UX_DESIGN.md`, `docs\PC_CHORDS_RENOISE.md`, `docs\SMART_CHORDS_IDEAS_FROM_HARMONY_IMPROVISATOR.md`.
