@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
echo 1 ICON "..\\brand\\upcast.ico" > setup.rc
rc /nologo /fo setup.res setup.rc || exit /b 1
cl /nologo /std:c++17 /utf-8 /EHsc /MT /O2 /Fo:setup.obj /Fe:setup-stub.exe setup.cpp setup.res /link /SUBSYSTEM:WINDOWS
