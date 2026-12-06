# Preset and scale audit (Q204, M95, M96, M97)

Report only: nothing in the code is changed until the user approves. Audited 2026-11-29 from
D:\000 software projects\MPK225 OpenKlave\include\BuiltinPresets.h (253 presets, 17 groups) and the
generator D:\000 software projects\MPK225 OpenKlave\tools\presets\BuiltinPresetGenerator.h.

## 1. Summary

| | Now | Proposed |
|---|---|---|
| Presets | 253 | 127 |
| Groups | 17, from 1 to 85 presets each | 10, from 8 to 15 presets each |
| Names with old words (lush, smooth, open, Sad) | 120 | 0 |
| Song presets from M97 | 0 | 0: no song reached two independent sources |
| Held-out 6 | waiting | none added (reasons in section 6) |

Why so many cuts: Jazz, Gospel, Melancholy and Dream pop are mostly a full grid of scale x extensions
x voicing (x bass). Any player gets those by setting three boxes, so a list of every combination adds
scrolling, not choice. The proposal keeps, per group, the combinations that carry the group's sound,
plus every preset that does something the boxes alone cannot (chosen chords, LEAD TO moves, drones,
FREE planing).

## 2. Scales

**The 12 in SCALE now.** No two are the same. Major and minor pentatonic share their notes but put
home on a different note, so both stay. Locrian is used by no preset; that is fine (it is rarely a
home key), nothing proposed.

**One word used twice.** "Chromatic" is both a scale and the RANGE "In key + chromatic" (Q191 = B).
Both are the standard words, so no rename is proposed; HELP > Chords gets one line: "The scale
Chromatic makes every key a scale key; the range In key + chromatic adds chords from outside the
scale."

**Planned scales (M75 job 1, D:\000 software projects\MPK225 OpenKlave\.goal\m75\BUILD_SPEC.md).**
Repeats to avoid when they are built:

| Same notes, same home | List once as |
|---|---|
| Whole tone = Messiaen mode 1 | Whole tone (Messiaen 1) |
| Half-whole diminished = Messiaen mode 2 | Diminished, half-whole (Messiaen 2) |
| Phrygian dominant = harmonic minor mode 5 = Hijaz, Freygish, Spanish Phrygian on a piano | Phrygian dominant |
| Lydian dominant = melodic minor mode 4 | Lydian dominant |
| Double harmonic = Byzantine "hard chromatic" = Hijaz Kar on a piano | Double harmonic |

Whole-half diminished has the same notes as half-whole but a different home, so it is a separate
entry (as the modes of one scale are). Messiaen modes 3 to 7 have 9, 8, 6, 8 and 10 notes; chords
built on them are dense. They are the least useful for a chord keyboard; proposed: list them last,
after every other scale.

Three planned scales make existing presets exact instead of "(approx.)":
- Phrygian dominant: Hijaz, Freygish, Byzantine chromatic, both Andalusian cadences, Phrygian dominant
  7ths, Flamenco 7b9 (today Phrygian with a major or dominant home chord chosen, as M75 job 2 noted).
