@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.."
cl /nologo /std:c++17 /D_SILENCE_EXPERIMENTAL_COROUTINE_DEPRECATION_WARNINGS /utf-8 /EHsc /MT /O2 /Fo:tests\helpercheck.obj /Fe:helpercheck.exe tests\helpercheck.cpp icon.res gdi32.lib /link /SUBSYSTEM:CONSOLE
