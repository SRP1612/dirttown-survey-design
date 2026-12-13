# Handoff: Survey and Design (Dirt Town ↔ Civil 3D)

Read this first if you are a new agent picking the project up. Also read `PLAN.md` (roadmap) and `README.md` (tool usage).
Last updated: 2026-12-13, by Claude.

## Environment
- Repo: https://github.com/SRP1612/dirttown-survey-design (private), branch main. surveys/, backups/, *.save and mod/build/ are git-ignored. `mod\build.bat` expects the loader source at `..\DirtTownModLoader-3.0.0` (next to this folder).
- Game: Dirt Town 0.2.0 build 5c25db8fe242, `C:\Program Files (x86)\Steam\steamapps\common\Dirt Town`.
- Mod Loader 3.0.0 (MIT) installed; its source is at `..\DirtTownModLoader-3.0.0` (docs\LUAU.md, docs\CODE_MODS.md, sdk\).
- Profile: `%APPDATA%\Dirt Town\<account>\` (saves\, log\run.*.log, dumps\*.zip from F8).
- Tools: Python 3.14 (`python -I`), Visual Studio 2022 (build via the loader's tools\vsenv.bat; "vswhere not recognized" on stderr is harmless), Civil 3D, Blender 5.3.

## Done and verified in game
1. `tools\dt_survey.py` — ground survey via the loader's kit_cmd.txt `ground x z` (area / here / shots / map). Output per run in `surveys\<site>_<kind>_<date-time>\`: PNEZD csv, game csv, LandXML TIN, Esri ASCII DEM, PNG, run_info.txt. Whole Valley map at 1 m loaded in Civil 3D.
2. `tools\dt_sticks.py` — grade sticks in saves. Imports Civil 3D LandXML feature lines (name holds colour + road/pad, e.g. `GreenPad`), PNEZD, or headered CSV. Output may equal input; replaced saves are backed up to `backups\`. Round trip Civil 3D → game verified (flower_hill.5.save).
3. Coordinates everywhere: easting = x + E0, northing = -z + N0, elevation = y. Map rectangle: game log line `site rect: ... W by H cells from (X0, Z0)`, 0.25 m cells.

## In progress: phases 1-3 of PLAN.md as one code mod (`mod\`)
- `mod\src\survey_design.cpp` (HUD, spot shots, area survey, file writers), `mod\src\dt_game.h` (game access, written by a subagent: ground height RVA 0xC55750 for 5c25 with byte check, heading from camera / machine / walker, map rect), `mod\mod.toml`, `mod\build.bat` (`build.bat install` copies into `<game>\mods\survey_design\`; game must be closed).
- Everything runs in the `frame` event (the loader's own ground reads happen there; tick is untested for ground).
- Keys (mod_configs\survey_design.ini): HUD Ctrl+U, spot shot Ctrl+K, area survey Ctrl+L (again = stop), radius Ctrl+PageUp/Down (10/25/50/100/200 m), spacing setting, origin easting/northing, output folder (set to this project's surveys\).
- STATUS: builds clean, installed, **not yet run in game**. First test: start game, load a site, check mods\modloader.log for `survey_design: ready: frame 1, ground yes`, then Ctrl+U / Ctrl+K / Ctrl+L.
- Risks to check: HUD placement and look; heading sign (walk north = 000); the degree glyph; ground reads from frame; files written by the worker thread; no crash on leaving a site mid-survey.

## Next (PLAN.md)
- Phase 0 (as-built compare) is a small Python job and still open.
- Phase 4 stakeout: load a design (reuse dt_sticks' readers) into the mod, cycle stakes, distance / bearing / cut-fill.
- Open questions: how the game triangulates pads; live stick placement (needs reverse engineering).

## Gotchas
- PowerShell: keep a command on one line; a wrapped path becomes a separate command.
- The game rewrites the loaded save when leaving a site: edit saves only with the game closed or at the main menu.
- Several saves of one site look alike in the game's list; prefer importing in place.
- heavyworks mod uses Ctrl+G/H/J/F6.
- Steam Cloud may restore moved saves.