- Ukrainian Dorian (harmonic minor mode 4, steps 1 2 b3 #4 5 6 b7): Mi sheberakh.
- If In (1 b2 4 5 b6), Yo (1 2 4 5 6) and Hirajoshi (1 2 b3 5 b6) are added as five-note scales,
  the three Japanese presets play their real scales. They are not in BUILD_SPEC.md; proposed as an
  addition there.

## 3. Repeats the current check misses

The "too similar" rule compares the notes of all 12 keys from C4 to B4. A preset with RANGE In key and
one with In key + chromatic play the same chord on every scale key and differ only on the 5 keys
outside the scale, so the rule (fewer than 3 keys differ) never sees them. To a player who stays in the
scale they are the same preset. Found by reading the settings; not yet measured:

| Dream pop (In key) | Same on the scale keys as |
|---|---|
| Lydian 9ths, drop 2&4 | Jazz: Lydian 9ths, open |
| Lydian 11&13, drop 2&4 | Jazz: Lydian lush, open |
| Mixolydian 9ths, drop 2&4 | Jazz: Mixolydian 9ths, open |
| Mixolydian 9ths, drop 2&4, bass | Gospel Mixolydian 9ths, open |
| Mixolydian 11&13, drop 2&4, bass | Gospel Mixolydian lush, open |
| Major 11&13, drop 2&4, bass | Gospel major lush, open |
| Major 11&13, wide, bass | Sunday six-nine, wide |
| Dorian 9ths, drop 2&4, bass | Gospel Dorian 9ths, open |
| Dorian 11&13, drop 2&4, bass | Gospel Dorian lush, open |
| (Chant) Chant, Dorian triads | Hymn, Dorian, close |

Proposed: a third rule in similarity(): two presets that differ only in RANGE and send the same notes
on every scale key are a repeat. Every pair above is resolved in section 5 (one side cut, or both where neither was kept).

## 4. Names that say the wrong thing

- **Gospel "... smooth" (12 presets).** BASS is on in all of them, and with BASS on voice leading plays
  close (docs\PRESET_LIBRARY.md, "Engine limits"). They play close chords. Kept ones are renamed
  "close" and their setting is written as close too.
- **Sunday six-nine, wide.** Its settings choose no 6/9 chord; it plays 11th and 13th chords.
  Proposed: keep the name and make it true by choosing 6/9 on step 1 (the chord exists in
  include\ChordEngine.h).
- **"Sad pentatonic ..."** uses the minor pentatonic scale; the app also has major pentatonic. Renamed
  "Minor pentatonic ...".
- **Phrygian 9ths** (Melancholy, 3 presets): the home chord comes out m7b9, which is harsh rather than
  sad. Cut.
- **Minor pentatonic 7ths and 9ths** (Melancholy): a five-note scale has no full 7th or 9th on every
  step, so these chords may borrow notes from outside the scale. Not yet checked; the kept two
  (section 5.5) are to be listened to and measured before the change is built.

## 5. Groups: keep, rename, cut

Name form everywhere (extends the Dream pop form of Q209): scale, extensions, voicing, then ", bass".
Old words become: lush -> 11&13, open -> drop 2&4, smooth -> voice-led (short form of "Voice
leading", needed for the 32-letter limit: "Harmonic minor 9ths, voice leading" is 34), smooth with
BASS on -> close. The "Sad" prefix is dropped: the group heading already says Melancholy and the mood
tag already says sad. Group-word prefixes that name a style (Gospel, Bossa, Celtic, Highlife) stay.
Every proposed name is unique and at most 32 letters (the longest, "Gospel Mixolydian 9ths, drop
2&4" and "Slendro-like, drop 2&4 (approx.)", are exactly 32).

A settings file that names a cut or renamed preset loads its nearest kept preset (same scale and
extensions), through the old-name table kBuiltinOldNames that Q209 added.

### 5.1 Jazz: 85 -> 15

Kept rule: one rootless 9ths voicing per scale (the standard left-hand jazz piano voicing), a second
voicing for five of the six scales, and the four LEAD TO / substitution presets.

| Kept as | Was |
|---|---|
| Major 9ths, rootless | same |
| Major 11&13, drop 2 | Major lush, drop 2 |
| Dorian 9ths, rootless | same |
| Dorian 11&13, drop 2&4 | Dorian lush, open |
| Mixolydian 9ths, rootless | same |
| Mixolydian 11&13, voice-led | Mixolydian lush, smooth |
| Lydian 9ths, drop 2&4 | Lydian 9ths, open |
| Lydian 11&13, rootless | Lydian lush, rootless |
| Melodic minor 9ths, rootless | same |
| Melodic minor 11&13, drop 2 | Melodic minor lush, drop 2 |
| Minor 9ths, rootless | same |
| Backdoor and tritone subs | same |
| ii-V to ii, rootless | same |
| Lead to IV, 9ths, drop 2 | same |
| Lead to vi, minor turn | same |

Cut (49): the other 37 grid presets of the six scales in 9ths and lush, and all 12 in 7ths.

### 5.2 Planing (new group, the FREE presets from Jazz): 21 -> 12

One chord shape moved to every key (Debussy, modal jazz). These cannot be set from SCALE, so they get
their own heading.

| Kept as | Was |
|---|---|
| Parallel maj7, voice-led | Parallel maj7, smooth |
| Parallel maj9, drop 2&4 | Parallel maj9, open |
| Parallel maj9#11, wide | same |
| Parallel m7, drop 2 | same |
| Parallel m9, voice-led | Parallel m9, smooth |
| Parallel m11, drop 2&4 | Parallel m11, open |
| Parallel 9, rootless | same |
| Parallel 7#9, close | same |
| Parallel 9sus4, drop 2&4 | Parallel 9sus4, open |
| Parallel 13sus4, rootless | same |
| Parallel six-nine, drop 2&4 | Parallel six-nine, open |
| Parallel quartal, drop 2&4 | Parallel quartal, open |

Cut (9): maj13 drop 2, m13 rootless, 7#11 drop 2, 7b9 drop 2, 7#9b13 rootless, 7b9sus4 drop 2,
minor six-nine drop 2, six-nine #11 wide, quartal close.

### 5.3 Gospel: 33 -> 13

| Kept as | Was |
|---|---|
| Gospel major 7ths, close | Gospel major 7ths, smooth |
| Gospel major 9ths, drop 2&4 | Gospel major 9ths, open |
| Gospel major 9ths, drop 2 | same |
| Gospel major 11&13, drop 2&4 | Gospel major lush, open |
| Gospel Mixolydian 9ths, drop 2&4 | Gospel Mixolydian 9ths, open |
| Gospel minor 9ths, drop 2&4 | Gospel minor 9ths, open |
| Gospel minor 9ths, wide | same |
| Gospel Dorian 9ths, drop 2&4 | Gospel Dorian 9ths, open |
| Gospel Dorian 11&13, drop 2&4 | Gospel Dorian lush, open |
| Gospel passing dim to ii | same |
| Gospel walk-up to IV | same |
| Gospel 2-5-1 to V | same |
| Sunday six-nine, wide | same name, 6/9 chosen on step 1 (section 4) |

Cut (20): the other 11 "smooth" ones (they play close); major 7ths open; Mixolydian, minor and Dorian
7ths open; Mixolydian and minor lush open; Mixolydian, minor and Dorian 9ths drop 2.

### 5.4 Bossa: 9 -> 9

Each is the Jazz rootless voicing with BASS on, the bossa nova piano and guitar texture. All kept;
"lush" -> "11&13": Bossa major 11&13, Bossa Dorian 11&13, Bossa minor 11&13, Bossa melodic minor 11&13,
Bossa tritone subs, 11&13. The four 9ths names stay.

### 5.5 Melancholy: 45 -> 15

Each scale keeps one triad, one 7ths and one 9ths preset, each in a different voicing (Phrygian keeps
two triad presets instead of a 9ths, section 4).

| Scale | Kept as |
|---|---|
| Minor | Minor triads, wide; Minor 7ths, drop 2&4; Minor 9ths, voice-led |
| Dorian | Dorian triads, drop 2&4; Dorian 7ths, voice-led; Dorian 9ths, wide |
| Phrygian | Phrygian triads, voice-led; Phrygian triads, wide; Phrygian 7ths, drop 2&4 |
| Harmonic minor | Harmonic minor triads, wide; Harmonic minor 7ths, drop 2&4; Harmonic minor 9ths, voice-led |
| Minor pentatonic | Minor pentatonic triads, wide; Minor pentatonic 7ths, drop 2&4; Minor pentatonic 9ths, voice-led |

All were "Sad ..." with open for drop 2&4 and smooth for voice-led ("Harmonic minor triads, smooth" had
no "Sad" because of the limit). Cut (30): the other combinations, including all three Phrygian 9ths.

### 5.6 Dream pop: 30 -> 15

Kept: every preset with a chosen colour chord (add9, sus2, sus4add9, maj7sus2, maj7#11, 6/9#11, madd9),
which is what the boxes alone cannot give, plus five plain wide ones. Cut: the nine repeats of section
3 and six plain ones. Names unchanged (Q209).

| Kept | Chosen chord on step 1 |
|---|---|
| Lydian 11&13, wide | maj7#11 |
| Major 11&13, drop 2&4 | maj7sus2 |
| Major 9ths, drop 2&4 | add9 |
| Major 9ths, wide | sus4add9 |
| Mixolydian 11&13, drop 2&4 | add9 |
| Lydian 9ths, wide, bass | add9 |
| Lydian 11&13, drop 2&4, bass | 6/9#11 |
| Major 9ths, drop 2&4, bass | sus2 |
| Minor 11&13, wide, bass | madd9 |
| Minor 9ths, drop 2&4, bass | madd9 |
| Lydian 9ths, wide | none |
| Mixolydian 9ths, wide | none |
| Mixolydian 11&13, wide | none |
| Dorian 9ths, wide, bass | none |
| Dorian 11&13, wide, bass | none |

Cut (15): the 9 in section 3, plus Major 11&13, wide; Major 9ths, wide, bass; Lydian 11&13, wide,
bass; Mixolydian 9ths, wide, bass; Mixolydian 11&13, wide, bass; Lydian 9ths, drop 2&4, bass.

### 5.7 Hymn & chant (Hymn + Chant + one Byzantine): 17 -> 15

All church and liturgical practice. Kept: Hymn, major, close; Hymn, minor, close; Chorale, harmonic
minor; Amen cadence, drop 2&4 (was "open"); Chorale, V of V; Chorale 7ths, minor, close; Organum
fifths, Dorian; Organum fifths, Phrygian; Chant, Dorian triads; Chant, Phrygian triads; Chant, Lydian
triads; Chant, Mixolydian triads; Quartal organum, Dorian; Quartal organum, Phrygian; Ison-like fifths
(approx.). Cut: Hymn, Dorian, close (repeat, section 3); Organum fifths, Lydian (to hold the group at 15;
Lydian stays in Chant, Lydian triads).

### 5.8 Maqam, klezmer, flamenco (Maqam + Klezmer + Flamenco + one Byzantine): 13 -> 12

These share one sound on a piano: Phrygian with a major home chord (Hijaz = Freygish = the Andalusian
cadence's home). Kept: Hijaz (approx.); Nahawand (approx.); Kurd (approx.); Byzantine chromatic
(approx.); Freygish, wide (approx.); Mi sheberakh (approx.); Adonai malakh (approx.); Magen avot
(approx.); Andalusian cadence, triads; Andalusian cadence, bass; Phrygian dominant 7ths; Flamenco 7b9,
drop 2. Cut: Freygish 7ths, wide (approx.), which plays what Byzantine chromatic plays (Phrygian, a
dominant 7th at home, BASS, a spread voicing).

Near repeat kept on purpose: Hijaz (approx.), Andalusian cadence, bass and Freygish, wide (approx.) all
play Phrygian triads with a major home chord and BASS; only the voicing differs (close, drop 2&4,
wide). Each names its own tradition, so all three stay; the user may prefer to cut one.

### 5.9 Asia (Raga + Gamelan + Japanese): 13 -> 13

All kept. Renamed so each says its tradition under the shared heading: "In scale (approx.)" -> "Japanese
In (approx.)"; "Yo scale (approx.)" -> "Japanese Yo (approx.)"; "Slendro-like, open (approx.)" ->
"Slendro-like, drop 2&4 (approx.)". Hirajoshi (approx.) and the rest unchanged.

### 5.10 Folk & dance (Celtic + Highlife + Ethiopian): 8 -> 8

All kept. "Highlife 7ths, open" -> "Highlife 7ths, drop 2&4". Ethiopian's single preset no longer sits
alone under its own heading.

Group headings are plain words; alternatives the user may prefer: "Near East" for 5.8, "Raga, gamelan,
Japan" for 5.9, "Celtic, highlife, Ethiopian" for 5.10.

## 6. The six held-out presets

None added.
- **Gospel 7ths, drop 2 (major, Mixolydian, minor, Dorian).** Gospel shrinks to 13; the 7ths keep one
  close preset (major). Adding four more grid presets goes against the cut.
- **Hijaz 7ths (approx.).** Phrygian, a dominant 7th at home, BASS, drop 2: the sound of Byzantine
  chromatic and Phrygian dominant 7ths, both kept.
- **Ajam (approx.).** On a piano Ajam is the major scale (its tuning differences cannot be played), and
  major triads with BASS are already Hymn, major, close and Amen cadence. Proposed instead: Amen
  cadence's description adds "Also: maqam Ajam on a piano."

## 7. Real songs (M97)

Four research agents searched for published chord analyses of Cocteau Twins, This Mortal Coil, Slowdive,
Galaxie 500, Mazzy Star, Beach House, Julee Cruise and Low (web pages read only; no tab or chord-sheet
sites; no lyrics). Result: **no song has two independent sources.** The only chord-level source found
for any of them is Hooktheory TheoryTab, a crowd-sourced analysis site; interviews describe guitar
layering and effects but no chords. So, by Q205, **no song preset is proposed.**

| Song | Key, scale steps | Chords (Roman numerals, in my words) | Source (kind) | Status |
|---|---|---|---|---|
| Cocteau Twins, Heaven or Las Vegas (1990) | D major; chorus Mixolydian (1 2 3 4 5 6 b7) | verse I7 to IV7; chorus I to IV9; bridge ii7, V, IV | https://hooktheory.com/theorytab/view/cocteau-twins/heaven-or-las-vegas (crowd-sourced) | one source |
| Cocteau Twins, Cherry-coloured Funk (1990) | A major (1-7) | verse I over its 7th in the bass, V add6, IV inverted; chorus vi, iii, ii7 | https://www.hooktheory.com/theorytab/view/cocteau-twins/cherry-coloured-funk (crowd-sourced) | one source |
| Cocteau Twins, Iceblink Luck (1990) | A major | I, Vsus4, IVsus2; instrumental in open fifths (no thirds): vi, V, IV, V, I | https://www.hooktheory.com/theorytab/view/cocteau-twins/iceblink-luck (crowd-sourced) | one source |
| Cocteau Twins, Lorelei (1984) | C major | chorus IV to vi | https://www.hooktheory.com/theorytab/view/cocteau-twins/lorelei (crowd-sourced) | one source |
| Slowdive, When the Sun Hits (1993) | D major | verse vi7 (inverted) to iii; chorus iii, IV, V, I, ii | https://www.hooktheory.com/theorytab/view/slowdive/when-the-sun-hits (crowd-sourced) | one source |
| Slowdive, Sugar for the Pill (2017) | G major | verse IV7, V, vi, I, IV7; chorus ii7, I, IV7 | https://www.hooktheory.com/theorytab/view/slowdive/sugar-for-the-pill (crowd-sourced) | one source |
| Slowdive, Alison (1993) | E major | IV7 to V; chorus I to IV | https://www.hooktheory.com/theorytab/view/slowdive/alison (crowd-sourced) | one source, thin |
| Mazzy Star, Fade Into You (1993) | A major (1-7) | I, V, ii throughout; IV in the chorus | https://www.hooktheory.com/theorytab/view/mazzy-star/fade-into-you (crowd-sourced) | one source |
| Beach House, Space Song (2015) | E-flat major | I, vi, ii, iii (inverted, a 7th in the chorus) | https://www.hooktheory.com/theorytab/view/beach-house/space-song (crowd-sourced) | one source |
| Julee Cruise, Falling (1990) / Twin Peaks Theme | F major | I add9 to vi add9; chorus IVsus2, Vsus2, I over its 5th, V7, I add9 | https://hooktheory.com/theorytab/view/angelo-badalamenti/twin-peaks-theme (crowd-sourced) | one source |
| Julee Cruise, Floating (1989) | D major | IV, I, vi, I, vi | https://www.hooktheory.com/theorytab/view/julee-cruise/floating (crowd-sourced) | one source |
| Low, Lullaby (1994) | B natural minor (1 2 b3 4 5 b6 b7) | i add9 (no 5th), bVII add11, bVI, ii half-diminished with sus2, bVI | https://hooktheory.com/theorytab/view/low/lullaby (crowd-sourced) | one source; chord types approximate |
| Galaxie 500, Tugboat (1988) | two chords looped, first is G | second chord unconfirmed | lesson page only | not usable |
| This Mortal Coil (Song to the Siren, Kangaroo) | nothing reliable | | | not usable |

Interview material, no chords: Sound On Sound, July 1989, Robin Guthrie on layering about 12 guitar
tracks and a key-following harmoniser, https://www.muzines.co.uk/articles/the-cocteau-twins/5611
(music press); Guitar World, Guthrie chooses notes by ear and uses effects as the instrument,
https://www.guitarworld.com/features/robin-guthrie (music press); Premier Guitar, Dean Wareham on
layered takes, https://www.premierguitar.com/features/artist-features/dean-warehams-guitar-love
(music press).

What the one-source material suggests (not a sourced claim): these songs sit mostly in plain major,
with Mixolydian once, coloured by add9, sus2, sus4 and open fifths, and with a bass that moves to the
chord's third or fifth. That fits the kept Dream pop chosen chords (add9, sus2, sus4add9). No source
reached says Lydian for any of these bands, which is one reason the names stay descriptive (Q205).

Leads not read (blocked or not open access): Stephen Davis Turner, University of Georgia dissertation
2023, Roman-numeral analysis of Laura Palmer's Theme,
https://openscholar.uga.edu/record/2831/files/2023%20Dissertation_Stephen%20Davis%20Turner.pdf; a
Current Musicology article on the Twin Peaks score,
https://journals.library.columbia.edu/index.php/currentmusicology/article/download/7840/4048/15297.
Either could be the second source for "Falling" if it can be read.

## 8. Sources

- Engine facts and the current library: D:\000 software projects\MPK225 OpenKlave\docs\PRESET_LIBRARY.md
  (groups, merges, the held-out six, engine limits) and its Sources table, which this audit leaves as is.
- Scale identities (Messiaen modes, modes of harmonic and melodic minor, Phrygian dominant, Ukrainian
  Dorian, double harmonic): Wikipedia "Mode of limited transposition", "Phrygian dominant scale",
  "Ukrainian Dorian scale", "Double harmonic scale".
- Klezmer modes and their maqam names (Freygish = Ahava Rabbah = Hijaz): Wikipedia "Klezmer", section
  on modes.
- Rootless voicings as the standard left-hand jazz piano voicing: Mark Levine, The Jazz Piano Book
  (Sher Music, 1989).
- Planing: Wikipedia "Planing (music)".
- M97 song sources: section 7, each with its link and kind.
- Every group's song sources: section 9, each with its link and kind.

## 9. Real songs, all groups (Q214 = A)

Five research agents searched every preset group for pieces whose chords or mode two independent sources
state and agree on. Counted: books, scores, journal articles, named teachers' lessons and analyses,
Wikipedia when it states the fact itself. Hooktheory counts as at most one of the two. Not used: tab and
chord-sheet sites, forums, lyrics. Pages read only; nothing downloaded. Chords are Roman numerals in my
words. Leia's presets hold a voicing and a scale, not a progression, so a song can only be an example
of where a preset's sound is heard.

### 9.1 Two sources agree

| Preset(s) | Piece | Key, scale | Chords, or "mode only" | Source 1 (kind) | Source 2 (kind) |
|---|---|---|---|---|---|
| Minor 9ths, rootless; Bossa minor 9ths | Autumn Leaves (Kosma) | G minor with its relative B-flat major | in B-flat: ii, V, I, IV; in G minor: ii half-diminished, V7, i | https://www.learnjazzstandards.com/blog/autumn-leaves-chords/ (teacher lesson) | https://crj-online.org/v4/CRJ-AutumnLeaves.php (journal article) |
| Bossa minor 9ths; Bossa minor 11&13 | Blue Bossa (Kenny Dorham) | C minor | i, iv, ii half-diminished, V7, i; a ii, V, I a minor 3rd up (on bIII, read as bII of the next bar: E-flat minor 7, A-flat 7, D-flat major 7) | https://www.learnjazzstandards.com/blog/blue-bossa-chords/ (teacher lesson) | https://www.premierguitar.com/articles/21566-jazz-tricks-how-to-play-blue-bossa (magazine lesson); third: https://www.jazzadvice.com/jazz-standards/blue-bossa/ |
| Major 9ths, rootless; ii-V to ii, rootless (7b9 on 6) | All of Me (Marks and Simons) | C major | I, III7, VI7, ii, then the circle on to V and I | https://www.learnjazzstandards.com/blog/all-of-me-jazz-standard/ (teacher lesson) | https://www.jazzstandards.com/compositions-0/allofme.htm (reference page) |
| Lead to IV, 9ths, drop 2 | Misty (Erroll Garner) | E-flat major | I, then a ii, V into IV | https://www.learnjazzstandards.com/blog/misty-chords-jazz-tutorial/ (teacher lesson) | https://pianowithjonny.com/piano-lessons/3-steps-to-play-misty-on-piano/ (teacher lesson) |
| Lydian 9ths, drop 2&4; Lydian 11&13, rootless; Bossa major 9ths | The Girl from Ipanema (Jobim) | F major, II7 brings in the raised 4th | I, II7, ii, V7 | https://pianowithjonny.com/piano-lessons/the-jobim-chord-progression/ (teacher lesson; calls II7 a Lydian colour) | https://www.jazzadvice.com/lessons/how-to-play-the-girl-from-ipanema/ (teacher lesson; calls it V7 of V) |
| Backdoor and tritone subs; Bossa tritone subs, 11&13 | The Girl from Ipanema | F major | last cadence: ii, bII7, I (bII7 stands for V7) | https://www.jazzadvice.com/lessons/how-to-play-the-girl-from-ipanema/ (teacher lesson) | https://www.pianogroove.com/?p=23587 (teacher lesson) |
| Lydian 9ths, drop 2&4; Lydian 11&13, rootless | Take the A Train (Strayhorn) | C major, II7 brings in the raised 4th | I (two bars), II7, ii, V, I | https://www.jazzadvice.com/jazz-standards/take-the-a-train/ (teacher lesson) | https://pianowithjonny.com/piano-lessons/the-jobim-chord-progression/ (teacher lesson) |
| Dorian 9ths, rootless; Dorian 11&13, drop 2&4; Bossa Dorian 9ths and 11&13; Melancholy and Dream pop Dorian presets; Parallel m11, m7 and quartal | So What (Miles Davis, 1959) | D Dorian, middle 8 bars in E-flat Dorian | mode only: i for 16 bars, the same chord a half step up for 8, i for 8; chords stacked in fourths | https://en.wikipedia.org/wiki/So_What_(Miles_Davis_composition) (encyclopedia) | https://newyorkjazzworkshop.com/jazz-for-piano/our-analysis/so-what/ (teacher analysis); also https://ethanhein.com/wp/2020/so-what/ (named teacher) and https://jazzomat.hfm-weimar.de/dbformat/synopsis/solo323.html (academic database) |
| Dorian 9ths, rootless; Dorian 11&13, drop 2&4 | Impressions (John Coltrane) | D Dorian | mode only: the same plan as So What | https://en.wikipedia.org/wiki/Impressions_(instrumental_composition) (encyclopedia) | https://www.brunojazz.com/vt-so-what-impressions.htm (teacher page) |
| Dorian triads, drop 2&4; Dorian 7ths, voice-led | She's Not There (The Zombies, 1964) | A Dorian | i7 to IV | https://mtosmt.org/issues/mto.17.23.2/mto.17.23.2.spicer.html (Spicer, Music Theory Online 2017, journal) | https://www.hooktheory.com/theorytab/view/the-zombies/shes-not-there (crowd-sourced) |
| Dorian 7ths, voice-led; Dorian 9ths, wide | Get Lucky (Daft Punk, 2013) | B Dorian (Spicer notes rival readings) | i7, III, v7, IV | Spicer 2017, as above (journal) | https://www.hooktheory.com/theorytab/view/daft-punk/get-lucky (crowd-sourced) |
| Dorian triads, drop 2&4; Dream pop Dorian 9ths, 11&13 | Mad World (Tears for Fears, 1982) | Dorian (sources name different keys) | verse i, III, VII, IV; chorus i, IV | https://hooktheory.com/theorytab/view/tears-for-fears/mad-world (crowd-sourced) | https://en.wikipedia.org/wiki/Dorian_mode (encyclopedia, citing Pacheco); also https://musictales.club/node/428 (teaching blog, weak) |
| Dorian triads, drop 2&4 | Eleanor Rigby (The Beatles, 1966) | E minor, Dorian tune | verse i, bVI; refrain i7, IV, bVI, i | https://www.recmusicbeatles.com/public/files/awp/er.html (Alan Pollack, named analyst) | https://en.wikipedia.org/wiki/Eleanor_Rigby (encyclopedia, citing Pedler's book; verse only) |
| Phrygian triads, voice-led and wide; Phrygian 7ths, drop 2&4 | This Is How We Do It (Montell Jordan, 1995) | F Phrygian | i to bII and back | Spicer 2017, as above (journal) | https://hooktheory.com/theorytab/view/montell-jordan/this-is-how-we-do-it (crowd-sourced) |
| Dream pop Lydian 9ths and 11&13 (a Lydian example, not dream pop) | Man on the Moon (R.E.M., 1992) | C Lydian verse | I to II | Spicer 2017, as above (journal) | https://www.hooktheory.com/theorytab/view/rem/man-on-the-moon (crowd-sourced) |
| Kalyan thaat, Sa-Pa drone | Raga Yaman | Kalyan thaat = Lydian | mode only | https://ragajunglism.org/ragas/yaman/ (G. Howlett, named teacher) | https://en.wikipedia.org/wiki/That_(music) (encyclopedia) |
| Khamaj thaat, Sa-Pa drone | Raga Khamaj | Khamaj thaat = Mixolydian | mode only | https://ragajunglism.org/ragas/khamaj/ (Howlett) | https://en.wikipedia.org/wiki/Khamaj (encyclopedia) |
| Kafi thaat, Sa-Pa drone | Raga Kafi | Kafi thaat = Dorian | mode only | https://ragajunglism.org/ragas/kafi/ (Howlett) | https://en.wikipedia.org/wiki/Kafi_(raga) (encyclopedia) |
| Asavari thaat, Sa-Pa drone | Raga Asavari | Asavari thaat = Aeolian (the raga's ascent skips two notes) | mode only | https://ragajunglism.org/ragas/asavari/ (Howlett) | https://en.wikipedia.org/wiki/Asavari (encyclopedia) |
| Bhairavi thaat, Sa-Pa drone | Raga Bhairavi | Bhairavi thaat = Phrygian | mode only | https://ragajunglism.org/ragas/bhairavi/ (Howlett) | https://en.wikipedia.org/wiki/Bhairavi_(Hindustani) (encyclopedia) |
| Hymn Dorian presets | Dies irae (chant) | Dorian (mode I) | mode only | https://en.wikipedia.org/wiki/Dies_irae (encyclopedia) | https://www.ethanhein.com/wp/2023/dies-irae/ (named teacher) |
| Hymn Mixolydian presets | Veni Creator Spiritus (chant) | mode VIII, close to Mixolydian | mode only | https://hymnary.org/tune/veni_creator_spiritus_plainsong (hymn database) | https://welcomingchildren.catholic.edu/veni-creator/ (teaching page) |

### 9.2 One source, or the sources disagree

- Planing: Maiden Voyage (Hancock), sus chords agreed by two pages, but its roots rest on Wikipedia
  alone and Hooktheory gives different ones. Ravel, Pavane (dominant 9ths in parallel) and Debussy,
  Prelude to the Afternoon of a Faun and La cathedrale engloutie: one open textbook or Wikipedia each.
- Gospel: Lord Make Me Over (walk-up to IV), What A Friend We Have In Jesus (ii, V approach): one teacher
  each. Amazing Grace: three teacher lessons, each a different arrangement, so no one chord line.
  Ain't Misbehavin': the two sources disagree on the passing diminished chord.
- Jazz: Misty's backdoor bVII7 and Desafinado's II7 flat 5: one source each. Blue Bossa over melodic
  minor: one source.
- Melancholy and Dream pop: Offspring Are Blank (Phrygian, journal only); Julee Cruise, Falling
  (Hooktheory only, as in section 7); My Bloody Valentine, Mew and Deerhunter examples in Heetderks,
  Music Theory Online 2015 (journal only, fragments, not whole progressions).
- Maqam and klezmer: Beregovski tunes analysed by Malin and Shanahan, Music Theory Online 31.3 (freygish
  with VII and IV, Mi sheberakh, Magen avot, Adonai malakh): one journal each. Hava Nagila (Phrygian
  dominant in some versions) and Misirlou (double harmonic): one source, or unsettled. Andalusian
  cadence leads (Monteverdi, Lamento della Ninfa; Beethoven, Moonlight, first movement; Walk Don't Run):
  one weak source each.
- Asia: Ketawang Puspawarna (slendro, pathet manyura) and Sakura Sakura (In scale): Wikipedia only.
  Rokudan no Shirabe: hirajoshi or insen, unsettled. Hirajoshi itself is spelled from different starting
  notes by different authors.
- Folk and dance: Toss the Feathers (I, bVII, v, D Mixolydian), The Beauty Spot, The Hare's Paw
  (i, bVI, bVII, bIII), Coleraine Jig, The Girl Who Broke My Heart: one teacher each.

### 9.3 Nothing found

Parallel maj7 voice-led, maj9 drop 2&4, maj9#11 wide, m9 voice-led, 7#9 close, six-nine; Gospel minor,
Dorian and Mixolydian 9ths, 11&13, Sunday six-nine; Jazz and Bossa Mixolydian and melodic minor 11&13;
Harmonic minor, Minor pentatonic and plain Minor (Melancholy); Nahawand, Kurd, Byzantine, organum, Amen
cadence, Bach chorales; Bilaval thaat (its main raga is not plain major); pelog, Japanese Yo, tizita (no
named song with a mode source); highlife (no chord sequence); Celtic major.

### 9.4 What this means

- The jazz, bossa and modal-pop presets are well covered: 15 pieces with two agreeing sources, most of
  them standards every jazz teacher uses.
- Raga, hymn and chant support only "mode only" rows: they confirm the scale a preset uses, not chords.
- Dream pop is still without a two-source song from a dream pop band (section 7 stands). Its Dorian and
  Lydian presets are backed by Mad World and Man on the Moon, which are not dream pop.
- Gospel and Planing have teaching material but no song with one agreed chord line.
- Unread leads: DeVoto on parallel harmony in Debussy; Howat on Ravel; Everett, "Making Sense of Rock's
  Tonal Systems", Music Theory Online 10.4; Biamonte 2010, Music Theory Spectrum; Rubin, "New York
  Klezmer"; the Turner dissertation and Current Musicology article on Twin Peaks (section 7).
