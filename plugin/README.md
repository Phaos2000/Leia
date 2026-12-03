# LEIA VST3

Leia generates MIDI events for a DAW. Connect the host's MIDI input or a MIDI
clip to Leia and route its output to an instrument. New instances start in
SMART, like standalone Leia. The original component IDs, parameter IDs, and
version 1–7 component state are supported by this build.

The editor shares the standalone pixel renderer, zoom sizes, chord lists,
preset panel, sketch controls, help renderer, and export formats. The host
supplies tempo and routing. User presets, tuning, export options, theme, and
zoom are saved in the DAW project. Preset text can be shared with the standalone.

See [Parity audit](PARITY_AUDIT.md) for the current verification and open host
checks. The stage notes below document how the implementation developed.

The Windows standalone application and its INI/presets remain independent. The
plugin takes note events from a host and emits chord note events back to that
host. It does not open system MIDI ports, transmit to the MPK225, or synthesize
audio. A silent stereo output and Instrument|Tools classification are used for
hosts that expose MIDI generators as instruments. See the [DAW MIDI routing guide](DAW_MIDI_ROUTING.md) for supported routing mechanisms and the host verification status.

## Implemented

- Shared LEIA ChordEngine, all 73 chord definitions; per-channel ownership.
- FREE-style fixed chord generation and note bypass, generic host parameters.
- SMART default chords: all 45 scales, 12 tonics, 4 extension levels, 3 ranges, 7 voicing styles and both key layouts. Immutable tables prepared off the audio thread; per-channel voice-leading history.
- Exact sample offsets for note events and discrete parameter automation.
- Separate component/controller; versioned host-project state.
- Bounded storage; no heap allocation, system MIDI access, locking, file IO, or
  UI calls in the note-routing path. The host's own callbacks are outside our
  control.
- Note IDs, shared-pitch reference counts, up to eight accepted owners per
  input channel/pitch; rejected events cannot prematurely release held notes.
- Retried note-off delivery on host event-list capacity failures, absent event
  output, or processing stop/resume.
- Both 32- and 64-bit silent audio processing.

Not yet implemented: interactive SKETCH/PIN editing, full FREE voicing selection, MIDI controller
and expression forwarding (including sustain), STRUM, HUMANIZE, independent
bass routing, host-tempo integration, tuning, preset library/sharing, the
custom editor, and full standalone parity. Bypass presently applies to notes
only; it is not full raw MIDI pass-through. MIDI velocities are quantized to
the existing seven-bit LEIA engine; note tuning and release velocity are not
preserved at this stage.

## Architecture

Use the existing shared chord definitions and fixed-memory engine. Keep the
standalone PcChordRouter and its filesystem, strings, vectors and UI activity
out of the real-time callback. Migrate musical behavior with bounded state,
immutable configurations prepared off the audio thread, and differential
tests against standalone behavior. Preserve existing processor/controller
class IDs and parameter IDs. Each instance owns its own performance state.

The pixel-art renderer in include/ChordsGui.h is already platform-independent.
Reuse its palette, fonts and native sizes, with host-view and platform drawing
adapters. Replace standalone MIDI port selection with host routing and transport.
Do not redesign the compact layout without approval and rendered previews.

## Build and verification

Requires CMake 3.25+, C++17 and the recursive Steinberg VST3 SDK checkout
v3.8.1_build_84 (commit 3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96).
The SDK is an external dependency (MIT), not committed into this project.

From the repository root, with SDK in an external directory:

```
cmake -S plugin -B vst3-build -DVST3_SDK_ROOT=/absolute/path/to/vst3sdk -DSMTG_RUN_VST_VALIDATOR=ON -DCMAKE_BUILD_TYPE=Release
cmake --build vst3-build --config Release --target leia_vst3_host_test leia_note_router_test leia_smart_defaults_test leia_editor_model_test
ctest --test-dir vst3-build -C Release --output-on-failure
```

Windows local build uses Visual Studio 18 2026 with -A x64.
Set LEIA_BUILD_VST3=OFF to build the portable tests without the SDK.

