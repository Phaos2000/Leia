[WORK:chords-grid]
# Task: MPK225 Chords app: grid-locked, symmetrical window layout (tidy commit)

## Goal
The user says the app already looks good; this is tidying to their grid rule. Source: `D:\000 software projects\TECH-WIKI\design\USER_DESIGN_PRIORITIES_ERA_GRID_UX_20261101.md` section 2 (read it first, plus its acceptance checklist). Applies to the whole window, including the new sent-notes readout, VOICING, LEAD TO and the preset controls added by the chords-presets session (already committed before you start).

## Done when
- One declared layout grid in `D:\000 software projects\MPK225 OpenKlave\include\ChordsGui.h`: shared spacing and size constants, integer coordinates; every control position derived from them.
- All buttons the same width and height. If one label needs more room, widen the whole set; no single odd button.
- Text truly centred in every button and readout, equal padding on all sides.
- Exact vertical and horizontal alignment: column edges shared, row baselines shared, edges flush with each other and with panel edges; no staggered rows or columns; left and right margins equal.
- Justified rows: each row of controls stretches to fill its panel width evenly (equal gaps, first and last control flush to the margins), no ragged leftover space.
- Any 1 px drift or near-alignment is a defect. A deliberate exception must be written in a comment in the layout code.
- A layout test in `D:\000 software projects\MPK225 OpenKlave\tests\test_chords_gui.cpp` (or a `--selftest` layout check) that asserts, for every row of controls, at default window size and at least one other size: equal sizes, centred text rects, flush shared edges, equal gaps, filled rows, equal margins.
- Snapshots re-taken and checked by eye (dark and light), mockups in `D:\000 software projects\MPK225 OpenKlave\design\chords-gui\mockups` updated, `design\chords-gui\DESIGN.md` updated.
- All four checks pass with /W4 /WX (build tests, test_chords_gui, app `--selftest`, `node tools/chords_gui/check_palette.js design/chords-gui/mockups`). One local commit.
- Inbox note `D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\chords-grid.md` (what changed, before/after, any exceptions, questions), `node "C:/Users/Admin tempt/.claude/tools/work.js" done chords-grid "<summary>"`, one-line message to the session that started you, final message 1-2 lines.

## Context
- You are the only session allowed to edit the window layout now. The audit-fix session starts after you.
- Keep earlier user decisions: chord-glyph icon; K5 chord knob; list follows the knob; pads stay dark; no Renoise branding in UI text; plain English; dark and light themes; keyboard tab order (the control enum order in ChordsGui.h is the tab order).
- Keep behaviour identical: only positions/sizes change. Self-test clicks controls by their rects, so derive rects from the same layout.

## Gotchas
Everything in `D:\000 software projects\MPK225 OpenKlave\.handoffs\done\2026-11-21-1834-chords-presets.md` "Gotchas" applies (build scripts `D:\000 software projects\MPK225 OpenKlave\.handoffs\chords-build-full.bat` and `chords-build-extra.bat`, commands, never touch the keyboard or flash, files never to commit, commit identity, no push, child rules). Read it.
