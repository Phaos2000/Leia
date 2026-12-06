@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "D:\000 software projects\MPK225 OpenKlave"
set B=%~dp0build
for %%T in (%*) do (
  cl /nologo /std:c++17 /EHsc /O2 /W4 /WX /Iinclude tests\%%T.cpp /Fo"%B%\\" /Fe"%B%\%%T.exe" >"%B%\cl_%%T.txt" || (type "%B%\cl_%%T.txt" & echo BUILD FAIL %%T)
  "%B%\%%T.exe" >"%B%\out_%%T.txt" 2>&1 && echo PASS %%T || (type "%B%\out_%%T.txt" & echo FAIL %%T)
)
