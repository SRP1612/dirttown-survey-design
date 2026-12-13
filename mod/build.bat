@echo off
rem Builds survey_design.dll with MSVC (Visual Studio 2022+, "Desktop development with C++").
rem   build.bat           build into mod\build\survey_design.dll
rem   build.bat install   also copy mod.toml + the DLL into the game's mods\survey_design\
setlocal
set LOADER=%~dp0..\..\DirtTownModLoader-3.0.0
set GAME=C:\Program Files (x86)\Steam\steamapps\common\Dirt Town
call "%LOADER%\tools\vsenv.bat" || exit /b 1
cd /d "%~dp0"
if not exist build\imgui mkdir build\imgui
set IMGUI=%LOADER%\third_party\imgui-1.92.9-docking
set FLAGS=/nologo /O2 /MT /EHa /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /I"%LOADER%\sdk" /I"%IMGUI%" /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
rem Dear ImGui, the game's version (we draw in the game's own context); built once
if not exist build\imgui\imgui_widgets.obj (
  cl %FLAGS% /W1 /c /Fobuild\imgui\ "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" || (echo BUILD FAILED & exit /b 1)
)
cl %FLAGS% /W3 /Fobuild\ src\survey_design.cpp /LD /Fe:build\survey_design.dll build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link user32.lib shell32.lib ole32.lib
if errorlevel 1 (echo BUILD FAILED & exit /b 1)
echo built build\survey_design.dll
if /i "%1"=="install" (
  if not exist "%GAME%\mods\survey_design" mkdir "%GAME%\mods\survey_design"
  copy /y mod.toml "%GAME%\mods\survey_design\" >nul || (echo INSTALL FAILED: is the game running? & exit /b 1)
  copy /y build\survey_design.dll "%GAME%\mods\survey_design\" >nul || (echo INSTALL FAILED: is the game running? & exit /b 1)
  echo installed into "%GAME%\mods\survey_design"
)
