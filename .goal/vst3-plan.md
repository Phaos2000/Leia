# Leia as a VST3 plug-in: plan (report only, no code)

2026-11-29, written under [WORK:leia-queue-2] for mpk225-main (Q231 = A, M110).
User M111/M112: version 1 of the desktop app ships first. No plug-in code is written before then.
Sources are listed at the end; each claim names its source as [S1], [S2] and so on. Where a claim rests only
on forum posts, it is marked "(forum)". Where I could not check a fact, it says "not checked".

## 1. Short answer

- **Licence: no obstacle.** Since SDK 3.8 the VST3 SDK is MIT-licensed: no fee, nothing to sign, keep the
  copyright notice. The VST name and logo are optional [S1].
- **Most of Leia moves as it is.** Everything under `D:\000 software projects\MPK225 OpenKlave\include` is
  plain C++17 with no Windows calls (a search for windows.h, HWND, midiIn/midiOut and Shell_NotifyIcon in
  that folder finds nothing). The router, chord engine, presets, pins, sketch, STRUM scheduler and GUI
  drawing are all there. The Windows shell is `D:\000 software projects\MPK225 OpenKlave\tools\leia_app_win.cpp`
  (7,044 lines): window, tray, MIDI ports, Run key, keyboard hook, settings file. That part is replaced, not
  moved.
- **STRUM gets simpler in a plug-in.** The host gives the tempo and the song position in every audio block
  [S5], so release 2's clock follower (MIDI clock in, a fitted line, LOST/STOPPED states) is not needed there.
  The note values of strum-plan release 2 are worked out straight from the host's tempo.
- **The weak point is hosts, not the SDK.** A VST3 plug-in can send notes on an event output bus [S6][S7],
  but each host routes that output differently, and some hardly at all (section 5). CC output and CC input
  work differently in VST3 than in plain MIDI (section 4.3), which matters for Leia's pass-through and MIDI
  learn.
- **CLAP is worth doing second, from the same core.** It is MIT too [S14], and it has note ports made for
  this job. Recommended order: VST3 first (more hosts load it), CLAP later as a second thin shell.

## 2. What moves into the plug-in

All of these are headers in `D:\000 software projects\MPK225 OpenKlave\include` and are already tested with
fakes (47 test programs):

| Part | Files | What changes |
|---|---|---|
| Router: chord keys in, chords out, BASS, LATCH, modes, pass-through, PANIC | `PcChordRouter.h` | Its `send` callback writes VST3 events instead of a MIDI port. Its clock (`now`) becomes the host's sample position turned into microseconds. |
| Chord engine, scales, voicing, families, fit | `ChordEngine.h`, `SmartChordMap.h`, `VoicingPlanner.h`, `ChordFamilies.h`, `ChordFit.h`, `SmartHarmony.h` | Nothing. |
| Presets (built-in and user) | `ChordPresets.h`, `BuiltinPresets.h`, `PresetMenu.h` | The preset text format stays. User presets: a folder in the user's Documents, as now (to check in stage 3). |
| Pins, sketch, trail, export | `ChordPins.h`, `ChordMemory.h`, `ChordTrail.h`, `MidiFileExport.h` | Saved with the project (section 3). Export to .mid stays a file the user saves. |
| STRUM scheduler | in `PcChordRouter.h` | Note times come from the host's tempo (section 4.2). |
| GUI drawing | `ChordsGui.h`, `ChordsGuiModel.h`, `PopupMenuGui.h`, `ChordsGuiFont.h`, `ChordsGuiIcon.h`, `HelpText.h` | It draws into Leia's own pixel buffer, which is then copied to a window. In a plug-in the window is a child window the host gives (section 6). |
| MIDI learn | `MidiLearn.h` | Works only if CCs reach the plug-in; see section 4.3. |

## 3. What stays desktop-only (removed from the plug-in)

