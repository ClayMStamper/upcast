@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvars64.bat" >nul
rc /nologo /fo work\icon.res work\icon.rc || exit /b 1
cl /nologo /std:c++17 /D_SILENCE_EXPERIMENTAL_COROUTINE_DEPRECATION_WARNINGS /utf-8 /EHsc /MT /O2 /Fo:work\check.obj /Fe:work\check.exe work\zoomcheck.cpp work\icon.res gdi32.lib /link /SUBSYSTEM:CONSOLE


