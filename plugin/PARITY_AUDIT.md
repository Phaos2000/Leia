# Leia VST3 parity audit

Reference: the Windows standalone source in `tools/leia_app_win.cpp` and the
shared `include/` tree on `development/v0.2-chord-pipeline`, December 2, 2026.
The VST3 build uses Steinberg SDK 3.8.1, build 84.

| Area | Implementation and evidence |
|---|---|
| SMART, FREE and OFF | Both products use the same chord definitions and voicing planner. The VST3 selects SMART chords from a bounded lookup built with the shared map. Contextual chord names use the shared note speller. New instances start in SMART. Existing fixed FREE states remain readable. |
| Performance | The VST3 uses the host's tempo and the standalone's rate definitions and bass-note routines. Module tests cover offsets, ownership, overlapping pitches, sustain, controllers, panic, transport stop and output-list failure. |
| PIN, SKETCH and FITS NEXT | The editor shares the memory renderer and fit suggestions. The processor owns pin and sketch edits. Native Windows tests exercise store, undo and audition. Audition releases on pointer-up or focus loss. |
| Presets | The grouped picker, text format, parser and built-in library are shared. USER presets are project-local. Text copies transfer between products. A VST3 preset load applies the changed parameter set to the processor together. |
| Editor | The plugin uses all six standalone zoom sizes, the original palette and shared popup navigation. The host supplies the parent window and can request content scaling. Help describes plugin routing and project storage. |
| Exports and tuning | The same writers generate MIDI and chord sheets. The same Scala parser builds tuning tables and the same writers export SCL and KBM files. The destination instrument applies the exported tuning. |

## Verification

- Windows x64 Release passed all five CTest suites and all 47 Steinberg validator tests.
- The differential tests matched 22,680 SMART and 73,584 FREE press-and-release cases
  against the standalone. The standalone app self-test and five targeted suites passed.
- The loaded-module tests cover automation, project state, controller–processor messages, and native HWND interaction with and without COM initialized.
- REAPER 7.86 x64 loaded the canonical bundle in an isolated resource directory.
  An offline MIDI clip sent C4 to Leia. A downstream JSFX confirmed C4, E4, G4 and
  B4 with four releases. The fixture used a stored SMART component state.
- The remaining acceptance checks are a DAW project save/reopen with native dialogs and clipboard sharing, real Renoise testing, and macOS and Linux builds and host testing.

Build, regression and host-render logs are in `work/vst3-parity-audit/`.

The standalone's separate Play Pad window, global PC keyboard hook, device
selectors, and tray/startup operations are standalone shell features.
The VST3 receives notes through the host, exposes parameters for host learn,
and provides audition of the saved sketch from its editor.


## Functional acceptance round — 2026-12-02

Evidence: work/master-functional-audit-20261202-01. Actual module copied from
master-production-20261202-01, not the installed Candidate E module.
The production runtime source did not change in this round.

