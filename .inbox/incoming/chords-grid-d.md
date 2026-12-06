# chords-grid-d: layout D is the app's layout, committed (not pushed)

Note: written in the worktree (a hook blocks the base checkout's .inbox). Parent: please move it to
D:\000 software projects\MPK225 OpenKlave\.inbox\incoming\. Not committed.

Branch `chords-grid-rework`, commit b80957c (on top of d9eecb1), worktree
D:\000 software projects\MPK225 OpenKlave\.claude\worktrees\chords-grid-rework-5bf936. Not pushed, not merged.

Checks: build clean at /W4 /WX; GUI tests pass (checkGrid at 1x and 2x, both layouts); router test passes;
app self-test with --no-ini passes; palette check passes (17 files).

## Cut-off text: fix chosen
Short forms in the boxes; the menu that opens from each box keeps the full text, as do the settings files and
the router. Every picker keeps its cells, so the six cells and the halves/thirds rows are unchanged.
- VOICING is named "VOICE" in its box ("VOICE: Rootless"); the control and its help keep "VOICING".
- RANGE "In key + spice" shows "Spice".
- LEAD TO shows the numeral only ("LEAD TO: III" for "III (F#quartal)"). This picker was also cut off in D.
Why: with the name inside, a one-cell picker has room for only 8 characters after "RANGE:" and 6 after
"LEAD TO:". No shorter prefix fits "In key + spice" (14 characters) or LEAD TO values (up to 15), and
renaming the values everywhere would change the display text and the settings.
A new test checks every value of KEY, SCALE, LAYOUT, COLOUR, RANGE, VOICING, FAMILY and LEAD TO over every
scale and all 12 keys, in both layouts. DESIGN.md has the D grid and this as exception 14.

## Images
- Playing, light (direct path):
  D:\000 software projects\MPK225 OpenKlave\local-test\grid-rework\after-D\chords-playing-light.png
- Every state light and dark plus the contact sheet: D:\000 software projects\MPK225 OpenKlave\local-test\grid-rework\after-D\
- Overlays (D and F, light and dark), replaced in D:\000 software projects\MPK225 OpenKlave\local-test\grid-rework\overlay\
- after-F\ and variant-D\ untouched.

## Questions
1. [info] Port and preset names come from the system or the user, so no width is promised for them; long ones are cut in their boxes.
