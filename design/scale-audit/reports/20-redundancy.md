# 20 Redundancy and duplicates

**Verdict:** two presets are exact or near copies the "too similar" check cannot see; Phrygian dominant is faked by six presets; seven common scales are missing while 7 of the 11 scales share one note set.

## SERIOUS

**S1. Saba (approx.) sounds exactly like Bayati (approx.), in Leia and in the synth.** In `tools\presets\BuiltinPresetGenerator.h:371-377` both presets use the same chords (minor triads, close, in key, bass). Bayati's table is `0:0,2:150,3:300,5:500,7:700,8:800,10:1000` and Saba's is `0:0,2:150,3:300,4:400,7:700,8:800,10:1000`. A key missing from a table plays 100 cents per step (`include\Tuning.h:36`, 375-389). Both tables therefore write the same .scl: 0 100 150 300 400 500 600 700 800 900 1000 1100. Saba's 4:400 entry moves nothing. It sits on key 4, which no in-key minor chord ever plays. `docs\PRESET_LIBRARY.md:140` says Bayati and Saba "tune them differently", and that is false. The code fault is in `generate()` at lines 680-682: it compares the tuningkeys text, not the cents that actually sound. Saba's 4th is a G flat over a home note of D (MaqamWorld, Maqam Saba: Jins Hijaz on the 3rd degree, F G♭ A B♭, https://www.maqamworld.com/en/maqam/saba.php; Wikipedia, Saba (music): the Saba tetrachord is "noticeably less than a perfect fourth", https://en.wikipedia.org/wiki/Saba_(music)).
*Fix:* compare the cents of all 12 keys. Drop any entry that equals 100×k, or refuse it in parseTuningKeys. Then merge Saba into Bayati with "Also: Saba". The other option is a Saba scale (0,2,3,4,7,8,10, mask 0x59D) so that its chords play key 4.

**S2. Phrygian dominant is missing, and six presets fake it with Phrygian plus a chosen major home chord.** The six are Hijaz (with its Freygish line), Byzantine chromatic, Phrygian dominant 7ths, Flamenco 7b9, and Andalusian cadence ×2 (lines 359, 365, 388-394). The scale is 0,1,4,5,7,8,10 (Wikipedia, Phrygian dominant scale, https://en.wikipedia.org/wiki/Phrygian_dominant_scale; pianoscales.org, Spanish Gypsy, https://www.pianoscales.org/spanish-gypsy.html, which also gives the name Freygish). It is the same notes as harmonic minor starting from its 5th, but setting KEY cannot get it, because the home chord would change. Because the presets use Phrygian, the chords on ♭III and ♭VI sound semitone 3, which Hijaz and Freygish do not have. `PRESET_LIBRARY.md:156` already says that Byzantine chromatic and Phrygian dominant 7ths "play" the same thing, yet both are kept.
*Fix:* add the scale with mask 0x5B3. Move Hijaz, Byzantine chromatic and Phrygian dominant 7ths onto it, and merge Byzantine chromatic into Phrygian dominant 7ths. The Andalusian cadence uses ♭III major, so Phrygian with a major I is right for it (one source only: Wikipedia, Andalusian cadence).

**S3. Pelog-like fifths (approx.) is Organum fifths, Phrygian with the fifth played an octave higher.** The two preset texts (`include\BuiltinPresets.h:1774`, 2423) differ only in `voicing=wide` against `close`. For a two-note chord, Wide only lifts the upper note an octave (`include\VoicingPlanner.h:355-357`), so all 12 keys play the same pitch classes. Rule 1 counts all 12 keys as different, and rule 2 needs the same voicing, so the check misses the pair.
*Fix:* merge it with "Also: Gamelan". In `similarity()`, for chords of two notes, compare the pitch classes on each key whatever the voicing.

**S4. Important scales are missing while near-duplicates fill the list.** `include\SmartHarmony.h:11-31` has 7 modes of one note set (Locrian is used by no preset), two pentatonics that share one note set, and one mode each of harmonic minor and melodic minor. The missing scales, as sounding notes with masks, are below. Sources are Wikipedia, List of musical scales and modes (https://en.wikipedia.org/wiki/List_of_musical_scales_and_modes) and the pianoscales.org page named after each scale; harmonic major is from ianring.com/musictheory/scales/2485 instead.

| Scale | Sounding notes (0 = home) | Mask |
|---|---|---|
| Whole tone | 0,2,4,6,8,10 | 0x555 |
| Diminished, whole-half | 0,2,3,5,6,8,9,11 | 0xB6D |
| Blues | 0,3,5,6,7,10 | 0x4E9 |
| Harmonic major | 0,2,4,5,7,8,11 | 0x9B5 |
| Hungarian minor | 0,2,3,6,7,8,11 | 0x9CD |
| Double harmonic | 0,1,4,5,7,8,11 | 0x9B3 |
| Ukrainian Dorian | 0,2,3,6,7,9,10 | 0x6CD |

Ukrainian Dorian is the Mi sheberakh mode, which is now faked with Dorian plus two chosen chords (line 383).
*Fix:* add the missing scales to ScaleMode, kScaleWords and kScaleLongNames.

## MINOR

1. **Pairs that differ only in BASS** (rule 1 sees the extra bass note as a different note on every key):
   - Bossa major, Dorian, minor and melodic minor 9ths against the Jazz rootless 9ths presets
   - Dorian 9ths, wide (Melancholy) against Dorian 9ths, wide, bass (Dream pop)
   - Minor triads, wide against Celtic minor triads, wide
   - Chant, Mixolydian triads against Highlife, Mixolydian triads
   - Andalusian cadence, triads against Hijaz

   *Fix:* also compare with the bass note removed.
2. **Slendro-like, white keys** is Slendro-like, drop 2&4 with layout=degrees and nothing else changed (lines 411-414).
3. **Amen cadence, drop 2&4** (line 341) is Hymn, major in another voicing. It has no chosen chord and no LEAD TO for IV–I, so the name promises more than it plays.
4. **"minor" means two scales in one group.** It is natural minor in "Hymn, minor, close" (line 337) but harmonic minor in "Chorale 7ths, minor, close" (line 345). *Fix:* rename the second "Chorale 7ths, harmonic minor".
5. **Yo is the major pentatonic from its 5th note** (0,2,5,7,9, one source only: Wikipedia list), but it is played on 7-note Dorian (line 423). Tizita and Slendro share the same major pentatonic and differ only in BASS and the home chord.

## Checked and correct
- All 11 masks in kScaleMasks match their comments bit by bit.
- The names in kScaleWords and kScaleLongNames line up 12 for 12.
- There are 129 presets and no name is used twice. The 9 merges listed in PRESET_LIBRARY.md:144-151 match the "merges" markers. The Celtic one at line 430 is marked "merge", so a search for "merges" misses it.
- Rast's 350 and 1050 are real nudges on scale keys, so Rast is rightly kept apart from Hymn, major, close.
- The six thaat tables put their entries on scale keys only, and all six differ.
- Japanese In (Phrygian) and Hirajoshi (minor) use the same seven notes from different home notes. Their home notes and chosen chords differ, so they are not duplicates.
