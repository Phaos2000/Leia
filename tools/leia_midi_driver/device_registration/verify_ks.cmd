@echo off
setlocal
if "%~1"=="" exit /b 2
set "OUT=%~1"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build"
if not exist "%OUT%" mkdir "%OUT%"
call "%VCVARS%\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%~dp0ks_inventory.cpp" /Fo"%OUT%\ks64.obj" /Fe"%OUT%\ks64.exe"
if errorlevel 1 exit /b 1
call "%VCVARS%\vcvars32.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /W4 /WX /O2 /MT "%~dp0ks_inventory.cpp" /Fo"%OUT%\ks32.obj" /Fe"%OUT%\ks32.exe"
if errorlevel 1 exit /b 1
"%OUT%\ks64.exe" > "%OUT%\ks64.txt"
if errorlevel 1 exit /b 1
"%OUT%\ks32.exe" > "%OUT%\ks32.txt"
if errorlevel 1 exit /b 1
fc /b "%OUT%\ks64.txt" "%OUT%\ks32.txt"
if errorlevel 1 exit /b 1
echo KS discovery architecture comparison passed
exit /b 0
