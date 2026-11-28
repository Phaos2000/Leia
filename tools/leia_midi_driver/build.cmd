@echo off
rem Builds the Leia WinMM user-mode MIDI driver:
rem   leiamidi64.drv  (64-bit, for 64-bit programs, goes to System32 when installed)
rem   leiamidi32.drv  (32-bit, for 32-bit programs, goes to SysWOW64 when installed)
rem Usage: build.cmd [output folder]
rem The default output folder is %TEMP%\leia_midi_driver_build. Nothing is installed.
setlocal
set "SRC=%~dp0"
set "OUT=%~1"
if "%OUT%"=="" set "OUT=%TEMP%\leia_midi_driver_build"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build"
if not exist "%OUT%\x64" mkdir "%OUT%\x64"
if not exist "%OUT%\x86" mkdir "%OUT%\x86"

set "CFLAGS=/nologo /std:c++17 /EHsc /O2 /W4 /WX /MT /LD"
set "LFLAGS=/link /DEF:"%SRC%leia_midi_driver.def" winmm.lib advapi32.lib"

cmd /c ""%VCVARS%\vcvars64.bat" >nul && cl %CFLAGS% "%SRC%leia_midi_driver.cpp" /Fo"%OUT%\x64\\" /Fe"%OUT%\leiamidi64.drv" %LFLAGS% /IMPLIB:"%OUT%\x64\leiamidi64.lib""
if errorlevel 1 (echo 64-bit build failed & exit /b 1)

cmd /c ""%VCVARS%\vcvars32.bat" >nul && cl %CFLAGS% "%SRC%leia_midi_driver.cpp" /Fo"%OUT%\x86\\" /Fe"%OUT%\leiamidi32.drv" %LFLAGS% /IMPLIB:"%OUT%\x86\leiamidi32.lib""
if errorlevel 1 (echo 32-bit build failed & exit /b 1)

echo Built "%OUT%\leiamidi64.drv" and "%OUT%\leiamidi32.drv"
exit /b 0