| Area | Current evidence/status |
|---|---|
| SMART/FREE engine | Existing exhaustive standalone comparisons: 22,680 SMART and 73,584 FREE cases; 855,360 default mappings. |
| OFF | Confirmed differing specification: standalone releases generated notes on entry; existing VST3 deliberately retains held notes until key-up. Owner policy decision remains open. |
| SKETCH/PIN/FITS NEXT | Model and native Windows host tests passed; actual host stores, edits, undo/redo, audition, focus-loss release. Native DAW acceptance pending. |
| STRUM/LATCH/BASS/HUMANIZE/SNAP | Existing cross-block timing, ownership, tempo, latch, voiced FREE and state fixtures passed. |
| Sustain/expression/panic | Existing controller mapping and accepted MIDI output tests passed. Actual host-specific learn assignment remains unverified. |
| Chord-tone display/OUT | Prior independent spelling and delivered-output tests passed; two-instance OUT isolation now passed. Display means accepted event-list deliveries, not downstream sounding notes. |
| Menus and interaction | Native HWND attach/remove twice, seven host edit gestures, popup drag/keyboard, sketch and panic tests passed. Six exact editor size contracts and invalid size rejection passed; real DAW DPI and all zoom renderings are still unverified. |
| Preset application | Actual same-value preset-apply message releases held generated notes once; physical key-up does not emit duplicate release. Immediate component state save after batch apply passes. Existing recovery resets all note ownership, including raw notes; standalone generated-only preservation is not yet established. |
| USER library and state | Actual second processor/controller pair has independent OUT, sketch and settings. Component state restored byte-identically into a fresh instance. Custom USER preset controller state roundtrip, isolation and malformed input rejection passed. |
| Built-in NAME | Model currently fills editable NAME from built-in name; standalone clears it. Owner policy decision remains open. |
| Preset text | Existing 5,150 sharing checks and editor model tests passed; native host clipboard, file selectors and project save/reopen still require DAW testing. |
| MIDI learn/performance actions | Host-native parameter mapping supported for sustain, expression, channel-mode and musical parameters. Standalone learned PIN/STORE/previous/next/page actions do not have equivalent host automation parameters. Treat as functional coverage gap, not as tested parity. |
| Host integration | Windows validator 47/47 on previous identical runtime candidate; expanded loaded-module tests both passed with 173 balanced primary-instance notes. Prior isolated REAPER render is SMART only; Renoise and other DAWs remain manual acceptance gates. |
| Linux/macOS VST3 | Existing CI matrix corrected to build all registered tests; Linux test command runs with Xvfb. No native Linux/macOS execution environment verified. |
| AUv2 | Portable event conversion: 8,265 checks passed, including correct two-byte pressure/program-change packets, three-byte note/CC/bend/poly-pressure, channel and sample offset. Generated experimental wrapper and packaging rules verified locally; no macOS compile or Logic proof. |

The Windows workstation exposes a WSL installation stub, not a usable listed
Linux distribution. Desktop Commander has only the Windows device. No OS
features, SDK installation, remote repository changes or installed plug-in
updates were performed. Windows host tests in this round used the exact
already-validated VST3 module. CMake configured the expanded suite and built and
ran the AU MIDI conversion target successfully.

Remaining release gates: decide OFF and interactive preset cancellation policy,
performance-action automation, built-in NAME; native Renoise/REAPER project and
clipboard/export/dialog tests; native Linux X11/Wayland and macOS NSView
attachment, validation and host routing; native AU MIDI FX category and callback
acceptance proof. See au/README.md for the experimental build boundary.
## Transition parity corrections - 2026-12-02

Evidence: work/master-transition-20261202-01.

- OFF releases generated harmony at the automation sample offset, preserving independent raw ownership. SKETCH transitions cancel non-raw voices too. Parameters win ties with scheduled strum events.
- Interactive preset application schedules generated-only cancellation via the coherent state epoch. A newer racing request remains pending. Audition and pending generated notes are cancelled. Explicit panic, transport stop and output-failure recovery retain full-release behavior.
- Retired input IDs remain until release, preventing late key-up from cutting a new note of the same pitch. Anonymous IDs follow input order. The existing eight-owner bound still applies.
- Built-in preset recall clears editable NAME while retaining the active label. Undo restores the prior editable name. USER presets retain their names.
- Tests: 41,743 balanced router notes; two loaded native host runs with 176 balanced primary-instance notes each; editor-model regression; 855,360 SMART mappings; 22,680 SMART and 73,584 FREE standalone comparisons; delivered-output regression; validator 47/47.
- Candidate built from isolated source using pinned SDK libraries. No installation, commit or push. Remaining DAW-specific acceptance, momentary PIN/SKETCH automation, Linux/macOS native compilation and AU callback/Logic acceptance remain.
- GitHub CLI and connected GitHub search could not resolve the configured remote. No unreleased source uploaded.

## Host performance-action automation - 2026-12-02

Evidence: work/master-automation-20261202-01.

