# Adversarial new-user review of Leia (2026-11-28) - shared brief for all 20 reviewers

## What Leia is
A Windows tray app. You play a MIDI keyboard; Leia turns notes into chords (modes OFF / SMART / FREE, key, scale, voicing) and sends them out through a virtual MIDI port (loopMIDI) that any music program records from. Window drawn by Leia itself: 16-colour palette, bitmap pixel font, all-capital labels, one grid. Sizes 1X (720 x 640 canvas), 1.2X, 1.5X, 2X, 3X, 4X.

## Why this review
The user (owner) wrote, about the lower part of the window (pins row, pedal-or-knob row, presets row, saved list, what fits next):
- "save is not clear. does it save presets? and then there is saved list - how does that even work/ the controls arent clear at all"
- "this whole section is super confusing" (screenshot: `C:\Users\Admin tempt\.claude\review\MPK225\img-M54-1.png`)
- "imagine being a brand new user - it makes almost no sense"
- About the play pad: "it covers a lot of space and actually kind of defeats the point: if i want to enter notes into a sequencer, focus on play pad is lost"
- "zoom 1.2x is not available for me" (screens 1024 x 768, usable height 728) and "the list being open is indeed too big at that size"
- "i dont think we should grey out the sizes. let users choose." and "leia should remember chosen size"
Asked to attack it hard: what would make no sense to someone opening Leia for the first time, and how to fix it.

## Decisions already made (do not reopen; design around them)
- HELP: a MENU item opens a Leia-drawn help window; the written guide is rewritten in plain words, with loopMIDI install steps.
- Play anywhere: Scroll Lock toggles; the two PC-keyboard note rows play whatever window is in front (only those keys are taken); the pad shrinks to a thin strip (on/off, octave, chord) or hides; tray icon shows on/off.
- Every size always choosable; overflow is reported in the status line; at a size that fits only with the saved list shut, opening the list drops to 1X and shutting returns.
- Target: 1.2X must fit a 1024 x 768 screen with the list OPEN: today 741 canvas + 29 title bar = 770 > 728. Each row is 22 px at 1.2X, so the lower part needs TWO ROWS FEWER (or equivalent height).
- Host-neutral wording; never name a music program or brand in the UI. Plain words, no jargon. All capitals.
- Eurythmy is a requirement: one grid, one proportion, like with like, parts grouped by function. Read `D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md`.

## Material
- Rendered window images (the real drawing code): `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups\` - start with chords-memory-dark.png (list open), chords-memory-closed-dark.png (shut), chords-presets-dark.png, chords-keep-dark.png (pins), chords-learning-dark.png, chords-smart-list-dark.png, chords-menu-dark.png, chords-saved-cell-menu-dark.png, the -1.2x- versions, and pad-*.png for the play pad. View them with the Read tool.
- User guide: `D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_GUIDE.md`.
- Layout and drawing: `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h` (Metrics, rows, labels); app: `D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp`; pad: `include\PlayPadGui.h`.
- Earlier audits (do not repeat settled points unless still broken): `docs\AUDIT_2026-11-28.md`, `.goal\audit\DRAWER_REVIEW.md`.

## Rules
- READ-ONLY. Do not edit any project file, do not build, do not run Leia or any .exe, never send MIDI, do not open `research\`. The only file you write is your own report.
- Attack from your assigned angle only, but say so if you see something severe outside it.
- Be concrete: name the exact label, row, image or file:line, what a brand-new user would think or do, and the exact fix (new label text, new grouping, move, remove).

## Report
Write `D:\000 software projects\MPK225 OpenKlave\.goal\audit2\<your number>-<your slug>.md`, under 900 words:
1. Findings, ranked, each tagged BLOCKS (a new user cannot work it out), CONFUSES, or POLISH.
2. Proposed lower panel (if your angle bears on it): row by row, top to bottom, with each row's contents and labels, and the total row count compared with today.
3. Anything you would remove or hide entirely, and why.
Then reply to the parent in at most 120 words: your top 3 findings and whether your layout saves two rows.
