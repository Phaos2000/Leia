# 19 - Retune path: how a tuning table reaches the sound

## 1. Verdict
Leia never retunes anything it sends (no pitch bend, no MPE, no MIDI Tuning Standard SysEx); the only path is a hand-saved .scl + .kbm, and the preset text "which then plays it exactly" is false in the user's own Renoise unless KEY happens to match where Renoise starts the scale.

## 2. SERIOUS

**S1. "Plays it exactly" depends on a .kbm that Renoise ignores.**
Where: D:\000 software projects\MPK225 OpenKlave\tools\presets\BuiltinPresetGenerator.h:171 (and the 9 generated copies in include\BuiltinPresets.h, lines 1987, 2009, 2031, 2241-2361); tools\leia_app_win.cpp:3371 ("Load this file in your instrument to hear the exact tuning").
What is wrong: the .scl Leia writes (include\Tuning.h:377) always puts 1/1 = 0 cents on scale degree 0, and only the .kbm (Tuning.h:396) moves degree 0 to KEY (MIDI 60 + KEY). Leia's output goes to loopMIDI and into Renoise. Renoise's built-in Scala loader takes the .scl only, offers no Key for a microtuning, and tunes samples only, not plugin or MIDI instruments. So with KEY = D and Rast, if Renoise starts the scale on C, the third Leia plays (F sharp) sounds as a plain F sharp, while E is pulled 50 cents flat. Nothing in Leia warns about this.
Evidence: tutorials.renoise.com/wiki/Instruments ("Load Scala Tuning…" takes a .scl; no Key option for microtunings; affects samples only); KVR news 8 July 2025, kvraudio.com/news-print.php?id=64280 (Scala support, no .kbm mentioned). Where Renoise puts 1/1 (C?): one source only, not confirmed.
Fix: (a) also write the .scl already rotated to C, so it needs no .kbm: for pitch class p above C, cents = 100p + offset((p - KEY) mod 12), minus C's own offset so 1/1 = 0 (the whole scale shifts by that offset; the intervals stay exact). (b) Reword to "an instrument that loads both the .scl and the .kbm (for example MTS-ESP Mini, oddsound.com/mtsespmini.php) plays it exactly; Renoise's own Scala loader tunes samples only and ignores the .kbm".

**S2. "The tuning table carries them for the synth" (BuiltinPresetGenerator.h:212-213, tMaqamTuned).**
What is wrong: nothing is carried. include\PcChordRouter.h:352-353 and Tuning.h:2-9 both say nothing is sent; loading a tuned preset changes no sound until the user runs MENU > MIDI > SAVE .SCL and loads the files in the instrument by hand. Evidence: the code itself (only pitch-bend reset/passthrough at PcChordRouter.h:902-916, 952-974; no MTS or bend generation anywhere in either file).
Fix: "a tuning table you can save (SAVE .SCL) and load into your synth; Leia itself plays 12 equal steps".

## 3. MINOR
1. Changing KEY after SAVE .SCL leaves the instrument's .kbm pointing at the old KEY, with no reminder (leia_app_win.cpp:1158-1162 says only "Key: X"). Fix: when a table exists, add "; SAVE .SCL again for your instrument".
2. In-app HELP (include\HelpText.h) never mentions tuning, LOAD .SCL or SAVE .SCL; only docs\PC_CHORDS_GUIDE.md:179 does. Fix: add the guide's paragraph.
3. docs\PRESET_LIBRARY.md:176-177 lists 16/9 and omits 45/32, but justKeys (BuiltinPresetGenerator.h:181-182) uses 9/5 (1017.6 cents, the "1018" in the descriptions) and 45/32 (590 cents, Kalyan). Fix the doc list to match the code (whether 16/9 or 9/5 is right is for the raga auditors).
4. Tuning.h:160 lets a key move up to 63.99 cents, so two neighbouring keys can cross (key 1 at 160, key 2 at 140); sclText then writes pitches out of order. Limit to 50 cents, or refuse crossings.

## 4. Checked and correct
- Pitch-bend maths, 14-bit rounding, per-channel chord limits: do not apply; Leia sends no bend for tuning. Because retuning happens in the synth by note number, every note of a chord gets its own key's cents, which pitch bend could not do.
- .scl text: 12 notes, 3-decimal cents (error under 0.0005 cents), 1200.000 period, keys outside the table at 100 per step.
- .kbm: map size 12, notes 0-127, middle = reference = 60 + KEY, frequency = 440 x 2^((n-69)/12) to 6 decimals, octave degree 12, degrees 0-11. The octave of the middle note does not matter.
- docs\PRESET_LIBRARY.md:179-184 and docs\PC_CHORDS_GUIDE.md:179 honestly say Leia sends 12 equal steps.
