# Survey and Design for Dirt Town · Windows development build

**Universal Windows builds (development)** · Choose one edition for Steam public **27535554** or staging5 **27700264**. Keep that edition installed when switching between these two builds. Close Dirt Town and back up saves and S&D data before switching. Check other mods separately. On staging5, watch the stock dozer blade directly. Its full-down warning is available on public only.

**Grading a bend?** Open **Ctrl+M > Game stakes > Edit** and select the corner. Scroll down in **Point > More tools** to **Place Curve Stakes**. This plants stakes immediately. Keep the guide road, check the new grid and select the grading colour in Dirt Town. [See the two colours](docs/GUIDE.md#guide-road-and-real-road).

**Every work site needs STD.** Find **Survey To Design** on Nexus and **Survey and Design** in Dirt Town. Fit a haul road around the yard, check whether your truck can make the turn and see how much fill the low corner needs. After a pass, refresh Quantities to find the work that’s left.

[Getting Started](https://srp1612.github.io/dirttown-survey-design/quick-start.html) · [Illustrated guide](docs/GUIDE.md) · [简体中文入门指南（部分译本）](https://github.com/SRP1612/dirttown-survey-design/blob/main/docs/GUIDE.zh-CN.md) · [Website](https://srp1612.github.io/dirttown-survey-design/) · [Keys](docs/KEYS.md) · [Changes](CHANGELOG.md) · [Discord](https://discord.gg/euJyEn5FG)

**Shared points beta based on 1.5.0.0** · [GitHub downloads](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.5.0.0) · [Nexus Mods](https://www.nexusmods.com/dirttown/mods/397?tab=files) · [Illustrated guide online](https://srp1612.github.io/dirttown-survey-design/GUIDE.html).

[![Seven road points form a loop around a yard on the contour map. Watch three playtest examples.](docs/images/road_loop.jpg)](docs/media/worksite.mp4)

[Watch the 16-second reel](docs/media/worksite.mp4) · [Close a loop](docs/GUIDE.md#loop-roads-ctrlnum7) · [Narrow one leg on foot](docs/GUIDE.md#adjust-one-leg-on-foot) · [Ride the lakeside route](docs/media/ride.mp4)

## Standalone or Complete?

**Choose one edition per PC.** Both include every S&D tool and work with Steam Workshop mods.

- **Standalone** for S&D alone or mods that Dirt Town loads directly.
- **Complete** if another mod needs Dirt Town Mod Loader. It includes the loader.

**Playing multiplayer?** Each player who wants S&D downloads their own copy. Never exchange `version.dll`. For manual sharing, [send a read-only `.sdsync` snapshot](docs/GUIDE.md#send-or-open-a-multiplayer-snapshot).

**Survey slip.** **Ctrl+Shift+Home** cycles [Full, Lite and Minimap only](docs/GUIDE.md#survey-slip). **Ctrl+Home** hides or restores the slip. Steam crews on the same build can try experimental [File > Auto sync](docs/GUIDE.md#automatic-sync-on-steam) in Game stakes. If the designs differ after reconnecting, please tell me what the host and guest each see for MATCH, revision and Original HOST.

**Shared points beta.** Back up first and use a disposable project. On each PC, open **Ctrl+M > S&D points > Multiplayer**. Choose **Share my project this session** to show your work. Editing someone else’s points needs their permission. **Game stakes** Auto sync works separately. Read **BETA.txt** in this ZIP for the two-player test. Use the beta guide supplied with the announcement. The public guide covers the released version.

**Plan a road in 1.5.** Use **Layers > Satellite** to trace existing gravel. [Widen one side](docs/GUIDE.md#set-road-and-leg-widths) and set a taper distance for the approach. Check both edges in Profile with Bank diagram open.

**Bake for Hold Grade.** On a solo site, [preview the road](docs/GUIDE.md#plant-a-project-pad-as-game-stakes). Check the orange area and any overlap or replacement before planting. Lock colours you want to keep. Compare the game grids at the join. Your S&D points stay private unless you opt in.

**Experimental tracking.** Check **TARGET** on the slip with the blade over the design and Hold Grade off. **Ctrl+T** can move the blade immediately. Tracking can continue across a single matching road end. Choose **Selected only** to stay on one design. In multiplayer you can [track your own roads and pads](docs/GUIDE.md#track-together-in-multiplayer) even if the host plays without S&D.

**Before upgrading**, back up your save and S&D data together. Keep the originals for rollback. Custom tapers use format 16 and need 1.5.0.0 or later. Earlier formats also have limits for uneven widths, crowns, custom crossfall and Rough grading. If a design goes missing, open **S&D points > File > Import > Recovery** and preview it before adding a copy.

**Experimental guest placement.** Join a host running plain Dirt Town and [try placing one Game stake](docs/GUIDE.md#guest-experience). Agree on a colour, work on a copy and ask the host to check the result. Live replication is unverified. Interrupted moves can leave a duplicate stake. Check both PCs and reload before editing again. Ask the host to split roads.

**Turn checks.** Preview a vehicle and trailer in **Layers > Vehicles**. Compare both directions with **Flip route** and allow extra room. [Watch a turn](https://srp1612.github.io/dirttown-survey-design/quick-start.html#turn).

**From the cab.** Press **Ctrl+F2** past Lines only to [follow the centreline](docs/GUIDE.md#detail-modes-ctrlf2), then again to see cut and fill. For a delivery, select two points on an open road and open [Quantities > Earthwork report](docs/GUIDE.md#earthwork-report). The [Simplified Chinese preview](docs/GUIDE.md#map-settings) now covers more map controls and survey readings.

**After grading.** After a pass, open [Quantities](docs/GUIDE.md#check-what-is-left-after-a-pass) and read **Ground change beyond tolerance**. A narrow strip can fall between samples. Choose **Refresh quantities** even if the count is zero.

### Install Standalone or Complete

1. Close Dirt Town and extract the ZIP in Downloads (**Extract All** on Windows).
2. In Steam, right-click **Dirt Town > Manage > Browse local files**.
3. **Updating or already see `version.dll`?** Stop. Follow the update steps in `README.txt`. Never overwrite it.
4. Copy **only `version.dll`** from the extracted folder next to `dirttown.exe`. Leave the ZIP and folder in Downloads.
5. **Linux (Proton) only.** In Steam, right-click **Dirt Town > Properties > General** and set **Launch Options** to `WINEDLLOVERRIDES="version=n,b" %command%`. [Keep existing options](docs/GUIDE.md#install-steps) with variables before one `%command%` and game arguments after it.
6. Load a site and press **Ctrl+M** to open the map.

**Downloaded the [plugin only](docs/GUIDE.md#regular-plugin)?** With Dirt Town Mod Loader 4.1.7, put the **unopened plugin ZIP** in the game's `mods` folder. Skip this if you chose Standalone or Complete.

Earlier downloads must match the branch and build on their label. [Civil 3D tools](tools/README.md) are optional.

### Match your game build

Every version here is for Dirt Town 0.2.0, so match the **Steam build**. In Steam, right-click **Dirt Town > Properties > Updates** and read **Build ID**. Back up your save and S&D data before switching versions or branches.

| S&D version | Steam branch | Steam build | Game ID | Mod Loader |
|---|---|---|---|---|
| **1.5.0.0 (latest)** | public | 27535554 | `8bc760ee0dcf` | 4.1.7 |
| 1.4.0.0 – 1.4.0.1 | public | 27535554 | `8bc760ee0dcf` | 4.1.7 |
| 1.1.0.0 – 1.3.0.0 | public | 27535554 | `8bc760ee0dcf` | 4.1.1 |
| 1.0.0.0 – 1.0.0.1 | public | 27535554 | `8bc760ee0dcf` | 4.0.6 fork |
| 0.6.0 – 0.9.3.3 | public | 27366926 | `25c710534b58` | 4.0.1 or later |
| 0.5.0 and older | public | not recorded | `5c25db8fe242` | 3.0.0 |
| 1.4.0.0 – 1.4.0.1 | staging5 | 27700264 | `d92831bb5c11` | 4.1.7 |
| 1.4.0.0 – 1.4.0.1 | staging4 | 27634278 | `778e4f870e24` | 4.1.7 |
| B033.6 (beta) | staging4 | 27634278 | `778e4f870e24` | 4.1.4 |
| 0.9.3.3-staging3 | staging3 | 27489676 | `6b14b4017d86` | 4.0.6 |

From 1.0.0.0, **Mod Loader** shows the version included in Complete. Standalone needs none. Plugin needs a compatible loader. The original Mod Loader 4.0.6 cannot load the 1.0.0.x plugin on Steam build 27535554.

**Earlier downloads** · The published 1.5.0.0 release is public only. The separate 1.4.0.1 staging5 download still requires staging5. Staging4 no longer gets updates. Its last versions are Complete and Plugin 1.4.0.1 and Standalone 1.4.0.0.

## Before opening an old save

**Old save? Test a copy first.** Dirt Town can autosave wooden stake edits. S&D writes its projects separately. Restoring the game save alone can leave a newer road on older terrain.

Close Dirt Town. Back up the save, old mod, `mod_configs\survey_design.ini`, all of `mod_configs\survey_design\` and any custom output folder. Restore them together. [Upgrade from 0.9.3.3](docs/GUIDE.md#upgrade-from-0933) · [Recover a project](docs/GUIDE.md#recover-a-project)

## Quick start on a new solo site

Stow **Grade Sticks**. The equipped game tool always edits wooden stakes. Check the highlighted **Design source** on the map or survey slip (**Ctrl+Home**).

- **Game stakes** edits the wooden stakes in your save. Use it for Dirt Town’s Hold Grade or multiplayer.
- **S&D points is experimental.** Try another route in a separate project. It starts blank and saves separately.

**Ctrl+F6** switches layouts without copying points. If your stakes seem to be missing, switch back to **Game stakes** before placing anything.

1. Press **Ctrl+M**. Choose **Game stakes** and **Edit > Draw > New pad**. Pick an empty colour, **2 corners** and **Level**.
2. Click once to set the height. Move diagonally. Click again to plant all four corners.
3. Close the map and walk onto the pad. Read **HERE** on the slip. **CUT** means remove dirt. **FILL** means add it. **Ctrl+B** shows quantities.

[Grade a bend with game stakes](docs/GUIDE.md#guide-road-and-real-road) · [Draw your first road](docs/GUIDE.md#your-first-road-on-the-map) · [Check a turn](docs/GUIDE.md#check-a-turn-before-widening-the-road) · [See the two clicks](https://srp1612.github.io/dirttown-survey-design/#start) · [Try the radial menu](docs/GUIDE.md#quick-start-with-the-radial-menu) · [Connect four pads](docs/GUIDE.md#connect-four-pads) · [Check progress](docs/GUIDE.md#remaining-work-and-grade-completion)

## Before driving

**Also available since 1.1.0.0.** Shape a pad around a road and adjust its interior without moving the boundary. Use [Road tools](docs/GUIDE.md#adjust-one-leg-on-foot) on foot or [copy a design to Game stakes](docs/GUIDE.md#copy-between-game-stakes-and-sd-points). In co-op, [share a read-only snapshot](docs/GUIDE.md#send-or-open-a-multiplayer-snapshot) to show guests the curves and banking. Sharing is experimental. Send a fresh file after edits.

**Map controls.** View lets you inspect a design. Switch to Edit to change it, import, confirm a bake or undo. Right-click empty ground to clear a selection.

**Controller shortcuts.** Add an optional [joystick or controller shortcut](docs/GUIDE.md#joysticks-and-controllers) to an action in **Controls & bindings**. Pick a spare button while parked. Hardware support is experimental, and the game can respond to the same button.

Open **Map > Keys F1 > Controls & bindings**. [First-run migration](docs/GUIDE.md#upgrade-from-0933) moves six old shortcuts off excavator controls when the new bindings are free. Older settings may keep **Numpad .** for the key card and **Numpad +** for tracking. The defaults are **Ctrl+End** and **Ctrl+T**.

- Use Dirt Town’s **Hold Grade** for wooden stakes. For [experimental solo tracking](docs/GUIDE.md#sd-contour-tracking-ctrlt), select an S&D road or pad and release Hold Grade. In multiplayer, [track Game stakes or your own and shared S&D points](docs/GUIDE.md#track-together-in-multiplayer) with Hold Grade off. In solo play the stock dozer can [keep both on](docs/GUIDE.md#hold-grade-and-sd-tracking-together). The blade can move immediately. A [pass plan](docs/GUIDE.md#deep-cuts-in-steps) sets a temporary target across the road and its joined surfaces.
- The [stock digging bucket](docs/GUIDE.md#excavator-buckets) brakes cutting inputs near the target. If you swing back **BELOW GRADE**, raise the boom manually. Supported fixed buckets can also follow grade. [Tool calibration](docs/GUIDE.md#calibrate-a-vehicle-or-attachment) is optional.

## Report a bug

[Open an issue](https://github.com/SRP1612/dirttown-survey-design/issues) with your game build, S&D version, edition and steps to reproduce the problem. If it happens in game, press **F8**, then try **Esc > OPEN DUMPS FOLDER**. On Linux, [find and bookmark the Proton dumps folder](docs/GUIDE.md#f8-debug-dumps-and-bug-reporting).

The ZIP can contain your account ID, screenshots and logs. [Review it for private details](docs/GUIDE.md#f8-debug-dumps-and-bug-reporting) before you send it in a private Discord DM to Stickypow2821 (username `stickypow_2821`). Sending it is optional. Include the dump date and time in your report and keep the ZIP and full filename out of public posts.

## Building

Use Python 3.11+, Visual Studio 2022 or newer with Desktop development with C++ and a Windows SDK containing DXC. The SDK headers, Dear ImGui and build helper are included in `mod\vendor`. No sibling loader checkout is needed.

- `mod\build.bat all` builds all three editions. Standalone and Complete share one fresh S&D object in this invocation. Run both smoke checks afterwards.
- `mod\build.bat both` rebuilds the regular plugin and standalone edition from the same checkout without installing either.
- `mod\build.bat` builds the regular plugin in `mod\build\survey_design.dll`.
- `mod\build.bat complete` links S&D into the full loader. The first run fetches the pinned upstream source with Git. `mod\complete\loader.patch` applies to a clean staged copy. Run `mod\tests\complete_smoke.bat` for offline loader checks. After building Complete and the regular plugin, run `python -I docs\build_manual.py` then `python -I mod\complete\package.py`. Both ZIPs go to `dist\preview\integrated`. Test installation in isolation with `python -I mod\tests\complete_install.py`.
- `mod\build.bat standalone` builds `mod\build\standalone\version.dll` for the Standalone edition. Python 3.11+ embeds the settings from `mod\mod.toml`. Never copy this DLL over another loader.
- After both builds, run `mod\tests\standalone_smoke.bat` with the path to the public `dirttown.exe` if outside the default Steam folder. The tests use a private in-memory copy of the executable and a simulated plugin host.
- `python -I mod\standalone\preview.py` puts separate test ZIPs in `dist\preview`. Rebuild both DLLs first. Run `python -I mod\tests\standalone_install.py` to package and check installation in a temporary folder.

`release.bat build` builds and smoke-tests the plugin, Standalone and Complete. It runs `package.bat` to rebuild both guides and stage five ZIPs in `dist\`, including the optional tools and Simplified Chinese guide. It does not install or publish them. See the [release handbook](dev/RELEASING.md). Only `mod\build.bat install` copies the plugin into the game.

Run `mod\tests\run_tests.bat` for native regression checks. Up to six compilers, then up to six tests, run at once by default. The map window's cases run in separate processes. Set `SD_TEST_JOBS=2` for a lighter load. After changing how the mod stores or edits points, also run `mod\tests\memory_tests.bat`. It repeats the tests with a memory checker and takes a few minutes. Timing checks run alone at the end. Keep other builds out of the same checkout until it finishes.

Builds reuse Dear ImGui objects from `%LOCALAPPDATA%\SurveyDesign\BuildCache`. The cache separates compiler, SDK, flags, configuration and source inputs. Set `SD_BUILD_CACHE` to a different absolute directory for a cold run or use `SD_BUILD_CACHE=off` to disable reuse. Removing this cache between runs is safe.

## Updating the guide

Edit `docs/GUIDE.md` and run `python docs/build_manual.py --html-only`. Commit the generated
`docs/GUIDE.html` with the Markdown and any new screenshots so GitHub Pages stays in sync.

Keep translated instructions and Chinese screenshots in [the Simplified Chinese supplement](https://github.com/SRP1612/dirttown-survey-design/blob/main/docs/GUIDE.zh-CN.md).
Run `uv run --with pymupdf docs/build_zh_guide.py` to build `dist/preview/guides/Survey-and-Design-zh-CN.zip` locally.
Extract it before opening the PDF, illustrated HTML or bilingual interface reference.
Every public release builds `survey_design-guide-zh-CN-<version>.zip` separately from the game packages.
Look for it in GitHub release assets or, for Nexus releases, under Optional Files. It contains documentation only.
Omit `--html-only` to rebuild the release PDF too.

## Development notes

`dev\` holds the current state (`HANDOFF.md`), roadmap (`ROADMAP.md`), in-game test checklist (`TESTING.md`), release process (`RELEASING.md`) and research on the game's internals (`research\`). Finished plans and reviews are in `dev\archive\`.

## Credits

Shared Points adapts two multiplayer techniques with permission from **smallloopworks (Small Loop Works)**, author of [Dirt Town Multiplayer Optimizations 0.2.8](https://github.com/RaresKeY/dirt-town-mods/tree/af492dea406ed40c526b6dff4f880315b0585434/mods/multiplayer-optimizations). The sender adjusts each player's transfer rate using the [terrain sync budget](https://github.com/RaresKeY/dirt-town-mods/blob/af492dea406ed40c526b6dff4f880315b0585434/mods/multiplayer-optimizations/src/mp_terrain_opt.h#L157-L167) and clears a replaced connection's state following the [slot cleanup logic](https://github.com/RaresKeY/dirt-town-mods/blob/af492dea406ed40c526b6dff4f880315b0585434/mods/multiplayer-optimizations/src/mp_cap_16p.h#L603-L613). S&D uses its own Steam messages. Neither their SDK nor their mod is required.

Complete builds S&D into [Dirt Town Mod Loader 4.1.7](https://github.com/veilednet/DirtTownModLoader/tree/f60fa7cb5d05145b75dde9f7ba62a5d00a8ec115) by veilednet (MIT licence). The download includes the original licence notices. Thank you to veilednet for the loader, SDK and F10 spawner.
`mod\src\dt_game.h` reuses its ground-height and camera lookups. The standalone runtime adapts the event, input, settings, player, ImGui and Windows forwarding code from [v4.0.6](https://github.com/veilednet/DirtTownModLoader/tree/54050090540446b4ae940fe5c09e8b56c46ae1fd). It does not scan for plugins or include the loader's spawner or script extensions. The same source supplies the SDK, Dear ImGui 1.92.9 docking and Visual Studio setup helper.

## Licence

MIT, see `LICENSE`. `mod\src\dt_game.h` includes work from the Dirt Town Mod Loader, MIT, Copyright (c) 2026 veilednet.
