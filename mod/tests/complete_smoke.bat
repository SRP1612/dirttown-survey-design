@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
if not exist build\complete\build\v4\version.dll exit /b 1
call vendor\tools\vsenv.bat || exit /b 1
call build\complete\tests\run.bat || exit /b 1
cd /d "%~dp0.." || exit /b 1
python -I tests\complete_host.py
exit /b %ERRORLEVEL%
