# Review 02 — reviewer 5: harmony and exact recall (B)

Read-only; nothing built or run.

1. RISK — six notes silently cut to five off the owner path: PcChordRouter.h:631 pinTrail truncates when memoryOwner!=this (refusal at :624 only for the owner); ChordPins::set (ChordPins.h:60-64) keeps the lowest five; test_pc_chord_router.cpp:653 asserts count==5. Fix: refuse count>5 for every router; ChordPins::set returns false; update the test.
2. RISK — parsePin (ChordPins.h:143) keeps the lowest five notes of a legacy six-note `pin=` line before migration, uncounted. Fix: reject and count as not understood.
3. NIT/RISK — MemoryItem has no ascending-order rule but pins.holds() compares unsorted record notes with the sorted projection (leia_app_win.cpp ~4398-4446; PcChordRouter.h:625-626, 641): a hand-edited unsorted memitem hides UNASSIGN and is refused as KEY ALREADY ASSIGNED.
4. NIT — an unnamed pinned key gets pinLabel as its trail name but an empty name as lastPlayed (PcChordRouter.h:1033/1109/1116), so the same voicing becomes two records.
5. NIT — assignExact gives every note lastVelocity instead of the captured per-note velocities (PcChordRouter.h:642).
6. NIT (probably intended) — pinned-key playback uses live velocities; audition uses stored ones.

None found: plugin bank-path truncation (BankMemoryEdits.h:66-83 pre-checks); standalone owner-path truncation; record changed by projection; key/scale change altering recalled pitches; audition/select moving TRY NEXT; stored name re-derived; drag-onto-key path.

Assumptions to falsify: non-owner routers never save user assignments in the shipped app; VoicingPlanner output always ascending; MemoryEdits not in the plugin edit path; sketch-cell MIDI play is meant to count as performance.
