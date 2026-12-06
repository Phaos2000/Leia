@echo off
setlocal
if "%~2"=="" exit /b 2
set "WDK=%~1\c"
set "OUT=%~2"
set "SDK=C:\Program Files (x86)\Windows Kits\10"
set "VER=10.0.26100.0"
set "INC=%WDK%\Include\%VER%"
set "LIBK=%WDK%\Lib\%VER%\km\x64"
set "INFVERIF=%WDK%\tools\%VER%\x64\infverif.exe"
if not exist "%INC%\km\portcls.h" (echo Missing WDK & exit /b 3)
if not exist "%LIBK%\portcls.lib" (echo Missing WDK libs & exit /b 3)
if not exist "%INFVERIF%" (echo Missing INF verifier & exit /b 3)
if not exist "%OUT%" mkdir "%OUT%"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /c /std:c++17 /kernel /GR- /EHs-c- /Zl /Zp8 /GS /W4 /WX /O2 /Zi /Fd"%OUT%\compile.pdb" /D_AMD64_ /DAMD64 /DWINVER=0x0A00 /D_WIN32_WINNT=0x0A00 /DNTDDI_VERSION=0x0A000008 /I"%INC%\km" /I"%INC%\shared" /I"%SDK%\Include\%VER%\shared" "%~dp0leia_ks.cpp" /Fo"%OUT%\leia_ks.obj"
if errorlevel 1 exit /b 1
link /nologo /driver /subsystem:native,10.00 /osversion:10.00 /machine:x64 /entry:GsDriverEntry /nodefaultlib /dynamicbase /nxcompat /integritycheck /opt:ref /opt:icf /debug:full /pdb:"%OUT%\LeiaMidiKs.pdb" /out:"%OUT%\LeiaMidiKs.sys" "%OUT%\leia_ks.obj" "%LIBK%\bufferoverflowfastfailk.lib" "%LIBK%\ntoskrnl.lib" "%LIBK%\portcls.lib" "%LIBK%\ksguid.lib" "%LIBK%\hal.lib"
if errorlevel 1 exit /b 1
dumpbin /headers /imports "%OUT%\LeiaMidiKs.sys" > "%OUT%\binary_audit.txt"
if errorlevel 1 exit /b 1
copy /b /y "%~dp0LeiaMidiKs.inf" "%OUT%\LeiaMidiKs.inf" >nul
if errorlevel 1 exit /b 1
"%INFVERIF%" /w /v "%OUT%\LeiaMidiKs.inf" > "%OUT%\inf_audit.txt" 2>&1
if errorlevel 1 (type "%OUT%\inf_audit.txt" & exit /b 1)
type "%OUT%\inf_audit.txt"
echo BUILD ONLY: unsigned, not approved for installation
exit /b 0
