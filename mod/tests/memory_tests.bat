@echo off
rem Runs every native test under AddressSanitizer (no game needed): memory_tests.bat [name]
setlocal
call "%~dp0..\vendor\tools\vsenv.bat" || exit /b 1
python -I "%~dp0memory_tests.py" %*
exit /b %errorlevel%
