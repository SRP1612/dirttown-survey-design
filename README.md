# Survey and Design for Dirt Town

Lay out a yard, run a haul road up to it and check how much dirt you need to move. Draw on the contour map, follow the design from the cab and measure the cut and fill left after each pass. The mod works entirely in game. Civil 3D is optional.

[Download on Nexus Mods](https://www.nexusmods.com/dirttown/mods/397) · [GitHub Releases](https://github.com/SRP1612/dirttown-survey-design/releases) · [Website](https://srp1612.github.io/dirttown-survey-design/) · [Discord](https://discord.gg/euJyEn5FG)

**Development preview** · Release build 1.0.0.0 is in testing. These instructions cover the candidate. For a published version, use the PDF inside its ZIP or the [online guide](https://srp1612.github.io/dirttown-survey-design/GUIDE.html).

## Start on site

1. **Lay out a pad.** Press **Ctrl+M** and choose **Edit > Draw > New pad**. Choose **2 corners** and **Level**. The first click sets the height. The opposite corner completes the rectangle. [Check your first pad](docs/GUIDE.md#2-quick-start-your-first-level-pad-in-5-minutes).
2. **Plan the approach.** [Draw a road](docs/GUIDE.md#draw-a-road-and-control-its-grade) and open **Profile** to find steep legs. In Game stakes, use [Manual path](docs/GUIDE.md#connect-a-branch-in-the-same-colour) to keep a switchback in order or attach a side road in the same colour. [Set a width](docs/GUIDE.md#set-road-and-leg-widths) for the whole route, then narrow just the approach.
3. **Check the job.** **Ctrl+O** toggles the world overlay. Read **HERE** on the survey slip for cut or fill under you. Press **Ctrl+B** for quantities and [refresh remaining work](docs/GUIDE.md#remaining-work-and-grade-completion) after a pass.

[Player guide](docs/GUIDE.md) · [Shortcut reference](docs/KEYS.md) · [Changelog](CHANGELOG.md)

## Quick install

| Dirt Town 0.2.0 | Download | Mod Loader |
|---|---|---|
| Public `25c710534b58` | Main ZIP | 4.0.5 recommended, 4.0.1 minimum |
| `staging3` `6b14b4017d86` | Separate optional `0.9.3.3-staging3` ZIP on Nexus | 4.0.6 |

1. Back up your save and close the game. Install Dirt Town Mod Loader from [Nexus](https://www.nexusmods.com/dirttown/mods/87) or [GitHub](https://github.com/veilednet/DirtTownModLoader).
2. Put `survey_design-<version>.zip` intact in `<game folder>\mods\`. For a folder install, extract into `<game folder>\`. Keep only one installed copy.
3. Load a site. Turn on Num Lock for keypad edits. Press **Ctrl+K** for your bindings or **F1** inside the map for map controls.

The main ZIP includes `mods\survey_design\docs\GUIDE.pdf`. The [optional Python tools](tools/README.md) are available separately on the [Nexus Files tab](https://www.nexusmods.com/dirttown/mods/397?tab=files).

## Upgrading to 1.0

[Back up your save and settings first](docs/GUIDE.md#upgrade-from-0933). Keep `mod_configs\survey_design.ini` and `mod_configs\survey_design\` with your save backup. Replace the old ZIP. For 0.8.0 or earlier, extract over the old folder so the first launch can move your files.

- **Check your keys.** Older settings can keep **Numpad .** for the key card and **Numpad +** for contour tracking. The new defaults are **Ctrl+K** and **Ctrl+T**.
- **Choose a design source.** Existing roads and pads stay in Game stakes. In solo play, close the map and press **Ctrl+F6** to switch to a [separate S&D project](docs/GUIDE.md#independent-sd-elements-solo-preview). Press it again to return.
- **Check the blade.** Use the game's Hold Grade for game stakes. For [experimental S&D tracking](docs/GUIDE.md#74-sd-contour-tracking-ctrlt), select an S&D road and stop with the whole blade on it. Release game Hold Grade before pressing **Ctrl+T**. The blade can move immediately. Game Hold Grade takes priority.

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
