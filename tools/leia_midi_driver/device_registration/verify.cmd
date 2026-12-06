@echo off
setlocal
set "ROOT=%~dp0..\..\.."
set "SRC=%~dp0"
set "OUT=%~1"
if "%OUT%"=="" exit /b 2
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build"
if not exist "%OUT%" mkdir "%OUT%"
call "%SRC%..\build.cmd" "%OUT%\baseline"
if errorlevel 1 exit /b 1
call "%VCVARS%\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%SRC%preflight.cpp" /Fo"%OUT%\preflight.obj" /Fe"%OUT%\leia_preflight.exe"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT /DLEIA_PREFLIGHT_LIBRARY "%SRC%preflight.cpp" "%SRC%vm_registration.cpp" /Fo"%OUT%\\" /Fe"%OUT%\leia_vm_registration.exe"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%SRC%port_probe.cpp" /Fo"%OUT%\probe64.obj" /Fe"%OUT%\probe64.exe"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%SRC%winmm_roundtrip.cpp" /Fo"%OUT%\roundtrip64.obj" /Fe"%OUT%\roundtrip64.exe"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%ROOT%\tests\test_leia_midi_driver.cpp" /Fo"%OUT%\test64.obj" /Fe"%OUT%\test64.exe" /link user32.lib winmm.lib
if errorlevel 1 exit /b 1
call "%VCVARS%\vcvars32.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%ROOT%\tests\test_leia_midi_driver.cpp" /Fo"%OUT%\test32.obj" /Fe"%OUT%\test32.exe" /link user32.lib winmm.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%SRC%port_probe.cpp" /Fo"%OUT%\probe32.obj" /Fe"%OUT%\probe32.exe"
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%SRC%winmm_roundtrip.cpp" /Fo"%OUT%\roundtrip32.obj" /Fe"%OUT%\roundtrip32.exe"
if errorlevel 1 exit /b 1
"%OUT%\roundtrip64.exe" --self-test
if errorlevel 1 exit /b 1
"%OUT%\roundtrip32.exe" --self-test
if errorlevel 1 exit /b 1
"%OUT%\leia_vm_registration.exe" --describe
if errorlevel 1 exit /b 1
"%OUT%\leia_vm_registration.exe" --register-vm
if not "%ERRORLEVEL%"=="6" exit /b 1
"%OUT%\probe64.exe" --self-test
if errorlevel 1 exit /b 1
"%OUT%\probe32.exe" --self-test
if errorlevel 1 exit /b 1
"%OUT%\leia_preflight.exe" --self-test
if errorlevel 1 exit /b 1
"%OUT%\test64.exe" --dll "%OUT%\baseline\leiamidi64.drv" --child-exe "%OUT%\test32.exe" --child-dll "%OUT%\baseline\leiamidi32.drv"
if errorlevel 1 exit /b 1
"%OUT%\test32.exe" --dll "%OUT%\baseline\leiamidi32.drv" --child-exe "%OUT%\test64.exe" --child-dll "%OUT%\baseline\leiamidi64.drv"
if errorlevel 1 exit /b 1
if not exist "%OUT%\payload\x64" mkdir "%OUT%\payload\x64"
if not exist "%OUT%\payload\x86" mkdir "%OUT%\payload\x86"
copy /b /y "%OUT%\baseline\leiamidi64.drv" "%OUT%\payload\x64\leia-midi-vm.drv" >nul
if errorlevel 1 exit /b 1
copy /b /y "%OUT%\baseline\leiamidi32.drv" "%OUT%\payload\x86\leia-midi-vm.drv" >nul
if errorlevel 1 exit /b 1
echo ALL OFFLINE CHECKS PASSED
exit /b 0
