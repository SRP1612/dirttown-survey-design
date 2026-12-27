@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
call vendor\tools\vsenv.bat || exit /b 1
set "OBJ=build\standalone"
if not exist "%OBJ%\version.dll" exit /b 1
if not exist build\survey_design.dll exit /b 1
set FLAGS=/nologo /MT /EHa /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /Ivendor\sdk /Ivendor\third_party\imgui-1.92.9-docking /I%OBJ% /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
cl %FLAGS% /Fo%OBJ%\ /LD tests\standalone_host.cpp /Fe:%OBJ%\test_host.dll || exit /b 1
if /i "%~1"=="--refusal" goto refusal
cl %FLAGS% /Fo%OBJ%\ tests\standalone_smoke.cpp /Fe:%OBJ%\test.exe %OBJ%\survey_design.obj %OBJ%\events.obj %OBJ%\mod_config.obj build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link user32.lib shell32.lib ole32.lib || exit /b 1
python -I tests\standalone_smoke.py %*
exit /b %ERRORLEVEL%

:refusal
cl %FLAGS% /Fo%OBJ%\ tests\staging5_refusal.cpp /Fe:%OBJ%\refusal.exe %OBJ%\survey_design.obj %OBJ%\events.obj %OBJ%\mod_config.obj build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj /link user32.lib shell32.lib ole32.lib || exit /b 1
python -I tests\staging5_refusal.py
exit /b %ERRORLEVEL%
