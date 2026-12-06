[chords-extras] DONE - four local commits on development/v0.2-chord-pipeline, not pushed

- c5cee3b  Q41: maj7#11 in old settings files and presets loads as the true maj7#11.
- 915f69d  Q42: presets leave out the chord knob and the pads.
- b471d00  Middle-C name setting C3 / C4 / C5 (default C4).
- d7785fa  Q46: PAD CONTROLS removed; pads always pass straight through.
  - Tools row: RESET NOTE, RESET ALL, PANIC, SHORTCUT at one width from the left margin, then LEAD TO filling to the right margin.
  - Arrow keys: Left from LEAD TO goes to SHORTCUT; Right from LEAD TO goes to LATCH just below.
  - Old settings files and presets with padcontrols= / pads= / padchannel= load with no bad lines; the lines are ignored and no longer saved.
  - Unplug still releases notes that were passed through (audit P10).
  - The command-line bridge (MPK225-Live-Chords) also lost its pad options: --no-pads, --pad-notes, --pad-channel, and pad learning. Docs updated: PC_CHORDS_RENOISE.md, DESIGN.md, LIVE_STOCK_MPK225_TEST.md, SMART_CHORDS_UX_DESIGN.md (kept as history, with a note), README.md.

Checks after each item: build OK, 12 unit tests pass, GUI tests pass, app self-test passes, palette check passes (17 files). Mockups regenerated and committed.
New exe copied to D:\000 software projects\MPK225 OpenKlave\local-test\MPK225-Chords.exe (sha256 a743cce2...b3a9, same as the build).

Found, not fixed (outside this task): the command-line bridge's own --selftest already fails at HEAD before these changes.
- Check 20 expects 73 harmony suggestions; there are now 89.
- Check 24 expects the FREE-mode chord knob to step once on the first move.
- The build script does not compile that tool, so nothing caught this. With those two checks skipped in a scratch copy, the rest pass, including the rewritten pad checks.

Questions: none.
