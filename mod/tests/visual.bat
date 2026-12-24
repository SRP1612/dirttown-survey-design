@echo off
rem Draws the map and minimap offline and compares them with the reviewed pictures (dev\VISUAL_TESTS.md). No game needed.
setlocal
call "%~dp0..\vendor\tools\vsenv.bat" || exit /b 2
python -I "%~dp0visual\visual.py" %*
exit /b %errorlevel%
