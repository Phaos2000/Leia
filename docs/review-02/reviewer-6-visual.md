# Review 02 — reviewer 6: visual, labels, discoverability (B, c3a5027)

Read-only; nothing built or run. Screenshots predate b51347d.

1. DEFECT — the assignment feature has two names. Buttons say ASSIGN LAST / UNDO ASSIGN / UNASSIGN ALL (ChordsGui.h:1268-1271); help, grey reasons, help window, MIDI-learn targets and LATEST still say PIN (ChordsGui.h:1362,1385,1398,1443-1444; HelpText.h:309-314,468; MidiLearn.h:45-46; PcChordRouter.h:628,633). Strings only; word choice is the user's.
2. DEFECT — grey reasons name buttons that no longer exist: "ADD TO SKETCH:" for ADD SELECTED (ChordsGui.h:1377), "ADD:" for ADD LAST (:1363), pointer to ADD TO SKETCH (:1352); :1377 also gives the wrong cause when the selected record is on another bank page.
3. DEFECT — a bank card cannot show or remove its own key assignments (PopupMenuGui.h:470-479; leia_app_win.cpp:4480 passes key -1); keys only in the hover hint, which is cut past 107 characters.
4. DEFECT — page and count share the "n/m" format (ChordsGui.h:1327, 2514, 1929, 2529).
5. RISK — view tabs reuse the SKETCH mode lamp and word (ChordsGui.h:1238 vs 1326-1327).
6. RISK — key names spelled two ways: noteNameOctave (ChordsGui.h:2471, PopupMenuGui.h:495, EditorModel.h:301) vs keyName (PcChordRouter.h:613).
7. DEFECT — TRY NEXT hint always cut by the right-click sentence (ChordsGui.h:2582); tests only check fixed help strings.
8. RISK — "LAST" means performed chord for ASSIGN LAST but may be a preview for SAVE/ADD LAST.
9. NITS — plugin saveBank posts no LATEST and silently selects a duplicate (EditorModel.h:136-139); mixed-case "saved to BANK" (leia_app_win.cpp:4052); KEY ALREADY ASSIGNED names neither key nor chord; "1 KEY ASSIGNMENTS" / "1 SKETCH USES" plurals; UNDO ASSIGN vs UNDO MEMORY overlap; mode radios off the 480/598 grid (ChordsGui.h:1102-1105, older code).

Assumptions to falsify: 6 px per letter at 1X (107-character hint); "on" buttons draw a lamp; capsKeepChords keeps mixed case.
