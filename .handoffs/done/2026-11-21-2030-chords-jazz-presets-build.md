[WORK:chords-jazz-build]
# Task: MPK225 Chords app: jazz chord types, jazz voicings, show sent notes, presets, target-aimed leading chords

## Goal
Implement the five features the user approved in the Review window (Q34 "yes, add those chords, voicings, show notes being sent", Q36 "A Both" = presets and target chords). The design work is done in `D:\000 software projects\MPK225 OpenKlave\docs\CHORDS_FEATURE_REVIEW_2026-11-21.md` (sections 2, 3, 5, 6); read it first and follow it. The user plays through MPK225-Chords.exe into a loopMIDI port and records in Renoise 3.5+.

## Done when
1. **Jazz chord types** (review section 2 "Missing chords, judged"): add about 12: 13sus4, 7b9sus4, 7b9b13, 7b9#11, 9#5, 13#11, maj13, m11b5, 6/9#11, m7add11, add11, madd11, plus a true maj7#11 {0,4,7,11,18} or {0,4,11,18}. The existing type named "maj7#11" ({0,4,11,14,18}) really holds a 9th: rename it maj9#11, but keep the old name loading from existing settings files (alias in the parser). Every type fits 5 voices (`semitone[5]` in `D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h`); drop the 5th where needed as the review says. Put them in sensible families/Smart list positions (Main/Spice) without changing what the default chord is for any note in any scale. Names render correctly in tiles and list (check width at 720 px canvas).
2. **Voicings** (review section 3, ranked item 2): tensions-on-top rule, Drop-2 and Rootless (A/B forms; 13 for the 5 on dominants) as NEW voicing styles. Keep the old Close available and unchanged so existing settings sound the same. Rootless must work with the voice-leading cost when the root is absent; it pairs with BASS. Add to `kVoicingWords`, the GUI picker and settings save/load. Tests in `D:\000 software projects\MPK225 OpenKlave\tests\test_voicing_styles.cpp` (exact note sets for C9, Cmaj7, G13 in each new style).
3. **Show the notes being sent** (ranked item 3): note names with octave (e.g. "C3 E3 Bb3 D4", Renoise octave numbering: middle C = C4 is MIDI 60; check what Renoise 3.5 shows and match it) under the chord name / on the LAST line, updated on every chord played, including BASS and strum. Must not slow refresh (the audit made refresh ~0.6 ms; keep it under ~1 ms).
4. **Presets per song** (ranked item 4): save/load/delete named presets holding key, scale, colour/family, range, voicing, bass, latch, layout, chord knob and every per-note chord choice. Store as files next to the settings file (e.g. `presets\<name>.ini`, same format as `saveIni()`), sanitise names to safe file names, never overwrite without the GUI showing it. GUI: a preset picker/row in the pixel GUI (dark and light themes), keyboard-usable. Loading a preset must release sounding notes first (no stuck notes). Remember the last used preset.
5. **Leading chords aimed at a target** (Harmony Improvisator idea 1, ranked item 1/5): user picks a target degree (I..vii, or "off"); the selected note's list gets a group "Lead to <target>" listing the secondary dominant V7/x, tritone substitute subV7/x and leading diminished vii°7/x (plus V9/x, V7b9/x where natural) built for that target, whichever of them the note can play (root or bass on that note, as the list rules already do). Explain each row in the purpose column in plain words ("pulls into Am"). Off by default; with it off the lists are identical to today.
6. All four checks pass with `/W4 /WX`: router test, GUI test, app `--selftest` (add self-test steps for the new GUI parts), palette check (`node tools/chords_gui/check_palette.js`). Update the PNG mockups/snapshots that change and the docs (`docs\CHORDS_APP*.md` or the app's user doc; plain wording, no Renoise branding in the UI text).
7. Local commits only, one per feature, author/committer as below. Copy the new exe to `D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Chords.exe` only if the app is not running (check `tasklist`); otherwise leave it in the build folder and say so.
8. Write `.inbox/incoming/chords-jazz-build.md` (what changed, how to try each feature on the keyboard, any questions) and run `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-jazz-build "<summary>"`.

The parent may send a message adding fixes from the code audit (`docs\CHORDS_APP_CODE_AUDIT_2026-11-21.md`, items P1-P12) depending on the user's answer to Review Q37. Do them after the features if asked; otherwise do not touch them.

## Context
- Branch `development/v0.2-chord-pipeline`, head d6381e2. All earlier work is committed locally, nothing pushed. Never push.
- Earlier user decisions to keep: chord-glyph icon; chord knob = K5, learned by turning it once, one step per 8 values of travel; the list follows the chord knob and scrolls to it; pads stay dark; no Renoise branding in UI text; plain-English wording, no jargon.
- Tuning import (.scl/.tun) was rejected: Renoise 3.5 loads Scala per instrument. Do not add it.
- Harmony Improvisator ideas may be used only in our own words and code; never copy its text or names.

## Relevant files
- `D:\000 software projects\MPK225 OpenKlave\docs\CHORDS_FEATURE_REVIEW_2026-11-21.md`: the design and file list per feature.
- `D:\000 software projects\MPK225 OpenKlave\docs\CHORDS_APP_CODE_AUDIT_2026-11-21.md`: audit; its "Checked, not a problem" list describes invariants (note-off refcounts, latch, UI-thread-only MIDI) you must keep.
- `D:\000 software projects\MPK225 OpenKlave\include\ChordEngine.h`, `ChordFamilies` (types and families), `SmartChordMap.h` (Smart list, spice table), `ChordFunctionLabel.h` (numerals, purpose text), `VoicingPlanner.h` (voicings), `PcChordRouter.h` (router, settings `applySetting`/save), `ChordsGuiModel.h` (tiles, list rows), `ChordsGui.h` (pixel GUI render, `fillFromRouter`).
- `D:\000 software projects\MPK225 OpenKlave\tools\mpk225_chords_app_win.cpp`: the Windows app, `--selftest`.
- Tests: `D:\000 software projects\MPK225 OpenKlave\tests\test_pc_chord_router.cpp`, `test_chords_gui.cpp`, `test_voicing_styles.cpp`, plus any chord-engine tests in `tests\`.

## Steps / plan
1. Read the review doc and the headers above. Build and run the four checks to get a baseline.
2. Feature 1 (chord types) with tests, commit.
3. Feature 3 (sent notes), commit (small, makes checking voicings easy).
4. Feature 2 (voicings), commit.
5. Feature 5 (target chords), commit.
6. Feature 4 (presets), commit.
7. Docs, snapshots, exe copy, inbox note, ledger done.

## Gotchas
- Build: a working build script is at `D:\000 software projects\MPK225 OpenKlave\.handoffs\chords-build-reference.bat` (copy it to your scratchpad and change its output folder B; it builds the app + .res, test_chords_gui.exe and test_pc_chord_router.exe with MSVC /W4 /WX /MT). Add any other tests you touch. Run from bash with `cmd //c "<windows path to .bat>"`.
- Self-test: `MPK225-Chords.exe --selftest --no-ini --snapshot <dir>`; it opens no MIDI devices. Never run the app against real devices, and never open or send to an MPK225 output port or send SysEx/MIDI to the keyboard.
- No python or g++ on this machine; node is available. Use the Edit tool for multi-line edits.
- Never flash, never run `make burn` or wipe scripts, never make firmware images. Never run vendor .exe files.
- Do not commit `.handoffs/`, `.inbox/`, `device-backup/`, `docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md`, `local-test/`, `local-testsnap/`, `vendor-downloads/`, `research/`. Never open `research\`.
- Commit with: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit`, message ending with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Run heavy jobs one at a time. Minimise PowerShell calls (each opens a visible console); prefer bash.
- The self-test speed check (fail 17) can fail on a loaded machine; rerun once before treating it as real.
- You are a child: no Review window asks; put questions in the inbox note and tell the parent in one line.
