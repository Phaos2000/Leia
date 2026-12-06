# Task: [WORK:leia-native-sizes] Native 1.2X and 1.5X redraws of Leia (own grid, own font and icons), on top of the whole-number zoom already built

## Goal
The user wants Leia bigger with exactly the same pixel look: "i want it to look the same, just bigger. that means no smoothing or warping". Their screen is 1024x768 (work area 1024x728). Whole-number sizes 1X-4X (exact nearest-neighbour copies) are done and committed. What is missing: native in-between sizes ~1.2X (fits 1024x728 with the title bar) and ~1.5X (fits 1080p), each a real redraw on its own grid with its own hand-drawn font and icons, following the same grid rules as 1X. The user chose this (Review answer Q89 = plan A: native redraw of 1.2X and 1.5X).

## Done when
- Zoom table lists 1X, 1.2X, 1.5X, 2X, 3X, 4X. 2X-4X stay exact nearest-neighbour copies of 1X; 1.2X and 1.5X are drawn natively on their own canvas (no scaling at all, multiplier 1).
- 1X output is byte-identical to before (compare the 21 self-test snapshot PNGs against a HEAD build, see Gotchas).
- Native sizes follow the same rules as 1X: 12 columns, one row pitch, every edge on the grid, text on the character grid, the DESIGN.md exceptions, eurythmy (D:\000 software projects\TECH-WIKI\design\EURYTHMY_DESIGN_NECESSITY_20261121.md) and the grid-symmetry rule (all buttons/readouts on one grid).
- 1.2X window (canvas + title bar, about +29 px height from AdjustWindowRect) fits 1024x728. 1.5X fits 1920x1080 work area.
- The play pad window (include\PlayPadGui.h) follows the same sizes.
- Edge drag snaps to a size and keeps aspect (already built for 1X-4X; extend to all six). ZOOM menu (title-bar popup) lists every size; ones that do not fit greyed.
- On opening, the app picks the biggest size that fits; a saved size that no longer fits steps down (already built for whole sizes; keep working).
- Old `zoom=` ini words map to the nearest new size (zoomFromWord in include\ChordsGui.h already parses N / N.D into tenths; once 1.2X and 1.5X exist, 1.2 and 1.5 must map to them exactly; update the test table `oldWords` in tests\test_chords_gui.cpp).
- The self-test (`Leia.exe --selftest`) checks every size; snapshots of each native size in dark and light themes; `node tools\chords_gui\check_palette.js <snapdir>` passes; all 7 tests pass at /W4 /WX.
- Fonts 5x11 and 7x14 hand-corrected (see Context); gen_font.js (tools\chords_gui\gen_font.js) extended to build every font size into the header it generates.
- A preview sheet showing each size on 1024x768, 1366x768, 1080p, 1440p and 4K screens, redone from the parent's resize_preview.js (find it under D:\000 software projects\MPK225 OpenKlave\tools\chords_gui\ or local-testsnap\; Grep for resize_preview), output in D:\000 software projects\MPK225 OpenKlave\local-testsnap\resize-preview\.
- design\chords-gui\DESIGN.md records the chosen numbers and why (lines 11-17 still describe the old 1x-2x zoom; Exception 12 near line 111). docs\PC_CHORDS_RENOISE.md line 43 ZOOM text updated. include\ChordsGui.h header comment line 3 ("scaled 1x to 2x") updated.
- Small commits on branch development/v0.2-chord-pipeline, NOT pushed.
- Exe copied to D:\000 software projects\MPK225 OpenKlave\local-test\Leia-resize.exe.
- Asks (anything the user must judge, e.g. glyph choices, final numbers) written to D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\leia-native-sizes.md, short, each tagged [ASK now] or [ASK later] with options.
- Finish with `node "C:/Users/Admin tempt/.claude/tools/work.js" done leia-native-sizes "<summary>"` (or `owes`/`blocked` if work remains), then message the parent session local_98616b75-0dff-4720-a004-2dbfa5ef77d2 (leia-resize-build) in 1-2 lines.
- Stop rule: if a native size cannot be done well (does not read as the same design), stop, write why with mockup PNGs in the asks file, and report rather than ship something warped.

