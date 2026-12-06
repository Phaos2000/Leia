# leia-strum-balance (done under [WORK:leia-queue-3]), 2026-11-29

Pictures only (1X dark), no commit, no change to Leia. Each picture shows the block twice: SMART on with SYNC TO TEMPO off ("RATE: 2000 MS") and FREE on with SYNC TO TEMPO on ("RATE: 1/16").

Every layout has these:
- SMART and FREE share one row that shows only the mode that is on (Q242 A). The window is 19 px shorter: 590 px at 1X instead of 609.
- RATE takes one cell. The box has room for 9 characters after "RATE:", and the longest values are "VELOCITY" (8), "2000 MS" (7) and "1/256T" (6).
- SYNC TO TEMPO sits in its own cell beside RATE. Settings come first and the on/off switches go on the right (BASS, LATCH; SYNC TO TEMPO, STRUM; SNAP TO KEY in cell 5).
- CLOCK IN, TEMPO and TAP stay in MENU > MIDI. They are set up once per music program, not touched while playing. SYNC TO TEMPO is the only tempo control in the block. With it on, RATE uses the tempo from CLOCK IN or, without a clock, TEMPO. Today RATE switches to note values by itself whenever there is a tempo; the switch would replace that.

Layouts:
- A: rows in today's order (KEY, PLAY, SMART OR FREE, STRUM). D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\layout-A-1x-dark.png
- B: the SMART-or-FREE row moves right under OFF / SMART / FREE, which choose it. D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\layout-B-1x-dark.png
- C: the SMART-or-FREE row goes last, so the rows that work in every mode stay together. D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\layout-C-1x-dark.png
- D (recommended): every row breaks at cells 2 and 4, so those edges run straight down. SCALE comes before KEY, and DIRECTION comes first in the STRUM row. The top and bottom rows match. D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\layout-D-1x-dark.png

The user saw an early picture in this session and said it "looks very chaotic". A to C keep today's uneven breaks between rows (cells 1/3 in some rows, 2 in others), and that is the cause. D was drawn as the answer and shown to them; they have not chosen yet.

Ask: A, B, C or D? (Recommended: D.) In every layout FREE leaves three cells empty, because it has only FAMILY and SNAP TO KEY.
