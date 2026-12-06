# Round 3 critic: themes and legibility

Contrast ratios are WCAG luminance ratios computed from the exact pixel colours in the PNGs.

## 1. Verdict
No. The layout is fine for this lens. Three colour-only faults must be fixed first, and none of them changes the layout.

## 2. SERIOUS
1. **OFF leaves two marks fully live.** Seen in r3-off-grey-1x-dark, r3-off-grey-1x-light and r3-off-grey-1.2x-dark.
   - The current tile C (x8-60, y255-307) keeps the display fill 050807 / A8B86A, bright text 72F2D2 / 1C2410 (14.7:1) and the ACCENT corner marks.
   - The STRUM band tick (x339-347, y211-219) keeps its live tick 72F2D2 / 1C2410.
   - These are the two brightest things inside the greyed block, and they say "on".
   - Fix: in OFF, draw the current tile like the other greyed tiles (dither, TEXT_DIM), keeping only a dim marker for the note. Draw the band tick in TEXT_DIM on a dithered box.
2. **Greyed tiles cannot be told apart from live tiles.**
   - Live tiles already wear the disabled checker dither 101215/1F2227 (B4B0A4/C9C4B6 in light). DESIGN.md:140-141 reserves that dither for disabled controls.
   - So in OFF the only change is the top two lines of text: D8DCE0 to A8ACB0 (1.66:1 step) and 18181A to 45423B (1.77:1). Compare r3-smart-1x-dark with r3-off-grey-1x-dark at x69-119, y257-305.
   - Pickers do grey clearly: the raised face 3A3F47 becomes dither.
   - Fix: greyed tiles take the quiet colour 8A8E94 / 55524A on all three lines (4.8:1 / 4.5:1, still readable). Better still, give live tiles a plain FACE so the dither means "disabled" only.
3. **The light lit lamp regressed.**
   - D85A1C on face C9C4B6 is 2.23:1. The old B44817 was 3.11:1, and the unlit lamp's outline (7A766A) is 2.61:1, so lit is now weaker than unlit. See r3-smart-1x-light x164-168, y148-152.
   - It also adds a second orange next to the tile corners and focus colour B44817 (DESIGN.md:260).
   - Fix: use one light ACCENT of about B04210 (3.3:1) or A83C0C (3.6:1) for lamps and corners alike, or keep D85A1C and frame it with the 141414 lamp outline.

## 3. MINOR
1. **The dark read-out strips nearly vanish.** The OFF strip at x8-711, y162-176 and the FREE strip at x362-711 are framed by 000000 / 0A0B0D / 3A3F47 on face 1F2227 (1.23-1.51:1). In light the frame is 141414 (10.6:1). The flush right edge these strips were added for (the round-2 ragged right edge) barely shows in dark. Fix: draw the strip's light edge in 5A606A, like the groove.
2. **The quiet colour is barely quieter in light.**
   - 55524A sits only 1.28:1 from the caption colour 45423B; in dark the gap is 1.44:1.
   - 55524A on C9C4B6 is 4.48:1, just under 4.5.
   - In dark, "EMPTY: PLAY, THEN ADD" (y527-539) is visibly dimmer than the captions "LAST PLAYED:" above and "FITS NEXT:" below in the same column.
3. **The 1.5X groove is thin.** In r3-smart-1.5x-dark it stays 1+1 px (y280-281) while button bevels are 2 px (y266-267). Draw it 2+2 px at 1.5X.
4. **5A606A is a new colour outside the palette** (DESIGN.md:245-262). In dark it makes the band grooves (2.52:1) the strongest lines in the window, above the controls' own edges (1.23-1.51:1). In light, grooves equal the bevels (2.61:1). Give it a named palette role and accept the difference on purpose.
5. **Drop-down prefixes are still uneven.** A8ACB0 on 3A3F47 is 4.64:1, against 8.03:1 in light. Round 2 already noted this; it is unchanged.

## 4. Round-2 findings in this lens
- Resolved: dark groove. The shadow 0A0B0D plus the 5A606A edge gives 2.52:1, against 2.61:1 in light.
- Resolved: one quiet colour for the in-block hints and strips (8A8E94 / 55524A).
- Resolved: the unlit lamp outline in dark (5A606A, 2.52:1).
- Resolved: the light unticked box is now filled with the face colour, not display green.
- Resolved: band lettering clearance. "PLAY" is 6 px clear on the left and 8 px on the right of the groove; the label is vertically centred on the groove at 1X and 1.2X.
- Resolved: section labels stay A8ACB0 / 45423B (6.98:1 / 5.75:1), not enlarged.
- Not resolved: the light lit lamp (SERIOUS 3, it is now worse) and the drop-down prefixes (MINOR 5).
- Greyed pickers in OFF: readable as greyed and not invisible (A8ACB0 on dither is 7.6:1; 45423B is 5.2:1). Tiles and the band tick fail (SERIOUS 1 and 2).
