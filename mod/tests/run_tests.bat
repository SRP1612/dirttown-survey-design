@echo off
rem Builds and runs the standalone header tests (no game needed): run_tests.bat
call "%~dp0..\..\..\DirtTownModLoader-3.0.0\tools\vsenv.bat" >nul 2>&1
cd /d "%~dp0"
if not exist build mkdir build
for %%t in (*_test.cpp) do (
  cl /nologo /std:c++20 /EHsc /O2 /Fe:build\%%~nt.exe /Fo:build\ %%t >nul || (echo BUILD FAILED: %%t & exit /b 1)
  echo == %%~nt
  build\%%~nt.exe || (echo FAILED: %%t & exit /b 1)
)
