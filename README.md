# Survey and Design for Dirt Town

Plan roads and pads on Dirt Town’s contour map, then measure cut and fill after each pass. Choose **Game stakes** to edit the wooden stakes in your save or use Dirt Town’s Hold Grade. Choose **S&D points** for a separate solo project that starts blank. **Ctrl+F6** switches layouts without copying anything.

[Download on Nexus Mods](https://www.nexusmods.com/dirttown/mods/397) · [GitHub Releases](https://github.com/SRP1612/dirttown-survey-design/releases) · [Website](https://srp1612.github.io/dirttown-survey-design/) · [Discord](https://discord.gg/euJyEn5FG)

**Release build 1.0.0.0 is in testing.** The download links above lead to published builds. For an installed release, use the guide in that version's ZIP.

[Choose the right design source](docs/GUIDE.md#choose-a-design-source) · [Upgrade from 0.9.3.3](docs/GUIDE.md#upgrade-from-0933) · [Recover a project](docs/GUIDE.md#recover-a-project) · [Check a partial undo](docs/GUIDE.md#when-undo-skips-a-stake)

## Quick start with the radial menu

On a solo site, get out of your machine, close the map and **stow Grade Sticks**. They always edit wooden stakes. Check the survey slip (**Ctrl+U** if hidden) and switch to **S&D points** with **Ctrl+F6** if needed.

1. **Start a road.** Press **Numpad −** to clear any previous destination. Hold **R**, point down to **Place** and release. Left-click **New** on the second wheel to place a point at your feet.
2. **Walk a few metres.** Hold **R** and release over **Place** again. Press **Ctrl+O** if the road is hidden.
3. **Try a height change.** Look back at the first point. Tap **R** on the gold ring to select it. Hold **R**, hover over **Height**, check the point ID and scroll up one notch. Release to close. **Ctrl+Z** undoes the change.

Return from a wedge to the centre and release to cancel before scrolling. Scroll edits take effect immediately. **Ctrl+K** shows your bindings. [All radial controls](docs/GUIDE.md#on-foot-radial-menu) · [Watch how to cancel](https://srp1612.github.io/dirttown-survey-design/#radial)

## Draw a yard on the map

1. **Draw a yard.** Stow your Grade Sticks. Press **Ctrl+M**, choose **S&D points**, then **Edit > Draw > New pad > 2 corners > Level**. Click the first corner to set the height and the opposite corner to finish.
2. **Fit the approach.** With **Road curves** on, end a road inside the pad. Select that endpoint and choose **Edit > More > Join pad**. Check **Profile**.
3. **Check the work.** Use **Ctrl+O** for the overlay. Read **HERE** on the slip. Press **Ctrl+B** for remaining quantities.

[Change several heights](docs/GUIDE.md#selecting-and-editing-several-sticks) · [Build a T-junction](docs/GUIDE.md#start-a-branch-at-a-trunk-point) · [Choose a transition](docs/GUIDE.md#choose-a-transition) · [Plant an S&D pad as game stakes](docs/GUIDE.md#plant-a-project-pad-as-game-stakes)

[Player guide](docs/GUIDE.md) · [Shortcut reference](docs/KEYS.md) · [Changelog](CHANGELOG.md)

## Quick install

**New install on public build `8bc760ee0dcf`?** [S&D Complete](docs/GUIDE.md#sd-complete) integrates S&D into [veilednet’s Dirt Town Mod Loader 4.0.6](https://github.com/veilednet/DirtTownModLoader/tree/54050090540446b4ae940fe5c09e8b56c46ae1fd). One `version.dll` provides both. In-game testing is pending. Back up your site, close Dirt Town, extract the Complete preview ZIP into the game folder and run `Install.cmd` in the new subfolder. Use the game station for deliveries. F10 is unavailable on this build.

**Already have Mod Loader?** Unmodified 4.0.6 skips native plugins on this build. Use Complete or standalone until your loader supports Steam 27535554. Keep your previous loader and S&D plugin outside the game folder for rollback. Disable a previous preview with its own `Disable.cmd`.

### Regular plugin

| Dirt Town 0.2.0 | Survey and Design | Mod Loader |
|---|---|---|
| Public 8bc760ee0dcf (Steam 27535554) | S&D 1.0 preview | Requires a loader with support for this exact build. |

Older builds cannot run this preview. Check the game ID in `mods\modloader.log`. [Compatibility checks](dev/TESTING.md#player-compatibility-checks).

1. Back up your save and close the game. Check that your loader supports native plugins on this build.
2. Put `survey_design-<version>.zip` intact in `<game folder>\mods\`. For a folder install, extract into `<game folder>\`. Keep only one installed copy.
3. Load a site. Turn on Num Lock for keypad edits. The key card defaults to **Ctrl+K** in 1.0. Press **F1** inside the map for map controls.

The main ZIP includes `mods\survey_design\docs\GUIDE.pdf`. The [optional Python tools](tools/README.md) are available separately on the [Nexus Files tab](https://www.nexusmods.com/dirttown/mods/397?tab=files).

## Upgrading to 1.0

Close Dirt Town. Back up your game save, old mod, `mod_configs\survey_design.ini` and the whole `mod_configs\survey_design\` folder together, plus your custom output folder if you set one. Replace the old ZIP and open a copy of a familiar site first. For 0.8.0 or earlier, extract over the old folder so first launch can move your files. [Upgrade and rollback guide](docs/GUIDE.md#upgrade-from-0933).

- **Check the source.** Stow Grade Sticks before working in S&D points. The equipped tool always edits wooden stakes.
- **Check your keys.** Your INI may retain **Numpad .** and **Numpad +** for the key card and experimental tracking. New defaults are **Ctrl+K** and **Ctrl+T**. [Tracking can move the blade immediately](docs/GUIDE.md#74-sd-contour-tracking-ctrlt).
- **Back up both layouts.** Dirt Town autosaves the wooden stakes. S&D writes [project edits](docs/GUIDE.md#independent-sd-elements-solo-preview) separately. Restoring the game save alone leaves the current project in place. Set a separate `output folder` for each profile on a shared PC.

## Report a bug

[Open an issue](https://github.com/SRP1612/dirttown-survey-design/issues) with your game build, S&D version, edition and steps to reproduce the problem. If it happens in game, press **F8**, then **Esc > OPEN DUMPS FOLDER**.

The ZIP can contain your account ID, screenshots and logs. [Review it for private details](docs/GUIDE.md#103-f8-debug-dumps-and-bug-reporting) before you [upload it privately to Stickypow via Dropbox](https://www.dropbox.com/request/gxbbn5achicwwceaolnk). Uploads are optional. Include the dump date and time in your report and keep the ZIP and full filename out of public posts.

## Building

Use Visual Studio 2022 or newer with Desktop development with C++ and a Windows SDK containing DXC. The SDK headers, Dear ImGui and build helper are included in `mod\vendor`. No sibling loader checkout is needed.

- `mod\build.bat both` rebuilds the regular plugin and standalone edition from the same checkout without installing either.
- `mod\build.bat` builds the regular plugin in `mod\build\survey_design.dll`.
- `mod\build.bat complete` links S&D into the full loader. The first run fetches the pinned upstream source with Git. `mod\complete\loader.patch` applies to a clean staged copy. Run `mod\tests\complete_smoke.bat` for offline loader checks. After building Complete and the regular plugin, run `python -I docs\build_manual.py` then `python -I mod\complete\package.py`. Both ZIPs go to `dist\preview\integrated`. Test installation in isolation with `python -I mod\tests\complete_install.py`.
- `mod\build.bat standalone` builds `mod\build\standalone\version.dll` for the standalone installer. Python 3.11+ embeds the settings from `mod\mod.toml`. Never copy this DLL over another loader.
- After both builds, run `mod\tests\standalone_smoke.bat` with the path to the public `dirttown.exe` if outside the default Steam folder. The tests use a private in-memory copy of the executable and a simulated plugin host.
- `python -I mod\standalone\preview.py` puts separate test ZIPs in `dist\preview`. Rebuild both DLLs first. Run `python -I mod\tests\standalone_install.py` to package and check installation in a temporary folder. The regular release packaging stays plugin-only.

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

Built on the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) by veilednet (MIT licence). Complete is an independent fork of 4.0.6 with S&D built in. The download includes the original licence notices. Thank you to veilednet for the loader, SDK and F10 spawner.
`mod\src\dt_game.h` reuses its ground-height and camera lookups. The standalone runtime adapts the event, input, settings, player, ImGui and Windows forwarding code from [v4.0.6](https://github.com/veilednet/DirtTownModLoader/tree/54050090540446b4ae940fe5c09e8b56c46ae1fd). It does not scan for plugins or include the loader's spawner or script extensions. The same source supplies the SDK, Dear ImGui 1.92.9 docking and Visual Studio setup helper.

## Licence

MIT, see `LICENSE`. `mod\src\dt_game.h` includes work from the Dirt Town Mod Loader, MIT, Copyright (c) 2026 veilednet.
