# Shared chord bank prototype (B)

## Verified checkpoint: 5268ad1

This branch is an isolated prototype. Do not install its binaries over the release or Prototype A.
The old transport/arrangement prototype is not part of this design.

- VST3 owns one stable graph per component. Version 8 state stores its records, key
  relationships and sketch occurrence IDs; controller synchronization carries the graph.
- Standalone owns the equivalent graph through DesktopBankEdits. Router pins and
  ChordMemory are projections, with router-originated assignment edits delegated to the
  same owner. Actual trail velocities are captured, including repeated voicings.
- Standalone settings embed a validated graph and legacy compatibility projections.
  Old settings migrate; remember-off still retains musical work. A malformed graph
  blocks writes instead of silently destroying records. Presets are not musical memory.
- Both modes use global memory undo/redo. Per-key Undo Assign is available only
  when the latest edit really was that single-key assignment.
- Replacement confirmation checks the stable record ID as well as the visible chord.
- No mutation emits MIDI merely because it saves, assigns, or changes the sketch.

Verified on Windows: strict standalone production compile, full application self-test
(including old-settings migration, aliases/repeated occurrences/orphans, remember-off,
corrupt graph protection), fake WinMM output self-test, portable chord-memory and router
suites (router test needs a larger Windows test stack), Steinberg VST3 validator 47/47,
six rebuilt VST3/editor/graph regressions, and the full 19-target existing CTest run (19/19).

## Verified UI checkpoint: 3220c05

Both standalone and VST3 now expose the same compact Bank/SKETCH browser.
No window-height change, no transport, no additional page, and no change to the
existing memory colour family. SKETCH is the initial browser view; BANK shows
its record count and independent page. The performance-mode SKETCH radio is
unchanged, as are the MIDI/learned Sketch mappings.

- BANK: SAVE LAST, independent page arrows/wheel, held audition of a card,
  ADD TO SKETCH using selected record identity, and shared undo/redo.
- Right click (or keyboard menu): SAVE TO BANK / ADD TO SKETCH / ASSIGN TO KEY /
  EXPLORE FROM HERE on eligible captured sources, including TRY NEXT, tiles,
  chord-list rows and last-played history.
- Bank cards offer append, exploration, exact-key assignment and deletion of
  unused records only. Used records show their key/Sketch usage; deletion is
  disabled while referenced. Sketch cells offer stable-ID assignment and explicit
  exploration. Replacement/cancellation and revision guards protect stale menus.
- TRY NEXT source now changes on real performance or explicit exploration;
  navigation, save, append, undo or held auditions do not implicitly select a source.
- Existing learned controls and positional MIDI Sketch routing remain independent
  of the browser. No implicit assignment is introduced.

Verification: strict native standalone build, full Win32 self-test with new Bank
view/identity/silence/held-audition/exploration assertions, fake output-delivery
self-test, portable GUI geometry/render test, rebuilt VST3 model/host/cache
regressions, VST3 validator 47/47. Actual Bank screenshots saved in
build-bank-desktop/snapshots/bank-{0,1,2}-{dark,light}.png and inspected at 1X in
both themes. Standalone prototype: build-bank-desktop/Leia.exe.
VST3 prototype: build-bank-vst3/VST3/Release/Leia.vst3.
Neither is installed over existing Leia.

## Remaining review

Run adversarial interaction review on the working B prototype, especially
discoverability of browser vs performance mode; save-versus-audition language;
stable selection when a record is used elsewhere, reassignment cancellation,
real host MIDI and automation, long banks, editing with notes held, exact source
capture, accessible keyboard paths, and source/status clarity. Evaluate against
Prototype A rather than increasing UI surface area. No user testing is needed
immediately; keep the release and Prototype A untouched.