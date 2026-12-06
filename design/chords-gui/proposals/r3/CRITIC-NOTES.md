# Round 3 critic notes (2026-11-29)

6 of 7 critics reported; all say not ready to build. The whole-window critic stopped early (spend limit) and can be resumed after Dec 4. Reports: critic-build.md, critic-devils-advocate.md, critic-musician.md, critic-themes.md, critic-sizing.md, critic-grid.md in this folder.

## SERIOUS, merged (critics in brackets)
1. OFF greying incomplete: tile C stays lit/focused, STRUM band tick stays live; move focus off greyed controls (build, devil, musician, themes).
2. Greyed tiles look like live tiles (both use the checker dither); greyed light text 45423B too close to live 18181A (themes, devil).
3. Light lit lamp D85A1C is 2.23:1, worse than before; use one accent about B04210 or outline it (themes).
4. Lamps and tick boxes snapped to the letter grid sit off centre (up to 8.5 px at 1.5X); keep exact centring (grid, build).
5. Band centring differs by 1 px between sizes; one formula, spare pixel below (grid).
6. Bands are not one full pitch; with Q258 the reason is gone: full-pitch bands give 627/666 at 1X, 729 at 1.2X (devil). Labels read as ruled lines and the first block has no band (devil).
7. SKETCH band splits LAST PLAYED from ADD TO SKETCH; RESET ALL and ALL NOTES OFF sit under CHORDS FOR (devil).
8. Repeated words: OFF pass-through sentence 3-4 times; CHORD(S) three times; SKETCH on three buttons; strip restates SNAP. Strip in OFF: "PICK SMART OR FREE TO MAKE CHORDS." (devil, sizing).
9. False text: FREE band "CHORDS FOR C" (shape is shared by all 12 keys: "SHAPE FOR EVERY KEY", "RESET SHAPE"); SNAP "CHORDS STAY IN THE KEY" (only the root moves); "PLAYING (DEFAULT)" in OFF; "OFF:" prefix on the FREE strip reads as OFF mode (musician, sizing).
10. STRUM unticked must keep its row live, so RATE and DIRECTION can be set first (musician).
11. LEAD TO 3 cells wide breaks the no-3-cell rule and its longest value fits in 2: use 2 cells (build, sizing).
12. Tile help plus legend 127 letters, over the 107 HINT limit: merge into one 97-letter line (sizing).
13. Build notes for the eventual code (not drawing changes): rows must count bands in one rowTop(k,n); hidden SMART/FREE row needs focus and drop-down handling; explicit tab table; band tick box is a new control kind; tests to rewrite (build).

## Next
Round 4 spec to the drawer once sessions can run again (after Dec 4 reset), then a short critic round.
