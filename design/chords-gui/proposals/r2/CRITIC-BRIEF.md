# Critic brief, layout round 2 (2026-11-29)

You are one of about ten adversarial critics of a proposed redesign of the chord block in Leia's main window. Leia is a Windows tray app that turns MIDI keys into chords and is drawn with GDI in a retro, bevelled, fixed-grid style. Your job is to find what is wrong, not to praise. Read only: do not edit, create or move any file, and do not run Leia.

## What the user said (in their own words)
- "the visual balance is all fucked up now. and why would rate need such an obnoxiously wide drop down?"
- An early grid picture "looks very chaotic".
- "the problem with the layout is that nothing is demarcated. its a bunch of different and sometimes related sometimes unrelated functions all stuck in the same area"
- "layout issue needs hardcore adversarial rounds and rounds of scrutiny"
- Standing rule: everything on one declared grid; grid symmetry and eurythmy are requirements, not polish. See D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md

## Read these
- The spec the pictures follow: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\SECTIONS-SPEC-r2.md
- The drawer's report (heights, misfits, its vote): D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-sections-r2.md
- The 15 pictures (open each with the Read tool): D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\r2\
  - r2-X-*, r2-Y-*, r2-Z-* at 1X dark for SMART, FREE and OFF: three ways of marking the sections (X caption row with rule, Y centred label between etched lines, Z frame with title in its top edge).
  - r2-Y-* also at 1X light and 1.2X dark.
- Today's layout for comparison: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups\ (the chords window pictures; pick the main-window ones).
- The design rules: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md
- Code if you need it: D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h

## Already decided (do not reopen)
- SMART and FREE share one section that shows only the lit mode.
- CLOCK IN, TEMPO and TAP live in MENU > MIDI, not in the block. A coming change removes WITHOUT CLOCK: SYNC TO TEMPO on means RATE in note values, off means RATE in milliseconds.
- No VST3 work, no song names in presets.

## Report format (under 450 words)
1. Verdict in one line: is this clearly better than today, and which marker (X, Y or Z) wins, if any.
2. SERIOUS findings: things the user would still call chaotic, unbalanced, undemarcated or oversized, or that break the grid. Each with the picture name, what exactly is wrong (pixel positions if you can), and a concrete fix.
3. MINOR findings, same form, at most five.
4. One thing that must not be lost in the next round.
Plain words, no jargon or codenames.
