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

## Remaining user-facing prototype work

The graph is live, but the compact Bank/SKETCH browser is not yet implemented.
Do not present either current executable as the complete B interaction prototype.

1. Add Bank/SKETCH views in the existing memory region with shared memory colour
   semantics. Keep dimensions and all existing unrelated colour choices unchanged.
2. Bank browsing has its own page and stable record ID selection. Do not repurpose
   learned actions, 1–8, MIDI slots, sketch cursor, sketch page, or routing mode
   according to whichever view is displayed. Use distinct control IDs where necessary.
3. Bank card audition is explicit and transient. Save silently from any capturable
   source; assign a stable bank record to an exact MIDI key; append a record to
   Sketch by its stable identity. Show usage before deletion; default to no cascade.
4. Separate TRY NEXT source from selection/cursor changes caused by silent edits,
   page navigation, undo, and temporary audition. A user's actual performance or
   explicit exploration-source choice can change suggestions; suggestions never
   change a key's assignment just by being offered or heard.
5. Pass synchronized VST3 graph to the editor; guard bank card actions using the
   captured graph revision/ID, not page-relative positions or names.
6. Validate both implementations against mouse, keyboard, learned MIDI, host
   automation, saved/reopened state, replacement races, and held-note lifetime.
   No manual testing is required from Phaos during this pass.
