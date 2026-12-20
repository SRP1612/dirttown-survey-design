@echo off
rem Default: offline plan. Use release.bat publish to cut a release. See dev\RELEASING.md.
python -I "%~dp0dev\release.py" %*