Six new stable host-assignable momentary parameters:
2000 PIN LAST; 2001 UNDO PIN; 2002 ADD TO SKETCH; 2003 UNDO SKETCH;
2004 REDO SKETCH; 2005 PANIC. Existing IDs and v7 component state format
are unchanged. Trigger once on rising crossing of 0.5, return below 0.5
to rearm. No direct CC remapping was added; host assignment remains
the supported route. Existing per-channel CC mappings remain unchanged.

Memory commands capture the actual chord at the action sample offset.
The audio callback enqueues into a bounded 128-command FIFO. A per-instance
non-audio worker commits under the existing state writer lock, including
when the editor is closed. Saving state or requesting/editing memory also
drains already queued actions. Commands from obsolete state epochs are
discarded. Overflow rejects the newest command and increments an internal
diagnostic counter. Non-RT memory edits are deferred, not sample-accurate
publication guarantees. PANIC executes at its input offset or schedules
recovery during zero-sample processing. Zero-sample flushes also support
memory triggers using the prior capture.

Tests: queue edges, FIFO order, saturation, invalid commands; two native
loaded-module host runs with 194 balanced notes each, exact capture,
immediate save/restore, held-high deduplication, zero-sample flush, unknown
parameter rejection, and independent worker commit without editor or
non-RT memory poll. Validator 47/47. CMake configured with Threads and
built the new action test; CTest 1/1. CI target list updated.

Remaining: relative PAGE LEFT/RIGHT and held PLAY PREVIOUS/NEXT actions.
Absolute sketch page already has an automatable parameter. The held
navigation actions must share the GUI cursor and wrap policy, release
sample-accurately and survive lifecycle changes. Native DAW learn
assignment, dirty notification, clipboard/file dialogs, and actual
project reopen remain acceptance gates. Native Linux/macOS/AU binaries
are still unverified. No installation, commit, or push.

## Sketch navigation automation - 2026-12-02

Evidence: work/master-navigation-20261202-01.

Added four momentary parameters without changing any existing IDs or the
v7 component/v4 controller state formats: 2006 PAGE LEFT, 2007 PAGE RIGHT,
2008 PLAY PREVIOUS, 2009 PLAY NEXT. Page stepping is clamped; held previous/
next use the same cursor as native GUI audition and respect the existing
wrap preference. Navigation holds have distinct tokens, share existing
MIDI pitch ownership, and are not subject to the GUI's audition lease.
They release at the falling edge, or on the next emitting block after a
zero-sample release. Existing recovery releases held notes on stop.
A zero-sample press cannot audition without an emitting process block.

The cursor is atomically tagged with the immutable memory revision.
A stale block cannot select an item in a newly edited list. Concurrent
memory replacement may supersede navigation; bounded stale/retry handling
does not block the audio callback. GUI wrap preferences synchronize via
a validated message. Relative page changes are committed to processor
state, sent through host output parameter changes when supplied, and
mirrored by the controller memory poll. The existing memory payload
layout is unchanged; optional cursor/page fields supplement the protocol.

Tests: 80,000 navigation checks, queue/edge regression, two loaded host
suites (220 and 223 balanced notes, counts depend on worker scheduling),
exact event offsets, cursor wrap/clamp, long holds, zero-sample release,
stop/restart, stale revisions, and actual native GUI->host->GUI cursor,
page and restored wrap preference roundtrip. Validator 47/47.
Native DAW assignment/reopen, clipboard/dialogs, and Linux/macOS/AU
native execution remain acceptance gates. No install, commit or push.

## Native Linux headless acceptance and REAPER stored-state renders - 2026-12-02

Evidence: work/master-platform-acceptance-20261202-01.
The exact Windows-tested source archive and SDK 3.8.1 subset were transferred
into a native Debian 13 x86-64 environment and verified by SHA256. Six portable
functional test executables compiled and passed with GCC 14.2, including
855360 SMART defaults, 22680 SMART and 73584 FREE performance comparisons,
41743 balanced router notes, 80000 navigation checks, and the editor model
(including preset text import/export and undo). AU MIDI transport conversion
also passed 8265 checks; actual macOS Audio Unit validation remains outstanding.

