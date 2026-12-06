# Scale audit findings (M98, 2026-11-29)

25 auditors, reports in D:\000 software projects\MPK225 OpenKlave\design\scale-audit\reports\ (01-25). This file merges duplicates; the number in brackets is the report(s) that found it. Nothing has been fixed.

## What is right (checked, no need to re-check)
- The 12 scale masks, their names and the order of every table agree (01, 02).
- SMART builds the right triad and seventh on every step of all nine 7-note scales (03).
- LEAD TO picks the right lead chords (V7, V7b9 into minor, tritone substitute, diminished 7th below) (06).
- No key is ever silent (05). No muddy voicing at the middle octave in the ten presets heard (24).
- Tuning arithmetic is right; every nudge is far inside 64 cents (largest 17.6) (11). Ethiopian Tizita is fine (16). Flamenco as Phrygian with a major home chord is right (15). The six thaats offered are the right note sets (10). The .scl/.kbm reader is sound at its core (18).

## 1. Note names and chord labels (shown text only; sound unchanged)
- One fixed list of note names (include\SmartChordDisplay.h 13-15): 67 of 132 key-and-scale pairs show wrong letters; E major shows Ab and Eb; chord names "E7/Ab", "Abdim7" (should be G#dim7), "Ebdim7" (D#dim7). Fix: spell each note by its scale step, one letter per step (07, 03, 06).
- Locrian: its own major chord on the flat 5th is called "#IV (raised fourth)" and listed as Chromatic; should be bV in the Main group (ChordFunctionLabel.h 64-65, 112, 145-151) (07, 03, 06).
- The key's own dominant G7 in C is called "V7/I, secondary dominant"; locked in by a test (test_pc_chord_router.cpp 758; ChordFunctionLabel.h 163-191) (06, 04).
- LEAD TO offers targets theory cannot lead into: diminished, augmented, sus and quartal chords (ChordsGui.h 1810, SmartChordMap.h 245) (06).
- SCALE Chromatic: B major called "leading-tone chord", E major "mediant" (ChordFunctionLabel.h 116) (04).
- "Chromatic" names four things (a SCALE, a RANGE value, a list group, the ALL KEYS file word); with SCALE Chromatic, RANGE, LEAD TO and KEYS do nothing but stay live (04).

## 2. Missing scales (sound changes; engine work: new masks, names, file words, tests)
- Phrygian dominant 0 1 4 5 7 8 10: six presets fake it as Phrygian plus a major home chord, so keys 3 and 8 sound the minor 3rd that Hijaz, Freygish and Byzantine chromatic lack; Hijaz also lacks range=in-key, so white keys D, E, A, B play chords outside Hijaz (08, 14, 15, 20, 23, 24, 02). BUT keep plain Phrygian for the four Flamenco presets: the Andalusian cadence needs G major (15).
- Ukrainian Dorian 0 2 3 6 7 9 10 for Mi sheberakh (14).
- Real five-note masks for the Japan presets: In 0x1A3, Yo 0x2A5, Hirajoshi 0x18D; today all three play seven notes and choose chords outside the scale (13, 21).
- Slendro: 0 2 5 7 10 fits within 45-57 cents; today's major pentatonic is off by 74-94 cents, beyond any tuning table (12).
- Four thaats missing: Bhairav 0x9B3, Marwa 0xAD3, Purvi 0x9D3, Todi 0x9CB; the doc gives the wrong reason (10).
- Also missing and common: whole tone, diminished, blues, harmonic major, Hungarian minor, double harmonic (20). Locrian is used by no preset (20).

## 3. Presets that are duplicates or play the wrong thing
- Saba plays and saves exactly like Bayati; its lowered 4th never sounds (08, 20, 23). Fix: chords that use key 4, or cut it.
- Pelog-like fifths = Organum fifths Phrygian an octave up, and plays key 2, in neither scale (20, 12).
- Ison-like fifths has no held note; an ison is one drone on the home note (15, 23).
- Byzantine chromatic: wrong 3rd on all chords but home, and a 7th neither chromatic mode has (15, 23).
- Gamelan quartal shimmer: three of four notes outside its scale (12, 21). Quartal organum is not two-voice organum (17). Chant triads carry an organum sentence (17).
- Freygish/Hijaz (klezmer) plain Phrygian; Magen avot's G major has no source, should be natural minor (14).
- Minor pentatonic 9ths: only one ninth chord (17, 04, 21). Tritone-sub presets: D7/F# is not a tritone sub (17, 21). "Phrygian dominant 7ths" plays plain Phrygian (02).
- Raga thaats: no drone; only home plays Sa-Pa, other keys Western triads (23).

## 4. False or misleading text (HELP, docs, preset descriptions)
- HELP (HelpText.h 156, 159) and PC_CHORDS_GUIDE.md 112: "every scale has seven notes"; false for pentatonics (5) and Chromatic (12) (01, 02, 25).
- "Maqam is melody with quarter tones" on Nahawand and Kurd, which have none; same for Hijaz (08, 21, 23).
- "Which then plays it exactly" and "the tuning table carries them for the synth": false, see section 5 (19).
- Chosen-chord text names the bass note as root: D7/F# reads "7 on #4" (generator 119-132) (17, 21).
- "Moved onto the X scale": only the root moves (21). Colour words describe the EXTENSIONS setting, not what plays (21). Melancholy "spread", Hymn "close" contradict their voicings (17, 21).
- Preset names like "Major 9ths" read as chord types (02). Melodic minor is the jazz form both ways, nowhere said (02).
- "(approx.)" is uneven: missing on the thaats and two gamelan presets, present on exact Kurd and Nahawand (23).
- Doc errors: komal Ni 16/9 in PRESET_LIBRARY 176 but code plays 9/5 (10, 11); ratio list 176-177 wrong (19); tuning-plan claims two sources it does not have, "exact" (10, 11); Ethiopian and thaat docs give wrong reasons (16, 10); PRESET_LIBRARY 140 and 160 false (08, 14).

## 5. Tuning
- Leia sends no retuning. The only path is SAVE .SCL + .kbm. The .scl always starts at 0 cents and Renoise reads the .scl only, with no key setting, so the tuning lands on the wrong notes unless KEY is C. Fix: also write a .scl rotated to start on C, or reword (19).
- A tuning table stays on after a SCALE change, unannounced; SAVE .SCL still names the old preset (25). Stale .kbm after a KEY change (19).
- Thaat tuning: 40/27 fifths of 680 cents in their own in-key triads; fix komal Ni 16/9 and Dha 27/16 or say so; one 5-limit set is not "the" thaat tuning (11, 10, 23).
- Bayati's 2nd at 150 cents is not supported by its sources (about 140) (09).
- .scl reader refuses "701.955c", "5/4!x"; a bad .kbm beside a good .scl cancels the load (18).

## 6. Behaviour bugs
- WHITE KEYS on a 5-note scale: black keys play out of order between their white neighbours (SmartChordMap.h 353-355) (04).
- "In key + chromatic": in 7 of 12 scales some keys play a diminished 7th leading nowhere (05). The keyboard's BOR range allows up to 4 off-scale notes, not 2 as written (05).
- A preset with an unknown or missing scale word keeps the old scale; "aeolian", "natural-minor" refused (25). "tonic=eb" lowercase refused silently (25).

## 7. Tests
- Only 3 of 12 scales, 17 of 62 chord shapes and one thaat cents value are checked against fixed correct lists; the rest only check the code agrees with itself (22). The Saba test compares text, not pitches (08).

## Note
- During report 16, the web reader saved a 3.1 MB thesis PDF (pergamos.lib.uoa.gr) into this session's temporary tool folder by itself. It was not opened and is not in the project.

## Suggested order of work
1. Text and labels (sections 1, 4): no sound changes, lowest risk.
2. Tests first for what follows (section 7), so fixes are checked against fixed correct lists.
3. New scales (section 2) and preset fixes that need them (section 3).
4. Tuning (section 5) and behaviour bugs (section 6).
5. A second audit round on the fixed result (M131).
