# MPK225 Chords app: code audit, 2026-11-21

Scope: `tools/mpk225_chords_app_win.cpp`, `include/PcChordRouter.h`, `ChordsGui.h`, `ChordsGuiModel.h`,
the chord engine headers it uses, `tests/test_pc_chord_router.cpp`, `tests/test_chords_gui.cpp` and the
app's `--selftest`. Branch `development/v0.2-chord-pipeline`, starting at 71844d7 / 4148cb5.
Nothing was sent to the keyboard; no MIDI device was opened during the audit.

Line numbers refer to the files after the fix commits below.

## Summary

| Count | Status |
|---|---|
| 20 | Fixed (commits 79b039d, f115acd, 73cb200, 9f17d69; proposals P1-P5 and P7-P13, commits under each) |
| 1 | Proposed, not changed (P6) |
| 8 | Checked, not a problem |

Build: MSVC `/std:c++17 /EHsc /O2 /W4 /WX` (app `/MT /SUBSYSTEM:WINDOWS` with the .res). All four checks
pass after the fixes: router test, GUI test, app `--selftest`, palette check.

Refresh cost (3000-chord harness, 6000 refreshes, machine at similar load before and after):

| Part, per refresh | Before | After |
|---|---|---|
| Fill the view from the router | ~70-130 us | unchanged |
| Draw the canvas (`render`) | ~1225 us | ~460 us |
| Find the changed area | ~1216 us | ~55 us |
| Total | ~2.5 ms | ~0.6 ms |

All 15 PNG mockups and all self-test snapshots are byte-identical before and after.

## Fixed

### F1. Clock overflows after long uptime (bug)
`tools/mpk225_chords_app_win.cpp:82` (`ticksToMs`, used by `nowMs`).
`c.QuadPart * 1000 / freq` overflows a signed 64-bit number once the counter passes about 9.2e15 ticks.
Trigger: a machine whose performance counter runs at 1 GHz (some do; most run at 10 MHz) and has been up
about 106 days. Time then jumps backwards and strum timing and the note-off scheduler stall.
Fix: whole seconds and the remainder are converted separately. Self-test section 0 checks 200 days at
1 GHz. Commit 79b039d.

### F2. Touchpad and smooth-wheel scrolling did nothing (bug)
`tools/mpk225_chords_app_win.cpp:873` (`wheelNotches`), called from `WM_MOUSEWHEEL`.
`delta / WHEEL_DELTA` rounds every delta under 120 to 0. Trigger: a precision touchpad or a free-spinning
wheel sends many messages of 10-60 each, so the chord list and the pickers never moved.
Fix: the remainder is kept between messages and reset when the direction changes. Self-test section 0
checks 40+40+40 = one notch and the direction change. Commit 79b039d.

### F3. Settings changed in the last 2 seconds lost at shutdown (bug)
`tools/mpk225_chords_app_win.cpp:1021` (`WM_ENDSESSION`).
Settings are saved by a 2 s timer and on `WM_DESTROY`. At Windows shutdown or sign-out the process can be
ended without `WM_DESTROY`. Trigger: change the scale, then shut down within 2 s.
Fix: save on `WM_ENDSESSION` when the session really ends. Commit 79b039d. Not testable in the self-test.

### F4. SysEx input stopped for good after 4 bad messages (bug)
`tools/mpk225_chords_app_win.cpp:945` (`MM_MIM_LONGERROR`).
Only `MM_MIM_LONGDATA` handed its buffer back to the driver. A buffer returned as an error (cut-off or
malformed SysEx, buffer overrun) was never re-queued. Trigger: 4 such errors (4 input buffers), after which
no SysEx from the keyboard arrived until the port was reopened.
Fix: the error buffer goes back the same way, after the same handle and range checks; the half-built message
is dropped and counted. Commit 79b039d. Needs a device to trigger; not in the self-test.

### F5. Oversized outgoing SysEx vanished without a count (cleanup)
`tools/mpk225_chords_app_win.cpp:175`.
A message over 64 KiB returned before the drop counter. Trigger: the input assembler allows 65,536 bytes
plus the closing F7, so a 65,537-byte message passed in and was silently not sent.
Fix: counted in `sysexDropped`, which the status line already shows. Commit 79b039d.