Built a native ELF VST3 from the SDK's CMake target source lists via GNU Make
(CMake and the VSTGUI dependencies were absent). Exported GetPluginFactory,
ModuleEntry and ModuleExit; the Linux SDK module loader loaded the actual
bundle and four host runs passed with 190 balanced notes each. Tested state
restore, two independent instances, MIDI routing/offsets, automation, sketch,
strum, ownership, transport and worker behavior. Headless only: no custom
GUI, GUI-only controller state, native preset/file dialogs or commercial
Linux DAW/SDK validator tests. The generic test log mentions controller USER
preset state roundtrip, but that assertion is guarded by LEIA_PIXEL_EDITOR
and did not run in the headless build. This is an experimental artifact,
not a distribution-ready release; requires glibc 2.38 and GLIBCXX_3.4.29.
Artifact: Leia-Linux-x86_64-headless-experimental.zip, SHA256
A2F893F08ECAFD70D4623A70AF4D084A3C7C49867734EF576E566B4FD153B923.
Includes test executable, build recipe, logs, licensing and limitations.

Windows REAPER 7.86: previous candidate smoke test and two additional isolated
RPP loads in separate processes used the exact candidate module SHA256
DAFB875EFB41398C707B7222EB183EE58F57BB226034943CFA3E91D8F9C6552D.
Loaded module paths independently confirmed. Offline JSFX observer WAV oracle
passed stored SMART chord state (C4 E4 G4 B4, four releases) and stored OFF
state (C4 passthrough, one release), silence before input and no held notes
after release. Both renders exited 0. These are authored project-state load
tests, not host-generated save/reopen, MIDI learn, or editor acceptance.
Renoise native routing and native macOS/AU remain unverified. No installed
binary changed, no source edits, no commit or push.

### Linux validator follow-up (same ELF, no rebuild)

Transferred and SHA256-verified the SDK validator sources and the required
audiohost MIDI header. Built native Steinberg SDK 3.8.1 validator using the
SDK target source lists. Validator selftest: 51/51; actual Leia module:
47/47, zero failures, exit 0 for both. The original experimental ZIP is
unchanged; supplementary logs and extended build recipe are in its sibling
linux-headless directory. This supersedes only the earlier Linux validator
limitation; graphical editor and Linux DAW checks remain outstanding.


### Linux native graphical candidate and cross-platform regression (2026-12-02)

Work: work/master-linux-gui-20261202-01. The earlier headless candidate is
unchanged. Built native Linux x86_64 GUI-enabled VST3 with pinned SDK 3.8.1
and VSTGUI 4.15.1 (commit 5db272256172557818b6158cf0bb2c4410bddb25).
Fixed Cairo zoom interpolation with a nearest-neighbor expanded bitmap;
added Linux process-local preset clipboard fallback with explicit status,
missing file chooser notice, invalid/unsupported attachment checks and
failed-attachment rollback. Added native offscreen regression and CI
dependencies/rules. GUI package uses X11 (not native Wayland).

Exact stripped binary SHA256
BD609AAF0362460A9CB635E44F5FA5D935E7BC8AED0CDAEAC01D311F2073FD57.
Package Leia-Linux-x86_64-GUI-experimental.zip SHA256
7CCE6CD35B97799B6D87ADE35BAEB7463AA3CF8B6207504731D369EC674803A9.
Transferred package and extracted module independently verified on Phaos.
Exact packaged binary: native loaded-module host test 190 balanced notes,
controller USER preset round-trip and six dimensions, validator 47/47.
Native VSTGUI/Cairo offscreen test: 12 frames and 28,597,128 exact RGBA
comparisons over six zooms and two palettes. Portable editor model includes
cross-editor process-local clipboard fallback. Standard CMake build also
produced Leia.vst3 and moduleinfo.json, validator 47/47 and all 9/9 CTest
targets passed, including independent native loaded-module/offscreen tests.
CMake evidence saved separately in linux-gui/evidence.

