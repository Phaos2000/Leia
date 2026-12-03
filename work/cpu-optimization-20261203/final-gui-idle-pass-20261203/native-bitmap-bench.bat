@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++17 /DNOMINMAX /Zc:__cplusplus /DWIN32=1 /D_WINDOWS /EHsc /O2 /MD /DNDEBUG /DRELEASE=1 /DVSTGUI_ENABLE_DEPRECATED_METHODS=1 /Iinclude /I"work\vst3-stage01\vst3sdk\vstgui4" "%~dp0native-bitmap-bench.cpp" /Fo"%~dp0native-bitmap-bench.obj" /Fe"%~dp0native-bitmap-bench.exe" /link /LIBPATH:"work\cpu-optimization-20261203\build\lib\Release" vstgui.lib kernel32.lib user32.lib gdi32.lib winspool.lib shell32.lib ole32.lib oleaut32.lib uuid.lib comdlg32.lib advapi32.lib d2d1.lib windowscodecs.lib dwrite.lib msimg32.lib shlwapi.lib imm32.lib
if errorlevel 1 exit /b 1
"%~dp0native-bitmap-bench.exe"
