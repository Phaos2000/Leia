# SMART chords: ideas taken from Harmony Improvisator

Harmony Improvisator is a commercial chord plugin. We looked only at what it does as a user would (its published description and behaviour). No code, tables, text, names or artwork were copied, and the plugin binary was never disassembled or examined. Everything below is described and built in our own words, using our own music rules (`include\SmartChordMap.h`, `include\ChordFunctionLabel.h`).

## Adopted in MPK225 Chords

1. **Say what each chord does.** Every chord gets a Roman numeral from the home note (I, ii, V7/vi, subV7/V, bVII ...), lower case for minor. Why: a numeral tells you the chord's job in any key, so the list makes sense without music theory names alone.
2. **Main choices first.** The list for a note always starts with chords built on that note, then the others. Why: the most likely pick is on top; you only scroll for colour.
3. **A short purpose next to each chord** ("home", "tension, leads home", "points to vi", "borrowed colour"). Why: you can choose by ear-intent ("I want to lead back home") instead of by name.
4. **Group by what is in the bass.** A separate "Bass" group lists chords that keep the played note as the lowest note (inversions and slash chords). Why: one key still gives the same bass line while the harmony above changes, which is the usual way to make smooth progressions.
5. **Fixed, predictable order.** Groups and rows are always in the same order for the same settings, and the default chord is marked. Why: muscle memory; the chord knob steps through the same list every time.

## Not adopted yet (follow-up)

- **Aim a leading chord at a chosen target** (pick "lead to vi" and get V7/vi, subV7/vi, vii°7/vi as a set). Needs a target picker in the UI.
- **Follow the scale automatically** from what is played. Risky while playing live; needs a clear on/off and a way to see what it guessed.
- **A progression timeline** (record a sequence of chosen chords and step through it). Larger feature; Renoise's own pattern editor already covers much of it.
