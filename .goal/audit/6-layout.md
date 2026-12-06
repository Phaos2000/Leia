# Audit 6: layout, grid, sizes

1. BUG: play pad upper-cases chord names: Am7 shows "AM7" (reads as A major 7), Ebmaj7 "EBMAJ7". tools\leia_app_win.cpp:1089 (keyName + " " + upper(e.name)); mockup hides it (PlayPadGui.h:191 hard-coded "C MAJ7"). Fix: drop upper(), show as main window.
2. BUG: saved-list and WHAT FITS NEXT cells cut names to a fixed length with no "..." (ChordsGui.h:1577, :1614): "C#maj9#11" -> "C#maj9#1", "Abmaj7/Eb" -> "Abmaj7/E" (wrong bass). Fix: drop the cut, use drawCentredSqueezed; in fit cells drop the numeral first.
3. CONFUSING: lower half has no visible groups (design rule 3): rows 22-29 are eight rows of equal boxes with the same 4 px gap; no caption for saved list, WHAT FITS NEXT, MIDI learn; empty memory = 20 blank grey boxes (chords-menu-dark.png y 490-590); PANIC among list/pin buttons. Fix: 1 px rule in the gap between groups (no added height), short captions.
4. CONFUSING: KEEP LAST and UNDO PIN are action buttons (ChordsGui.h:936-937) and again MIDI-learn choices three rows lower (:947-948). Fix: "MIDI LEARN FOR:" caption or LEARN SELECT / LEARN KEEP / LEARN UNDO.
5. ROUGH: three chord rows write chords differently: last-chords "A4 Am7", saved "Am7", fits "VI7sus4 A7sus4" (numeral first). Fix: name first everywhere.
6. ROUGH: contrast: light TEXT_DIM 5e5a50 on BG 9c988c about 2.4:1; light orange text on face (current item, pin, CONFIRM) about 2.6:1; light chord list body about 3.7:1; dark FOCUS/HELP/captions about 3.4:1. Fix: darker light TEXT_DIM; "on" shown by orange lamp/frame with label in TEXT; contrast check in tools\chords_gui\check_palette.js.
7. CONFUSING: light theme: working pickers and NAME filled with darker BG, disabled FAMILY checker looks lighter (chords-memory-1.5x-light.png). Fix: FACE_HI fill for working fields in light theme.
8. ROUGH: FOCUS line cut: details plus help run 120-165 characters, line holds about 107 at 1X ("Ctrl+Left o..."; "STORE then saves it" always lost; ChordsGui.h:1335-1339). Fix: shorter help, or details on LAST line.
9. ROUGH: window position never remembered (leia_app_win.cpp:2475). Fix: save x, y; clamp to nearest monitor work area (sizeWindowAt already clamps). (Same as audit 4 #11.)
10. ROUGH: system DPI awareness only (SetProcessDPIAware :4095), no WM_DPICHANGED/WM_DISPLAYCHANGE: Windows stretches the bitmap on a monitor with other scaling (breaks "never stretched"); a 1.5X window moved to a smaller screen never shrinks. Fix: PerMonitorV2, re-pick size on DPI change, end of move, display change.
11. ROUGH: play pad current chord drawn in the same small font as the note list and VELOCITY (pad-playing-dark.png y about 40). Fix: own brighter, larger slot.
12. NIT: ChordsGui.h:862 calls the memory-cell rule "Exception 15", DESIGN.md numbers it 18; at 1.2X the gap stays 4 px (0.22 of control height vs 0.27 at 1X, 0.26 at 1.5X), so 1.2X looks crowded.
Keep: gridOk checks every size at compile time; columns line up from MENU down to DELETE and STORE in all mockups.
