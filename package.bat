@echo off
rem Builds the release zip dist\survey_design-<version from mod\mod.toml>.zip
rem Build the DLL first with mod\build.bat.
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
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%\survey_design" "%STAGE%\tools" "%STAGE%\docs" || goto :fail

copy /y "%ROOT%mod\mod.toml" "%STAGE%\survey_design\" >nul || goto :fail
copy /y "%DLL%" "%STAGE%\survey_design\" >nul || goto :fail
copy /y "%ROOT%tools\*.py" "%STAGE%\tools\" >nul || goto :fail
rem the docs ship as .txt (players open them in Notepad); links to the other docs are renamed to match
copy /y "%ROOT%docs\KEYS.md" "%STAGE%\docs\KEYS.txt" >nul || goto :fail
copy /y "%ROOT%docs\PLAYER_GUIDE.md" "%STAGE%\docs\PLAYER_GUIDE.txt" >nul || goto :fail
copy /y "%ROOT%README.md" "%STAGE%\README.txt" >nul || goto :fail
copy /y "%ROOT%LICENSE" "%STAGE%\" >nul || goto :fail
copy /y "%ROOT%CHANGELOG.md" "%STAGE%\CHANGELOG.txt" >nul || goto :fail
powershell -NoProfile -Command "$ErrorActionPreference = 'Stop'; $enc = New-Object System.Text.UTF8Encoding $false; Get-ChildItem -LiteralPath $env:STAGE -Recurse -Filter *.txt | ForEach-Object { $t = [IO.File]::ReadAllText($_.FullName) -replace '\b(KEYS|PLAYER_GUIDE|README|CHANGELOG)\.md\b', '$1.txt' -replace '\r?\n', ([char]13 + [char]10); [IO.File]::WriteAllText($_.FullName, $t, $enc) }" || goto :fail

if exist "%ZIP%" del /q "%ZIP%"
rem tar (Windows 10+) writes / in the paths; PowerShell 5's Compress-Archive writes \, which some mod managers mishandle
pushd "%STAGE%" || goto :fail
"%SystemRoot%\System32\tar.exe" -a -cf "%ZIP%" survey_design tools docs CHANGELOG.txt LICENSE README.txt || (popd & goto :fail)
popd
rmdir /s /q "%STAGE%"
echo built dist\survey_design-%VERSION%.zip
exit /b 0

:fail
echo PACKAGE FAILED
if exist "%STAGE%" rmdir /s /q "%STAGE%"
exit /b 1
