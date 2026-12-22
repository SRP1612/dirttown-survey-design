@echo off
rem Cross-version, offline only. Run from the repository root. The two
rem executables share only this run's private, synthetic site_data tree.
setlocal
cd /d "%~dp0..\.." || exit /b 1
set "ROOT=%CD%"
set "LOADER=%ROOT%\mod\vendor"
set "IMGUI=%LOADER%\third_party\imgui-1.92.9-docking"
set "WORK=%TEMP%\survey-migration-%RANDOM%-%RANDOM%"
mkdir "%WORK%" || exit /b 1
echo Migration fixture: %WORK%
git archive --format=tar -o "%WORK%\baseline.tar" v0.9.3.3 mod/src || exit /b 1
rem Git Bash puts its own tar first, which reads C: as a host name.
"%SystemRoot%\System32\tar.exe" -xf "%WORK%\baseline.tar" -C "%WORK%" || exit /b 1
call "%LOADER%\tools\vsenv.bat" >nul 2>&1 || (echo MSVC not found & exit /b 1)
pushd "%WORK%" || exit /b 1
call :exercise
set "RC=%ERRORLEVEL%"
popd
rem Keep the fixture only when a check failed.
if "%RC%"=="0" rd /s /q "%WORK%"
exit /b %RC%

:exercise
mkdir fixture || exit /b 1
set FLAGS=/nologo /bigobj /Od /MT /EHa /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /DWORLD_DEPTH_TEST /I"%LOADER%\sdk" /I"%IMGUI%" /DIMGUI_USER_CONFIG="\"imconfig_game.h\""
cl %FLAGS% /W1 /c "%IMGUI%\imgui.cpp" "%IMGUI%\imgui_draw.cpp" "%IMGUI%\imgui_tables.cpp" "%IMGUI%\imgui_widgets.cpp" || exit /b 1
set SOURCE="%ROOT%\mod\tests\migration_integration.cpp"
set LIBS=imgui.obj imgui_draw.obj imgui_tables.obj imgui_widgets.obj /link user32.lib shell32.lib ole32.lib
cl %FLAGS% /W3 /DSD_BASELINE /I"%WORK%\mod\src" /Fobaseline.obj /Fe:baseline.exe %SOURCE% %LIBS% || exit /b 1
.\baseline.exe "%WORK%\fixture" write || exit /b 1
cl %FLAGS% /W3 /I"%ROOT%\mod\src" /Focandidate.obj /Fe:candidate.exe %SOURCE% %LIBS% || exit /b 1
.\candidate.exe "%WORK%\fixture" upgrade
set "RESULT=%ERRORLEVEL%"
.\baseline.exe "%WORK%\fixture" read || exit /b 1
exit /b %RESULT%
