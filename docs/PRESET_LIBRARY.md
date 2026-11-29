# Built-in preset library

The Chords app ships 253 read-only presets inside the exe. They are made by rule from our own chord
engine (phase 1). Researched progressions are phase 2 and use the same format.

- Generator: `tools\presets\BuiltinPresetGenerator.h` (our own code; no clock, no random numbers, no files read).
- Output: `include\BuiltinPresets.h`, generated. Do not edit it by hand.
- Rebuild the table: `test_chords_gui --write-presets include\BuiltinPresets.h` (it also prints every merge).
- The checks run the generator and fail when the table and the generator disagree (drift test).

## How a built-in behaves

- **No KEY.** A built-in has no `tonic=` line, so it plays in whatever KEY the window is set to.
  It also has no FIXED chord line (`chord=`). Saved user presets and old presets still carry their
  KEY line and load exactly as before.
- **Every setting is written.** A built-in sets scale, extensions, range, voicing, LEAD TO, mode, family,
  shape, snap, keys layout, bass, latch and strum, so nothing from the last preset stays behind.
  Like any preset, it leaves the ports, OFF, the window, the chord knob and the pads alone.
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

Each group is a small grid of the engine's own settings. Names say what you get in plain musician words:
scale or mode, extensions, then voicing.

**Old words in preset names.** The window now says EXTENSIONS (was COLOUR), "11ths & 13ths" (was
lush), "Voice leading" (was smooth), "Drop-2-and-4" (was open) and "In key + chromatic" (was "In key +
spice"); the descriptions and the files use the new words (`extensions=`, `11ths-13ths`,
`drop-2-and-4`, `voice-leading`, `chromatic`). Older files still load: `colour=` and `color=`, `lush`,
`open`, `smooth` and `spice` are read as the new words. Only the preset names and the "Sad" name
prefix keep the old words for now: renaming single presets waits for the preset audit.

| Group | How it is built | Kept |
|---|---|---|
| Jazz | 6 scales (major, Dorian, Mixolydian, Lydian, melodic minor, minor) x 9ths / lush x rootless / drop 2 / smooth / open; 7ths in rootless and drop 2; a few LEAD TO and tritone-sub presets; FREE planing with one shape on every key (maj7 ... quartal) | 85 |
| Gospel | major, Mixolydian, minor, Dorian x 7ths / 9ths / lush x smooth / open / drop 2, bass on; passing diminished, walk-up, 2-5-1 | 33 |
| Melancholy | minor, Dorian, Phrygian, harmonic minor, minor pentatonic x triads / 7ths / 9ths x wide / open / smooth, in key only | 45 |
| Dream pop | named after song titles and coined words (see below); Lydian, Mixolydian, major, Dorian, minor, sus, open and wide | 30 |
| Hymn | major, minor, Dorian, harmonic minor in close parts; an Amen (IV-I) cadence; V of V | 7 |
| Chant | organum in fifths and fourths; church-mode triads (Dorian, Phrygian, Lydian, Mixolydian) | 9 |
| Byzantine | chromatic mode, ison-like drone fifths (approx.) | 2 |
| Maqam | Hijaz, Nahawand, Kurd (approx.) | 3 |
| Raga | six thaats over a Sa-Pa drone (approx.) | 6 |
| Gamelan | slendro-like and pelog-like (approx.) | 4 |
| Japanese | In, Hirajoshi, Yo (approx.) | 3 |
| Flamenco | Andalusian cadence, Phrygian dominant 7ths, 7b9 | 4 |
| Klezmer | Freygish, Mi sheberakh, Adonai malakh, Magen avot (approx.) | 5 |
| Ethiopian | tizita major (approx.) | 1 |
| Highlife | bright triads and 7ths | 3 |
| Bossa | major, Dorian, minor, melodic minor 9ths and lush; tritone subs | 9 |
| Celtic | Dorian, Mixolydian, major, minor triads, wide | 4 |

**Approximations.** Every tradition that is not tuned to 12 equal steps carries "(approx.)" in its
name and "approximated" in its description. These presets suggest the scale on a piano; they are
not the real intervals.

**Engine limits worth knowing.**
- A true pedal bass (one held note under changing chords) is not possible: BASS follows each chord's
  root. Drones are made from open fifths ("5") or sus chords on the home note instead.
- With BASS on, smooth (voice-leading) voicing equals close, so those pairs merge.
- For triads, drop 2 gives the same notes as open (drop-2-and-4 has no fourth voice to drop in a
  triad); for four-note chords the two differ.

## Too similar (no near-duplicates)

Each preset is played at KEY C on input keys C4..B4 (60..71) and the notes sent for each key are
compared (BASS included; strum and latch change only timing and are not compared). Two presets are
too similar when:

1. their note lists differ on fewer than 3 of the 12 keys, or
2. they have the same scale and voicing and one is the other moved up 1..11 semitones on every key
   (same pitch classes and note count on key k and key k+s).

Two modes of one scale are not counted as transpositions: home sits on a different chord and the
player hears that.

When a preset is too similar to one already kept, the generator keeps the first and adds
"Also: <group> (<name>)" to its description, so both traditions stay listed. The tests check every
pair of the 253 against this rule. The 15 merges:

