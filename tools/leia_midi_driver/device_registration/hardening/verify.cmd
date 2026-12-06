@echo off
setlocal
set "SRC=%~dp0"
set "OUT=%~1"
if "%OUT%"=="" exit /b 2
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build"
if not exist "%OUT%\x64" mkdir "%OUT%\x64"
if not exist "%OUT%\x86" mkdir "%OUT%\x86"
if not exist "%OUT%\payload\x64" mkdir "%OUT%\payload\x64"
if not exist "%OUT%\payload\x86" mkdir "%OUT%\payload\x86"
powershell.exe -NoProfile -File "%SRC%generate.ps1"
if errorlevel 1 exit /b 1
set "CFLAGS=/nologo /std:c++17 /EHsc /O2 /W4 /WX /MT"
call "%VCVARS%\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl %CFLAGS% /LD /DLEIA_TEST_BUILD "%SRC%leia_midi_driver.cpp" /Fo"%OUT%\x64\testdriver.obj" /Fe"%OUT%\test64.drv" /link /DEF:"%SRC%test.def" /IMPLIB:"%OUT%\x64\testdriver.lib"
if errorlevel 1 exit /b 1
cl %CFLAGS% /LD "%SRC%leia_midi_driver.cpp" /Fo"%OUT%\x64\release.obj" /Fe"%OUT%\payload\x64\leia-midi-vm.drv" /link /DEF:"%SRC%production.def" /IMPLIB:"%OUT%\x64\release.lib"
if errorlevel 1 exit /b 1
cl %CFLAGS% "%SRC%test_leia_midi_driver.cpp" /Fo"%OUT%\x64\tests.obj" /Fe"%OUT%\test64.exe" /link user32.lib winmm.lib advapi32.lib
if errorlevel 1 exit /b 1
call "%VCVARS%\vcvars32.bat" >nul
if errorlevel 1 exit /b 1
cl %CFLAGS% /LD /DLEIA_TEST_BUILD "%SRC%leia_midi_driver.cpp" /Fo"%OUT%\x86\testdriver.obj" /Fe"%OUT%\test32.drv" /link /DEF:"%SRC%test.def" /IMPLIB:"%OUT%\x86\testdriver.lib"
if errorlevel 1 exit /b 1
cl %CFLAGS% /LD "%SRC%leia_midi_driver.cpp" /Fo"%OUT%\x86\release.obj" /Fe"%OUT%\payload\x86\leia-midi-vm.drv" /link /DEF:"%SRC%production.def" /IMPLIB:"%OUT%\x86\release.lib"
if errorlevel 1 exit /b 1
cl %CFLAGS% "%SRC%test_leia_midi_driver.cpp" /Fo"%OUT%\x86\tests.obj" /Fe"%OUT%\test32.exe" /link user32.lib winmm.lib advapi32.lib
if errorlevel 1 exit /b 1
"%OUT%\test64.exe" --dll "%OUT%\test64.drv" --child-exe "%OUT%\test32.exe" --child-dll "%OUT%\test32.drv"
if errorlevel 1 exit /b 1
"%OUT%\test32.exe" --dll "%OUT%\test32.drv" --child-exe "%OUT%\test64.exe" --child-dll "%OUT%\test64.drv"
if errorlevel 1 exit /b 1
dumpbin /nologo /exports "%OUT%\payload\x64\leia-midi-vm.drv" > "%OUT%\x64\exports.txt"
if errorlevel 1 exit /b 1
dumpbin /nologo /exports "%OUT%\payload\x86\leia-midi-vm.drv" > "%OUT%\x86\exports.txt"
if errorlevel 1 exit /b 1
findstr /i LeiaTestSetNamespace "%OUT%\x64\exports.txt" "%OUT%\x86\exports.txt" >nul
if not errorlevel 1 exit /b 1
echo HARDENED OFFLINE CHECKS PASSED
exit /b 0
