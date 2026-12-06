# 17 - prior art: how other chord tools present saving, sequences and suggestions

Angle: what comparable software and hardware do, and which of their patterns fit Leia's one-window pixel grid. Brands appear only in this report, never in proposed UI text.

## Sources
- S1 Scaler forum, save friction (saving needs a move from detected chords to the pattern area; save options reset each time): https://forum.scalermusic.com/t/user-chord-sets-functionality-usability-requests/17726 ; "Saving and Recalling User Chord sets - How?" (35 replies): https://forum.scalermusic.com/t/saving-and-recalling-user-chord-sets-how/10977
- S2 Scaler 3 review (Browse / Create / Arrange; suggestions colour-coded similar/contrasting/lighter/darker; chords dragged into one "Main Track"): https://www.soundonsound.com/reviews/scaler-music-scaler-3
- S3 Captain Chords guide (one SAVE AS / LOAD in a tab menu; sections Verse/Chorus as tabs): https://mixedinkey.com/captain-plugins/how-to-guide/captain-chords/ ; preset can hold progression, rhythm or sound separately (summarised from mixedinkey.com search results; same site)
- S4 Cubase Chord Pads (pads coloured green to red as "likely next" in real time; preset stores the pads): https://www.soundonsound.com/techniques/cubase-using-chord-pads ; https://steinberg.help/nuendo/v8/en/cubase_nuendo/topics/chord_pads/chord_pads_chord_assistant_c.html
- S5 Band-in-a-Box Progression Builder (current chord highlighted, suggested next chords highlighted in colour on the same grid; click enters and moves on): https://www.pgmusic.com/bbw2024newfeatures3.htm
- S6 Cthulhu (LEARN: each played chord fills the next slot; chords live on trigger keys): https://www.soundonsound.com/techniques/ableton-live-chord-machines
- S7 Hardware chord memory: Arturia KeyLab (hold CHORD, pick a pad, play, release = stored; pad flashes): https://support.arturia.com/hc/en-us/articles/4405741178770-KeyLab-MkII-General-Questions ; Korg Keystage (setup lives behind SHIFT+CHORD, then WRITE to User 01-32): https://www.korg.com/download/global/html_manual/keystage/us/Topics/4-5_operation_codemode-4.htm ; MPC Pad Perform "Progressions" (one pad = one chord of a progression): https://www.manualslib.com/manual/1452667/Akai-Mpc-X.html?page=290

## 1. Findings, ranked

**F1 BLOCKS - three different "keep" things, two near-synonym verbs.** Leia has PIN (chord on a key, kept in settings), PRESET + SAVE (key/scale/voicing, NOT pins or list, guide line 109 and line 166) and SAVED LIST + STORE (chords in order). "SAVE" and "STORE" sit two rows apart (chords-memory-dark.png, rows PRESET and cells) and mean unrelated things; "SAVED LIST" is not saved by SAVE. Scaler's forums show exactly this failure: users cannot tell chord sets, patterns, sessions and presets apart (S1). Every clear tool uses one save verb and names what it keeps: Captain Chords has one SAVE AS that states which parts go in (S3); a Cubase pad preset is the pads themselves (S4); hardware says WRITE to a numbered slot (S7). Fix: never show both SAVE and STORE. STORE becomes `+ ADD` (adds to a list, as Scaler's drag "into Main Track", S2). PRESET becomes `SETUP` with button `SAVE SETUP`. SAVED LIST becomes `CHORD LIST` (it is a list of chords, not a save).

**F2 BLOCKS - a setup that does not bring back your chords breaks the norm.** In Scaler, Captain Chords and Cubase, loading a preset restores the chords you built (S1, S3, S4). Leia's preset restores neither pins nor list, so a user who "saves" and reloads loses the work they cared about. Fix (owner decision): either SAVE SETUP keeps key, scale, voicing, pins and the chord list (Captain Chords' pattern of ticking what a preset holds, S3, can go in the PRESET menu as `LOAD: ALL / SOUND ONLY`), or the row says so: `SETUP (KEY, SCALE, VOICING ONLY)`.

