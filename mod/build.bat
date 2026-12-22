@echo off
rem Builds survey_design.dll with MSVC (Visual Studio 2022+, "Desktop development with C++").
rem   build.bat all       build all three editions in one invocation
rem   build.bat both      rebuild the regular plugin and standalone DLL without installing
rem   build.bat           build into mod\build\survey_design.dll
rem   build.bat install   also copy mod.toml + the DLL into the game's mods\survey_design\
rem   build.bat standalone  build a separate self-contained Windows DLL, never install
rem   build.bat complete    link S&D into the full loader, never install
rem   build.bat probe     separate experimental build, never installs
setlocal enabledelayedexpansion
set LOADER=%~dp0vendor
set GAME=C:\Program Files (x86)\Steam\steamapps\common\Dirt Town
call "%LOADER%\tools\vsenv.bat" || exit /b 1
cd /d "%~dp0"
python -I locales.py || exit /b 1
if not exist build\imgui mkdir build\imgui
set "SDK_BIN=%ProgramFiles(x86)%\Windows Kits\10\bin"
rem Recompile both shaders on every build. cmd's dir cannot expand a wildcard in a parent directory.
(
  set "DXC="
  for /f "delims=" %%d in ('dir /b /ad /o-n "%SDK_BIN%\10.*" 2^>nul') do if not defined DXC if exist "%SDK_BIN%\%%d\x64\dxc.exe" set "DXC=%SDK_BIN%\%%d\x64\dxc.exe"
  if not defined DXC (echo BUILD FAILED: dxc.exe not found in Windows SDK & exit /b 1)
  "!DXC!" -T vs_6_0 -E world_vs -Vn world_vs -Fh build\world_vs.h src\world_depth.hlsl >nul || (echo BUILD FAILED: world_vs shader & exit /b 1)
  "!DXC!" -T ps_6_0 -E world_fs -Vn world_fs -Fh build\world_fs.h src\world_depth.hlsl >nul || (echo BUILD FAILED: world_fs shader & exit /b 1)
)
set "REV=unknown"
for /f %%i in ('git rev-parse --short HEAD 2^>nul') do set "REV=%%i"
git diff --quiet HEAD -- src mod.toml standalone vendor >nul 2>&1
if errorlevel 1 set "REV=%REV%-dirty"
python -I native_build.py "%~1" "%REV%" || exit /b 1
if /i "%1"=="install" (
  if not exist "%GAME%\mods\survey_design" mkdir "%GAME%\mods\survey_design"
  copy /y mod.toml "%GAME%\mods\survey_design\" >nul || (echo INSTALL FAILED: is the game running? & exit /b 1)
  copy /y build\survey_design.dll "%GAME%\mods\survey_design\" >nul || (echo INSTALL FAILED: is the game running? & exit /b 1)
  echo installed into "%GAME%\mods\survey_design"
)