| Desktop part | In the plug-in |
|---|---|
| Tray icon and tray menu, STAY IN TRAY | Removed: the host owns the window. |
| KEYBOARD IN / SEND TO MIDI ports, port rescan, Leia's own port | Removed: notes come in and go out through the host's event buses. |
| OPEN LEIA ON STARTUP (the Run registry key, `leia_app_win.cpp:3013-3015`) | Removed. |
| The settings file `leia.ini` and the earlier-version import | Replaced by the plug-in's saved state, kept inside the host's project (`IComponent::getState` / `setState` [S8]). The same `key=value` text can be that state, so the format and its tests stay. |
| loopMIDI install steps and the per-program "Connect a music program" HELP | Removed. A new HELP part says how to route the plug-in's notes to an instrument, with no program names in Leia's window (Q84, host-neutral). |
| CLOCK IN, WITHOUT CLOCK, the clock readout (strum release 2) | Not needed: the host's tempo replaces them. The readout can show the host's tempo instead. |
| PLAY ANYWHERE (low-level keyboard hook) | Removed: a plug-in must not hook the whole PC's keyboard. |
| PLAY PAD (PC keys play chords) | Kept only while the plug-in window has focus, and only if the host passes the keys. Keys reach a plug-in through the host [S9], and many hosts keep letter keys for their own shortcuts (not checked per host). Treat it as a bonus, not a promise. |
| ZOOM sizes, window drag, 1024 x 768 fit checks | Partly kept (section 6). |
| `--selftest` | Replaced by the SDK's validator plus Leia's own fake-host tests (section 8). |

## 4. Audio-thread design

### 4.1 One process call
A VST3 plug-in does its work in `process(ProcessData&)`: incoming events are in `inputEvents`, outgoing ones
go to `outputEvents` with `addEvent`, and each event has a `sampleOffset` inside the current block [S6][S7].
Leia makes no sound, so it has no audio buses or only a silent one (to check: some hosts load a note effect
only if it has an audio bus; not checked).

For each block:
1. Read the transport (`ProcessContext`, section 4.2).
2. Feed each input event to the router at its own time (block start + sampleOffset).
3. Let the STRUM scheduler send every note due inside this block, each at its exact sampleOffset.
4. Notes due later stay in the scheduler for a later block.

The router and scheduler do no memory allocation per note today (fixed arrays); keep it so, because the
audio thread must not allocate or lock. The GUI thread and the audio thread then share state through a
lock-free queue of commands (mode, preset, pins) and a snapshot for drawing. This split does not exist in the
desktop app (one window thread does everything), so it is the largest new piece of design.

### 4.2 STRUM from the host's tempo
`ProcessContext` [S5] gives:
- `sampleRate` and `projectTimeSamples`, always valid;
- `tempo` (flag `kTempoValid`), time signature (`kTimeSigValid`);
- `projectTimeMusic`, the song position in quarter notes (`kProjectTimeMusicValid`), and
  `barPositionMusic` (`kBarPositionValid`);
- `state` flags `kPlaying`, `kRecording`, `kCycleActive`.

Mapping to strum-plan release 2 (`D:\000 software projects\MPK225 OpenKlave\.goal\strum-plan.md`, 2.4):
- **Note values** (1/1 DOTTED ... 1/256 TRIPLET): gap in samples = sampleRate x 60 / tempo x quarter-note
  length of the value. No clock ticks, no fitted line.
- **Tempo flag missing** (some hosts, or a host stopped with no tempo): use the WITHOUT CLOCK milliseconds,
  as release 2 already plans for "no tempo known".
- **Host stopped:** Q218-Q221 answer "keep the last tempo"; the plug-in keeps it the same way.
- **Tempo change in the middle of a slow arpeggio:** release 2 places long values on clock ticks so they follow
  the tempo. The plug-in does the same with `projectTimeMusic`: note k is due at start position + k x value
  (in quarter notes), turned into samples with the current block's tempo. Only while the host is playing;
  when stopped, `projectTimeMusic` does not move, so use samples at the last tempo.
- **Loop jumps** (`kCycleActive`, position goes backwards): notes already due are sent; none is left hanging.
  A test with a fake transport covers it.
- The TECH-WIKI note
  `D:\000 software projects\TECH-WIKI\midi\VST3_SAMPLE_OFFSETS_PHYSICAL_MIDI_TIMING.md` warns that sample
  offsets fix the time inside the host, not on a hardware MIDI cable: the host decides routing and output
  timing. For Leia, whose notes go to a software instrument in the same host, that is the good case.

