# Tuning plan (Q225 = A)

Report only; no code changed. Pages were read only; nothing downloaded or installed, nothing sent to any
device. Where a fact rests on a page that could not be read, it says UNVERIFIED. Arithmetic marked "mine"
is my own working, not from a source.

## 1. The idea in one paragraph

Every scale in Leia's traditions can be written as Leia's ordinary 12 keys, each nudged up or down by
less than 64 cents (section 6 checks this for every table). So Leia keeps choosing chords exactly as it
does now, on the 12 keys, and a tuned preset adds one thing: a table of 12 offsets in cents, one per key
counted from the preset's home key. A Scala .scl file (plus an optional .kbm) can fill that table, so Leia
learns where the scale steps lie while the synth plays the true pitches. How the offsets reach the synth
is one setting, TUNING, with four choices: OFF, SYNTH, MTS, MPE.

## 2. The ways to get true pitches out of a MIDI synth

| Way | What Leia sends | Who can receive it on Windows | Fineness | What the user sets up |
|---|---|---|---|---|
| The synth tunes (SYNTH) | ordinary notes; nothing extra | Surge XT (.scl and .kbm), Ableton Live 12 (.scl, .ascl), MTS-ESP Mini (.scl, .kbm, .tun) | whatever the synth computes | load the same .scl in the synth as in Leia |
| MIDI Tuning Standard (MTS) | a tuning message (SysEx) to the synth when a tuned preset loads or the key changes; then ordinary notes | MTS-ESP Mini confirmed; hardware synths and DAW pass-through UNVERIFIED | 1 cent (one-byte form) or about 0.012 cents (two-byte form), both UNVERIFIED | the DAW or port must pass SysEx to the synth |
| MPE, one bend per note | a setup message once; each chord note on its own channel, its bend sent just before its note-on | MPE synths and hosts with the synth set to plus or minus 48 semitones (Surge XT has an MPE switch; Live 12 needs plugins at 48) | about 0.006 cents at 48 semitones (mine) | turn on MPE in the synth or DAW, set 48 semitones; at most 15 notes at once |
| One bend on one channel | one bend for all notes | any synth | about 0.024 cents per step at 2 semitones (mine) | nothing |

Sources:
- MPE: Members' bend range 48 semitones, Manager's 2, RPN 0 changes a range, one channel per sounding
  note, an extra Manager channel per zone:
  https://midi.org/community/midi-specifications/how-midi-mpe-pitch-bend-works and
  https://www.midi.org/specifications/midi-polyphonic-expression-mpe-specification.
  UNVERIFIED (the specification itself is members-only): the setup message is RPN 6 on the Manager
  channel; the lower zone is Manager channel 1 with Members 2 to 16.
- One-channel bend acts on every note of its channel, the reason MPE exists: the MPE page above.
- MTS: Bulk Tuning Dump, Dump Request and Single-note Tuning Change exist, and Scale/Octave tuning sets
  offsets by the cent per octave: https://midi.org/?p=1411. Device number 0 to 127 (127 = all) and preset
  number 0 to 127: https://www.huygens-fokker.org/scala/help.htm. The byte layouts and the plus-or-minus
  64-cent range of the one-byte Scale/Octave form are from memory, UNVERIFIED; they need one readable
  source before any code is written.
- MTS-ESP Mini accepts "all MTS SysEx formats" and .scl, .kbm, .tun, on Windows 7 to 11 as VST, VST3,
  AAX: https://oddsound.com/mtsespmini.php.
- Surge XT loads .scl and .kbm and works with MTS-ESP: https://surge-synthesizer.github.io/tuning-guide and
  https://surge-synthesizer.github.io/manual-xt/.
- Live 12 loads .scl and .ascl, and needs MPE plugins at 48 semitones:
  https://www.ableton.com/en/live-manual/12/using-tuning-systems/.
- VST3 carries SysEx as a data event and turns MPE into Note Expression in the host:
  https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/About+MIDI/Index.html.
  So a DAW may change what Leia sends before a plugin sees it.

Not verified by any page read: Bitwig, Reaper and Cubase MPE support; Pianoteq; any hardware synth's MTS
support. en.xen.wiki refused every request.

## 3. How Leia chooses

Leia cannot ask a synth what it understands (MIDI 1.0 has no such question), so the user picks once:

- **OFF** (the default, as today): offsets are ignored and every preset plays 12 equal steps. Tuned
  presets keep "(approx.)".
- **SYNTH**: Leia sends ordinary notes and nothing else. It still reads the .scl to know the scale steps
  and shows the true cents in the preset description. Leia can write the preset's tuning out as a .scl and
  .kbm pair (SAVE .SCL) so the synth loads exactly the same thing. Safest; works with Surge XT and Live 12
  today. The synth does not follow when the preset changes; the user loads the new file.
- **MTS**: Leia sends one Scale/Octave tuning message (12 offsets, the same in every octave) to the synth
  whenever a tuned preset loads, the home key changes, or TUNING is switched on; and a 12-equal message when
  it goes back to an untuned preset or OFF. The synth then follows preset changes by itself. Only to the
  send port, never to the keyboard: the MPK225 is an input only, and Leia never sends SysEx to it.