## Context
- Already committed by the parent (leia-resize-build):
  - 3ae2228 "Zoom: whole-number sizes 1X-4X copied pixel for pixel, aspect-locked snapping edge drag". In include\ChordsGui.h: kZoomCount 4, kZoomNames "1X".."4X", kZoomWords "1".."4", kZoomMult {1,2,3,4}, kZoomScale10 {10,20,30,40}, kZoomDefault = kZoomCount-1, zoomFromWord(w, fallback). In tools\leia_app_win.cpp: zoomMult(), setZoom(), popupTitleMenu (ZOOM submenu, ids kZoomPick 100+), edge drag (edgeHit, edgeHitTest, edgeCursor, edgeDragStart, zoomNearest, edgeDragMove, edgeDragEnd) wired into both window procedures; self-test section 29 handles any whole multiplier. Tests: titleMenu tests, ini test, bad-value list, oldWords table, testZoomSteps, checkGrid over every kZoomScale10.
  - 9882ad9 "Fonts: seeded drafts": design\chords-gui\font\font-5x11.txt (1.2X, advance 7, cap 9, descent 2) and font-7x14.txt (1.5X, advance 9, cap 11, descent 3), plus tools\chords_gui\seed_font.js and tools\chords_gui\font_sheet.js (`node tools/chords_gui/font_sheet.js out.png "design/chords-gui/font/font-7x14.txt|7|14|9|3"` draws sample strings for judging; view the PNG with Read). Both seeded fonts read cleanly; at 7x14 fix by hand at least V (looks like U), W, v, w, x, y, %, k; check every glyph at both sizes. Keep 1 px strokes (the 1X look).
