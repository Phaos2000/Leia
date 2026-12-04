# Review 02 — reviewer 2: retention, capacity, undo (B, b51347d)

Read-only; nothing built or run.

1. DEFECT — record capacity failure silent or mislabelled. Full records (include/SharedChordBank.h:48): C_STORE (tools/leia_app_win.cpp:4180) says "Nothing added: play a chord or a note first"; saveBankCapture (:4049) returns false with no note; SC_INSERT/SC_REPLACE (:4329, :4333) no note; fillBank (include/ChordsGui.h:2457) keeps SAVE enabled. Plugin queueEdit (plugin/source/EditorModel.h:250) is fire-and-forget; kResultFalse (Plugin.cpp:272) never reaches the user. Fix: recordsFull(); disable/explain "BANK FULL (12288): DELETE UNUSED CARDS".
2. POLICY — unbounded retention. Store/Insert/Replace/AssignKey/Pin each create a permanent record; dedupe needs exact notes, order, velocities and name (include/ChordMemory.h:58-63). Replace (SharedChordBank.h:198), remove, clearSketch, unassign, clearAssignments, key overwrite create orphans listed as "UNASSIGNED; 0 SKETCH USES". Cleanup is one unused record at a time (leia_app_win.cpp:4456). Max legacy migration uses 10,127 records (tests/test_shared_chord_bank.cpp:65); ~2,161 more distinct actions fill it. Proposed: one undoable DELETE UNUSED (n).
3. POLICY — no saved-vs-transient distinction. Record (SharedChordBank.h:20) has no origin flag; store() of an existing chord returns its id without committing (:152) yet the app says "saved to BANK" (leia_app_win.cpp:4052). Any orphan purge would delete deliberate saves. Proposed: persisted `saved` flag (LBNK v2), purge only unsaved orphans.
4. POLICY/DEFECT — undo restores graph, not navigation. DesktopBankEdits.h:111-118 and BankMemoryEdits.h:137-138 re-derive selection: undo Clear returns at page 0, nothing selected; undo Remove leaves cursor on neighbour; undo append leaves cursor on new last step. Delete-cascade undo correctly restores keys/steps. Proposed: store selected step id + page per history entry.
5. RISK — undo depth shrinks with size. Full-state snapshots capped at 8 MB (SharedChordBank.h:59-68); ~1.06 MB/entry at ~12k records → ~7 levels, oldest dropped silently, contradicting "Every edit can be undone" (leia_app_win.cpp:4315). Restore clears history (deliberate).
6. NIT — validState (SharedChordBank.h:105) accepts nextRecord=0xFFFFFFFF; fresh() (:42) then fails every capture with the wrong message from #1.
7. NIT — plugin edits not atomic: bank_ commits before projectPluginBank (BankMemoryEdits.h:139); publishMemory after apply (Plugin.cpp:272-273).

Restore/legacy validation otherwise complete (duplicate ids, dangling refs, unassignable keys, counts).

Assumptions to falsify: memCanStore ignores record capacity; no other controller channel reports a rejected memoryEdit; 32-byte std::string; MusicalMemory::valid matches bank rules; live velocities rarely repeat.
