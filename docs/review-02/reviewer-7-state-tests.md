# Review 02 — reviewer 7: state integrity and test adequacy (B, c3a5027)

Read-only; nothing built or run.

1. RISK — setFeedback (EditorModel.h:381-388) clears every notice on any new played sequence, including mode-5 auditions and DAW playback; "COULD NOT LOAD PRESET", "USER PRESETS ARE FULL" and the panic notice vanish within one note. Fix: clear only KEEP/TRAIL refusal notices; skip last.mode()==5.
2. DEFECT (test) — test_editor_model.cpp:371 and test_vst3_host.cpp:625 "stale revision" checks are tautological: they resend an identical Pin, rejected for content regardless of revision. test_bank_memory_edits.cpp:20 likewise. Fix: send a non-idempotent Store with revision-1 and assert the bank is unchanged.
3. RISK (test) — test_editor_model.cpp:333 uses legacy MemoryEdits; shipping uses BankMemoryEdits (Plugin.cpp:767).
4. NIT — click(C_TRAIL0) runs after KEEP already set the notice, so it does not prove TRAIL sets it.
5. RISK — host-automated Pin on a six-note capture dropped silently (PerformanceActions.h:86-103 → BankMemoryEdits.h:67).
6. NIT — no tests that a notice survives status-only or empty-last frames; sequence compared with != not >.
7. RISK — sketch drag revision guards (EditorModel.h:223, 253-257) untested; standalone SketchDrag.graphRevision tested only for removal.
8. RISK — standalone restore failure after loadIni leaves the router partly loaded (leia_app_win.cpp:1086-1088); codec tests lack CRLF/dangling-id cases; corruption tests use hardcoded byte offsets.
9. NIT — standalone PcChordRouter.h:631 silently truncates to five notes when memoryOwner!=this (asserted by test_pc_chord_router.cpp:653), unlike the plugin's refusal.

Assumptions to falsify: notices only shown via lastLine; no build target links MemoryEdits; replies FIFO; memoryOwner!=this reachable in production.
