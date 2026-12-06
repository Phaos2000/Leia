# Leia plugin-only DAW routing documentation handoff

Goal: Replace any loopMIDI instructions in plugin-specific UI/help/readme with accurate native DAW MIDI routing. Retain loopMIDI only for standalone use where appropriate. Do not treat plugin MIDI routing as the standalone virtual-port workflow.

## Hosts to cover
REAPER, Ableton Live, Pro Tools, Renoise, FL Studio, Cubase, Bitwig Studio, Logic Pro (AU MIDI FX), Studio One, and other supported hosts where actual routing can be demonstrated.

## Method
- Audit all plugin UI/help/readme strings and ensure plugin-facing loopMIDI references are removed; shared standalone help must not leak into plugins.
- Consult current official manuals for the exact DAW version, OS and edition. Cite versioned official links. Do not guess menus or promise compatibility from docs alone.
- For each DAW identify supported plugin format and whether that host accepts a VST3 MIDI-output processor. Pro Tools uses AAX natively; do not present VST3 as natively supported. If a wrapper is needed, mark unsupported/experimental and document only verified workflows.
- Explain exact tracks, plugin order and routing settings for Leia MIDI input, downstream target instrument, monitoring/arming, channel selection and avoiding duplicate dry MIDI/note doubling. Include a MIDI recording path if available.
- Give a short verification procedure: play a single C, observe multiple outgoing note events or expected chord at the receiving instrument, then use CHORDS ON/OFF to confirm one unprocessed note where chords are off. Confirm note-off and no stuck notes.
- Verify in native DAW sessions wherever available. Distinguish documentation-confirmed from actually host-tested; explicit limitations, version/OS and issue notes. Never invent a successful test.
- Produce concise in-plugin help, a complete DAW-by-DAW guide, and a matrix of native verification statuses. Preserve existing installed plugins and active desktop. No commits or pushes without direction.

Separate from active demo and performance-control work.
Initial audit: plugin README.md contains loopMIDI references at lines 94, 97, 118, 122 and 140; plugin source/help search found none. Review current line numbers before editing.

## Execution checkpoint — 2026-12-03

- Completed: plugin/DAW_MIDI_ROUTING.md (nine requested hosts, manufacturer manual links, step-by-step native or conditional instructions, recording paths where established, note-on/off and CHORDS ON/OFF checks, verification matrix).
- Updated plugin/README.md and plugin/source/PluginHelp.h. No standalone source/help changes. MSVC C++17 compile-time checks of all 11 effective plugin help sections passed; zero legacy virtual-cable product references in plugin Markdown/C++ files.
- Native evidence independently reviewed: REAPER 7.86 Windows/Linux stored SMART and OFF note-event oracles passed; Linux native editor OFF and project reopen separately passed. Renoise 3.5.4 installed but not host-tested; native Logic session and other DAWs remain unverified. Pro Tools native unsupported (no AAX build).
- No installed binaries or settings changed; no commit or push. In-plugin source wording will be included in the next normal plugin build. Actual host acceptance remains a separate gate, not a documentation claim.

## Extensive verification pass — 2026-12-03

- Cross-checked all nine routes with official manuals, version references and (where available) an independent similar MIDI generator's illustrated routing guide. Updated Live 12.4.16, Bitwig 6.1.10, Studio Pro 8.2 and Logic 12/11 baselines; strengthened recording and channel steps. Added plugin/DAW_MIDI_ROUTING_VERIFICATION.md.
- New native REAPER 7.86 Windows x64 proof: separate MIDI-only track send with exact independently observed candidate DAFB875EFB41398C707B7222EB183EE58F57BB226034943CFA3E91D8F9C6552D. Three C notes on channel 3, plugin Bypass envelope ON/OFF/ON, downstream 4/1/4 distinct notes, 9 matching note-offs, no duplicates/unmatched releases, no stuck notes. RPP, WAV, JSFX, strict verifier and module log retained under work/daw-midi-routing-verification-20261203/reaper. Offline proof only.
- Installed Renoise 3.5.4 API declares midi_output_routing_index read-only; no non-disruptive native automation/profile isolation established. Its live routing test still outstanding. Other DAWs need native host availability. No installed plugin, DAW profile, normal desktop project, commit or push changed.