Native CMake builds generate the immutable SMART harmony lookup data from the
shared chord builder at build time. The generated source is kept in the build
directory and regenerates when the builder changes; no runtime table allocation
is required. Set LEIA_PRECOMPUTE_SMART_DEFAULTS=OFF to use the portable runtime
builder (also selected automatically when cross-compiling). Both paths are
covered by exhaustive parity tests.
The host test loads the actual built module and exercises its processor and
controller; it is not a mock of the DSP. The SDK validator runs at build time.

.github/workflows/leia-vst3.yml defines native Windows x64, macOS Intel,
macOS Apple Silicon and Linux x64 build/validator/test jobs. Each uploads a
tar.gz of the complete bundle, preserving the bundle layout and file modes.
These jobs have not run yet; the configured GitHub remote is inaccessible.
macOS release signing/notarization and real DAW acceptance are separate gates.

## Next milestone

SMART default mapping implemented with allocation-free precomputed mapping and the current
voicing planner. Verified exact note output, overlap, state changes and
sample offsets against standalone reference cases. Next: interactive SKETCH/PIN editing and the
scheduler, followed by custom editor and complete preset/state integration.

 
## Native DAW MIDI routing

Connect the host MIDI input to Leia and route Leia's generated MIDI to a
destination instrument. Leia is silent; the instrument supplies the audio.
Do not route the dry keyboard directly to the instrument as well.

See [DAW MIDI routing](DAW_MIDI_ROUTING.md) for host-specific steps, recording,
channel limitations, verification and the native test matrix. REAPER 7.86 has
native stored-state MIDI output evidence on Windows and Linux; other host
routes have different verification levels. Pro Tools has no native Leia AAX
build; Logic Pro MIDI FX requires the experimental AU component.

## Stage 3: custom SMART and lead targets

- Full 12 tonic-relative custom chord choices, stored as type plus root offset
  from bass; unavailable choices are retained while automatic fallback sounds.
- LEAD TO OFF / I-X; the shared map determines whether a degree has candidates.
  Generic host parameters list all possible choices rather than filter them;
  the future custom editor will expose only the offered candidate list.
- Immutable bitmap lookup indexed by scale, range, extensions, lead and key.
  The approximately 9 MB table is shared across plugin instances and prepared
  once during construction, not on the audio thread.
- Tagged lock-free atomic state publication (state restores take precedence
  over stale automation snapshots), v3 project state; v1/v2 remain readable.
- All 855,360 default contexts and two custom selections per context compared
  against the standalone map, 7,560 actual note press/release differentials,
  full Windows VST3 validator and loaded-module tests passed.
- PIN and SKETCH were added in stage 4 below. VST3 uses native host events.

## Stage 4: stored PIN and SKETCH playback

- Exact pinned pitches take precedence in SMART and FREE. PINs remain stored
  when SKETCH is active; bypass takes precedence over both.
- Eight consecutive white keys, all 68 supported starts, up to 9,999 stored
  sketch chords (six pitches each), with page and range automation. Edits and
  page/range changes affect new presses only. Entering/exiting active SKETCH
  releases held notes at the parameter event's sample offset.
- Three immutable memory banks per instance; non-audio writers serialize
  changes, audio acquires a bounded read guard. No file I/O, allocation or
  writer mutex in process(). Coherent project restore uses an epoch guard.
- Version 4 saves pins, names, stored velocities, sketch, page and start.
  Playback uses incoming attack velocity. State versions 1-3 remain readable.
- Generic host parameters expose SKETCH mode, start and page. To avoid changing
  existing normalized FREE/SMART automation, SKETCH is a separate override.
  The interactive capture, editing, undo/redo and audition UI is not implemented
  yet. Populated state fixtures prove playback, not end-user composition.
- All three regression suites, 8,704 trigger checks, immutable bank retention
  and 47/47 SDK validator tests pass on Windows. Actual module host tests
  exercise overlapping notes, state restoration, malformed state and
  sample-accurate mode changes. macOS/Linux and DAW testing remain pending.

## Stage 5: performance scheduling

- Sample-accurate STRUM (up/down/alternate, ring/one step, fixed/velocity
  and host-tempo note value rates), HUMANIZE and LATCH.
