@echo off
rem Build and run the nginx-NOZ standalone gtest suites and benchmark.
rem Requires MSVC (vcvars64) and the prebuilt gtest under T:/.
call "T:\sys\VisualStudio\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

set SRC=Z:\resource\nginx-hardened\tests\noz
set BLD=Z:\resource\nginx-hardened\tests\noz\build

"T:\boot\CMake\bin\cmake.exe" -S %SRC% -B %BLD% -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1
"T:\boot\CMake\bin\cmake.exe" --build %BLD%
if errorlevel 1 exit /b 1
ctest --test-dir %BLD% --output-on-failure
if errorlevel 1 exit /b 1
%BLD%\noz_bench.exe
