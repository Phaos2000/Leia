# Audit 3: play pad

1. BUG: non-US layouts: keys matched by scan code but caps drawn with US labels ("Z = C3 Q = C4"); AZERTY key marked Q plays nothing; QWERTZ Z/Y swapped; ; [ ] = carry other characters. Guide promises any keyboard language. include\QwertyKeys.h:9,44-53; include\PlayPadGui.h:100,159,163-164; docs\PC_CHORDS_GUIDE.md:113. Fix: label caps via current layout (MapVirtualKeyExW + ToUnicodeEx), redraw on WM_INPUTLANGCHANGE.
2. BUG: keyspanic=f10 can never work: F10 arrives as WM_SYSKEYDOWN, passed to Windows before the panic check; enters menu mode. QwertyKeys.h:66,177-179; tools\leia_app_win.cpp:1145. Fix: check panic keys before the Alt test, or drop f10.
3. CONFUSING: "behind" state looks almost like playing: one display line changes, caps stay bright; "KEYS COUNT ONLY IN FRONT" odd for an always-on-top window. PlayPadGui.h:148-149,166-170; leia_app_win.cpp:106; pad-behind-dark.png. Fix: dim caps when inactive; "ANOTHER WINDOW HAS THE KEYBOARD: CLICK THE PAD".
4. CONFUSING: tapping Alt alone (or F10) silently stops playing (hidden window menu swallows note keys until Esc/click). leia_app_win.cpp:105,1150,1367-1368. Fix: swallow WM_SYSKEYUP for Alt and F10; keep Alt+F4, Alt+Space.
5. ROUGH: laptops: octave only numpad -/+, default panic Pause. QwertyKeys.h:111,181-182; PlayPadGui.h:129-130. Fix: PageDown/PageUp for octave; Escape as default second panic key.
6. CONFUSING: same keys differ by window: after clicking the main window, black keys 2 3 5 6 7 play saved cells; on the pad Ctrl+Z plays C (Ctrl unchecked). leia_app_win.cpp:1761-1772,2211-2213; QwertyKeys.h:166-175. Fix: ignore note keys while Ctrl held; pass Ctrl+Z/Y to main UNDO/REDO.
7. ROUGH: pad has no STORE key and no mode/key/scale readout: constant window switching. PlayPadGui.h:127-130,146-161. Fix: STORE key (Insert or Space), readout "SMART C MAJOR".
8. ROUGH: pad opens on top of the main window's lower rows at first run (main opens at largest fitting size). leia_app_win.cpp:1203-1207; guide :40. Fix: open beside when no room below.
9. CONFUSING: velocity only changeable in the ini; "VELOCITY 100 SHIFT 127" looks like a control. PlayPadGui.h:158-161; guide :116. Fix: numpad * and / for velocity, or clickable readout.
10. NIT: latched chords keep sounding on focus loss (docs say every note ends); panic key does nothing with PLAY KEYS off. leia_app_win.cpp:1146,1350,1359; guide :115; DESIGN.md:408.
11. NIT: minimising the main window hides the pad (owned window), guide says minimise keeps chords running. leia_app_win.cpp:1212-1213,2377. Fix: unowned pad, or document.
12. NIT: octave 8 keys above 127 drawn normally but silent (QwertyKeys.h:138,170); comment says Up steps forward, code steps back (QwertyKeys.h:86-87 vs leia_app_win.cpp:1155); "Z = C3 Q = C4" repeats row captions; guide silent on keyboard ghosting.
Keep: physical-position matching with each key remembering its note; autorepeat guard; two keys holding one note counted; held notes end on focus loss.
