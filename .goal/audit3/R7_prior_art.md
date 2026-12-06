# Reviewer 7: prior art (fable)

Findings:
1. JAZZ (85) is three levels deep (PresetMenu.h:21 caps lists at 24; :168-195 split into sub-type pop-outs). Apple HIG: never more than one submenu level.
2. Each list is six columns + margins (~366 px at 1X, PopupMenuGui.h:386); two = 731 px on a 720 canvas, so a cascade must flip or clamp (:435-440).
3. Leftward is forced by the right-edge anchor; fix is to stop cascading, not pick a side.
4. Sub-lists change size and height per group (:430); nothing stays put.
5. Counts and ">" arrows on 19 rows are noise.

Prior art: Yamaha Montage/MODX Category Search (category filters beside one list, bank as a filter); Korg Triton select-by-category (tabs + list in one dialog); Elektron sound browser (one flat list + sort/tag side menu); Scaler 2 (selectors over one list, audition); Miller columns (NeXT/Finder); Renoise docked browser. Common pattern: category selector and one scrolling list side by side in a fixed frame, never a cascade.

Redesign: fixed two-pane browser in today's footprint (cols 6-11 under PRESET+MENU). Top: NAME (cols 6-9) + SAVE (10-11); UNDO (6-8) + DELETE (9-11); dim labels GROUPS / PRESETS IN <group>; groups cols 6-7, presets cols 8-11, 21 rows each. JAZZ scrolls with sub-types as dim heading rows; ETHIOPIAN one row, frame unchanged. Hover/click group fills right pane; click preset loads and closes. Wheel scrolls right pane / steps groups. Keys: Up/Down, Right/Enter into presets, Left back, Enter load, Esc, PgUp/PgDn, Home/End; opens on current group. Optional load-on-move with Esc restore.

Costs: preset names 232 px (~38 chars, cut with full name in HINT); group names 114 px, counts dropped; presetPopup needs scroll + second pane; split logic becomes headings; tests change; type-ahead conflicts with NAME; 1.5X may need scroll on groups. Keep: six-column footprint, 19 px pitch, lamps along path, action wording, wheel on PRESET box, USER above BUILT-IN.

Sources: Apple HIG Menus; Yamaha Montage M and MODX manuals; Korg Triton Le / Rack guides; Elektron Analog Rytm manual; Sound On Sound Scaler 2 review; Wikipedia Miller columns; Renoise Disk Browser tutorial.
