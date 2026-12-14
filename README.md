# Survey and Design (Dirt Town ↔ Civil 3D)

A surveying and grade-control mod for Dirt Town, using the Dirt Town Mod Loader 4.0.1.
Version 0.6.0, for Dirt Town 0.2.0 build `25c710534b58`.

- **Survey:** an on-screen slip with E / N / elevation and compass, the original ground captured before you dig,
  and whole-map surveys.
- **Design in game:** the game's grade sticks drawn in the world, road curves with numbered rings, and a site map
  with contours where you can move, add and delete sticks.
- **Check the work:** stakeout (distance, bearing, cut / fill) and cut and fill volumes against the original ground.
- **Civil 3D (optional):** surveys and designs go out as LandXML, and feature lines come back in as grade sticks.

**Start here:** [Player guide](docs/PLAYER_GUIDE.md) · [Keys](docs/KEYS.md)

## Quick install

1. Install [Dirt Town Mod Loader 4.0.1](https://github.com/veilednet/DirtTownModLoader).
2. Copy the `survey_design` folder into `<game folder>\mods\`.
3. Turn Num Lock on and load a site.

Files go to `<game folder>\mods\survey_design` (`share\`, `import\`, `civil3d\`, `sites\`); settings are in
`<game folder>\mod_configs\survey_design.ini`.

The optional tools in `tools\` (`dt_survey.py`, `dt_sticks.py`) need Python 3 and no extra packages.

## Building

`mod\build.bat` builds the DLL with Visual Studio 2022 and expects the Mod Loader source in
`..\DirtTownModLoader-3.0.0`, next to this folder (the SDK headers it builds against; the built DLL runs on loader 4.0.1).
Get it from the [v3.0.0 release](https://github.com/veilednet/DirtTownModLoader/releases/tag/v3.0.0) and unpack it there.

`mod\build.bat install` also copies it into the game (game closed). `package.bat`
makes the release zip in `dist\`. Changes are in `CHANGELOG.md`.

## Development notes

`dev\` holds the working notes: status (`HANDOFF.md`), roadmap (`PLAN.md`, plans, not promises), the in-game test
checklist (`TESTING.md`) and research on the game's internals (`research\`). You don't need any of it to use the mod.

## Credits

Built on the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) by veilednet (MIT licence).
`mod\src\dt_game.h` reuses its ground-height and camera lookups for the game builds it supports.

## Licence

MIT, see `LICENSE`. `mod\src\dt_game.h` includes work from the Dirt Town Mod Loader, MIT, Copyright (c) 2026 veilednet.
