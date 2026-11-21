# Host test report — smart chord milestone v0.3

**2026-11-10.** Tested on local Linux x64 with GCC C++17. No MPK225 USB or firmware flash operations performed.

## Functional result

- **49** fixed chord voicings, **588** chromatic-root/chord combinations, **12** scale modes.
- Full deterministic enumeration; strict scale-membership, borrowed-chord and unrestricted filters; stable bounded top-N ranking.
- Chord pitches retain per-key note ownership. MIDI note-on/off traffic is ordered correctly, including planned inversion changes on a held trigger key.
- `VoicingPlanner.h` chooses octave/inversion candidates using actual MIDI note numbers and minimized ordered voice displacement. Cmaj7 `[60,64,67,71]` to Fmaj7 `[60,64,65,69]` costs **four semitones** in the tested range.
- `SmartHarmony.h` is a pure stateless query utility; `VoicingPlanner.h` is stateless too. Neither allocates heap memory.

## Executed checks — all passed

| Test | Evidence |
|---|---|
| `tests/test_chord_engine.cpp` | 7 suites, 200,000 randomized operations; 49 chord types; chord engine = 1,025 bytes |
| `tests/test_midi_pipeline.cpp` | 6 suites, 200,000 events; output queue and backpressure; pipeline = 1,480 bytes |
| `tests/test_openklave_fifo.cpp` | 200,000 FIFO operations, wrap and ordering |
| `tests/test_end_to_end.cpp` | 1/25/50 key scenarios, 4 backpressure stalls in the 50-key case, valid USB-MIDI packets |
| `tests/test_smart_harmony.cpp` | 73 strictly diatonic C-major options, all 588 unrestricted options, all key transpositions/modes, 20,000 randomized deterministic query comparisons |
| `tests/test_harmony_to_midi.cpp` | G7 recommendation played as four note-ons and four note-offs, correct note ownership |
| `tests/test_voicing_planner.cpp` | All 588 chord/root combinations maintain their pitch-class identity and stay within register; four-semitone Cmaj7→Fmaj7 case |
| `tests/test_voiced_playback.cpp` | Planned Cmaj7→Fmaj7 retrigger, sixteen ordered MIDI events, final key-up without stuck notes |
| `tests/test_patch_tool.py` | Source-preserving generated tree; correct 184 KiB linker boundary; new harmony/voicing headers copied; firmware flashing disabled |
| Clang Cortex-M3 object | `tests/arm_smart.cpp` compiled for `armv7m-none-eabi -mcpu=cortex-m3 -mthumb` |
| `tests/test_panel_input.cpp` | Encoder = stock v1.02 quadrature at 0x08014038 (one count per cycle, bounce-safe); knobs = stock hysteresis at 0x0800DEAC, 0..127 = value >> 7; button image = stock 50 ms active-low scan, lowest edge first, table 0x0801E2A4 |
| `tests/test_panel_buttons.cpp` (plain, SMART, SMART+PANEL_BUTTONS) | Lab panel controls: SMART/FREE/off pads, KEY tonic, encoder/K1 chord step and re-play, K2-K4, reset tap/hold, panic; pass-through in every other build |
| Clang Cortex-M3 object, panel | `tests/arm_panel.cpp` compiled plain and with SMART+PANEL_BUTTONS, `-O2 -Wall -Wextra -ffreestanding -fno-exceptions -fno-rtti`, no warnings (2026-11-21) |
| Full MSVC suite 2026-11-21 | 51 builds (`/W4 /WX`, plain and SMART variants) all pass at a6fa0f4 |
| `tests/test_update_mode.cpp` (brick-risk audit) | Handover now expects SysTick stopped (SYST_CSR = 0, PENDSTCLR) after the 48M-cycle wait and before the NVIC clear; failed before the header change, passes after (2026-11-21) |
| Cortex-M3 disassembly, `tests/arm_update_mode.cpp` | Clang `-O2`: jump is `ldr r1,[r0]; ldr r0,[r0,#4]; msr msp,r1; bx r0` (stack pointer from 0x08000000); SYST_CSR and ICSR written before VTOR (2026-11-21) |
| `tests/test_elf_guard.py` (brick-risk audit) | Static RAM limit 0x20000C00; vector table at 0x08006000, 8-aligned stack pointer in SRAM, Thumb handlers in executable app flash; 15 new rejection and 2 acceptance cases. **CI only**: no Python 3 on this PC; fixtures checked with a JavaScript mirror of the guard |
| Clang Cortex-M3, all `tests/arm_*.cpp` 2026-11-21 | `arm_usb`, `arm_smart`, `arm_compile`, `arm_syntax`, `arm_panel` (plain and SMART+PANEL_BUTTONS), `arm_update_mode`, with `-Werror`: all clean |
| Full MSVC suite 2026-11-21 (after audit changes) | 52 builds (`/W4 /WX`, plain and SMART variants, chord-boot and panel builds) all pass |

GCC `-fsanitize=address,undefined` completed successfully on the four new musical tests (suggestions, voicing planner, G7 MIDI and inverted MIDI playback).

## Important limits

This is **not** a full ARM firmware build or USB device test. The OpenKlave bridge still relies on MPK249-era keybed/USB assumptions; MPK225-specific key scanning, UI, button mapping, recovery and flash write protection remain unresolved. Hardware flashing is forbidden in the candidate integration tree.

Compatibility examines **voiced tones only**, not complete chord spellings or harmonic function. Suggestion scoring uses common pitch classes, scale membership and a pitch-class motion approximation. The later `VoicingPlanner` uses actual note-level movement but searches a bounded family of inversions, **not every possible voicing**. Neither module yet implements formal chord-function substitutions.

## Reproduce

```sh
for test in test_chord_engine test_midi_pipeline test_openklave_fifo test_end_to_end test_smart_harmony test_harmony_to_midi test_voicing_planner test_voiced_playback; do
  g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic -Iinclude tests/$test.cpp -o /tmp/$test && /tmp/$test
done
python3 tests/test_patch_tool.py
clang++ -target armv7m-none-eabi -mcpu=cortex-m3 -mthumb -std=c++17 -fno-rtti -fno-exceptions -ffreestanding -O2 -Iinclude -c tests/arm_smart.cpp -o /tmp/arm_smart.o
```
