@echo off
rem Builds and runs the real-Draw frame-cost test (map_draw_perf_test.cpp: headless Dear ImGui, no game) with mod\build.bat's flags.
setlocal
call "%~dp0..\vendor\tools\vsenv.bat" || exit /b 1
python -I "%~dp0native_tests.py" map_draw_perf_test
exit /b %errorlevel%