- 1X grid (constexpr in include\ChordsGui.h with static_asserts): canvas 720x583, 16-colour palette; kMargin 8, kGap 4, kCtlH 15, kTextDy 4, kPitch 19, kLabelGap 6, kColW 55 (column pitch 59), kCellW 114, rowY(k) = 29 + 19k, kHeadH 24, kFootPitch 12, kPanelTextDx 10, font 5x9 advance 6, VFD display draws each font pixel as a 2x3 dot on a 3x4 pitch (kDotCell 18), icons kIcon16/kIcon32, list rows kListRowH 11. About 608 lines of ChordsGui.h and 66 of PlayPadGui.h contain hard-coded drawing numbers.
- Planned refactor (parent's design, change if you find better): a `struct Metrics` with every size number plus a font pointer; a mutable global `gM`; existing names become `inline const int& kMargin = gM.margin;` so most code compiles unchanged; constexpr uses (static_asserts, constexpr colX/rowY, array sizes) must be reworked (static_asserts can move to a constexpr check over the three Metrics tables). Replace hard-coded literals with metric fields. layout() caches its result: make the cache per-metrics. Zoom table entries become {metrics index, multiplier}: 1X={0,1}, 1.2X={1,1}, 1.5X={2,1}, 2X={0,2}, 3X={0,3}, 4X={0,4}. Changing size needs a full re-render at the new canvas size.
- Draft geometry 1.2X: pitch 22 (ctlH 18, gap 4); W 868 = margin 10, column 67, gap 4, column pitch 71, cell 138; height about 674 (must be <=699 so window <=728). Font 5x11.
- Draft geometry 1.5X: font 7x14 (odd sizes give a centre column/row). Canvas width must be a multiple of 4 (DIB rows). One option: margin 13, gap 6, column 82 -> W 1076. Not decided; pick numbers that keep proportions like 1X and record why in DESIGN.md.
- Icons and the VFD dot matrix need native versions at each size (hand-drawn, not resampled).
- The window is a fixed frame: WS_CAPTION without thick frame; resizing is the app's own edge-drag code. `SetProcessDPIAware()` must stay. The app copies the canvas to the window itself with SetDIBitsToDevice (nearest neighbour).
- UI wording: host-neutral plain words; no music-program names in the UI.

## Relevant files
- D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h — grid constants, Canvas, font drawing, layout, zoom table.
- D:\000 software projects\MPK225 OpenKlave\include\PlayPadGui.h — play pad window drawing.
- D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp — Win32 app, zoom, edge drag, ZOOM menu, self-test (--selftest --no-ini --snapshot <dir>).
- D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp — GUI tests incl. checkGrid, zoom tests.
- D:\000 software projects\MPK225 OpenKlave\design\chords-gui\DESIGN.md — design rules and exceptions; record numbers here.
- D:\000 software projects\MPK225 OpenKlave\design\chords-gui\font\ — font-5x9.txt (1X), font-5x11.txt, font-7x14.txt (drafts).
- D:\000 software projects\MPK225 OpenKlave\tools\chords_gui\ — gen_font.js, seed_font.js, font_sheet.js, check_palette.js, pngio.js.
- D:\000 software projects\MPK225 OpenKlave\docs\PC_CHORDS_RENOISE.md — user guide (ZOOM at line 43).
- D:\000 software projects\MPK225 OpenKlave\.handoffs\leia-native-sizes-build.bat — build + test script (copy it to your scratchpad and run from there).

## Steps / plan
1. Read the files above. Build a baseline: `git archive HEAD` into a scratch folder, build it with the bat to e.g. <scratch>\bb (keeps 1X snapshots to compare).
2. Metrics refactor with only the 1X table; verify all tests pass and the 21 1X snapshots hash identical to the baseline. Commit.
3. Hand-correct font-7x14 and font-5x11 (judge with font_sheet.js at scale 3); extend gen_font.js to all sizes. Commit.
4. 1.5X metrics, icons, VFD dots, play pad; snapshots dark+light; check grid rules (extend checkGrid). Commit.
5. 1.2X likewise; verify the window fits 1024x728. Commit.
6. Zoom table {metrics, multiplier}, ZOOM menu, drag snapping, startup fit, zoomFromWord mapping, self-test over every size; tests. Commit.
7. Preview sheet, DESIGN.md, docs, header comment. Commit.
8. Build, copy exe to local-test\Leia-resize.exe, write asks file, work.js done, message parent.

## Gotchas
- Commit with: `git -c user.name=Phaos -c user.email=198654460+Phaos2000@users.noreply.github.com commit -m "..." -- <paths>` (always a pathspec); message ends with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Never push.
- Never commit .handoffs/, .inbox/, .goal/, device-backup/, docs/PROJECT_HANDOFF_FROM_SCRATCH_2026-11-18.md, local-test/, local-testsnap/, vendor-downloads/, or anything in research\.
- Never send MIDI or SysEx to the keyboard; tests use fakes only. Never run vendor .exe files.
- Each PowerShell call opens a visible console: batch work into few calls. Bash works for reading. Run the build bat with `cmd /c "<bat>" "<src>" "<out>"` from PowerShell; it takes a few minutes (consider run_in_background).
- Do not launch Leia.exe interactively: the user's own copy is running and a second copy hits the single-instance mutex and just signals theirs. Only `--selftest` runs (they exit by themselves). Never close the user's running Leia.
- 1X comparison: Get-FileHash over the PNGs in <new>\snap and <baseline>\snap; all 21 must match.
- "Out of heap space" from cl means low memory; just retry.
- You are the only writer on tools\leia_app_win.cpp, include\ChordsGui*.h, include\PlayPadGui.h, include\PcChordRouter.h and tests\ while this runs.
- Questions only via the asks file plus a 1-line SendMessage to the parent; do not use the Review tool (review.js) or AskUserQuestion.
- Give full absolute paths in anything the user reads; plain wording, no codenames.