### F6. Stuck note: key held in OFF, then the keyboard unplugged (bug)
`include/PcChordRouter.h:639` (`releaseRawHeld`), called from `closeInput`
(`tools/mpk225_chords_app_win.cpp:246`).
In OFF, keys pass through raw and `rawHeld` waits for their own note-off. `stop()` deliberately keeps them
(a mode change must not cut a held key; the router test checks that). Trigger: hold a key in OFF, pull the
USB cable (or the input port is reopened). The note-off never comes and the note hangs in the music
program.
Fix: when the input closes, a note-off is sent for every key still marked `rawHeld`. Router test added.
Commit f115acd.

### F7. Window refresh about 4x too expensive (performance)
`include/ChordsGui.h:65` (`Canvas::fill`) and `tools/mpk225_chords_app_win.cpp:675` (`refreshAll`).
`fill` bounds-checked every pixel through `set()`; `render` starts by filling the whole 720 x 520 canvas
and then fills most panels again. The changed-area search called the bounds-checked `at()` twice for each
of 374,400 pixels on every refresh. Trigger: every played chord (up to 20 refreshes a second while
playing).
Fix: `fill` clips once and fills row runs; the compare uses `memcmp` per row and scans columns only in
changed rows. A canvas size change now repaints everything. Output is byte-identical. Commit 73cb200.

### F8. BASS help text described the wrong note (cleanup)
`include/ChordsGui.h:340`. The tooltip said "Add the root an octave below", but `addBass`
(`include/PcChordRouter.h:158`, `:321`) doubles the lowest note of the voicing, which is not the root on
slash chords and inversions. Wording now: "Add the lowest chord note again, an octave lower". Reported by
the feature review session. Commit 9f17d69.

## Proposed (all fixed except P6)

### P13. "maj7#11" shape actually contains the 9th (naming)
`include/ChordEngine.h:57`: `{0, 4, 11, 14, 18}` has the 9th (14), so the chord is really maj9#11. Left as
is on purpose: chord vocabulary changes wait for the user's choice (see
`docs/CHORDS_FEATURE_REVIEW_2026-11-21.md`). Reported by the feature review session.

**Fixed in commit 95d18bd:** the shape is now named maj9#11 and a true maj7#11 (0 4 7 11 18) was added. At first, settings files without the `chordnames=2` line still read `maj7#11` as the old shape (maj9#11); that alias was removed later the same day (Q41), so `maj7#11` in any file now loads as the true maj7#11 (C E G B F#).

Ranked, most important first.

### P1. Output port dies silently; status still says it is running (bug)
`tools/mpk225_chords_app_win.cpp:163` (`sendShortRaw`) and `midiOutLongMsg` in `sendLongRaw`.
Return codes of `midiOutShortMsg` are ignored. Trigger: loopMIDI's port is deleted and re-created with the
same name, or loopMIDI is restarted, without Windows sending a device-change message (virtual ports often
do not). The handle is dead, every note is lost, and the window keeps showing the port as open.
Proposal: on the first error, mark the output failed, show it in the status line and tray, and rescan
after a short delay (close and reopen by name). Behaviour change, so left for review.

**Fixed in commit d9ca421:** a failed send marks the output Lost, shows it in the status line, port box and tray, and the port is closed and reopened by name after a short delay. Self-test section 23 (fake ports).

### P2. Stale input handle after a very fast replug (bug, rare)
`tools/mpk225_chords_app_win.cpp:296` (`rescan`) and `:960` (`MM_MIM_CLOSE`).
`rescan` only closes the input when its name has gone. Trigger: the cable is pulled and put back inside
the 400 ms delay, so the name is present again at rescan time while the old handle is dead. Similarly,
`MM_MIM_CLOSE` schedules a rescan, but the rescan keeps the handle because the name is still listed.
Proposal: on `MM_MIM_CLOSE` for the current handle, close the input first, then rescan.

