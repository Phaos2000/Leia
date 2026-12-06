# Drawer review 5: code structure, state and tests

Read from HEAD (include\ChordsGui.h, tools\leia_app_win.cpp, tests\test_chords_gui.cpp, include\PopupMenuGui.h).

1. BUG: the canvas height is a compile-time constant. Metrics.H (ChordsGui.h:114-165), kH (333-338), the Canvas default (378), constexpr zoomH (617-630), the height static_asserts (277-279), frameFor / zoomFits (leia_app_win.cpp:872, 887), `Canvas next; render(v, next);` in refreshAll (989) and self-test 29's `g.canvas.h != kH` (3376) all assume one height. Fix: one function, `canvasH(size, open) = layout(inside, open).h`, and `zoomH(z, open)`. Every caller passes the drawer state. refreshAll builds `Canvas next(kW, canvasH(...))`.

2. BUG: the layout cache is keyed only by size and variant: `static Layout cache[kMetricsCount][2]` (883-889). The row fields rowMemActions / rowMem / rowFit / footY are also copied into Metrics (114-165) and kRow* (333-338). Fix: `cache[size][inside][open]`, `buildLayout(inside, open)`. Read the rows from the Layout only and delete the Metrics and kRow copies.

3. BUG: hidden controls are still live. controls() (891-974) has no visibility flag. render (1283-1346) draws every control and draws the memState bevel unconditionally (1316). hitTest (1349), canFocus (1363), tabNext (1365) and arrowNext (1378) see all of them, and self-test 29 fails because the rects fall outside the shorter canvas. Fix: add `Control.visible`. A hidden control gets an empty rect (Rect::contains at 27 is already false for w = 0). canFocus requires visible; render skips hidden controls and the bevel.

4. BUG: focus and keys can still reach hidden cells. onKey (2216-2239) sets focus to C_STORE or C_MEM0+n on Delete and Ctrl+Left/Right, and Delete on a focused memory cell removes an item, all with no layout check. Fix: on close, move focus to the header row if it sits in the drawer. Guard those onKey branches by visibility. Keep memoryKey (1761), Ctrl+Z / Ctrl+Y (2212) and pedals working while closed, as planned.

5. DECISION: what if the open window no longer fits the screen? zoomFits (887) and createMainWindow (2452-2484) step the zoom down against one height.
   - A (recommended): always fit against the open height, so opening never needs a new zoom.
   - B: when opening, step the zoom down if the window would not fit.
   - C: refuse to open and show a note in the status line.

6. RISK: edge-drag snapping (zoomNearest 1297, edgeDragMove 1308) uses zoomH(z)/zoomH(0) as its base. Use the current drawer state's heights, or the snap lands on the wrong zoom.

7. RISK: sizeWindowAt (894-905) clamps y to the work area, so opening near the screen bottom moves the top up. That breaks "top-left fixed". The planned position memory would then save the clamped spot. Fix: save the position the user chose, not the clamped one, and clamp only on the screen.

8. RISK: toggling mid-gesture. A toggle during a memory hold, a mouse press with capture (onMouseUp held-cell range 2155), an edge drag (WM_MOUSEMOVE 2405) or a keepOpen MENU setting (1468-1551) resizes under live state. Fix: one `setDrawer(open)` that calls memoryHoldEnd, clears g.pressed, releases capture, cancels any edge drag, fixes focus, calls sizeWindow, then saves. Ignore the toggle while an edge drag is running.

9. RISK: menus. popupUnder (1440) anchors to a cell rect, and PopupMenuGui.h:477 clamps to `layout(v.labelsInside).h`, which needs the drawer key too. The new right-click menu on saved cells must close before any toggle. A keepOpen menu must not toggle the drawer under itself.

10. ROUGH: self-test 34 (3895-4040) clicks centre(C_MEM0), C_MEM_NEXT and C_FIT0, and act() (1940) rejects a control only when it is disabled. It must open the drawer first. act() should also refuse hidden controls, except for the keys and pedals.

11. ROUGH: mockups and the contact sheet. contactSheet (2038) uses `cellH = kH + ...` and a default Canvas. writeMockups (2093) and writeReviewImages (2126) need open and closed files (for example a `-drawer`/`-closed` suffix), and the cell height must be the tallest of the two. Demo state 9 "memory" must render open. Decide whether variant F gets both states. The pick is to give it both, because the host test already covers F.

12. ROUGH: the ini setting. guiIni (ChordsGui.h:1761) and GuiPrefs (1701): add `drawer=open|closed`. A missing or unknown value means closed. Write it inside the same atomic write. Extend the self-test round trip (leia_app_win.cpp:2959-2969).

13. ROUGH: host-test hardcodes. test_chords_gui.cpp:278 (`foot == rowFit + kPitch`), 297-298 (wantH 640/741/975, `lay.h == kH`), 302-310 (variant F want[] and `kH + 5*kPitch`) and 313 all assume the drawer open. Parameterise them by state.

14. NIT: the comment "canvas 720 x 583" (ChordsGui.h:167) is stale. The real 1X height is 640. Fix it while those numbers are being touched.

## Proposed structure
- `View.drawerOpen` (default false), read from and written to leia.ini.
- `buildLayout(inside, open)`. When closed, the three drawer rows get empty rects, and the header and foot move up 3 rows. `g.h` comes from the foot as it does now.
- `Control.visible`. canFocus = focusable && enabled && visible. hitTest, render and arrowNext skip hidden controls.
- `zoomH(z, open)`, `frameFor(z, open)`, and zoomFits against the open height (5A).
- `setDrawer(open)`, the only place that toggles the drawer (finding 8).

## Tests to add
- Layout: 3 metrics x 2 variants x 2 states pass gridOk. Closed h = open h - 3*pitch. The status lines are last in both states. The bottom margin is equal.
- Hidden controls have empty rects, are never hit, never focused and never drawn. Tab and the arrow keys never land in a closed drawer.
- Self-test 29 runs for all 6 zooms x 2 states: canvas and window size match zoomH(z, open), and every visible control is inside the canvas.
- A toggle changes the canvas size, does a full invalidate, and keeps the top-left fixed where the screen allows.
- While closed: keys 1-8, number pad 1-8, a learned pedal and Ctrl+Z still work, and a click at the old C_MEM0 spot does nothing.
- A toggle during a hold sends the note-offs and clears pressed.
- The ini round trip works. A missing key means closed. The first run starts closed.
- The demo and mockup files exist for both states.

## Keep
paint() already works for any canvas size (951-986). refreshAll already does a full invalidate on a size change. memoryKey does not depend on the layout. Empty rects are never hit. The per-size Metrics/UseSize structure is sound, and menus anchored to the top rows are unaffected.