- Fixed storage per channel/pitch, due events spanning process blocks,
  shared pitch ownership and cancellation on final release, panic or stop.
- Host tempo is sampled at chord onset; tempo ramps within an already
  scheduled strum are not yet tracked. No system MIDI dependency.
- Version 5 state retains performance parameters and reads earlier versions.
  Generic host parameters are temporary until custom GUI integration.
- 47/47 validator tests and all three regression suites passed.
  Independent bass, expression and interactive memory editing remain pending.

## Stage 6: bass ownership and MIDI controllers

- Separate bass output channel or SAME. Every trigger captures its output
  pitches and channels. Global output references prevent premature note-offs
  when chords or independent bass from different input channels overlap.
- Independent bass participates in strumming, humanization, latch, sustain
  and transport cleanup. Rootless slash chords preserve the standalone bass
  choice instead of substituting the root.
- IMidiMapping receives sustain, modulation, pitch bend, channel pressure,
  all notes/sound off and reset controllers. Sustain is internal to the note
  router; expression uses LegacyMIDICCOut events on the input channel.
  Host support for these event types must be checked in real DAWs. Expression
  is not automatically duplicated onto an independent bass channel.
- v6 state persists bass settings. v1-v5 remain readable; old projects default
  to SAME bass channel and BASS off.
- 22,680 SMART chord press/release comparisons (all scales, voicing styles,
  keyboard layouts, bass off/SAME/separate); all three regression suites and
  47/47 Steinberg validator tests passed on Windows.
- FREE still uses fixed chord types; standalone FREE voicing/family behavior,
  full MIDI expression, and interactive memory editing remain pending.

## Stage 7: original pixel-art editor and FREE voicing

- The native VSTGUI editor uses the original 720x590 Leia renderer, controls,
  fonts, colours and scrollable pixel-art popup lists. Both themes render
  without redesign. Host-managed input/output replaces standalone port
  selection; unsupported operations are visibly disabled.
- Musical controls send host begin/perform/end edit gestures. SMART choices,
  key/scale, voicing, layout, lead, FREE family and chord shape, snap, bass,
  latch, humanize, strum, tempo sync, sketch start/page and panic are wired.
- FREE voiced mode is opt-in for pre-v7 projects (select FREE in the editor);
  fixed-shape legacy playback and stable normalized parameter IDs are retained.
  State v7 stores FREE voicing enable and scale snap.
- Native editor opens, receives Windows mouse events and detaches/reopens
  twice in the actual module host test. Windows hosts loading without COM
  initialization use a direct pixel-run fallback if the VSTGUI WIC factory
  is unavailable. SDK module entry points are now explicitly enabled.
- 73,584 FREE and 22,680 SMART standalone playback comparisons passed;
  editor model hit testing and six rendered theme/mode previews passed;
  native host with and without COM, all five CTest cases and SDK validator
  47/47 passed on Windows. macOS and Linux GUI builds remain unverified.
- Memory restored from project state is displayed; real-time played-note
  feedback, interactive capture/editing, audition, undo/redo, preset library,
  sharing, zoom and editor theme persistence are still outstanding.

## Stage 8: interaction parity, not only visual parity

User requirement: the standalone is the authority for every shared control.
Do not promote a new editor feature merely because it looks the same or emits
the right parameter. Compare full mouse, keyboard, focus and capture behavior.

- Regular buttons press on down and commit on matching release. Dragging away
  or losing capture cancels. A chord-list row is captured by pitch class and
  row identity, not a stale visible row number.
- Drop-downs use the exact shared PopupMenu::dropDown and its scroll/keyboard
  methods, centered on the current choice, with grouped scale headings,
  hover independent of the selected item, outside-down dismissal consuming
  the next release, and selection on release. Keyboard arrows, Home/End,
  Page Up/Down, Enter/Space, Escape and type-to-select are wired.
- Both scroll bars use shared scrollPress/Move/Step/Thumb helpers. Thumb drag
  preserves grab offset, clamps at both ends even off-track, keeps focus and
  selected row, and cannot select an item on release. Press outside thumb
  pages immediately; first repeat after 200 ms, subsequent repeats every 50 ms,
  stopping at the pointer or when it leaves the track. Capture loss cancels.
