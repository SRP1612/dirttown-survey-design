@echo off
rem Builds and runs the standalone header tests with zig's clang (no Visual Studio, no game): run_tests_zig.bat
rem   needs: pip install ziglang   (python -m ziglang c++)
rem   output in mod\tests\build\zig\ (git-ignored). The map window's test needs Dear ImGui from the loader source:
rem   set LOADER=<DirtTownModLoader-4.0.1 folder> when it is not next to this repo; skipped when not found.
setlocal enabledelayedexpansion
cd /d "%~dp0"
if not defined LOADER set LOADER=%~dp0..\..\..\DirtTownModLoader-4.0.1
set OUT=build\zig
if not exist %OUT% mkdir %OUT%
set CXX=python -m ziglang c++ -std=c++20 -O2 -I"%LOADER%\sdk"
set FAILED=
for %%t in (*_test.cpp) do if /i not "%%t"=="mapview_test.cpp" if /i not "%%t"=="map_draw_perf_test.cpp" if /i not "%%t"=="world_mesh_test.cpp" (
  if exist %OUT%\%%~nt.exe del /q %OUT%\%%~nt.exe
  %CXX% -o %OUT%\%%~nt.exe %%t || (echo BUILD FAILED: %%t & set FAILED=!FAILED! %%~nt)
  if exist %OUT%\%%~nt.exe (
    echo == %%~nt
    %OUT%\%%~nt.exe || (echo FAILED: %%t & set FAILED=!FAILED! %%~nt)
  )
)
set IMGUI=%LOADER%\third_party\imgui-1.92.9-docking
if exist "%IMGUI%\imgui.cpp" (
  if exist %OUT%\mapview_test.exe del /q %OUT%\mapview_test.exe
  %CXX% -fms-extensions -DNDEBUG -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS -DWIN32_LEAN_AND_MEAN -I"%LOADER%\sdk" -I"%IMGUI%" -DIMGUI_USER_CONFIG="\"imconfig_game.h\"" -o %OUT%\mapview_test.exe mapview_test.cpp "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" -luser32 -lshell32 || (echo BUILD FAILED: mapview_test.cpp & set FAILED=!FAILED! mapview_test)
  if exist %OUT%\mapview_test.exe (
    echo == mapview_test
    %OUT%\mapview_test.exe || (echo FAILED: mapview_test.cpp & set FAILED=!FAILED! mapview_test)
  )
  if exist %OUT%\world_mesh_test.exe del /q %OUT%\world_mesh_test.exe
  %CXX% -fms-extensions -DNDEBUG -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS -DWIN32_LEAN_AND_MEAN -I"%LOADER%\sdk" -I"%IMGUI%" -DIMGUI_USER_CONFIG="\"imconfig_game.h\"" -o %OUT%\world_mesh_test.exe world_mesh_test.cpp "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" -luser32 -lshell32 || (echo BUILD FAILED: world_mesh_test.cpp & set FAILED=!FAILED! world_mesh_test)
  if exist %OUT%\world_mesh_test.exe (
    echo == world_mesh_test
    %OUT%\world_mesh_test.exe || (echo FAILED: world_mesh_test.cpp & set FAILED=!FAILED! world_mesh_test)
  )
) else echo == mapview_test skipped: no Dear ImGui at "%IMGUI%" - set LOADER
rem map_draw_perf_test (timings of the real Draw path) is MSVC-only: run_tests.bat runs it
if defined FAILED (echo FAILED:%FAILED% & exit /b 1)
echo all tests passed
