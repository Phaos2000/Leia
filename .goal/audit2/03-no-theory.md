# 03 - no-theory: a player who knows no music theory

Angle: someone who can find notes on a keyboard but has never met scale degrees, voicings, inversions, Roman numerals or symbols like m7b5. Evidence: chords-smart-list-dark.png, chords-memory-dark.png, chords-keep-dark.png, chords-free-dark.png, chords-preset-menu-dark.png.

## 1. Findings, ranked

1. **BLOCKS - Roman numerals are the main readout, and every place that explains them uses numerals too.** Display: "FUNCTION iii7" (ChordsGui.h:1341). Tiles line 3: "iii7", "bVImaj7", "V7/V", "viiø7". List column 2: "iii7add11", "IIIsus4". Help words: "lead-in to V", "points to vi", "smooth slide to ii" (ChordFunctionLabel.h:106-116, 179, 186, 197). A new player sees a second code where they hoped for an explanation. Fix: hide numerals by default behind MENU > VIEW > SHOW CHORD NUMBERS (I-VII), off at first. With it off: the display line reads "ROLE: CALM, CAN STAND IN FOR HOME". Tile line 3 shows one role word from a fixed set: HOME, CALM, MOVE, PULL, DARK, FLOAT, OUT. Help words name the target chord instead of a numeral: "LEADS TO G", "POINTS TO Am", "SLIDES INTO Dm" (`targetChordName` already exists).
2. **BLOCKS - In the chord list, the "what it does" column is identical on every row of a group, so it cannot help anyone choose.** Every Main row on E says "soft stand-in for home" (chords-memory-dark.png), because the text depends only on the root (ChordFunctionLabel.h:103). The rows differ only in their symbols (Em7, Emadd11, Esus4, E7b9sus4), which this player cannot read. Fix: state the role once, in the group header ("ON E: CALM, CAN STAND IN FOR HOME"). Use the freed column for how each chord sounds, taken from the chord type: PLAIN, SOFT, DREAMY, OPEN, HOLLOW, TENSE, SPICY, plus the note count ("SOFT, 4 NOTES"). When a row has focus, the FOCUS line spells out the symbol: "Bm7b5 = B HALF-DIMINISHED: DARK AND TENSE, 4 NOTES".
3. **BLOCKS - KEY and KEYS sit next to each other and mean different things.** "KEY: C" is the musical key. "KEYS: Every key plays its own note" means the piano keys. The readout stacks "KEY C MAJOR / KEYS ALL KEYS". Fix: rename KEYS to "LAYOUT" (box and readout: "LAYOUT: ALL NOTES" / "LAYOUT: WHITE = SCALE"). In KEY's FOCUS help, add: "NOT SURE? LEAVE C MAJOR AND SET LAYOUT TO WHITE = SCALE: EVERY WHITE KEY THEN FITS." That is the one setting that lets this player stay in tune without any theory.
4. **CONFUSES - The four sound pickers are named in theory words or in words that suggest something else.**
   - "VOICE: Close" reads as an instrument sound. Rename it SPREAD, with the choices TIGHT, OPEN, WIDE, SMOOTH, JAZZ (for Drop-2), NO LOW NOTE (for Rootless) (SmartDisplay names, SmartChordDisplay.h:56).
   - "COLOUR: 7ths" means nothing to this player. Use PLAIN (3 NOTES), WARM (4), RICH (5), LUSH (SmartChordDisplay.h:54).
   - "RANGE: Spice" reads as octave range. Rename it CHOICES, with SAFE, SAFE + SURPRISES, ANYTHING (:57, boxName ChordsGui.h:1115).
   - "LEAD TO: Off" shows only a numeral in its box ("III", ChordsGui.h:1110). Rename it AIM AT, and show the chord name in the box ("AIM AT: Am").
