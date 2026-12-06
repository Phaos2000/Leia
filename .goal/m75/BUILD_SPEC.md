# M75 build spec (2026-11-29)

User decisions (Review): Q177 = C (presets, user presets, cheap community asks, new 7-note scales, engine work for 6-note chords and bigger scales; "i love messiaen! look at other catholic music"), Q178 = C (microtuning dropped), Q179 = A (any scale size 5 to 10 notes, all 7 Messiaen modes). Research: .goal\m75\MERGED.md, 3-scales-progressions.md, 4-user-presets.md, 5-community-requests.md, 6-catholic-music.md (same folder).

Rules for every job: one writer at a time; grid symmetry and eurythmy (TECH-WIKI design\EURYTHMY_DESIGN_NECESSITY_20261121.md); plain words, sentence case in HELP, capitals on controls as now; no DAW names; tests with fakes; never send MIDI or SysEx to the keyboard; never open research\; one commit per job (Phaos identity, Co-Authored-By line); copy the exe to local-test\Leia.exe only while Leia is closed, keep Leia.previous.exe, check the hash; TRY note in .inbox\incoming\<job>.md; HELP and docs\PC_CHORDS_GUIDE.md updated for anything a user sees. Saved settings and preset files from older builds must still load (scale words unchanged; new words only added).

