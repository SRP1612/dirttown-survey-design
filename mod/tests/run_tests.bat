@echo off
rem Builds and runs the standalone header tests (no game needed): run_tests.bat
rem MAP_PERF_SCALE=3 scales map_draw_perf wall-clock budgets for a slow or loaded PC.
call "%~dp0..\..\..\DirtTownModLoader-4.0.1\tools\vsenv.bat" >nul 2>&1
cd /d "%~dp0"
if not exist build mkdir build
rem Includes colour_locks_test.cpp via the standalone test wildcard.
for %%t in (*_test.cpp) do if /i not "%%t"=="mapview_test.cpp" if /i not "%%t"=="map_draw_perf_test.cpp" if /i not "%%t"=="world_mesh_test.cpp" (
  cl /nologo /std:c++20 /EHsc /O2 /I"%~dp0..\..\..\DirtTownModLoader-4.0.1\sdk" /Fe:build\%%~nt.exe /Fo:build\ %%t >nul || (echo BUILD FAILED: %%t & exit /b 1)
  echo == %%~nt
  build\%%~nt.exe || (echo FAILED: %%t & exit /b 1)
)
rem the map window's input test needs Dear ImGui: its own script
call "%~dp0mapview_test.bat" || exit /b 1
cl /nologo /O2 /MT /EHa /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /I"%~dp0..\..\..\DirtTownModLoader-4.0.1\sdk" /I"%~dp0..\..\..\DirtTownModLoader-4.0.1\third_party\imgui-1.92.9-docking" /DIMGUI_USER_CONFIG="\"imconfig_game.h\"" /W3 /Fobuild\ /Fe:build\world_mesh_test.exe world_mesh_test.cpp build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link user32.lib shell32.lib >nul || (echo BUILD FAILED: world_mesh_test.cpp & exit /b 1)
echo == world_mesh_test
build\world_mesh_test.exe || (echo FAILED: world_mesh_test.cpp & exit /b 1)
rem the real mapview::Draw frame-cost test (headless ImGui too; gross-regression budgets): its own script
call "%~dp0map_draw_perf_test.bat" || exit /b 1
