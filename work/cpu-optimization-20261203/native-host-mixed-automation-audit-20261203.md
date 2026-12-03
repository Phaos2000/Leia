# VST3 mixed event/automation scheduling audit (2026-12-03)

## Workload and experiment

Extended the opt-in `LEIA_PROCESS_BENCH=1` loaded-module harness with a mixed workload: 16 note-ons, 16 note-offs, and 16 parameter queues with four ordered points each (64 automation points per 128-sample block). This exercises repeated `applyThrough` calls between MIDI events while future automation points remain queued.

Tested caching the next automation offset so `applyThrough` could avoid scanning all active queues on every MIDI event. The candidate change was removed after measurement because the gain was too small and some common cases regressed. The mixed benchmark remains available in the opt-in harness.

## Paired loaded-module results

Five alternating MSVC Release runs per module, same `leia_vst3_host_test.exe`, with event totals identical in every run.

| Workload | Baseline median | Candidate median | Result |
|---|---:|---:|---:|
| Empty | 0.261 us/block | 0.268 us/block | 2.7% slower |
| Dense MIDI, 32 events | 3.260 us/block | 3.245 us/block | 0.5% lower; effectively flat |
| Sparse automation, 16 points | 2.703 us/block | 2.761 us/block | 2.1% slower |
| Mixed MIDI + automation, 96 events/points | 12.821 us/block | 12.497 us/block | 2.5% lower; too small to keep with the regressions above |

Totals per run: 0, 640,000, 320,000, and 1,280,000 events respectively. Raw results: `mixed-process-paired.txt`; baseline: `mixed-process-baseline.txt`.

## Validation

Rebuilt the VST3 host target and passed its Steinberg validator (47/47). CTest native host and COM host tests passed 2/2 after restoring the original scheduling scan. The experiment is not present in `plugin/source/Plugin.cpp`; only the opt-in mixed workload remains in `plugin/tests/test_vst3_host.cpp`.

The existing trace collection blocker remains: WPR returns `0x80070514` because this session lacks the required privilege/group assignment. The bounded loaded-module workload did not show a strong remaining scheduling optimization.
