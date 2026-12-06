@echo off
rem Build and test Leia. Args: [source folder] [output folder] [notests]
rem Builds the 7 tests at /W4 /WX, then Leia.exe, runs the self-test with snapshots and the palette check.
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
set S=%~1
if "%S%"=="" set S=D:\000 software projects\MPK225 OpenKlave
set O=%~2
if "%O%"=="" (echo give an output folder & exit /b 1)
set SKIPTESTS=%~3
if exist "%O%" rmdir /s /q "%O%"
mkdir "%O%"
cd /d "%S%"
if "%SKIPTESTS%"=="notests" goto app
for %%T in (test_pc_chord_router test_strum_off_legacy test_strum_scheduler test_chords_gui test_smart_chord_map test_chord_families test_chord_engine test_chord_display test_qwerty_keys) do (
  cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude tests\%%T.cpp /Fe"%O%\%%T.exe" /Fo"%O%\\" >"%O%\%%T.build.txt" 2>&1 || (echo BUILD FAIL %%T & type "%O%\%%T.build.txt" & exit /b 1)
  "%O%\%%T.exe" >"%O%\%%T.run.txt" 2>&1 && (echo PASS %%T) || (echo RUN FAIL %%T & type "%O%\%%T.run.txt" & exit /b 1)
)
:app
rc /nologo /fo "%O%\app.res" tools\chords_gui\leia.rc || (echo RC FAIL & exit /b 1)
cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /Iinclude tools\leia_app_win.cpp /Fe"%O%\Leia.exe" /Fo"%O%\\" /link /SUBSYSTEM:WINDOWS "%O%\app.res" >"%O%\app.build.txt" 2>&1 || (echo APP BUILD FAIL & type "%O%\app.build.txt" & exit /b 1)
echo APP BUILT
mkdir "%O%\snap"
"%O%\Leia.exe" --selftest --no-ini --snapshot "%O%\snap" >"%O%\selftest.txt" 2>&1
echo SELFTEST EXIT %errorlevel%
powershell -NoProfile -Command "Get-Content '%O%\selftest.txt' -Tail 8"
node tools\chords_gui\check_palette.js "%O%\snap" >"%O%\palette.txt" 2>&1 && echo PALETTE OK || (echo PALETTE FAIL & type "%O%\palette.txt")
