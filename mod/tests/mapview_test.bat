@echo off
rem Builds and runs the map window's input test (mapview_test.cpp: headless Dear ImGui, no game) with mod\build.bat's flags.
setlocal
call "%~dp0..\vendor\tools\vsenv.bat" || exit /b 1
python -I "%~dp0native_tests.py" mapview_test
exit /b %errorlevel%