**Fixed in commit 81a3eb0:** `MM_MIM_CLOSE` for the current handle closes the input, marks it missing, notes "closed by the driver: reconnecting" and rescans after 300 ms; late close notices of our own closes are ignored. Self-test section 25 (fake ports, including the same handle value handed out again).

### P3. Window can become unreachable (bug)
`tools/mpk225_chords_app_win.cpp:989` (`WM_SIZE`) and `:410` (`NIM_ADD`).
Minimising hides the window into the tray even if adding the tray icon failed (Explorer not running yet at
sign-in, or restarted). Starting with `--tray` in that state also leaves no way back except starting the
app a second time (which posts "show" to the first copy). (After an Explorer restart the icon is re-added
through `TaskbarCreated`, line 935, so the window is reachable again then.)
Proposal: hide only when `g.trayAdded`, otherwise minimise normally to the taskbar.

**Fixed in commit a040138:** hiding (minimise, the Hide button, a tray click, `--tray` at start) uses `SW_HIDE` only when the tray icon was added; otherwise the window minimises to the taskbar. Self-test section 24.

### P4. Refresh timer runs 20 times a second while idle (performance, small)
`tools/mpk225_chords_app_win.cpp:1384`. The 50 ms timer wakes the process even when nothing changed
(the work is skipped, but the wake-ups remain). Proposal: post a message when `dirty` is set and use the
timer only as a rate limit. Low value; current idle cost is tiny.

**Fixed in commit 8771184:** after each window message, `armRefresh()` starts the 50 ms timer only if something changed; a tick with nothing to draw stops it. Self-test section 28.

### P5. Painting ignores the dirty rectangle (performance)
`tools/mpk225_chords_app_win.cpp:603` (`paint`). `refreshAll` invalidates only the changed area, but
`paint` stretches the whole canvas every time. At zoom 2x that is ~1.5 million screen pixels per played
chord. Proposal: blit only `ps.rcPaint`, converted back to canvas coordinates.

**Fixed in commit b62d42e:** `paint` copies only the canvas area under `ps.rcPaint`, widened to whole steps where canvas pixel edges land exactly on window pixels (every 2nd canvas pixel at 1.5x), so the picture is the same as a full copy. Self-test section 29 paints the window in many small parts at each zoom and compares it pixel for pixel with a full paint.

### P6. Every refresh rebuilds all 12 tiles and the whole chord list (performance)
`include/ChordsGui.h:681` (`fillFromRouter`), `include/ChordsGuiModel.h:71` (`computeRows`, which also
copies the candidate list). About 70-130 us per refresh. Proposal: recompute tiles and rows only when the
key, scale, mode or a chord choice changed (a version counter on the router). Now the larger remaining cost
is `render` itself (~460 us), so this is optional.

**Not changed (2026-11-21):** left as is. The saving is about 70-130 us per refresh against ~460 us for `render`, and a version counter would have to be bumped by every input that changes tiles or rows (key, scale, mode, chord choices, voicing, LEAD TO, presets, theme, knob, list scroll); one missed bump shows a stale list. Not worth that risk now.

### P7. Self-test speed check is flaky on a busy machine (cleanup)
`tools/mpk225_chords_app_win.cpp:1308-1309` (fail 17). The 30 s limit and the "last part not more than
2x the first part + 500 ms" rule failed once during this audit with the machine at 76% load from other
work, and passed on rerun. After F7 the run takes about 4-6 s, which leaves much more room, but the ratio
rule still depends on load. Proposal: compare per-refresh CPU time of the thread (`GetThreadTimes`)
instead of wall-clock time.

**Fixed in commit 3d282c1:** section 16 now times the thread with `GetThreadTimes` (CPU time) and prints the wall time beside it.

### P8. Second copy posts "show" to nothing during the first copy's start-up (bug, rare)
`tools/mpk225_chords_app_win.cpp:1356`. If two copies start at the same moment, the second finds the
mutex but not yet the window, so nothing comes to the front. Proposal: retry `FindWindowW` a few times
over ~1 s.

**Fixed in commit 21bb1b1:** the second copy looks for the first copy’s window 20 times, 50 ms apart. Self-test section 26.

