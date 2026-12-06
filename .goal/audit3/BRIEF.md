# Adversarial review 3: Leia's PRESET drop-down and MENU (2026-11-29)

You are one of 10 independent adversarial reviewers. READ-ONLY: never edit, build, commit, run Leia.exe or any
.exe, or touch MIDI. Your job is to find what is wrong and propose something better, not to defend the current design.

## What the user said (verbatim)
"menu is awkward and i dont like how it opens leftward (although rightward would be no good either due to space).
this requires indepth spawn adversarial reviewers"

## What the user's screenshot shows (Leia at 1.2X, window 854x654 on a 1024x768 screen)
Title bar: logo left; PRESET: NONE drop-down box in the middle-right; MENU button at the far right.
Clicking PRESET opens a tall panel hanging under the PRESET box down to the window bottom, as wide as PRESET+MENU:
rows UNDO PRESET LOAD / NAME: TYPE ONE / SAVE PRESET / DELETE PRESET, then a "PRESETS" rule, USER (0) >, then a
"BUILT-IN" rule and 19 group rows with counts and a ">" arrow: JAZZ (85), GOSPEL (33), SAD (45), DREAM (30), HYMN (7),
CHANT (9), BYZANTINE (2), MAQAM (3), RAGA (6), GAMELAN (4), JAPANESE (3), FLAMENCO (4), KLEZMER (5), ETHIOPIAN (1),
HIGHLIFE (3), BOSSA (9), CELTIC (4). Hovering CHANT opens a second list to the LEFT, over the main window (covering
the chord tiles and list), with 9 long names: CHANT, DORIAN TRIADS ... QUARTAL ORGANUM, PHRYGIAN. The panel covers the
whole right half of the window; the second list covers most of the left half. JAZZ (85) would need scrolling.

## Constraints you must respect
- User screens: 1024x768 (work area 728 high). Canvas 720 px wide at 1X; sizes 1X, 1.2X, 1.5X.
- All Leia UI is Leia-drawn (pixel font, 16-colour palette), no native Windows menus.
- Eurythmy is a requirement: one declared grid and proportion, like goes with like, parts grouped by function.
  Read D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md and the column grid in ChordsGui.h.
- No DAW branding. Plain words in labels. The user dislikes the leftward cascade but says rightward has no room.

## Code (read what you need)
- D:\000 software projects\MPK225 OpenKlave\include\PopupMenuGui.h: presetPopup (~348-470), listPopup, PopupMenu
- D:\000 software projects\MPK225 OpenKlave\include\PresetMenu.h: presetMenu (groups, counts)
- D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp: runMenu (~1971), title menu (~2474-2600), preset drop-down (~2531-2600)
- D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h: layout, grid (kMargin, kGap, column pitch), MENU panel, hints (~1170)
- D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md: user guide
- Earlier reviews for tone/format: D:\000 software projects\MPK225 OpenKlave\.goal\audit2\MERGED.md

## Deliver (your final message, under ~900 words; it is all I see)
1. Findings, most severe first: what is wrong, evidence (file:line or the screenshot), why it hurts the user.
2. ONE concrete redesign from your angle, with an ASCII sketch at 1X on the 720 px canvas, saying which grid
   columns it uses, where it opens, how a 85-item group and a 1-item group look, and how keyboard and mouse wheel work.
3. What your redesign costs or breaks (be honest), and what you would NOT change.
