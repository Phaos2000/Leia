# Audit 1: chord modes and display

1. CONFUSING: choosing a chord on an out-of-scale note (Range In key: C# plays C's list) stores it on C's scale degree, so C changes too; RESET NOTE on C# resets C. Log only says "C# now plays X". include\SmartChordMap.h:168-180, :456; include\PcChordRouter.h:1259; include\ChordsGuiModel.h:191; tools\leia_app_win.cpp:1972. Fix: log "C# and C now play X", or store per note; explain in guide.
2. CONFUSING: in FREE, RESET NOTE / RESET ALL help ("chosen note plays its default chord again" / "every note...") is wrong: they reset the shape for every key; RESET ALL also sets family to Major. ChordsGui.h:1011-1012; leia_app_win.cpp:1969; PcChordRouter.h:597-600. Fix: FREE-specific help ("FIRST SHAPE", "MAJOR, FIRST SHAPE").
3. CONFUSING: in OFF the display says "OFF: KEYS PASS THROUGH UNCHANGED" but tiles, list, RESET and pickers stay live showing SMART/FREE chords. ChordsGuiModel.h:42-68; ChordsGui.h:891-974 vs :1235-1238. Fix: dim tiles and list in OFF, disable chord controls.
4. ROUGH: guide tile legend (out-of-scale grey, home orange edge; PC_CHORDS_GUIDE.md:52) does not match window (dotted, ▲ after home note; ChordsGui.h:1158, :1161, :1307). Selected tile never dotted, so its outside mark only shows in the display. Fix: rewrite guide line.
5. ROUGH: WHITE = SCALE labels tiles by sounding note, not key pressed (A minor: C key plays A). SmartChordMap.h:334-360; PcChordRouter.h:354. Fix: say so in tile caption and guide.
6. ROUGH: when no voicing fits, the single note played instead appears only in the log, not in the Trail; KEEP LAST then pins the previous chord. PcChordRouter.h:454-463, :480, :493. Fix: display "ONE NOTE (NO VOICING FITS)", add to Trail or say it is skipped.
7. NIT: BASS help omits that with Rootless, BASS adds the root instead. ChordsGui.h:1023 vs PcChordRouter.h:466.
8. NIT: CHORD SELECT on pinned keys: SMART refuses with notice; FREE changes the shared shape silently. PcChordRouter.h:644 vs :651. Fix: same pinned notice in FREE.
9. NIT: hidden FIXED mode survives in settings words and log names. PcChordRouter.h:72; SmartChordDisplay.h:48; leia_app_win.cpp:4100. Fix: read "fixed" as smart, never write/log it.
10. NIT: guide does not say chosen chords follow a KEY change (stored by scale step). PcChordRouter.h:969.
11. NIT: chord held across a mode/key switch keeps old notes until release, unexplained. leia_app_win.cpp:647-660. Fix: guide line, or re-voice held chords.
Keep: raw notes released raw; held notes tracked separately for MIDI and PC keyboards; scale change keeps chosen chords and reports how many are not offered; list title explains borrowing; display spells out FUNCTION, YOUR CHOICE, OUTSIDE THE SCALE.
