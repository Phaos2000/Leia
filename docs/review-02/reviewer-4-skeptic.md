# Review 02 — reviewer 4: skeptic, A (f613d3f) vs B (b51347d)

Read-only code trace; nothing built or run. Gesture counts are from handlers, not a running app.

1. Discover C4, assign, explore, return, record. Trail left-click pins in 1 click in both; menu assign is 4–5 gestures in both, neither preselects the source key. B refuses a quick pin onto a key holding a different chord (PcChordRouter.h:625); A replaces in 1 click (faster, less safe). A re-ranks TRY NEXT on sketch-cell click (ChordsGui.h:2472); B requires right-click EXPLORE FROM HERE (leia_app_win.cpp:1763, :4439). Held audition emits MIDI in both (recorded if armed).
2. Six chords, reorder, audition, duplicate. Equivalent in SKETCH view. B: ADD SELECTED occupies the PLAY PREVIOUS slot and SAVE LAST the ADD TO SKETCH slot in BANK view (ChordsGui.h:1184) — muscle-memory click edits silently. B: in BANK view MIDI 1–8 still plays sketch steps that are hidden (:4584) — by design (view never changes routing) but not visible.
3. Key/scale change, exact recall. Both store exact notes. B wins one case: an overwritten/removed voicing is still in BANK (~7 gestures to recover). A loses it beyond UNDO PIN / UNDO SKETCH.
4. Undo. A: two histories; UNDO PIN only on newest trail key, so undoing a menu-assign to D4 needs playing D4 first. B: one global history; interleaved edits need several undos and lose later adds; UNDO ASSIGN enabled only if last edit (DesktopBankEdits.h:41).
5. 1000+ chords. Both page 8 at a time, no search. B Bank in creation order; equality includes velocity (ChordMemory.h:58) and every add/insert/replace/assign creates a record → duplicate-looking entries. Delete is one unused record at a time (:4448). At 12,288 records adds/assigns stop; feedback unverified.
6. Never drafts. B replaces SKETCH header with BANK n / SKETCH n tabs, Bank count grows from pin clicks alone, undo labels change, a damaged graph blocks all settings save (:1055-1088).

Verdict: B's complexity is earned only for recovering an overwritten/removed chord; costs are view-dependent button meaning, implicit Bank growth, slower interleaved undo, slower exploration. Smallest robust alternative: A plus (1) capped per-key/per-step "recently replaced/removed" reachable through existing UNDO, (2) optional EXPLORE FROM HERE, (3) assign menu preselecting the source key.

Assumptions to falsify: A's store moves the cursor; plugin matches standalone (grep only); A's pin undo depth (ChordPins.h unread); capacity message untraced; keyboard shortcuts uncounted.
