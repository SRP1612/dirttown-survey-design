@echo off
setlocal
set "SD_PACKAGE=%~dp0."
set "SD_ACTION=%~n0"
echo Survey and Design Complete - based on Dirt Town Mod Loader by veilednet
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -NonInteractive -Command ^
  "$ErrorActionPreference = 'Stop';" ^
  "$package = (Get-Item -LiteralPath $env:SD_PACKAGE).FullName;" ^
  "$game = Split-Path -LiteralPath $package;" ^
  "$exe = Join-Path $game 'dirttown.exe'; $dll = Join-Path $game 'version.dll'; $mods = Join-Path $game 'mods';" ^
  "$payload = Join-Path $package 'Complete.bin';" ^
  "if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Extract the full ZIP into the Dirt Town folder. Run Install.cmd from the new subfolder.' };" ^
  "if (Get-Process -Name dirttown -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }) { throw 'Close Dirt Town first.' };" ^
  "if ($env:SD_ACTION -eq 'Disable') {" ^
  "  if (!(Test-Path -LiteralPath $dll -PathType Leaf) -or (Get-FileHash -LiteralPath $dll).Hash -ne '@DLL_SHA@') { throw 'No matching Complete DLL found. Nothing changed.' };" ^
  "  [IO.File]::Move($dll, (Join-Path $package ('Disabled-' + [guid]::NewGuid() + '.bin')));" ^
  "  Write-Host 'Complete disabled, including its loader. Settings and survey data preserved.'; exit 0" ^
  "};" ^
  "if ($env:SD_ACTION -ne 'Install') { throw 'Use Install.cmd or Disable.cmd.' };" ^
  "if (Test-Path -LiteralPath $dll) { throw 'Existing version.dll left untouched. Already using Mod Loader? Use the plugin ZIP. For standalone, run its original Disable.cmd first.' };" ^
  "if ((Get-FileHash -LiteralPath $exe).Hash -ne '@GAME_SHA@') { throw 'Complete preview requires public build 8bc760ee0dcf.' };" ^
  "if ((Get-FileHash -LiteralPath $payload).Hash -ne '@DLL_SHA@') { throw 'Package mismatch. Extract a fresh copy.' };" ^
  "if (Test-Path -LiteralPath $mods) {" ^
  "  Add-Type -AssemblyName System.IO.Compression.FileSystem;" ^
  "  foreach ($item in (Get-ChildItem -LiteralPath $mods -Force)) {" ^
  "    if ($item.Name.StartsWith('_')) { continue };" ^
  "    $found = $item.Name -eq 'survey_design';" ^
  "    if ($item.PSIsContainer) { $found = $found -or (Test-Path -LiteralPath (Join-Path $item.FullName 'survey_design.dll')) }" ^
  "    elseif ($item.Extension -eq '.zip') {" ^
  "      $zip = [IO.Compression.ZipFile]::OpenRead($item.FullName);" ^
  "      try { $found = $zip.Entries.Name -contains 'survey_design.dll' } finally { $zip.Dispose() };" ^
  "    };" ^
  "    if ($found) { throw 'Existing S&D plugin found. Move your old copy out of mods before installing Complete.' };" ^
  "  };" ^
  "};" ^
  "[IO.File]::Copy($payload, $dll, $false);" ^
  "Write-Host 'Installed Survey and Design Complete. Keep this folder for Disable.cmd. Use the game station for deliveries.'"
set "STATUS=%ERRORLEVEL%"
pause
exit /b %STATUS%
