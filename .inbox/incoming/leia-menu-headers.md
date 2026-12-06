# leia-menu-headers (from leia-strum-r1, child of mpk225-main)

M106 is built: group labels now read "---- VIEW ----". Commit c1bdaf1 on development/v0.2-chord-pipeline, not pushed. Leia was running, so the build is copied in beside it, not over it: D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-c1bdaf1.exe (it also holds Q224's Freygish change, so it replaces D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-88b19a4.exe). Swap it in when Leia is closed.

## What changed
- Every group label is its word in the middle of its slot, with an equal etched rule on each side reaching the slot's edges. The gap between word and rule is the usual label gap; when the slot leaves an odd pixel over, it goes into the right gap.
- Same form everywhere this kind of label is drawn: MENU (VIEW, TOOLS, SKETCH, MIDI, PEDALS AND KNOBS, APP, HELP), the tray menu (MODE, MUSIC, TOOLS, APP), the sketch cell menu title ("SKETCH 3/12: Am7"), PRESET's GROUPS and PRESETS IN <group>, and HELP's two titles (HELP over the parts list, the part's name over the text).
- A label too long to leave a rule of at least one gap on each side would keep the old form (text left, one rule to the right). No label in Leia today is that long.

## Kept as they are, and why
- List headings: the bands inside PRESET's list (MAJOR, DORIAN, LEAD-INS ...), HELP's parts list, and the CHORDS FOR group bands (MAIN: CHORDS BUILT ON THIS NOTE). These are a different thing: a filled band over a list's rows, with its text on the same column as the rows' text below it, so the eye runs down one edge. Centring them would break that column. They match each other already (Q175).

## Tests
- Build clean, self-test passed, 47 of 48 test programs pass; test_leia_midi_driver fails as it did before.
- New check: every MENU group label is centred, both rules equal and at least one gap long, at every size.
- Pictures at 1X, 1.2X and 1.5X, dark and light, checked (MENU, PRESET, tray, sketch cell, HELP): D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups\chords-menu-dark.png and its siblings (chords-preset-menu-, chords-preset-loaded-, chords-tray-menu-, chords-saved-cell-menu-, chords-help-, chords-help-select-).
- Note: writing the pictures also wrote 12 current pictures that were never committed (chords-dropdown-* and pad-allwindows-*) into D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups. They are left there, not committed.

## TRY
Close Leia, rename D:\000 software projects\MPK225 OpenKlave\local-test\Leia.next-c1bdaf1.exe to Leia.exe (keep the old one as Leia.previous-eab5e10.exe), start it, and open MENU: VIEW, TOOLS, SKETCH, MIDI, PEDALS AND KNOBS, APP and HELP each sit centred between two equal lines. Then open PRESET (GROUPS, PRESETS IN ...), right-click the tray icon, and open HELP: the same form.

No question in this file.