## Comparable-plugin research and Renoise follow-up - 2026-12-03

- User requested research rather than a native test of every host. Scaler 3 vendor routing guide, ChordPotion vendor manual, Harmony Improvisator historical manual, Cthulhu Renoise walkthrough, 2025 Renoise routing discussion, and LibreArp 2.1 developer/user report were cross-checked and linked in the routing guide and evidence ledger.
- Renoise route is a VST3 instrument in an earlier slot, Plugin > MIDI Routing pointing to one later instrument, and notes triggering the generator. LibreArp's developer found a dummy audio output was needed for its VST3 MIDI output; Leia already declares a silent stereo output alongside its event input/output (Plugin.cpp). No code change indicated by this research alone.
- Two Renoise launch attempts ended before Leia was loaded; no compatibility result or plugin failure established. No further GUI testing requested. Native record/capture and other host-specific Leia tests remain unverified; research-supported instructions are distinct from native test status.

## Cross-vendor completion pass - 2026-12-03

- All nine named DAW routing mechanisms independently cross-checked against commercial plugin workflows, host documentation and format constraints. Added per-host source references and precise monitoring/recording caveats (Live multiple arming and clip suppression, Cubase 16 MIDI Thru Active, FL Patcher MIDI output port and burn capture).
- Verified from source: VST3 factory Instrument|Tools, 16-channel event input/output, silent stereo bus. No plugin DSP or routing implementation change.
- Pro Tools: native MIDI plugin/Chain support confirmed for modern versions; Leia lacks AAX. PatchWork's documented internal VST3-to-synth route is a candidate only, not a Leia compatibility claim. Installed 12.5 predates MIDI Chains.
- Native Leia evidence remains REAPER Windows/Linux only; other routes are supported by documented host capability and comparator workflows, not claimed tested. User requested research over native testing of every host.

- Expanded in-plugin help to include Cubase, Studio One, Bitwig, Logic, and Pro Tools format limitation. MSVC C++17 syntax-only and all-section cable-name static audit passed. Installed binaries unchanged.

## Independent skeptical audit - 2026-12-03

- Added Riffer 4 vendor VST3-format corroboration, explicit FL Studio VST3 screenshots, historical contradiction checks, SDK evidence and whole-WAV reanalysis of retained REAPER proof. Seven stable runs, 114,660 frames, candidate hash confirmed. Native status unchanged; no new DAW sessions or implementation changes.

## Codex continuation checkpoint - 2026-12-03

**Read this before taking any action.** The authoritative Windows working tree is D:\000 software projects\MPK225 OpenKlave. Continue using local Codex/PowerShell; do not depend on Desktop Commander, which is near its monthly usage limit. The user directed extensive research and verification of DAW-specific MIDI routing, but explicitly said native testing of each DAW is unnecessary. Do not restart the completed research or confuse plugin routing with standalone routing.

### Completed and ready for integration
- plugin/DAW_MIDI_ROUTING.md: complete nine-host instructions, recording/monitoring, channel and format caveats, troubleshooting, host evidence matrix, official manual and comparable-plugin citations.
- plugin/DAW_MIDI_ROUTING_VERIFICATION.md: audit ledger, native test scope, conflicting historical sources and final independent verification. Official docs triangulated with Scaler 3, Harmony Improvisator, Cthulhu, ChordPotion, LibreArp 2.1, Riffer 4 (current VST3-era screenshots). Renoise uses the generator's Plugin > MIDI Routing to a subsequent instrument, not a physical port; source already supplies silent stereo output.
- plugin/README.md and plugin/source/PluginHelp.h: plugin-specific external MIDI utility references removed; concise routing instructions added for all requested hosts. Standalone instructions retained unchanged. MSVC /std:c++17 /Zs and constexpr audit of all 11 effective help sections passed. Evidence in work/daw-midi-routing-verification-20261203/help-verification.cpp and help-verification.log; compile-help.cmd uses local VS Community vcvars64.
- No installed binary, DSP code, unrelated project/DAW preferences, commit or push changed during this documentation assignment. Other concurrent work may have modified the tree; do not overwrite or stage unrelated changes.