Windows isolated native host tests, both normal and COM initialization,
passed (223 balanced notes), HWND attach/gesture tests, editor-model suite
and validator 47/47. Gates verified canonical original and new source hashes,
package hash and preserved HEAD/index; eight source/build/test files
integrated, originals backed up in canonical-before. No installed binary
replacement, commit or push.

Linux release gates: live X11 editor attach/interaction (isolated X server
socket bind denied), native DAW project save/reopen and MIDI routing,
cross-application clipboard (pinned Linux backend not implemented), real file
dialogs (zenity/kdialog), wider distro compatibility (candidate requires
glibc 2.38 and GLIBCXX_3.4.32). Native Wayland not enabled in packaged build.
AU MIDI packet test has passed but does not establish native macOS build or
auval/Logic MIDI FX acceptance. Native macOS/AU still requires an Apple runner.

## Private native CI and REAPER acceptance — 2026-12-02

User authorized a private build-only repository: https://github.com/Phaos2000/leia-native-builds.
Minimal transitive source snapshot, tests and manual workflows only; verified PRIVATE before push. Canonical D: Git HEAD/index preserved. Isolated mirror and downloaded evidence: work/master-native-host-acceptance-20261202-01/ci-source and sibling github-* folders.

- Native CI run 47007196765 Linux Ubuntu 24.04 x86_64: CTest 9/9 and Steinberg validator 47/47. Actual ELF SHA256 8b663da20b32d89da93598845651b95de50f579a466b70e0073a561e171dda84.
- Run 47007869756 native REAPER 7.86 under Xvfb: exact artifact verified; two stored-state render MIDI oracles pass, SMART C4 E4 G4 B4 (four releases) and OFF C4 passthrough (one release), no held notes after release. Not a host-generated save/reopen or interactive GUI proof.
- Run 47007196765: both native Mac architectures built VST3 and independently passed validator 47/47; initial AU compile failed because Apple AudioUnitSDK requires modern C++.
- Run 47007838484 macOS arm64: CTest 8/8 and validator 47/47; verification script lipo argument order failed. Run 47008546449 arm64: 8/8 and 47/47, architecture-verified arm64 VST3 archive saved locally; AU compiled and linked both architectures, but Xcode post-build copy incorrectly resolved .bundle paths. AU-specific C++23 and packaging fix in isolated mirror only.
- Run 47008449917 actual REAPER native X11 GUI open crashed. GDB run 47008690762 confirmed SIGSEGV in xcb_generate_id from PixelEditor::open (VSTGUI X11 frame constructor). Pinned VSTGUI 4.15.1 source confirms missing FrameConfig prevents XCB initialization; isolated patch seeds factory run-loop from host context/plug frame and passes X11 FrameConfig, refuses unsupported attachment.
- Corrected native matrix 47009449893 in progress at checkpoint; no source integration until results prove fixes. Installed plugins untouched. No Logic Pro acceptance or production AU designation.

### Native CI follow-up (2026-12-02)

- Native build 47009449893: Linux corrected X11 candidate compiled and completed native CTest 9/9 and validator 47/47. Archive SHA256 D14CD7D8811F45FADFA11A7FC96DA7B7596A2F82CCFDB059928D3CC002222A99; verified on D: under github-linux-47009449893. Live REAPER run 47010163604: verified loaded Leia, reported native X11 child (720x590), no original attachment crash, but native mouse click did not switch OFF. X11 patch remains isolated in ci-source pending interaction test. Do not claim full GUI acceptance.
- Mac VST3 runs 47008546449 and 47009449893 established native builds and validator 47/47, CTest 8/8 for each architecture (Intel evidence from 47008546449). ARM AU package from 47009449893 (SHA256 1A90BC86F735D8A7328CED8F8DE5BF93B4720CA4E6F35AF711283E1D86DD4CD7) compiled, linked, signature checked and contains a universal outer AU wrapper with native ARM nested VST3. Registration refresh on fresh Apple Silicon runner in 47010056633 then passed native auval for aumi Leia Phao (AU VALIDATION SUCCEEDED). Full evidence downloaded under github-au-registration-47010056633.
- Intel test 47010453310 of the ARM package did not discover the component; this is not Intel AU acceptance. A separate Intel-native nested VST3 package and registration test are required. AU wrapper universality alone does not imply the complete nested module is universal.
- Integrated only plugin/CMakeLists.txt (AU-specific C++23) and plugin/au/PrepareWrapper.cmake (actual Xcode component and VST3 package paths, nested copy and signature) into canonical working tree after native ARM auval success; originals backed up under canonical-before-au-native. Head b5913f4b13440118482a051f9abf677737cb07c1 and staged index summary 33 files, 4747 insertions, 636 deletions remain unchanged. No installed binaries touched.
- Logic Pro MIDI FX routing, actual native AU MIDI output callback/automation/state/note cleanup, Mac graphical DAW acceptance, Linux native mouse interaction and host-generated save/reopen, OS clipboard/file dialogs, compatibility, distribution signing/notarization and Wayland are still separate gates. All new AU packages remain experimental.

