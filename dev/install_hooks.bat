@echo off
rem Turns on the repo's git hooks (dev\hooks): pushing a release tag vX.Y.Z runs dev\release_gate.py first.
rem Once per clone. Undo: git config --unset core.hooksPath
cd /d "%~dp0.."
git config core.hooksPath dev/hooks || exit /b 1
echo git hooks on: dev\hooks (release tags are checked by dev\release_gate.py before they are pushed)
