@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "D:\000 software projects\MPK225 OpenKlave"
set B=%~dp0build
rc /nologo /fo "%B%\mpk225-chords.res" tools\chords_gui\mpk225-chords.rc || exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude tools\mpk225_chords_app_win.cpp /Fo"%B%\\" /Fe"%B%\MPK225-Chords.exe" /link /SUBSYSTEM:WINDOWS "%B%\mpk225-chords.res" >"%B%\cl_app.txt" || (type "%B%\cl_app.txt" & exit /b 2)
for %%T in (test_chords_gui test_pc_chord_router test_midi_clock_follower test_voicing_styles test_voicing_planner test_chord_engine test_chord_families test_smart_chord_map test_smart_harmony test_chord_display test_smart_display test_embedded_smart test_harmony_to_midi test_voiced_playback) do (
  cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /Iinclude tests\%%T.cpp /Fo"%B%\\" /Fe"%B%\%%T.exe" >"%B%\cl_%%T.txt" || (type "%B%\cl_%%T.txt" & echo BUILD FAIL %%T & exit /b 3)
)
echo BUILD OK
for %%T in (test_pc_chord_router test_strum_off_legacy test_strum_scheduler test_midi_clock_follower test_voicing_styles test_voicing_planner test_chord_engine test_chord_families test_smart_chord_map test_smart_harmony test_chord_display test_smart_display test_embedded_smart test_harmony_to_midi test_voiced_playback) do (
  "%B%\%%T.exe" >"%B%\out_%%T.txt" 2>&1 && echo PASS %%T || (type "%B%\out_%%T.txt" & echo FAIL %%T)
)