Correction to the preceding architecture note: direct examination of the downloaded Mach-O FAT headers (magic CAFEBABE, two slices CPU 0x01000007 and 0x0100000C) proves BOTH the outer wrapper AND embedded VST3 are universal x86_64/arm64 in both architecture-named AU packages; both separate VST3 ZIPs likewise contain universal binaries. Thus the failed Intel registration cannot be attributed to absence of an Intel slice. Intel run 47009449893 completed native CTest 8/8 and validator 47/47, built and signed both AU and VST3, but immediate auval registry discovery failed. Verified Intel build archives saved under github-mac-x64-47009449893: AU SHA256 2E7CB9D3096A2B597A98E277594ADA4D3DAB812C3581D6203595FF9DB8A9AFC4; VST3 SHA256 D7EC065A9FA080EB756481A4A1288C0C81DB31B237AD3CA1D5067A8BFF7EA180. Fresh Intel registration run 47011224715 and native ARM MIDI callback test 47011228644 dispatched. Linux focused input retry 47010584499 still failed the mouse-control assertion; exact artifact preserved. Independent host state acceptance run 47010984937 dispatched.

- Native macOS ARM run 47011228644: exact ARM runner package verified, registrar found component, auval PASS again. `ci/au-native-midi.cpp` independently instantiated registered AU, set kAudioUnitProperty_MIDIOutputCallback, called MusicDeviceMIDIEvent and AudioUnitRender, received native CoreMIDI data on bus 0. Input note 60 velocity 100 offset 12 produced 60/64/67/71 at offset 12, input release offset 20 emitted corresponding four note-offs at offset 20. Native callback chord oracle and note cleanup passed; evidence downloaded under github-au-native-midi-47011228644. This is not Logic Pro host acceptance.
- Intel fresh registration 47011224715 verified signature and universal slices, but registry never discovered aumi Leia Phao; auval returned missing component error. Evidence downloaded under github-au-intel-registration-47011224715. Intel native VST3 and AU compilation proven; Intel AU registrar validation still outstanding.
- Linux host-only test 47010984937 changed bypass through actual REAPER host API (1.0), created automation envelope, saved host-generated.rpp. Verified actual RPP contains Leia FX and PARMENV 0:0 with PT 0 1 0 and PT 1.25 1 0. Same-session reopen did not finish before timeout; separate fresh host reopen test 47011478975 dispatched. No native GUI interaction or automation playback claim.

- Fresh REAPER process in run 47011478975 reopened exact host-generated RPP and loaded Leia, but bypass state assertion FAILED (host-saved value did not restore); envelope assertion was not reached. Evidence downloaded under github-linux-reopen-47011478975. Earlier Xvfb host showed Error opening devices, so a working dummy JACK/ALSA audio device and transport/process callback are necessary to distinguish a host-test setup issue from true save-state failure. Do not promote Linux GUI or project persistence to validated. No canonical X11 source patch integrated; retained in private mirror for next debugging session. All candidate archives/evidence remain in the work directory, installed plugins untouched, canonical HEAD/index unchanged.

