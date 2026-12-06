# chords-rename: done (commit 2b7d0d2 on claude/chords-rename-leia-7cd8a9, not pushed)

Done: app renamed Leia everywhere visible (tools\leia_app_win.cpp, Leia.exe, Leia.lnk, leia.ini, class/lock, rc, docs, CI). Q54 tick box NEVER SEND TO THE INPUT KEYBOARD (protectinput, default on, bad/missing = on; Exception 6). Q55 mpk225_live_chords_win.cpp and docs\LIVE_STOCK_MPK225_TEST.md deleted, README/CI/docs links removed. Default input = first non-loopMIDI, non-output input, else "No input chosen". Old mpk225-chords-app.ini read once into leia.ini (old kept; presets folder unchanged). Q59 icons: exe/shortcut = light (rc id 1), tray follows theme (ids 1-3 light, 4-6 dark), live switch. Mockups and snapshots regenerated. Build /W4 /WX clean; router test, GUI test, Leia.exe --selftest (PASS), check_palette all pass. Leia.exe copied to D:\000 software projects\MPK225 OpenKlave\local-test (old MPK225-Chords.exe left there).

Look at (light icon previews):
- D:\000 software projects\MPK225 OpenKlave\.claude\worktrees\chords-rename-leia-7cd8a9\design\chords-gui\icon\png\icon-preview.png (four bands; I checked it by eye)
- D:\000 software projects\MPK225 OpenKlave\.claude\worktrees\chords-rename-leia-7cd8a9\design\chords-gui\icon\png\icon-smart-256-light.png, icon-off-256-light.png, icon-free-256-light.png (and -16/-24/-32/-48)

Overlap with chords-preset-library: include\ChordPresets.h (strings only: "# Leia preset" header, kSkip now has "protectinput"), the preset parts of docs\PC_CHORDS_RENOISE.md, tests\test_chords_gui.cpp preset test folder name. Expect small merge conflicts there; keep both sides.
Left as is on purpose: namespace mpk225 in shared engine headers (noted in DESIGN.md); folder name MPK225 OpenKlave in doc paths (Q56); the literal old settings name mpk225-chords-app.ini in code, tests and docs (needed for the migration); firmware files and firmware docs (only the old-tool mention in include\Mpk225PanelControls.h removed).
Not done / for you: docs\images\leia-app.png is now the generated live snapshot (dark), not a real screenshot. Nothing run against real devices.
