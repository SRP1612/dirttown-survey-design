@echo off
setlocal
set "SD_SOURCE=%~dp0SurveyDesign.bin"
set "SD_GAME=%~dp0.."
set "SD_ACTION=%~n0"
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -NonInteractive -Command ^
  "$ErrorActionPreference = 'Stop';" ^
  "$game = (Get-Item -LiteralPath $env:SD_GAME).FullName;" ^
  "$exe = Join-Path $game 'dirttown.exe'; $dll = Join-Path $game 'version.dll';" ^
  "if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Extract the entire ZIP into the Dirt Town game folder and run the installer from its subfolder.' };" ^
  "if (Get-Process -Name dirttown -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }) { throw 'Close Dirt Town first.' };" ^
  "$hash = '@DLL_SHA256@';" ^
  "if ($env:SD_ACTION -eq 'Disable') {" ^
  "  if (!(Test-Path -LiteralPath $dll -PathType Leaf) -or (Get-FileHash -LiteralPath $dll).Hash -ne $hash) { throw 'No matching S&D standalone DLL found. Nothing changed.' };" ^
  "  $backup = Join-Path (Split-Path -LiteralPath $env:SD_SOURCE) ('Disabled-' + [guid]::NewGuid() + '.bin');" ^
  "  [IO.File]::Move($dll, $backup); Write-Host 'Standalone disabled. Settings and survey data preserved.';" ^
  "} elseif ($env:SD_ACTION -eq 'Install') {" ^
  "  if (Test-Path -LiteralPath $dll) { throw 'Existing version.dll left untouched. For Dirt Town Mod Loader, use the regular Survey and Design plugin ZIP. To update standalone, first use Disable.cmd from its previous package.' };" ^
  "  if ((Get-FileHash -LiteralPath $exe).Hash -ne '@EXE_SHA256@') { throw 'Unsupported game. This preview requires public build 8bc760ee0dcf.' };" ^
  "  if ((Get-FileHash -LiteralPath $env:SD_SOURCE).Hash -ne $hash) { throw 'Package mismatch. Extract a fresh copy.' };" ^
  "  [IO.File]::Copy($env:SD_SOURCE, $dll, $false); Write-Host 'Survey and Design standalone installed. Keep this folder to disable it later.';" ^
  "} else { throw 'Use Install.cmd or Disable.cmd.' }"
set "STATUS=%ERRORLEVEL%"
pause
exit /b %STATUS%
