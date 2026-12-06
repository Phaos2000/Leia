# leia-tuning-plan (from leia-strum-r1, child of mpk225-main)

Report: D:\000 software projects\MPK225 OpenKlave\.goal\tuning-plan.md (report only; no code changed, nothing downloaded, nothing sent to any device).

## In short
- Every tradition's scale fits Leia's 12 keys with each key nudged by under 64 cents, so chords are still chosen on the 12 keys and a tuned preset adds a table of 12 cent offsets. A Scala .scl (with an optional .kbm) fills that table (Q225).
- One new MENU setting, MIDI group: TUNING OFF | SYNTH | MTS | MPE, plus LOAD .SCL... | SAVE .SCL. The MENU grows two rows while open; the window does not grow.
  - SYNTH: the synth loads the same .scl (Surge XT, Live 12); Leia sends ordinary notes.
  - MTS: Leia sends one tuning message to the synth (never the keyboard) on each tuned preset or key change. The byte layout is not yet confirmed by a readable source.
  - MPE: one channel per chord note with its own bend; the synth must be set to 48 semitones.
  - One bend on one channel is not offered: it moves every note of a chord by the same amount.
- Exact with tuning on, two agreeing sources: Rast, Bayati, Saba (new presets; impossible today) and the six thaat presets in just intonation. Closer but not exact (one source or disputed): Hijaz, Byzantine, Slendro, Pelog, Tizita, Sikah. Unchanged: Nahawand, Kurd, klezmer, Japanese.

## [ASK] Tuning (Q225)
- A) Build step 1 only: offset tables, .scl/.kbm reading, OFF and SYNTH, SAVE .SCL, Rast/Bayati/Saba and thaat tables
- B) Steps 1 and 3: also MPE sending
- C) The whole plan, MTS too (after one more source confirms its bytes)
- D) Not now
