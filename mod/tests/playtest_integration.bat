@echo off
rem Local end-to-end playtest fixture. Do not mix the output with real sessions.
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
cl %FLAGS% /W3 /Fobuild\ /Fe:build\playtest_integration.exe playtest_integration.cpp build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link user32.lib shell32.lib ole32.lib || (echo BUILD FAILED: playtest_integration.cpp & exit /b 1)
set "FIXTURE=%TEMP%\survey-playtest-%RANDOM%-%RANDOM%"
mkdir "%FIXTURE%" || exit /b 1
build\playtest_integration.exe "%FIXTURE%" || exit /b 1
python -I ..\..\dev\evidence.py --dumps "%FIXTURE%" --evidence "%FIXTURE%" --out "%FIXTURE%\report" --no-shots || exit /b 1
python -I "%~dp0playtest_evidence_check.py" "%FIXTURE%" || exit /b 1
cl %FLAGS% /W3 /Fobuild\ /Fe:build\slip_volumes_integration.exe slip_volumes_integration.cpp build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link user32.lib shell32.lib ole32.lib || (echo BUILD FAILED: slip_volumes_integration.cpp & exit /b 1)
build\slip_volumes_integration.exe || exit /b 1
