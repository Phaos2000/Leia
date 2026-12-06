# leia-audit-fixes: done, with these notes

All audit items (B1-B17, C1-C40, section-4 nits) are fixed and committed on development/v0.2-chord-pipeline, except the ones below. Test build: `D:\000 software projects\MPK225 OpenKlave\local-test\Leia-audit.exe` (your `Leia.exe` is untouched).

## Not done, with reasons
- C30 (per-monitor DPI): skipped. The window is drawn at fixed pixel sizes (1X-4X) to stay sharp; Windows' DPI scaling would blur it.
- C36 (MIDI on a worker thread): skipped. MIDI input already arrives on the window thread (CALLBACK_WINDOW), saves happen only on your actions, and redraws only happen when something changed; nothing blocks.
- C1 (captions and dividers): replaced by the saved-list drawer (Q136).
- C39: already covered by existing tests; no change needed.
- QWERTY_MODE_DESIGN.md keeps the name of the music program it was researched with: it is a research note about that program's key handling, with its sources. Only the renames were changed there.
- AUDIT_2026-11-28.md is not edited: Q127 is replaced by Q136 (the drawer).

## Choices made (tell the parent if you want any changed)
- The drawer header sits in the saved list's action row (no extra row).
- Right after a preset load, UNDO PIN reads UNDO LOAD until any setting changes.
- CHORD SELECT learns knobs, sliders and pedals only; the other seven jobs also learn keys and pads.
- When a control has just been learned (including K5 taken by itself), Leia sends it once with value 0.
- Export options are not saved while REMEMBER SETTINGS is off.
- An "on" lamp is left out when the lamp and the label do not both fit.

## For you to try
- Run `Leia-audit.exe` and check the drawer, the saved-cell right-click menu, the export panel and MENU > MIDI. Do not tick START WITH WINDOWS unless you want it.
