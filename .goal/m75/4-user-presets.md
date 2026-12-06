# M75 reviewer 4: user-loadable presets (2026-11-29)

Main finding: user presets already exist as plain text: <Leia.exe folder>\presets\<name>.ini, key=value like leia.ini (include\ChordPresets.h). Leia rescans the folder whenever PRESET opens or the wheel moves over PRESET (tools\leia_app_win.cpp ~2903, 2978, 3032). Dropping files in a folder already works; just undocumented.

Weak spots now:
- Error only "(3 lines not understood, skipped)": no line number or reason.
- Chord names case-sensitive (maj7 ok, Maj7 not; tryParseChord in include\PcChordRouter.h); no "Cmaj9" or Roman numerals.
- choiceN lines hard to hand-write (choice5=9,0 = key 5 semitones above KEY, ninth, root position).
- No size cap in readFile.
- UTF-8 BOM not stripped (first line fails); UTF-16 fails every line.
- Hand-copied file can take a built-in's name.
- A preset cannot add a scale (only the 12 known scale words).
- "I IV vi V" sequences belong to the sketch (exact notes), deliberately not in presets.

Designs:
1. Document + harden (S): sample file + HELP part; 64 KB cap; strip BOM, refuse UTF-16 clearly; case-insensitive chord names; first bad line shown ("Line 9: unknown chord Maj7"); leia-preset=1 version line (newer = load what is understood, say "made by a newer Leia").
   Example that works today:
   chordnames=2 / tonic=Eb / scale=dorian / mode=smart / colour=9ths / voicing=drop2 / choicekeys=own / choice0=m9,0 / choice5=9,0
2. Friendlier lines (M): "Ab = Ab9" or "IV = 9" converted to choiceN on load; needs a chord-symbol reader.
3. Copy/paste (S-M): PRESET rows COPY AS TEXT (clipboard block for forums/Discord) and PASTE PRESET (checks, reports lines understood, saves; name clash -> " (2)", never overwrites).

Prior art: Scaler XML chord sets shared on forum, broken across versions (https://forum.scalermusic.com/t/how-to-share-your-chord-sets/105, https://forum.scalermusic.com/t/importing-scaler-2-chord-sets-into-scaler-3/19579); Cthulhu .fxp into a Chords folder; Captain Chords save/load, no sharing (https://mixedinkey.com/captain-plugins/how-to-guide/captain-chords/); most shared format is plain MIDI files, e.g. ~9,500 MIT-licensed (https://www.github.com/ldrolez/free-midi-chords).

Safety: data only, never code; 64 KB cap; ignore port/OFF/window lines (already); never follow paths in a file.

Recommendation: v1 = Design 1 + Design 3 (S-M). Later: Design 2, MY PRESETS group in the picker, import progressions from MIDI files / Roman numerals into the sketch (L), move folder to Documents (Program Files is not writable).
