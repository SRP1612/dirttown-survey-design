@echo off
rem Builds and runs the standalone header tests (no game needed): run_tests.bat
rem   run_tests.bat compile, then run_tests.bat run, splits the two steps for dev\beta.py.
rem MAP_PERF_SCALE=3 scales map_draw_perf wall-clock budgets for a slow or loaded PC.
setlocal
call "%~dp0..\vendor\tools\vsenv.bat" || exit /b 1
python -I "%~dp0native_tests.py" %*
exit /b %errorlevel%
