# leia-help-copy-links (child of mpk225-main)

## TRY (after deploy)
- HELP: drag over text, double-click a word, Shift+click to extend, Ctrl+A; Ctrl+C or right-click > COPY copies plain text (paste into Notepad: the lines and step numbers come out as shown).
- HELP > Connect: the loopMIDI address is underlined; click it and the browser opens it. Right-click it: OPEN LINK / COPY LINK. Tab walks part, links, CLOSE; Enter opens the lit link.
- HELP > Connect also says what to do if loopMIDI's page moves: search the web for "loopMIDI Tobias Erichsen", or use LoopBe1 (free for personal use, one cable).
- At 1.5X on a small screen a long address wraps over two lines; it is still one link, and COPY LINK copies it whole.
- Q208: with RANGE on "In key + chromatic", a major chord on the raised 4th step (F# major in C), the chord list shows it under CHROMATIC as "#IV (raised fourth)". In Lydian the scale's own chord on #4 is diminished and stays in MAIN. HELP > Chords lists "#IV (raised fourth)".
- Q209: PRESET > DREAM POP shows the 30 presets by what they are (list below). A settings file that names an old preset loads the renamed one.

## Q209: old name -> new name
- Four-Calendar Cafe -> Lydian 11&13, wide
- Evangeline (Lydian, open) -> Lydian 9ths, drop 2&4
- Oil of Angels (Lydian, wide) -> Lydian 9ths, wide
- Pur (Lydian lush, open) -> Lydian 11&13, drop 2&4
- Cherry-coloured Funk -> Major 11&13, drop 2&4
- My Truth (lush, wide) -> Major 11&13, wide
- Know Who You Are at Every Age -> Major 9ths, drop 2&4
- Iceblink Luck (sus, wide) -> Major 9ths, wide
- Squeeze-Wax (Mixolydian, open) -> Mixolydian 9ths, drop 2&4
- Halo Drift (Mixolydian 9ths) -> Mixolydian 9ths, wide
- Road, River and Rail (lush) -> Mixolydian 11&13, drop 2&4
- Summerhead (Mixolydian, wide) -> Mixolydian 11&13, wide
- Heaven or Las Vegas -> Major 9ths, wide, bass
- Ella Megalast Burls Forever -> Lydian 9ths, wide, bass
- Pitch the Baby (Lydian, bass) -> Lydian 9ths, drop 2&4, bass
- Glassbloom (Lydian lush, wide) -> Lydian 11&13, wide, bass
- Lantern Tide (Lydian, open) -> Lydian 11&13, drop 2&4, bass
- Essence (sus2, open) -> Major 9ths, drop 2&4, bass
- Velvet Undertow (major, wide) -> Major 11&13, wide, bass
- Bluebeard (major lush, open) -> Major 11&13, drop 2&4, bass
- Mirrorlake (Mixolydian, open) -> Mixolydian 9ths, drop 2&4, bass
- Fifty-fifty Clown (Mixolydian) -> Mixolydian 9ths, wide, bass
- Snowglow (Mixolydian lush) -> Mixolydian 11&13, drop 2&4, bass
- Moth Choir (Mixolydian, wide) -> Mixolydian 11&13, wide, bass
- Wolf in the Breast (Dorian) -> Dorian 11&13, wide, bass
- Theft, and Wandering Around Lost -> Dorian 9ths, wide, bass
- Velvet Rain (Dorian, open) -> Dorian 9ths, drop 2&4, bass
- Amber Veil (Dorian lush, open) -> Dorian 11&13, drop 2&4, bass
- I Wear Your Ring (minor, wide) -> Minor 11&13, wide, bass
- Frostlight (minor 9ths, open) -> Minor 9ths, drop 2&4, bass
- No two have the same settings: every scale, extension and voicing comes once without bass and once with it, so nothing is held for the audit on this count. Some also differ in the chosen chord on step 1 (add9, sus2, maj7#11 ...), which the names do not show.

## Build
- Commit f5cd0e6. D:\000 software projects\MPK225 OpenKlave\local-test\Leia.exe SHA256 475FB42964CE8CD1DC8F4288465842ABE1583219ACF917FDBD7C38A87658FD0D.
- Leia.previous.exe = de99d7e (1C957998...); the old previous is Leia.previous-34034a5.exe (416BFACF...).
- Tests 45 of 46 (test_leia_midi_driver fails as before); self-test passes; HELP pictures checked at 1X, 1.2X and 1.5X, dark and light. BuiltinPresets.h regenerated: still 253 presets, 30 Dream pop, no new merges.
- Self-test fix: a scripted right-click menu now runs before HELP's own queued test input (only when the self-test drives it; a person's clicks are unchanged).

## [ASK] After trying it
- A) Works
- B) Something is wrong (say what)

## [ASK] Dream pop name form (Q209)
- Built-in names may be 32 letters at most. Full words ("11ths & 13ths", "drop-2-and-4") overflow on many names (for example "Mixolydian 11ths & 13ths, drop-2-and-4, bass" is 45), so all 30 use the same short forms "11&13" and "drop 2&4".
- A) Keep the short forms on all 30
- B) Full words where they fit, short forms only where needed (mixed within the group)
- C) Something else (say what)

## [ASK] Looks and words to confirm (M81)
- Links are underlined in the display's middle colour (R_DISP_MID). Selected text sits on the head band colour (R_HEAD) with its own letter colour (R_HEAD_TEXT).
- Menu words: COPY / SELECT ALL; on a link OPEN LINK / COPY LINK.
- The keyboard focus on a link is a 1 px frame; a 2 px ring would touch the next line.
- loopMIDI's own page does not say it is free, so HELP does not say so either; LoopBe1's page says free for personal use.
- Windows MIDI Services is not offered as a fallback: it is a preview that needs Windows 11 25H2 or later, and this PC runs Windows 10 (19045).
- A) All fine
- B) Change something (say what)