## Job 1: leia-scales-engine
Code pointers: include\PcChordRouter.h (ScaleMode, kScaleWords ~77, kScaleLongNames), include\ChordEngine.h (voicing semitone[5] ~34), include\ChordMemory.h (MemoryItem::kMaxNotes = 6), include\ChordsGui.h (SCALE drop-down ~1647).
1. Scales as pitch sets of 5 to 10 notes (12 stays the chromatic special case). Existing 12 scales unchanged in sound.
2. Chords up to 6 notes end to end (engine, voicings, chosen-chord lines, memory, export, chord namer). 5-note voicings unchanged.
3. Chord building in non-7-note scales: stacking every second scale note fails in symmetric scales (mode 2 gives only diminished 7ths, whole-tone only augmented). Rule: build each degree's chord from the nearest scale notes to a third-stacked target (3 or 4 semitones), preferring a perfect fifth when the scale has it; document the rule in the guide. Presets may still choose chords by interval.
4. New scales (words for files in lower case with hyphens):
   - Harmonic-minor modes: Locrian natural 6, Ionian sharp 5, Dorian sharp 4, Phrygian dominant (0 1 4 5 7 8 10), Lydian sharp 2, altered diminished.
   - Melodic-minor modes: Dorian flat 2, Lydian augmented, Lydian dominant (0 2 4 6 7 9 10), Mixolydian flat 6, Locrian natural 2, altered (0 1 3 4 6 8 10).
   - Harmonic major (0 2 4 5 7 8 11), Hungarian minor (0 2 3 6 7 8 11), double harmonic (0 1 4 5 7 8 11), Okinawan (0 4 5 7 11), blues (0 3 5 6 7 10).
   - Whole tone (0 2 4 6 8 10), diminished half-whole (0 1 3 4 6 7 9 10) and whole-half (0 2 3 5 6 8 9 11).
   - Messiaen modes 1-7: 1 = 0 2 4 6 8 10; 2 = 0 1 3 4 6 7 9 10; 3 = 0 2 3 4 6 7 8 10 11; 4 = 0 1 2 5 6 7 8 11; 5 = 0 1 5 6 7 11; 6 = 0 2 4 5 6 8 10 11; 7 = 0 1 2 3 5 6 7 8 9 11 (check each against https://en.wikipedia.org/wiki/Mode_of_limited_transposition). Modes 1 and 2 may share the engine's whole-tone / diminished entries but appear under both names.
   - Locrian is already in the engine: make sure it is choosable.
5. SCALE drop-down grows from 12 to about 40: group it with CHORDS FOR-style bands (CHURCH MODES, MINOR, HARMONIC MINOR MODES, MELODIC MINOR MODES, PENTATONIC AND BLUES, SYMMETRIC, MESSIAEN, OTHER), same list look as 86589ae, keyboard and wheel use unchanged.
6. Tests: every scale's pitch set, chord per degree in mode 2, mode 3, whole tone, 6-note chord through to MIDI out and .mid export, old settings files load unchanged; self-test pictures of the grouped SCALE list at 1X, 1.2X, 1.5X.
7. Notes from the preset audit (.goal\preset-audit.md section 2, Q213 = A; notes only, nothing built yet):
   - Proposed additions to the list in item 4: Ukrainian Dorian (harmonic minor mode 4, steps 1 2 b3 #4 5 6 b7, 0 2 3 6 7 9 10; the same notes as "Dorian sharp 4" above, so list it once under one name with the other in brackets), and three Japanese five-note scales: In (1 b2 4 5 b6, 0 1 5 7 8), Yo (1 2 4 5 6, 0 2 5 7 9), Hirajoshi (1 2 b3 5 b6, 0 2 3 7 8).
   - List once, not twice (same notes, same home): Whole tone = Messiaen mode 1, shown as "Whole tone (Messiaen 1)"; diminished half-whole = Messiaen mode 2, shown as "Diminished, half-whole (Messiaen 2)"; Phrygian dominant = harmonic minor mode 5 = Hijaz, Freygish and Spanish Phrygian on a piano, shown as "Phrygian dominant"; Lydian dominant = melodic minor mode 4, shown as "Lydian dominant"; double harmonic = Byzantine "hard chromatic" = Hijaz Kar on a piano, shown as "Double harmonic". Whole-half diminished has the same notes as half-whole but a different home, so it stays a separate entry.
   - Messiaen modes 3 to 7 (9, 8, 6, 8 and 10 notes; dense chords) go last in the SCALE list, after every other scale.
   - Presets that become exact (drop "(approx.)" or the "Phrygian with a major home chord" stand-in) once these exist: Phrygian dominant makes Hijaz, Freygish, Byzantine chromatic, both Andalusian cadences, Phrygian dominant 7ths and Flamenco 7b9 exact; Ukrainian Dorian makes Mi sheberakh exact; In, Yo and Hirajoshi make Japanese In, Japanese Yo and Hirajoshi exact. A settings file naming the old preset must still load (kBuiltinOldNames in include\ChordPresets.h).

## Job 2: leia-presets-m75 (after job 1)
Presets in include\BuiltinPresets.h, listed in docs\PRESET_LIBRARY.md with a source each. Most beautiful first; each preset says in its description what it is and where it comes from.
- Bread and butter: 12-bar blues (dominant 7ths on I, IV, V, blues scale), pop group (I-V-vi-IV, vi-IV-I-V, 50s), gospel 7-3-6 and 3-6-2-5-1, Picardy third, Locrian, a plainly named major pentatonic, So What voicing (0 5 10 15 19), Kenny Barron minor 11 (6 notes).
- Own flavour: Royal Road, chromatic mediants (film), Coltrane changes, line cliche, Mu major, diatonic planing, whole-tone planing, Lydian dominant, harmonic major, Hungarian minor, double harmonic, Okinawan.
- Catholic sacred music (6-catholic-music.md): Messiaen chord of resonance (mode 3, 0 4 7 9 14 18), Messiaen added sixth and sharp fourth (0 4 7 9 18), Messiaen mode 2 dominants (0 4 7 10 13 on roots 0 3 6 9), Messiaen chord on the dominant (step 5: 0 4 10 14 17 21), Messiaen mode 5 chord in fourths (0 6 11 17 22 28, keep within MIDI range), fauxbourdon 6-3 chain (home 0 7 12), Allegri-style falsobordone (Phrygian cadence iv6-V, Picardy home), Gorecki wide Aeolian, Lauridsen added second (0 3 8 10), organum over a drone only if a held drone fits the engine cheaply (else leave out and say so). Group name for these: SACRED (no denomination in the group name; each description names the composer or practice). Tintinnabuli: Part is Orthodox; include under SACRED only with that stated, or leave out.
- Fix PRESET_LIBRARY.md: today's "Phrygian dominant" presets are Phrygian with a major home chord; rename or move them onto the real Phrygian dominant scale.

## Job 3: leia-user-presets
4-user-presets.md, Design 1 + Design 3: sample file and a HELP part; "leia-preset=1" first line (newer = load what is understood, say "made by a newer Leia"); chord names in any case; clear first error ("Line 9: unknown chord Maj7"); strip the UTF-8 byte-order mark, refuse UTF-16 clearly; 64 KB cap; never follow paths in a file; new scale words work in files. PRESET gets COPY AS TEXT and PASTE PRESET (checks, reports lines understood, saves; a clashing name gets " (2)", nothing overwritten). Folder stays next to Leia.exe for now.

## Job 4: leia-community-cheap
- Strum: direction (up, down, alternate) and speed, next to today's strum on/off, on the grid.
- Humanize: small timing and velocity spread, louder top note; off by default.
- Name the chord the player plays (also in OFF mode), reusing the chord namer.
- BASS on its own MIDI channel (optional).
- FAQ part in HELP and the guide: works with any MIDI keyboard and output; Windows only; no plugin version (and why); how to record Leia in a music program; arpeggiator: put the music program's own arp after Leia.
Before building controls, draw the placement as a mockup and send it to the parent as an ask (grid, eurythmy).
