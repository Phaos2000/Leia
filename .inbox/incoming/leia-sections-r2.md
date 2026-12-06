# leia-sections-r2 (under [WORK:leia-queue-3]), 2026-11-29

Pictures only. No commit, Leia unchanged. Folder: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\r2\
- X, Y, Z at 1X dark: r2-<X|Y|Z>-<smart|free|off>-1x-dark.png (9)
- Best (Y), extra: r2-Y-<smart|free|off>-1x-light.png and r2-Y-<smart|free|off>-1.2x-dark.png (6)
- SMART: SYNC TO TEMPO on, RATE 1/16. FREE: SYNC off, RATE VELOCITY. OFF: PLAY and STRUM live.
- Drawn by a scratch program (not in the repo) on top of the real render(), with drop-down right margin = arrow + 4 (17 px at 1X, 19 at 1.2X).

## Window heights (canvas only; today 609 at 1X, 705 at 1.2X)
| | 1X | 1.2X |
|---|---|---|
| X caption rows | 666 | 771 |
| Y centred group labels | 638 | 739 |
| Z frames | 634 | 735 |

None fits a 728 px usable screen at 1.2X, even as bare canvas; with the window frame (about +39) Y needs about 778 and Z about 774. I could not tell whether "728" is canvas or includes the frame: the numbers above are canvas only. To fit 1.2X, about 11 px (Y) or 7 px (Z) must come off somewhere else, or the extra markers must be thinner.

## Values that do not fit their cells
- RANGE (1 cell): "CHROMATIC" (the short form of "In key + chromatic") needs 53 px, has 51 at 1X (62 vs 61 at 1.2X); it shows as "CHROM...". Fix: a shorter word, or RANGE in 2 cells.
- Everything else fits. Longest values at 1X, needed / available: SCALE "MAJOR PENTATONIC" 95/169 (2 cells); EXTENSIONS "11THS & 13THS" 77/139; FAMILY "DIMINISHED/AUGMENTED" 119/163; VOICING "VOICE LEADING" 77/157; KEYS "ALL KEYS PLAY THEIR OWN NOTE" 167/175; DIRECTION "DOWN: HIGH TO LOW" 101/145; LENGTH box "RING"/"STEP" 23/45; RATE box "1/256T" and "VELOCITY" fit 1 cell (57); KEY 11/63.
- LEAD TO: drawn in 2 cells (idx 3-4, idx 5 empty). Its longest full value "VII° (Bdim)" is 65 px, available 157 in 2 cells, so 3 cells gain nothing.

## Best: Y (centred group label between etched rules)
- Reads as headings at a glance in both themes; the sections are clearly separated without boxing anything.
- Z is 4 px shorter, but its 1 px R_FACE_LO frames almost vanish on the dark face, and the titles sit cramped in the 15 px gaps.
- X is 28 px taller than Y and its left captions with rules repeat the old "label row" look.
- Cost of Y: each label band (12 px at 1X, 14 at 1.2X, plus the 4 px gap) is not a whole row pitch, so the rows under each label sit off the 19 px row grid (22 at 1.2X). Making each band a full pitch would add 28 px (1X).

## Gamelan question
None were added. The library before the groups change already had 4 Gamelan presets: "Slendro-like, open (approx.)", "Slendro-like, white keys", "Pelog-like fifths (approx.)", "Gamelan quartal shimmer". The plan's count of 2 was an undercount. One was renamed in f4284cb: "Slendro-like, open (approx.)" is now "Slendro-like, drop 2&4 (approx.)" (D:\000 software projects\MPK225 OpenKlave\tools\presets\BuiltinPresetGenerator.h line 411).

## Earlier items
Preset groups (f4284cb) and the Q252 tuning change (811b59b) were already done; nothing more owed. Nothing pushed.

Question for the user: which marker goes forward (recommended Y), and how should 1.2X fit 728?
