# Round 3 critic brief (2026-11-29)

You are one of 7 adversarial critics of a proposed layout for the main window of Leia (a Windows app that turns MIDI keys into chords). Find what is wrong; do not praise. Pictures only: nothing is built yet.

## Rules
- Read only. Write only your own report file: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\r3\critic-<lens>.md (under 450 words).
- Never open anything under D:\000 software projects\MPK225 OpenKlave\research\. Do not run any .exe, do not build.
- Plain words, pixel numbers and file:line references so findings can be checked.

## Read
- The spec this round drew: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\SECTIONS-SPEC-r3.md
- Round 2 findings it was meant to resolve: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\r2\CRITIC-NOTES.md
- The drawer's report (heights, band and row y, choices it made): D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-sections-r3.md
- The 11 pictures in D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\r3\ (r3-smart|free|off-grey at 1x-dark, 1x-light, 1.2x-dark; r3-smart-1.5x-dark; r3-free-snap-1x-dark). Open every one with the Read tool and zoom into detail by reading carefully.
- Today's window for comparison: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups\ (pick the matching smart/free/off pictures) and the code in D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h, design\chords-gui\DESIGN.md.
- Grid and eurythmy rules: D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md (the user's standing requirement: one grid, one proportion, like with like, grouped by function).

## Already decided (do not reopen)
Marker Y (centred band labels on the centre split); one section mark for the whole window; head and footer carry no band; 13 chord rows kept; 1.2X need not fit a 768 px screen; 1X with frame at most 728; OFF greys KEY, SCALE, PLAY, STRUM and tiles; SMART and FREE share one row; no TUNING switch.
Known pending change (not drawn): TEMPO and TAP in MENU > MIDI grey whenever CLOCK IN is a port.

## Report
1. Verdict in one line: is round 3 ready to build, yes or no?
2. SERIOUS: things that must change before building. Each: picture name and pixel area (or file:line), what is wrong, the concrete fix.
3. MINOR: at most 5.
4. Round-2 findings in your lens that are now resolved (one line each), and any that are not.
Then reply to the parent with only the verdict line, the counts, and each SERIOUS finding in one line.
