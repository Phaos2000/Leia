# 11 Just intonation (kRatio, justKeys, thaat tables)

**Verdict:** The arithmetic is right and every nudge is far inside 64 cents, but the docs and the code disagree on komal Ni, the in-key triads carry 680-cent fifths, and "the thaat's notes in just intonation" overstates one 5-limit pick as the Hindustani answer.

## SERIOUS

1. **Komal Ni: docs say 16/9, code plays 9/5.** In D:\000 software projects\MPK225 OpenKlave\docs\PRESET_LIBRARY.md line 176 the list is "...16/9, 15/8 and 16/15". BuiltinPresetGenerator.h line 182 has `9.0 / 5`, and the generated Khamaj and Kafi descriptions in include\BuiltinPresets.h (lines 2289 and 2313) print 1018 cents. 16/9 would be 996.09. Both ratios are 22-shruti entries: Kshobhini 16/9 (996) and Tivra 9/5 (1017), per https://en.bharatpedia.org/wiki/Shruti_(music) and https://ccrma.stanford.edu/~arvindh/cmt/JIandPT.html. **Fix:** use 16/9 for komal Ni (it also fixes the Ni fifth in finding 2), or correct the doc to 9/5. Either way, pin the result with a test.

2. **680-cent fifths in the presets' own chords.** These presets are range=in-key with triads, so every scale key plays its scale triad. With this table:
   - Re to Dha is 5/3 ÷ 9/8 = 40/27 = 680.45 cents (22 cents narrow) in Kalyan, Bilaval, Khamaj and Kafi.
   - Komal Ni to upper Ma is 8/3 ÷ 9/5 = 40/27 in Khamaj, Kafi, Asavari and Bhairavi.

   Both sources name this flaw. https://en.wikipedia.org/wiki/Five-limit_tuning says the scale has "two impure fifths (e.g., D to A is 40/27)". https://bolprocessor.org/just-intonation-framework/ calls 40/27 "the wolf fifth". Over a pure Sa-Pa drone the narrow fifth beats audibly. **Fix:** set komal Ni to 16/9 (Ni to Ma becomes 3/2). For Re to Dha, either use Dha 27/16 (905.87, the Ugra shruti; Ma to Dha then becomes 81/64) or say in the description that the Re chord's fifth is 22 cents narrow.

3. **One fixed table is presented as the thaat's tuning.** The tRaga text (line 210) and D:\000 software projects\MPK225 OpenKlave\.goal\tuning-plan.md section 7 ("exact in just intonation") present it that way. The plan's own source says a swar's place is "context-sensitive, not rigid" (https://www.swarganga.org/articles/swar). Bernard Bel's measurements of Todi (https://bolprocessor.org/raga-intonation) put komal Re at 89 to 99 cents, komal Ga at 288 to 294 and komal Dha at 792. Those are the Pythagorean 256/243 (90.22), 32/27 (294.13) and 128/81 (792.18), about 20 cents below Leia's 16/15 (111.73), 6/5 (315.64) and 8/5 (813.69). Bhairavi has the same three flat notes, but I found no measurements for Bhairavi itself (no source). **Fix:** reword to "one common 5-limit reading (swarganga.org); performers place komal and tivra notes by raga". Drop "exact".

## MINOR

1. tests\test_tuning.cpp lines 221 to 223 check only Pa (701.955) and the 64-cent limit, which is how finding 1 went unnoticed. **Fix:** compare each thaat's full tuningkeys= text.
2. tuning-plan.md line 127 cites Wikipedia "Shruti (music)" for "the ratios". As read, that page lists no 12-note set. Bharatpedia carries the 22-shruti table, but it mirrors Wikipedia, so it is not an independent source. **Fix:** cite swarganga.org plus Bel, or Konar (arXiv 1910.06375).
3. Tivra Ma 45/32 (590.22) is the Rakta shruti, and Bel's Todi model gives Ma at 590. 64/45 (609.78) is not in the 22-shruti table; 729/512 (611.73, Sandipani) is. No source gives Kalyan's Ma. Keep 45/32, and note that Ma is often placed higher.

## Checked and correct

- Cents I computed myself (1200·log2): 0, 111.731, 203.910, 315.641, 386.314, 498.045, 590.224, 701.955, 813.686, 884.359, 1017.596, 1088.269.
- Largest nudge from equal steps: 17.60 cents (key 10). The others are 11.73, 3.91, 15.64, 13.69, 1.96, 9.78, 1.96, 13.69, 15.64 and 11.73, all under 64 (Tuning.h line 31).
- justKeys output matches the generated descriptions (for example Kalyan: 0 204 386 590 702 884 1088).
- The Sa-Pa drone fifth is pure, 701.955 cents.
- Each thaat uses the right keys for its scale name: Bhairavi = phrygian, Asavari = minor, and so on.
- All 12 ratios are entries in the 22-shruti table. 16/15 (Ranjani) and 256/243 (Dayavati) are both valid komal Re shrutis.
