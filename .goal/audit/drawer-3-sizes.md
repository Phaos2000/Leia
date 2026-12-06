# Drawer review 3: window sizes, screens, window behaviour

Numbers: client heights from finishMetrics (include\ChordsGui.h:148; today 640 / 741 / 975, asserted 277-279), row pitch 19 / 22 / 29 (x2, x3, x4 for 2X-4X), frame from AdjustWindowRect with kStyle (tools\leia_app_win.cpp:102, 874), about +29 px at 100% scaling. The header row takes the place of the three memory rows, so closed = today minus 2 rows and open = today plus 1 row (if no caption rows).

Window height, closed / open (today): 1X 631 / 688 (669); 1.2X 726 / 792 (770); 1.5X 946 / 1033 (1004); 2X 1233 / 1347 (1309); 3X 1835 / 2006; 4X 2437 / 2665.
Work area with a 40 px taskbar: 768 gives 728, 900 gives 860, 1080 gives 1040. So: 768 fits 1X both ways, 1.2X closed only (2 px spare); 900 fits 1.2X both; 1080 fits 1.5X both, 7 px spare open (today 36); 1440 fits 2X; 2160 fits 3X.

1. CONFUSING: the brief's "720x583 at 1X" is the canvas from before the memory rows; it is 640 now. With its own header row, closed is 602, not 583. "3 rows shorter" holds only if the drawer adds no caption rows; each caption row adds one pitch to the open height. Fix: captions take no new row (the 1 px rules of audit C1); update the static_asserts to the numbers above.

2. BUG, DECISION: the header makes the open window one row taller than today. 1.5X open on 1080 has 7 px to spare; at 125% Windows scaling (frame about 36, taskbar about 50) it is about 1040 against 1030 and no longer fits, where today's 1011 does. One caption row breaks 1080 even at 100% (1062). Options: (A, recommended) while open, the header row also carries the four memory actions (header text cells 0-1, actions cells 2-5), so open = today's height and closed = today minus 2 rows; (B) keep it as planned and accept losing 1.5X on 1080 laptops at 125%.

3. DECISION: what "fits" measures. First run on the user's 768 screen (closed, 4X steps down, :2473-2478) lands on 1.2X closed (726 of 728); opening needs 792. (A, recommended) a size fits only if it fits open: startup, ZOOM menu greying (:1834) and drag snap (:1304) all use the open height; the window never changes size to open; 768 stays at 1X as today. (B) fit by current state; opening steps down to the biggest size that fits open, closing returns to the chosen size; the font and width change under the mouse. (C) refuse, with "SAVED LIST NEEDS ZOOM 1X ON THIS SCREEN".

4. BUG: the clamp moves the top (sizeWindowAt :899-901). At 1.5X on 1080 the closed window has only 94 px of room, so opening moves it up by as much as 87 px. The pointer, still where the header was, is now over WHAT FITS NEXT (3 x 29 = 87). The second click of a double click (WM_LBUTTONDBLCLK goes to onMouseDown, :2387) presses a fit cell and sounds a chord. The same happens at 1X on 768 (40 px of room). Fix: toggle on button-up only when the press began on the header; ignore clicks for GetDoubleClickTime() after a toggle that moved the window.

5. ROUGH: creeping up. Closing after a clamp leaves the window higher, it never returns, and remembered position saves the clamped spot. Fix: keep the top the user chose (title drag, WM_EXITSIZEMOVE) apart from the shown top; open shows the clamped chosen top, close returns to it; save the chosen one.

6. BUG: play pad. openPad places it just under the main window (:1203-1207) and sizePad never moves it (:1194). It is always on top (:106), so opening the drawer slides the three status lines under its left 378 px. On 768 the pad is already clamped up to about y 468, covering main from 468 to 631, including the header's text. Fix: if the pad's top is within a few px of the main window's old bottom, move it down by the growth (and back up on close); with no room below, put it to the right (726 + 378 = 1104 fits a 1366-wide screen).

7. BUG: remembered position on a second monitor. The window is created at CW_USEDEFAULT (:2475), the size is checked against that monitor (:2478), then sizeWindowAt clamps the saved x, y to the monitor the window is on now (:879), which pulls it back to the primary. Fix: build the target rectangle from the saved x, y and drawer state, take MonitorFromRect, step the size down until it fits that monitor, create the window there, and show it last (keeps today's no-flash order, :2479-2482).

8. ROUGH: a move to a shorter monitor (title drag, Win+Shift+arrow) never refits (audit 6-layout #10). Opening the drawer there clamps the top to the screen and still runs off the bottom, because sizeWindowAt never checks zoomFits. Fix: the toggle, WM_EXITSIZEMOVE, WM_DISPLAYCHANGE and a work-area WM_SETTINGCHANGE all rerun the rule from #3.

9. CONFUSING: the drag snap divides by zoomH(0) (:1300, :1316). It must use the 1X height for the current state (602 or 659), or a closed window measures 0.91X. Should dragging the bottom edge open the drawer? Recommend no: the drag only changes ZOOM, and the header is the only toggle. At 1X closed, 48 px of downward drag already snaps to 1.2X.

10. ROUGH: hidden or minimised. X hides to tray by minimising and then hiding (:2377, :619). SetWindowPos on a minimised window does not change its restored size, so a toggle while hidden (number pad, pedal, a future shortcut) restores at the old height, with the status lines cut off or smeared (paint repeats the last row, :957). Fix: when IsIconic, apply the size in showWindow (:640) or on SIZE_RESTORED.

11. ROUGH: a flash as the window grows. sizeWindowAt sizes the window before the new picture exists (:901, then :904), and WM_ERASEBKGND draws nothing (:2379), so the new strip (57 px at 1X, 228 at 4X) can show black for one frame, which is visible in the light theme. Fix: refreshAll first (paint clips a taller picture, :955), then SetWindowPos and UpdateWindow; no second refreshAll from the click handler.

12. NIT: maximise, Aero Snap and Win+Up do not apply (no maximise box or sizing frame, :102); Win+Down hides to tray. There is no WM_SIZING; the drag is the app's own, with capture, so there is no resize loop. Keep it so: do not add a sizing frame for the drawer.

13. NIT: gridOk (ChordsGui.h:244) checks the three drawing sizes, not six. Add a self-test: for every size and both states, picture height x kZoomMult == client height from frameFor, and layout().h (:878) == the Metrics height for that state (today two separate sums, :148 and :878).

Keep: growing downward with the header fixed; status lines last; width unchanged; closed on first run; never stretched; sizing before the first show.
