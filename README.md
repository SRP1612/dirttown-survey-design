# Survey and Design for Dirt Town

Draw a haul road to your yard on Dirt Town's contour map. Check its grade and bank before digging, then measure the cut and fill left after each pass. Keep your wooden **Game stakes** layout and try a second layout in **S&D points** on the same solo site. Switch between them on the map or with **Ctrl+F6**. Civil 3D is optional.

[Download on Nexus Mods](https://www.nexusmods.com/dirttown/mods/397) · [GitHub Releases](https://github.com/SRP1612/dirttown-survey-design/releases) · [Website](https://srp1612.github.io/dirttown-survey-design/) · [Discord](https://discord.gg/euJyEn5FG)

**Release build 1.0.0.0 is in testing.** The download links above lead to published builds. For an installed release, use the guide in that version's ZIP.

[Choose the right design source](docs/GUIDE.md#choose-a-design-source) · [Upgrade from 0.9.3.3](docs/GUIDE.md#upgrade-from-0933) · [Recover a project](docs/GUIDE.md#recover-a-project) · [Check a partial undo](docs/GUIDE.md#when-undo-skips-a-stake)

## Start on site

1. **Lay out a pad.** In a named solo save, press **Ctrl+M**, select **S&D points** on the map and choose **Edit > Draw > New pad**. Choose **2 corners** and **Level**. The first click sets the height. The opposite corner completes the rectangle. To plant wooden stakes instead, follow the [Game stakes quick start](docs/GUIDE.md#2-quick-start-your-first-level-pad-in-5-minutes).
2. **Fit an approach in S&D points.** Enable **Road curves**, then end a road on or inside the pad. Select that endpoint and choose **Edit > More > Join pad**. Click **+5 m** or **−5 m** to change the approach length in one step, or **Auto** to refit it. Open **Profile** to see the grades and **Layers > Bank Diagram** to see how a bend banks into the turn. [Plan a solo road and yard](docs/GUIDE.md#plan-a-solo-road-and-yard-in-sd-points).
3. **Check the job.** **Ctrl+O** toggles the world overlay. Read **HERE** on the survey slip for cut or fill under you. Use **Ctrl+B** to measure remaining cut and fill and **Ctrl+Shift+B** to also see original quantities and the net balance. [Track remaining work after each pass](docs/GUIDE.md#remaining-work-and-grade-completion).

In **Game stakes**, use **Manual path** and **Connect** to set links in the mod's map and overlay. Use **Properties** to set a whole-road width and narrow a single leg. Dirt Town's grid and Hold Grade use the game's road order. [Connect a branch](docs/GUIDE.md#connect-a-branch-in-the-same-colour) · [Set road widths](docs/GUIDE.md#set-road-and-leg-widths).

[Player guide](docs/GUIDE.md) · [Shortcut reference](docs/KEYS.md) · [Changelog](CHANGELOG.md)

## Quick install

| Dirt Town 0.2.0 | Survey and Design | Mod Loader |
|---|---|---|
| Public `25c710534b58` | Main ZIP | 4.0.5 release target. Packaged preview gameplay was tested on 4.0.6. |
| staging3, Dec 17, 2026 · Steam `27489676` · `6b14b4017d86` | [Optional `survey_design-0.9.3.3-staging3.zip` on Nexus](https://www.nexusmods.com/dirttown/mods/397?tab=files) | 4.0.6 |
| staging3, Dec 19, 2026 · Steam `27535554` · `8bc760ee0dcf` | **Unsupported** | 4.0.6 skips native plugins on this build. |

Check the `game:` line near the top of `<game folder>\mods\modloader.log` after launch. Use the December 17 ZIP's included guide for its controls. **Independent S&D blade tracking in 1.0 is public-only.** [Loader compatibility test record](dev/TESTING.md#player-compatibility-checks).

1. Back up your save and close the game. Install Dirt Town Mod Loader from [Nexus](https://www.nexusmods.com/dirttown/mods/87) or [GitHub](https://github.com/veilednet/DirtTownModLoader).
2. Put `survey_design-<version>.zip` intact in `<game folder>\mods\`. For a folder install, extract into `<game folder>\`. Keep only one installed copy.
3. Load a site. Turn on Num Lock for keypad edits. The key card defaults to **Ctrl+K** in 1.0 and **Numpad .** in the optional staging ZIP. Press **F1** inside the map for map controls.

The main ZIP includes `mods\survey_design\docs\GUIDE.pdf`. The [optional Python tools](tools/README.md) are available separately on the [Nexus Files tab](https://www.nexusmods.com/dirttown/mods/397?tab=files).

## Upgrading to 1.0

Close Dirt Town. Back up your game save, old mod, `mod_configs\survey_design.ini` and the whole `mod_configs\survey_design\` folder together, plus your custom output folder if you set one. Replace the old ZIP and open a copy of a familiar site first. For 0.8.0 or earlier, extract over the old folder so first launch can move your files. [Upgrade and rollback guide](docs/GUIDE.md#upgrade-from-0933).

- **Check your keys.** Older settings can keep **Numpad .** for the key card and **Numpad +** for the `follow curves` action. The new defaults are **Ctrl+K** and **Ctrl+T**. In 1.0, `follow curves` controls experimental S&D tracking.
- **Check the highlighted source.** **Game stakes** uses the wooden stakes in your game save. **S&D points** opens a separate project for that solo save. An empty project is normal until your first edit. The save remembers your choice. If you configured a read-only design file, the left-hand source returns to that file. Equipped **Grade Sticks** still edit wooden stakes in either source. Stow them to use the mod's radial and on-foot editing keys. Check the source before clearing stakes or confirming a replacement import.
- **Use a fresh name for Save As.** The mod copies the existing project and source choice to a fresh slot and keeps the original files. On an occupied slot, S&D protects the destination project and source choice. Dirt Town handles any overwrite of the game save itself. If the slip says **Save before exit** or **Save As new name**, use a fresh name. Give Save As a few seconds and check for **Saved project** and the destination's `_points.sdpoints` file before editing again or closing the game. [How projects save](docs/GUIDE.md#independent-sd-elements-solo-preview).
- **Sharing a PC?** Choose a different `output folder` for each Dirt Town profile before launching it. Profiles with the same site and save name can otherwise share project and road settings.
- **Roll back from a matched backup.** Close Dirt Town and restore the old mod, matching game save, INI and output files together. Keep any newer work separately first. Restoring just an older game save to the same slot keeps the current linked S&D project. Editing a bend with 0.9.3.3 can discard banks over 30% and per-leg widths saved by 1.0.
- **Try tracking from a standstill.** This experimental feature is for the stock dozer and supported D11 in solo play on public build `25c710534b58`. Enable **Road curves** and **S&D tracking** under **Roads & Banking**. The old INI setting `blades follow curves` controls that option. Select an S&D road and stop with the whole blade on it. Release game Hold Grade before pressing **Ctrl+T**. The blade can move immediately. Press **Ctrl+T** to end the test. If you use manual blade input or pause with **Esc**, check that the slip shows **OFF** before rearming. [Experimental tracking controls](docs/GUIDE.md#74-sd-contour-tracking-ctrlt).

## Building

`mod\build.bat` builds the DLL with Visual Studio 2022 and expects the Mod Loader source in
`..\DirtTownModLoader-4.0.1`, next to this folder (its `sdk\` headers, Dear ImGui and `tools\vsenv.bat`).
Get the source from the [v4.0.1 release](https://github.com/veilednet/DirtTownModLoader/releases/tag/v4.0.1) and unpack it there.

`mod\build.bat install` also copies it into the game (game closed). `package.bat`
makes the mod and tools ZIPs in `dist\` and builds `docs\GUIDE.pdf` with
`docs\build_manual.py` (Python 3 and Edge or Chrome). Changes are in `CHANGELOG.md`.

## Updating the guide

Edit `docs/GUIDE.md` and run `python docs/build_manual.py --html-only`. Commit the generated
`docs/GUIDE.html` with the Markdown and any new screenshots so GitHub Pages stays in sync.
Omit `--html-only` to rebuild the release PDF too.

## Development notes

`dev\` holds the status notes (`HANDOFF.md`), roadmap (`PLAN.md`), in-game test checklist (`TESTING.md`) and research on the game's internals (`research\`).

## Credits

Built on the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) by veilednet (MIT licence).
`mod\src\dt_game.h` reuses its ground-height and camera lookups for the game builds it supports.

## Licence

MIT, see `LICENSE`. `mod\src\dt_game.h` includes work from the Dirt Town Mod Loader, MIT, Copyright (c) 2026 veilednet.
