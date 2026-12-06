# Audit 4: menus, tray, settings

1. BUG: ticking REMEMBER SETTINGS back on overwrites the file with defaults plus an empty list (tools\leia_app_win.cpp:543-546, 1807-1810). Fix: reload g.keptIni first. (Same as audit 2 #2.)
2. BUG: saved list depends on REMEMBER SETTINGS: stores while off lost at quit (:525); note only says "next start uses the defaults" (:1809). Fix: always write memitem lines.
3. BUG: failed save silent, file overwritten in place (:523-528; PcChordRouter.h:1119-1124); read-only folder loses everything silently; kill during shutdown save (:2430) cuts leia.ini. (Same as audit 8 #1.)
4. CONFUSING: no QUIT in the window. STAY IN TRAY on: X, Alt+F4, taskbar Close all hide (:2427); with no tray icon the window minimises (:619-627), so the app cannot be quit. Fix: QUIT in MENU > APP; close quits when no tray icon.
5. CONFUSING: STAY IN TRAY unclear: minimise always hides to tray (:2377), the option only changes X. Notes say "Stay in tray when closed" (:1814), "Remember settings" (:545, :1808), not menu labels. Fix: rename X HIDES TO TRAY; notes use menu labels.
6. ROUGH: WM_ENDSESSION only saves (:2430-2432); held/latched notes not released, port not closed. Fix: close pad and output (:343-346).
7. ROUGH: one wheel tick over PRESET loads a preset, no undo (:1896-1902, 785-816): replaces every per-note choice, cuts notes, saves. Fix: UNDO for preset load, or wheel only on focused PRESET.
8. ROUGH: missing: version/ABOUT, GUIDE link, START WITH WINDOWS (guide asks for a hand-made --tray shortcut, PC_CHORDS_GUIDE.md:31). MIDDLE C NAME only in tray MUSIC (PopupMenuGui.h:175-178). Fix: START WITH WINDOWS (HKCU Run, --tray), GUIDE, ABOUT in MENU > APP; MIDDLE C NAME into VIEW.
9. ROUGH: double-click on tray icon toggles 3 times (WM_LBUTTONUP and WM_LBUTTONDBLCLK both toggle, :2355-2357). Fix: ignore DBLCLK.
10. ROUGH: second copy posts without AllowSetForegroundWindow (:4089-4093), first copy's SetForegroundWindow (:643) may be blocked. Fix: call it before PostMessageW.
11. ROUGH: window position not remembered (CW_USEDEFAULT, :2475). Fix: save, restore with SetWindowPlacement clamped to screen.
12. NIT: CLEAR LIST immediate (:1795-1799) while CLEAR PINS and DELETE confirm (:1979-1986); empty list saved at once so UNDO does not survive a restart. PopupMenuGui.h:95 comment "Picking closes it" stale; guide :42 omits WRAP keeps menu open; no key opens MENU (F10/Alt); tray MODE caption explains OFF only; QUIT right beside SHOW WINDOW.
Keep: second copy brings first forward; 2 s saves; tray icon back after Explorer restart; minimise instead of hide without tray icon.
