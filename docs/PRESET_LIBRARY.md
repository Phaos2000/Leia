# Built-in preset library

The Chords app ships 129 read-only presets in 16 groups, one per tradition (Q248), inside the exe (253 in 17 groups until the
preset audit, `.goal\preset-audit.md`, cut and renamed them to 127; Q224 then cut Freygish, wide; Q237
added the tuned Rast, Bayati and Saba, see "Tuned presets"). They are made by rule from our own chord
engine (phase 1). Researched progressions are phase 2 and use the same format.

- Generator: `tools\presets\BuiltinPresetGenerator.h` (our own code; no clock, no random numbers, no files read).
- Output: `include\BuiltinPresets.h`, generated. Do not edit it by hand.
- Rebuild the table: `test_chords_gui --write-presets include\BuiltinPresets.h` (it also prints every merge).
- The checks run the generator and fail when the table and the generator disagree (drift test).

## How a built-in behaves

- **No KEY.** A built-in has no `tonic=` line, so it plays in whatever KEY the window is set to.
  It also has no FIXED chord line (`chord=`). Saved user presets and old presets still carry their
  KEY line and load exactly as before.
- **Harmony changes, performance stays.** Ordinary built-in and user preset selection loads scale, extensions,
  range, voicing, LEAD TO, mode, family, shape, note choices and tuning. KEYS layout, SNAP TO KEY, BASS,
  LATCH, HUMANIZE, STRUM, LENGTH, DIRECTION, both RATE values and SYNC TO TEMPO stay as the player set them.
  The existing preset text retains its authored performance fields for compatibility, explicit reset/undo and
  library analysis; a name ending in ", bass" describes the authored arrangement, not a forced BASS switch.
  Ports, OFF, window settings, the chord knob, pads, pins and sketch remain independent.