**F3 CONFUSES - WHAT FITS NEXT is a seventh row of chord names, apart from the chords it describes.** Cubase colours the pads themselves green-to-red for likely next chords (S4); Band-in-a-Box highlights suggestions in colour on the grid you already use (S5); Scaler colour-codes in place (S2). Leia already has twelve note tiles with Roman numerals and a small lamp under each (CHORD ON EACH NOTE row). Fix: light the lamp under the tiles that fit next, brightest = first suggestion; drop the separate row. Caveat: in FREE, or when a suggested chord differs from the tile's chord, the tile can't stand for it; then show it in the LAST status line (`NEXT: IV Fmaj7, V G7, vi Am7`). This saves one row.

**F4 CONFUSES - the label row above the Trail is a full row of text explaining six cells.** Hardware explains by lighting the slot (KeyLab pad flashes, S7); Leia's own drawer header already carries its explanation inline. Fix: remove the row `LAST CHORDS, NEWEST LEFT: CLICK TO PIN OR UNPIN / NO KEY IS PINNED`; empty Trail cells read `RECENT` `CHORDS` `SHOW` `HERE:` `CLICK` `TO PIN` (one word per cell, fades as cells fill); pinned keys are already marked on the tiles, so "NO KEY IS PINNED" is redundant. Saves one row.

**F5 CONFUSES - pins and the list do the same job in two ways.** Prior art splits "chord on a key" (Cthulhu, KeyLab, Ripchord, S6, S7) from "chords in order" (MPC Progressions, Scaler Main Track, S2, S7), and each tool makes one of them primary. Leia shows both with no group label. Fix: keep both, but group like with like: pin buttons beside the Trail they act on, list buttons beside the list; RESET NOTE, RESET ALL and PANIC are not "keeping" controls and should not share the pin row.

**F6 POLISH - controller assignment is set-once.** Hardware hides it behind a setup page (Keystage SHIFT+CHORD, KeyLab long-press, S7). The PEDAL OR KNOB FOR row could move to MENU, saving a third row if another reviewer's layout needs it.

**F7 POLISH - empty states.** `SAVED LIST EMPTY: PLAY, THEN STORE` is the right pattern (Cthulhu starts from an empty INIT and LEARN, S6); keep it, worded `CHORD LIST EMPTY: PLAY, THEN + ADD`.

## 2. Proposed lower panel (list open), top to bottom

1. `RESET NOTE | RESET ALL | PANIC | PIN LAST | UNDO PIN | CLEAR PINS` - reordered so the three pin buttons sit at the right, directly above the Trail cells they act on (same 6-cell grid).
2. Trail: 6 cells, empty placeholder words as in F4. (Label row removed.)
3. `PEDAL OR KNOB FOR: ... | TURN K5 | LEARN | CLEAR` - unchanged (or to MENU, F6).
4. `SETUP: (NONE) | NAME: TYPE A NAME | SAVE SETUP | DELETE`.
5. `▾ CHORD LIST 3/11: AM7, PAGE 1/2 | PREVIOUS | NEXT | UNDO LIST | REDO LIST`.
6. `< | 8 cells | > | + ADD`.
(WHAT FITS NEXT row removed; shown as tile lamps, F3.)

Today: 8 rows open, 6 shut. Proposed: 6 open, 5 shut. Two rows fewer open, which meets the 1.2X target (44 px at 1.2X); three fewer if F6 is taken.

## 3. Remove or hide
- The Trail label row (F4): its text duplicates tile marks and placeholder words.
- The WHAT FITS NEXT row (F3): the tiles already are the chord grid; suggestions belong on them.
- The word STORE and the phrase SAVED LIST everywhere (F1), including the guide and status lines.