- Smooth wheel deltas accumulate; list and popup move three rows per notch.
  Wheel over a picker uses standalone choicesFor/currentChoice enumeration.
  Wheel outside eligible controls does nothing.
- Main focus, tab/shift-tab, arrows, list navigation and activation use shared
  helpers. Unrelated automation and refresh do not jump a scrolled list or
  reset its keyboard cursor. FREE reset and logo theme toggle match standalone.
- Tests compare model gestures to the original shared popup and list logic.
  The loaded plugin additionally receives real HWND press/move/release,
  native scrollbar drag, VST3 host keyboard events and held-track timer
  dispatch, in both COM and no-COM cases. 5/5 CTest and 47/47 validator PASS.
- The popup remains embedded within the editor rather than an independent
  Win32 popup window. Outside the editor, dismissal depends on host focus/
  capture delivery. Actual Renoise, macOS/Linux and all zoom levels have not
  been tested; the current editor is fixed 1x.

### Interaction acceptance gate for remaining features

PIN/SKETCH and preset work must use the same gesture contract: audition only
while held, captured drag payload/threshold/lifted-cell visual, cross-page
drag, exact move/insert/remove semantics, right-click context commands,
undo/redo, keyboard shortcuts, confirmation and capture-loss cleanup.
Preset/help/menu panels must use the existing shared panel/dropdown model
where possible, including all scrollers and keyboard navigation. Compare
press/move/release/cancel traces to standalone before enabling each feature.
Host routing replaces physical port selectors; unavailable standalone-only
operations must be clearly distinguished. Memory editing, preset sharing,
full menus/help, zoom, theme persistence and live feedback are not complete.

## Stage 9: live playback feedback and chord capture/editing

- Bounded atomic feedback frame records the latest exact voiced pitches,
  velocities, MIDI trigger/channel and six displayed history entries. The
  non-audio editor polls through standard VST3 IConnectionPoint messages at
  50 ms intervals. No messages, locks or heap allocation in process().
  Project restore invalidates old captures; repeated chords deduplicate
  history. Held/playing lamps, active list selection and sent notes use this
  feedback. SMART name spelling is presently plain-speller, rather than
  every standalone contextual accidental spelling. SKETCH indication is
  based on the latest capture, not yet a full held-cell visual state.
- PIN LAST, clicking a trail chord to pin/unpin, one-level undo per key
  and confirmed UNPIN ALL are wired to processor-owned memory. Pins retain
  at most five lowest pitches, as in standalone. Captures keep exact notes
  and velocities (up to six for SKETCH), including OFF and SKETCH playback.
- ADD TO SKETCH preserves the current page; sketch undo/redo retains up to
  64 snapshots, and follows the restored cursor or clamps the page. Insert
  and Ctrl+Enter store; Ctrl+Z/Y undo/redo. New chord/memory revision between
  press and release cancels a stale capture gesture.
- Processor validates command size, payload and content revision, edits
  only on the non-audio connection path, publishes immutable memory banks,
  and returns a revisioned snapshot. Controller applies the snapshot and
  requests project dirty status via the host when supported. State remains
  v7 compatible; session history/undo is not saved. A stale edit cannot
  overwrite newer memory or a restored project.
- Move/remove/clear sketch operations are implemented and model-tested but
  not enabled as incomplete UI gestures. Sketch-cell held audition,
  drag/reorder, context menus, fit-next, preset panels, sharing, complete
  held-cell visual feedback and zoom still need implementation and parity
  tests. Hosts must support VST3 controller/processor messaging; real Renoise
  and macOS/Linux tests remain outstanding.
- Actual module tests verify no audio-thread feedback messaging, note capture,
  deduplication, exact pin playback after changing shape, SKETCH/OFF capture,
  state roundtrip and stale revision rejection. Native HWND interaction tests
  (COM/no-COM) verify actual PIN/UNDO, STORE, sketch undo/redo buttons and
  keyboard shortcuts. All five CTest suites and 47/47 SDK validator PASS.
