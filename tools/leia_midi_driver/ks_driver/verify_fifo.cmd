@echo off
setlocal
if "%~1"=="" exit /b 2
set "OUT=%~1"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build"
if not exist "%OUT%" mkdir "%OUT%"
call "%VCVARS%\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%~dp0test_fifo.cpp" /Fo"%OUT%\fifo64.obj" /Fe"%OUT%\fifo64.exe"
if errorlevel 1 exit /b 1
"%OUT%\fifo64.exe"
if errorlevel 1 exit /b 1
call "%VCVARS%\vcvars32.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%~dp0test_fifo.cpp" /Fo"%OUT%\fifo32.obj" /Fe"%OUT%\fifo32.exe"
if errorlevel 1 exit /b 1
"%OUT%\fifo32.exe"
if errorlevel 1 exit /b 1
echo FIFO TESTS PASSED
exit /b 0