- **Read-only.** Built-ins are never written to the presets folder. DELETE is greyed out for them,
  and a delete request is refused with "Built-in presets cannot be deleted".
  SAVE with a new name makes an ordinary user preset; SAVE asks whether to keep the KEY ("With KEY",
  the old behaviour) or not ("Without KEY": no `tonic=` line, so it plays in the window's KEY like a built-in).
  The ticked choice is the default: a saved preset keeps its form, a new one keeps the KEY. Enter in
  NAME saves that way without the menu. Loading a preset without KEY says "(no KEY: plays in <KEY>)".
- **In the picker** each group is its own list (see "The PRESET picker" below). The status line
  names a loaded built-in `<group>: <name>`; a saved name cannot contain `:`, so the two never mix.

## The key-free format

A built-in is the ordinary preset text minus comment lines, `tonic=` and `chord=`:

```
mode=smart
scale=dorian
extensions=9ths
voicing=drop-2-and-4
range=chromatic
target=off
family=major
shape=0
snap=off
layout=chromatic
bass=off
latch=off
strum=off
choice2=...        (only for steps whose chord was chosen by hand)
```

`choiceN=` lines are already relative: they name a scale step and a chord type, and the step is
counted from the home note. So the same text plays the same shapes in every KEY.

**Phase 2** (researched progressions, for example a sourced ii-V-I or a documented hymn cadence) adds
entries to the generator's catalogue in the same form: a group, a name, a one-line tradition note
with its source, the settings, and `step:type:offset` choices. They pass through the same checks
(loads with zero bad lines, a valid chord on every key in every KEY, unique valid names, the
too-similar rule). Nothing in the app changes.

## The rules (phase 1)

Each group is a small set of the engine's own settings. Names say what you get in plain musician words,
always in one order: scale, extensions, voicing, then ", bass" when BASS is on, for example "Dorian
11&13, drop 2&4" or "Minor 9ths, drop 2&4, bass". A style word stays in front where it names the style
(Gospel, Bossa, Celtic, Highlife, Chant, Hymn ...). Built-in names are 32 letters at most, so the
voicing and extension words have short forms:

| In a name | Means (the word in the window and in files) |
|---|---|
| 11&13 | 11ths & 13ths (`11ths-13ths`) |
| drop 2 | Drop-2 (`drop-2`) |
| drop 2&4 | Drop-2-and-4 (`drop-2-and-4`) |
| voice-led | Voice leading (`voice-leading`) |
| close, wide, rootless | the voicing of that name |
| (approx.) | a tradition not tuned to 12 equal steps, played on a piano (see "Approximations") |

**Old words.** Until the preset audit the names said lush (now 11&13), open (now drop 2&4) and smooth
(now voice-led; with BASS on, close, because voice leading plays close there, see "Engine limits"),
and the Melancholy presets began with "Sad" (dropped: the group and the mood tag already say it).
Older settings files still load: `colour=` and `color=`, `lush`, `open`, `smooth` and `spice` are read
as the new words, and old preset names load as described in "Old and cut names" below.

| Group | How it is built | Kept |
|---|---|---|
| Jazz | one rootless 9ths voicing per scale (major, Dorian, Mixolydian, Lydian, melodic minor, minor), a second 9ths or 11&13 voicing for five of them, and four lead-in presets (backdoor and tritone subs, ii-V to ii, lead to IV, lead to vi) | 15 |
| Planing | FREE mode: one chord shape moved to every key (Debussy, modal jazz): maj7, maj9, maj9#11, m7, m9, m11, 9, 7#9, 9sus4, 13sus4, six-nine, quartal | 12 |
| Gospel | major, Mixolydian, minor, Dorian in 7ths, 9ths and 11&13, BASS on; passing diminished, walk-up to IV, 2-5-1 to V; Sunday six-nine (a chosen 6/9 home chord) | 13 |
| Bossa | the Jazz rootless voicings with BASS on: major, Dorian, minor, melodic minor in 9ths and 11&13; tritone subs | 9 |
| Melancholy | minor, Dorian, Phrygian, harmonic minor, minor pentatonic: one triad, one 7ths and one 9ths preset each in a different voicing (Phrygian: two triads and a 7ths), in key only | 15 |
| Dream pop | every preset with a chosen colour chord (add9, sus2, sus4add9, maj7sus2, maj7#11, 6/9#11, madd9) plus five plain wide ones; Lydian, Mixolydian, major, Dorian, minor (see "Dream pop presets and the band") | 15 |
| Hymn & chant | hymn and chorale parts (major, minor, harmonic minor, 7ths, V of V, Amen cadence); organum in fifths and fourths; church-mode chant triads; Byzantine ison-like fifths and Byzantine chromatic | 16 |
| Maqam | Hijaz (also Freygish), Nahawand, Kurd; Rast, Bayati, Saba with their tuning tables | 6 |
| Klezmer | Mi sheberakh, Adonai malakh, Magen avot (Freygish is Hijaz, in Maqam) | 3 |
| Flamenco | Andalusian cadence (triads, bass), Phrygian dominant 7ths, flamenco 7b9 | 4 |
| Raga | six thaats over a Sa-Pa drone, each with its just-intonation tuning table | 6 |
| Gamelan | slendro-like (drop 2&4, white keys), pelog-like fifths, quartal shimmer | 4 |
| Japan | Japanese In, Yo, Hirajoshi (all approx.) | 3 |
| Celtic | Celtic Dorian, Mixolydian, major, minor triads (the Celtic fifths merged into Organum fifths, Dorian) | 4 |
| Highlife | highlife triads, 7ths, Mixolydian triads | 3 |
| Ethiopian | tizita major | 1 |

Each tradition has its own group (Q248, Q249, Q251), so a small tradition can be a group of one or
three presets; Byzantine chromatic sits in Hymn & chant with the ison. Until then Maqam, klezmer,
flamenco, Asia and Folk & dance each joined several traditions. A settings file keeps only the loaded
preset's name (`preset=`), never its group, so files from before the split load the same preset.
Planing holds the FREE presets
that used to sit in Jazz: they cannot be set from SCALE, so they get their own group.

**Approximations.** Every tradition that is not tuned to 12 equal steps carries "(approx.)" in its
name and "approximated" in its description. These presets suggest the scale on a piano; they are
not the real intervals.

**Engine limits worth knowing.**
- A true pedal bass (one held note under changing chords) is not possible: BASS follows each chord's
  root. Drones are made from open fifths ("5") or sus chords on the home note instead.
- With BASS on, voice-leading voicing plays close, so presets with BASS on are written and named
  close rather than voice-led.
- For triads, drop 2 gives the same notes as open (drop-2-and-4 has no fourth voice to drop in a
  triad); for four-note chords the two differ.

## Too similar (no near-duplicates)

Each preset is played at KEY C on input keys C4..B4 (60..71) and the notes sent for each key are
compared (BASS included; strum and latch change only timing and are not compared). Two presets are
too similar when:

1. their note lists differ on fewer than 3 of the 12 keys, or
2. they have the same scale and voicing and one is the other moved up 1..11 semitones on every key
   (same pitch classes and note count on key k and key k+s), or
3. their settings differ in RANGE alone and they send the same notes on every scale key. Rule 1
   misses these: "In key" and "In key + chromatic" differ only on the 5 keys outside the scale, but
   to a player who stays in the scale they are the same preset.

Two modes of one scale are not counted as transpositions: home sits on a different chord and the
player hears that.

When a preset is too similar to one already kept, the generator keeps the first and adds
"Also: <group> (<name>)" to its description, so both traditions stay listed. Two presets with
different tuning tables are never merged or counted as too similar: the table is what the synth plays
(Bayati and Saba send the same notes but tune them differently). The tests check every pair of the 129
against all three rules. The catalogue was cut so that rule 3 finds nothing left to
merge (the audit removed every such pair by hand). The 9 merges, all by rules 1 and 2:

- Tritone subs to I, rootless = Major 9ths, rootless
- Parallel 13, rootless = Parallel 9, rootless
- Gospel major 11&13, drop 2 = Gospel major 9ths, drop 2
- Hymn, major, smooth = Hymn, major, close
- Chorale, harmonic minor, smooth = Chorale, harmonic minor
- Chorale 7ths, close = Gospel major 7ths, close
- Organum fifths, Mixolydian = Organum fifths, Dorian
- Celtic fifths, Dorian and Celtic fifths, Mixolydian = Organum fifths, Dorian (2 merges)

**Held out, and why.** Six specs stay out of the catalogue (audit section 6):
- Gospel 7ths, drop 2 (major, Mixolydian, minor, Dorian): Gospel keeps one 7ths preset, Gospel major
  7ths, close; four more grid presets would undo the cut.
- Hijaz 7ths (approx.): plays what Byzantine chromatic (approx.) and Phrygian dominant 7ths play.
- Ajam (approx.): on a piano Ajam is the major scale. Amen cadence, drop 2&4 says "Also: maqam Ajam
  on a piano." instead.

**Freygish (Q224 = A).** Freygish is the Phrygian dominant scale, as Hijaz is, so on a piano both
play the same chords. Freygish has no preset of its own: Hijaz (approx.) says "Also: Freygish
(klezmer)." Freygish, wide (approx.) was cut. Hijaz (approx.) and Andalusian cadence, bass still play
nearly the same thing (Phrygian triads, a major home chord, BASS; close against drop 2&4 voicing) and
both stay, each naming its own tradition.

## Tuned presets (Q237 = A, tuning step 1)

Nine built-ins carry a tuning table (`tuningname=` and `tuningkeys=` in the preset text, cents from the
home note for each scale key; `.goal\tuning-plan.md` sections 6 and 7):

- **Rast (approx.)**: major scale; 0 200 350 500 700 900 1050 cents (the neutral 3rd and 7th).
- **Bayati (approx.)**: minor scale; 0 150 300 500 700 800 1000 (the neutral 2nd).
- **Saba (approx.)**: minor scale; 0 150 300 400 700 800 1000. Saba's 4th (400 cents) sits on the key
  below the minor scale's 4th; the chords keep the scale's 4th.
- **The six thaat presets** in Raga (Kalyan, Bilaval, Khamaj, Kafi, Asavari, Bhairavi): the seven
  swaras in 5-limit just intonation (9/8, 6/5, 5/4, 4/3, 3/2, 8/5, 5/3, 16/9, 15/8 and 16/15 as the
  thaat needs).

Leia itself sends 12 equal steps; the table only takes effect in your instrument. While a tuned preset
is loaded, MENU > MIDI > SAVE .SCL writes the table as a 12-note .scl and a .kbm that puts 1/1 on KEY,
for the instrument to load (SAVE .SCL is greyed while there is no table). Each tuned preset's
description ends with "Tuning: <name>, <cents> cents", and its name keeps "(approx.)", since Leia's
own notes stay 12 equal steps. Loading a preset without a table clears the
table; a saved user preset keeps its table.

## Old and cut names

A settings file (`preset=`) that names a preset which was renamed or cut loads its nearest kept
preset: the one with the same scale and extensions (the same chord shape for a FREE preset), and among
those the one whose other settings and notes match best. The 202 old names (Freygish, wide (approx.)
and Freygish (approx.) load Hijaz (approx.)) and the kept preset each
one loads are listed in `kBuiltinOldNames` in `include\ChordPresets.h`; the tests check that every
old name loads a preset that exists. Names that were only renamed load the renamed preset, for
example "Lydian lush, rootless" loads "Lydian 11&13, rootless".

## Moods

Moods are worked out from the settings, not hand-picked:

- **sad**: the home chord is minor and the voicing is voice-led, drop 2&4 or wide.
- **ethereal**: drop 2&4 or wide voicing, and Lydian, 9ths or 11&13, or a colour chord (maj7, 9, sus,
  6/9 ...) at home. In FREE mode: a colour chord as the shape.

Counts (129 presets): 19 sad only, 26 ethereal only, 12 both, 72 neither. Every Melancholy preset is
sad and every Dream pop preset is ethereal; many Jazz, Gospel and world presets carry one or both (the `mood` field in
`include\BuiltinPresets.h` lists each).

## Dream pop presets and the band

The Dream pop group is in the spirit of 1980s and 1990s dream pop, with the Cocteau Twins as the
inspiration (the band may be named here, in the doc only). The band's name never appears in a preset
name or in the window.

Each name says what the preset is: scale, extensions, voicing, and ", bass" when a low bass note is
added, for example "Lydian 11&13, wide" or "Mixolydian 9ths, drop 2&4, bass" (Q209; the whole library
now uses this form). The 15 kept are the ones with a chosen colour chord on the home step (add9, sus2,
sus4add9, maj7sus2, maj7#11, 6/9#11, madd9), which the boxes alone cannot give, and five plain wide
ones. The drop 2&4 presets without a chosen chord were cut: on the scale keys they play what a Jazz or
Gospel preset already plays (rule 3).

No sourced chord analysis of the band was found; the one detailed interview found says the guitarist
builds harmony from single notes layered over many tracks, with reverb, chorus and delay, and cares
more about the recorded sound than the notes. So these presets aim at the texture (open, wide, Lydian
and sus colours), not at any song.

Until Q209 the group used song titles and coined words as names. A settings file that still names one
of those (preset=) loads the renamed preset: the old and new names are listed in `kBuiltinOldNames` in
`include\ChordPresets.h`.

## Sources

Each claim is in our own words. Pages were read, nothing downloaded; no tab sites.

| Style | Claim used | Source |
|---|---|---|
| Jazz rootless | Bill Evans-style A and B voicings: 3-5-7-9 and 7-9-3-5, 3-7-9-13 | thejazzpianosite.com, rootless voicings |
| Jazz quartal | So What chord: three fourths and a third (Evans, Tyner) | Wikipedia "So What chord"; "Modal jazz" |
| Gospel | 2-5-1 endings, walk-ups to IV, diminished passing chords, low bass | pianote.com; hearandplay.com; pianogroove.com gospel lessons |
| Melancholy | Minor mode and slow tempo are heard as sad (not universal) | Hunter, Schellenberg, Schimmack 2010, PMC3682130 |
| Ethereal | The raised 4th of Lydian sounds dreamy; maj7#11 | fachords.com Lydian scale; splice.com blog, Lydian mode |
| Dream pop | Blurred chords, texture as important as notes | Wikipedia "Dream pop"; "Cocteau Twins" |
| Dream (band) | Harmony from single notes layered with effects; nothing on chord shapes | Sound On Sound, July 1989 interview (muzines.co.uk article 5611) |
| Hymn, chorale | Cadences (perfect, plagal / Amen), secondary dominants, close parts | music.web.ox.ac.uk chorale harmonisation guide; lukedahn.net chorale index |
| Chant, organum | Eight church modes with finals and reciting tones; organum in parallel fourths and fifths | Wikipedia "Gregorian chant", "Gregorian mode"; teoria.com; Lumen Learning, organum |
| Byzantine | Eight modes (octoechos); the ison is a held drone; intervals outside 12-TET | Wikipedia "Octoechos", "Ison (music)" |
| Maqam | Melodic, with quarter tones; Hijaz has an augmented 2nd tuned unlike the piano | Wikipedia "Arabic maqam"; tuning.ableton.com maqam guide |
| Raga | Ten thaats (Kalyan = Lydian, Kafi = Dorian, Bhairavi = Phrygian ...); Sa-Pa drone | Wikipedia "That (music)"; ragajunglism.org thaat pages |
| Gamelan | Slendro is near-equal 5 steps, pelog 7 uneven; not standardised; a piano version distorts both | Wikipedia "Slendro", "Pelog" |
| Japanese | In = 1 b2 4 5 b6; Yo = 1 2 4 5 6; hirajoshi has several spellings | Wikipedia "In scale", "Hirajoshi scale", "Japanese musical scales" |
| Flamenco | Andalusian cadence iv-III-II-I (Am-G-F-E); Phrygian dominant = 5th mode of harmonic minor | Wikipedia "Andalusian cadence", "Phrygian dominant scale", "Flamenco mode" |
| Klezmer | Prayer modes: Freygish / ahava rabbah, Mi sheberakh (raised 4th, Ukrainian Dorian), Adonai malakh (major, b7), Magen avot (minor) | Malin and Shanahan, Music Theory Online 31.3; klezmershack.com, Horowitz on klezmer modes; Wikipedia "Ukrainian Dorian scale" |
| Ethiopian | Qenet: tizita, bati, ambassel, anchihoye; pentatonic, not equal-tempered | Wikipedia "Qenet" |
| Highlife | Jazz horns and guitars, palm-wine two-finger picking, arpeggiated guitar figures | Wikipedia "Highlife" |
| Bossa | maj7, 6/9 and m9 voicings, tritone subs, falling chromatic bass | jazzstandards.com bossa nova theory; pianowithjonny.com Jobim progression |
| Celtic | Dorian and Mixolydian tunes, two chords a step apart, drones | Wikipedia "Irish traditional music"; trillian.mit.edu ABC modes notes; dannycarnahan.com |

**Thin sources, said plainly.**
- Highlife harmony is barely documented; those three presets are only bright major triads and 7ths.
- The Qenet page gives no notes or tuning. Only tizita major is kept, as a major pentatonic, the common
  description; bati, ambassel and anchihoye are left out.
- Bhairav thaat was left out: its notes could not be checked well enough to name it.
- Harmony Improvisator ideas (docs\SMART_CHORDS_IDEAS_FROM_HARMONY_IMPROVISATOR.md) are used only as
  ideas in our own words. No product preset names are copied, and no name carries product branding.

## The PRESET picker

Built in `include\PresetMenu.h` (pure code, tested) and drawn by the Leia app in its own colours and
font (`include\PopupMenuGui.h`; design\chords-gui\DESIGN.md "Pop-up menus").

- **Two panes.** The left pane lists the groups: `USER (n)`, the saved presets ("(NONE YET)", greyed,
  when there are none), then the 16 built-in groups in the table's order, each with its count: Jazz
  (15), Planing (12), Gospel (13), Bossa (9), Melancholy (15), Dream pop (15), Hymn & chant (16),
  Maqam (6), Klezmer (3), Flamenco (4), Raga (6), Gamelan (4), Japan (3), Celtic (4), Highlife (3),
  Ethiopian (1). All 17 tabs fit the 18 list rows. The right pane is the chosen group's
  presets as one scrolling list of 18 rows; a group is never split into further lists.
- **Sub-type headings.** Inside a built-in group the presets are sorted by sub-type: the scale in the
  SCALE picker's order, then "Lead-ins" (presets with LEAD TO set), then "Parallel chords" (FREE mode).
  When a group holds more than one sub-type, each starts with a heading row. Jazz: Major, Dorian,
  Lydian, Mixolydian, Minor, Melodic minor, Lead-ins (15 presets and 7 headings, 22 rows). Planing has
  one sub-type, so no headings.
- **Alphabetical** inside each sub-type; USER is alphabetical.
- **Lit lamps** on the current preset and on its group.
- **Keys**: arrows move, Enter loads, Esc closes; the scroll bar takes the mouse (drag the thumb, page
  on the track). A click outside closes the panel.
- **Mouse wheel over PRESET** loads the next or previous preset without opening the menu, in menu
  order (USER first, then the built-in groups), and wraps at both ends; wheel up goes back. The
  status line names each one as it loads.

Not built: a mood column, a type-to-filter box, and a description line under the list.

## Ethiopian and West African extension (V1)

The 45 rooted pitch sets include one new set, Anchihoye (0,1,5,6,9). Ethiopian qenet names Tizita major/minor, Bati major/minor, and Ambassel I/II resolve to existing scale structures; aliases do not add picker rows. The six Ethiopian presets are twelve-equal-step LEIA chord arrangements, not claims about traditional harmony. The four West African kora presets use major, Lydian or Dorian with distinct example tuning tables. SAVE .SCL exports the pitch offsets for compatible instruments; ordinary MIDI notes alone do not reproduce microtonal intonation. The existing 161 presets remain unchanged. No balafon preset is included without a verified distinct tuning and useful chord interpretation.

Sources:
- Dawit Tegbaru, Ethiopian Music Modes (Kinit), https://music-of-ethiopia.pubpub.org/pub/v1v1u0fy/release/1 (pitch-set approximations).
- Weisser and Falceto, Investigating qenet in Amhara secular music, https://www.persee.fr/doc/ethio_0066-2127_2013_num_28_1_1539 (variation and limitations).
- Metropolitan Museum of Art, Kora (Mandinka), https://www.metmuseum.org/art/collection/search/501115 (four kora modes).
- Scales and Tunings, https://www.kora-music.com/e/skalen.htm (example intervals, accumulated from the tonic to the octave). Silaba, Hardino, Sauta and Tomora Mesengo are not universal fixed tunings.
