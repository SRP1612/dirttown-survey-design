@echo off
rem Compile-only check of mapview.h with mod\build.bat's flags (cl /c /W3, nothing linked).
setlocal
set LOADER=%~dp0..\..\..\DirtTownModLoader-4.0.1
call "%LOADER%\tools\vsenv.bat" >nul 2>&1
cd /d "%~dp0"
if not exist build mkdir build
set IMGUI=%LOADER%\third_party\imgui-1.92.9-docking
set FLAGS=/nologo /O2 /MT /EHa /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /I"%LOADER%\sdk" /I"%IMGUI%" /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
cl %FLAGS% /W3 /c /Fobuild\ mapview_compile.cpp || (echo BUILD FAILED & exit /b 1)
echo mapview_compile OK
