# Q174: PRESET style - 10-reviewer review, merged (2026-11-29)

Pictures: rendered from 13622b6 by the self-test into the scratchpad (snap1362). Reviewers read pictures and code only.

## Verdicts
- Coherence: C - lists you pick from = plain rows; things you press = framed cells.
- Speed of use: C - same rule. Warns A would bring back the wall of cells.
- Hardware look: C - put the list on Leia's green screen (LCD), like CHORDS FOR, with tabs at its side (Korg Triton style).
- Legibility: C - same rule as coherence; fix contrast cues.
- Grid: A, but says every fix applies to A or B alike; the pitch is already right.
- Case for A: A built from the CHORDS FOR list style (sunk box, plain rows); admits the real fault may only be red fills and edges.
- Case for B: B for lists only = the same rule as coherence.
- Light theme: A, with the preset list on the green screen like CHORDS FOR.
- Larger sizes: A, but says the faults are number fixes that do not decide A vs B.
- Code cost: C - one routine already draws every pop-up list; drop-downs plain = one line.

Majority: one rule by what a thing does (6 of 10 directly; the A votes mostly ask for CHORDS FOR's list look, which is the same rule). Nobody wants MENU turned into plain rows. Nobody wants the preset list back as a wall of framed cells.

## Agreed fixes (whichever direction)
1. Heading bands (MAJOR, DORIAN) stop using the title bar's red / navy. Use the CHORDS FOR band look ("MAIN: ..."). In dark the red band is only 1.21:1 against the panel and nearly vanishes for red-blind eyes; in light the navy is the heaviest thing on screen. The chosen group tab must not look the same as a heading band.
2. Keyboard cursor: the same focus ring as the rest of Leia (now only a light band, 1.5:1). Hover and cursor must be distinguishable.
3. One left edge: drop the indent under headings; heading text, row text and bands all start on one line (now 4 different text starts).
4. The edge line joining the tab: 1 px in the gap, or gone (now 2-3 px, the only 3 px stroke in Leia at 1.5X). Unchosen group bands stop at the gap.
5. One scroll bar for every list incl. CHORDS FOR: same width at every size (from the size table), same right edge, minimum thumb length; thumb not orange (orange means "on" in Leia) - a raised bevelled cap like a fader.
6. GROUPS and PRESETS IN: MENU's caption with a rule line (code asks for it, pictures show none).
7. Loaded preset: the ">" mark CHORDS FOR uses (or the lamp outline on every row).
8. Long groups: repeat the current heading band in the top row while scrolled.
9. Drop-down lists and the HELP part list draw as the same plain list (code: listPopup in.plain = true; helpPopup tab column; help text moves in by the text inset).
10. A self-test snapshot with a loaded preset, and pictures of a drop-down and HELP.
