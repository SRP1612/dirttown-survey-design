# Survey and Design (Dirt Town ↔ Civil 3D)

A surveying and grade-control mod for Dirt Town, using the Dirt Town Mod Loader 3.0.0.

- **Survey:** an on-screen slip with E / N / elevation and compass, spot shots, area surveys, and whole-map surveys.
- **Stakeout:** distance, bearing and cut / fill to the game's grade sticks or a design file.
- **See and edit:** the design drawn in the world, and live editing of the game's sticks.
- **Civil 3D (optional):** surveys and designs go out, LandXML feature lines come back in as grade sticks.

**Start here:** [Player guide](docs/PLAYER_GUIDE.md) · [Keys](docs/KEYS.md)

## Quick install

1. Install Dirt Town Mod Loader 3.0.0.
2. Copy the `survey_design` folder into `<game folder>\mods\`.
3. Turn Num Lock on and load a site.

The optional tools in `tools\` (`dt_survey.py`, `dt_sticks.py`) need Python 3 and no extra packages.

## Building

`mod\build.bat` builds the DLL with Visual Studio 2022 and expects the Mod Loader source in
`..\DirtTownModLoader-3.0.0`; `mod\build.bat install` also copies it into the game (game closed). `package.bat`
makes the release zip in `dist\`. See `HANDOFF.md` for status and `PLAN.md` for the roadmap.

## Credits

Built on the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) by veilednet (MIT licence).
`mod\src\dt_game.h` reuses its ground-height and camera lookups for the game builds it supports.

## Licence

MIT, see `LICENSE`. `mod\src\dt_game.h` includes work from the Dirt Town Mod Loader, MIT, Copyright (c) 2026 veilednet.
