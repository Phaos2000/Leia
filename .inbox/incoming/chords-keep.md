# chords-keep: chord memory Stage 1 (done)

Commit 51e11a1 on branch claude/chords-keep-stage1-b1f4fe (local only, not pushed or merged), rebased onto development/v0.2-chord-pipeline (includes the Leia rename and the 253 built-in presets).

What is in it: Trail (last 64 chords, newest six shown, click pins and plays nothing), pins (exact notes per key in SMART and FREE, one undo per key, saved as pin= lines in leia.ini), KEEP LAST / UNDO PIN / CLEAR PINS (with CONFIRM), the chord knob renamed CHORD SELECT with MIDI learn for any knob, slider, wheel or pedal (KEEP LAST and UNDO PIN learnable too), voicing default CLOSE. Router, GUI and app self-tests pass at /W4 /WX; palette checks pass. Fakes only.

Decisions made without asking:
- No hold-to-pin: holding a chord is normal playing and would pin by accident, there is no free cell for it, and KEEP LAST already pins with one press.
- Switch pedal on CHORD SELECT: a control that only sends 0 and 127 steps the chord once per press; any value in between marks it as a knob, which steps by travel.
- KEEP LAST and UNDO PIN controls never reach the music program, except in OFF.

Answered 2026-11-27 (user, in this session): A, leave as is. Presets do not keep pins; pins live in the settings file only.

Pictures: D:\000 software projects\MPK225 OpenKlave\.claude\worktrees\chords-keep-stage1-b1f4fe\design\chords-gui\mockups\chords-keep-light.png and chords-keep-dark.png; review images in C:\Users\ADMINT~1\AppData\Local\Temp\claude\97aaffe8415df200\bfd77e42-6c95-4f0c-9c47-69c6ef683fa7\scratchpad\b\review.

Note: the old live chords self-test failed (exit 20) on the untouched base b80957c too; that tool was deleted upstream, so it no longer matters.

## Knob after learn (commit e08b098)
- Cause: chords were in OFF, which passes every control through, the learned one too. Expected, not a learn bug.
- The MIDI readout has no "MIDI"/"KNOB" label now (the lit CHORD SELECT / KEEP LAST / UNDO PIN radio names the job). It shows the control and the last value it sent, e.g. "CC 20 CH 2 =100"; in OFF it reads "OFF: PASSES" and the FOCUS line says the control goes straight to your music program.
- Relative (endless) encoders now work for CHORD SELECT: 1/127 and 65/63, found from a repeated value, one step per two clicks. Limit: until the repeat is seen, a counter-clockwise 1/127 encoder steps the wrong way once.
- Step size for ordinary knobs kept at 8 values per step. "Touch a key first" in SMART left as is.
