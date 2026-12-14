@echo off
rem Cuts a release through the release gate: gate -> tag vX.Y.Z -> push -> GitHub Release. See dev\RELEASING.md.
python -I "%~dp0dev\release.py" %*
