# chords-preset-picker (2026-11-27)

Branch claude/chords-preset-picker-74ac8a, one commit (c4886f3) on top of e08b098 (development/v0.2-chord-pipeline). Not pushed.

## What changed
- PRESET opens a top menu: USER (n) with the saved presets only ("(none yet)" greyed when empty), a line,
  then one pop-out per built-in group with its count (Jazz 85, Gospel 33, Sad 45, Dream 30 ... Celtic 4).
- No pop-out holds more than 24. Big groups split by sub-type (the scale, then Lead-ins, then Parallel chords);
  Jazz: Major 10, Dorian 10, Lydian 10, Mixolydian 10, Minor 10, Melodic minor 10, Lead-ins 4, Parallel chords 21.
  USER and anything else over 24 split into name ranges ("A-G" ...). Entries are alphabetical.
- Check marks on the current preset and every pop-out on the way to it.
- Mouse wheel over PRESET loads the next/previous preset (USER first, then built-ins in menu order), wraps,
  status line names it. Wheel up = previous.
- SAVE asks "With KEY" or "Without KEY" (Q72 = A). Without KEY drops only the tonic= line. Old presets with a KEY load as before.
- d144fc2 (chords-preset-library branch) is folded in, ported to tools\leia_app_win.cpp: SAVE and OVERWRITE open the
  With KEY / Without KEY menu through popupUnder, with the default ticked (a saved preset keeps its form, a new one
  keeps the KEY); closing the menu saves nothing; Enter in NAME saves the default way without the menu.
  presetText(r, withKey) writes "# No KEY: plays in the KEY the window is set to." instead of tonic=;
  presetTextHasKey reads CRLF files too. Loading says "(no KEY: plays in <KEY>)". The self-test drives the menu
  with g.testPick; tests\test_chords_gui.cpp checks the exact no-KEY text.
- tools\chords_gui\check_palette.js skips the two menu pictures (Windows draws its own menus in its own colours).
- Pins untouched (Q74 = A). Liked chords unchanged.
- Pictures: design\chords-gui\mockups\chords-preset-menu-light.png and -dark.png.
- Docs: docs\PRESET_LIBRARY.md ("The PRESET picker"), design\chords-gui\DESIGN.md.
- Checks: all 6 test programs, the Leia self-test and the palette check pass.

## Limits
- Not verified: the wheel inside an already open native menu. Windows normally does not move the highlight in a
  menu that does not scroll; the wheel works on the PRESET button itself.
- Windows native menus stay light in the dark theme, so the dark picture shows a light menu over the dark window.
- The pictures are composed from the Windows theme's own menu parts at 96 DPI, not a screen capture.
- Name ranges can share a letter at the edge ("A-G" then "G-M") when many names start with the same letter.

No questions.