### P9. `closingIn` flag does nothing useful (cleanup)
`tools/mpk225_chords_app_win.cpp:236`. Posted `MM_MIM_*` messages are handled after `closeInput`
returns, when the flag is already false again; the handle comparison is what actually protects against
stale messages. It only fails if Windows hands out the same handle value to the next open, and the buffer
`MHDR_DONE` check then still blocks re-queueing a freed buffer. Proposal: remove the flag or comment that
the handle check is the guard.

**Fixed in commit 9abe289:** the flag is removed; a comment says the handle check, the list of handles we closed and the `MHDR_DONE` check are the guards.

### P10. Notes on other channels are not released on unplug (bug, minor)
`include/PcChordRouter.h:555`. `rawHeld` tracks only the keyboard channel. Notes passed through on other
channels (pads in pass-through, a split zone) can hang if the cable is pulled while they are held.
Proposal: track pass-through note-ons on all 16 channels, or send CC 123 on the channels seen.

**Fixed in commit 1666dd6:** `rawHeld` now covers all 16 channels (OFF, unmapped pad pass-through, other-channel pass-through), and unplug releases every one. Router test added. A pad note pressed while OFF is now also released raw after OFF ends.

### P11. Long install paths are cut off (bug, rare)
`tools/mpk225_chords_app_win.cpp:355` and `:448-451`. `GetModuleFileNameW` into a `MAX_PATH` buffer
truncates paths over 259 characters, so the settings file and the desktop shortcut would point to a wrong
folder. Proposal: grow the buffer while the call reports truncation.

**Fixed in commit 7e0c334:** `exePath()` grows the buffer up to 32768 characters while the call reports truncation; used by the settings folder and the desktop shortcut. Self-test section 27.

### P12. No fuzz test for the settings file (test gap)
Self-test section 11 checks that saved settings load back and that rejected lines are reported.
`applySetting` (`include/PcChordRouter.h:734`) parses each value with a `tryParse...` function and counts
a failure as a bad line, keeping the old value; reading it shows no path that accepts an out-of-range value,
but bad values (scale 99, channel 40, negative knob CC, overlong port names) are not tested line by line. Proposal: a small table-driven test of bad values in `test_pc_chord_router.cpp`.

**Fixed in commit 08041e3:** a table of 50 bad settings lines in `tests/test_pc_chord_router.cpp`; each must be counted as one bad line and leave the saved settings unchanged, plus a mixed good/bad file.

## Checked, not a problem

- Hidden FIXED mode from the settings file: `mode=fixed` is accepted by `loadIni`, but the app turns it into
  SMART right after loading (`tools/mpk225_chords_app_win.cpp:1378`), so the window never shows SMART while
  the router plays FIXED. The next save writes `mode=smart`.

- Chord knob turned while a key is held: `handleKnob` re-plays the held key; `ChordEngine::noteOnVoicing`
  releases the old voicing first with per-note reference counts, so no note is left on.
- Latch: pressing the same latched key again releases and re-plays correctly; `releaseLatched` runs when
  latch is switched off (`tools/mpk225_chords_app_win.cpp`, latch toggle).
- Mode pad while keys are held: per-key engine state releases each chord with its own key's note-off.
- Mode change with keys held in OFF: those keys keep sounding and their note-off goes out raw (router test).
- Thread races: input uses `CALLBACK_WINDOW`, so every MIDI message is handled on the UI thread; the
  strum timer only posts `WM_APP_TICK` (guarded by `tickPosted`). No shared state across threads.
- Unbounded growth: the router log is capped at 64 lines (checked in the 3000-chord harness); input SysEx
  is capped at 64 KiB; output buffers are a fixed ring of 8.
- Tray and handles: the tray icon is only updated when its text or icon changes (self-test fail 17 checks
  it), re-added after an Explorer restart, and removed on `WM_DESTROY`; `midiInOpen`/`midiInClose` and `midiOutOpen`/`midiOutClose` are paired,
  and every prepared `MIDIHDR` is unprepared before close. Several copies at once are blocked by the named
  mutex (see P8 for the start-up race).
