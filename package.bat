@echo off
rem Builds the release zips from the version in mod\mod.toml:
rem   dist\survey_design-<version>.zip        the mod, the guide (PDF), keys, changelog
rem   dist\survey_design-tools-<version>.zip  the optional Civil 3D Python tools (a separate Nexus file)
rem Build the DLL first with mod\build.bat. The guide PDF is made by docs\build_manual.py (Python 3 + Edge or Chrome).
setlocal
set "ROOT=%~dp0"
set "DLL=%ROOT%mod\build\survey_design.dll"
if not exist "%DLL%" (
  echo PACKAGE FAILED: mod\build\survey_design.dll not found. Run mod\build.bat first.
  exit /b 1
)

set "VERSION="
for /f "usebackq delims=" %%v in (`powershell -NoProfile -Command "$m = Select-String -LiteralPath ($env:ROOT + 'mod\mod.toml') -Pattern '^\s*version\s*=\s*\x22([^\x22]+)\x22' | Select-Object -First 1; if ($m) { $m.Matches[0].Groups[1].Value }"`) do set "VERSION=%%v"
if not defined VERSION (
  echo PACKAGE FAILED: no version line in mod\mod.toml
  exit /b 1
)

set "DIST=%ROOT%dist"
set "STAGE=%DIST%\_stage"
set "ZIP=%DIST%\survey_design-%VERSION%.zip"
set "TOOLSZIP=%DIST%\survey_design-tools-%VERSION%.zip"
python -I "%ROOT%docs\build_manual.py" || (echo PACKAGE FAILED: docs\build_manual.py & exit /b 1)
if not exist "%ROOT%docs\GUIDE.pdf" (echo PACKAGE FAILED: docs\GUIDE.pdf not made & exit /b 1)
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%\survey_design" "%STAGE%\docs" "%STAGE%\toolsstage\tools" || goto :fail

copy /y "%ROOT%mod\mod.toml" "%STAGE%\survey_design\" >nul || goto :fail
copy /y "%DLL%" "%STAGE%\survey_design\" >nul || goto :fail
copy /y "%ROOT%tools\*.py" "%STAGE%\toolsstage\tools\" >nul || goto :fail
copy /y "%ROOT%tools\README.md" "%STAGE%\toolsstage\tools\README.txt" >nul || goto :fail
copy /y "%ROOT%LICENSE" "%STAGE%\toolsstage\" >nul || goto :fail
copy /y "%ROOT%docs\GUIDE.pdf" "%STAGE%\docs\" >nul || goto :fail
rem the docs ship as .txt (players open them in Notepad); links to the other docs are renamed to match
copy /y "%ROOT%docs\KEYS.md" "%STAGE%\docs\KEYS.txt" >nul || goto :fail
copy /y "%ROOT%README.md" "%STAGE%\README.txt" >nul || goto :fail
copy /y "%ROOT%LICENSE" "%STAGE%\" >nul || goto :fail
copy /y "%ROOT%CHANGELOG.md" "%STAGE%\CHANGELOG.txt" >nul || goto :fail
powershell -NoProfile -Command "$ErrorActionPreference = 'Stop'; $enc = New-Object System.Text.UTF8Encoding $false; Get-ChildItem -LiteralPath $env:STAGE -Recurse -Filter *.txt | ForEach-Object { $t = [IO.File]::ReadAllText($_.FullName) -replace '\b(KEYS|README|CHANGELOG)\.md\b', '$1.txt' -replace 'docs/GUIDE\.md', 'docs/GUIDE.pdf' -replace '\r?\n', ([char]13 + [char]10); [IO.File]::WriteAllText($_.FullName, $t, $enc) }" || goto :fail

if exist "%ZIP%" del /q "%ZIP%"
if exist "%TOOLSZIP%" del /q "%TOOLSZIP%"
rem tar (Windows 10+) writes / in the paths; PowerShell 5's Compress-Archive writes \, which some mod managers mishandle
pushd "%STAGE%" || goto :fail
"%SystemRoot%\System32\tar.exe" -a -cf "%ZIP%" survey_design docs CHANGELOG.txt LICENSE README.txt || (popd & goto :fail)
popd
pushd "%STAGE%\toolsstage" || goto :fail
"%SystemRoot%\System32\tar.exe" -a -cf "%TOOLSZIP%" tools LICENSE || (popd & goto :fail)
popd
rmdir /s /q "%STAGE%"
echo built dist\survey_design-%VERSION%.zip and dist\survey_design-tools-%VERSION%.zip
exit /b 0

:fail
echo PACKAGE FAILED
if exist "%STAGE%" rmdir /s /q "%STAGE%"
exit /b 1
