@echo off
rem Failing tests for dev/REVIEW_W6.md (not part of run_tests.bat: they fail until the fix branches land).
setlocal
set LOADER=%~dp0..\..\..\DirtTownModLoader-4.0.1
call "%LOADER%\tools\vsenv.bat" >nul 2>&1
cd /d "%~dp0"
if not exist build\imgui mkdir build\imgui
set IMGUI=%LOADER%\third_party\imgui-1.92.9-docking
set FLAGS=/nologo /O2 /MT /EHa /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /I"%LOADER%\sdk" /I"%IMGUI%" /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
if not exist build\imgui\imgui_widgets.obj (
  cl %FLAGS% /W1 /c /Fobuild\imgui\ "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" >nul || (echo BUILD FAILED: imgui & exit /b 1)
)
cl %FLAGS% /W3 /Fobuild\ /Fe:build\review_w6_checks.exe review_w6_checks.cpp build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link user32.lib shell32.lib ole32.lib >nul || (echo BUILD FAILED: review_w6_checks.cpp & exit /b 1)
set "FIXTURE=%TEMP%\survey-review-w6-%RANDOM%-%RANDOM%"
mkdir "%FIXTURE%" || exit /b 1
build\review_w6_checks.exe "%FIXTURE%"
