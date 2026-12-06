# 17 - Other groups (Jazz, Planing, Gospel, Bossa, Melancholy, Dream pop, Hymn & chant, Celtic, Highlife)

## 1. Verdict
The scales fit their styles, but six descriptions or preset names make false claims, and the chosen-chord wording names the wrong chord.

## 2. SERIOUS
**S1. The chosen-chord text names the wrong root.** tools\presets\BuiltinPresetGenerator.h lines 119-132 name the bass key, not the chord root. "6:7:8" is D7 with F# in the bass, but the text says "7 on #4 over its 3rd" (which reads as F#7/A#). "4:7:8" is C7/E, but the text says "7 on 3" (E7/G#). Affected: include\BuiltinPresets.h lines 241, 768, 991, 1713 and 2093 (Klezmer). Evidence: the code (rootOffset = root - bass, SmartChordMap.h line 54); Wikipedia "Secondary chord" (V/V = D7, V/IV = C7). Fix: name step(bass + offset), e.g. "7 on 2 over its 3rd".

**S2. The "tritone subs" presets have only one tritone sub.** Generator lines 247, 249 and 293. Db7 (1:7:0) is a tritone sub for G7. D7/F# (6:7:8) is the dominant of V, not a tritone sub. Sources: Wikipedia "Tritone substitution"; Wikipedia "Secondary chord". Fix: change the second choice to Ab7 ("8:7:0", the tritone sub of D7), or rename the presets.

**S3. Chant Dorian, Phrygian, Lydian and Mixolydian triads (lines 349-351) carry the organum sentence** ("parallel fifths and fourths"), but they play triads over a bass. Plainchant has one melody line and no chords: Wikipedia "Plainsong"; Britannica "Plainchant". Fix: give them their own sentence ("modal triads to accompany chant").

**S4. "Quartal organum" (lines 352-355) is not organum.** It stacks 0,5,10,15, which sounds a minor 7th (10) and a minor 10th (15). Organum is two voices in parallel 4ths or 5ths, doubled at the octave: Wikipedia "Organum"; Norton "Early Organum" (nerd.wwnorton.com). Snap moves only the root, so in C Phrygian the key Db plays Db Gb B E (three notes outside the mode). Fix: use {0,5,12}, or rename the preset "Quartal stacks".

**S5. "Minor pentatonic 9ths, voice-led" (lines 304-305; BuiltinPresets.h line 1292) plays no ninth chords.** In 0,3,5,7,10, no root has both a third and a 9th inside the scale, so diatonicType (SmartChordMap.h line 151) falls back to 7ths and triads. Evidence: the scale mask and the code. Fix: cut or rename.

**S6. Melancholy promises "spread voicings" (line 199), but 5 of its presets are voice-led** (BuiltinPresets.h lines 1052, 1092, 1132, 1232, 1292). Voice-led means the smallest movement and span (VoicingPlanner.h lines 110-111). Fix: reword, or set those presets to open or wide.

## 3. MINOR
- **M1.** Line 341: "Amen cadence, drop 2&4" contradicts the Hymn sentence "close parts", and nothing in its settings makes the IV-I cadence. Fix: close voicing, or drop "Amen" from the name.
- **M2.** "Hymn, minor" uses natural minor, so the dominant is minor v. "Chorale, harmonic minor" gives an augmented chord on step 3 (Eb G B), where chorales prefer a major III. Sources: pressbooks.pub "Review: Diatonic Triads in Minor"; musictheory.net lesson 50. Fix: use harmonic minor for V only.
- **M3.** Line 213: the Celtic sentence says "drone fifths", but all 4 Celtic presets are triads (the fifths presets were merged into Hymn). Moving fifths are not a drone, which is a held note: Wikipedia "Drone (music)". Fix: "modal triads".
- **M4.** Highlife "bright major triads and sevenths" has one source only (African Music journal, journal.ru.ac.za article 2003/1078: I and V7). I found no source for "Highlife, Mixolydian". Fix: mark the claim as unsourced, or cut it.
- **M5.** Organum fifths with snap: a fixed fifth on B in D Dorian gives B-F#, outside the mode. Medieval practice adjusted the tritone cases: Wikipedia "Organum"; Norton "Early Organum".

## 4. Checked and correct
- Scale masks, SmartHarmony.h lines 18-31.
- Jazz lead-ins: A7b9 to ii, C9 to IV, E7b9 to vi.
- Backdoor Fm7-Bb7-C (Wikipedia "Backdoor progression").
- Gospel C#dim7 to ii, C7/E to IV, D9 to V. Chorale D7 and D7/F# (the music is right; S1 is about the wording).
- Planing: Wikipedia "Parallel harmony"; Wikipedia "So What chord".
- Bossa: extended chords over a low bass (Wikipedia "Bossa nova"; jazzstandards.com).
- Dream pop: the claim is about sound texture only (Wikipedia "Dream pop"; Sound On Sound 1989).
- Melancholy: every scale has a minor third.
- Celtic modes Ionian, Dorian, Mixolydian, Aeolian (Wikipedia "Irish traditional music"; trillian.mit.edu/~jc/doc/abc/Modes.html).
