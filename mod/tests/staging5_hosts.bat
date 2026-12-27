@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
call vendor\tools\vsenv.bat || exit /b 1
python -I tests\staging5_hosts.py "%~f1"
exit /b %ERRORLEVEL%