### 4.3 CCs, pitch bend, sustain, MIDI learn
Plain MIDI CCs do not arrive as events in VST3: "MIDI controllers are not transmitted directly to a VST
component" [S10]. The host turns them into parameter changes through `IMidiMapping`
(`getMidiControllerAssignment(busIndex, channel, controllerNumber, ParamID&)`) [S10]. Output CCs, pitch bend
and pressure go out as `LegacyMIDICCOutEvent` (SDK 3.6.12 and later) [S11].

What this means for Leia:
- **Pass-through** (sustain CC 64, mod wheel, pitch bend from the keyboard to the instrument): the plug-in
  must map every CC it wants to pass to a hidden parameter, then send it back out as `LegacyMIDICCOutEvent`.
  This is the usual VST3 work-around; forum reports say some hosts drop CC output from VST3 plug-ins or pass
  only notes [S20][S21] (forum). Risk: sustain may not reach the instrument in some hosts. The plan's
  answer: say so in HELP; the user can route the keyboard's CCs to the instrument directly in the host.
- **MIDI learn** (`MidiLearn.h`, knobs and pedals): it works through the same mapped parameters. Better in a
  plug-in: expose Leia's own controls (MODE, STRUM, RATE, preset step) as normal host parameters, so the
  user can map them with the host's own MIDI learn and automate them. That replaces Leia's MIDI learn there.
- **Knob CC numbers in presets** (`controls.knobs`): keep them as they are; the mapped parameters feed them.

## 5. Hosts that take a plug-in's note output

No branding in Leia's window; host names appear only here and, if the user agrees, in the docs. Official
manuals rarely use the words "VST3 MIDI output", so several entries rest on forum posts.

| Host | How a plug-in's notes reach an instrument | Evidence |
|---|---|---|
| Bitwig Studio | Note FX devices sit before the instrument on the same track; a Note Receiver device can take notes from another track. | Official [S12][S13] |
| Ableton Live 12 | Put Leia on a MIDI track; on the instrument's track set "MIDI From" to Leia's track. The manual says a track's MIDI can be taken from another track "after any MIDI Effects", but it does not name plug-in MIDI output. A developer forum says it works but is awkward. | Official manual [S15], forum [S19] |
| FL Studio | In the plug-in wrapper, set Leia's MIDI output port number and the instrument's MIDI input port to the same number. | Official manual [S16][S17] |
| Cubase / Nuendo | A plug-in's MIDI outputs show up as inputs in a MIDI or instrument track's input list. | Forum only [S22][S23]; the official instrument-track page [S24] does not cover it |
| Studio One | Since 3.3.0 one instrument can be played from another instrument's output (instrument track input). | PreSonus Q&A and support article [S25][S26]; official manual not found |
| REAPER | MIDI sends between tracks (MIDI only or audio and MIDI); a plug-in's MIDI output passes down the track's FX chain. | Forum only [S27][S28]; the PDF user guide was not opened (no downloads) |
| Dorico | Takes plug-in output events only if the plug-in also gives `IUnitInfo` and the bus channel count matches. | Forum [S29] |

Known general limits (forum): many hosts pass only note on/off from VST3 outputs; JUCE-based hosts may read
only the first event output bus [S20][S21]. Leia should therefore use exactly one event output bus, 16
channels, active by default (`BusInfo` channelCount = MIDI channels, `kDefaultActive`) [S8][S18].

## 6. The window: IPlugView

