@echo off
rem Package the plugin, Standalone, Complete and Civil 3D tools without installing.
rem Use release.bat build to compile and smoke-test all three targets first.
setlocal
python -I "%~dp0docs\build_manual.py" || exit /b 1
python -I "%~dp0dev\release_archives.py" || exit /b 1
exit /b 0
