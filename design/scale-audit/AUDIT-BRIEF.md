# Scale audit brief (M98, 2026-11-29)

You are one of 25 adversarial auditors of the scales in Leia, a Windows tray app that turns MIDI keys into chords. The user asked for "a massive 25 agent attack and review. very thorough and adversarial." Your job is to find what is wrong, not to praise. Assume nothing is right until you have checked it yourself.

## Rules
- Read only. Do not edit, create, move or delete any project file, except your one report file (below). Do not run Leia or any .exe, do not build, do not send MIDI.
- Never open or quote anything under D:\000 software projects\MPK225 OpenKlave\research\.
- Web: read pages only (WebSearch, WebFetch). No downloads. No lyrics, no copied tab.
- Every claim about a tradition, scale or tuning needs two independent sources (name and URL, or book and page). If you only have one, say "one source only". Never guess intervals or cents.
- Plain words, no jargon or codenames. Use cents and semitone numbers (0 = home note) so findings can be checked.

## What to read (start here, then follow what your angle needs)
- D:\000 software projects\MPK225 OpenKlave\include\SmartHarmony.h: ScaleMode (line 11) and kScaleMasks (line 18), the 12 scales as bit masks (bit 0 = home note).
- D:\000 software projects\MPK225 OpenKlave\include\SmartChordDisplay.h: kScaleLongNames (line 50).
- D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h: kScaleWords (line 79), how notes are routed and retuned.
- D:\000 software projects\MPK225 OpenKlave\include\SmartChordMap.h: how SMART builds chords from a scale (kScaleMasks at lines 188 and 339).
- D:\000 software projects\MPK225 OpenKlave\include\Tuning.h: tuning tables, .scl and .kbm reading and writing.
- D:\000 software projects\MPK225 OpenKlave\tools\presets\BuiltinPresetGenerator.h: every built-in preset, its scale, its description text, its tuning table (justKeys at line 178, maqam tables near line 368, thaats near line 398, gamelan, Japan, klezmer, Ethiopian and others).
- D:\000 software projects\MPK225 OpenKlave\include\BuiltinPresets.h (generated presets), include\ChordPresets.h, include\PresetMenu.h, include\HelpText.h.
- D:\000 software projects\MPK225 OpenKlave\docs\PRESET_LIBRARY.md, docs\PC_CHORDS_GUIDE.md.
- D:\000 software projects\MPK225 OpenKlave\.goal\tuning-plan.md (the sources the tuning tables claim, sections 6 and 7).
- Tests: D:\000 software projects\MPK225 OpenKlave\tests\test_smart_harmony.cpp, tests\test_tuning.cpp, and any preset tests.
- Background: D:\000 software projects\TECH-WIKI\INDEX.md (look for scale, tuning, maqam, raga, gamelan notes).

## Already decided (do not reopen)
- No song names in presets. 16 preset groups, one per tradition. No TUNING on/off switch. No plugin work before v1.
- Leia has 12 keys per octave; a tuning table may nudge a key by less than 64 cents. Quarter tones are carried by tuning tables, not new keys.

## Report
Write your report to D:\000 software projects\MPK225 OpenKlave\design\scale-audit\reports\<NN>-<angle>.md (NN and angle given in your task), under 500 words:
1. Verdict in one line.
2. SERIOUS: wrong notes, wrong cents, wrong names, false claims, things a player of that tradition would call wrong, code bugs. Each: file and line, what is wrong, the evidence (two sources), the concrete fix.
3. MINOR: at most five, same form.
4. What you checked and found correct (one line each, so others need not re-check).
Then reply to the parent with only: the verdict line and the number of SERIOUS and MINOR findings, plus each SERIOUS finding in one line.