- The host asks the controller for a view (`IEditController::createView("editor")`) and calls
  `IPlugView::attached(parent, type)` with its own window as parent [S9]. On Windows the type is
  `kPlatformTypeHWND` (the string's value, "HWND", came from a summary of the docs, not checked verbatim).
  The parent window is the host's: the plug-in may only add its own child window to it [S9].
- Leia makes one child window there and copies its pixel buffer into it, exactly as `paint()` does now.
  No new drawing code; `ChordsGui.h` keeps all of it.
- **Size:** `getSize`, `onSize`, `canResize`, `checkSizeConstraint` [S9]. Leia offers its existing ZOOM steps
  (1X, 1.2X, 1.5X ...) as the only allowed sizes: `checkSizeConstraint` snaps any size to the nearest step,
  which matches the desktop's snapping drag. Sizes are in physical pixels on Windows [S9].
- **Screen scaling:** on Windows a plug-in cannot read the host window's scale itself, so the host may call
  `IPlugViewContentScaleSupport::setContentScaleFactor` (before or after attach, and on change). The plug-in
  then asks for a new size with `IPlugFrame::resizeView`, and the host answers with `onSize` [S4]. It is
  optional for hosts, so the ZOOM choice in Leia's own MENU stays as the fallback.
- **Pop-ups:** Leia's MENU and PRESET lists are drawn by Leia inside its own window (f0827f9), so they need
  no top-level windows; good, because pop-up windows in plug-ins often go behind the host. HELP is a separate
  window today; in the plug-in it becomes a panel inside the main view (or a child window), to decide in
  stage 4.
- **Keys:** keys reach the view through the host (`onKeyDown`, `onKeyUp`) [S9]. Leia's keyboard use of its
  menus (arrows, Enter, Esc) works when the host passes them.
- **The 1024 x 768 limit:** in the desktop app 1.2X is 16 px too tall for a 1024 x 768 screen (Q239/Q241).
  In a host the plug-in window has no taskbar but has the host's own title bar, so the same check is needed
  per host; 1X always fits.

## 7. Build tools

- **CMake + MSVC.** Steinberg's pages build the SDK and examples with CMake and Visual Studio:
  `cmake -G "Visual Studio 17 2022" -A x64 ../vst3sdk` (the CMake page also shows "Visual Studio 18 2026"),
  then `cmake --build . --config Release` [S2][S3]. Visual Studio 18 is already on this PC
  (`C:\Program Files\Microsoft Visual Studio\18\Community`); CMake would need installing (needs the user's
  yes when the time comes).
- **SDK source:** the SDK comes from Steinberg's public GitHub. Getting it is a download, so it waits for the
  user's yes at stage 1.
- **Validator:** the SDK's CMake option `SMTG_RUN_VST_VALIDATOR` runs Steinberg's validator on the plug-in
  after every build (default on) [S3]. The SDK's stand-alone test host (VST3PluginTestHost) was not confirmed
  on the pages read.
- **Project layout:** the plug-in becomes a new folder, for example
  `D:\000 software projects\MPK225 OpenKlave\tools\leia_vst3\`, holding only the shell (processor,
  controller, view, state). It includes `include\` like the desktop app does. The desktop build
  (`rc` + `cl` over `tools\leia_app_win.cpp`) is untouched.
- **Output:** a `.vst3` bundle (a folder with the 64-bit DLL inside), installed per user or in
  `C:\Program Files\Common Files\VST3` (path from general knowledge, not checked on the pages read).

## 8. Testing with fakes

- **Unchanged:** the 47 existing test programs keep testing the core.
- **New fake host test** (no SDK host needed): a test program that calls the plug-in's processor class with a
  fake `ProcessContext` and fake event lists, block by block:
  - chord keys in at given sample offsets give the same notes as the desktop router;
  - STRUM at 120 BPM, 1/16: notes 125 ms apart in samples (5,512.5 at 44.1 kHz; rounding tested), across
    block edges, at block sizes 32, 64, 512 and 4,096;
  - tempo change, stop, loop jump, no tempo flag;
  - ALL NOTES OFF / panic / plug-in bypass and deactivation leave no note hanging;
  - save state, load state gives the same settings (the `leia.ini` round-trip tests reused).
- **Same-notes test:** like `D:\000 software projects\MPK225 OpenKlave\tests\test_strum_off_legacy.cpp`, the
  same random sequences through the desktop router and the plug-in processor must send the same notes.
- **SDK validator** on every build [S3].
- **Real hosts:** only the user can check these; one checklist per host from section 5.

## 9. Risks

| Risk | What it does | Answer |
|---|---|---|
| Hosts route plug-in note output badly or not at all | Leia's chords never reach the instrument | Section 5 table; test the user's own host first; CLAP later for hosts that support it better |
| CC pass-through (sustain, pitch bend) dropped by some hosts | Sustain pedal stops working through Leia | HELP: route the keyboard's CCs straight to the instrument |
| GUI thread vs. audio thread | Crashes, clicks, stuck notes | Lock-free command queue and snapshot; tests with two threads |
| Host keys | PLAY PAD and menu keys may not work | Mouse always works; keys a bonus |
| Some hosts load MIDI-only plug-ins only as instruments, or want an audio bus | Leia does not show up in the effect list | Test early in stage 1 with an empty shell; add a silent audio bus if needed |
| Two products to keep | Fixes made twice | One core in `include\`, two thin shells |
| SDK version drift | Build breaks | Pin one SDK version; the MIT licence allows keeping a copy [S1] |
| Leia's look at host scale factors other than its ZOOM steps | Blurry or cut-off window | Snap to the nearest ZOOM step; say so in HELP |

## 10. Staged plan (all after version 1 ships)

1. **Shell only.** With the user's yes: get the SDK and CMake. An empty plug-in with one event input and one
   event output bus that passes notes through. Validator passes; the user loads it in their host and checks a
   note goes through to an instrument. This answers the biggest risk before any real work.
2. **Router inside.** Chord keys, modes, presets, pins; state saved in the project. Fake-host tests and the
   same-notes test.
3. **STRUM from the host's tempo.** Note values and milliseconds; transport tests.
4. **Window.** `ChordsGui.h` drawn in the host's child window; ZOOM steps as sizes; scale factor; MENU,
   PRESET lists and HELP inside the view.
5. **Host parameters.** MODE, STRUM, RATE and others as automatable parameters; CC mapping for pass-through.
6. **User checks per host** from section 5; HELP for plug-in routing (no host names in Leia's window).
7. **CLAP** (optional, later): a second shell on the same core.

## 11. What version 1 still needs before it can ship (as I read the code and docs)

From `D:\000 software projects\MPK225 OpenKlave\.goal\GOAL.md`, the open asks, and the tree:

1. **Queued work:** the OPEN LEIA ON STARTUP rename (Q235), the HELP + QUIT closing row (Q236) and removing
   the 18 old pictures (Q240), in one commit; tuning step 1 (Q237 = A); STRUM release 2 (CLOCK IN, note
   values, TEMPO/TAP; `.goal\strum-plan.md` 2.1-2.9).
2. **Open decision:** Q242, the window is "pretty tall" (SMART/FREE share one row, 5-row chord list, both, or
   keep).
3. **HELP and guide:** GOAL task "HELP ... rewrite docs\PC_CHORDS_GUIDE.md" is still unticked; it should be
   done last, after STRUM release 2 and the layout changes, so it describes the final window. Release 2's
   per-program clock steps must be checked against sources first (strum-plan 2.6).
4. **The scale review (M98):** the 25-agent review of every scale, after the preset audit; findings to the
   user before fixes.
5. **The failing test:** `test_leia_midi_driver` fails in every run (it needs `--dll`). Either fix the test
   runner or mark it as a manual test, so a release run shows 48/48 or a clear 47/47.
6. **Leia's own MIDI port (Q184):** the restart check of the installed port is still open. Version 1 should
   say plainly whether it ships with the port driver or with loopMIDI only.
7. **Release basics not in the tree:** no version number in the app (no `kVersion`; the About/HELP text has
   none), no licence file for Leia itself, no installer or zip layout, no release notes. The repo also has no
   CMake file; the app is built by a one-line `cl` command kept outside the repo. Suggest: a version string
   shown in HELP, a `LICENSE` choice by the user, a checked-in build script, and a short release checklist
   (build, tests, self-test, hash, copy).
8. **Nothing is pushed** to the remote (branch `development/v0.2-chord-pipeline`); merging to `main` and
   pushing need the user's yes.

## Sources

Steinberg (official):
- [S1] VST 3 licensing, MIT: https://steinbergmedia.github.io/vst3_dev_portal/pages/VST+3+Licensing/VST3+License
  (also the change history: https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Change+History/Index.html;
  news: https://www.soundonsound.com/news/steinberg-adopt-mit-license-vst3, https://cdm.link/open-steinberg-vst3-and-asio/,
  https://forums.steinberg.net/t/vst-3-8-0-sdk-released/1011988)
- [S2] Building the examples on Windows: https://steinbergmedia.github.io/vst3_dev_portal/pages/Tutorials/Building+the+examples/Building+the+examples+included+in+the+SDK+Windows.html
- [S3] Using CMake for building plug-ins: https://steinbergmedia.github.io/vst3_dev_portal/pages/Tutorials/Using+cmake+for+building+plug-ins.html
- [S4] IPlugViewContentScaleSupport: https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Change+History/3.6.6/IPlugViewContentScaleSupport.html
- [S5] ProcessContext: https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ProcessContext.html
- [S6] Event: https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1Event.html
- [S7] ProcessData and IEventList: https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ProcessData.html,
  https://steinbergmedia.github.io/vst3_doc/vstinterfaces/classSteinberg_1_1Vst_1_1IEventList.html
- [S8] IComponent: https://steinbergmedia.github.io/vst3_doc/vstinterfaces/classSteinberg_1_1Vst_1_1IComponent.html
- [S9] IPlugView: https://steinbergmedia.github.io/vst3_doc/base/classSteinberg_1_1IPlugView.html
- [S10] IMidiMapping: https://steinbergmedia.github.io/vst3_doc/vstinterfaces/classSteinberg_1_1Vst_1_1IMidiMapping.html
- [S11] LegacyMIDICCOutEvent: https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1LegacyMIDICCOutEvent.html
- [S18] BusInfo: https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1BusInfo.html

Hosts:
- [S12] Bitwig routing (Note Receiver): https://www.bitwig.com/userguide/latest/routing
- [S13] Bitwig Note FX: https://www.bitwig.com/userguide/latest/note_fx
- [S15] Ableton Live 12 manual, Routing and I/O: https://www.ableton.com/en/manual/routing-and-i-o/
- [S16] FL Studio MIDI Out: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/MIDI%20Out.htm
- [S17] FL Studio Plugin Wrapper: https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/wrapper.htm
  (forum: https://forum.image-line.com/viewtopic.php?t=168249)
- [S19] JUCE forum, VST3 MIDI output across hosts (forum): https://forum.juce.com/t/midi-to-midi-using-vst3-inconsistent-on-various-daws/37927
- [S20] KVR forum, VST3 MIDI output limits (forum): https://www.kvraudio.com/forum/viewtopic.php?p=7642484
- [S21] JUCE forum, CC output from VST3 (forum): https://forum.juce.com/t/add-support-for-sending-midi-ccs-out-of-vst3-plugins/35781?page=5
- [S22] Steinberg forum, VSTi MIDI output as input (forum): https://forums.steinberg.net/t/vst-instument-midi-output-as-midi-input-on-a-different-instrument-track/843926
- [S23] Steinberg forum, routing instrument MIDI output (forum): https://forums.steinberg.net/t/routing-midi-output-of-instrument-tracks/728668
- [S24] Cubase Pro 15, instrument tracks: https://www.steinberg.help/r/cubase-pro/15.0/en/cubase_nuendo/topics/vst_instruments/vst_instruments_c.html
- [S25] PreSonus Answers, instrument output into another instrument: https://answers.presonus.com/3164/serial-multi-midi-channel-multi-instrument-use-vst-as-note-fx
- [S26] PreSonus support, instrument track MIDI in/out: https://support.presonus.com/hc/en-us/articles/30740780799245-Studio-One-Pro-7-Setting-up-a-Song-to-Record-With-a-MIDI-Hardware-Keyboard-Synthesizer
- [S27] Cockos forum, MIDI sends (forum): https://forum.cockos.com/showthread.php?t=191995
- [S28] Cockos forum, plug-in MIDI output (forum): https://forum.cockos.com/showthread.php?t=33520
- [S29] Steinberg forum, Dorico and plug-in output events (forum): https://forums.steinberg.net/t/what-is-required-to-receive-output-events-from-a-plugin/903707

CLAP:
- [S14] CLAP, MIT licence and features: https://cleveraudio.org/1-feature-overview/_open_licnese/, https://u-he.com/fwd/clap/,
  https://bitwig.com/stories/201, https://github.com/free-audio/clap

TECH-WIKI:
- `D:\000 software projects\TECH-WIKI\midi\VST3_SAMPLE_OFFSETS_PHYSICAL_MIDI_TIMING.md`
