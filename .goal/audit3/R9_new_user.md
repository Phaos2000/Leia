# Reviewer 9: new user's first five minutes (fable)

Findings:
- F1 Every built-in has a plain-language `description` (BuiltinPresets.h:11-16) but nothing displays it; what a preset holds is only in the guide (PC_CHORDS_GUIDE.md:54).
- F2 First four rows least useful to a newcomer; UNDO/SAVE/DELETE dead on first open (PopupMenuGui.h:411-415).
- F3 NAME: TYPE ONE is a Button with no caret; typing works only while that row is lit (leia_app_win.cpp:2000), else letters silently swallowed (:2050).
- F4 NAME row is invisibly the SAVE/DELETE target; loading a built-in sets presetName (:951,969) so SAVE writes a user copy that shadows the built-in (PresetMenu.h:118-119).
- F5 Guide says SAVE offers With KEY / Without KEY; the drop-down SAVE goes straight to savePressed(saveWithKeyDefault()) (:2554); Without KEY unreachable (old C_SAVE off canvas, ChordsGui.h:1048).
- F6 Vocabulary: PRESET: NONE reads as broken; USER (0) developer-speak; PRESETS/USER/BUILT-IN = three headings for two things; JAZZ 85 is split into a third level (PresetMenu.h:21,168-195).
- F7 One-line hint only (ChordsGui.h:1170); wheel loads at once (:2582).

Redesign: one fixed full-width panel under the title bar, three panes: groups (cols 0-2, MY PRESETS first, no counts) | names of open group (cols 3-7, scrolling, scale sub-headings as dim rules, count in header) | details (cols 8-11: name, description wrapped, LOAD, BACK TO, real edit box SAVE YOUR CHORDS AS, SAVE/REPLACE, KEEP KEY tick, DELETE only for a highlighted user row). Title box PRESET: YOUR OWN. Keys: Up/Down in pane, Left/Right/Tab change pane, letters jump unless edit box focused, Enter loads and keeps open, Esc closes; wheel scrolls, never loads.

Costs: covers chord tiles while open; needs text wrap and a focus model; rewrite presetPopup and self-tests. Keep: lamps, group order, REPLACE/CONFIRM DELETE, UNDO (shown only when live), 32-char names. Fix guide F5 regardless.
