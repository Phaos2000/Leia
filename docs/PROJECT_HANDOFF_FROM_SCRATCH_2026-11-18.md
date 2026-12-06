# MPK225 OpenKlave — project handoff from scratch

**Prepared:** 2026-11-18 2:34 PM EST  
**Repository:** `Phaos2000/mpk225-openklave`  
**Branch:** `development/v0.2-chord-pipeline`  
**Current remote HEAD:** `b65fb5b1322935b805b65095b904124192297961` — documentation-only acceptance tracker commit. Its source parent is `89d40be6ba80eef725dd53fa291ce1b87f51da9e`.  
**Current CI:** [run #44381658440](https://github.com/Phaos2000/mpk225-openklave/actions/runs/44381658440) completed successfully for `b65fb5b`; both Windows and host/ARM jobs passed. The implementation itself is at `89d40be`; run #162 also passed both jobs for that exact code revision.  
**Safety status:** offline-verified research/prototype only. It is **not installable firmware**. Do not flash it.

## 1. What this project is

This is an independent research and development project for an experimental custom MIDI/chord firmware path for the Akai MPK225. The intended product direction is a one-finger jazz chord instrument: one played key can produce a multi-note chord, with suggestions, inversions and MIDI output. The repository also contains a Windows host-side audition tool and an experimental OpenKlave-derived STM32 firmware integration.

It is not an Akai product, not a validated replacement for Akai firmware, and not ready to load onto the keyboard. “Firmware build passed” means the source compiled and its offline checks passed in CI. It does not mean the MPK225 can boot it or that its keybed, controls, LCD, USB routing, DIN ports, or recovery path work.

## 2. Repository and how the parts fit

- `include/ChordEngine.h` — fixed chord library (49 voicings), note ownership, overlapping presses and safe note release.
- `include/SmartHarmony.h` — no-heap scale-aware chord filtering and ranked suggestions across 588 root/quality combinations and 12 scale modes. Ranking is rule-based.
- `include/VoicingPlanner.h` — bounded register/inversion selection using actual MIDI note numbers and approximate minimum voice movement.
- `include/MpkMidiPipeline.h` — event pipeline, MIDI packet formatting, legacy passthrough, pad/CC forwarding, queue pressure and note ownership.
- `include/Mpk225Usb*.h`, `include/Mpk225HidKeyboard.h`, `include/Mpk225HostMidiQueue.h` — experimental USB device/HID state, descriptors/control handling, queues and host-MIDI transport.
- `include/Mpk225FactoryKeybedDecoder.h` — scan-code mapping reverse-engineered from the shared Akai v1.02 application. It is source-derived, not verified against physical raw MPK225 keybed traffic.
- `include/Mpk225DinMidi*.h` — experimental DIN MIDI parsing/transmission. Lab modes are opt-in and guarded.
- `integration/patch_openklave.py` — creates a patched candidate source tree from the pinned OpenKlave upstream source. CI pins upstream commit `44a10eae127e5f77b73967d43e1d4d73c5fbf6f4`.
- `tools/mpk225_live_chords_win.cpp` — Windows WinMM MIDI monitor/chord audition/bridge and offline self-test. It refuses a MIDI output port named MPK225 and sends only ordinary channel-voice MIDI events; it does not send firmware commands.
- `tools/mpk225_usb_probe.py` — passive host-side USB-MIDI input-port observer. The `monitor-all` path opens inputs only and ignores SysEx.
- `tests/` — C++ host tests, integration model tests, compile fixtures, and Python checks.
- `.github/workflows/offline-verify.yml` — full host/Windows/ARM/offline integration validation. It deliberately disables firmware release/flash actions.

Useful project docs:

- `docs/COMPLETION_CHECKLIST.md` — authoritative gates and status.
- `docs/OFFLINE_COMPLETION_TRACKER_2026-11-18.md` — bounded task results and hardware tasks.
- `docs/MPK225_FACTORY_KEYBED.md` — source-derived factory scan-code evidence and limitations.
- `docs/MPK225_MODEL_IDENTIFICATION_V102.md` and `docs/MPK225_USB_V102_OBSERVATIONS.md` — shared v1.02 application observations.
- `docs/DIN_ROUTE_PASSIVE_AUDIT.md` and `docs/LIVE_STOCK_MPK225_TEST.md` — read-only stock-firmware observations and host audition procedure.
- `docs/BOOTLOADER_RECOVERY_PREFLIGHT.md` — recovery hazards and gates; read before any hardware planning.

## 3. What is implemented and verified offline

At source commit `89d40be`:

- The 49-chord engine, note ownership, harmony suggestions and inversion planner have host stress/regression coverage.
- The USB-MIDI model covers four advertised virtual cables, queue backpressure and selective dequeue; HID idle scheduling uses USB SOF timing; class control requests are gated on configured state.
- DIN TX validates USB-MIDI framing; DIN RX/TX lab features are opt-in and derive UART pins from schematic research. The upstream OpenKlave clock setup writes a 48 MHz PCLK2 configuration despite a nominal 72 MHz comment; the lab serial divider follows the code-derived 48 MHz clock.
- Factory model/key count and scan-code mapping are derived from a hash-pinned shared MPK249/MPK261 v1.02 image. Nominal MPK225 note span is 48–72 before preset transpose/octave settings. The mapping is still not a physical measurement.
- Candidate ELF checks cover flash load addresses, reserved boundaries, metadata/signature and differences between configured build variants. Flash/wipe targets remain disabled.
- GitHub Actions #162 passed `host-and-arm` and `windows-live-bridge` for `89d40be`. The refreshed workflow #443 passed the same jobs after adding the tracker commit `b65fb5b`.

The Windows tool supports an actual stock-firmware MIDI audition, but only after a person connects the physical keyboard and chooses ports. A self-test in CI is not an audible/DAW test.

## 4. Musical limits

The “smart” feature is transparent deterministic heuristics, not a context-aware jazz accompanist. It does not infer harmonic function, select substitutions from a song context, or solve globally optimal multi-chord voicing. Scale membership checks voiced pitches, not complete theoretical chord spellings. Voice-leading searches a bounded family of inversions/registers rather than all possible voicings. Treat suggestions as options to audition, not as a claim of musical correctness.

## 5. What remains unverified and needs the real hardware

These are actual acceptance gates, not tasks that can be settled by more desktop builds:

1. **Factory USB routing:** determine which host virtual input reports stock MPK225 keys and, if available, externally injected ordinary DIN MIDI. The corresponding host-to-device/DIN cable binding cannot be inferred from an input name.
2. **Raw keybed behavior:** verify scan packet layout, timing, velocity/contact measurement, note mapping and release behavior on the physical MPK225. The Windows monitor sees factory USB MIDI, not the internal raw keybed stream.
3. **Panel and display:** verify actual MPK225 button, encoder, LCD wiring and usable feedback. Schematic/source derivation is not runtime evidence.
4. **Device integration:** verify enumeration, all cable responses, DIN IN/OUT, pads, 25 keys, note-offs, reconnect behavior and timing on the stock device or suitable test setup.
5. **Recovery:** establish device/PCB identity and readout-protection state without changing it; obtain two identical read-only full-flash and option-byte reads; prove restoration on a nonessential unit. If read protection is enabled, stop. Do not unlock or downgrade protection because it can erase flash.
6. **Installation/release:** only reconsider after hardware acceptance and recovery are complete. No current candidate is safe to install.

## 6. Safe read-only starting procedures

### Observe the stock MIDI ports

Keep the MPK225 in normal factory firmware mode. Do not enter update mode. Close DAWs that have exclusive access to the MIDI input. The project’s passive probe can list MIDI ports and observe matching input ports:

```powershell
py tools\mpk225_usb_probe.py midi-ports
py tools\mpk225_usb_probe.py monitor-all --seconds 60 --match MPK225 --json mpk225-passive-routing.json
```

Press a few keys and note which input reports them. Only if a normal external keyboard is already available, connect its standard 5-pin MIDI OUT to MPK225 MIDI IN and compare the reported input. Do not create a feedback loop. The probe must remain input-only and must not transmit SysEx. Save the sanitized JSON capture and note factory preset/configuration. Follow `docs/DIN_ROUTE_PASSIVE_AUDIT.md` before interpreting results.

### Audition chords through the stock firmware

Download the `MPK225-Live-Chords-Win64-NOT-FIRMWARE` artifact from a successful offline-verify workflow run. Use `MPK225-Live-Chords.exe --list`, then `--monitor --input <index>` for read-only monitoring. For sound, choose a virtual MIDI output that is not the MPK225; the tool refuses to open the MPK225 output. Keep a DAW from listening to the direct MPK225 notes at the same time to avoid doubling. Full commands and smart-chord limitations are in `docs/LIVE_STOCK_MPK225_TEST.md`.

### Recovery research

Start with `docs/BOOTLOADER_RECOVERY_PREFLIGHT.md`. Do not connect a programmer or enter update mode as an exploratory step. Do not send update SysEx, call OpenKlave `make burn`, run wipe/flash utilities, change option bytes, unlock read protection, or create a flashable package. The official application image is not a full factory backup because it does not include the device bootloader and does not prove the physical MPK225 flash contents.

## 7. Reproducing the offline checks

The full authoritative test recipe is `.github/workflows/offline-verify.yml`. On a compatible Linux host it builds/runs every `tests/test_*.cpp` with C++17 warnings-as-errors, runs Python patch/ELF/USB checks, tests enabled chord/panel/full integration variants, builds ARM objects and several guarded full candidate ELFs, and verifies that release actions remain disabled. A Windows runner separately builds the WinMM bridge and runs its self-test/suggestion commands.

The 2026-11-18 workstation checkout did not have GCC, Clang, MSVC C++, Python, or an ARM toolchain available locally. Do not confuse that local limitation with the green hosted CI result; both are recorded in the tracker. Current code has not been independently rebuilt on this workstation.

## 8. Resume checklist for the next person

1. Read this document, then `docs/COMPLETION_CHECKLIST.md` and `docs/BOOTLOADER_RECOVERY_PREFLIGHT.md`.
2. Confirm `git status`, branch and remote SHA before changing anything. The handoff snapshot is `b65fb5b`; implementation evidence is for parent `89d40be`.
3. Keep future tasks bounded and record acceptance evidence. Do not rework passing offline features without a concrete defect or new evidence.
4. First useful hardware deliverable is the passive stock-firmware port capture from §6; it can settle routing observations without a firmware write.
5. Keep software/CI findings labelled **offline** and device results **hardware-observed**. Do not claim one proves the other.
6. Keep the project blocked at the hardware/recovery gates until the required physical evidence is available. Never prepare or recommend a flashable build before then.

## 9. Short project description to reuse

> This is an experimental, offline-verified MPK225 chord-firmware research project. It contains a 49-chord engine, scale-aware suggestion heuristics, MIDI/USB integration and a Windows stock-firmware audition tool. CI verifies the host tests and guarded Cortex-M3 builds, but factory USB routing, raw keybed and panel behavior, and safe backup/recovery have not been validated on a physical MPK225. Nothing in the repository is safe to flash.
