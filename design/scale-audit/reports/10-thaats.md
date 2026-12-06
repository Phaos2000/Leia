# 10 Thaats (Raga group)

**Verdict:** the six thaats that are offered are correct, but four of Bhatkhande's ten are missing and the docs misstate why. The docs also misstate the ratios and their sources.

Sources: A = Wikipedia "Thaat", https://en.wikipedia.org/wiki/Thaat ; B = ragajunglism.org, https://ragajunglism.org/ragas/thaat/ ; C = swarganga.org, https://www.swarganga.org/articles/swar ; D = Stanford CCRMA, https://ccrma.stanford.edu/~arvindh/cmt/JIandPT.html ; E = Wikipedia "Shruti (music)" ; F = bolprocessor.org/raga-intonation.

## SERIOUS

1. **Four thaats are missing, and the stated reason is false.** tools\presets\BuiltinPresetGenerator.h:399-404 has 6 thaats. docs\PRESET_LIBRARY.md:247 cites "Ten thaats", and line 261 says only Bhairav was left out, because "its notes could not be checked". But A and B give the same notes for all four:
   - Bhairav: 0 1 4 5 7 8 11
   - Marwa: 0 1 4 6 7 9 11
   - Purvi: 0 1 4 6 7 8 11
   - Todi: 0 1 3 6 7 8 11

   None of them matches a mask in include\SmartHarmony.h:18-31. The closest are Marwa against Lydian (they differ only on key 1 against key 2) and Bhairav against harmonic minor (two keys differ). A tuning table cannot fix this, because a nudge must stay under 64 cents. **Fix:** add four masks (Bhairav 0x9B3, Marwa 0xAD3, Purvi 0x9D3, Todi 0x9CB) and four presets. If that is not wanted, line 261 should say plainly that Bhairav, Purvi, Marwa and Todi are missing because Leia's 12 scales cannot hold them.

2. **The doc lists the wrong ratios.** docs\PRESET_LIBRARY.md:176 says komal Ni is 16/9 (996 cents) and leaves out 45/32. The code at BuiltinPresetGenerator.h:181-182 uses 9/5 (1018 cents) for komal Ni and 45/32 (590 cents) for tivra Ma, and include\BuiltinPresets.h:2241 prints 1018. **Fix:** change the list to 16/15, 9/8, 6/5, 5/4, 4/3, 45/32, 3/2, 8/5, 5/3, 9/5, 15/8.

3. **The sourcing claim is false.** .goal\tuning-plan.md:127 claims two sources that agree: C, and E "(the ratios)". E has no 12-ratio table; it names only 256/243, 25/24 and 81/80. C does match the code. A second source, D, gives the same values except tivra Ma, which it puts at 64/45 (610 cents), 20 cents above the code's 590. **Fix:**
   - Mark the table "one source (swarganga)".
   - Mark Kalyan's tivra Ma as disputed (590 or 610 cents).
   - Remove "exact in just intonation" at tuning-plan.md:148. E says the same swara is sung differently by different artists and in different ragas. F (one source only) measured Todi at re 96-99, ga 288-290 and dha 792-795 cents. That matters if Todi is added: the 5-limit table (112, 316 and 814 cents) would be 16-26 cents off there.

## MINOR

1. docs\PC_CHORDS_GUIDE.md:179 and docs\PRESET_LIBRARY.md:182 say tuned presets "keep (approx.)". The six thaat names do not (for example "Kalyan thaat, Sa-Pa drone"). **Fix:** reword both docs.
2. The "Sa-Pa drone" name (BuiltinPresetGenerator.h:406) overstates what plays. Only the home key, and in five thaats the key just above it, plays Sa-Pa (choice0 and choice1 = "5"). Every other key plays a triad on its own root, over its own bass note, and nothing is held (latch=off). **Fix:** say "Sa-Pa on the home key" in the description.
3. The description text "Chosen chords: 5 on 1" is opaque to a raga player. **Fix:** "root and fifth (Sa-Pa) on the home key".
4. tests\test_tuning.cpp:216-225 checks only Pa (701.955) and the 64-cent limit. It does not check that each table's keys equal its scale's mask, or the thaat count against the doc. **Fix:** add both checks.

## Checked and correct

- Each of the six thaats has the right notes and Leia scale, in both A and B: Kalyan = Lydian 0 2 4 6 7 9 11; Bilaval = major; Khamaj = Mixolydian; Kafi = Dorian; Asavari = natural minor; Bhairavi = Phrygian.
- Every table key lies inside its preset's scale.
- The cents in include\BuiltinPresets.h:2240-2380 match the ratios: 112, 204, 316, 386, 498, 590, 702, 814, 884, 1018, 1088.
- The largest nudge from 12 equal steps is 18 cents (komal Ni), under the 64-cent limit.
- The masks in SmartHarmony.h:19-29 for major, Dorian, Phrygian, Lydian, Mixolydian and natural minor decode correctly.
- C and D agree on 16/15, 6/5, 5/4, 8/5, 5/3, 9/5 and 15/8.