### Evidence to preserve
- REAPER 7.86 Windows x64 native serial and separate MIDI-only track send proof; isolated candidate module SHA256 DAFB875EFB41398C707B7222EB183EE58F57BB226034943CFA3E91D8F9C6552D. Native separate-track render: C/E/G/B, C alone, C/E/G/B, channel 3, 9 note-ons and matched releases, no stuck/duplicate notes. Bypass parameter automation, not host FX bypass. Retained proof rechecked, including 114,660 frames at 44.1 kHz; expected seven stable states and final 9/0. See work/daw-midi-routing-verification-20261203/reaper (RPP, WAV, JSFX, candidate hash/module logs, verify-oracle.ps1, oracle-full-wav-audit.log). Prior Linux REAPER tests passed separately. Neither proves live MIDI learn or every host.
- Renoise 3.5.4: two launch attempts ended before LEIA was loaded; no plugin failure or success established. Official instrument routing and comparable VST3 workaround confirmed. Live, FL, Cubase, Bitwig, Studio One researched but not native LEIA tested. Logic experimental AU MIDI FX, no native Logic test. Pro Tools requires AAX, absent in LEIA; PatchWork workflow is a research-supported candidate only.
- VST3 source confirms Instrument|Tools factory class, Notes In/Chords Out event buses, silent stereo output and real outputEvents writes; host output list is optional. Do not claim universal channel/CC delivery.

### Next actions for Codex
1. Inspect git status/diff and relevant AGENTS.md; verify the three plugin docs/help files and this handoff still exist and no concurrent edits invalidate them.
2. Run the existing help compile/static checks from the actual Windows checkout, and verify plugin-facing product-name exclusion (standalone remains intact). Review normal release packaging/build paths so the guide and updated in-plugin help are included in the appropriate distribution; integrate only if needed.
3. If building the next plugin candidate, use established project's build and acceptance procedures, not a new ad hoc architecture; do not replace an installed copy or disrupt active DAW sessions. Retain version/OS/build hashes and explicit acceptance status. Native host tests only as convenient/authorized, not a mandatory repeat of all DAWs.
4. Treat documentation research as complete absent new contradictory evidence. Do not market untested host combinations as tested. No commits/pushes from this assignment until user explicitly directs them; if authorized, isolate changes from parallel optimization/demo work.

## Codex continuation completion - 2026-12-03

- Re-read this handoff and inspected the current working tree; no AGENTS.md was present. The tree contains extensive unrelated concurrent changes, left untouched.
- Re-ran `work/daw-midi-routing-verification-20261203/compile-help.cmd`: MSVC C++17 syntax and constexpr audit passed. Re-scanned plugin Markdown/C++/text: no LoopMIDI/LoopBe product references.
- Added `plugin/RELEASE_NOTES.md` with artifact scope, install guidance, platform/build gates, and explicit distinctions between REAPER native proof, documented-but-untested hosts, Logic's experimental AU route, and Pro Tools' missing AAX build.
- Updated the plugin README to link release notes and routing guide. Reworded in-plugin help to direct users to the guide in release documentation without assuming a source-tree path.
- Updated the existing portable VST3 CI packaging step to put README, release notes, and DAW MIDI routing guide beside `Leia.vst3` in each platform archive. The internal verification ledger remains a project file and is not included in user artifacts.
- No plugin binary was rebuilt or installed; CI was not run, no commit/push was made, and no host-testing claims changed. `git diff --check` completed; its warnings concern line-ending settings in unrelated dirty files.
