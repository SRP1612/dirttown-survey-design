@echo off
rem Builds survey_design.dll with MSVC (Visual Studio 2022+, "Desktop development with C++").
rem   build.bat both      rebuild the regular plugin and standalone DLL without installing
rem   build.bat           build into mod\build\survey_design.dll
rem   build.bat install   also copy mod.toml + the DLL into the game's mods\survey_design\
rem   build.bat standalone  build a separate self-contained Windows DLL, never install
rem   build.bat complete    link S&D into the full loader, never install
rem   build.bat probe     separate experimental build, never installs
setlocal enabledelayedexpansion
if /i not "%~1"=="both" goto build
call "%~f0"
if errorlevel 1 exit /b 1
call "%~f0" standalone
exit /b %errorlevel%

:build
set LOADER=%~dp0vendor
set GAME=C:\Program Files (x86)\Steam\steamapps\common\Dirt Town
call "%LOADER%\tools\vsenv.bat" || exit /b 1
cd /d "%~dp0"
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
set IMGUI=%LOADER%\third_party\imgui-1.92.9-docking
set FLAGS=/nologo /bigobj /O2 /MT /EHa /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /I"%LOADER%\sdk" /I"%IMGUI%" /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
rem Dear ImGui, the game's version (we draw in the game's own context); built once
if not exist build\imgui\imgui_widgets.obj (
  cl %FLAGS% /W1 /c /Fobuild\imgui\ "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" || (echo BUILD FAILED & exit /b 1)
)
set "REV=unknown"
for /f %%i in ('git rev-parse --short HEAD 2^>nul') do set "REV=%%i"
git diff --quiet HEAD -- src mod.toml standalone vendor >nul 2>&1
if errorlevel 1 set "REV=%REV%-dirty"
set "OUT=build"
set "PROBE_FLAG="
if /i "%1"=="probe" (
  set "OUT=build\probe"
  if not exist build\probe mkdir build\probe
  set "PROBE_FLAG=/DSURVEY_DEPTH_PROBE"
)
if /i "%1"=="complete" (
  python -I complete\prepare.py || exit /b 1
  cl %FLAGS% /DSURVEY_STANDALONE /DSURVEY_COMMIT=\"%REV%\" /W3 /c /Fobuild\complete\build\v4\survey_design.obj src\survey_design.cpp || exit /b 1
  call build\complete\build.bat || exit /b 1
  exit /b 0
)
if /i "%1"=="standalone" (
  if not exist build\standalone mkdir build\standalone
  python -I standalone\settings.py || exit /b 1
  rc /nologo /I build\standalone /fo build\standalone\version.res standalone\version.rc || exit /b 1
  ml64 /nologo /c /Fobuild\standalone\events.obj standalone\events.asm || exit /b 1
  cl %FLAGS% /DSURVEY_STANDALONE /DSURVEY_COMMIT=\"%REV%\" /Ibuild\standalone /W3 /Fobuild\standalone\ src\survey_design.cpp standalone\runtime.cpp standalone\mod_config.cpp standalone\proxy.cpp /LD /Fe:build\standalone\version.dll build\standalone\version.res build\standalone\events.obj build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link /DEF:standalone\version.def user32.lib shell32.lib ole32.lib || exit /b 1
  echo built build\standalone\version.dll
  exit /b 0
)
cl %FLAGS% %PROBE_FLAG% /DSURVEY_COMMIT=\"%REV%\" /W3 /Fo%OUT%\ src\survey_design.cpp /LD /Fe:%OUT%\survey_design.dll build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link user32.lib shell32.lib ole32.lib
if errorlevel 1 (echo BUILD FAILED & exit /b 1)
echo built %OUT%\survey_design.dll
if /i "%1"=="install" (
  if not exist "%GAME%\mods\survey_design" mkdir "%GAME%\mods\survey_design"
  copy /y mod.toml "%GAME%\mods\survey_design\" >nul || (echo INSTALL FAILED: is the game running? & exit /b 1)
  copy /y build\survey_design.dll "%GAME%\mods\survey_design\" >nul || (echo INSTALL FAILED: is the game running? & exit /b 1)
  echo installed into "%GAME%\mods\survey_design"
)
