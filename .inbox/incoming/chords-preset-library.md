# chords-preset-library (M19-M22, Q65=A) — done, commit 1e1ad99

Branch claude/chords-preset-library-48b8a0. 253 built-in presets, made by rule from our engine, ship
inside the exe. Four checks pass (router tests, GUI tests, app self-test, palette). Not pushed or merged.
Details: D:\000 software projects\MPK225 OpenKlave\.claude\worktrees\chords-preset-library-48b8a0\docs\PRESET_LIBRARY.md

What you get: 17 groups (Jazz 85, Gospel 33, Sad 45, Dream 30, Hymn 7, Chant 9, Bossa 9, Raga 6,
Klezmer 5, Gamelan 4, Flamenco 4, Celtic 4, Maqam 3, Japanese 3, Highlife 3, Byzantine 2, Ethiopian 1).
54 sad, 46 ethereal, 29 both. No KEY line: they play in the current KEY. Read-only, DELETE refused.
In the PRESET popup they follow your saved presets as "Group: name" (one long flat list for now).
Band name appears only in the doc; Dream names are song titles or coined words; the doc says a title
implies nothing about that song's chords. Non-12-step traditions are marked "(approx.)".

## Questions
Q1. Better picker (layout untouched here). Which for the grid rework?
    A) grouped submenus (SAVED, then one per group)
    B) scrolling list with group and mood columns plus a type-to-filter box
    C) keep the flat list
Q2. Should SAVE AS also offer to save a user preset without its KEY (like the built-ins)?
    A) yes, a "no key" option when saving   B) no, user presets always keep their KEY

## Notes (no answer needed)
- 21 near-duplicates merged; the kept preset lists both traditions ("Also: ..."). Examples: Freygish =
  Hijaz (same scale), Ajam = Amen cadence, Celtic fifths = Organum fifths. Full list in the doc.
- Two modes of one scale are kept apart, not counted as transpositions (home sits on a different chord).
- A true pedal bass is impossible in the engine (bass follows each chord root); drones use 5 or sus.
- Thin sources: highlife harmony barely documented (3 plain presets); no sourced chord analysis of the
  band exists (interview says texture over notes). Bhairav thaat and Ethiopian bati/ambassel/anchihoye
  left out (notes not checkable).
- TECH-WIKI note added: D:\000 software projects\TECH-WIKI\project-knowledge\MPK225_CHORDS_PRESET_STYLE_SOURCES_20261122.md

Q2 ANSWERED (2026-11-27): A. Done in commit d144fc2 on claude/chords-preset-library-48b8a0: SAVE/OVERWRITE menu "With KEY" / "Without KEY".
