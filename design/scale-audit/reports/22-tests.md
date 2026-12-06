# 22 - Tests

## 1. Verdict
No wrong value found, but the tests mostly check the code against itself: 9 of 12 scales, 45 of 62 chord shapes and all thaat cents except the fifth could be wrong and every test would still pass.

## 2. SERIOUS
**S1. Nine scale masks unpinned.** D:\000 software projects\MPK225 OpenKlave\tests\test_smart_harmony.cpp lines 13-15 pin only major, natural minor, chromatic; lines 69-120 only check "notes lie inside the code's own mask". No literal check for dorian, phrygian, lydian, mixolydian, locrian, harmonic minor, melodic minor, both pentatonics, nor for the scale words (D:\000 software projects\MPK225 OpenKlave\include\PcChordRouter.h line 79; only "major"). Sources: Wikipedia "Mode (music)" + muted.io/modal-scales; Wikipedia "Melodic minor scale" + muted.io/harmonic-minor-scale, muted.io/melodic-minor-scale; Wikipedia "Pentatonic scale" + totalguitarist.com scale formulas. Fix: assert each list and its word: dorian 0,2,3,5,7,9,10; phrygian 0,1,3,5,7,8,10; lydian 0,2,4,6,7,9,11; mixolydian 0,2,4,5,7,9,10; locrian 0,1,3,5,6,8,10; harmonic minor 0,2,3,5,7,8,11; melodic minor 0,2,3,5,7,9,11; major pentatonic 0,2,4,7,9; minor pentatonic 0,3,5,7,10.

**S2. 45 chord shapes unpinned.** D:\000 software projects\MPK225 OpenKlave\tests\test_chord_engine.cpp lines 18-29 and 96-112 pin 17 shapes; lines 80-92 are self-agreement. Unpinned include maj, m, dim, aug, sus2, sus4, 7, maj7, m7, m7b5, dim7, mMaj7, 6, m6, 9, 7b9, 7#9, 13, m11, 7sus4, quartal, 5. Fix: literal table, e.g. 7 = 0,4,7,10; m7b5 = 0,3,6,10; dim7 = 0,3,6,9; mMaj7 = 0,3,7,11; quartal = 0,5,10,15.

**S3. Thaat cents unpinned except the fifth.** D:\000 software projects\MPK225 OpenKlave\tests\test_tuning.cpp lines 200-226 check only key 7 = 701.955 and "nudge < 64". The ratio table (D:\000 software projects\MPK225 OpenKlave\tools\presets\BuiltinPresetGenerator.h lines 181-182) could change silently. Sources: Wikipedia "Five-limit tuning" + kylegann.com/tuning.html (45/32 and 9/5: one source only). Fix: assert key1 111.731, key2 203.910, key3 315.641, key4 386.314, key5 498.045, key6 590.224, key8 813.686, key9 884.359, key10 1017.596, key11 1088.269, and that each thaat's tuned keys equal its scale list.

## 3. MINOR
1. Diatonic chords tested in C major only (test_smart_chord_map.cpp 107-126). Add C dorian 7ths Cm7 Dm7 Ebmaj7 F7 Gm7 Am7b5 Bbmaj7; C harmonic minor CmMaj7 Dm7b5 Ebmaj7#5 Fm7 G7 Abmaj7 Bdim7.
2. 9ths colour never tested. Expected C major: Cmaj9 Dm9 Em7 Fmaj9 G9 Am9 Bm7b5.
3. 64-cent limit: only 65 off tested. Add "0:0,4:336" rejected (64 off, rule is >=) and "0:0,4:336.1" accepted.
4. Borrowed and lead-to chords tested in C major only; the minor-key branch (SmartChordMap.h line 188) is untested.
5. Preset test (test_chords_gui.cpp 3194-3284) compares presets to their own generator; only preset 0's mask (line 3260) is literal. Pin one preset per group to its scale list.

## 4. Checked and correct
- All 12 masks, SmartHarmony.h lines 18-31, match the S1 lists.
- All 62 shapes, ChordEngine.h lines 37-100.
- Rast, Bayati, Saba cents strings pinned literally.
- .scl reader cents and .kbm frequencies pinned against independent values.
