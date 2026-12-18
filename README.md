# Survey and Design (Dirt Town ↔ Civil 3D)

**[Illustrated guide](https://srp1612.github.io/dirttown-survey-design/GUIDE.html)** · [Your first level pad](https://srp1612.github.io/dirttown-survey-design/GUIDE.html#2-quick-start-your-first-level-pad-in-5-minutes) · [Markdown guide](docs/GUIDE.md)

A surveying and grade-control mod for Dirt Town, using the Dirt Town Mod Loader (4.0.5 recommended for public; 4.0.6 required for `staging3`).
Release build 0.9.3.3 supports Dirt Town 0.2.0 public build `25c710534b58`, and `staging3` build `6b14b4017d86` is supported via the separate optional file on Nexus Mods (branch `compat/staging`). Back up your save before editing.
For packaged builds, see Nexus Mods or [GitHub Releases](https://github.com/SRP1612/dirttown-survey-design/releases).
See the [changelog](CHANGELOG.md).

**New in 0.9.3.3**

World overlay depth testing (**Ctrl+Shift+O** toggles depth-tested vs. see-through), compact survey slip with an **S&D Contour Tracking** indicator and expandable `[+] MORE POINT INFO`, in-map **Keybinds** panel (`Keys` / `F1` / `?`), **Ctrl+D** map cancel, **84% (~40°)** max bend banking with **Smooth Bank Entry**, teal/cyan visual vertical transitions, and updated **15% / 25%** grade bands.

- **Survey:** an on-screen slip with E / N / elevation and compass, the original ground captured before you dig,
  and whole-map surveys.
- **Design in game:** draw roads and pads on the contour map, snap to existing features, and move several grade
  sticks at once. Type a bend bank up to 84% (~40°) and smooth grade changes for the blade and grid.
- **Check the work:** stake out a point by distance, bearing and cut or fill. Compare original and remaining
  earthwork volumes and see how much of the design is within grade tolerance.
- **Civil 3D (optional):** surveys and designs go out as LandXML, and feature lines come back in as grade sticks.

**Download:** [Nexus Mods](https://www.nexusmods.com/dirttown/mods/397) · **Website:** [srp1612.github.io/dirttown-survey-design](https://srp1612.github.io/dirttown-survey-design/) · **Community:** [Discord](https://discord.gg/euJyEn5FG) · [Keys](docs/KEYS.md)

The main release zip includes an offline copy at `mods/survey_design/docs/GUIDE.pdf`.

## Quick install

1. Install Dirt Town Mod Loader 4.0.5 (public) or 4.0.6 (`staging3`) from [Nexus Mods](https://www.nexusmods.com/dirttown/mods/87) or [GitHub](https://github.com/veilednet/DirtTownModLoader) (any 4.0.1 or later works on public build `25c710534b58`).
2. Put the release zip (`survey_design-<version>.zip`) into `<game folder>\mods\` as it is: no unzipping, no
   folders to make, no script to run. The loader reads the zip itself. If you prefer a folder, unzip it into
   `<game folder>\` instead: the zip holds `mods\survey_design\`. Keep one copy only, the zip or the folder.
3. Turn Num Lock on and load a site. Press **Ctrl+M** to open the site map or **Numpad .** to see your key bindings.

**Updating:** swap the old zip for the new one. **From 0.8.0 or older** (a `mods\survey_design` folder): unzip the
new version into `<game folder>\` and let Windows replace the files; don't delete the old folder first. On its first
start the new version moves your files out of it. Zips from 0.8.0 and older must be unzipped: the drop-in zip
starts with 0.8.1.

Files go to `<game folder>\mod_configs\survey_design\` (`share\`, `import\`, `civil3d\`, `site_data\`), next to
the settings in `<game folder>\mod_configs\survey_design.ini`. Updating or removing the mod leaves them alone.

The optional Civil 3D tools (`dt_survey.py`, `dt_sticks.py`, `dt_preflight.py`, Python 3.8+, no extra packages) are not in the main
zip: get them from the [`tools` folder](https://github.com/SRP1612/dirttown-survey-design/tree/main/tools) of this
repo or the optional `survey_design-tools-<version>.zip` on the [Nexus Files tab](https://www.nexusmods.com/dirttown/mods/397?tab=files). See section 11 of the guide.

## Building

`mod\build.bat` builds the DLL with Visual Studio 2022 and expects the Mod Loader source in
`..\DirtTownModLoader-4.0.1`, next to this folder (its `sdk\` headers, Dear ImGui and `tools\vsenv.bat`).
Get the source from the [v4.0.1 release](https://github.com/veilednet/DirtTownModLoader/releases/tag/v4.0.1) and unpack it there.

`mod\build.bat install` also copies it into the game (game closed). `package.bat`
makes the release zips in `dist\` (the mod, and the tools separately); it builds `docs\GUIDE.pdf` with
`docs\build_manual.py` (Python 3 and Edge or Chrome). Changes are in `CHANGELOG.md`.

## Updating the guide

Edit `docs/GUIDE.md` and run `python docs/build_manual.py --html-only`. Commit the generated
`docs/GUIDE.html` with the Markdown and any new screenshots so GitHub Pages stays in sync.
Omit `--html-only` to rebuild the release PDF too.

## Development notes

`dev\` holds the working notes: status (`HANDOFF.md`), roadmap (`PLAN.md`, plans, not promises), the in-game test
checklist (`TESTING.md`) and research on the game's internals (`research\`). You don't need any of it to use the mod.

## Credits

Built on the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) by veilednet (MIT licence).
`mod\src\dt_game.h` reuses its ground-height and camera lookups for the game builds it supports.

## Licence

MIT, see `LICENSE`. `mod\src\dt_game.h` includes work from the Dirt Town Mod Loader, MIT, Copyright (c) 2026 veilednet.
