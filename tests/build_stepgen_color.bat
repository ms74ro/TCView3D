@echo off
set OCC=E:\vcpkg\installed\x64-windows-static
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
set OCCLIBS=
for %%f in ("%OCC%\lib\TK*.lib") do (
  if /I not "%%~nxf"=="TKOpenGl.lib" if /I not "%%~nxf"=="TKV3d.lib" if /I not "%%~nxf"=="TKMeshVS.lib" call set OCCLIBS=%%OCCLIBS%% "%%f"
)
cl /nologo /O1 /MT /EHsc /std:c++17 /I"%OCC%\include\opencascade" tests\step_gen_color.cpp /Fo:obj\ /Fe:obj\step_gen_color.exe /link %OCCLIBS% user32.lib advapi32.lib ws2_32.lib gdi32.lib shell32.lib
