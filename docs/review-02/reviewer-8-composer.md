# Review 02 — reviewer 8: composer workflow (B, b51347d)

Read-only; nothing built or run.

1. DEFECT — help says Ctrl+Z/Y work everywhere (HelpText.h:340-341); standalone sketchUndoKey (leia_app_win.cpp:1974-1983) acts only when focus is on memory/bank controls. PluginHelp.h:31 and ChordsGui.h:1420 call it sketch undo though it is global memory undo. Text fix.
2. DEFECT — help uses old labels PIN LAST, UNDO PIN, UNPIN ALL, ADD TO SKETCH, UNDO SKETCH (HelpText.h:311-314,339,365,399-403; PluginHelp.h:19); BANK view undocumented.
3. DEFECT — reorder shortcut is Ctrl+Left/Right in the standalone (leia_app_win.cpp:4881) and Shift+Left/Right in the plugin (PixelEditor.h:283); plugin ignores VK_APPS. Fix: accept both in both.
4. DEFECT — in BANK view Insert/Ctrl+Enter still appends to the hidden SKETCH; keys 1-8 play hidden sketch cells and move the cursor (leia_app_win.cpp:4860, 3361-3380; PixelEditor.h:267, 278).
5. DEFECT — Store/Insert/AppendBank move the playback cursor to the new item (BankMemoryEdits.h:100,128,137; DesktopBankEdits.h:76,82); a learned PLAY NEXT then jumps. Fix: retain selection.
6. RISK — keyboard reorder across a page boundary changes the performance page (DesktopBankEdits.h:102; leia_app_win.cpp:4884; EditorModel.h:351,368 → parameter 24), changing what white keys play in SKETCH routing.
7. RISK — no silent way to select a bank chord; ADD SELECTED always sounds; keyboard act() sends a zero-length blip (leia_app_win.cpp:3312, 4072, 4202; EditorModel.h:156).
8. NIT/RISK — failed setState leaves the epoch odd (Plugin.cpp:379-380, mostly unreachable); setState never sets releasePending_ unlike preset apply (Plugin.cpp:216-226).

No stuck notes, lost assignments or mode switches found on project save/load. Mouse-free operation otherwise complete.

Assumptions to falsify: setState may run while processing; router releases by source key; composers use learned PLAY NEXT; hosts deliver Ctrl+arrows and VK_APPS.
