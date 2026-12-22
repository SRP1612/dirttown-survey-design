@echo off
setlocal
call "%~dp0..\vendor\tools\vsenv.bat" || exit /b 1
cd /d "%~dp0" || exit /b 1
if not exist build mkdir build
cl /nologo /std:c++20 /EHsc /W3 /I"..\vendor\sdk" /Fe:build\vehicle_probe.exe /Fo:build\vehicle_probe.obj vehicle_probe.cpp
exit /b %errorlevel%
