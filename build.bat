@echo off
rem Builds View3D.wlx64 (x64, with STEP via static OpenCascade from vcpkg) and View3D.wlx (x86, STL+3MF only) into bin\Release
setlocal
set VS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build
set OCC=E:\vcpkg\installed\x64-windows-static
if not exist bin\Release mkdir bin\Release
if not exist obj\x64 mkdir obj\x64
call "%VS%\vcvarsall.bat" x64 >nul || exit /b 1
set OCCLIBS=
for %%f in ("%OCC%\lib\TK*.lib") do (
  if /I not "%%~nxf"=="TKOpenGl.lib" if /I not "%%~nxf"=="TKV3d.lib" if /I not "%%~nxf"=="TKMeshVS.lib" call set OCCLIBS=%%OCCLIBS%% "%%f"
)
cl /nologo /O2 /MT /EHsc /std:c++17 /W3 /LD /DWITH_STEP /I"%OCC%\include\opencascade" /Fo:obj\x64\ src\view3d.cpp src\step_occt.cpp /link /DEF:src\view3d.def /IMPLIB:obj\x64.lib /OUT:bin\Release\View3D.wlx64 %OCCLIBS% opengl32.lib user32.lib gdi32.lib advapi32.lib ws2_32.lib shell32.lib || exit /b 1
call "%VS%\vcvarsall.bat" x86 >nul || exit /b 1
cl /nologo /O2 /MT /EHsc /std:c++17 /W3 /LD /Fo:obj\x86_ src\view3d.cpp /link /DEF:src\view3d.def /IMPLIB:obj\x86.lib /OUT:bin\Release\View3D.wlx opengl32.lib user32.lib gdi32.lib || exit /b 1
echo OK
