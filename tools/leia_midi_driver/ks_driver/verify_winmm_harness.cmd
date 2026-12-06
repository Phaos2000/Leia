@echo off
setlocal
if "%~1"=="" exit /b 2
set "OUT=%~1"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build"
if not exist "%OUT%" mkdir "%OUT%"
powershell -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; foreach($n in 'port_probe','winmm_roundtrip'){ $src=Get-Content -Raw -LiteralPath ('%~dp0..\device_registration\'+$n+'.cpp'); if(!$src.Contains('L'+[char]34+'Leia'+[char]34)){throw 'Legacy test changed: review exact name substitution'}; $src=$src.Replace('L'+[char]34+'Leia'+[char]34,'L'+[char]34+'Leia MIDI'+[char]34); [IO.File]::WriteAllText((Join-Path '%OUT%' ($n+'.cpp')),$src) }"
if errorlevel 1 exit /b 1
call "%VCVARS%\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%OUT%\port_probe.cpp" /Fo"%OUT%\probe64.obj" /Fe"%OUT%\probe64.exe"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%OUT%\winmm_roundtrip.cpp" /Fo"%OUT%\roundtrip64.obj" /Fe"%OUT%\roundtrip64.exe"
if errorlevel 1 exit /b 1
call "%VCVARS%\vcvars32.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%OUT%\port_probe.cpp" /Fo"%OUT%\probe32.obj" /Fe"%OUT%\probe32.exe"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%OUT%\winmm_roundtrip.cpp" /Fo"%OUT%\roundtrip32.obj" /Fe"%OUT%\roundtrip32.exe"
if errorlevel 1 exit /b 1
"%OUT%\probe64.exe" --self-test
if errorlevel 1 exit /b 1
"%OUT%\probe32.exe" --self-test
if errorlevel 1 exit /b 1
"%OUT%\roundtrip64.exe" --self-test
if errorlevel 1 exit /b 1
"%OUT%\roundtrip32.exe" --self-test
if errorlevel 1 exit /b 1
echo KS WinMM harness self-tests passed; no MIDI sent
exit /b 0