## Native host acceptance continuation (2026-12-02 ET)

- Intel AU system-wide discovery on disposable macos-15-intel runner run 47014064522 succeeded with exact verified AU package installed in /Library/Audio/Plug-Ins/Components (refused existing path; removed only test bundle after use). Native x86_64 runner, registry aumi Leia Phao, AU VALIDATION SUCCEEDED and actual native CoreMIDI callbacks matched 60/64/67/71 note-ons offset 12 and all four note-offs offset 20. The earlier user-local registration failures were environmental; this run used normal system discovery, NOT process-local fallback. Evidence downloaded to github-au-intel-runtime-47014064522. Intel and ARM native AU runtime now proved; Logic Pro still not tested.
- Linux native REAPER run 47013917980 with built-in dummy audio mode verified true:Dummy Audio, SRATE 48000, transport advanced 0.634667s in 650ms, host-set bypass 1.0 persisted across actual processing, project save, and independent fresh-process reopen with automation envelope restored. Prior state failure occurred without an active audio engine. Evidence downloaded to github-linux-dummy-47013917980. Actual editor screenshot shows original error in test coordinates: 404,169 hit Range, not OFF; visible OFF center 404,132. Corrected test and GUI-authored state reopen run 47014523938 dispatched. Canonical X11 patch not yet integrated pending result.

- Linux native REAPER run 47014523938 full success: exact X11 candidate, actual 720x590 native child, real mouse click at verified OFF button produced bypass 1.0; 48kHz dummy device transport advanced 0.608s/650ms; editor close, host automation envelope, saved project and independent fresh-process state/envelope restoration passed. Both host API-only and GUI-authored save/reopen proved. Corrected canonical plugin/source/PixelEditor.h after original SHA guard and backup under canonical-before-linux-attach; tested SHA256 0B6A9BDB717D9AEFACACF0905AAD02251F5B6809B24C5C3B25C0DA5AB260C71C. Original D344A34B85002C2D23BA5EF2452CE3B4C3E253EED363057A39360EA2391F8D19 preserved. HEAD/index unchanged. Evidence github-linux-dummy-47014523938.
- Actual Cocoa NSView exact-package editor acceptance ARM run 47014692863 and Intel run 47014892675: attachment/removal twice; native mouse down/up on OFF and SMART, four host edit messages, balanced begin/end, bypass 1 then 0. This is a native Cocoa host harness, not REAPER or Logic Pro acceptance. Evidence in github-mac-cocoa-arm64-47014692863, github-mac-cocoa-x64-47014892675.
- Extended native AU host acceptance ARM run 47014757824 and Intel run 47014897125: normal registry auval success, Cmaj7 callback/release oracle, scheduled host parameter 5 automation 0.333333 to 0 (extensions), actual C major triad output and matching releases, get ClassInfo/save, restore into independently instantiated AU, triad and balanced release oracle reproduced. Evidence github-au-state-arm64-47014757824 and github-au-state-x64-47014897125. Actual Logic Pro routing and GUI still separate acceptance.

- Native Linux X11 clipboard implementation: independent cross-process XCB test 47015562270 passed Leia ownership, external UTF8 read, exact 64KiB transfers, oversized rejection, external clipboard paste and ownership reacquisition. No new mandatory external clipboard utility. Native complete plugin build 47015670549 passed CTest 9/9 and validator 47/47, verified archived SHA256 3305523CEFF783289B09DB482ADE4CE551B7ED9FCA5CFDB181DCF924F5726A36; archive/logs in github-linux-clipboard-47015670549.
- Actual REAPER UI run 47016308999 verified copy from Leia through an independent X11 client (valid leia-preset=1 text) and import of an independently supplied clipboard preset (screenshot preset-pasted.png explicitly shows X11 EXTERNAL TEST in USER and IMPORTED INTO USER notice). The same combined test then opened the native Load Scala scale chooser but automated confirmation failed; no save-file or saved-project clipboard proof from that run. Evidence github-linux-platform-47016308999. Integrated the tested clipboard source, CMake linkage, PixelEditor integration and standalone test into canonical working tree with per-file SHA256 guards; original CMakeLists.txt and PixelEditor.h backed up under canonical-before-linux-clipboard. Canonical HEAD/index unchanged. File-dialog test remains separate.

