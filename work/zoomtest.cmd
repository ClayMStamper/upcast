@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
rc /nologo /fo work\icon.res work\icon.rc || exit /b 1
cl /nologo /std:c++17 /utf-8 /EHsc /MT /O2 /Fo:work\check.obj /Fe:work\check.exe work\zoomcheck.cpp work\icon.res gdi32.lib /link /SUBSYSTEM:CONSOLE


