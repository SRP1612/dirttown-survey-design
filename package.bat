@echo off
rem Package the plugin, Standalone, Complete, Civil 3D tools and Simplified Chinese guide without installing.
rem Use release.bat build to compile and smoke-test all three targets first.
setlocal
rem Include PDF bookmarks and contents page numbers when PyMuPDF is cached.
rem Keep the standard-library build available without uv or network access.
set "GUIDE_PYTHON=python"
uv run --offline --no-project --with pymupdf python -I -c "import pymupdf" >nul 2>&1 && set "GUIDE_PYTHON=uv run --offline --no-project --with pymupdf python"
%GUIDE_PYTHON% -I "%~dp0docs\build_manual.py" || exit /b 1
%GUIDE_PYTHON% -I "%~dp0dev\release_archives.py" || exit /b 1
exit /b 0
