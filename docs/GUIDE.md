# Survey and Design — Guide

**Survey and Design** (version `1.0.0.0`) lets you plan an access road and level yard on Dirt Town's contour map, see the target grade in the world and measure the dirt left to move. This guide covers Dirt Town `0.2.0` public build `25c710534b58`.

> **Development preview.** These controls apply to 1.0.0.0 on the public branch. Some pictures show earlier controls. For a released build, use the guide in its ZIP. On staging3, [check your exact build](#what-you-need) first.

- **New to the mod?** [Install it](#1-installation--first-launch) and [level your first pad](#2-quick-start-your-first-level-pad-in-5-minutes).
- **Upgrading from 0.9.3.3?** [Back up your site and check the new controls](#upgrade-from-0933).
- **Missing a layout?** [Check the active source](#choose-a-design-source) or [recover a project](#recover-a-project).
- **Planning a solo job?** [Draw an approach and yard](#plan-a-solo-road-and-yard-in-sd-points), [branch a road](#start-a-branch-at-a-trunk-point) or [join a pad](#join-a-road-to-a-pad).
- **Building a road?** [Set the grade](#draw-a-road-and-control-its-grade), [set road and leg widths](#set-road-and-leg-widths), then [check the profile](#road-profile) for steep sections.
- **Already digging?** [Read the survey slip](#3-the-survey-slip-hud) and [measure the work left](#remaining-work-and-grade-completion).
- **Working in Civil 3D?** [Export a survey and bring a design back into Dirt Town](#11-civil-3d-integration).

![Game stakes on Flower Hill. The highlighted source on the slip tells you which layout you are working on.](images/sd_source_stakes.jpg)

> **Quick tips:**
> - Keep **Num Lock ON** — most shortcuts live on the numpad.
> - The default **Ctrl+K** opens your live key card. In the map, use **KEYS** or **F1**.

## Contents

1. [Installation & First Launch](#1-installation--first-launch)
   - [Upgrade from 0.9.3.3](#upgrade-from-0933)
2. [Quick Start: Your First Level Pad in 5 Minutes](#2-quick-start-your-first-level-pad-in-5-minutes)
   - [Plan a solo road and yard in S&D points](#plan-a-solo-road-and-yard-in-sd-points)
3. [The Survey Slip (HUD)](#3-the-survey-slip-hud)
   - [Independent S&D elements](#independent-sd-elements-solo-preview)
   - [On-foot radial menu](#on-foot-radial-menu)
4. [The World Overlay](#4-the-world-overlay)
5. [The Site Map & Live Stick Editing](#5-the-site-map--live-stick-editing)
   - [The toolbar](#the-toolbar)
   - [Selecting and editing several sticks](#selecting-and-editing-several-sticks)
   - [Drawing roads and pads](#drawing-roads-and-pads)
   - [Draw a road and control its grade](#draw-a-road-and-control-its-grade)
   - [Set road and leg widths](#set-road-and-leg-widths)
   - [Connect a branch in the same colour](#connect-a-branch-in-the-same-colour)
   - [Build a rectangular or freeform pad](#build-a-rectangular-or-freeform-pad)
   - [Check design](#check-design)
   - [Road profile](#road-profile)
   - [Check a turn before widening the road](#check-a-turn-before-widening-the-road)
6. [Original Ground & Cut/Fill Volumes](#6-original-ground--cutfill-volumes)
   - [Remaining work and grade completion](#remaining-work-and-grade-completion)
7. [Roads, Curves, Banked Turns (Superelevation) & Baking](#7-roads-curves-banked-turns-superelevation--baking)
   - [S&D Contour Tracking](#74-sd-contour-tracking-ctrlt)
8. [Sharing, Importing & Per-Save Files](#8-sharing-importing--per-save-files)
   - [Import preflight](#import-preflight)
9. [Multiplayer: Group Owners (`Ctrl+G`)](#9-multiplayer-group-owners-ctrlg)
10. [Settings Reference, Key Reference, Debug Dumps & Troubleshooting](#10-settings-reference-key-reference-debug-dumps--troubleshooting)
11. [Civil 3D integration](#11-civil-3d-integration)

---

## 1. Installation & First Launch

### What you need

After launch, check the game ID and Steam build at the top of `mods\modloader.log`.

| Dirt Town 0.2.0 | Steam build / game ID | Survey and Design |
|---|---|---|
| Public, Dec 13 | `27366926` / `25c710534b58` | Main ZIP. Loader 4.0.5 is the release target. A packaged preview was playtested with 4.0.6. |
| staging3, Dec 17 | `27489676` / `6b14b4017d86` | [Optional 0.9.3.3-staging3 ZIP](https://www.nexusmods.com/dirttown/mods/397?tab=files) with Loader 4.0.6. |
| staging3, Dec 19 | `27535554` / `8bc760ee0dcf` | **Unsupported.** Loader 4.0.6 skips native plugins. |

**Independent S&D blade tracking in 1.0 is public-only.** For December 17 staging3, use the optional ZIP’s guide. The loader author checked startup only. The 4.0.1 loader SDK is used to build the mod. See the [compatibility test record](https://github.com/SRP1612/dirttown-survey-design/blob/main/dev/TESTING.md#player-compatibility-checks) for gameplay results by loader.

On December 19 staging3, wait for a compatible loader and confirmed Survey and Design support.

Get Dirt Town Mod Loader from [Nexus](https://www.nexusmods.com/dirttown/mods/87) or [GitHub](https://github.com/veilednet/DirtTownModLoader). Python 3.8 or newer is optional and only needed for the separate Civil 3D tools (Section 11).

### Install steps

1. **Close the game.** Back up your save and [check the upgrade steps](#upgrade-from-0933) if you already use the mod.
2. **Install the Mod Loader.** Put its `version.dll` next to `dirttown.exe`. To find that folder in Steam, right-click **Dirt Town** > **Manage** > **Browse local files**. It is called `<game folder>` in this guide.
3. **Install the mod.** Put the release zip, `survey_design-<version>.zip`, into `<game folder>\mods\` as it is.
   Leave the zip intact. The Mod Loader reads `<game folder>\mods\survey_design-<version>.zip` directly.

   If you prefer a folder, unzip the zip into `<game folder>\` instead (it holds `mods\survey_design\`), so you end
   up with `<game folder>\mods\survey_design\mod.toml` and `survey_design.dll`. Keep **one copy only**, the zip or the
   folder: a folder wins over a zip of the same mod.

4. **Turn Num Lock on.** Most keys are on the numpad. With Num Lock off, the numpad turns the camera instead.
5. **Start the game and load a site.** The **SURVEY** slip appears in the top-left corner.

**Updating.** Swap the old zip in `mods\` for the new one. **From 0.8.0 or older** (you have a
`<game folder>\mods\survey_design\` folder): unzip the new version into `<game folder>\` and let Windows replace
the files. Don't delete the old folder first: on its first start the new version moves your files out of it (see
below). Zips from 0.8.0 and older must be unzipped: the drop-in zip starts with 0.8.1.

For offline reading, open `mods\survey_design\docs\GUIDE.pdf` inside the main zip. You can copy the PDF out and leave the zip intact.

The Civil 3D helper scripts are not in the main download. If you want them, see Section 11.

> [!TIP]
> Press your key-card shortcut (default **Ctrl+K**) to see your current bindings. `docs\KEYS.txt` in the
> download lists every key and its setting name.

### Choose a design source

Show the slip with **Ctrl+U** if it is hidden. Look at **Design source** before placing, clearing or importing anything. In solo play, finish or cancel any drawing or height entry. Click **S&D points** or **Game stakes** on the map or slip, or press **Ctrl+F6**. The map stays open at the same location. If you are testing a temporary road, remove it first.

| Task | Game stakes | S&D points (solo preview) |
|---|---|---|
| Start a layout | Choose one of eight game colours | Start a named road or pad under **Elements** |
| Join roads | [Manual path and Connect](#connect-a-branch-in-the-same-colour) change the mod's links | [T fork or Via](#start-a-branch-at-a-trunk-point) fits a branch. **Connect** joins ends and **Unlink** separates a point. [Join pad](#join-a-road-to-a-pad) fits a yard entrance. |
| Set a width | [Whole road or one leg](#set-road-and-leg-widths) | [Whole road or one leg](#set-road-and-leg-widths) in Properties |
| Bake a road | Create a pad of wooden stakes in a spare colour | Create a read-only strip in the project |
| Grade from the cab | Dirt Town's Hold Grade uses the game layout | [Experimental tracking](#74-sd-contour-tracking-ctrlt) follows a selected project road on supported dozers |
| Keep or share the work | Sticks live in the game save. Export a [share file](#81-folders-export-and-import). | Edits save to a separate [project file](#82-per-save-files). Import and export are disabled. |

**Switching does not copy a layout.** A blank first project is expected. Switch back to see your existing sticks. If you set `stakeout from = design`, the other source is **Design file**, a read-only view. To edit wooden stakes, close the game and set `stakeout from = sticks`.

**Put away the game's Grade Sticks.** That tool can change wooden stakes even with S&D points highlighted. Use the mod's [on-foot menu](#on-foot-radial-menu) to work on the highlighted design.

### Upgrade from 0.9.3.3

**You can keep your solo save and wooden stakes.** Switching to S&D points opens a separate project for this solo save. To see your wooden stakes again, press **Ctrl+F6** until **Game stakes** is highlighted. If you use a design file, the left button returns to that configured source.

**Before you open a site**, close Dirt Town. Copy your game save, the old mod ZIP or folder, `mod_configs\survey_design.ini` and the whole `mod_configs\survey_design\` folder somewhere outside the game. If you set `output folder`, copy that location too. The game save holds the sticks. The mod keeps the original ground and road settings separately.

1. Replace the old public ZIP in `mods\` or update the extracted folder. Keep the old version in your backup. Leave your settings and site data in place.
2. Open a copy of a familiar site. Press **Ctrl+M** and choose **KEYS** or press **F1** with the map focused. Compare the bindings below with yours. An existing INI can keep the old keys.
3. Close the game to change bindings in `mod_configs\survey_design.ini`. Keep custom keys you like. Check the key card when you return. If you tried an earlier 1.0 preview, check `radial key` too. **V** can also trigger Dirt Town’s Look behind.

| Action | 0.9.3.3 default | 1.0 default | INI entry for the new default |
|---|---|---|---|
| Show the key card | Numpad . | **Ctrl+K** | `show keys = Ctrl+K` |
| Select or hold for the radial menu | Mouse4 or Mouse3 | **R** or right mouse | `radial key = R` |
| Toggle curve following in 0.9.3.3 / S&D tracking in 1.0 | Numpad + | **Ctrl+T** | `follow curves = Ctrl+T` |

**Placing individual sticks has changed.** In **Edit**, choose a colour under **Add to** and look for **Place stick**. Left-click open ground to plant. Right-click or press **Ctrl+D** to leave the tool. To remove a stick, select it and press **Delete**.

**Check your layout.** In a solo copy, note a familiar road's layout, heights and any saved widths. Choose **S&D points** on the map or survey slip. An empty project is normal. Switch back to **Game stakes** and compare your original roads and pads. The save remembers the last source, so check the highlighted button each time you return.

**Check before editing.** In Game stakes, editing marks, clearing a group or confirming a replacement import changes the game design. Dirt Town's equipped **Grade Sticks** can change the wooden stakes in either source. Stow them before working with S&D points. If an older version already lost a bank above 30%, restore the corresponding bank file from your backup or set the value again.

**If saving fails**, keep the site open. Check free space and write access to the output folder. Try **Save As** with another fresh name and confirm the destination files before leaving. If a first save failed, keep a copy of any `~unsaved_` files before starting another game. A later site can reuse those names.

**Sharing an installation?** The mod uses the site and save name inside the output folder. Two Dirt Town profiles can have the same pair. To keep them separate, close the game and set a different, short `output folder` for each profile before launching it. Keep an existing project with the profile that created it. A new empty folder starts without the old project.

**Check the blade controls.** In 0.9.3.3, `follow curves` changed the surface used by game Hold Grade and the grade grid. In 1.0, that same binding starts and stops [experimental S&D tracking](#74-sd-contour-tracking-ctrlt) on a selected S&D road. Your old Numpad + binding can carry over with this new action. Use Dirt Town's own **Hold Grade**, colour selector and grade offset with game stakes. The game grid still reads the game design. For S&D tracking, try it from a standstill with game hold off. The blade can move as soon as you engage it.

The INI setting `blades follow curves` now controls **S&D tracking** under **Roads & Banking**. If your old INI has it set to `off`, turn it on before trying **Ctrl+T**. Enable **Road curves** in the same menu.

**To roll back**, close the game. Restore the old mod, settings, matching game save and output folder together from your backup. Save any newer work separately first. Loading an earlier game save alone leaves the S&D project at its latest edit. **Avoid editing a 1.0 layout with 0.9.3.3.** Even a change to another bend in the old mod can rewrite the bank file, dropping banks above 30% and custom road widths. The wooden stakes live in the game save.

### Where your files live

At game startup, Survey and Design creates `share\`, `import\`, `civil3d\`, `site_data\` and a `README.txt` in `<game folder>\mod_configs\survey_design\` unless you set a custom `output folder`. You can put designs in `import\` before loading a site. On the map, **FILE v > Files** opens the output folder in Explorer.

| Folder or file | What is in it |
|---|---|
| `share\` | Your exported designs, to send to other players |
| `import\` | Designs other players sent you |
| `civil3d\` | CAD / Civil 3D exports |
| `site_data\` | Original-ground snapshots, S&D projects and source choices, plus each save's bend radii, banks, loops, ramps, colour locks and multiplayer group owners (Section 8.2) |
| `map_window.txt` | Where the map window sits, its size, full screen and the folded legend |
| `evidence\` | Test records (`playtest mode`) and the hitch log; only when that setting is on |
| `<game folder>\mod_configs\survey_design.ini` | Settings and key bindings (written on the first run) |

**Upgrading from an older version:** versions 0.6.0 to 0.8.0 kept these files in the mod's own folder
(`<game folder>\mods\survey_design\`, with `sites\` for `site_data\`). The first start of 0.8.1 or later moves
them across. A folder that cannot be moved whole is copied, and the old one is renamed `<name>_old`. Versions up to
0.5.0 saved to `Documents\Dirt Town Surveys`; those files are copied across once and the old folder is left as it
was.

> [!NOTE]
> This folder is not part of the mod, so updating, re-installing or removing the mod leaves it alone. Back it up
> with your saves if you reinstall Windows or the game.

---

## 2. Quick Start: Your First Level Pad in 5 Minutes

Find a small patch of gently sloping ground. You'll place four grade sticks at one height, then check how much dirt to move. Choose **Game stakes** on a solo site with the default `stakeout from = sticks`.

1. **Pick an empty colour.** Press **Ctrl+M** and choose **EDIT > DRAW > NEW PAD**. Check the colour beside **Auto**. Choose **2 corners** and set **Height** to **Level**.
2. **Choose the finished height.** Click near the middle of the slope where the ground is close to the height you want. That first corner sets the height of all four marks.
3. **Preview the footprint.** Move diagonally across the slope. Read **CUT** or **FILL** by the pointer. If the difference looks too big, right-click to cancel and try a different starting height.
4. **Plant the pad.** Click the opposite corner. Check the four sticks in **COLOURS**. To start over, press **Ctrl+Z** once to remove the whole pad.
5. **Check the low corner.** Select it and compare the target height with the ground. In the example, B4 needs **3.85 m of fill** (7.58 m − 3.73 m). At the high corner you may need to cut.
6. **Walk onto the pad.** Close the map with **Ctrl+M**. Use **Ctrl+O** for the outline and **Ctrl+U** for the slip if either is hidden. Read **HERE** for the ground under you. **CUT** means remove dirt, **FILL** means add it and **ON GRADE** means you're within tolerance.

![The second click planted four blue corners. Select B4 at the upper left to read the ground, fill and pad height on the right.](images/first_pad_edit.jpg)

![Standing inside a new level pad: the slip shows how much to cut, and the pad is outlined in the world](images/quick_start_pad.jpg)

> [!TIP]
> Made a mistake? Press **Ctrl+Z** to undo. You can step back through up to 50 edits (the setting `undo steps` changes that).

### Plan a solo road and yard in S&D points

Use a copy of a named solo save on the public build. Keep your Grade Sticks stowed while using the mod's on-foot controls.

1. **Choose S&D points.** Press **Ctrl+F6** if needed. Check **DESIGN SOURCE** on the survey slip. Press **Ctrl+U** if the slip is hidden. If you already have game stakes, note their layout on the Game stakes map before switching.
2. **Draw a yard.** Open the map with **Ctrl+M** and choose **Edit > Draw > New pad**. Pick a new element, **2 corners** and **Level**. Click the first corner at a useful height, then the diagonally opposite corner. The first click sets the pad's elevation. The second produces four project points.
3. **Draw the approach.** Choose **Edit > Draw > New road** and a new element. Click two or three points in travel order, ending just inside the pad. Give the approach room to change grade. Read the dashed preview for the next leg's slope and press **Enter** to finish.
4. **Fit the entrance.** With **Road curves** on, select the road end inside the pad and choose **Edit > More > Join pad**. Check the road and pad codes, then read **Profile** to inspect the join. If the fit is refused, use a longer approach or a smaller difference in height.
5. **Find the cut and fill.** Turn on **Cut/fill** on the map. Red marks cut and blue marks fill. Close the map, show the world overlay with **Ctrl+O** if needed, and walk across the pad. Read **HERE** for the target grade under you. Press **Ctrl+B** for quantities and use **Quantities > Refresh quantities** to compare later passes.
6. **Check both layouts.** Press **Ctrl+F6** again and check that **Game stakes** shows the original layout. Switch back to **S&D points** and check the road and pad under **S&D Elements**. Reopen your named save and check the remembered source and the project. See [project saving](#independent-sd-elements-solo-preview) for an unnamed site.

![Flower Hill with S&D points highlighted, Saved project and R01 point 4 selected on the slip, a coloured approach and wooden stakes in the grass](images/sd_source_points.jpg)

*On Flower Hill the blue and red edges belong to R01. The wooden stakes in the grass belong to the game. Switching sources clears your selection. In the default **Focus** view the road fades to a thin line until you select a point again.*

---

## 3. The Survey Slip (HUD)

**Ctrl+U** shows or hides the **SURVEY** slip. It works on foot and in machines. Set `hud corner` to move it.

![The survey slip with position, compass, stakeout and original-ground rows](images/survey_slip.png)

### Position and heading

| Row | What it tells you |
|---|---|
| **E**, **N** | Your easting and northing |
| **ELEV** | Ground height where you stand, or under your machine |
| **HEADING** and compass | The way the camera looks. A `~` means it is taken from your direction of travel instead. |

### Original ground

| Row | What it tells you |
|---|---|
| **ORIGINAL** | Size of the "before you dug" snapshot and how much of it is captured, or `not captured` |
| **CAPTURED** | The date of the snapshot |
| **CAPTURING** | A progress bar, shown while a capture runs |

### The STAKEOUT block

This appears once the site has sticks (or you have loaded a design file).

| Row | What it tells you |
|---|---|
| **STAKE** | The selected stick, for example `Red pad 3/8  ID 4` (stick 3 of 8, then the game's own id for the stick) |
| Arrow, distance, **BRG** | Where the selected stick is, relative to the way you face |
| **DESIGN** | The height of the selected stick |
| **HERE** | How the ground under you compares with the design surface **where you stand** |
| **GAME / MOD** | Shown only when the game's design height under you and the mod's own estimate differ by 1 cm or more. **HERE** uses the game's figure. |

![The selected yellow stake is 4.81 m away at a bearing of 219°. HERE shows that the ground under you needs 0.64 m of fill.](images/stakeout_target.png)

**HERE** reads one of four things:

| Reading | Meaning |
|---|---|
| **CUT 0.25** | The ground is `0.25 m` too high. Dig. |
| **FILL 0.25** | The ground is `0.25 m` too low. Add dirt. |
| **ON GRADE** | You are within `0.03 m` of the design. |
| **off design** | You are not inside a pad, or within `road half width` (default `4 m`) of a road. |

On road bends the block also shows **BEND** and **T / L**, and on banked roads **BANK** and **CROSS**. See Section 7.

#### Find a stake and check the ground between stakes

1. Show the slip with **Ctrl+U** and the world overlay with **Ctrl+O**. Press **Num3** for the nearest stick. Check the colour and number on **STAKE** before moving.
2. Turn towards the arrow and walk until the distance falls towards zero. If the wrong post is ringed, use **Num9** or **Num7** to step along that colour.
3. Walk back towards the next post and watch **HERE**. Halfway up a sloping road, **DESIGN** still gives the selected post's height. Use **HERE** to decide how much material to move at your feet.
4. Press **Num-** to clear the ring and keep checking the surface. If **HERE** says **off design**, step inside the pad outline or towards the road centreline.

### Other rows

- **S&D Contour Tracking** starts **OFF**. **READY** means it is armed and waiting for machine updates. Green **ON** means it is tracking. **OFF PLANE** warns that the blade has stayed outside tolerance. **GAME HOLD** shows the separate Dirt Town control.
- **`[+] MORE POINT INFO` / `[-] LESS POINT INFO`:** click to expand or collapse extra details for the selected stick (coordinates `PT E` / `PT N`, bend angle and radius, curve `T` / `L`, and bank/edge rise) while keeping the default slip compact.
- **ORIGINAL CUT / ORIGINAL FILL / ORIGINAL NET**, and then **REMAINING** and **COMPLETE**: earthwork volumes, after you press **Ctrl+B** (Section 6).
- **WORLD:** the overlay detail mode (Section 4), plus `World overlay: see-through` when depth testing is toggled off with **Ctrl+Shift+O**. `WORLD: no camera yet` means the mod is still looking for the game's camera; look around and wait a few seconds.

![The compact survey slip with MORE POINT INFO expanded to show coordinates and bend details](images/survey_slip_contour_info.png)

Until you first open the map each launch, the slip shows hints for the map and keys. It also warns if Num Lock is off and an active binding needs it.

### Stick names and colour letters

In the world and on the map, each stick has a short tag: a colour letter and a number. On a **road** the numbers run
**along the road**, in the order the game links the sticks (see "How the game links a road's sticks"): `R1` is the
road's start and the last number its end, so the map card's "stick 3 of 5", **TO PREV** / **TO NEXT** and next /
previous stake all follow the road. A stick you add later in the middle of a road takes its place in the count, and
the sticks after it move up one. On a **pad** the number is the placement order: `G1` is the first green stick
placed. The game itself shows no stick numbers (its log names sticks by an internal id), so these are the mod's own.

| Letter | R | B | Y | G | K | P | p | C |
|---|---|---|---|---|---|---|---|---|
| Colour | Red | Blue | Yellow | Green | Black | Purple | Pink (lower-case) | Cyan |

### Picking a stick without the map

Aim at a stake or S&D point and tap **R** to select it. With the three- or five-button preset, you can also tap the radial menu button. **Num-** clears the selection in any preset.

#### Independent S&D elements (solo preview)

Choose **S&D points** on the map or under **Design source** on the survey slip. Press **Esc** to free the mouse if needed. **Ctrl+F6** also switches sources. Open the map with **Ctrl+M** and draw a road or pad. To work with your game stakes again, choose **Game stakes**. If you configured a read-only design file, the left button says **Design file** instead.

Each solo save remembers your choice in `site_data/<site>/<save>_design_source.txt`. Switching clears the active selection and quantities display and stops S&D tracking. Choose the other source to see its own layout. Game stakes stay in the game save and project points stay in the S&D project. Multiplayer uses the configured source. Solo projects and their source choices stay local.

The survey slip shows your project status.

- **New project** means the named save has no S&D project file yet. Your first successful edit creates it.
- **Saved project** means the linked project file exists. Successful edits write to `site_data/<site>/<save>_points.sdpoints`. When an edit upgrades its file format, S&D saves a backup alongside it.
- **Save before exit** means the game has no save name yet. S&D writes each successful edit to a local draft. If Dirt Town first saves as you leave, S&D can finish linking the draft when you reopen that save.
- **Save As new name** means the current project could not link to this slot. If the slot already has S&D data, reopening it will bring back the older project. S&D keeps new edits in a separate file under the pending folder.

For either warning, save under a fresh name and check for **Saved project** before leaving. After **Save As**, allow a few seconds and check for the new `_points.sdpoints` file before making further edits or closing the game. Back up the project folder with your game save.

**S&D roads keep their point order.** Select a road point in Edit and use the bottom toolbar.

- **Connect** joins two road ends. The first road keeps its name and code. Pick opposite ends of the same road to close a loop. Pick a branch end and an interior point on another road to create a T fork with road curves enabled.
- **Unlink** detaches a fork or pad join first. On an ordinary road it separates the selected point and leaves the remaining stretches as separate roads. To cut just one leg, right-click it and choose **Break link here**. **Ctrl+Z** undoes one operation.
- **Ramp** grades the road between its ends. Use **Ctrl+Shift+click** twice to mark a shorter range. For a specific slope, select consecutive points on an open road and use **Apply grade**.
- **Snap curve** and **Snap edge** copy a position and elevation from another visible road. Use **Properties** for [whole-road and leg widths](#set-road-and-leg-widths). S&D stores custom widths in project format 6 and backs up older named projects when upgrading.

The map legend lists **S&D Elements**. Right-click a row and choose **Rename**. Try naming your first road *North haul* and the next pad *Shop yard*. The road keeps the code **R01** and the pad keeps **P02**. **R01.6** is the sixth point along the first road. Point numbers can change when you insert points. The element code stays the same. You can reuse a name, and including a colour in the name has no effect on the swatch.

S&D can hold more than eight elements. Choose **New** to start one or choose an existing road to extend it. Swatches repeat, so use the code or name to identify a road or pad. Open **Elements** to search by code, name or type. Choosing a result reveals it on the map, centres the view on its first point and selects that point. The world visibility setting stays as you left it. Scroll over the legend to change pages. Click a swatch to hide or show the element in the world.

To copy coordinates without linking, use Shift+click in **Place point** or Shift+drag onto another element's point. Turn placement off and click the shared position repeatedly to cycle through visible points, even if their heights differ. Drag with no modifier to move one selected point. **Alt+drag moves the entire project.** Right-click during a drag to cancel. After an accidental move, undo once and compare the coordinates of each element.

#### Start a branch at a trunk point

![Before fitting a fork, R02 starts at the middle point of R01 and drops 4 m over 45 m. The red ring marks the shared position.](images/sd_t_junction.jpg)

1. In **S&D points**, draw a straight road with a point in the middle. Choose **Edit > Draw > New road**, a new element and **Snap** on.
2. Hold **Shift** over the middle point. Check that the preview names the point. Click once and release Shift. The draft starts at the exact coordinates and height. The trunk count should stay unchanged. Clicking a segment away from a point with Shift inserts a point into that road.
3. Draw the branch well out from the trunk and press **Enter**. Turn placement off. Click the shared position repeatedly to cycle between the two point IDs. The heights are still independent.
4. Select the branch endpoint and open **Edit > More**. Check both road codes. Choose **T fork** for a direct entry or **Via** to approach from a neighbouring trunk point. For a refused fit, give the transition more length or reduce the height difference. **Detach fork** separates the roads again.

**Need a point halfway along a leg?** Start **New road** with **Snap** on. Move away from existing points until **Midpoint** appears on the intended leg. Hold **Shift** and click once. The new point goes halfway between the endpoints in position and height. Check the road code and point count. **Ctrl+Z** undoes the insertion.

![The Midpoint prompt names R01 and shows the proposed height of 7.56 m. The ground is 7.78 m, so the cut is 0.22 m.](images/sd_midpoint.jpg)

#### Join a road to a pad

1. Enable road curves. Place either end of an open road on the boundary or inside a visible, hand-drawn pad. The road and pad can start at different elevations.
2. Select that road endpoint. In **Edit > More**, choose **Join pad** with the pad's code, such as **P02**. Simply overlapping the pad leaves the road independent.
3. Check the proposed profile and cut/fill. The pad keeps its own surface. The road eases from the pad edge back to its original grade and bank. Use **+5 m** to make the approach longer, **-5 m** to shorten it, or **Auto** to fit it again.
4. Choose **Detach pad** to remove the transition and expose the original road heights. Detach before extending the joined end, moving it outside the pad or baking the road.

![The blue profile shows the approach to P02. On the map below, R01 ends inside the pad at 8.30 m. The separate South entrance comes in from the bottom.](images/sd_join_pad.jpg)

A pad can have several approach roads. Each road can have one pad connection or one fork. Read-only baked strips cannot receive a join. If the fit fails, check the approach length, pad slopes and available road width. The previous design remains in place.

#### Track an S&D road beside game stakes

For this solo preview on build `25c710534b58`, select a point of the S&D road, release game Hold Grade and centre the full blade on the road. Stop before pressing **Ctrl+T**. The blade can move immediately. A joined road continues onto its linked pad.

Leave the game selector and grade offset as you like. S&D ignores both. Game stakes can stay in place, and the native grid can show a different elevation. Press **Ctrl+T** again before editing or switching sources. See [S&D Contour Tracking](#74-sd-contour-tracking-ctrlt) for override controls.

#### On-foot radial menu

Put away Dirt Town's **Grade Sticks** first. While you have them in hand, the game controls placement and height adjustment. On foot the mod pauses the radial and stake editing shortcuts, including Num4 and Num6. You can still open the map.

Aim at a gold ring and tap **R** to select that point. Turquoise brackets stay on the selected point. Hold **R** to open the menu. Change `radial key` in `survey_design.ini` to rebind it. The keyboard shortcut works alongside any `radial mouse` preset. If a preview INI still uses **V**, Dirt Town may turn the camera around when you hold it. Use the mouse button listed on your key card, or close the game and set `radial key = R` in the INI. Check **Controls > Look behind** if you use custom keys.

| Preset | Open radial | Deselect |
|---|---|---|
| `3 button` | Hold Mouse3 (middle button) | Ctrl+Mouse3 |
| `5 button` | Hold Mouse4 | Mouse5 |
| `right mouse` (default) | Hold right-click | Mouse3 |

Release in the centre to **Select**. Once you move onto a wedge, the centre changes to **Cancel**. Move back to the centre and release to cancel, or press **Esc**. Dirt Town can also open the site menu when you press Esc. Choose the right-mouse preset only if right-click is free in your Dirt Town controls.

To adjust **Height**, **Radius**, **Bank** or **Grade break**, hover the wedge and scroll up to increase or down to decrease. Each notch changes the value by one step. After scrolling, releasing the opener closes the menu. Release over **Level** or **Delete** to apply it once.

On an interior road stick, **Grade break** adjusts the length of the transition between slopes in 0.5 m steps. Short legs can limit the length. When the maximum appears, further increases stop. Decrease to zero for a sharp change, then decrease once more to return to **Auto**.

**Move** relocates the identified point and keeps its height. Check the point ID and distance before releasing. The gold target takes priority over your previous selection. If they differ, the wheel can name a different point from the one on the slip. Aim at open ground to use your existing selection. The overhead preview shows the old position in grey and the proposed position in gold. Lines show the selected road's straight links, including its closing leg on a loop. Release over **Move** to commit the preview. If it says **Already here**, the same point stays put and Undo keeps the last real change. A quick flick that skips the preview won't move anything.

![Move previews a 13.02 m change to R01 point 2. Compare the grey and gold links below the wheel before releasing.](images/radial_menu.jpg)

**Ctrl+Z** restores the previous curve radius, bank or grade break. **Ctrl+Y** reapplies the change. This includes switching back to automatic values.

**Place** creates a new point on open ground. It places a point at ground height at your feet. In S&D mode it uses the map's active **Add to** element or the selected point's element. With neither set, pick a destination once and keep placing as you walk. Scroll to see more destinations. Choose **New** to start an S&D road. Start a pad on the map first.

The radial targets project points in **S&D points** and wooden stakes in **Game stakes**. Equipping Dirt Town's **Grade Sticks** still edits wooden game stakes even while S&D points are displayed. Stow the tool before using the mod's radial or on-foot editing keys again.

#### Selecting with the numpad

| Key | Selects |
|---|---|
| **Num3** | The stick nearest to you |
| **Num9** / **Num7** | Next / previous stick of the same colour |
| **Num1** | The first stick of the next colour |
| **Num-** | Nothing: no stick selected |

With nothing selected the slip has no distance or bearing to a stake (STAKE reads `none`), the world overlay
rings no stick and (in **Focus** detail) shows every colour as a faint line, and the map highlights nothing. Your position, heading and the
design under you (HERE) still show. **Num9** or **Num1** then starts at the first stick, **Num3** picks the
nearest. Keys that change a stick (raise, move here, bank and the rest) say `Select a stake first` and do nothing.
A new site or load starts with nothing selected.

---

## 4. The World Overlay

**Ctrl+O** turns the 3D overlay on or off (on by default). By default (`world depth = on`), the overlay is **depth-tested** so lines and posts hide cleanly behind terrain and machines. Press **Ctrl+Shift+O** to toggle between depth-tested and **see-through** mode whenever you want to inspect buried lines or check a design through hills and vehicles. It works on foot and in machines, in chase view and cab view.

![Depth-tested world overlay (default): the banked curve and cyan vertical transition hide cleanly behind the wheel loader and bulldozer](images/world_depth_on.jpg)

![See-through world overlay (Ctrl+Shift+O): the same lines draw through the machines with a WORLD OVERLAY: SEE-THROUGH banner](images/world_depth_seethrough.jpg)

![The world overlay on foot: design lines, posts, road curves and labels](images/world_overlay.jpg)

### What you see

- **Lines at design height:** closed outlines for pads, and segments in stick order for roads, plus **cyan** vertical transition curves at smoothed grade breaks.
- **A post** from the ground to each stick, with the stick's tag and height. When a stake's base or mark is underground (a cut stake), the first-person targeting ring and selection circle stay visible above ground.
- **CUT**, **FILL** or **ON GRADE** at the post.
- **Leg length and slope** between sticks. `+` means it climbs in stick order. A leg steeper than `grade ok percent`
  (default 15 %) reads amber with `RISKY`; one steeper than `grade max percent` (default 25 %) reads red with `TOO STEEP`. These
  limits are adjustable (see [Design vehicle and grades](#design-vehicle-and-grades)).
- **Faint triangle lines** inside a pad that has sticks in its middle.
- **A circle** round the selected stick. Its label stays readable from much further away.

Most labels appear only when you are reasonably close.

### Detail modes (Ctrl+I)

**Ctrl+I** cycles through four modes. The slip's **WORLD** row shows the current one.

| Mode | Slip shows | What you get |
|---|---|---|
| **Focus** (default) | `focus` | Full labels for the selected stick's colour. The other colours show only as faint lines: no names, rings, curves or banks. With nothing selected (Num-), every colour is a faint line. |
| **Everything** | `everything` | All labels for every colour, out to longer distances |
| **Stakes only** | `stakes` | Stick labels and lines. No curves or rings. |
| **Lines only** | `lines` | Lines and posts. Only the selected stick is labelled. |

In **Focus** mode, press **Num1** to move the focus to the next colour.

![Machines beside a red pad, with the overlay in everything mode and a tall peak stick in the middle of the pad](images/world_overlay_machine.jpg)

*The overlay in **everything** mode. The tall `R5` post is a stick inside the pad, raised to make a peak.*

### Hiding a colour

Open the map (**Ctrl+M**) and click a colour's **swatch** in the legend. Click it again to bring the colour back. This hides it in the world overlay. It stays on the map, and the legend marks it `(world off)`.

---

## 5. The Site Map & Live Stick Editing

**Ctrl+M** opens a top-down map of the site with contours, pads, roads, curve guides, every stick and an arrow for you. Your mouse is free while it is open.

![The blue road follows the contours around a loop. Red shading marks cut and blue marks fill. The card on the right shows the selected stick B1.](images/map_overview.jpg)

| To do this | Do this |
|---|---|
| Pan | Drag empty map |
| Zoom (about the cursor) | Mouse wheel |
| Select a stick | Click it |
| Select nothing | Click empty map (with **EDIT** off), or press **Num-** |
| Mark a ramp on a road | **Ctrl+Shift+click** two sticks of the road (or **Ramp from / to**, or right-click a stick) (see [Ramping part of a road](#ramping-part-of-a-road-ramp)) |
| Pin or turn the design vehicle | With **Vehicle** on: **right-click** pins it (in **EDIT**: **Shift+right-click**), **Ctrl+wheel** turns it, **Ctrl+right-click** lines it up with the road again |
| Pick the design vehicle | The button beside **Vehicle** (e.g. **HAUL TRUCK >**): click for the next, right-click for the one before |
| Close the map | **Ctrl+M** or the **X** |
| Move or resize the map | Drag an empty part of the sheet (the margin or the title) to move it; drag its bottom-right corner to resize |
| Full screen | The square left of the **X**; click it again to go back |

The line under the map reads out position and ground height at the cursor, plus original ground, design and cut or fill where they apply. Contours fill in over about a second as the mod reads the terrain.

The right end of that line is a status bar:

- **GRADE**: the steepest grade of the design at the cursor, or **GROUND GRADE** off the design. Green, amber and red follow the `grade ok percent` and `grade max percent` settings.
- **SNAP**: what snapping will do now. In New Road and New Pad it shows `on`, `on, grid 5 m`, `off`, or `off (Alt held)`. In EDIT it shows `Shift: rings`; while you drag a stick with Shift it shows `rings (Shift)`, then `ring` once the stick snaps onto one.
- The tool in use: **VIEW**, **EDIT**, **MOVE ALL**, **NEW ROAD** or **NEW PAD**.

The map remembers its size, its place, full screen and the folded legend between sessions, in `map_window.txt` in the output folder. A place saved on a bigger screen is fitted onto this one.

### The toolbar

Choose **VIEW** to explore or **EDIT** to work on sticks. Navigation, undo and analysis stay in place. EDIT adds a second row. Starting a road or pad replaces that row with drawing controls. Finish or cancel the draft before switching modes.

**FILE**, **SETTINGS**, **KEYS** and **FOCUS** sit at the top of the map. Click **KEYS** (or press **F1** / **?** while the map is focused) to open the in-map Keybinds & Map Controls reference. Click **FOCUS** to hide the toolbar, legend and panels while keeping the current tool active. Click again to restore them. **Tab** toggles Focus when the map has keyboard focus, except while drawing, when it cycles snaps. Press **Ctrl+D** to cancel an active tool or deselect without opening the game's pause menu.

![In-map Keybinds and Map Controls panel opened via KEYS, F1, or ?](images/map_keys_panel.jpg)

| Place | Controls |
|---|---|
| Previous / Next (arrows) | Return to an earlier map view or go forward again without changing sticks |
| ME / FIT | Follow your position or fit all sticks on the map |
| Undo / Redo | Hover for the name of the edit each button will undo or redo |
| FILE | Export, Import, Files and How to share |
| SETTINGS | Edit supported settings: type a value and press Enter to apply it |
| KEYS | Open the in-map Keybinds & Map Controls panel (`F1` or `?`) |
| PROFILE / CHECK DESIGN | Open the road profile or design findings |
| CUT/FILL | Toggle the red cut and blue fill shading |
| LAYERS | Contours, Step and Detail; Proposed, Curves, Bank diagram and Grades; Cut / fill, vs now / vs original, Shade, Band and C/F lines; Vehicle, preset and **Follow road** (after manual `Ctrl+wheel` rotation) |
| QUANTITIES | Remaining work, completion, tolerance, refresh and unfinished shading |
| EDIT | PLACE STICK, ADD TO, **NONE** (placement off), pad / road type, DRAW, RAMP, MOVE ALL, DELETE, CANCEL and MORE |
| DRAW | New road and New pad |
| MORE | Clear the active colour or all sticks. Closing the menu cancels confirmation |
| RAMP | Ramp from, Ramp to, Apply ramp and Clear |

Contour **Step** cycles auto, 0.5, 1, 2 and 5 m. A label such as `Step 0.5 > 2` means the map draws a coarser interval at this zoom. **Detail** cycles Low, Normal and High. Layer controls include the colour and shading options described in section 6.

**Below the map**, use **Prev**, **Next** or **Nearest** to pick a stick. **To ground** changes its height. **World** and **HUD** show or hide the overlay and slip.

![The bottom toolbar in S&D points. World, Depth and HUD are highlighted. Use Detail to change how much of the design you see.](images/map_toolbar.jpg)

Check **COLOURS** for the number of sticks on each pad or road. **[M]** marks a road with manual pathing. Use **QUANTITIES** to compare colour counts with the site total.

#### Read a busy map

![LAYERS open with separate Ground, Design, Cut/Fill, Vehicle and Opacity controls](images/map_layers.jpg)

1. Click **FIT** to find the site. If one road fills only a corner of the map, double-click its colour name in the legend.
2. Open **LAYERS v**. To trace a road across dense contours, click **Ground 100%** twice in the **Opacity** row to fade the contours to 50%. Leave **Design** at 100%. Right-click the same control to step back.
3. To see which legs are steep, switch off **Cut / fill** and switch on **Grades**. Here red means a steep leg. When checking depths later, switch **Grades** off so you can read red as cut and blue as fill.
4. If another colour gets in the way of snapping, right-click its name and choose **Hide on the map**. Use **Show on the map** on the same row when finished. The swatch controls visibility in the world.

### The legend (top left)

It lists each colour in use, whether it is a **pad** or a **road**, and its stick count.

- **Click the COLOURS header** to fold the list away when it covers the map, and click it again to bring the list back. The map remembers which you chose.

- **Click the colour name** to make it the active colour (outlined). **ADD TO** and **CLEAR** follow it. Click again to release it.
- **Click the swatch** (the coloured box) to hide or show that colour in the world overlay. A hidden colour has a hollow box.
- **Double-click a colour name** to zoom to its sticks. Lock or unlock a colour against edits from its menu (below) or a stick's right-click menu. A padlock and **LOCKED** appear in the legend, even for an empty colour. Locks are kept per save in `<save>_locks.txt`; a multiplayer guest's locks last only for the session.
- **Right-click a colour name** for its menu (the design manager): **Rename...** (a name such as `North haul`, shown in the legend as `Red "North haul"`; the game's colours stay as they are), **Select all** (its sticks, ready to move, raise or level), **Zoom to**, **Hide on the map** / **Show on the map**, **Hide in the world** / **Show in the world**, and **Lock** / **Unlock**. Names are kept per save in `<save>_names.txt` (a guest's only for the session). Hiding a colour on the map only stops it being drawn, picked and snapped to there (the row stays, marked `(map off)`, until you show it again or change site); CHECK DESIGN, volumes, the cut / fill tint and the world overlay still include it.

![Right-click Red in COLOURS to see how many sticks you will edit. The map and world have separate visibility controls.](images/colour_menu.png)

To raise this road without moving the Blue pad, choose **Select all 6 sticks (edit)**. Check the selection count, then click **+0.1** once to raise all six marks by 10 cm. **Ctrl+Z** restores all six together. If Select all is grey, check for a lock before editing.

### The selected-stick card (top right)

![The selected-stick card for road stick B2 showing TO PREV +23.1% TOO STEEP, haul-truck widening note, RADIUS, BANK %, Smooth Bank Entry and GRADE BREAK controls](images/map_stick_card.png)

Select one stick to open **Properties**. Drag the header to move the panel or double-click it to dock it again. Under **HEIGHT**, type an elevation in metres and press **Enter** or click **Set**. This sets the target height directly. To raise the mark by a small amount instead, use the step buttons. Press **Ctrl+Z** to undo the edit.

Compare **HEIGHT** with **GROUND** to see how far you need to dig or fill at that stick. **ORIG** gives the original elevation if you have a survey. **E / N** locates the stick on site.

On roads, **PATH** shows automatic order, a manual chain or an unlinked stick. **TO PREV** and **TO NEXT** give the length and grade to each neighbour. If a leg reads **RISKY** or **TOO STEEP**, [check its profile](#road-profile) before changing the height. For a tight bend, [check the vehicle footprint](#check-a-turn-before-widening-the-road).

A slope over the grade limits reads amber `RISKY` or red `TOO STEEP`. On a bend, a
**VEHICLE** row says when the design vehicle cannot drive it (`R 6.0 under the haul truck's 7.0: too tight`, in red)
or how much wider the road should be for its rear wheels (`widen 0.3 m for the haul truck`).

### Editing on the map

Click **EDIT**. The table below covers **Game stakes**. Edits go through Dirt Town's stick tool and update the game's ghost lines. In **S&D points**, use **Place point** and pick an element instead of a colour. See [project controls](#independent-sd-elements-solo-preview) for placement, selection and snapping. **Design file** is view only.

![The map in EDIT mode: the EDIT row, curved Blue and Red roads with teal vertical transitions, and the B2 bend card with height, RADIUS, BANK %, Smooth Bank Entry, GRADE BREAK and RAMP buttons](images/map_edit.jpg)

| To do this | Do this |
|---|---|
| Move a stick | Drag it. Right-click while dragging, or release outside the map, to cancel. |
| Snap to another road's curve ring | Hold **Shift** while dragging (within 3 m of the ring) |
| Add a stick | Choose a destination under **Add to**. With placement active, left-click open ground to plant. Right-click or press **Ctrl+D** to stop placing. |
| Choose the colour to add to | **ADD TO** (lists all eight colours with their type and stick count), or click a name in the legend. **as selected** follows the selected stick. |
| Pad or road | An empty colour shows **STARTS: PAD** / **STARTS: ROAD**; click to switch. A colour in use shows **IS: PAD** / **IS: ROAD** and keeps that type. |
| Delete a stick | Select the point and press **Delete** or click **DELETE** |
| Remove one colour | **MORE v > CLEAR \<colour\>**, twice within 3 seconds (the button reads **Sure? click again** after the first click). It clears the active colour (**ADD TO**), or else the selected stick's colour. |
| Remove everything | **MORE v > CLEAR ALL**, twice within 3 seconds (the button reads **Sure? clear all** after the first click). The first click says how many sticks in how many colours will go. |
| Move the whole design | **MOVE ALL** then drag anywhere, or **Alt**+drag any stick. A ghost shows where it goes and the offset (dE, dN); it stops at the map edge. Heights, bend radii and set banks stay the same. **Ctrl+D** cancels a drag or tool without opening the pause menu. A right-click cancels it and leaves MOVE ALL (as it does on the map with no drag). |
| Type a stick's height in map mode | Select a stick and press **Num5**: a live `SET HEIGHT` banner and panel readout show what you type (`Num0`–`Num9`, `Num.`, `Num+` sign, `Num-` delete, `Enter` commit; empty `Enter` after `Num-` cancels cleanly). |

![Live Num5 manual height entry shown inside the map banner and selection panel](images/map_num5_entry.png)

Each of these edits is one undo step: a single **Ctrl+Z** brings back a cleared colour, a cleared site or a moved design.

Closing the map leaves **EDIT** mode and turns off **MOVE ALL**.

### Selecting and editing several sticks

**Ctrl+click** adds or removes a stick from the selection. **Shift+drag** on empty map selects a box; add **Ctrl** to add the box to the selection. **Ctrl+D** clears it. In EDIT, dragging one selected stick moves the selection together. The whole move is refused if it would break the 0.5 m gap to a stick outside the selection.

![Hold Shift and drag from empty ground. Check the count in the dashed box before releasing the mouse.](images/multi_select.jpg)

![After release, all four corners have rings and the panel reads 4 sticks (Red).](images/selected_sticks.jpg)

To match the terrain, choose **TO GROUND**. Each selected stick takes the current ground height directly beneath it. This can turn a level pad into a slope. To keep the pad flat, select the reference corner first, add the other corners and choose **LEVEL TO FIRST**.

The selection panel on the right offers height, radius, bank, level colour, ramp, delete and zoom controls for one stick. For several, it offers raise and lower, 0.5 m nudges, level to the first or mean height, delete and zoom. Confirm a multiple delete with a second click within 3 seconds.

Right-click a stick for lock or unlock of its colour, ramp, raise, lower, level, delete, zoom and select none (a locked colour offers only Unlock). With VEHICLE on and EDIT off, right-click releases a pin or hides the preview. Use **Alt+right-click** for the stick menu. Hover over **UNDO** or **REDO** to see the next action. **Ctrl+Z** undoes and **Ctrl+Y** redoes (map open or not); with the map focused **Ctrl+Shift+Z** also redoes. A batch is one step. A new edit or another save clears redo.

#### Level just one edge of a pad

1. Click the corner whose height you want to keep. Check **HEIGHT** on its card.
2. **Ctrl+click** the other corner of the edge. Check the selection count before changing heights. If you included a third corner, **Ctrl+click** it again.
3. Choose **Level to first** to match the first corner. Choose **Level to mean** to split the difference instead. For corners at 20.00 and 20.40 m, the mean puts both at 20.20 m.
4. Select each corner separately to check **HEIGHT**. If you picked the wrong reference, use **Ctrl+Z**, then pick the reference first. **Level colour** affects the entire colour.

### Drawing roads and pads

Open the map (**Ctrl+M**) with `stakeout from = sticks`. Use **EDIT** for individual changes to planted sticks. **NEW ROAD** and **NEW PAD** let you preview a shape before planting it. In multiplayer the host does the drawing.

#### Draw a road and control its grade

1. Choose **EDIT > DRAW v > NEW ROAD**. Read **Colour** before clicking the map. **Auto** picks an empty colour. To extend an open road, cycle **Colour** to that road and look for **continuing**. Your first new leg starts at its last stick.
2. For a new road, click the start. Move the pointer to the next bend and pause. The dashed line shows the proposed leg. Read **L** for length, **B** for bearing, **H** for the next height and **grade** for the slope.
3. For a flat approach, press **Level**. For an exact slope after the first point, right-click **Lock grade**, type a signed percentage from -100 to +100 and press Enter. Typing `-2.375` drops 2.375 m over 100 horizontal metres and releases the height lock. You can also click **Lock grade** to capture the preview and adjust with **+** or **-** in 0.5 percentage point steps. Move the pointer again to check the height against the ground. Click the locked value to release it.
4. Click each bend in travel order. Press **Backspace** (or **Undo point**) to take back a point; a right-click cancels the whole drawing and leaves the tool. After the last click press **Enter** or choose **Finish**. Select the road and open **PROFILE** to check the grades.

![NEW ROAD with a dashed preview of a 9.51 m leg at -10.1% and the four lock buttons above the map](images/road_draft.jpg)

The preview above says **on grade** because the proposed end is at ground height. The leg still drops 10.1%, nearly a metre in 9.51 m. Move the end farther out at the same height to reduce the slope.

**Game stakes with automatic links.** Solid lines show the connections you will get if you finish now. Dashed lines show the links the next click would add. On a tight turn or a road that doubles back, the game can reconnect earlier sticks. Watch for the **Auto links** warning and check the solid lines before finishing. Length, bearing and grade locks still measure from the last point in your drawing.

After **Reverse**, move the pointer back onto the map to preview the next leg from the new end. Check the length, grade and bearing before locking them. If a lock asks you to point at the map, wait for the preview to update and try again.

**Grade several sticks.** Ctrl+click consecutive sticks on one open road in any order. In the selection panel, check the numbered range, enter a signed percentage and choose **Apply grade**. The lowest number stays fixed. A grade of **-2** drops 20 cm every 10 horizontal metres along the links toward higher numbers, including around bends. Heights round to the game's 2 cm steps. Use **0** for level.

**Split or branch.** In **EDIT**, right-click the line between two sticks on an unlocked open road. Zoom in if the stick menu opens. The menu shows the empty colour the new road will use.

- **Split road** removes that link and moves the higher-numbered side to the new colour with its heights, bend radii, banks and grade settings. Both sides need at least two sticks. On an automatically linked road, the road width and each surviving leg width follow the split. Undo restores the cut link and its width. Split stops if the game would change the links, either colour carries Manual path or conflicting width data, a saved ramp uses either colour, or a marked endpoint would move. Check all branches before turning off Manual path. Resetting it changes the entire colour.
- **Start branch here** starts a **NEW ROAD** draft at the height interpolated between those sticks. Leave enough room from other sticks. Click the next point and **Finish**, or right-click to cancel. The original road stays intact.

Each completed edit takes one **Ctrl+Z** to undo.

#### Set road and leg widths

In **S&D points** or **Game stakes**, you can narrow an 8 m haul road to 5 m at the yard entrance. Enter the **full width** of each stretch. A leg is the stretch between two neighbouring points or sticks.

1. Select one stick on the road. In **Properties**, type `8` in **WHOLE ROAD WIDTH (m)** and press **Enter**. This also sets the width for future extensions.
2. Select the stick just before the yard. Find **WIDTH TO #** with the number of the last stick. Enter `5` and press **Enter**. The edges taper into the narrower stretch. Check the other side of the selected stick still reads 8 m.
3. **Varies** now means the legs have different widths. **New legs** tells you what the next extension will use. To make every leg 6 m, type `6` over **Varies**. One **Ctrl+Z** restores the mixed widths. **Ctrl+Y** reapplies 6 m.

![At R3, Width to #2 reads 8 m and Width to #4 reads 5 m. The edges taper at the bend. New legs still start at 8 m.](images/road_leg_width.jpg)

S&D [volume estimates](#volumes-ctrlb) follow the road and leg widths. For Game stakes, check the separate `road half width` setting. It defaults to 4 m on each side of the centreline.

The **−** and **+** buttons change a displayed width by 0.5 m. The minimum is 0.01 m. Below 1 m you'll see a warning. Anything over 25 m is limited to 25 m. [Check the turn with your design vehicle](#check-a-turn-before-widening-the-road) before digging.

#### Connect a branch in the same colour

In **Game stakes**, use **Manual path** to keep a switchback in order or join a side road without using another colour. Manual path and Connect change the links in the S&D map and world overlay. Dirt Town's grade grid and Hold Grade use the native road order. Start in **EDIT** on an unlocked road.

1. **Keep the current links.** Select a road stick and click **Manual path** below the map. Look for **[M]** in **COLOURS**. Drag a stick past a neighbour and check that the same two sticks still connect to it. Undo the move if you were just checking.
2. **Make a separate branch.** If you already have one, skip this step. Otherwise right-click a straight segment and choose **Start same-colour branch here**. This plants a starting stick. Choose that colour under **Add to**, left-click nearby to extend the branch and press **Ctrl+D** to finish placing sticks. To separate an existing stretch, right-click the unwanted leg and choose **Break link here (same colour)**.
3. **Join the roads.** Select the branch end, click **Connect** and click an interior stick on the main road. Check that the main road continues through the junction. **Ctrl+D** cancels before the second click. **Ctrl+Z** undoes a completed connection.

![Right-click the straight section between Red 2 and 3. Choose Start same-colour branch here to keep the branch red.](images/road_branch_menu.jpg)

![A completed blue example. The branch runs from B2 towards B2.1 while the main road continues to B3. Click the stick marker at B2 to connect.](images/road_connect.jpg)

**Which stick you click matters.** Two ends of separate paths join into one road. Connecting the two ends of one road with at least three sticks closes a loop. To make a T, use an end on one path and a middle stick on another.

**Unlink** detaches a stick and disables its automatic snapping. **Relink** allows snapping again. Use **Connect** and click the neighbour’s stick marker. The number beside the marker shows road order. Clicking **Manual path** again resets the entire colour to game ordering, so check every branch before grading.

For a branch in a different colour, use **Start branch here** and see [Forks and junctions](#forks-and-junctions).

#### Place a point precisely

- **Pick a snap.** Move near a stick, end, midpoint, centreline, road edge or curve ring. Read the snap name by the pointer. Release **Shift** before pressing **Tab** to cycle competing candidates, including parallel and perpendicular alignments. Hold **Alt** for one free click.
- **Space points on a grid.** Enable **Snap**, then click **Grid off** to cycle through 1, 2, 5 and 10 m. Right-click to go back a step. Check the preview for the grid snap before clicking.
- **Hold a dimension.** On a road, use **Lock length**, **Lock bearing** or **Lock height** to hold the preview value. Right-click any of these three buttons to type a value and press Enter. Length and height use metres (minimum length 0.5 m). Click Set deg to enter a bearing from 0 to 360 degrees (360 equals 0). Use the - or + buttons or keys to adjust the last lock by 1 m of length, one height edit step or 5 degrees. Click an active lock to release it. If the lock moves the point off a snap, the snap drops. Release the lock and check the snap name again if the connection matters.

#### More road tools

- **Ctrl+click** with two or more points drawn puts a new point on the nearest side of the drawing, so you can add a bend without starting again.
- **Shift+click** before the first point inserts a stick on a nearby unlocked game road. In S&D, [snapping to a visible point](#start-a-branch-at-a-trunk-point) starts the branch draft there. Use a segment away from points for an insertion.
- **Level** locks the next point's height to the last point's (or to the end of the road you are continuing).
- **Reverse** turns the drawing round, so the last point becomes the first. It needs two points. In **Game stakes**, automatic links depend on position. Reversing the drawing changes which end you draw from and leaves those links unchanged.
- **Offset left** and **Offset right** plant a parallel copy of the selected road, in the next free colour. The button beside them sets the distance: click to step it from 3 m to 20 m (6 m to start with). They stay grey until a road stick is selected.

#### Build a rectangular or freeform pad

![Pad Rot is set to 90°. The dotted blue rectangle previews a 30 m by 12 m level pad at 7.58 m. The four corners need up to 3.85 m of fill.](images/pad_two_corners.jpg)

1. Choose **EDIT > DRAW v > NEW PAD** and check the empty colour shown. Choose **2 corners** or **Freeform** before starting. Switching between them clears the unfinished outline.
2. Click **Height** to choose the surface in the table below. On a level pad, start at the corner whose height you want to keep.
3. For **2 corners**, click **Pad Rot** and enter an angle clockwise from north (0° or 360° for north, 90° for east). Use **−** or **+** for 5° steps or right-click the angle to reset it. Click one corner and move diagonally across the site. Check the preview before clicking the opposite corner. That second click plants the rectangle.
4. For **Freeform**, click around the perimeter. Check the corner count, area and cut/fill estimates by the pointer. Press **Enter** after the last corner to finish. Select a planted corner and check its **HEIGHT**.

| Height mode | How to set it |
|---|---|
| **Level** | All corners take the first corner's height. For a flat yard, compare the preview's deepest cut and fill before committing. |
| **Sloped** | **Grade +/-** changes slope by 0.5 percentage points. **Dir +/-** changes the uphill direction by 15°. At +2% towards 90° (east), a corner 10 m east of the first is 0.20 m higher. |
| **Offset** | Set **Above** for the height relative to the design under each corner. Use a negative value to go below it. If the underlying heights vary, the new corners will vary too. |

![A blue freeform pad inside a red road with Parallel selected and a six-corner preview at 27.88 m](images/pad_freeform.jpg)

In this example **Parallel** aligns the next blue edge with a red road leg. The **R4** card belongs to the road. Read the pad height beside the pointer while drawing.

**Ctrl+D** cancels the drawing, then leaves the tool on a second press. A right-click on the map does both at once, as in most CAD software. Once planted, the whole drawing is one undo step (**Ctrl+Z**).

#### Check a level pad before digging

Before planting, compare **Corner H** with **ground** at the pointer. The **CUT** or **FILL** beside the pointer applies to that proposed corner. The range for the whole pad can include deeper cuts or fills elsewhere.

Click the planted corner furthest downhill. Compare **HEIGHT** with **GROUND** to see how much fill it needs. Then check the uphill corner for cut. A level pad can need both. If the earthwork is too deep, undo the pad and start at a different height.

![Green corner G4 needs 0.96 m of fill to bring the ground from 7.68 m up to the 8.64 m mark.](images/pad_corner_fill.png)

### Check design

**CHECK DESIGN** lists errors, warnings and advisories for stick spacing and capacity, road grades, bend radii and road connections, including near misses and height differences. Click a finding to select its sticks. Use the vehicle limits as a guide. Adjust the thresholds to suit your machine.

| Finding | When it shows |
|---|---|
| Road ends near another road | A road end is more than 1 m but within 3 m of another colour's road without joining it |
| Join heights differ | A road end within 1 m of another colour's road is more than 0.15 m above or below it |
| Short road | A road with one stick, or under 2 m long end to end |
| Small pad | A pad with fewer than 3 sticks |
| Grades | A leg over `grade ok percent` (advisory) or `grade max percent` (warning) |
| High bank | A bend banked over 10 % (advisory); the maximum is 100 % (45°) |

![CHECK DESIGN flags steep grades on Red and Blue roads, a 0.78 m join height mismatch where Blue stick 4 meets the Red road, and separate bank advisories for Red sticks 3 and 4.](images/check_design.png)

Click a **warning** to jump to a steep leg or a mismatched road join. Click an **advisory** to inspect a steep OK-band leg or a high bank. Changing a bend's bank leaves the grade warnings on other legs unchanged.

![The selected warning covers R3 to R4 at 15.2%. The advisory covers the next leg from R4 to R5 at 13.6%.](images/grade_findings.png)

Here both legs share **R4**. Click each row in turn to centre the map on the corresponding pair. Open **PROFILE** and click marker **4** to select R4 alone. Check both grades after changing its height. Leave **CHECK DESIGN** open while you edit or undo to see which findings remain.

The list keeps at most 40 findings of each type (for example, 40 "Road ends near another road") and counts the rest in one summary line, so fix the first ones and check again.

#### Fix a missed join

1. Click a **Road ends near another road** finding. Zoom in on the two colours and identify the loose end.
2. Open **EDIT**. Drag the end towards the other road's centreline. At a bend, hold **Shift** within 3 m of a curve ring to snap to it. Keep at least 0.5 m from other sticks.
3. Check the findings again. If **Join heights differ** appears, adjust the end stick's height to meet the other road at the join. Check the slope back to the previous stick as well.

### Road profile

Select a road stick and open **PROFILE**. Brown shows original ground, grey current ground and blue the proposed road. Select a stick on the chart and drag its marker vertically, or use the height buttons. The edit can be undone. Applied ramp stretches appear on the profile and are marked if edited since application. With `road curves` on, chainage is the arc length along the curved road, as in the overlay and volumes, and a loop returns to stick 1. A road tied to another road can show a stretch before its first stick or past its last. With `road curves` off, chainage follows the straight chords between sticks.

#### Ease a steep leg

![Red road stick R4 sits on grade at 40.20 m but the 39.9 m leg to the previous stick reads -42.5% TOO STEEP](images/steep_leg.jpg)

1. Select the flagged stick. Here **GROUND** matches **HEIGHT** at R4, but **TO PREV** flags the stretch between R3 and R4. Check both ends before deciding which one to move.
2. Open **PROFILE** and find the steep blue segment. If R4 has to meet a yard at 40.20 m, leave it there. Select R3 and drag its marker towards R4's height, or use the height buttons for small changes.
3. Check the grades on **both** sides of R3. If the next leg is now too steep, undo the edit. With both ends fixed, lengthen the route in plan view or spread the rise over a longer stretch with [RAMP](#ramping-part-of-a-road-ramp).
4. Run **CHECK DESIGN** again and inspect the cut/fill tint. A gentler grade may require more excavation or fill.

![The ROAD PROFILE panel: original ground in brown, the proposed road in blue with its leg grades, and the selected stick's marker](images/road_profile.jpg)


> [!NOTE]
> The game's limits still apply: sticks must be at least `0.5 m` apart, and each colour holds up to `256`. In multiplayer, only the host can edit with the mod.

### How pads take their shape

- A pad's edge is the **convex hull** of its sticks: the outermost ones make the outline, and a notch is filled in.
- A stick **inside** the outline lifts or drops the middle, so you can build a **peak** or a **dip**.
- Give the corners different heights to make a **sloped pad**. Then cut it down a layer at a time, watching **HERE** as you go.

The mod's own height figure inside a pad is an estimate that matches flat and evenly sloped pads. On an irregular pad, the game's surface may differ (see **GAME / MOD** above).

#### Long triangles (`pad max edge m`)

The game joins **every** stick of a pad colour. A row of sticks along a road plus a few sticks up a hill gives long,
thin faces fanning from the far sticks, and a long chord across the inside of a curved row: a "pyramid".

Set `pad max edge m` (for example `20`) to leave out every triangle with an edge longer than that:

- The outline follows the triangles that are left, so a curved row stays curved. On the map the left-out
  triangles are faint dashes; a stick that only sat on them says **left out (pad max edge)** on its card.
- HERE, volumes and proposed contours use the trimmed pad. The game grid and Hold Grade use the original game geometry.
- Within **1 m** of a shared edge, the trimmed pad blends the slopes of the two triangles. The height on
  the crease stays the same. A removed triangle has no effect on the slope along the new outline.
- A pad with no triangle that long is left to the game as before. A pad that would lose every triangle stays whole.
- It needs `stakeout from = sticks`, and it works on **your PC only**: other players
  and Civil 3D see the game's whole pad. In Civil 3D, set the surface's **maximum triangle length** to the same value.

![A dozer working a sloped pad, with corner heights and edge slopes labelled](images/gallery_pad_slope_cut.jpg)

![Working inside a pad with the survey slip open](images/gallery_layered_cut_slip.jpg)

![A curved road and a sloped pad seen from above](images/gallery_road_and_pad_above.jpg)

*The red and blue lines draped over the dirt in these shots come from the game, not from the mod's overlay.*

### Live editing keys (walking or driving)

In **Game stakes**, stow Grade Sticks on foot and select a wooden stake. These shortcuts work with the map closed. Dirt Town rounds marks to `0.02 m` steps. Check the grade preview before planting a short leg, where a small change in height can make a big difference.

| Key | What it does |
|---|---|
| **Num8** / **Num2** | Raise / lower by `edit step` (default `0.1 m`) |
| **Num5** | Type an exact height |
| `Num*` | Set every stick of this colour to this height (flat pad) |
| **Num/** | Grade an open road with at least three sticks, or grade between **RAMP** marks. A loop requires both marks. |
| **Num4** | Move the stick to where you stand, keeping its height |
| **Num6** | Snap onto the nearest curve ring of another colour's road (within 30 m) |
| **Ctrl+Num4** | Snap a pad stick or a road's end stick onto the nearest edge of another road (within 30 m), at the edge's height |
| **Ctrl+Num0** | Delete the stick |
| **Ctrl+Z** | Undo (up to `undo steps` edits, 50 by default; history clears when you change site or open another save) |

#### When Undo skips a stake

Use **Ctrl+Z** to undo and **Ctrl+Y** to redo in the active source. After changing a stake with the game's own tool, read the message before pressing the shortcut again.

| Message | What to do |
|---|---|
| **Undo paused** or **Redo paused** | Check the named colour and whether it is still a road or a pad. Compare the current game stakes before retrying. |
| **Needs live sticks** | Wait until the game stakes return, then retry. The step is still available. |
| **Original stake missing** | The original is gone. Check the map. Another Undo can affect an earlier edit. |
| **Partial Undo** or **Partial Redo** | Only some changes applied. Compare the reported count with the branch, links and widths on the map. The opposite command can reverse only the changes that succeeded. |
| **Too close to a stick** | The game refused to replant a stake. Check the coordinates and blocking colour in the message. Clear the obstruction and retry the indicated command. A new mod edit clears redo. |

#### Type a height

Press **Num5** and look for **SET HEIGHT** on the slip.

| Key | While typing |
|---|---|
| Numpad digits and **Num.** | Enter the number |
| **Num+** | Toggle negative |
| **Num-** | Delete a character (cancels if empty) |
| **Enter** | Apply |
| `Num*` | Cancel (it also cancels after 30 seconds without typing) |

> [!WARNING]
> **Never press Backspace** while typing a height — it is the game's respawn key. Use **Num-** instead, and keep a copy of your save before heavy editing.

### Ramping part of a road (RAMP)

> [!WARNING]
> Check the heights on the slip after a ramp.

**Num/** on its own ramps a whole open road, from its first stick to its last. To ramp only part of it, mark the two
ends on the map first:

1. Set the heights of the two sticks where the ramp starts and ends (**Num5**, **Num8** / **Num2**).
2. Open the map (**Ctrl+M**). Select the start stick and choose **EDIT > RAMP v > Ramp from**, then select the end stick and choose **Ramp to**. In the EDIT card the same buttons read **From here** and **To here**. Or **Ctrl+Shift+click** the two sticks: the first is FROM, the second TO. After an applied stretch, the last TO can supply the next FROM. (Plain **Ctrl+click** adds a stick to the selection.)
3. The marked stretch is dashed, with **FROM** and **TO** squares and the planned height changes. Once applied and read back from the game, it is solid with a check mark and grade.
4. Press **Num/** with a stick of that road selected, or choose **APPLY RAMP** in **EDIT > RAMP v**. The sticks between FROM and TO take an even slope, by distance along the road. FROM, TO and the
   rest of the road keep their heights. The slip says e.g. `Blue B2 to B6 ramped 10.00 to 12.40 (+4.8%): 3 stick(s)
   changed`.

- "Between" follows the road's order (the way the game links its sticks), so FROM and TO can be marked either way
  round. There must be at least one stick between them. Read the grade **FROM to TO**. A positive grade climbs towards TO. If R2 to R5 climbs at +1.2%, R5 to R2 descends at -1.2%. The stick heights stay the same.
- If any stick would move more than 3 m, the first press shows the plan. Press again within 20 seconds to apply it.
- Applied stretches are saved in `site_data\<site>\<save>_ramps.txt`. When no FROM is marked, choosing a new TO can use the last applied TO as FROM. A loop ramp cannot cross the seam.
- **Ctrl+Z** undoes the height changes in one step. **history: edited since** flags a change since the saved ramp was applied. Check the marked stretch for its current grade.
- The marks go when you select a stick of another colour, when a marked stick is deleted, and on a new load.
  **Clear** forgets them by hand. On an open road, **Num/** then ramps the whole road again.
- With only one end marked, **Num/** asks for the other: `Ramp: mark the end too on the map (RAMP TO, or
  Ctrl+Shift+click), or CLEAR the mark`.
- Only road sticks can be marked; the RAMP buttons stay grey for a pad stick.

![The green band marks the applied ramp from B3 to B5. Read the overall grade of +2.1% at the top left and the individual leg grades along the blue line.](images/ramp_profile.jpg)

### Snap to a road edge (`Ctrl+Num4`)

Select a **pad stick**, or the **first or last stick of a road**, and press **Ctrl+Num4**. The stick moves onto
the nearest **edge of another colour's road** within 30 m, and takes the edge's design height. Use it to set a pad
against the side of a road, or to end a branch road on another road's edge.

- On a road with curves, the edge follows the curve. On a banked curve the height includes the bank, so the
  outside edge is higher than the inside one.
- On a road without curves, the edge runs straight between its sticks and is level across.
- The edge stops at the road's first and last sticks. It does not go round the ends.
- The slip says which edge it took, e.g. `R3 snapped 2.40 m onto the left edge of Blue, height 12.34` (left and
  right as seen travelling from the road's first stick). One **Ctrl+Z** puts the stick back.
- For now the edge is `road half width` from the centreline (4 m by default), not the `road width m` edge drawn on
  banked curves (3 m either side by default). This may change once the game's machines are measured.
- Plain **Num4** (move here) does nothing while Ctrl is held.

### Design vehicle and grades

> [!WARNING]
> Use the turning circle as an estimate. The default grade warnings start above 10 % and 15 %. Adjust the vehicle dimensions and grade limits in **SETTINGS** to match your machine.

Two **LAYERS** controls on the map help you judge whether a machine can use a road.

**Vehicle** draws the `design vehicle` to scale at the cursor: its outline, with the axles and an arrow at the
front, and a dashed circle the size of the space it needs to turn round in. Labels give its size, its tightest
bend (**R min**) and the turning circle, e.g. `haul truck 8.0 x 2.9 m, R min 7.0` and `turns in 14.6 m`.

![The design vehicle on the map: an excavator footprint lined up with a road, labelled with its size and turning circle](images/vehicle_footprint_map.jpg)

- It lines up with the nearest road. With the cursor off the map, it stands where you are.
- **Shift+right-click** pins it where it is (the label says `(pinned)`); repeat to release it. Outside EDIT, right-click releases the pin or hides an unpinned preview. **Ctrl+wheel**
  turns it, 15° a notch. Once turned it keeps that heading; **Ctrl+right-click** lines it up with the road again
  (a pinned one stays where it is). The line under the map says so while it is turned.
- In **EDIT** mode leave placement with **Ctrl+D** first. Use **Shift+right-click** to pin the vehicle or
  let it go there; Ctrl+wheel and Ctrl+right-click work as above. None of them touch the sticks.
- The button beside **Vehicle** shows the design vehicle (e.g. **HAUL TRUCK >**). Click it for the next preset,
  right-click for the one before. It saves your pick as the `design vehicle` setting, so it is kept next time;
  editing the setting in the ini still works too. Your own sizes (`vehicle wheelbase m` and the rest, below) apply
  to whichever preset you pick.
- Every bend tighter than its R min gets a **red ring** on the map with e.g. `R 6.0 < 7.0 min`. In the world that
  bend's label turns red and ends `< R min 7.0`. The stick card's **VEHICLE** row says the same, or how much wider
  the road should be on the bend for the rear wheels, which cut inside it (e.g. `widen 0.3 m for the haul truck`).

#### Check a turn before widening the road

1. Leave **EDIT** off. Open **LAYERS v**, turn on **Vehicle** and cycle the adjacent preset to the machine you plan to drive.
2. Move the cursor along the approach. Shift+right-click to pin the footprint at the tightest spot. Use **Ctrl+wheel** to see where the corners swing, then **Ctrl+right-click** to restore road alignment.
3. Select the bend stick. For a red **R min** warning, try a larger bend radius. For a **widen** message, check the inside edge for rear-wheel clearance. The dashed circle shows the space for turning round.
4. Right-click to unpin and check the exit too. Treat this as a planning estimate and try the route with the machine.

| Preset (`design vehicle`) | The game's machine | Size (length x width) | R min | Turns in |
|---|---|---|---|---|
| haul truck (1) | articulated hauler | 8.0 x 2.9 m | 7.0 m | 14.6 m |
| dump truck (2) | hook truck | 8.3 x 2.5 m | 8.5 m | 21.5 m |
| loader (3) | large wheel loader (bucket carried) | 8.5 x 3.0 m | 6.3 m | 14.1 m |
| excavator (4) | excavator (tracks) | 4.7 x 3.5 m | turns on the spot | 5.8 m |
| pickup (5) | pickup | 5.6 x 2.0 m | 5.8 m | 14.3 m |
| dozer (6) | dozer (blade 4.1 m wide) | 5.6 x 4.1 m | turns on the spot | 6.9 m |

The excavator's house swings its tail out to about 3.4 m from the centre, wider than its tracks.

To use your own numbers, set `vehicle wheelbase m`, `vehicle width m`, `vehicle length m` and `vehicle steer deg`
(0 keeps the preset's). R min is wheelbase / tan(steer) + width / 2. For the articulated haul truck and loader,
steer is the hinge angle: each axle runs its own circle, and the wider one plus half the width is R min. The haul
truck's hinge sits well forward of the middle, so its rear wheels still cut inside a bend.

**Grades** colours each road leg and pad edge by its slope, with the grade beside it when the leg is long enough
on screen:

- **green** up to `grade ok percent` (15 %): machines manage it;
- **amber** up to `grade max percent` (25 %): at your own risk;
- **red** steeper: too steep.

Up and down count the same: a loaded truck has to brake on the way down. The same colours show on the stick card
and on the leg labels in the world.

---

## 6. Original Ground & Cut/Fill Volumes

Digging changes the ground. To measure the real size of a job, the mod keeps a snapshot of each site as it was before you started: `site_data\<site>_original_ground.dteg`.

### Automatic capture

A few seconds after a site loads for the first time with the mod, it captures the **whole map** in the background at **0.5 m** spacing (coarser on a very big map). The slip shows **CAPTURING** with a progress bar, and you can keep playing.

- Loading the site again, or a later save, **does not replace** the snapshot.
- If you had already dug the site before installing the mod, "original" means the ground as it was when the mod first saw it.
- To change the spacing, set `survey spacing` (`0.25` to `10 m`). A site keeps the spacing of its first capture until you re-take it.

### Manual capture with Ctrl+L

| Situation | What Ctrl+L does |
|---|---|
| No snapshot, or only part of the map | Captures, keeping any readings already taken |
| Already captured | Press **twice within 4 seconds** to re-take from the current ground (after a map reset, say). The old file is kept as `.dteg.bak`. |
| A capture is running | Stops it. A stopped re-take keeps your earlier snapshot; a stopped first capture saves nothing. |

A press within 0.8 seconds of starting a re-take or stopping a capture is ignored, so a hurried double-tap does no harm.

If the game reports no map size, **Ctrl+L** captures your design plus 20 m around it. With no design, it captures a square around you, and **Ctrl+PageUp** / **Ctrl+PageDown** set its half-width from 10 to 200 m.

### Custom maps that change

The mod remembers which version of a map each snapshot came from. If the map file has changed, the old snapshot is **not used** and is not overwritten on its own. Press **Ctrl+L** when prompted to capture again; the old file is kept as `.dteg.bak`.

### Volumes (Ctrl+B)

**Ctrl+B** measures the earth your pads and roads move, sampling every `0.5 m`. A progress bar shows while it works.

The survey slip shows **CUT LEFT**, **FILL LEFT** and **COMPLETE** after measuring the current ground. With quantities on, press **Ctrl+Shift+B** to see the original earthwork and net balance as well. If you changed the `volumes` binding, hold **Shift** with your assigned key.

![The survey slip with cut, fill and net volumes](images/volumes_slip.png)

| Row | Meaning |
|---|---|
| **ORIGINAL CUT** | Dirt above the design, to dig out, measured against the original ground |
| **ORIGINAL FILL** | Space below the design, to bring dirt into |
| **ORIGINAL NET** | Cut minus fill. **spare** = leftover dirt; **short** = you need more. |
| **REMAINING** | Cut and fill still to do against the ground as it is now. Shown once both measurements are done. |
| **COMPLETE** | The share of measured ground within tolerance. Missing readings are excluded and flagged separately. |
| Selected colour or element | Original cut and fill for the selection, when there is more than one colour or element |

- The **ORIGINAL** rows are always measured **against the original ground** where it is captured, so the totals hold steady while you dig. Where it is not, they use the ground as it is now. **REMAINING** always uses the ground as it is now.
- Roads count `road half width` (default `4 m`) each side of the centreline. Ground where pads and roads overlap is counted once, as pad.
- Side slopes are counted, out to `slope reach m` (15 m by default) past the edge of a pad or road. `cut slope` and `fill slope` are 2 (2:1) by default; set them to `0` to leave side slopes out. A slope that has not met the ground by the reach is cut off, and the slip says so.
- Units are `m³`. Set `volume units = yd3` for cubic yards.
- If you edit sticks, the slip says so. Press **Ctrl+B** to re-measure. With nothing changed, it hides the numbers.

### Remaining work and grade completion

#### Check what is left after a pass

1. Select a stick on the road or pad you are working on. Open **QUANTITIES v**. If you see only buttons, choose **Refresh quantities** to turn volumes on and start measuring. Wait for the progress bar to finish.
2. Read the site totals and the selected colour separately. **Original** tells you what the job called for. **Remaining** tells you how much to cut and fill now.
3. Set **Tolerance** to the finish you want. It starts at 3 cm. Each click adds 1 cm up to 50 cm, then wraps to 1 cm. With volumes on, changing it remeasures. With volumes off, use **Refresh quantities** to start.
4. Turn on **UNFINISHED** to locate patches outside tolerance. Use **LAYERS v > Cut / fill** with **vs now** to see which need cutting and which need filling. Check **HERE** on the ground before digging.
5. After another pass, choose **Refresh quantities** again. Keep the same tolerance when comparing passes. If the design changed, the mod measures both original and remaining work again.

![QUANTITIES open with Unfinished, default 3 cm Tolerance, Refresh quantities, and live site original, remaining and completion totals](images/quantities_menu.jpg)

At the default **3 cm** tolerance, ground within 3 cm of design counts towards **COMPLETE**. Stepping the tolerance up counts wider tolerances as complete. Some ground can already be within tolerance before you dig. **Missing** reports gaps in ground readings separately.

![After a pass, 1.7% of the measured area is within tolerance. The remaining work is 8,272 m³ of cut and 3,971 m³ of fill.](images/remaining_work.png)

**COMPLETE** measures area within tolerance. It can rise even when the remaining volume increases. Here the remaining cut is 6 m³ higher than the original estimate. Check the tint to see where the next pass is needed.

If you see `Volumes: not refreshed (still measuring the original, or the design changed meanwhile)`, let the original measurement finish, then refresh again with the design unchanged.

### Seeing cut and fill on the map

Click **CUT/FILL** on the map toolbar to toggle the tint. Open **LAYERS v** for shading and comparison options. The **vs now / vs original** button changes what the map compares against. It does not change the **Ctrl+B** totals.

| Shade | Look |
|---|---|
| **classic** (default) | Flat tint: green on grade, then three strengths of red or blue (under 0.5 m, under 1.5 m, 1.5 m and over) |
| **smooth** | A continuous red-to-blue ramp on a finer grid, full strength at 3 m, with a key at bottom right |
| **bands** | Stepped depth bands sized by the **Band** button, with a key at bottom right |

**C/F lines** draws contours of equal depth (red = cut, blue = fill) every `0.1`, `0.25` or `0.5 m`. The **bold 0 line** is the daylight line, where the ground meets the design and cut turns to fill.

Move the pointer from the road across the lighter band beside it. **DESIGN** gives the road surface height. **SLOPE** gives the height where the side slope runs out towards the terrain. Beyond the band, the footer shows ground alone. Use the label to tell which surface you are checking.

![On the side slope the target is 7.88 m. The ground is 7.70 m, so the cursor shows 0.18 m of fill.](images/slope_readout.png)

![Close view of the map's cut/fill tint and C/F lines, with the bold zero line](images/map_cutfill_tint.jpg)

![Cut/fill tint on curved roads and pads: red marks cut and blue marks fill along the curved Blue and Red roads, Pink pad and Purple pad, with teal vertical transitions](images/map_cutfill_curved.jpg)

---

## 7. Roads, Curves, Banked Turns (Superelevation) & Baking

Every key in this section acts on the **selected stake**. Pick one with **Num7** / **Num9** (previous / next),
**Num1** (next colour), **Num3** (nearest), or click it on the map. **Num Lock** must be on.

### 7.1 Road alignments and curves

With `road curves = on` (the default), every road of **3 or more sticks** is drawn as a proper road alignment:

- Each inner stick is a **PI** (point of intersection): the corner where two straight legs meet.
- The corner is rounded by a **circular arc** that starts at the **PC** (point of curvature) and ends at the
  **PT** (point of tangency).
- **Numbered rings** sit along each arc, every `curve stick spacing` metres (default 5 m), each tagged
  `start`, `PC`, `PT`, `end` or `tie` and labelled with its design height.
- Along an arc the height changes evenly from the PC's height to the PT's. On the straights it runs in a straight
  line between sticks.

![A road curve in the world: PI, PC, PT and numbered rings](images/road_curves_world.jpg)

![An S-curve on the map: PC, PT/PC and PT tags and numbered rings 1 to 11 along the arcs](images/road_curves_map.jpg)

*Two bends in a row: the first bend's PT is the second bend's PC, so the tag reads `PT/PC`.*

The curve guide is drawn in yellow (white on a yellow road).

#### Guide road and real road

A good way to build a curved road uses two colours:

1. Lay out a **guide road** in one colour with only a few sticks: one at each end and one at each corner (PI). Set
   each bend's radius (below).
2. Make the **real road** in a second colour that follows the rings: press **Ctrl+Num5** to plant them all, or place
   sticks yourself in ring-number order and snap each one with **Num6**.
3. Grade to the real road; hide the guide colour (legend swatch) when it gets in the way.

#### How the game links a road's sticks (`GameRoadOrder`)

The game does **not** join a road's sticks in the order you placed them. It links them by **position**: it starts
from the two sticks farthest apart, then slots each remaining stick in wherever it adds the least length. The mod
copies that order, so the curves you see are on the same road the game grades.

The catch: a **switchback or deep U in one colour can link across its opening**, joining the two legs with a
straight you never meant. If you see that, build each leg of the switchback in its **own colour** and join them
with a junction (below), or add sticks so the legs are no longer the shortest way round.

#### Loop roads (`Ctrl+Num7`)

> [!WARNING]
> The mod shows the loop on the map and in its world overlay. Game lines and Hold Grade still use the game's own order, which can cut across a loop.

A track or a ring road can be one colour. Lay its sticks round the loop, select any of them and press
**Ctrl+Num7**. The road closes from its last stick back to its first, and every stick becomes a bend.

- **Order:** the sticks are linked in the order you **placed** them. If that order crosses itself, the mod takes
  the shortest way round instead and says so.
- **Tidy:** **Ctrl+Num7** on a road that is already a loop re-sorts it to the shortest way round.
- **Moving sticks** never re-sorts a loop: each stick keeps its place in the order, however close it comes to
  another. (On an ordinary road the game re-links the sticks by distance after every move.)
- **Fixing one stick:** **Ctrl+Num1** swaps the selected stick with the next one round the loop, so the road runs
  to the other one first. Use it when a stick is linked in the wrong place, e.g. a figure eight. The numbers
  (`R1`, `R2` ...) show the order.
- **Adding and deleting:** a stick you add later goes between its two nearest neighbours on the loop. A deleted
  stick leaves the order.
- **Off again:** press **Ctrl+Num7** twice within 4 seconds on a loop (the first press tidies it) to make it an
  ordinary road again (the game's order).
- A loop has no first or last stick, so **Num/** on its own does not ramp it. Mark **RAMP FROM** and **TO** on the
  map to ramp part of it. The ramp cannot cross the seam between the last and first stick. Other roads can still join a loop with a junction.
- The order is kept per save in `site_data\<site>\<save>_loops.txt`, beside the curve radii. It is preserved through undo and CLEAR. Exports list each stick once.
- Use **Ctrl+Z** and **Ctrl+Y** to undo and redo closing, opening, tidying or swapping sticks on a loop. Guests cannot toggle loops. A locked colour refuses loop keys.
- Check the closing leg in **CHECK DESIGN**. In **PROFILE**, follow the last segment back to stick 1. For example, on an eight-stick Yellow loop, check Y8 to Y1 even if all seven earlier grades look good. NEW ROAD cannot continue a loop colour, but can snap to its closing leg.

#### Setting a bend's radius

| Key | What it does |
|---|---|
| **Ctrl+Num8** | Next larger radius |
| **Ctrl+Num2** | Next smaller radius |

The radius steps through a fixed list: **3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 50, 60, 80, 100, 150, 200 m**.

For a value between steps, select one bend on the map, type a horizontal radius in **RADIUS m** (3 to 200 m) and press Enter. The box keeps your request. If the bend has less room, **Fits** shows the radius the road actually uses.
A new bend starts at `curve radius` (default 15 m). The selected stick must be a road stick with a stick on each
side. The slip confirms it, e.g. `B2 curve radius 20 m`.

Each bend is coloured by whether the radius fits:

| Colour | State | Meaning | What to do |
|---|---|---|---|
| **Green** | Ok | The radius you asked for fits | Nothing |
| **Orange** | Reduced | The radius was shrunk to fit between the neighbouring bends | Accept it, or move the neighbouring sticks further away |
| **Red** | Tight | Under 2 m is all that fits | Move a neighbouring stick further away |
| **Red** | Sharp | The turn is over 150° | Add a stick to split the turn |
| — | Straight | Under 0.5° of deflection | Nothing: no curve is needed |

When two neighbouring curves both want more than the leg between them, they share it; neither runs past the other.

A bend that fits but is tighter than the design vehicle can drive also shows **red**: its label in the world ends
`< R min 7.0` (for the default haul truck), and the map rings it in red (see
[Design vehicle and grades](#design-vehicle-and-grades)).

#### Staking the curve: `Ctrl+Num5` and `Num6`

- **Ctrl+Num5 (place curve sticks):** select a stick of the road and press it. The mod plants a stick on **every
  ring** of that road's curves, at each ring's height, in the **first colour with no sticks**. Rings within about
  0.5 m of an existing stick are skipped (the game keeps sticks that far apart). **Ctrl+Z** removes them all again
  in one step.
- **Num6 (snap to curve):** select a stick of *another* colour and press it. It jumps onto the **nearest ring of
  another colour's road curve within 30 m**, taking the ring's position and height. A ring shows as filled once a
  stick of another colour stands on it. Num6 does nothing while Ctrl is held (Ctrl+Num6 is the bake).

On the map, hold **Shift** while dragging a stick in **Edit** mode to snap it to the nearest ring within 3 m.

To put a pad stick or a road's end on the **edge** of a road instead of its centreline, use **Ctrl+Num4** (see
[Snap to a road edge](#snap-to-a-road-edge-ctrlnum4)).

#### Forks and junctions

A road can branch off another road, or end on one, and its curve takes the corner smoothly:

1. Put the branch's **first stick** (or **last stick**) on the other road's line, within 1 m.
2. The mod treats that stick as a bend. The arc leaves (or joins) the other road **on a tangent**, at a **PC tie**
   (or **PT tie**) ring, which takes the other road's height and grade there.
3. The branch leaves in whichever direction along the other road turns least into it.
4. Set the radius with **Ctrl+Num8** / **Ctrl+Num2** as usual. The slip note reads `joins <road> on a tangent`.

Two sticks are enough for a branch. Two rules:

- **A tie needs room on the other road** behind the tie point (or ahead of it, for an end). A stick at the very end
  of the other road does not tie.
- **A junction refuses to tie at another road's bend or inside its curve.** There the other road has no single
  direction (its two legs disagree), so a tangent tie would be wrong. The slip says, for example,
  `Joins Blue at its bend B2: move the junction onto a straight part (9 m or more from B2)`. Slide the junction
  along the other road onto a straight stretch.

Radii are kept per save (see [Per-save files](#82-per-save-files)) and travel with exported designs. Both the road
colour and any curve-stick colour count towards the game's limit of **256 sticks per colour**.

---

### 7.2 Banked curves (superelevation)

> [!WARNING]
> Check the high side on the map and the **CROSS** reading on the slip before you dig.

A banked curve tilts the road across: the **outside of the curve is higher** than the inside by the bank
percentage of the distance from the centreline (4 % = 4 cm per metre). Straights stay level across.

![A D11 on a 45% banked bend with a cut and fill ribbon, a cyan vertical transition and a cross-slope reading of 42.7%](images/bank_curve_world.jpg)

*Flower Hill in 0.9.3.3, red road R1–R3. Terrain and the machine can obscure the ribbon. Red marks cut, blue marks fill and green marks ground on grade. The compact slip shows the cut remaining at the machine and the cross-slope rising 42.7% to the southeast.*

#### Where a bend's bank comes from

Each bend takes the first of these that applies. The slip says which one (`set`, `auto` or `default`):

1. **Set:** a value you chose with the bank keys, or a `bank` column in an imported design.
2. **Auto:** when `design speed kmh` is above 0, the bank is worked out from the speed and the bend's radius.
3. **Default:** otherwise, `bank percent` (default 0, i.e. level).

#### Per-bend bank keys

| Key | What it does |
|---|---|
| **Ctrl+Num9** | Bank **+0.5 %**, up to **100 %** (45°) |
| **Ctrl+Num3** | Bank **−0.5 %**, down to **0 %** |

- In the map selection panel, type a number from 0 to 100 in **Bank** and press Enter. The input is cross-slope in percent. The angle beside it is in degrees. For example, 84 gives about 40° and 100 gives 45°. The buttons and keys adjust the current value by 0.5 percentage points (12.75 becomes 13.25).
- Toggle **SMOOTH BANK ENTRY: ON / OFF** (`bank auto transition`) in the bend card to ramp smoothly from flat road into the banked curve, and open **LAYERS > BANK DIAGRAM** to view the resizable **Superelevation** cross-slope diagram (its size is remembered between sessions).
- Proposed vertical grade-break transitions render in **teal** on the Map (with `V ... m` length labels), **cyan** in the 3D World Overlay, and as smooth curves on the **Road Profile**.

![Full-screen map showing 45% and 70% banked curves, Smooth Bank Entry ON, teal vertical transitions, Road Profile curves, and the resizable Superelevation diagram](images/map_bank_transitions.jpg)
- **Manual zero** holds the bend level. Click **−0.5** again at zero to return to **Auto** or the default. Both can display 0, so check the Auto label. **Ctrl+Z** restores manual zero and **Ctrl+Y** reapplies the reset.
- Only bends with a fitted curve (**green** or **orange**) can be banked. On a straight, tight or sharp bend you
  get `Bank: B3 has no curve to bank …`; on a stick that is not a bend, `select a road stick with a stick either
  side (a bend)`.
- Release **Shift** before using the bank keys. Check the displayed bank after each press. Without **Ctrl**, **Num9** and **Num3** select stakes.

![Red 5 with 12.75 in BANK % and the half-point buttons below. The map rounds the label to 12.8%.](images/bank_entry.png)

Check **BANK %** for the exact value. The map label rounds 12.75% to 12.8%.

![Red 5 at 30% bank. The survey slip shows a 90 cm rise at the outside edge of the 6 m road.](images/bank_world_30.jpg)

The bank readout gives each edge's height relative to the centreline to the nearest tenth of a centimetre. On a 6 m wide road each edge is 3 m from the centre. At 1.5% bank, the outside edge rises **4.5 cm** and the inside edge drops **4.5 cm**.

#### Auto bank from a design speed

Set `design speed kmh` (e.g. 40) and every bend you have not set gets a bank from the speed and its radius:

- Minimum radius: **R min = V² / (127 · (e_max + f_max))**, with V in km/h and `bank max percent` as e_max.
- Wider bends get less bank; the value is **rounded up to 0.5 %** and never exceeds `bank max percent`
  (default 8 %; the help suggests 8 % for rural roads, 10–12 % for gravel haul roads).
- A bend tighter than R min gets the full `bank max percent`, and the slip warns:
  `R below min for 40 km/h (R min 50 m)`. Raise the radius or lower the speed.

> [!NOTE]
> The side-friction and runoff-gradient numbers behind auto bank and auto runoff follow the shape of the AASHTO
> tables, but the values are **approximate**. Treat auto bank as a good starting point, not a certified design.

#### Runoff: how the bank comes in and out

The bank does not jump in at the curve. It **runs in from level** over `bank runoff m` metres and runs out again
the same way:

| Setting | Default | Effect |
|---|---|---|
| `bank runoff m` | `20` | Length of the transition from level to full bank. **`0` = auto**: each curve gets its own runoff from its bank, the road width and the design speed (10–500 m). Example: a 6 m road at 6 % and 60 km/h gets about 30 m. |
| `bank runoff on tangent` | `1` | Share of the runoff on the straight before the PC (and after the PT). **`1.0`** = all of it on the straight: full bank from PC to PT. **`0.67`** = usual highway practice: two thirds on the straight, one third inside the curve. |
| `road width m` | `6` | Default full width for road segments without a width set in the map. |

Select a road stick in the map and open **Properties**. Use **WHOLE ROAD WIDTH (m)** to set one width for the
road and its future extensions, or use **WIDTH TO #… (m)** for the leg to a specific neighbour. The whole-road field shows
**Varies** when legs have different widths. Enter a new value to make them uniform in one undo step. Type a value
and press Enter, or use **−** and **+** to adjust a displayed width by 0.5 m. Widths are capped at 25 m. Differences
in width taper through curves and near straight joins.

With the defaults (20 m, 1.0) a curve is level 20 m before the PC, at full bank from PC to PT, and level again
20 m after the PT. With 0.67 it is level about 13 m before the PC and reaches full bank about 7 m into the curve.

If a curve is too short to reach full bank (only possible with an on-tangent share below 1), it peaks mid-curve and
the world label reads e.g. `bank 3.2% of 6% (short)`.

#### Curves close together: reverse vs compound

With smooth bank entry on, two close bends can share a transition. If the curves meet with no straight between them, the bank changes over the adjoining arcs. Check **Layers > Bank Diagram** through the join.

- **Reverse curves** (an S-bend: left then right): the high side swaps, so the road passes **through level** on the
  way.
- **Compound or broken-back curves** (two turns the same way): the road **stays banked** throughout, blending from
  one bank to the other with no dip to level.

#### What you see in the world (Ctrl+O)

- A **banked edge ribbon**: the road's two edges at design height along the whole length of a road drawn as an alignment (straights as well as banked curves and their runoff), with
  **cross-bars every 3 m** and a faint fill. On a banked curve the outside edge is visibly higher.
- The ribbon is coloured like the game's own grade grid (**G**), by the ground under it: **red = cut** (ground
  above the design), **blue = fill** (ground below), darker the deeper, at full colour from 30 cm; **green = on
  grade** (within 3 cm); grey where there is no ground to read. Each half of a bar takes its own colour, so you can
  see one edge in cut and the other in fill.
- For the colour in focus (or every colour in **everything** detail, **Ctrl+I**):
  - a mid-curve label such as **`bank 6%  R 25  high side ->`** (the arrow points to the high side on screen);
  - stronger bars labelled **`level`** where the runoff starts and ends, and **`full bank`** where it reaches and
    leaves full bank. These words keep the bank colours: grey at level, orange at full bank.
- **Stakes only** and **lines only** detail hide the curves and the ribbon.


#### What you see on the map (Ctrl+M)

- With the **Curves** layer on, every road drawn as an alignment (3 or more sticks, or a tie to another road) shows its **road edges** in plan along its whole length, thicker towards full bank on banked curves. Each banked span also has bars at the level stations (ink) and full stations (orange), and a mid-curve **arrow to the high side** labelled
  e.g. `bank 6%`. The edges take the same cut / fill colours as the world ribbon (red cut, blue fill, green on
  grade), against the ground that **vs now** / **vs original** picks.
- The **Bank diagram** button (in **LAYERS v**) opens the **SUPERELEVATION** panel (bottom right) for the selected road. It plots the
  cross-slope of each edge along the road:
  - **blue = left edge**, **red = right edge**, as seen travelling from the road's first stick; + means the edge is
    above the centreline;
  - each curve's PC→PT shaded yellow, with dashed `PC` / `PT`, `lvl` and `full` lines;
  - a **`you x%`** line when you stand on the road.

  With nothing to show it says `Select a stick of a road with a bend.` or `No bank on this road: select a bend and
  raise its bank (curve bank up, Ctrl+Num9).`


#### What you see on the survey slip

| Row | Example | Meaning |
|---|---|---|
| **BEND** | `62.0°  R 15.0` | Deflection and radius of the selected bend (with **T / L**: tangent and arc length) |
| **BANK** | `6.0% set` · `4.5% auto` · `level default` | The bend's bank and where it comes from; under it `outside +18 cm at 6 m`, and the `R below min …` warning when it applies |
| **CROSS** | `6.0% up NE` or `level` | The cross-slope **where you stand** (within `road half width` of a banked road) and the compass direction of the high side. It falls towards level through the runoff |


#### Where banks are stored

Only banks you **set** are saved, per save, in `<output>\site_data\<site>\<save>_curve_bank.txt` (beside
`_curve_radii.txt`). Auto and default banks are recalculated from your settings each time. Moving a stick (Num4, map
drag, snap) keeps its bank; deleting and re-planting a stick loses it. See [Per-save files](#82-per-save-files).

---

### 7.3 Baking a banked road to pad sticks (`Ctrl+Num6`)

> [!WARNING]
> Check a bake against the slip and grade grid before you commit machines to it.

In **S&D points**, select an unjoined road with curves enabled and press **Ctrl+Num6**. Check **Elements** for the new read-only strip. This snapshots the road surface in the project and leaves the wooden stakes alone. Select the original road to edit it. To change a fresh bake, undo the bake, adjust the road and bake again. If the road ends in a pad, [detach the approach](#join-a-road-to-a-pad) before baking.

The steps below apply to **Game stakes**. Baking writes the mod's curved and
banked surface into the game's own grade sticks, as a **pad** of stick pairs along both road edges. The game's grade
grid, cut/fill contours and **Hold grade** then follow the banked road using the new pad, and so does
anyone who loads the save without the mod.

#### Before you bake

- `stakeout from = sticks` (the default), `road curves = on`, and you are allowed to edit (not a multiplayer guest).
- Finish setting the radii, banks, runoff and segment widths before baking. A bake is a snapshot.
- **Leave one colour empty.** The bake plants into the first colour with no sticks. If every colour is in use or locked, it
  says `Bake: no unlocked empty colour; clear or unlock one first`.

#### Step by step

1. Select **any stick of the road** (a road of 3+ sticks; a pad stick gives `Bake: select a stick of a road (this is a pad)`).
2. Press **Ctrl+Num6**. The mod checks the whole bake first; if it would fail, nothing is planted (see below).
3. Watch the progress (`Bake: x of y steps...`). Sticks go in through the game's own stick tool, 64 a frame.
   Other edits wait until it finishes.
4. When it ends: `Baked N sticks into <Colour> pad from <Road>; undo removes them`.
5. Check it: the grade grid and contours should show the banked road; the slip's GAME and MOD heights should agree.
6. Optionally hide or clear the original road colour to reduce clutter.

**Undo:** one press of **Ctrl+Z** removes the whole bake.

#### What it builds

- Pairs of sticks at **half the local roadway width** on either side of the centreline, each at the design height there (centreline height
  ± cross-slope), snapped to the game's 0.02 m height steps.
- Pairs at the road ends, every grade break (each straight stick, each PC and PT), every `level` / `full bank`
  station, and evenly along each curve and runoff, closer where the bank twists, so the surface stays within a few
  millimetres of the design.
- An end that joins another road stops at that curve's PC/PT tie rather than running along the other road.

#### When it refuses (nothing is planted)

| Message says | Why | Fix |
|---|---|---|
| `road width too small…` | The width is under 1.1 m somewhere along the bake | Widen that segment |
| `a curve of R x is too tight for a 6 m road` | A radius under half the width + 1 m | Raise that bend's radius |
| `needs N sticks, a colour holds 256` | Too many stick pairs | Narrower road, larger radii, fewer curves, longer runoff, or bake part of the road |
| `too short to bake` | Under 2 stations | Lengthen the road |
| `the pad's outline would not be one loop` | Legs too close (hairpins) | Bake the curves one by one, or give the legs more room |
| `N triangle(s) would reach across to another part of the road` | The game's pad would bridge two legs | Same as above |

It still plants, with a warning, when some triangles end up more than 2 cm off the design, or when a pair lands
within 0.5 m of an existing stick (`N pair(s) left out`).

#### Tips and limits

- Changed the design after baking? **Ctrl+Z** to undo, then bake again.
- A pad's surface carries on past its sticks. If the original road colour is still there, hold your machine to the
  **baked colour**, not **Nearest**.
- The bake is a plain pad of grade sticks: it is saved with the game, exports like any other colour, and works for
  players without the mod.


---

### 7.4 S&D Contour Tracking (`Ctrl+T`)

**Experimental on the public build.** Test on a disposable site. Stop tracking before pausing, changing seats or repositioning, and confirm **OFF** on the slip. The on-foot checks cannot verify blade movement or what happens during a pause.

**Game Hold Grade** works with game designs and the regular game controls. S&D leaves it alone on vehicle entry and exit. Only one controller can move the blade at a time. Game Hold Grade has priority.

1. In solo play on build `25c710534b58`, use the stock dozer or the supported D11. Enable **Road curves** and **S&D tracking** in Roads & Banking.
2. Check that **S&D points** is highlighted on the slip. If needed, switch with **Ctrl+F6**. On the map, select a point on an S&D road with at least two points. An explicit fork or pad join extends that road. Crossing another design does not add it to your route.
3. Stop with the centre and both tips on the road. Release any game hold. Press **Ctrl+T**, click **Tracking** below the map, or click **S&D Contour Tracking** on the slip. **Layers > Curves** changes the drawing. The tool can move immediately.
4. Look for **ON** with **GAME HOLD OFF**. S&D uses the project elevation and cross-slope directly. Changing the game's colour, Nearest or grade offset has no effect on the target.
5. Press **Ctrl+T** again to stop. Manual blade input, float, leaving the seat, the Esc menu and game Hold Grade are designed to release tracking. Check for **OFF** before pausing and again after resuming. A prolonged stall in simulation updates can also release tracking.

On a project road, a blade tip can ride up to 0.75 m past a side edge using the shoulder height. This allowance does not extend the road ends or the pad boundary. **TIP OUT** means S&D has paused its blade commands while a tip is outside coverage. Return within 12 machine steps (about 0.24 seconds) to continue. Tracking stops if the tip stays out or the centre leaves the design. Manual control and game Hold Grade always take priority.

**OFF PLANE** means the tool is outside the error tolerance. A blade can reach its travel limit while the tracks are still high on uneven ground. Stop and turn tracking off before repositioning. Check the approach and take shallower passes. **TIP OUT** concerns coverage, so check the width and position of the blade instead.

This controller is experimental. On other machines or builds you can still use game Hold Grade.

#### Smooth a crest or dip

Grade breaks on straight and curved roads get a vertical curve with live sticks and road curves enabled. Under Roads & Banking, Grade radius (0 to 200 m, default 30) sets how gradually the grade changes. Max grade length (0 to 30 m, default 6) caps the full transition. A 10 percentage point change takes 3 m at the default radius. Short segments shorten the curve to prevent overlap. Set either value to zero to disable smoothing. The smoothed surface runs below a crest or above a dip. Stick heights, design profiles and pads stay unchanged.

Select one road stick on the map to see GRADE BREAK. Auto shows the calculated transition length. On a bend, In and Out show the two lengths in travel order. Type a full length in metres (0 to 30) and press Enter, or use the 0.5 m buttons. A manual length applies to both ends of a bend. Max grade length and short segments still limit the result. Enter 0 for a sharp break or click Auto to clear the override. Overrides are saved per game save.

To let the length vary with the slope, enter 0 to 200 m in **Vertical R (m)** and press Enter. A 40 m radius gives a 2 m transition for a 5 percentage point change and 4 m for a 10 point change, before limits. Each end of a bend uses its own grade change. Entering a radius replaces the manual length. Typing a length or using the length buttons replaces the radius. **Auto** clears either choice. The global smoothing switches and length limits still apply.

![Roads and Banking settings with Grade radius at 30 m and Max grade length at 6 m. Hover over Grade radius for its range.](images/grade_transition.png)

![Survey slip from 0.9.3.3 with HERE reading ON GRADE and CROSS showing a 45.0% rise to the east](images/curves_indicator_slip.png)

![A D11 on a 45% banked bend in 0.9.3.3 with green, blue and red earthwork shading and a bank label along the high side](images/blades_follow_curves.jpg)

For the bank, keep **Tilt lock** (**H**) on automatic.

**Banks on a side hill:** the blade tilts only so far against the machine (the D11: 8.5 degrees). While the tracks
still sit on steep original ground, the machine itself leans more than the bank, and the blade cannot tilt back far
enough: it holds the height at its centre, but the cross-slope comes out wrong. Bench the slope down in passes. Once the
tracks run on near-grade ground, the blade reaches the bank.

**Take care near the road ends.** Keep the centre and both tips over the selected surface. Before driving past the end, stop tracking or check that the road has an explicit connection to the next surface.

---

## 8. Sharing, Importing & Per-Save Files

### 8.1 Folders, export and import

**Check the source first.** Export and Import are disabled in **S&D points**. Press **Ctrl+F6** to switch back to **Game stakes**. Check the sticks you want to share before exporting. The share file leaves out the independent project. If you use a design file for stakeout, switching back restores that configured source instead.

Everything the mod writes lives under its **output folder**: `<game folder>\mod_configs\survey_design\` unless you set
`output folder`. Choose **FILE v > Files** on the map toolbar to open it.

| Folder | What is in it |
|---|---|
| `share\` | `.dtdesign` files to send to other players, and `<save>_owners.txt` for guests |
| `import\` | Files you received and want to plant (`.dtdesign`, `.sticks.csv`, `_owners.txt`) |
| `civil3d\` | CAD exports: LandXML, PNEZD CSV, `.sticks.csv`, original-ground surfaces |
| `site_data\` | Original-ground snapshots per map, and per-save files in `site_data\<site>\` |

#### Export (`Ctrl+E` or map **FILE v > Export**)

Writes `share\<site>_<date-time>.dtdesign` plus a CAD folder in `civil3d\`. The `.dtdesign` is plain text in game
coordinates, one line per stick:

```text
colour,mode,x,z,y,ground,radius,bank
```

- A road stick can have a line directly below it with `grade_length_m` (full length) or `grade_radius_m` (vertical radius). Zero keeps a sharp break. No line means automatic.
- Designs with pads include `pad_max_edge_m`, and closed loops include `loop <colour>` so exported loops round-trip automatically on import. (Older exports without `loop` can be closed after import with `Ctrl+Num7`.) Older mods skip extra lines and use their own defaults. The CAD and `.sticks.csv` files omit these settings.
- Exporting inside full-screen map mode shows a confirmation toast at the top of the map.
- `ground` is the ground under the stick (used for the terrain check), `radius` a bend's chosen radius, `bank` a
  bend's **set** bank %. Empty means "use the default".
- The header says `design v1`, `v2` (radii present) or **`v3`** (set banks present). An older mod refuses a newer
  version and asks to be updated.
- The `.sticks.csv` header is `colour,mode,x,z,elev,radius,bank`.

#### Import (`Ctrl+J` or map **FILE v > Import**)

1. Put the file in `import\` (or switch to your `share\` folder directly with **IMPORT FOLDER** / **SHARE FOLDER**) and load the map it was made for (`stakeout from = sticks`).
2. Open the map (**Ctrl+M**) and choose **FILE v > Import**. Use **REFRESH**, **OPEN FOLDER** and **CLOSE** to manage the list. The list shows files from the **last 7 days**, newest first; **ALL FILES** shows older ones too.

![Import panel with IMPORT FOLDER / SHARE FOLDER switcher, REFRESH, OPEN FOLDER and CLOSE buttons](images/map_import_folders.jpg)
3. Each row shows the file's date, site, stick count and a **terrain check**:

   | Check | Meaning |
   |---|---|
   | **same terrain** (green) | The map grid and the ground under its sticks match |
   | **can't tell** | Older file without ground heights, or ground differs a little (dug since?) |
   | **made on another map / other terrain** (red) | Different map, sticks off the map, or ground well off. It will not sit right here |

4. Press **PLANT**: a note says what it plants and which of your colours it replaces, and the button reads
   **SURE? PLANT**. Press again **within 10 s** to plant.

**Ctrl+J** skips the list: the first press previews the **newest** file in `import\`, a second press within 10 s
plants it.

- If pad trim differs, **File > Import** shows both values. **Plant** and **Ctrl+J** keep your setting. Choose **Apply to all pads** separately to save the file's maximum edge length for every pad, including existing ones. Zero turns trimming off. Undoing an import leaves this setting in place.
- Every colour in the file is cleared and replanted, with its pad/road mode, radii, banks and manual grade breaks. Colours not in the
  file are left alone.
- Sticks within `0.5 m` of another, or past `256` in a colour, are skipped, and the message says how many. Other
  stick edits wait until planting finishes.
- **Ctrl+J** with nothing in `import\` opens the folder in Explorer.
- To try it on your own, copy a `.dtdesign` from `share\` into `import\`.
- **Ctrl+Z** undoes the whole import in one step.
- Only the host can import in multiplayer.

![The map's FILE v > Import list with terrain checks and PLANT buttons](images/map_import_list.jpg)

#### Import preflight

Before importing, run the read-only preflight tool from the optional tools download (`survey_design-tools` zip, `tools\` folder; needs Python 3). It checks the design without changing it or the save:

```powershell
python tools/dt_preflight.py design.dtdesign --save site.save --extent XMIN ZMIN XMAX ZMAX
```

Use `--help` for options, including `--origin` and `--keep`. `--save` reads existing sticks. Supply `--extent` in game coordinates to check map bounds, because the tool does not decode map extents from saves. Without it the report says that bounds need checking. The tool prints its findings; add `--report report.md` or `--report report.json` to write a report.

### 8.2 Per-save files

Stick ids are only unique within one save, so per-bend settings are kept **per save** in `site_data\<site>\`:

| File | Holds |
|---|---|
| `<save>_points.sdpoints` | Solo project, including named elements, points, forks and pad joins |
| `<save>_design_source.txt` | The source the solo save opens on |
| `<save>_points.sdpoints.pre-v…-….bak` | A copy from before an upgrade of the project file format |
| `pending/` | Draft project files for sessions waiting for a named save |
| `<save>_curve_radii.txt` | The radius you chose for each bend |
| `<save>_curve_bank.txt` | Manual banks, grade break lengths, vertical radii and custom road widths |
| `<save>_road_paths.txt` | Manual road connections, branches and detached sticks |
| `<save>_names.txt` | Custom names from the colour legend |
| `<save>_owners.txt` | Multiplayer group owners (see section 9) |
| `<save>_loops.txt` | The order of each loop road (see [Loop roads](#loop-roads-ctrlnum7)) |
| `<save>_ramps.txt` | The ramp stretches you applied (see [Ramping part of a road](#ramping-part-of-a-road-ramp)) |
| `<save>_locks.txt` | Which colours you locked in the legend. A multiplayer guest's locks are not written to disk. |

- `<save>` is the save's file name slugged, e.g. `flower_hill.7.save` → `flower_hill_7`.
- Before the first save, temporary game stake settings can use the prefix `~unsaved_`. Use a fresh save name and check that the named files appear.
- **Save As** can carry colour names, road settings and the solo project to a new slot. A destination with an existing project or source choice is protected. Dirt Town still handles the game save itself.
- Loading another save loads that save's files. A save without its own settings can inherit older per-map radius and owner files.

### Recover a project

1. **Check the site, slot and source.** Show the slip and close the map. Wait for Dirt Town to identify the solo save. Choose **S&D points** for your project or **Game stakes** for wooden stakes. Check the output folder if you recently changed profiles.
2. **If the slip reads Save before exit or Save As new name**, keep the site open. Use **Save As** with an unused name. Wait a few seconds, then check for **Saved project** and the new slot's `_points.sdpoints` file. Keep the original slot and its files until you have reopened the copy.
3. **If an edit says Project exists or Project changed or unreadable**, the edit was cancelled. Copy the entire site folder to a safe location before investigating. Check for another copy of the game, a synced file replacement or a permissions problem. Once the file is readable and stable, reopen the site and verify the layout before editing.
4. **If a file is damaged**, close the game and preserve the current files separately. Restore the matching game save and mod data from your [backup](#upgrade-from-0933). A `.pre-v` backup only captures the project immediately before a format upgrade. It can predate later edits. Keep those copies too.

> [!TIP]
> Keep `site_data\` when you clean up: it holds your original-ground snapshots and per-save settings. Removing
> the mod does not touch it.

---

## 9. Multiplayer: Group Owners (`Ctrl+G`)

**Experimental in 1.0.** Use Game stakes in co-op. Independent S&D projects stay local to solo play. Host and guest permissions still need a reconnect test on the packaged build.

The host's game owns the grade sticks. A guest's stick tool sends each edit to the host. The host can
choose which players may edit which **group** (stick colour). **Only the host needs the mod** for the check to work.

### Host setup

1. Press **Ctrl+G** to open the **GROUP OWNERS** panel (works in single player too, to set things up in advance).
2. Turn **Checking: on**. With it off, nothing is checked.
3. For each of the eight colours pick **All** (everyone), **Host** (host only), or toggle players **1–7**. The host
   (player 0) can always edit.
4. Every change is saved to `site_data\<site>\<save>_owners.txt` and copied to `share\<save>_owners.txt` for your guests.

When a guest tries to edit a colour they may not, the host's game drops the edit and the host sees a short note, such as
`Group owners: player 2's stick on Blue refused`. Nothing in the game's code is hooked until the host turns checking on.

### Guest experience

- **Ctrl+G** shows **`You are player N`** and a read-only view of the rules.
- To see the host's rules: put the host's `<save>_owners.txt` in your `import\` folder and click **Read again**. The
  map legend then shows each colour's owners, e.g. `edit: host only` or `edit: host + 1, 3`.
- The mod's own edit tools (numpad edits, map Edit, import, bake, Clear all, Move all, loops, and the bend radius and bank keys, the first-person radial menu and the map's Radius and Bank buttons) are off for guests: only the host edits. A guest's radius, bank, ramp, loop and lock settings are not written to disk, and a guest starts with no colours locked (an old locks file on the guest's PC is not read).

### Current limitations

- **Silent refusal:** a refused guest edit simply does not appear; the guest gets no message.
- **Rules are not synced:** guests only see them by copying the file.
- **Session player numbers:** rules follow the session's player numbers, not accounts. A player who rejoins may get
  a different number.
- **Build-specific hooks:** checking needs a known game build (**5c25db8fe242**, **25c710534b58**, or **6b14b4017d86**). On any other
  build it stays off (shown in red in the panel) and nothing is blocked.

---

## 10. Settings Reference, Key Reference, Debug Dumps & Troubleshooting

### 10.1 Settings

#### Make smaller height adjustments

1. Open the map (**Ctrl+M**) and choose **SETTINGS**. Hover over a field for help.
2. Find `edit step` and note your current value. Enter `0.02` and press **Enter** to apply it. If a setting is missing from the panel, use the file below.
3. Select a stick, close the map and press **Num8** once. Its mark should rise by 2 cm. **Num2** brings it back down. Restore your previous step when you finish fine grading.

Settings live in `<game folder>\mod_configs\survey_design.ini`. The mod re-reads it about once a second, so changes
apply without a restart. Your own values are kept when you update the mod.

| Setting | Default | Range | What it does |
|---|---|---|---|
| `radial key` | `R` | Key binding | Tap to select or hold for the on-foot menu with any mouse preset. |
| `radial mouse` | `right mouse` | `3 button`, `5 button`, `right mouse` | Choose the [on-foot controls](#on-foot-radial-menu). Only the active preset handles clicks. |
| `select target alternate` | `Mouse3` | Key binding | Select or hold for the radial in 3-button mode. Deselect in right-mouse mode. |
| `clear target alternate` | `Ctrl+Mouse3` | Key binding | Deselect in 3-button mode |
| `select target` | `Mouse4` | Key binding | Select or hold for the radial in 5-button mode |
| `clear target` | `Mouse5` | Key binding | Deselect in 5-button mode |
| `hud corner` | `top left` | `top left`, `top right`, `bottom left`, `bottom right` | Where the survey slip sits |
| `world depth` | `on` | `on` / `off` | Depth-tested 3D world overlay hidden behind terrain and machines (`Ctrl+Shift+O` toggles depth-tested vs. see-through while playing) |
| `volume units` | `m3` | `m3`, `yd3` | Units for cut/fill volumes |
| `edit step` | `0.1` | 0.02–5 m | Height step for Num8 / Num2 (rounded to 0.02 m) |
| `stakeout from` | `sticks` | `sticks`, `design` | `sticks` reads the game's live sticks (needed for game stick editing, import and bake); `design` stakes out from `design file`, view only |
| `design file` | *(empty)* | Path | LandXML, PNEZD, `.dtdesign` or `.sticks.csv` used when `stakeout from = design` (a `.dtdesign` or `.sticks.csv` keeps its bend radii and banks) |
| `road half width` | `4` | 0.5–50 m | Half-width either side of a road centreline for cut/fill, volumes, map tint and the slip's CROSS row |
| `road curves` | `on` | `on` / `off` | Enables curves and rings at bends. Banking, baking, S&D tracking, forks and pad joins require it. A straight S&D road can track with two points. |
| `curve radius` | `15` | 2–1000 m | Starting radius for new bends |
| `curve stick spacing` | `5` | 1–100 m | Distance between numbered rings along a curve |
| `off plane tolerance m` | `0.15` | 0.02–2.0 m | Maximum edge deviation before S&D tracking can show OFF PLANE |
| `blades follow curves` | `on` | `on` / `off` | Enables the experimental **S&D tracking** option in Roads & Banking. Tracking itself starts off on vehicle entry. |
| `bank percent` | `0` | 0–100 % (45°) | Default bank for bends you have not set (when design speed is off). A manual bend setting takes precedence |
| `design speed kmh` | `0` | 0–200 (0 = off) | Auto bank from speed and radius |
| `bank max percent` | `8` | 0–100 % (45°) | Most bank auto can give (e_max). 8 is usual for roads, 10–12 for gravel haul roads; up to 100 (45°) for steep track-style banking |
| `grade radius m` | `30` | 0–200 m | Vertical radius for S&D surfaces. Zero disables smoothing. |
| `grade length m` | `6` | 0–30 m | Maximum transition length, shortened on short segments. Zero disables smoothing. |
| `bank auto transition` | `on` | `on` / `off` | Smoothly ramps a flat road into banked curves using at least the auto runoff length; `off` starts bank abruptly at the curve PC |
| `bank runoff m` | `20` | 0–500 m, **0 = auto** | Length of the level-to-full-bank transition. 0 gives each curve its own runoff |
| `bank runoff on tangent` | `1` | 0–1 | Share of the runoff on the straight: 1 = all, 0.67 = two thirds |
| `cut slope` | `2` | 0 = none, up to 20 (run:rise) | Side slope (2 = 2:1) from a road shoulder or pad edge up to the ground where the design is below it; the cut / fill tint, proposed contours and volumes follow it to the daylight line |
| `fill slope` | `2` | 0 = none, up to 20 (run:rise) | Side slope from a road shoulder or pad edge down to the ground where the design is above it |
| `pad max edge m` | `0` | 0 = off, 2–1000 m | Leaves long triangles out of the mod's pad surface. Dirt Town's grade grid and Hold Grade use the original game pad. See **Long triangles** in §5. |
| `slope reach m` | `15` | 0–100 m | How far past the edge a side slope is followed. A slope stops where it meets the ground (daylight) or at this reach, whichever comes first. One that has not met the ground by the reach is left short (volumes say so) |
| `road width m` | `6` | 0.01–25 m | Default full width for both sources. Set individual road and leg widths in Properties. The map warns below 1 m. |
| `design vehicle` | `haul truck` | haul truck, dump truck, loader, excavator, pickup, dozer (or 1–6) | The machine the map's **Vehicle** button draws to scale and checks bends against. Sizes from the game's own machine files. The button beside **Vehicle** on the map changes it too |
| `vehicle wheelbase m` | `0` | 0.5–30 m, 0 = preset | Front axle to rear axle |
| `vehicle width m` | `0` | 0.5–20 m, 0 = preset | Overall width |
| `vehicle length m` | `0` | 0.5–40 m, 0 = preset | Overall length. It is never set shorter than the wheelbase |
| `vehicle steer deg` | `0` | 5–60 degrees, 0 = preset | Most the front wheels turn. Tightest bend = wheelbase / tan(steer) + width / 2 (articulated haul truck and loader: steer is the hinge angle) |
| `grade ok percent` | `15` | 0.5–100 % | Map **Grades**: legs up to this grade (up or down) show green |
| `grade max percent` | `25` | 0.5–100 % | Legs up to this show amber (at your own risk); steeper show red. It is never set below `grade ok percent` |
| `undo steps` | `50` | 1–500 | How many edits Ctrl+Z can undo; cleared when another save or site loads |
| `playtest mode` | `off` | off, benchmark, record, guided | Local testing. Benchmark logs timings. Record saves events and F8 snapshots. Guided also shows the test panel. Check evidence for save names, bindings and coordinates before sharing. All three modes also log **hitches** (see below). |
| `async save io` | `off` | off / on | Background file writes and log polling. Let saves finish before quitting. Forcing the game closed can leave the previous file on disk. |
| `survey spacing` | `0.5` | 0.25–10 m | Grid spacing for original-ground capture |
| `origin easting` | `0` | −1,000,000,000 to 1,000,000,000 | Added to easting (`easting = x + origin easting`) |
| `origin northing` | `0` | −1,000,000,000 to 1,000,000,000 | Added to northing (`northing = −z + origin northing`) |
| `output folder` | *(empty)* | Folder path | Root for `share\`, `import\`, `civil3d\`, `site_data\`. Empty = `<game folder>\mod_configs\survey_design` |

The vehicle overrides apply to whichever `design vehicle` preset is picked. A value of `0` keeps the preset's own size.

**Settings the map's SETTINGS panel does not show.** The panel lists the units, road, bank, slope, pad and grade settings, and `design vehicle`. Edit these in `survey_design.ini` instead: `stakeout from`, `design file`, `vehicle wheelbase m`, `vehicle width m`, `vehicle length m`, `vehicle steer deg`, `survey spacing`, `origin easting`, `origin northing`, `output folder`, `playtest mode`, `async save io` and every key binding.

**Hitch log (`playtest mode` benchmark, record or guided).** Any frame longer than 100 ms is a hitch. The mod writes one record for it under `<output folder>\evidence\`, with the frame time, the mod's share (update and draw), the game's share, and the cost per layer (ground, design, contours, tint) and per hook (map, world, first person, multiplayer, file I/O, capture). The first 600 hitches of a session are recorded; later ones are only counted. It is for testing and is off by default.

### 10.2 Keys

Numpad keys need **Num Lock on**. Change any key in the ini; `none` turns a key off. Press **Ctrl+K** in game to see
the keys you have now.

![The S&D points card shows Ctrl+K for the card and Ctrl+T for tracking. This player uses the 3-button mouse preset.](images/sd_key_card.jpg)

Under **RADIAL ON FOOT**, check the bindings for the [on-foot radial menu](#on-foot-radial-menu). Check your preset before using **Mouse3**. It selects with the 3-button preset and deselects with the right-mouse preset.

Under **EDIT POINTS** or **EDIT STICKS**, look for **Ctrl+Z** to undo and **Ctrl+Y** to redo. Both work with the map open or closed.

**Upgrading from 0.9.0?** If undo was still on **Numpad 0**, 0.9.1 switches it to **Ctrl+Z** once. Other bindings stay as you set them. You can switch back to **Numpad 0** in the ini after the first run.

#### Views and survey

| Key | Setting | What it does |
|---|---|---|
| **Ctrl+U** | `show hud` | Show / hide the survey slip |
| **Ctrl+K** | `show keys` | Show / hide the key card |
| **Ctrl+O** | `show in world` | Show / hide the world overlay |
| **Ctrl+I** | `world detail` | Cycle overlay detail: focus, everything, stakes only, lines only |
| **Ctrl+F6** | `independent design` | Switch between the configured source and S&D points in solo play |
| **Ctrl+F7** | `zero stake road` | Experimental temporary road at the blade. Use a solo test site with all game groups empty on public build `25c710534b58`. Sit in a dozer, close the map and turn off S&D points and game Hold Grade. |
| **Ctrl+M** | `show map` | Open / close the map |
| **Ctrl+L** | `area survey` | Capture original ground; twice within 4 s re-takes it; during a capture, stops it |
| **Ctrl+PageUp** | `radius up` | Larger fallback capture area |
| **Ctrl+PageDown** | `radius down` | Smaller fallback capture area |
| **Ctrl+B** | `volumes` | Measure cut/fill volumes. Press again to hide or re-measure. With quantities on, **Ctrl+Shift+B** switches between the summary and detailed slip. |

#### Picking a stake

| Key | Setting | What it does |
|---|---|---|
| **Num9** | `next stake` | Next stake in this colour |
| **R** | `radial key` | Tap to select or hold for the on-foot menu |
| **Mouse3** | `select target alternate` | 3-button preset: tap to select or hold for the radial menu |
| **Ctrl+Mouse3** | `clear target alternate` | 3-button preset: deselect |
| **Mouse4** | `select target` | 5-button preset: tap to select or hold for the radial menu |
| **Mouse5** | `clear target` | 5-button preset: deselect |
| **Num7** | `previous stake` | Previous stake in this colour |
| **Num1** | `next colour` | First stake of the next colour |
| **Num3** | `nearest stake` | Stake nearest to you |
| **Num-** | `clear selection` | Clears the selected stake; says `No stake selected` only when a stake was cleared (while typing a height, Num- deletes a digit instead) |

#### Editing sticks

| Key | Setting | What it does |
|---|---|---|
| **Num8** | `raise stake` | Raise by `edit step` |
| **Num2** | `lower stake` | Lower by `edit step` |
| **Num5** | `type height` | Type an exact height (below) |
| Numpad * | `level colour` | Set every stick of the colour to the selected stick's height |
| **Num/** | `grade road` | Grade an open road or the stretch between RAMP FROM and TO. Loops require both marks. |
| **Num4** | `move stake here` | Move the stick to where you stand (keeps its height) |
| **Num6** | `snap to curve` | Snap onto the nearest ring of another colour's curve (30 m) |
| **Ctrl+Num4** | `snap to edge` | Snap a pad stick or road end onto the nearest edge of another road (30 m), at its height |
| **Ctrl+Num0** | `delete stake` | Delete the selected stick |
| **Ctrl+Z** | `undo edit` | Undo the last edit, import or bake (`undo steps`, 50 by default) |
| **Ctrl+Y** | `redo edit` | Redo what undo last took back; a new edit clears it |

#### Curves and bank

| Key | Setting | What it does |
|---|---|---|
| **Ctrl+Num8** | `curve radius up` | Next larger bend radius (3–200 m) |
| **Ctrl+Num2** | `curve radius down` | Next smaller bend radius |
| **Ctrl+Num9** | `curve bank up` | Bend bank +0.5 % (max 100 %, 45°) |
| **Ctrl+Num3** | `curve bank down` | Bend bank −0.5 %; at 0 % again: back to auto / default |
| **Ctrl+Num5** | `place curve sticks` | Plant a stick on every ring of the road's curves |
| **Ctrl+Num6** | `bake bank to pad` | In Game stakes, create a pad in an empty colour. In S&D points, make a read-only strip from the road. |
| **Ctrl+T** | `follow curves` | Start or stop independent tracking on the selected S&D road |
| **Ctrl+Num7** | `loop road` | Close a road or tidy a loop. Press twice within 4 seconds on a loop to reopen it |
| **Ctrl+Num1** | `loop stick later` | Swap the selected stick with the next one on the loop |

#### Sharing and multiplayer

| Key | Setting | What it does |
|---|---|---|
| **Ctrl+E** | `export design` | Export to `share\` and `civil3d\` |
| **Ctrl+J** | `import design` | Preview the newest import; again within 10 s to plant |
| **Ctrl+G** | `group owners` | Open / close the Group Owners panel |

#### Typing a height (after **Num5**)

| Key | What it does |
|---|---|
| **Num0–Num9**, **Num.** | Digits and decimal point |
| **Num+** | Make the height negative / positive |
| **Num−** | Delete the last digit |
| **Enter** | Apply (rounded to the game's 0.02 m steps) |
| `Num*` | Cancel (it also cancels itself after 30 s) |

> [!CAUTION]
> **Never press Backspace** to delete a digit. It is the game's **respawn** key. Use **Num−**.

### 10.3 F8 debug dumps and bug reporting

**F8 is the game's own debug-dump key** (not a mod setting). Press it the moment something goes wrong.

- **Where:** `%APPDATA%\Dirt Town\<account>\dumps\`, as a zip named with your account and the date and time. In game:
  **Esc** menu > **OPEN DUMPS FOLDER**.
- **Inside:** `shot.jpg` (the 3D view, no UI), `shot_ui.jpg` (with the UI: slip, overlay, map), `state.txt` (game
  state, including the camera), `sticks.toml` (your grade sticks), the game's logs, and more.
- **Not inside:** the mod's log. `<game folder>\mods\modloader.log` is separate and holds every mod line (bake stats,
  tracking status, banks and radii loaded, the camera at F8).

**To report a bug**, use the Nexus **Bugs** tab or [open a GitHub issue](https://github.com/SRP1612/dirttown-survey-design/issues).

1. Include your mod version, game build and loader version from `modloader.log`. State whether the slip showed Game stakes, S&D points or Design file.
2. List the steps, expected result and what happened. Include the exact message if an edit was refused.
3. Keep the original F8 ZIP and log locally. Include a reviewed screenshot or relevant log lines with private details removed.

> [!IMPORTANT]
> The ZIP name can include your Steam account number. Check the contents for account details, folder paths, save names and design coordinates before sharing. Renaming the ZIP changes only its name.

**For a screenshot** of what you see, press **F8** and use `shot_ui.jpg` from the dump (it includes the mod's
slip, overlay and map).

### 10.4 Troubleshooting and FAQ

**My points disappeared.** [Check the source](#choose-a-design-source), then check **Elements** for a hidden road or pad. Switching clears the selection. In Focus view, select a point to see the full overlay again. For save warnings, follow [Recover a project](#recover-a-project).

**The mod does not appear.** If `modloader.log` says `Native plugins skipped`, [check your game build](#what-you-need). Reinstalling the ZIP cannot fix an unsupported build. Otherwise, check for the Mod Loader banner on the main menu and make sure either
the zip sits directly in `<game folder>\mods\` or `mod.toml` and `survey_design.dll` sit directly in
`<game folder>\mods\survey_design\`, not both. A leftover `mods\survey_design\` folder without the DLL can hide the
zip: delete or rename it once your files have moved. Look for `survey_design` lines in
`<game folder>\mods\modloader.log`.

**Numpad keys do nothing, or turn the camera.** Turn **Num Lock** on.

**A key does nothing, or does something else.** The game or another mod may use the same key. Change it (or set it to
`none`) in `survey_design.ini`, and press **Ctrl+K** to see your keys. An ini kept from an older version keeps your old
values, which can differ from the new defaults.

**I can't see the world overlay, or a colour is missing.** Press **Ctrl+O**, and check the map legend for a hollow
`(world off)` swatch. If the slip keeps saying `WORLD: no camera yet`, report it with the `dt_game: camera` lines from
`modloader.log`.

**My character respawned while I typed a height.** **Backspace** is the game's respawn key. Use **Num-** to delete.

**Editing, import or bake say they need the game's sticks.** Set `stakeout from = sticks` (the default). For **Ctrl+T**, switch to S&D points with **Ctrl+F6** and select an S&D road.

**ELEV shows `--`, or live sticks / the world overlay stopped after a game update.** The mod does not recognise this
game build (or you are off the map). On an unknown build it turns its live features off rather than guess, and
`modloader.log` says so. Wait for a mod update and report the build.

**The stakeout block is missing.** With `stakeout from = design`, `design file` must be the full path of a file
that exists. With `sticks`, the site needs at least one stick.

**Imported sticks vanished.** The game was still in the site and saved over the file. Go to the main menu, then
import again (restore from `backups\` if a tool wrote into the save).

**A pad fills in a corner I wanted left out.** The game draws a pad's outline round the **outside** of its sticks,
so an L-shaped or other concave pad fills its inside corner. Split it into two pads (two colours).

**A switchback road joins its legs with a straight.** The game links a road's sticks by position (section 7.1), so a
deep U can link across its opening. Put each leg in its own colour and tie them with a junction.

**A ring road cuts across the middle or veers off.** Make it a loop road (**Ctrl+Num7**, section 7.1) for the S&D overlay. Game Hold Grade follows the game order.

**A junction will not tie.** It is on the other road's bend or inside its curve, or at its very end. Move it onto a
straight part, as the slip says.

**After a game update.** Check `modloader.log` against [the compatibility table](#what-you-need). On an unknown build, the loader can skip native plugins entirely. Live stakes, multiplayer permissions and S&D tracking depend on the game build.

**Uninstalling.** Close the game and remove the mod ZIP or extracted `mods\survey_design\` folder. Wooden stakes and baked game pads stay in the game save. Keep your INI and output folder with your saves. Your independent layouts and baked project strips live there. Removing that folder can erase them.

---

## 11. Civil 3D integration

Survey and Design moves surveys and grading designs between Dirt Town and Autodesk Civil 3D (or any CAD tool that reads LandXML 1.2, Esri ASCII DEM grids, and PNEZD point files).

### 11.1 Overview and coordinates

#### What goes each way

1. **Out of Dirt Town:** export the site's original-ground snapshot and your grade sticks in game with **Ctrl+E** (LandXML surfaces, Esri ASCII `.asc` DEM grids, LandXML feature lines, and PNEZD point CSVs), or survey the live ground with `tools\dt_survey.py`.
2. **In Civil 3D:** lay out pads and road centrelines against the site surface using site feature lines.
3. **Back into Dirt Town:**
   - **In game (recommended, no Python needed):** preview and stake out the file with `stakeout from = design`, or convert it with **Ctrl+E** and plant it live with **Ctrl+J**.
   - **Direct save write (alternative):** write feature lines or CSVs into a `.save` file with `tools\dt_sticks.py` while the game is closed or at the main menu.

#### In-game tools vs optional Python scripts

- **In-game export and live planting need no Python.** **Ctrl+E**, `stakeout from = design`, and **Ctrl+J** are built into `survey_design.dll`. This is the recommended way to export a site and bring a Civil 3D design back in.
- **Where to get the optional Python tools (`tools\dt_survey.py`, `tools\dt_sticks.py` and `tools\dt_preflight.py`):** they are no longer in the main release zip. Download them from the [`tools` folder on GitHub](https://github.com/SRP1612/dirttown-survey-design/tree/main/tools) (repo: https://github.com/SRP1612/dirttown-survey-design), or get the optional **Civil 3D tools** file (`survey_design-tools-<version>.zip`) from the mod's Nexus **Files** tab.
- **Python requirements:** needs Python 3.8 or newer on Windows, standard library only (no `pip install`). Keep the `tools` folder anywhere you like, not in the game folder (for example `C:\DirtTownTools\tools\`). Run commands from the folder that holds `tools\`; the scripts create `surveys\` and `backups\` next to `tools\`.

#### Metric units and coordinate mapping

Every coordinate, elevation, spacing, and radius in exported and imported files is in **metres** (`linearUnit="meter"`). Start your Civil 3D drawing from a metric `.dwt` template (such as `_AutoCAD Civil 3D (Metric) NCS.dwt`) so imports land at 1:1 scale.

> [!NOTE]
> Setting `volume units = yd3` in `survey_design.ini` only changes the on-screen **CUT / FILL / NET** readout to cubic yards. File coordinates, heights, spacings, and radii stay in metres.

Dirt Town uses `+X` = east, `+Z` = south (`-Z` = north), and `+Y` = elevation. The mod and scripts flip the north/south axis and add an optional false origin `(E0, N0)` (default `0, 0`):

```text
Dirt Town  -->  Civil 3D:
  Easting   =  x + E0
  Northing  = -z + N0
  Elevation =  y

Civil 3D   -->  Dirt Town:
  x         =  Easting - E0
  z         = -(Northing - N0)
  y         =  Elevation
```

#### Keeping the false origin consistent

By default, `E0 = 0` and `N0 = 0`. If you want positive local coordinates (for example `1000 1000`) or real-world grid coordinates (for example `523400 4120500`), set the same `E0` and `N0` everywhere you use them:

1. `<game folder>\mod_configs\survey_design.ini`:
   ```ini
   origin easting = 1000
   origin northing = 1000
   ```
2. `dt_survey.py`: `--origin 1000 1000`
3. `dt_sticks.py`: `--origin 1000 1000`

Each `civil3d\<name>\` export folder and `surveys\<NAME>\` run folder includes `run_info.txt` (and `<name>_original_ground.run_info.txt` beside original-ground exports), which records the `origin E0 N0` used when the files were written.

| File format | Coordinate order | Uses false origin `(E0, N0)`? |
|---|---|---|
| LandXML (`.xml`) | `Northing Easting Elevation` | Yes (Civil 3D coordinates) |
| PNEZD CSV (`.csv`) | `Point,Northing,Easting,Elevation,Description` | Yes (Civil 3D coordinates) |
| Esri ASCII DEM (`.asc`) | `xllcorner` (easting), `yllcorner` (northing) | Yes (Civil 3D coordinates) |
| `.dtdesign`, `.sticks.csv`, `.game.csv` | `x, z, y` (or `x, z, elev`) | No (game coordinates, so shared files work for every player) |

> [!IMPORTANT]
> Dirt Town saves reject sticks with `|x| >= 100,000 m` or `|z| >= 100,000 m`. `dt_sticks.py` also rejects `|elev| >= 100,000 m`, and in-game `.dtdesign` / `.sticks.csv` import and live planting reject `|y| >= 10,000 m`. If you work in UTM or State Plane coordinates, set `origin easting` and `origin northing` (and `--origin E0 N0`) so `(x, z)` shifts back onto the map.

---

### 11.2 Exporting terrain and designs

You can export from inside the game with **Ctrl+E** (writes your active sticks or loaded design plus the site's captured original ground), or query the live terrain from outside with `tools\dt_survey.py`.

#### Option 1: in-game export (`Ctrl+E` or map **FILE v > Export**)

When the site has at least one stick (or a `design file` is loaded), press **Ctrl+E** or choose **FILE v > Export** on the map (**Ctrl+M**).

Files go under `<game folder>\mod_configs\survey_design\` unless you set `output folder` in `survey_design.ini` (**FILE v > Files** on the map opens it). Alongside `share\<site>_<date-time>.dtdesign`, the mod writes a timestamped folder:

```text
<output folder>\civil3d\<site>_design_<YYYYMMDD-HHMMSS>\
```

With `<name>` standing for `<site>_design_<YYYYMMDD-HHMMSS>`, that folder holds:

| File in `civil3d\<name>\` | Contents |
|---|---|
| `<name>.xml` | LandXML 1.2 `<PlanFeatures>` in Civil 3D coordinates (`N E Elev`). Each colour becomes `<PlanFeature name="GreenPad">` or `"BlackRoad"`. Pads with 3+ outline sticks are closed loops; interior peak or dip sticks are written as `<PlanFeature name="GreenPadInner">` (`<PntList3D>`). A 1-stick colour has no line segments, so its point appears only in the CSV files. |
| `<name>.csv` | Headerless PNEZD CSV (`point,northing,easting,elevation,description`) in Civil 3D coordinates, numbered `1..N` across all colours (including 1-stick colours and interior pad sticks) with descriptions like `GREEN PAD` or `BLACK ROAD`. |
| `<name>.sticks.csv` | Headered CSV (`colour,mode,x,z,elev,radius,bank`) in game coordinates. `radius` (m) and `bank` (%) are filled in on road bends where set. |
| `run_info.txt` | Site name, source, timestamp, active `origin E0 N0`, and file list. |
| `<name>_original_ground.xml` | *(When original ground is captured)* LandXML 1.2 TIN `<Surface>` (`EG_<name>_original_ground`) with `<Pnts>` and `<Faces>`. |
| `<name>_original_ground.asc` | *(With original ground)* Esri ASCII DEM grid (`NODATA_value -9999`), suited to large maps in Civil 3D. |
| `<name>_original_ground.csv` and `.game.csv` | *(With original ground)* Headerless Civil 3D PNEZD points (`desc` = `EG`) and game `x,z,y,desc` grid points. |
| `<name>_original_ground.png` and `.run_info.txt` | *(With original ground)* North-up shaded preview image and grid metadata. |

**Exporting a fresh map with no sticks yet:** wait a few seconds after loading the site until **CAPTURING** finishes on the slip, plant one temporary stick, and press **Ctrl+E** to write `_original_ground.*`.

#### Option 2: live ground survey (`tools\dt_survey.py`)

`dt_survey.py` reads the **current** ground of a running site through the Mod Loader's `mods\kit_cmd.txt` and `mods\modloader.log`. It works on a site with no sticks, and reflects any digging already done.

The game must be running, loaded into a site, and **unpaused** while `dt_survey.py` runs. Open PowerShell in the folder that holds `tools\`:

```powershell
# 1. Dry run: reads map bounds from run.*.log, probes 7 points, and estimates point count and time
python tools\dt_survey.py map --dry

# 2. Whole-map survey at 1 m spacing (default spacing for 'map' is 1 m)
python tools\dt_survey.py map --spacing 1

# 3. Larger maps: 2 m spacing and 10,000 points per batch (default batch is 2000; longer frame hitches)
python tools\dt_survey.py map --spacing 2 --batch 10000

# 4. Rectangle in game coordinates: area <x0> <z0> <x1> <z1> (default spacing is 2 m)
python tools\dt_survey.py area -120 -80 120 80 --spacing 1

# 5. Square around your machine or walker: --radius 60 surveys 120 x 120 m (default radius 50, spacing 2 m)
python tools\dt_survey.py here --radius 60 --spacing 1

# 6. Spot heights from a CSV (needs header 'x,z' or 'easting,northing', plus optional 'desc')
python tools\dt_survey.py shots check_points.csv

# 7. False origin and custom game folder (--game defaults to C:\Program Files (x86)\Steam\steamapps\common\Dirt Town)
python tools\dt_survey.py map --spacing 1 --origin 1000 1000 --game "D:\SteamLibrary\steamapps\common\Dirt Town"
```

Other options: `--out NAME` sets the run folder name, `--dir PATH` changes the parent output folder, `--log-dir PATH` points to the game's `run.*.log` folder if it is not under `%APPDATA%`, and `--timeout SECONDS` changes the per-batch wait (default `20`). Run `python tools\dt_survey.py -h` for the full list.

By default, each run writes `surveys\<NAME>\` next to `tools\` (`<NAME>` is `<site>_<kind>_<YYYYMMDD-HHMMSS>`):

| File | Modes | Contents |
|---|---|---|
| `<NAME>.xml` | `map`, `area`, `here` | LandXML 1.2 TIN surface (`EG_<NAME>`) with points and counter-clockwise triangle faces |
| `<NAME>.asc` | `map`, `area`, `here` | Esri ASCII DEM grid (`NODATA_value -9999`, cell corner shifted by half a cell so grid centres sit on the surveyed points) |
| `<NAME>.csv` | All (including `shots`) | Headerless PNEZD CSV (`EG` or shot `desc`; off-map points omitted) |
| `<NAME>.game.csv` | All (including `shots`) | Game-coordinate CSV with header `x,z,y,desc` (no false origin; empty `y` off the map) |
| `<NAME>.png` | `map`, `area`, `here` | 8-bit north-up shaded relief preview (black = no data) |
| `run_info.txt` | All (including `shots`) | Command, site, timestamp, `origin E0 N0`, grid size, and missing-point count |

---

### 11.3 Importing Dirt Town files into Civil 3D

Start a new Civil 3D drawing from a metric (metres) `.dwt` template first.

#### LandXML surface or feature lines (`.xml`)

Use this for exported feature lines (`<name>.xml`) and for surfaces on small or medium maps:

1. Open the **Insert** ribbon tab > **Import** panel > **LandXML** (or run `LANDXMLIN`).
2. Pick `<name>_original_ground.xml`, `<survey>.xml`, or `<name>.xml` and click **Open**.
3. Leave **Surfaces** and **PlanFeatures** ticked and click **OK**.
4. Surfaces appear under **Toolspace** > **Prospector** > **Surfaces** as `EG_<name>_original_ground` or `EG_<survey>`. Exported sticks arrive as 3D feature lines (`GreenPad`, `BlackRoad`, and `<Colour>PadInner` where a pad had interior sticks).

#### DEM surface (`.asc`) for large maps

On large maps at `0.5 m` or `1 m` spacing, a LandXML TIN takes minutes to parse and uses heavy memory. Load the Esri ASCII DEM instead:

1. In **Toolspace** > **Prospector**, right-click **Surfaces** > **Create Surface from DEM** (or create an empty TIN surface, expand **Definition**, right-click **DEM Files**, and click **Add**).
2. Set **Files of type** to **ESRI ASCII Grid (`*.asc`)**.
3. Pick `<name>_original_ground.asc` or `<survey>.asc` and click **Open**. It lands at the same coordinates and false origin as the LandXML files.

#### PNEZD points (`.csv`)

Use this for `dt_survey.py shots` output or to inspect numbered stick points from `<name>.csv`:

1. Open the **Home** ribbon tab > **Create Ground Data** > **Points** > **Point Creation Tools**.
2. Click **Import Points** on the right end of the toolbar.
3. Click **+** and select `<survey>.csv` or `<name>.csv`.
4. Set the format to **PNEZD (comma delimited)** (these files have no header row).
5. Optionally add the points to a point group, then click **OK**.

---

### 11.4 Drawing and naming feature lines in Civil 3D

#### Feature line setup

1. **Use site feature lines:** draw pads and road centrelines as feature lines in a Civil 3D site (**Home** > **Create Design** > **Feature Line**), or convert alignments, polylines, or corridor lines into site feature lines.
2. **Give every vertex an elevation:** check in **Elevation Editor** that every PI and elevation point has a valid height. `dt_sticks.py` aborts if any vertex has none.
3. **Close pads and keep roads open:**
   - Draw a **pad** as a closed 3D loop of at least 3 vertices. For interior peaks or dips, add a second feature line inside it named `<PadName>Inner` (exact suffix `Inner` attached to the outer pad's name, with `Pad` in both names, for example `GreenPad` and `GreenPadInner`; a Civil 3D feature line needs at least 2 vertices, or use PNEZD/CSV for a single interior point).
   - Draw a **road** as an open 3D centreline. Circular horizontal arcs work; do not use spirals.
4. **Name each feature line** in **Properties** with one Dirt Town colour and `Pad` or `Road`.

#### Naming rules

Colour and mode words are matched case-insensitively anywhere in the feature line name (or PNEZD description), with or without spaces, underscores, hyphens, or numbers:

| Colour | Slip tag | Colour word | Mode word | Examples |
|---|---|---|---|---|
| Red | `R` | `red` | `pad`, `road` | `RedPad`, `Red_Road`, `RED PAD`, `red-road-1` |
| Blue | `B` | `blue` | `pad`, `road` | `BlueRoad`, `BluePad`, `BLUE_ROAD`, `Blue Pad` |
| Yellow | `Y` | `yellow` | `pad`, `road` | `YellowPad`, `Yellow_Road`, `YELLOW PAD` |
| Green | `G` | `green` | `pad`, `road` | `GreenPad` (+ `GreenPadInner`), `Green Road` |
| Black | `K` | `black` | `pad`, `road` | `BlackRoad`, `Black_Pad`, `BLACK ROAD 1` |
| Purple | `P` | `purple` | `pad`, `road` | `PurplePad`, `PurpleRoad`, `purple_pad` |
| Pink | `p` | `pink` | `pad`, `road` | `PinkRoad`, `Pink_Pad`, `PINK ROAD` |
| Cyan | `C` | `cyan` | `pad`, `road` | `CyanPad`, `Cyan_Road`, `Cyan Road` |

- **Use one colour word per name.** If two appear, `dt_sticks.py` and the world overlay pick the word that appears earliest in the text, whereas **Ctrl+E** checks in `Red..Cyan` palette order.
- **`pad` beats `road`** if both words appear in one name.
- **If `pad` and `road` are both omitted:** in LandXML (and in-game PNEZD), a closed loop of 3+ points whose ends meet within `0.01 m` becomes a `pad`, and an open chain becomes a `road`. In `dt_sticks.py` PNEZD imports, omitting both words always defaults to `road`, so write `PAD` or `ROAD` explicitly.
- **If no colour word is present:** `dt_sticks.py` skips uncoloured LandXML feature lines and refuses uncoloured PNEZD rows. In game, `stakeout from = design` draws uncoloured features in off-white, and **Ctrl+E** assigns unused colours to at most 8 of them.
- **Interior pad lines (`<PadName>Inner`):** in game (`stakeout from = design`), the suffix `Inner` is case-sensitive and must match `<PadName>` with nothing between or after (for example `GreenPad` and `GreenPadInner`).

#### LandXML and Dirt Town geometry limits

> [!WARNING]
> Both the mod's LandXML reader and `dt_sticks.py` read **only `<PlanFeature>`** elements (`<Line>`, `<Curve>`, and `<PntList3D>`). `<Surface>`, `<Breaklines>`, `<Alignment>`, `<Profile>`, `<Spiral>`, `<Corridor>`, and `<CgPoints>` elements in a LandXML file are ignored. Convert alignments, profiles, polylines, or corridor strings to site feature lines (without spirals), or export COGO points as PNEZD CSV.

- **8 colours, one pad or road per colour, 256 sticks per colour:** each colour holds either one pad (plus optional `<PadName>Inner`) or one road, up to 256 sticks. Both LandXML readers split circular `<Curve>` arcs into straight chords of about `5 m` (interpolating height evenly from arc start to arc end), so long curved roads add vertices quickly.
- **Pads use a convex hull:** once planted as grade sticks, the game wraps each pad's outer edge round the 2D convex hull of its sticks and triangulates interior sticks as peaks or dips. An L-shaped or U-shaped pad fills across its inside corner; split concave shapes into two convex pads of different colours.
- **Roads link by position (`GameRoadOrder`):** `stakeout from = design` draws a LandXML road in vertex order, but live game sticks link spatially (Section 7.1). Tight switchbacks or U-turns in one colour can cross-link across their legs; split them into two road colours joined at the turn.
- **`0.02 m` height steps and `0.5 m` stick spacing:** grade stick heights snap to `0.02 m` steps, and consecutive vertices within `0.01 m` are merged. The game's stick tool requires `0.5 m` horizontally between sticks: in-game planting (**Ctrl+J** / map **IMPORT**) skips sticks closer than `0.5 m`, whereas `dt_sticks.py` warns and writes them into the save.

---

### 11.5 Exporting from Civil 3D

#### LandXML feature lines (`.xml`, recommended)

1. Open the **Output** ribbon tab > **Export** panel > **Export to LandXML** (or run `LANDXMLOUT`).
2. Click **Uncheck All** so surfaces, alignments, profiles, corridors, and pipe networks are left out.
3. Expand **Sites** > `<Your Site>` > **Feature Lines** and tick your named feature lines.
4. Click **OK** and save `design.xml`.

#### Point and spreadsheet CSV formats

- **PNEZD CSV (no header, works in game and with `dt_sticks.py`):** export Civil 3D COGO points as **PNEZD (comma delimited)** with no header row. Put the colour and mode in the description (`GREEN PAD`, `BLACK ROAD`). Sticks sort by point number within each colour:
  ```csv
  1,1040.0000,1020.0000,115.2000,GREEN PAD
  2,1040.0000,1050.0000,115.2000,GREEN PAD
  3,1015.0000,1050.0000,115.2000,GREEN PAD
  4,1005.0000,990.0000,114.0000,BLACK ROAD
  5,1025.0000,1018.0000,115.2000,BLACK ROAD
  ```
- **Headered CSV (`colour,mode,x,z,elev` or `colour,mode,easting,northing,elevation`):**
  - `colour,mode,x,z,elev` (raw game coordinates) works in both `dt_sticks.py` and the mod (`design file` and `import\*.sticks.csv`).
  - `colour,mode,easting,northing,elevation` (Civil 3D coordinates, shifted by `--origin E0 N0`) is for **`dt_sticks.py` only**. Do not pass an `easting,northing` headered CSV to `design file` or `import\` in game: the mod reads headered `colour,...` CSVs positionally as game `x, z, y` without flipping northing or subtracting `origin`.
  - Use the spelling `colour` in the header so `dt_sticks.py` accepts it.

---

Before importing, the optional preflight checks a design without writing a save:

```powershell
python -I tools\dt_preflight.py design.xml --origin 500000 4000000 --report preflight.md
```

Use the same origin as the import. It reports bounds, colour mapping, capacity, spacing and
unsupported geometry; exit codes are 0 clean, 1 warnings and 2 errors. Add `--extent xmin zmin
xmax zmax` in game coordinates to check a known site boundary. See `tools/README.md` for
checking existing sticks and for differences between in-game planting and Python save import.

### 11.6 Bringing a Civil 3D design back into Dirt Town

#### Recommended: preview and plant live in game (no Python, no restart)

##### 1. View-only stakeout (`stakeout from = design`)

To check a Civil 3D design in the world overlay (**Ctrl+O**) and site map (**Ctrl+M**), measure **Ctrl+B** volumes, or stake it out without changing your sticks (and without the 8-colour or 256-stick game limits on LandXML and PNEZD files), edit `<game folder>\mod_configs\survey_design.ini` while playing:

```ini
stakeout from = design
design file = C:\path\to\design.xml
origin easting = 0
origin northing = 0
```

- Reads LandXML (`.xml`), PNEZD (`.csv` / `.txt`), `.dtdesign`, and `.sticks.csv`.
- Reloads within a second whenever you save `survey_design.ini` or overwrite `design.xml` from Civil 3D.
- View-only: it does not plant grade sticks, so the file is unavailable to game Hold Grade. Switch back to `stakeout from = sticks` for stick editing.

##### 2. Convert and plant as live grade sticks (`Ctrl+E` then `Ctrl+J`)

**Ctrl+J** and map **FILE v > Import** plant `.dtdesign` and `.sticks.csv` files from `import\`. To convert and plant a Civil 3D `.xml` (or PNEZD `.csv`) without leaving the game:

1. Give each feature line in your file its own colour name (up to 8 colours, one pad or road per colour, at most 256 vertices per colour after `5 m` arc splitting).
2. Set `stakeout from = design` and `design file = C:\path\to\design.xml` in `survey_design.ini` (with matching `origin easting` and `origin northing`) and check it on the map.
3. Press **Ctrl+E** (or **FILE v > Export** on the map). The mod converts the loaded design to game coordinates and writes `share\<site>_<YYYYMMDD-HHMMSS>.dtdesign`.
4. Choose **FILE v > Files** on the map (**Ctrl+M**) and copy that newest `.dtdesign` from `share\` into `import\`.
5. Set `stakeout from = sticks` in `survey_design.ini` and save.
6. Press **Ctrl+J** twice within 10 seconds (or choose **FILE v > Import** on the map, check that it says **same terrain**, and click **PLANT** > **SURE? PLANT**). The sticks plant through the game's stick tool; **Ctrl+Z** undoes the whole import in one step.

#### Alternative: write directly into a `.save` file (`tools\dt_sticks.py`)

`dt_sticks.py` writes LandXML (`.xml`), PNEZD (`.csv`), or headered CSVs directly into a Dirt Town `.save` file (`%APPDATA%\Dirt Town\<account>\saves\`).

> [!CAUTION]
> - **Back up your save.** Make your own manual copy of the `.save` file in another folder before running `dt_sticks.py import`, in addition to the automatic backup the script writes to `backups\`.
> - **Close the game or exit to the main menu first.** While a site is loaded, the game keeps the old sticks in memory and overwrites the `.save` file when autosaving or leaving the site.

Run PowerShell from the folder that holds `tools\`:

```powershell
# 1. List the grade sticks currently in a save
python tools\dt_sticks.py list "$env:APPDATA\Dirt Town\<account>\saves\<site>.save"

# 2. Import LandXML or CSV into a save (input and output can be the same file)
python tools\dt_sticks.py import "$env:APPDATA\Dirt Town\<account>\saves\<site>.save" design.xml "$env:APPDATA\Dirt Town\<account>\saves\<site>.save"

# 3. Import with a false origin, bringing in selected colours only
python tools\dt_sticks.py import "$env:APPDATA\Dirt Town\<account>\saves\<site>.save" design.xml "$env:APPDATA\Dirt Town\<account>\saves\<site>.save" --origin 1000 1000 --only green,black

# 4. Export a save's sticks to a game-coordinate CSV (colour,mode,x,z,elev)
python tools\dt_sticks.py export "$env:APPDATA\Dirt Town\<account>\saves\<site>.save" sticks_backup.csv
```

| Flag | What it does |
|---|---|
| *(default)* | Replaces each colour present in the design file; leaves other colours in the save untouched |
| `--only green,black` | Imports only the listed colours (for bringing a design with more than 8 features in by stages) |
| `--keep` | Adds to existing sticks of the same colour instead of clearing that colour first |
| `--origin E0 N0` | Subtracts the false origin (`x = E - E0`, `z = -(N - N0)`), matching `dt_survey.py` and `survey_design.ini` |
| `--force` | Writes even if a colour has multiple feature lines, mixes pad and road, or exceeds 256 sticks (the game drops any colour over 256 sticks on load) |

When `<out.save>` already exists, `dt_sticks.py` first copies it to `backups\<save>-<YYYYMMDD-HHMMSS>.save` next to `tools\`, writes via a `.tmp` file, and checks that the stick section reads back cleanly. If a check fails, nothing is written. To undo an import, copy the file from `backups\` (or your own backup copy) back over the save.

#### Road bend radii and banked turns

Dirt Town `.save` files do not store the mod's road bend radii or superelevation (`bank`), and both LandXML readers split `<Curve>` arcs into `5 m` straight chords rather than mod PI radii.

To use the mod's road alignments (**Ctrl+Num8** / **Ctrl+Num2**), or banked turns (**Ctrl+Num9** / **Ctrl+Num3**), import only the PIs as road sticks and set radii and bank in game (stored per save in `site_data\<site>\<save>_curve_radii.txt` and `<save>_curve_bank.txt`), or share and plant via `.dtdesign` / `.sticks.csv`, which keep `radius` and `bank` columns.

---

### 11.7 Troubleshooting Civil 3D tools

- **`dt_survey.py` says the game did not take the commands:** load a site and unpause the game, then run it again.
- **Imported sticks vanished after loading the save:** the game was still inside the site when `dt_sticks.py` ran and saved over the file on exit. Exit to the main menu (or close the game), restore from `backups\` if needed, and run the import again.
- **`dt_sticks.py` says `stick section not found exactly once`:** the save format may have changed in a new game build. Use the in-game route (`stakeout from = design`, **Ctrl+E**, then **Ctrl+J**) instead.
- **Sticks are refused for being `100000 m or more out`, or land in the wrong place:** check that `origin easting` and `origin northing` in `survey_design.ini` match `--origin E0 N0` on `dt_survey.py` and `dt_sticks.py`, and that you did not pass an `easting,northing` headered CSV directly to the in-game loader.