- **MPE**: Leia gives each chord note its own channel (2 to 16), sends that channel's bend just before the
  note-on and the note-off on the same channel. Pedal, the keyboard's bend wheel and knobs go on channel 1
  (the Manager), so they reach every note. Works with any MPE synth even where MTS is not supported, at the
  cost of the synth setup and a 15-note limit (Leia's chords are at most 6 notes, so even a strum over a
  held chord fits).
- **One bend on one channel is not offered.** A chord's notes need different offsets (Rast's third is
  50 cents low but its fifth is exact), and one bend moves them all together. It is only useful for a
  shift of the whole instrument (a reference pitch such as A = 432), which no preset needs.

If a .scl has more than 12 notes to the octave (24-tone Arabic, 53-comma Turkish), or two of its notes
fall nearest the same key, Leia says so and offers SYNTH only, because its 12 keys cannot hold it.

## 4. Reading Scala files (Q225)

From https://www.huygens-fokker.org/scala/scl_format.html (.scl) and the "Mappings" part of
https://www.huygens-fokker.org/scala/help.htm (.kbm):

- **.scl**: plain text. Lines starting with "!" are comments. The first other line is the description
  (may be empty; a long one must not fail). The next is the number of notes (spaces around it allowed).
  Then one pitch per line: with a "." it is cents ("408." is valid, negative allowed); otherwise a ratio
  with one "/" ("5/4"), or a whole number meaning over 1 ("2" = 2/1). 1/1 is not listed. The last pitch is
  the octave (or other period). Text after the value is ignored. Ratios over 2^31 - 1 must still read.
- **.kbm**: in order, the map size, first and last MIDI note to retune, the middle note (where the first
  map entry sits), the reference note and its frequency (e.g. 440.0), the scale degree that is the
  octave, then one scale degree per key from the middle note, "x" for a key left silent. An "x" on the
  reference note is an error. Without a .kbm: middle note 60, reference 261.6256 Hz.
- **What Leia does with them**: turn each scale note into cents, give it to the nearest of the 12 keys
  above the home key (or the key the .kbm names), and store the difference as that key's offset. Keys with
  no scale note keep offset 0 and are "outside the scale", as keys outside a scale are today. The .scl's
  description becomes the tuning's name. A file that does not read gives a plain message and changes
  nothing. Leia reads only files the user picks with LOAD .SCL; it never fetches any.

## 5. What the user sets, and the layout cost

- MENU, MIDI group, after SEND CHANNEL, two new rows on the same six-column grid as the rows above:
  1. `-` TUNING OFF|SYNTH|MTS|MPE `+` (a stepper like KEYBOARD CHANNEL and SEND CHANNEL).
  2. LOAD .SCL... | SAVE .SCL (two half-width cells, like CLEAR LIST | EXPORT .MID). LOAD .SCL also
     takes a .kbm with the same name from the same folder if there is one. Both greyed while TUNING is OFF.
- Cost: the MENU panel grows by two rows while open. The window itself does not change height: 1.2X with
  SKETCH open stays at 705 px, inside the 728 px a 1024 x 768 screen gives. No change to the main grid.
- The SMART row's empty cell 5 (DESIGN.md exception 21) is not used: a tuning readout there would sit
  among chord controls, and the description already shows it.
- PRESET description, for a tuned preset, gains one line: "Tuning: Rast, 0 200 350 500 700 900 1050
  (exact with TUNING on)." With TUNING on, the name's "(approx.)" is shown without it.
- A user preset saves its offset table and the .scl's name. Saved settings keep the TUNING choice.

## 6. Cents per tradition

Cents from the home note; 12-equal for comparison is 0 100 200 300 400 500 600 700 800 900 1000 1100.
"Largest nudge" is the biggest difference from the nearest key (mine); every one is under 64.

