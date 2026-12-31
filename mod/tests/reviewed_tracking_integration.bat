@echo off
rem Starts, setup and sweeps for the reviewed graders and scrapers on a fake seat. No game needed.
rem   reviewed_tracking_integration.bat [--installed <workshop-mods folder>]   the folder is only read
rem   reviewed_tracking_integration.bat --buckets <workshop-mods folder>   installed loaders and excavators
rem   reviewed_tracking_integration.bat --field <workshop-mods folder>   flat pad plus R9800 and R956
setlocal
set LOADER=%~dp0..\vendor
call "%LOADER%\tools\vsenv.bat" || exit /b 1
set IMGUI=%LOADER%\third_party\imgui-1.92.9-docking
set FLAGS=/nologo /bigobj /Od /MT /EHa /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /I"%LOADER%\sdk" /I"%IMGUI%" /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
cd /d "%~dp0.." || exit /b 1
python -I native_build.py test-imgui || exit /b 1
cd /d "%~dp0" || exit /b 1
set UI=build\imgui\imgui.obj build\imgui\imgui_draw.obj build\imgui\imgui_tables.obj build\imgui\imgui_widgets.obj
cl %FLAGS% /W3 /Fobuild\ /Fe:build\reviewed_tracking_integration.exe reviewed_tracking_integration.cpp %UI% /link user32.lib shell32.lib ole32.lib || (echo BUILD FAILED: reviewed_tracking_integration.cpp & exit /b 1)
build\reviewed_tracking_integration.exe %*
