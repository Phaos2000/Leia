# Scale fixes, stage 1: text and labels (Q259 = A, 2026-11-29)

Work name: leia-scales-text. Register it yourself (work.js register leia-scales-text "scale fixes stage 1: text and labels" --parent mpk225-main --root "D:\000 software projects\MPK225 OpenKlave"). Start only after leia-tempo-grey is committed and reported.

Source of every item: D:\000 software projects\MPK225 OpenKlave\design\scale-audit\FINDINGS.md, sections 1 and 4 (report numbers in brackets; reports in design\scale-audit\reports\). Read the cited report before each fix; if a report's claim does not hold when you check the code, do not fix it, list it under "not confirmed".

## Scope (what the user sees or reads; no change to which notes sound)
Section 1:
- Note spelling: spell each note by its scale step (one letter per step), replacing the fixed flat list in include\SmartChordDisplay.h 13-15. Chord names follow (E major: G#, D#; G#dim7, D#dim7, E7/G#). Pentatonics and Chromatic: state the rule you choose in DESIGN.md.
- Locrian flat-5 major chord: bV in the Main group, not #IV / Chromatic (ChordFunctionLabel.h 64-65, 112, 145-151).
- The key's own V7 is not a secondary dominant; fix the label and the test at test_pc_chord_router.cpp 758.
- LEAD TO: offer only targets a chord can lead into (no diminished, augmented, sus, quartal targets) (ChordsGui.h 1810, SmartChordMap.h 245).
- SCALE Chromatic: no diatonic function names (leading-tone, mediant) on its chords (ChordFunctionLabel.h 116).
- "Chromatic" naming four things: give each a distinct shown name; keep every saved-file word readable (old files must still load). With SCALE Chromatic, grey RANGE, LEAD TO and KEYS if they do nothing.
Section 4:
- HELP (HelpText.h 156, 159) and docs\PC_CHORDS_GUIDE.md 112: "seven notes" claim.
- Quarter-tone sentence on Nahawand, Kurd, Hijaz; "plays it exactly"; "the tuning table carries them for the synth" (say plainly that the tuning reaches the synth only through SAVE .SCL).
- Chosen-chord text that names the bass note as root (generator 119-132); "moved onto the X scale"; colour words; Melancholy / Hymn voicing words; preset names that read as chord types (only rename where truly misleading; list renames in the report); say melodic minor is the jazz form; make "(approx.)" consistent.
- Doc errors: PRESET_LIBRARY 140, 160, 176-177 (komal Ni ratio must match the code: the code plays 9/5), tuning-plan "exact" and two-source claim, Ethiopian and thaat reasons.

## Not in this stage
New scales, preset chord changes, tuning changes, behaviour bugs (sections 2, 3, 5, 6). Stage 2 (tests against fixed correct lists) comes next and may be queued to you after this.

## Rules
Tests use fakes only; every label fix gets a test with a fixed expected string. Plain words, no DAW branding. Grid and eurythmy rules for any GUI change. Commit on development/v0.2-chord-pipeline without pushing; never commit .goal/, .handoffs/, .inbox/, device-backup/, local-test/, local-testsnap/, vendor-downloads/, research\, design/scale-audit/reports. Never open research\.

## Report
.inbox/incoming/leia-scales-text.md: commit sha, each item fixed (file:line), items not confirmed, any renames, any question for the user (as A/B/C options). Then message the parent in one line.
