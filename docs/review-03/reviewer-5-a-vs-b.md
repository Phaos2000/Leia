# Review 03, reviewer 5: prototype A against prototype B on the same seven tasks

Read-only review. Nothing was built, run or changed; every count below is read from the code.
- A = `D:\000 software projects\MPK225 OpenKlave\work\fits-next-native` (commit f613d3f). B = `D:\000 software projects\MPK225 OpenKlave\work\shared-bank-native` (commit b444a92).
- A citation is prototype, file name, line. `leia_app_win.cpp` is in `tools\`. `Plugin.cpp`, `NoteRouter.h`, `EditorModel.h`, `PixelEditor.h`, `MemoryEdits.h`, `BankMemoryEdits.h` and `PerformanceActions.h` are in `plugin\source\`. All other files are in `include\`.
- CONFIRMED = I followed the code path. SUSPECTED = inferred or estimated. A press-and-hold counts as one click; a right-click plus a menu row counts as two.

## 1. Find a chord on C4, assign it, explore TRY NEXT, return to it, record it
| Step | A | B | Status |
|---|---|---|---|
| Assign the chord just played to its own key | 1 click: newest LAST PLAYED cell, or PIN LAST (leia_app_win.cpp:3974, 4012) | 1 click: same cell, or ASSIGN LAST (leia_app_win.cpp:4091, 4128) | CONFIRMED |
| Assign it to a different key | 4 clicks: right-click, ASSIGN TO KEY..., octave band, note; 5 when that key is taken (leia_app_win.cpp:4303-4316) | the same 4 or 5 (leia_app_win.cpp:4430-4447) | CONFIRMED; in neither does the key picker open on the last played key |
| Hear a suggestion | 1 click: hold a TRY NEXT cell (leia_app_win.cpp:3236-3247) | the same (leia_app_win.cpp:3309-3337) | CONFIRMED |
| See what follows a suggestion | only through ADD TO SKETCH, 2 clicks, which adds it to the sketch and moves the sketch cursor there (leia_app_win.cpp:4253-4262; ChordsGui.h:2472-2476) | 2 clicks: right-click, EXPLORE FROM HERE; the sketch is untouched (leia_app_win.cpp:4448; ChordsGui.h:2475-2478; EditorModel.h:332) | CONFIRMED |
| Return to the C4 chord | 1 key press: an assigned key sends exactly its stored notes (PcChordRouter.h:1006-1015) | the same (PcChordRouter.h:1025-1034) | CONFIRMED |
| Record | play; no extra step | the same | SUSPECTED: assumes the recording program takes Leia's output notes |

- Fails in both: a held audition is sent as real notes, and a press on a draggable cell sounds before the drag begins, so an armed track records the browsing (A leia_app_win.cpp:4598-4601, 4476-4480; B leia_app_win.cpp:4756-4759, 4635-4638; NoteRouter.h:128-147, same file in both). CONFIRMED.
- Fails in both: a second click on the same LAST PLAYED cell removes the assignment without asking (A PcChordRouter.h:608-609; B PcChordRouter.h:626-628). CONFIRMED.
- Fails in A only: clicking a sketch cell, PLAY NEXT or PREVIOUS, keys 1-8 or a drag into the sketch moves the sketch cursor, and the TRY NEXT row silently re-ranks to follow it (A ChordsGui.h:2472-2476; A leia_app_win.cpp:3233-3235, 4523). B switched this off (B ChordsGui.h:2548, 2552; B leia_app_win.cpp:1764; B EditorModel.h:499). CONFIRMED.

## 2. Collect six chords, reorder, audition, add the same chord twice
- Add and audition: 1 click on ADD per chord (or Insert, or a learned controller button), so six actions for six chords in both; hold a cell or press keys 1-8 to hear one (A leia_app_win.cpp:4068-4074, 4710, 3276-3295; B leia_app_win.cpp:4185-4191, 4869-4872, 3362-3381; MidiLearn.h:38). CONFIRMED.
- The same chord twice: allowed in both. A keeps two copies (A ChordMemory.h:202-217); B keeps one BANK card and two sketch steps (B SharedChordBank.h:193-198). CONFIRMED.
- Reorder: one drag (A leia_app_win.cpp:4517-4526; B leia_app_win.cpp:4675-4684); or right-click and MOVE LEFT or RIGHT, 2 clicks per position (A leia_app_win.cpp:4224-4234; B leia_app_win.cpp:4324-4370); or Ctrl+Left and Ctrl+Right in the app, but Shift+Left and Shift+Right in the plugin (A leia_app_win.cpp:4731; B leia_app_win.cpp:4890-4900; PixelEditor.h:283, same file in both). CONFIRMED.
- Fails in both: a drag released outside the sketch area deletes the chord (A leia_app_win.cpp:4527-4530; B leia_app_win.cpp:4685-4687); Ctrl+Z works in the app only while the keyboard focus is on the sketch row, but from anywhere in the plugin (A leia_app_win.cpp:1895-1904; B leia_app_win.cpp:1975-1984; B EditorModel.h:781-793). CONFIRMED.
- Fails in B only: with the BANK tab showing, the same screen positions hold other buttons (SAVE LAST where ADD was, ADD SELECTED where PLAY PREVIOUS was; B ChordsGui.h:1183-1186), while Insert and keys 1-8 still act on the hidden sketch (B leia_app_win.cpp:4869-4872, 3362-3381; B PixelEditor.h:267-278). CONFIRMED.

## 3. Change key or scale, then recall the exact stored voicing
- 1 key press in both: an assigned key sends its stored note numbers and skips the key, scale, voicing and bass settings (A PcChordRouter.h:1006-1015; B PcChordRouter.h:1025-1034; NoteRouter.h:201-204, 234). Sketch chords are stored notes too (B PcChordRouter.h:941-950; NoteRouter.h:193-200). CONFIRMED.
- Loudness is not recalled: playback uses how hard the key is hit now; only an audition uses the stored loudness (NoteRouter.h:250, 140). CONFIRMED.
- B only: loudness and name are part of a BANK card's identity (B ChordMemory.h:58-63; B ChordBankModel.h:10 in `include\` and 10-12 in `plugin\source\`), so the same notes captured at two key strengths become two cards. CONFIRMED.

## 4. Plugin project save and load while notes are held
- Save: copies the data under a lock and does not touch the sound path, in both (A Plugin.cpp:351-368; B Plugin.cpp:357-372). CONFIRMED.
- Load: the same sequence in both. A held key keeps the notes it started, and its release ends exactly those (NoteRouter.h:245-251, 296-314); a sound block that overlaps the load is skipped and everything sounding is released (A Plugin.cpp:410-416, 636; B Plugin.cpp:416-422, 642-648). I found no way to leave a note stuck in either. CONFIRMED by reading, not by running.
- After a load the LAST PLAYED row is empty and all undo is gone, in both (A Plugin.cpp:417; A MemoryEdits.h:71-74; B Plugin.cpp:423; B BankMemoryEdits.h:47-51). In B a chord that was replaced earlier is still a BANK card inside the project; in A it is gone. CONFIRMED.
- One-way step: B writes project version 8, and A reads versions 3 to 7 only (A Plugin.cpp:147; B Plugin.cpp:143, 365), so a project saved with B's plugin will not open in A's. B's load can also be refused for a damaged bank, keeping the previous state (B Plugin.cpp:381); A has no such refusal. CONFIRMED.

## 5. Undo an accidental overwrite of an assigned key
| | A | B |
|---|---|---|
| Quick click that would replace another chord (for example an older LAST PLAYED cell of the same key) | replaced without warning (PcChordRouter.h:608-615; MemoryEdits.h:80-89) | refused: "KEY ALREADY ASSIGNED: RIGHT-CLICK TO REPLACE" (PcChordRouter.h:625; EditorModel.h:852, 864; BankMemoryEdits.h:66-76) |
| Six-note chord | silently cut to five notes (ChordPins.h:54-73; MemoryEdits.h:30) | refused with a message (PcChordRouter.h:624; EditorModel.h:851, 863) |
| Undo the overwrite | UNDO PIN: 1 click, one level per key, only for the key played last; for any other key, play it first (PcChordRouter.h:637-644; ChordPins.h:84-90) | UNDO MEMORY: 1 click if it was the last memory edit; an older one only by also undoing every later edit, up to 64 (leia_app_win.cpp:4192-4200; BankMemoryEdits.h:106; SharedChordBank.h:59-83) |
| UNPIN ALL or UNASSIGN ALL by mistake | cannot be undone (ChordPins.h:91-97; MemoryEdits.h:106-108) | UNDO MEMORY restores every key (SharedChordBank.h:226-229; BankMemoryEdits.h:94) |
| After a restart or a project reload | the old chord is gone (ChordPins.h:148-149; MemoryEdits.h:71-74) | undo is gone, but the old chord is still a BANK card: BANK tab, right-click, ASSIGN TO KEY..., octave band, note, REPLACE = 6 clicks plus paging (leia_app_win.cpp:4466-4475) |

All rows CONFIRMED. B's weak spots: UNDO ASSIGN works only when the very last memory edit was that one key change (B DesktopBankEdits.h:41-50; B BankMemoryEdits.h:20-38), so it is greyed out more often than A's UNDO PIN; and UNDO MEMORY, Ctrl+Z and an automated undo now reverse assignments as well as sketch edits (B BankMemoryEdits.h:106-107). CONFIRMED.

## 6. 1000+ saved chords
- Neither copes: eight chords per page and no search, sort, filter or jump, so 1,000 chords are 125 pages (A ChordMemory.h:112-114; B ChordsGui.h:2455-2474; B leia_app_win.cpp:4825). A can hold that many only as the sketch itself. CONFIRMED.
- B's BANK fills by itself: every assignment, ADD, INSERT and REPLACE adds a card, and the same notes at another key strength add another (B SharedChordBank.h:45-52, 177-213); unused cards can only be deleted one at a time from a card's menu (B leia_app_win.cpp:4465). CONFIRMED.
- Work per edit in B: copy everything, compare the new chord with every card, keep a full copy for undo, rebuild all 128 keys and the whole sketch, and in the app rewrite the settings file (B SharedChordBank.h:45-74; B ChordBankModel.h:37-57 in `include\`; B leia_app_win.cpp:400-404, 1027-1042). A copies only the sketch list, with no size limit on its 64 undo copies (A ChordMemory.h:388-392). CONFIRMED as code; the time it takes is SUSPECTED, not measured.
- Plugin: after every edit or sketch-cursor move the whole memory is sent to the editor window: about 43 KB at 1,000 chords in A, about 97 KB in B, which also decodes and rebuilds it (B Plugin.cpp:751-763; B BankMemoryEdits.h:151-165). Project size at 1,000 chords: A about 43 KB, B about 55 KB. SUSPECTED: my arithmetic from the save code.
- B's undo copies share an 8 MB limit (B SharedChordBank.h:19, 59-68): still 64 levels at about 1,500 chords, about 7 to 9 at a full BANK. SUSPECTED.

## 7. A user who never drafts: what B costs
- Screen and behaviour: BANK and SKETCH tabs always present, buttons that change meaning with the tab, three more menu rows (SAVE TO BANK, EXPLORE FROM HERE, DELETE FROM BANK; B PopupMenuGui.h:426), and buttons that say ASSIGN while messages still say PIN (B PcChordRouter.h:628-667). A stray click can no longer replace an assignment (a gain); UNDO ASSIGN is available less often (a loss). CONFIRMED.
- Stored data: the BANK grows from assignment clicks alone. The app's settings file gains one `memgraph=` line, about 1,070 characters when empty and about 46 more per chord; if that line is damaged, nothing is saved for the rest of the session (B leia_app_win.cpp:1028, 1055-1059). The plugin project is smaller than A's when little is stored (536 bytes against 4,864) but one-way (task 4). CONFIRMED; the sizes are SUSPECTED.
- Processor: when idle, one cheap check per screen refresh (B ChordsGui.h:2458-2461). CONFIRMED as code.
- Controller: none of B's additions can be reached from learned buttons or host automation; those lists are the same files in A and B (MidiLearn.h:38; PerformanceActions.h:9). CONFIRMED.
- Code to keep correct: about 1,180 more lines in the files I compared (436 in ten changed files, 741 in six new ones), plus three new test files. CONFIRMED by line count.

## My assumption that could be wrong
I counted mouse clicks as the cost that matters. If the player keeps both hands on the keyboard controller and works through learned buttons, A and B are the same there, and B's advantage shrinks to the refused overwrite and the wider undo.

## Where A wins
One screen, no tabs, no buttons that change meaning, and the same click counts as B for everything done daily (assign 1, assign elsewhere 4, add 1). A key's own undo level is not lost when other edits follow. Projects stay readable by A, and there are about 1,180 fewer lines to keep correct.

## Where B wins
A stray click cannot replace an assignment; one click reverses the last memory edit of any kind, including UNASSIGN ALL; a replaced chord survives restart and reload. EXPLORE FROM HERE exists, and TRY NEXT no longer follows sketch navigation. Six-note chords are refused instead of silently cut, and in the plugin the right-click menu of PIN LAST no longer picks up an audition preview (A EditorModel.h:269; B EditorModel.h:289). Neither wins task 6, and both put audition notes on a recording.

## Smallest robust workflow
A's single screen plus four pieces of B, none of which needs the BANK view or the shared store (my judgment from the code; not built). It agrees with reviewer 4 of round 2 and adds items 1 and 4:
1. Refuse a quick click that would replace a different chord, and refuse six notes, with B's messages.
2. One undo for the last assignment change on any key, including UNPIN ALL, backed by a short "recently replaced" list saved with the settings and the project.
3. EXPLORE FROM HERE in the TRY NEXT and LAST PLAYED menus.
4. TRY NEXT follows only played chords and EXPLORE FROM HERE, never the sketch cursor.

Worth adding to either prototype: open the key picker on the last played key, and start an audition only after the press has been held still, so dragging puts no notes on a recording. If B is kept instead: hide the BANK tab until SAVE TO BANK is first used, make no cards from plain assignment clicks or from a mere change of key strength, and add DELETE UNUSED.