5. **CONFUSES - Scale and family names are bare Greek and jazz terms.** SCALE offers Dorian, Phrygian, Lydian, Mixolydian, Locrian, Harmonic minor and Melodic minor (SmartChordDisplay.h:51). The preset menu groups by DORIAN, LYDIAN and so on (chords-preset-menu-dark.png). FAMILY offers "Altered dominant", "Quartal/Power" and "Diminished/Augmented" (ChordFamilies.h:15). Fix: keep each name and add a mood word in the menus only, so it costs no space. Examples: "DORIAN (MINOR, HOPEFUL)", "PHRYGIAN (MINOR, SPANISH)", "LYDIAN (MAJOR, DREAMY)", "MIXOLYDIAN (MAJOR, BLUESY)", "LOCRIAN (UNSTABLE)", "HARMONIC MINOR (MINOR, EXOTIC)", "MELODIC MINOR (MINOR, JAZZY)", "CHROMATIC (ALL 12 NOTES)". For FAMILY: "DOMINANT (BLUESY, WANTS TO MOVE)", "ALTERED (TENSE, JAZZY)", "SUS (OPEN, UNSETTLED)", "DIM/AUG (EERIE)", "SIXTHS/ADD9 (SWEET)", "FOURTHS/POWER (HOLLOW, ROCK)".
6. **CONFUSES - "Bass" means two things.** The BASS switch adds a low note. The list group "BASS: OTHER CHORDS WITH THIS NOTE IN THE BASS" (ChordsGuiModel.h:115) and the row text "I, 3rd in bass" (ChordFunctionLabel.h:123) mean the lowest note of the chord. Fix: header "LOW NOTE: CHORDS THAT PUT E AT THE BOTTOM"; row text "C WITH E AT THE BOTTOM".
7. **CONFUSES - WHAT FITS NEXT cells put the numeral first** ("II7sus4 D7sus4", "III quartal Equartal", chords-keep-dark.png). The name this player needs gets squeezed out. FOCUS then says "2 notes shared, 3 semitones of motion" (ChordsGui.h:1737-1742). Q125 A keeps the numeral; within that decision, put the name first ("D7sus4 II7sus4"), so the numeral is what gets cut. Replace "semitones of motion" with one word: VERY SMOOTH, SMOOTH or JUMPS.
8. **POLISH - "Equartal" reads as a word.** Root and type are run together with no space (list rows, fit cells). Write "E QUARTAL", or "E 4THS" in a cell.
9. **POLISH - Dense codes elsewhere.** The LAST line has "(2 of 26)": write "(CHOICE 2 OF 26)". Spice purposes "borrowed colour (from the parallel key)" and "modal way home" (ChordFunctionLabel.h:115, 202): write "BORROWED FROM C MINOR: DARKER" and "GENTLE WAY HOME". The caption "DOTTED = OUTSIDE THE SCALE" should read "NOT IN THE KEY" so one word is used throughout.
10. **Outside my angle, severe:** STORE (saved list) and SAVE (preset) are two words for "keep", one row apart. Rename them "ADD TO LIST" and "SAVE PRESET".

## 2. Proposed lower panel (list open)

Today: 8 rows (pin buttons, trail caption, trail cells, pedal-or-knob, preset, saved header, saved cells, what fits next).

1. RESET NOTE | RESET ALL | ALL NOTES OFF | UNDO PIN | CLEAR PINS (6 cells; ALL NOTES OFF spans 2).
2. "RECENT: CLICK = PIN" as a dim label on cell 0, then 5 recent chord cells, newest left. The caption row goes. The pinned list moves to the tile marks plus the FOCUS line. PIN LAST goes: clicking the newest cell does the same thing.
3. PRESET picker | NAME | SAVE PRESET | DELETE PRESET.
4. Saved-list header | PREVIOUS | NEXT | UNDO LIST | REDO LIST.
5. Saved cells 1-8 | ADD TO LIST.
6. WHAT FITS NEXT (name first).

Six rows: **two fewer than today**. The pedal-or-knob row moves to MENU > PEDALS AND KNOBS. It is set up once, and on an MPK225 K5 learns itself.

## 3. Remove or hide

- Roman numerals everywhere by default: the tiles, the "FUNCTION" line, list column 2 and the LEAD TO box. They stay available under MENU > VIEW > SHOW CHORD NUMBERS for theory users. They are the single largest barrier for this player and add nothing they can act on.
- The "PIN LAST" button: it repeats a click on the newest recent-chord cell.
- The trail caption row: its words fit in cell 0 of the trail row.
