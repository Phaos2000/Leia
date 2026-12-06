@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /EHsc /std:c++17 /O2 /Iinclude design\chords-gui\proposals\sketch-sequencer-preview.cpp /Fo:design\chords-gui\proposals\sketch-sequencer\preview.obj /Fe:design\chords-gui\proposals\sketch-sequencer\preview.exe
