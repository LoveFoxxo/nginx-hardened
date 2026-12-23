@echo off
rem P0 baseline: configure and build the real nginx executable target (MSVC/NMake, Release).
call "T:\sys\VisualStudio\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

set SRC=Z:\resource\nginx-hardened
set BLD=Z:\resource\nginx-hardened\build-nginx

"T:\boot\CMake\bin\cmake.exe" -S %SRC% -B %BLD% -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1
"T:\boot\CMake\bin\cmake.exe" --build %BLD%
if errorlevel 1 exit /b 1
echo BUILD_OK