| Tradition | Cents | Source 1 | Source 2 | Agree? | Largest nudge |
|---|---|---|---|---|---|
| Maqam Rast | 0 200 350 500 700 900 1050 | https://en.wikipedia.org/wiki/Jins (theory) | https://tuning.ableton.com/arabic-maqam/maqam-guide (measured: 0 204 342-356 498 702 906-911 1056-1061) | yes, within 10 cents; Turkish practice raises the third to about 380 (Wikipedia) and Schulter gives 355-370 | 50 |
| Maqam Bayati | 0 150 300 500 700 800 1000 | Wikipedia "Jins" (theory) | Schulter, https://yahootuninggroupsultimatebackup.github.io/tuning/topicId_106300.html (second step 130-157, quoting Marcus, Beyhom, Signell) | yes, the second step varies by region | 50 |
| Maqam Saba | 0 150 300 400 700 800 1000 | Wikipedia "Jins" (theory) | https://en.wikipedia.org/wiki/Arabic_maqam (Touma: steps 160, 140, 95, so 0 160 300 395) | close, 10 cents apart on the second step | 50 |
| Maqam Sikah | 0 150 350 550 700 850 1050 | Wikipedia "Jins" (theory, my reading) | none | one source | 50 |
| Hijaz | 0 100 400 500 700 800 1000 (as now) | Wikipedia "Jins" | Schulter (4, 12, 6 commas: 0 91 362 498) | no: 12-equal against a narrower second and third | 38 if the Schulter reading is used |
| Nahawand, Kurd | 12-equal | Wikipedia "Jins" | none | no numbers found | 0 |
| Byzantine soft diatonic (1st and 4th modes; Ison-like fifths) | 0 200 367 500 700 900 1067 (moria 12 10 8 12, 72 to the octave) | https://yahootuninggroupsultimatebackup.github.io/tuning/topicId_48281.html | none read in full | one source | 33 |
| Byzantine hard chromatic (Byzantine chromatic) | 0 100 433 500 700 800 1133 (moria 6 20 4) | search-result snippet only | none | not verified | 33 |
| Byzantine soft chromatic (2nd mode) | 0 133 367 500 700 833 1067 (moria 8 14 8) | search-result snippet only | none | not verified | 33 |
| Hindustani 12 notes, just ratios | 0 112 204 316 386 498 590 702 814 884 1018 1088 | https://www.swarganga.org/articles/swar | https://en.wikipedia.org/wiki/Shruti_(music) (the ratios) | yes for the ratios; sources dispute the 22 shrutis, and no per-thaat cents were found | 18 |
| Slendro | Sethares average 0 231 474 717 955 | https://yahootuninggroupsultimatebackup.github.io/tuning/topicId_6358.html (Sethares) | New Grove via the same group (0 257 494 725 969); Alves, https://pages.hmc.edu/alves/pleng.html (smallest step 214) | no single tuning: every gamelan differs; the "ideal" is 0 240 480 720 960 | 45 (to 0 200 500 700 1000; mine) |
| Pelog (Udanaram) | 0 140 264 513 678 786 962 | https://yahootuninggroupsultimatebackup.github.io/tuning/topicId_4064.html | none | one gamelan only | 40 |
| Ethiopian Tizita | 0 210 385 725 865 (steps 210 175 340 140 325) | Kimberlin 1976 (Folkways notes, snippet only) | none; Weisser and Falceto 2013 doubt fixed tunings | not verified | 35 |
| Ethiopian Bati | 0 325 535 710 1050 | Kimberlin (snippet) | none | not verified | 50 |
| Japanese Hirajoshi, In, Yo | Hirajoshi 0 200 300 700 800 (12-equal) | nominal spellings (as now) | Ando 1989 suggests koto half steps near 90 | no cents for In, Yo or Ryukyu | 10 |

The neutral steps (Rast, Bayati, Saba, Sikah) are the ones 12 keys cannot play at all; everything else
is a nudge of a scale a piano can already suggest.

Also named in Scala's archive but not read: dudon_*, slendro_*, pelog_*, fortuna_eth, indian_12 and
others. They would be the natural files for a user to load; Leia should not ship copies without checking
their licence.

## 7. Which presets become exact

With TUNING on, in tables backed by two agreeing sources:
- **New presets this makes possible** (impossible in 12 equal steps, so none exist now): Rast, Bayati,
  Saba (two sources each) and Sikah (one). Each would be a maqam preset in "Maqam, klezmer, flamenco",
  with its neutral third or second. Ajam (held out in the audit because on a piano it is just major)
  could stay out: Ajam is close to 12-equal major.
- **Kalyan, Bilaval, Khamaj, Kafi, Asavari and Bhairavi thaat, Sa-Pa drone**: exact in just intonation,
  each thaat using its 7 of the 12 swaras (the pick per thaat is mine, from the thaat's notes; no page
  lists thaat cents). Leaves their wording "raga is melodic" true: the chords are a drone and colour.

Closer, but not "exact", because the sources disagree or there is only one:
- Hijaz (approx.): two readings, 12-equal or Schulter's; offer the Schulter table as a choice.
- Byzantine chromatic (approx.) and Ison-like fifths (approx.): one source each.
- Slendro-like, drop 2&4 (approx.) and Pelog-like fifths (approx.): tuned to one measured gamelan; still
  "like", since gamelans differ by design.
- Tizita major (approx.): one snippet; leave untuned until Kimberlin or another source is read.

Unchanged (12-equal is already their tuning, or no numbers exist): Nahawand, Kurd, Freygish, Mi sheberakh,
Adonai malakh, Magen avot, Japanese In, Japanese Yo, Hirajoshi, and every non-"(approx.)" preset.

## 8. Work, in order, if approved

1. Offset table in the preset format, the .scl/.kbm reader with tests on the format's edge cases, the
   description line, and SYNTH with SAVE .SCL. No new sending.
2. MTS sending, only after one readable source for the byte layout; tested with a synth the user already
   has (nothing is installed).
3. MPE sending: per-note channels in the note sender (the exact-time STRUM sender already sends note by
   note), setup message on port open, wheel, pedal and knobs on channel 1.
4. The new maqam presets (Rast, Bayati, Saba, Sikah) and the thaat tables.
