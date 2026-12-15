@echo off
rem Builds and runs the real-Draw frame-cost test (map_draw_perf_test.cpp: headless Dear ImGui, no game) with mod\build.bat's flags.
setlocal
set LOADER=%~dp0..\..\..\DirtTownModLoader-4.0.1
call "%LOADER%\tools\vsenv.bat" >nul 2>&1
cd /d "%~dp0"
if not exist build\imgui mkdir build\imgui
set IMGUI=%LOADER%\third_party\imgui-1.92.9-docking
set FLAGS=/nologo /O2 /MT /EHa /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /I"%LOADER%\sdk" /I"%IMGUI%" /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
rem Dear ImGui, built once
if not exist build\imgui\imgui_widgets.obj (
  cl %FLAGS% /W1 /c /Fobuild\imgui\ "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" >nul || (echo BUILD FAILED: imgui & exit /b 1)
)
cl %FLAGS% /W3 /Fobuild\ /Fe:build\map_draw_perf_test.exe map_draw_perf_test.cpp build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link user32.lib shell32.lib || (echo BUILD FAILED: map_draw_perf_test.cpp & exit /b 1)
echo == map_draw_perf_test
build\map_draw_perf_test.exe || (echo FAILED: map_draw_perf_test.cpp & exit /b 1)