- Tritone subs to I, rootless = Major 9ths, rootless
- Parallel 13, rootless = Parallel 9, rootless
- Gospel drop 2 lush (major, Mixolydian, minor, Dorian) = the same in 9ths drop 2 (4 merges)
- Hymn, major, smooth = Hymn, major, close
- Chorale, harmonic minor, smooth = Chorale, harmonic minor
- Chorale 7ths, close = Gospel major 7ths, smooth
- Organum fifths, Mixolydian = Organum fifths, Dorian
- Slendro fifths (approx.) = Organum fifths, Lydian
- Freygish (approx.) = Hijaz (approx.) (all three are the Phrygian dominant scale)
- Celtic fifths, Dorian / Mixolydian / major = Organum fifths, Dorian / Dorian / Lydian (3 merges)

**Held out.** Six specs used to merge and no longer do since Open became drop-2-and-4: Gospel 7ths,
drop 2 (major, Mixolydian, minor, Dorian), Hijaz 7ths (approx.) and Ajam (approx.). Adding them
would be six new presets, so they are left out of the catalogue until the user decides (the preset
audit). The 253 names are unchanged.

## Moods

Moods are worked out from the settings, not hand-picked:

- **sad**: the home chord is minor and the voicing is smooth, open or wide.
- **ethereal**: open or wide voicing, and Lydian, 9ths or lush colour, or a colour chord (maj7, 9, sus,
  6/9 ...) at home. In FREE mode: a colour chord as the shape.

Counts: 54 sad, 46 ethereal, 29 both, 124 neither. Every Melancholy preset is sad and every Dream pop preset
is ethereal; many Jazz, Gospel and world presets carry one or both (the `mood` field in
`include\BuiltinPresets.h` lists each).

## Dream pop presets and the band

The Dream pop group is in the spirit of 1980s and 1990s dream pop, with the Cocteau Twins as the
inspiration (the band may be named here, in the doc only). Names are song titles checked against discography sources, or coined dreamlike words
(Halo Drift, Glassbloom, Lantern Tide, Velvet Undertow, Mirrorlake, Snowglow, Moth Choir, Velvet Rain,
Amber Veil, Frostlight). The band's name never appears in a preset name or in the window.

**A song title used as a name says nothing about that song's chords.** No sourced chord analysis of
the band exists; the one detailed interview found says the guitarist builds harmony from single
notes layered over many tracks, with reverb, chorus and delay, and cares more about the recorded
sound than the notes. So these presets aim at the texture (open, wide, Lydian and sus colours), not
at any song. Titles used: Cherry-coloured Funk, Heaven or Las Vegas, Pitch the Baby, Iceblink Luck,
Fifty-fifty Clown, I Wear Your Ring, Wolf in the Breast, Road, River and Rail (Heaven or Las Vegas,
1990); Know Who You Are at Every Age, Evangeline, Bluebeard, Theft, and Wandering Around Lost, Oil of
Angels, Squeeze-Wax, My Truth, Essence, Summerhead, Pur, and the album title Four-Calendar Cafe (1993);
Ella Megalast Burls Forever (Blue Bell Knoll, 1988). No lyrics are used.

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
| Dream titles | Track lists | musicbrainz and the 4AD shop (Heaven or Las Vegas); cocteautwins.com and Wikipedia "Four-Calendar Cafe"; Wikipedia and cocteautwins.com "Blue Bell Knoll" |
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

Built in `include\PresetMenu.h` (pure code, tested) and shown by the Leia app as cascading lists it draws
itself, in its own colours and font (`include\PopupMenuGui.h`; design\chords-gui\DESIGN.md "Pop-up menus").
Pictures: `design\chords-gui\mockups\chords-preset-menu-light.png` and `-dark.png` (and the `-1.2x-`,
`-1.5x-` sizes).

- **Top menu**: `USER (n)`, the saved presets, which appear only inside this list ("(NONE YET)",
  greyed, when there are none); a dim BUILT-IN label; then one list per built-in group in the table's order,
  each labelled with its count: Jazz (85), Gospel (33), Melancholy (45), Dream pop (30), Hymn (7) ... Celtic (4).
- **At most 24 entries per list**, so no list runs off the screen or needs scroll arrows. A
  bigger group splits by musical sub-type: its scale (in the SCALE picker's order), then "Lead-ins"
  (presets with LEAD TO set), then "Parallel chords" (FREE mode). Jazz: Major 10, Dorian 10,
  Lydian 10, Mixolydian 10, Minor 10, Melodic minor 10, Lead-ins 4, Parallel chords 21. Anything still
  longer than 24, and USER, splits into name ranges ("A-G", "G-M" ...; a letter can end one range and
  start the next).
- **Alphabetical** inside every list.
- **Lit lamps** on the current preset and on each group on the way to it.
- **Keys**: arrows move, Right opens a group, Left goes back, Enter loads, Esc closes. Hovering a group
  opens it; a click outside closes the picker.
- **Mouse wheel over PRESET** loads the next or previous preset without opening the menu, in menu
  order (USER first, then the built-in groups), and wraps at both ends; wheel up goes back. The
  status line names each one as it loads.

Not built: a mood column, a type-to-filter box, and a description line under the list.
