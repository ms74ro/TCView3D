@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
cl /nologo /O1 /MT tests\harness.cpp /Fo:obj\ /Fe:obj\harness.exe user32.lib gdi32.lib
