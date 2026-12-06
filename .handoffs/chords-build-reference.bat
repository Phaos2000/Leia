@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "D:\000 software projects\MPK225 OpenKlave"
set B=%~dp0build
rc /nologo /fo "%B%\mpk225-chords.res" tools\chords_gui\mpk225-chords.rc || exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude tools\mpk225_chords_app_win.cpp /Fo"%B%\\" /Fe"%B%\MPK225-Chords.exe" /link /SUBSYSTEM:WINDOWS "%B%\mpk225-chords.res" || exit /b 2
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /Iinclude tests\test_chords_gui.cpp /Fo"%B%\\" /Fe"%B%\test_chords_gui.exe" || exit /b 3
echo BUILD OK
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /Iinclude tests\test_pc_chord_router.cpp /Fo"%B%\\" /Fe"%B%\test_pc_chord_router.exe" || exit /b 4
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /Iinclude tests\test_strum_off_legacy.cpp /Fo"%B%\\" /Fe"%B%\test_strum_off_legacy.exe" || exit /b 4
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /Iinclude tests\test_strum_scheduler.cpp /Fo"%B%\\" /Fe"%B%\test_strum_scheduler.exe" || exit /b 4
echo ROUTER BUILD OK