- Final Linux actual REAPER platform acceptance run 47017529266 PASS using byte-identical verified 47015670549 archive. Earlier combined dialog attempts 47016826186/47017165376 showed GTK text entry retained trailing path characters; solved test driver by pasting exact path and clicking actual chooser confirmation, no plugin source change. Native X11 editor copy through independent client, externally supplied paste, actual GTK Load Scala scale and Save Scala scale dialogs, generated output.scl (description Leia test scale, 12 pitches 100.000 through 1200.000) and output.kbm (MIDI middle/reference note 60, 12-degree map) verified. Real REAPER host-generated project saved; decoded controller state contains imported X11 EXTERNAL TEST. Evidence downloaded under github-linux-platform-47017529266. No installed plugins touched.
- Acceptance gate status: Windows previously validated; Linux x86_64 X11 REAPER core host/editor, clipboard, Scala dialogs, MIDI oracle, parameter gesture, envelope save and independent reopen validated; native Ubuntu 24.04 candidate remains experimental pending broader distribution/Wayland compatibility and automation playback coverage. macOS VST3 universal package validated on native arm64/x86_64 and Cocoa editor harness both architectures, still pending actual macOS DAW session. AUv2 universal package native registry/auval, MIDI callback and automation/class-info restoration both architectures, still experimental pending actual Logic Pro MIDI FX routing, project restore and cleanup. Distribution signing/notarization and final parity release review remain. Canonical HEAD/index unchanged; no root commit/push and no public release.

## Public binary release (2026-12-02 ET)

User authorized public release repository Phaos2000/Leia while retaining the private native-build CI repository. Reused original Dec 1 presentation screenshots, README structure and funding link, not the superseded original standalone binary. Published v1.0.0-rc.1 (Windows standalone, 2 assets) and v1.0.0-native-preview.1 (Windows/Linux/macOS VST3 plus macOS AUv2, 5 assets), both clearly labelled prerelease and draft=false. Public repo root commit contains 8 allowlisted presentation/documentation files only; no proprietary source, development history, settings, firmware, driver or internal logs. Verified GitHub API asset SHA-256 digest, filename and size against every local asset before publishing. Local packaging and evidence: work/public-release-20261202-01.

- Windows standalone exact master-production 5F87FE3BCFF40F6B3CE75EFDF93F339FA6C45EC0BB3E901DD47C227FFC52D7FC passed full application self-test; unsigned.
- Windows VST3 release-only module sanitized 28 fixed-size VSTGUI SDK diagnostic path prefixes in .rdata (no code section changes), SHA256 9B3B7E9F156C5A352757EB5946C61180F888037579711743983987E14179D80D; validator 47/47 on sanitized copy. Requires MSVC x64 runtime.
- Linux and macOS original validated module bytes/archive entries/attributes retained when adding top-level license and installation material. Exact native package audit 47019547806: Linux GLIBC_2.38, GLIBCXX_3.4.32, CXXABI_1.3.13, dependencies resolved on Ubuntu 24.04; macOS universal x86_64 and arm64 for VST3, AU wrapper, embedded VST3, minos 11.0, ad-hoc signatures verified, not notarized. Actual Logic/DAW and wide compatibility remain open.
- Public links: https://github.com/Phaos2000/Leia ; https://github.com/Phaos2000/Leia/releases/tag/v1.0.0-rc.1 ; https://github.com/Phaos2000/Leia/releases/tag/v1.0.0-native-preview.1
- Private build repo verified PRIVATE. Canonical HEAD b5913f4b13440118482a051f9abf677737cb07c1 and staged index 33 files/4747 insertions/636 deletions unchanged. No installed plugins modified. No stable production claim.
