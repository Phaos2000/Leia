# Sections layout, round 3 (2026-11-29)

Pictures only, no commit, Leia unchanged. Draw on top of the real render(), as in round 2. Output folder: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\r3\

Round-2 critic findings, all ten: D:\000 software projects\MPK225 OpenKlave\design\chords-gui\proposals\r2\CRITIC-NOTES.md (read it; this spec resolves it).

## Settled by round 2
- Marker Y only: dim caption-colour label centred on the centre split (x359 at 1X, x421 at 1.2X) between etched grooves, drawn exactly like the pop-up menus' centred group label (PopupMenuGui.h lines 776-879) but in a thin band. Z is rejected; X is not drawn.
- ONE section mark for the whole window. The head (ports, status line, display) and the footer (HINT, LATEST) carry no band; every block between them gets one.
- One band height everywhere: 4 px gap + 12 px band at 1X, 14 at 1.2X, 18 at 1.5X; label centred between equal gaps. The rows under a band keep the 19 px pitch (22 / 28). This becomes a numbered DESIGN.md exception later; for now just report the band y positions.
- Six cells, centre gap never crossed, every control edge on a cell edge. Free text starts at the cell's left edge (x8 or x362), never +4.

## Window, top to bottom
1. Head: unchanged, no band.
2. Chord rows, NO band (the display's bottom edge marks them; the old CHORDS and mode-name bands are dropped):
   - Row a: OFF[1] SMART[1] FREE[1] | KEY[1] SCALE[2].
   - Row b, the lit mode's own row, directly under row a, no label:
     - SMART: EXTENSIONS[2] RANGE[1] | LEAD TO[3]. RANGE box values IN KEY / IN KEY+ / ANYTHING (list keeps the long names). LEAD TO box shows the full value ("VII° (Bdim)", quartal names), not the numeral only.
     - FREE: FAMILY[2] SNAP TO KEY[1] | sunken read-out strip x362-711 (like the LAST PLAYED fields), text "ON: CHORDS STAY IN THE KEY".
     - OFF: one sunken read-out strip x8-711, text centred: "KEYS PASS THROUGH UNCHANGED. PICK SMART OR FREE TO MAKE CHORDS." This is the only OFF sentence in the block; the HINT line must not repeat it.
3. Band "PLAY": KEYS[2] LATCH | VOICING[2] BASS (halves swapped so KEYS is not under KEY).
4. Band "[x] STRUM": the STRUM tick box is part of the band label (tick box then the word, the whole label still centred on x359). Row: DIRECTION[2] SYNC TO TEMPO[1] | RATE[1] LENGTH[2].
   - DIRECTION values: LOW TO HIGH / HIGH TO LOW / ALTERNATE (one colon only).
   - LENGTH in 2 cells shows the full words (RING OUT / ONE STEP).
   - SYNC on: RATE in note values (1/16). SYNC off: RATE in ms (e.g. 30 MS). WITHOUT CLOCK no longer exists.
   - STRUM unticked: the row greys.
5. Band "CHORD ON EACH NOTE": the tiles. The legend "^ = HOME NOTE..." leaves the window body: it shows in HINT when a tile has focus.
6. Band "CHORDS FOR A" (follows the note): the chord list, then the note-and-pin row and LAST PLAYED as its tail. "CLICK ONE TO MAKE IT A'S CHORD" goes to HINT. ALL NOTES OFF moves to cell 6 of the note-and-pin row.
7. Band "SKETCH": header shortened to "EMPTY: PLAY, THEN ADD"; sketch rows; FITS NEXT with its empty cells drawn.
8. Footer: unchanged, no band.

## Theme fixes (both themes)
- Dark groove: shadow 0A0B0D plus a lighter edge about 5A606A, so it reads about as strongly as light's (about 2.5:1).
- Unlit lamp outline in that same edge colour in dark.
- One quieter colour for every in-block hint and read-out strip text (about 8A8E94 dark, 55524A light). Section labels keep the caption colour A8ACB0 / 45423B; do not brighten or enlarge them.
- Light lit lamp about D85A1C. Light unticked box filled with the button face, not display green.
- Tick boxes and lamps placed so their text starts on the 6 px letter grid.

## OFF greying (user chose grey, Q256 A)
- OFF-grey: KEY, SCALE, the PLAY and STRUM rows, and the tiles greyed (not hidden). No OFF-live picture.

## Pictures
- SMART, FREE, OFF-grey at 1X dark and 1X light, and 1.2X dark (9).
- SMART at 1.5X dark (1).
- FREE with SNAP TO KEY on, 1X dark (1). In SMART, SYNC on; in FREE, SYNC off.
- Names: r3-<smart|free|off-grey|off-live|free-snap>-<1x|1.2x|1.5x>-<dark|light>.png

## Report (.inbox/incoming/leia-sections-r3.md)
- Canvas heights at 1X, 1.2X, 1.5X, and with the +39 px frame. The user decided (Q258 A): keep 13 chord rows; 1.2X need not fit a 768 px screen (Leia already opens at the biggest size that fits). 1X with frame must stay at most 728.
- The y of every band and row top at 1X and 1.2X.
- Any value that does not fit its box.
- Any rule above you could not meet, and why.

## Later, when built (not this round)
From the build critic: one formula for row tops (finishMetrics and buildLayout must not disagree); a band field in Metrics for all three sizes with a gridOk rule; tab order table matching the new visual order (rewrite tests 2111-2206); move focus off hidden controls on a mode switch; move the centred-label code into ChordsGui.h with a band-height parameter; one kind of rule in the window; SYNC TO TEMPO enum, controls(), help and router state.
