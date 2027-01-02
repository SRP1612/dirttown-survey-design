# Survey and Design — Guide

**Survey and Design** (beta based on `1.5.0.0`) appears on Nexus as **Survey To Design (STD)**. Check **Ctrl+End** for your build.

**New to S&D?** Start with a solo road. Draw a bend, walk the route and check where to cut or fill before planting any stakes.

**Shared points beta.** Back up first and use a disposable project. On each PC, open **Ctrl+M > S&D points > Multiplayer**. Choose **Share my project this session** to show your work. Editing someone else’s points needs their permission. **Game stakes** Auto sync works separately.

**Playing with friends?** Use **Game stakes** for everyone, or [share S&D points](#share-sd-points) with players who have S&D. [Editing as a guest](#guest-experience) is experimental.

## Table of contents

| Section | Go straight to |
|---|---|
| [Installation](#installation) | [Choose an edition](#what-you-need) · [Game builds](#match-your-game-build) · [Install](#install-steps) · [Update](#updating-or-switching-editions) |
| [Quick start](#quick-start) | [First road](#your-first-road-on-the-map) · [Plant stakes](#how-do-i-turn-the-lines-into-wooden-stakes) · [First pad](#your-first-level-pad) |
| [Keys](#keys) | [Common keys](#common-keys) · [Change keys](#change-keys) · [All shortcuts](#default-shortcuts) |
| [Menus](#menus) | [Site map](#site-map) · [Radial menu](#on-foot-radial-menu) · [Survey slip](#survey-slip) |
| [Design tools](#design-tools) | [Draw](#drawing-roads-and-pads) · [Profile](#road-profile) · [Curves](#road-alignments-and-curves) · [Bake](#bake-a-game-stakes-road) |
| [How-to examples](#how-to-examples) | [Grades](#draw-a-road-and-control-its-grade) · [Widths](#set-road-and-leg-widths) · [Crown](#crown-a-road) · [Check a pass](#check-what-is-left-after-a-pass) |
| [Surveys and quantities](#surveys-and-quantities) | [Original ground](#ground-survey) · [Cut and fill](#volumes-ctrlb) · [Completion](#remaining-work-and-grade-completion) |
| [Machines and tracking](#machines-and-tracking) | [Inspector](#machine-inspector) · [Tracking](#sd-contour-tracking-ctrlt) · [Buckets](#excavator-buckets) |
| [Multiplayer](#multiplayer) | [Menu at a glance](#multiplayer-menu-at-a-glance) · [Edit as a guest](#guest-experience) · [Permissions](#host-and-client-permissions) · [Steam sync](#automatic-sync-on-steam) |
| [Project files and sharing](#project-files-and-sharing) | [Folders](#where-your-files-live) · [Recovery](#recover-a-project) · [Export or import](#folders-export-and-import) |
| [Setup and troubleshooting](#setup-and-troubleshooting) | [Settings](#settings-reference) · [FAQ](#troubleshooting-and-faq) · [Report a bug](#f8-debug-dumps-and-bug-reporting) |
| [Civil 3D integration](#civil-3d-integration) | [Coordinates](#overview-and-coordinates) · [Export](#exporting-terrain-and-designs) · [Import](#bringing-a-civil-3d-design-back-into-dirt-town) |
| [Command reference](#command-reference) | [Additional commands](#additional-commands) · [Map](#map) · [Radial](#radial) |

> [!WARNING]
> **Back up an existing site before editing.** Dirt Town can autosave wooden stakes. [Keep the save and S&D project together](#updating-or-switching-editions).

## Installation

### What you need

**Windows beta from B034.20** · Choose one edition for Steam public **27535554** or staging5 **27700264**. Keep that edition installed when switching between these two builds. Close Dirt Town and back up saves and S&D data before switching. Check other mods separately. On staging5, watch the stock dozer blade directly. Its full-down warning is available on public only.

Match the build ID under Dirt Town **0.2.0** to public (`8bc760ee0dcf`) or staging5 (`d92831bb5c11`). For older downloads, follow the branch label on the file.

- **Standalone** — For S&D alone or with Steam Workshop mods.
- **Complete** — Adds Dirt Town Mod Loader 4.1.7 for mods that need it. Also supports Workshop.
- **[Plugin only](#regular-plugin)** — Keep your existing compatible loader. Skip the DLL steps below.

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

### Install steps

**Standalone or Complete** · Download your own copy. Never share or overwrite `version.dll`.

1. Close Dirt Town and extract the ZIP (**Extract All** on Windows).
2. In Steam, right-click **Dirt Town > Manage > Browse local files**.
3. Already have S&D or see `version.dll`? [Stop and back up first](#updating-or-switching-editions). Otherwise copy **only `version.dll`** next to `dirttown.exe`. Nothing goes in `mods`.
4. **Linux (Proton) only.** In Steam, right-click **Dirt Town > Properties > General**. Under **Launch Options**, enter `WINEDLLOVERRIDES="version=n,b" %command%`. Proton tries the local `version.dll` first, then its built-in copy.

**Already have launch options?** Keep your variables before a single `%command%` and game arguments after it. If you already set `WINEDLLOVERRIDES`, add `version=n,b` inside the same quotes, separated from other entries by a semicolon.

Load a site and press **Ctrl+M** to [draw your first road](#your-first-road-on-the-map). No map? [Check your installation](#check-your-installation).

### Updating or switching editions

1. Close Dirt Town. Back up your game save, old mod, `mod_configs\survey_design.ini`, the entire `mod_configs\survey_design\` folder and any custom `output folder` together.
2. Check `version.dll` under **Properties > Details > Product name**. Move a known old S&D DLL outside the game folder. Stop if you cannot identify it. Before switching loaders, follow the old loader's removal steps.
3. For Standalone or Complete, move any S&D plugin ZIP or folder out of `mods`. Keep settings and surveys. Skip old installers. [Install](#install-steps) and test a copy of the site. Upgrading from 0.9.3.3? [Check old keys](#upgrade-from-0933) before driving.

### Regular plugin

**Switching Steam branches** · With Mod Loader 4.1.7, keep one universal plugin ZIP in `mods`. Move any older S&D plugin ZIP or extracted copy out first.

Already have a compatible loader? Close Dirt Town and put the **unopened** plugin ZIP (`survey_design-<version>.zip`) in the game’s `mods` folder. On Proton, if your loader uses `version.dll`, check the [launch option](#install-steps) once for that loader. Load a site and look for **SURVEY** at the top left. Check the game ID and Steam build in `mods\modloader.log`.

**Updating from 0.8.0 or earlier?** Extract over the existing folder so first launch can move your files. For later versions, replace the old ZIP. If you previously extracted the plugin, extract the update into the game folder.

## Quick start

[Watch the steps](quick-start.html) or follow them below. If a shortcut differs on your machine, [check your key card](#key-card).

**Which road should I grade?**

| What you have | What to do |
|---|---|
| Wooden stakes at the corners of a bend | In **Game stakes**, [place curve stakes](#guide-road-and-real-road). Select the new road colour in Dirt Town for **Hold Grade**. |
| An **S&D points** road you want to keep editing | Use [S&D tracking](#sd-contour-tracking-ctrlt) with **Ctrl+T** on a supported machine. No wooden stakes needed. |
| A design you want to grade as a game pad | [Bake the roadway](#how-do-i-turn-the-lines-into-wooden-stakes) along both edges. Check the grid and select the pad colour for **Hold Grade**. |

### Your first road on the map

**Why use S&D points?** Bank a bend, widen just one stretch or join a road to a yard. This experimental mode saves your layout separately. Plan more than eight roads and pads without touching the game’s stakes.

1. **Open the map.** On a new solo site, stow **Grade Sticks**. Press **Ctrl+M** and choose **S&D points > Edit > Add to > New road**. Check that **Element** says **Auto (new)**.
2. **Draw the route.** Click the start, a bend and the end. Press **Enter** to finish or right-click to discard the draft.
3. **Walk it.** Turn on **Layers > Cut / fill** and close the map with **Ctrl+M**. Dig where it’s red and add soil where it’s blue. If the lines are hidden, press **Ctrl+F3**.

**Ready to grade?** [Follow your design with a dozer](#track-the-road-without-stakes) or [bake a copy for Hold Grade](#how-do-i-turn-the-lines-into-wooden-stakes).

[![Six clicks set this road’s centreline. The bend needs cutting and the approach needs fill.](media/start-road.jpg)](media/start-road.gif)

#### How do I change the height on foot?

Aim at the gold target and hold **R**. Check the point number under the wheel. Move onto **Height** and scroll up to raise the point or down to lower it. Each notch edits immediately. Release **R** to close and use **Ctrl+Z** to undo an edit.

Watch the slope to the next point too. Here, lowering the end to **3.52 m** leaves only **0.30 m** to cut, but the last stretch reads **TOO STEEP**. Raising it to **5.02 m** needs **1.20 m** of fill and eases the slope.

[![Watch point 6 change from FILL to CUT as the target passes below ground level.](media/start-height.jpg)](media/start-height.gif)

#### Where are the width controls?

Hold **R** over a bend. **Bank** tilts the road across the turn. If **Bank** and **Radius** are grey, check whether you aimed at an end point. A bend needs a point on either side.

Keep holding **R** and scroll in the **centre** to open **Road tools**. Hover over **Leg width**, check the point named below the wheel and scroll to change just that stretch. To widen just one lane, hover over **Left lane** or **Right lane** and check the gold edge before scrolling. **Road width** resets every stretch. [Check the turn](#check-a-turn-before-widening-the-road) with the vehicle you plan to use.

#### Track the road without stakes

With [S&D Contour Tracking](#sd-contour-tracking-ctrlt), you steer the stock dozer and S&D adjusts blade lift and tilt to follow the slope and bank. You can try a different line without replanting stakes.

**Solo, experimental.** Except on the stock dozer, turn off Dirt Town’s **Hold Grade** before starting tracking. The blade can move immediately.

**In testing for the stock dozer.** S&D controls the blade on your road. When you leave it, Hold Grade can take over if the blade is close enough to the game’s grade. [See how the two work together](#hold-grade-and-sd-tracking-together).

#### How do I turn the lines into wooden stakes?

**Baking** plants a row of wooden stakes along each edge of your road. Dirt Town treats them as a pad for **Hold Grade**. Your original road stays editable. Dirt Town can autosave these stakes. Use a test site or back up your save first.

1. Press **Ctrl+M** and choose **S&D points**. With **Road curves** on, open **Elements**, right-click the road and choose **Bake roadway to game pad**.
2. Check the colour, count and shaded area. Orange inside a bend shows extra ground the game may grade. If that would cut across your yard, **Cancel** and [try a shorter section](#plant-a-project-pad-as-game-stakes).
3. In **View**, choose **Switch to Edit** first. **Confirm bake** plants the stakes and switches to **Game stakes**. Select the new pad colour in Dirt Town, check the count and walk the grade grid before using **Hold Grade**. **Ctrl+Z** in Game stakes undoes the planting in one step.

[![The six design points become 60 Red stakes along both edges. Look inside the bend for extra ground covered by the game pad.](media/start-bake.jpg)](media/start-bake.gif)

#### Why stakes need half a metre

**Dirt Town requires at least 0.50 m (50 cm, about 1.64 ft) horizontally between wooden stakes.** The game checks each new stake against every planted stake across all eight colours. Raising a stake or choosing another colour leaves the horizontal gap unchanged.

Two **S&D points** can share a spot. When you bake a road, S&D works out where the wooden stakes would go along **both edges** and checks the game’s spacing rule. Even when the road ends look far enough apart, an edge stake can land too close to a neighbour.

1. Preview the whole S&D road first. If an end would hit a game stake, S&D tries extending the generated pad a short distance along the road edges. Check the circled stakes and the extra ground the game may grade. Your design and the existing stakes stay in place.
2. If the preview still fails, choose **Show on map**. Red rings mark the conflicts with existing stakes. **Bake point #7** means the seventh proposed stake. **Nearest road point #3** identifies the nearby design point.
3. If S&D suggests a shorter section, use **Bake > Bake roadway section**. To continue from a planted section, select its last design point and the next section’s end. Check both colours’ grade grids at the join before using Hold Grade.

### Your first level pad

Start on a gentle slope on a **new solo site**. Stow **Grade Sticks**, open the map with **Ctrl+M** and choose **Game stakes**. The second click plants real stakes and Dirt Town can autosave them.

1. **Pick an empty colour.** Choose **EDIT > DRAW > NEW PAD**. Check the colour beside **Auto**. Choose **2 corners** and set **Height** to **Level**.
2. **Choose the finished height.** Click near the middle of the slope where the ground is close to the height you want. That first corner sets the height of all four marks.
3. **Preview the footprint.** Move diagonally across the slope. Read **CUT** or **FILL** by the pointer. If the difference looks too big, right-click to cancel and try a different starting height.
4. **Plant the pad.** Click the opposite corner. Check the four sticks in **COLOURS**. To start over, press **Ctrl+Z** once to remove the whole pad.
5. **Check the low corner.** Select it and compare the target height with the ground. In the example, B4 needs **3.85 m of fill** (7.58 m − 3.73 m). At the high corner you may need to cut.
6. **Walk onto the pad.** Close the map with **Ctrl+M**. Use **Ctrl+F3** for the outline and **Ctrl+Home** for the slip if either is hidden. Read **HERE** for the ground under you. **CUT** means remove dirt, **FILL** means add it and **ON GRADE** means you're within tolerance.

[![The first click sets the height. The opposite corner sets the size and plants all four sticks.](media/pad.jpg)](media/pad.mp4)

![The second click planted four blue corners. Select B4 at the upper left to read the ground, fill and pad height on the right.](images/first_pad_edit.jpg)

> [!TIP]
> **Ctrl+Z** undoes an edit. Set the history limit in **Settings > Units & HUD > Max undo steps** (1–500, default 50). Press **Enter** to apply. Lowering it drops the oldest undo and redo steps in both layouts.

### Find a stake and check the ground between stakes

Use the [pad you planted](#your-first-level-pad) or a wooden stake road. Compare the height at a stake with the ground beneath your feet.

1. Choose **Game stakes** and stow **Grade Sticks**. Show the slip with **Ctrl+Home** and the world overlay with **Ctrl+F3**. Press **Num3** for the nearest stick. Check the colour and number on **STAKE** before moving.
2. Turn towards the arrow and walk until the distance falls towards zero. If the wrong post is ringed, use **Num9** or **Num7** to step along that colour.
3. Walk back towards the next post and watch **HERE**. Halfway up a sloping road, **DESIGN** still gives the selected post's height. Use **HERE** to decide how much material to move at your feet.
4. Press **Num-** to clear the ring and keep checking the surface. If **HERE** says **off design**, step inside the pad outline or towards the road centreline.

Next, [try a short road on foot](#quick-start-with-the-radial-menu) or [adjust one edge of your pad](#level-just-one-edge-of-a-pad).

### Check the point mode

Stow **Grade Sticks**. The equipped game tool always edits wooden stakes. Check the highlighted **Design source** on the map or survey slip (**Ctrl+Home**).

- Choose **Game stakes** for Hold Grade and to work with [players who do not have S&D](#host-and-client-permissions). Edits change wooden stakes in the game save.
- Choose **S&D points (experimental)** for [custom road and yard layouts](#plan-a-solo-road-and-yard-in-sd-points) and [contour tracking](#sd-contour-tracking-ctrlt). New projects start blank.

**Ctrl+F6** switches layouts without copying points. In multiplayer, S&D points also shows [what other players share](#share-sd-points). Switch back to see your stakes. To transfer a design, use [Copy between game stakes and S&D points](#copy-between-game-stakes-and-sd-points).

## Keys

[Change a binding](#change-keys) · [Set up a controller](#joysticks-and-controllers) · [Default shortcuts](#default-shortcuts) · [Additional commands](#additional-commands)

### Common keys


These are the defaults. On the map, press **F1** and choose [Controls & bindings](#change-keys) to check your bindings. Turn on **Num Lock** for the numeric keypad.

| What you want to do | Default shortcut |
|---|---|
| Open or close the [site map](#site-map) | **Ctrl+M** |
| Check your [key card](#key-card) with the map closed | **Ctrl+End** |
| Select a point or open the [on-foot menu](#on-foot-radial-menu) | Aim and tap **R** to select. Hold **R** for the wheel. |
| Select the nearest point or clear the selection | **Num3** to select, **Num-** to clear. |
| Show or hide lines on the ground | **Ctrl+F3** |
| Show or hide the [survey slip](#survey-slip) | **Ctrl+Home** |
| Measure [cut and fill](#volumes-ctrlb) | **Ctrl+B** |
| Switch between summary and detail with quantities on | **Ctrl+Shift+B** |
| Switch layouts | **Ctrl+F6** |
| Undo or redo in **Edit** or with the map closed | **Ctrl+Z** to undo, **Ctrl+Y** to redo. |
| Check multiplayer colour permissions | **Ctrl+G** |

### Key card

**Ctrl+End** shows the card for the active source by default. On an older setup, check [which shortcuts moved](#upgrade-from-0933) before using the card or starting tracking.

Shortcuts are grouped by area. If the card spans multiple pages, use **Ctrl+Alt+PageDown** and **Ctrl+Alt+PageUp** to move between them. Extra commands appear when assigned. Look for **zoom in on minimap** and **zoom out on minimap** near the start of the list.

Under **RADIAL ON FOOT**, check the bindings for the [on-foot radial menu](#on-foot-radial-menu). Check your preset before using **Mouse3**. It selects with the 3-button preset and deselects with the right-mouse preset.

Under **EDIT POINTS** or **EDIT STICKS**, look for **Ctrl+Z** to undo and **Ctrl+Y** to redo. Both work in **Edit** or with the map closed.

### Change keys

Open **Map > Settings > Controls & bindings** or **F1 > Controls & bindings**. The **Common & assigned** list shows everyday controls and any shortcuts you have assigned. Search the list by name, shortcut or device. Choose **All actions** or a specific category to browse less common tools. Rarely used panel buttons and settings are no longer offered. If you assigned one earlier, it still works and stays in the list until you clear it.

Under **Survey & world**, **Overlay type (depth / see-through)** shows **Ctrl+Shift+F3** by default. It follows **design in world** with Shift held. Choose a cell on the overlay row to add a separate shortcut, such as a joystick button. Clearing that extra shortcut leaves the Shift combination active. Cut / fill detail follows the volumes shortcut the same way.

Select a cell under **Keyboard**, **Mouse** or **Joystick / controller**, press and release the input and choose **Save**. Changing one column keeps the other two. Use **Clear** and **Save** to remove a binding or **Default** and **Save** to restore a keyboard or mouse default. If the INI lists several shortcuts for one device, the cell lists them all and edits the first one.

When two or more sticks have assignments, the table and Ctrl+End card show **Stick 1**, **Stick 2** and so on in device ID order. Check the ID in the table when adding or removing devices. The same button number can do different jobs on different sticks. To zoom the slip from the cab, search for **minimap**, assign two spare buttons, close the main map and show the slip. Try each direction. The keyboard defaults are **Ctrl+=** and **Ctrl+-**.

The [additional commands](#additional-commands) follow their usual context. Open the map before using map tools and enter Edit for changes. A panel action needs its panel and a valid selection. For actions marked **at pointer**, aim at the row or colour first. For a two-press move or box selection, press at the start and again at the destination. Cancel with **Ctrl+D**. Existing confirmation steps still apply. Use a spare button for machine controls and check the tool and clearance before triggering calibration.

To free up right-click on foot, open **Ctrl+M > Keys F1 > Controls & bindings** and select a shortcut cell. Under **Radial mouse preset**, choose **3 button** for middle mouse, **5 button** for Mouse4, or **Off** to disable the preset’s select and clear buttons. **Right mouse** restores the default preset. The line below the buttons shows your current bindings. The [radial key](#on-foot-radial-menu) works in every preset.

The preset saves immediately. **Cancel** discards only the shortcut you are editing.

**Upgrading from a beta?** S&D moves the temporary test road from **Ctrl+F7** to **Ctrl+F1** and the limiter cycle from **Alt+F7** or **Alt+Y** to **Alt+F5**. This leaves both F7 shortcuts for AutoDump recording and avoids the excavator coupler. Add point here moves from **Alt+P** to **Alt+Insert** to avoid recording a route in Operations. Each upgrade checks exact old defaults once. Other custom bindings stay in place. If another S&D action uses the new shortcut, the moved action stays unbound. Choose a free key under **Map > Keys F1 > Controls & bindings**.

Open the map (**Ctrl+M** by default), press **F1** and select **Controls & bindings**. Choose the keyboard or mouse cell for the action. Clicking a shortcut in the F1 reference filters the same table to that action. Press the new key or mouse button (Mouse3, Mouse4 or Mouse5), holding any modifiers first. Release the shortcut, check **New**, then choose **Save**. The key card and map guide update in game. Both editions save changes in `mod_configs\survey_design.ini`.

**Press a key** starts listening again. **Esc** stops listening and keeps the previous choice. While listening, S&D pauses its shortcuts and keeps normal key presses and Mouse3-5 clicks out of the game until you release them. Switching windows stops listening. Controls that read the keyboard directly may still react. Use **Pick from list** to avoid pressing a key.

For keyboard and mouse shortcuts, **Default** restores the original shortcut and **Clear** removes it. Choose **Save** to apply either change or **Cancel** to discard it. The editor keeps a shortcut assigned to the map so you can reopen it. Built-in gestures and height entry keys still work alongside extra bindings.

The editor checks for conflicts within S&D. When you take a seat with S&D points on, a notice names any vehicle control that shares a key with S&D tracking, such as **T** for frame articulation. Rebind either one. Check other Dirt Town and mod keys separately. To use several, edit the INI directly, for example `show map = Ctrl+M or Alt+M`. Numpad keys need **Num Lock on**.

**Upgrading from 0.9.0?** The one-time undo migration changes **Numpad 0** to **Ctrl+Z**. You can reassign undo after the first run.

### Joysticks and controllers

**Experimental.** Each action in **Controls & bindings** can have one button on each controller. Check the device ID when two sticks have the same name. Changing the button on one stick leaves the other assignments alone. Your keyboard and mouse shortcuts keep working. Set this up while parked and use spare buttons. Dirt Town and other mods can still respond while you record or use a button.

1. Open **Ctrl+M > Keys F1 > Controls & bindings**. Pick **follow curves** for S&D contour tracking.
2. Choose **Joystick / controller**. Wait for **Press a button or a D-pad direction**, then press and release the button. Check the device and button under **New** and choose **Save**. To remove a button, choose **Clear** beside it in the **Joystick / controller** column. It saves at once. **Cancel** keeps the previous button. Scroll down if the buttons are below the list.
3. Repeat for **nearest stake** to select a nearby point from the cab. Before using the tracking button, [check **TARGET** and turn off Game Hold](#sd-contour-tracking-ctrlt). The blade can move as soon as you arm tracking.

[![The D-pad appears as Hat 1 Down under New. Check the device and direction, then choose Save.](images/controller_binding.jpg)](media/controller.mp4)

S&D reads Windows DirectInput buttons and the four main directions of a D-pad or hat. Analogue axes, including triggers exposed only as axes, cannot be assigned. Two sticks can use the same button number for different actions. Two identical sticks keep their own buttons when Windows lists them in a different order. If Windows identifies a reconnected device as a new one, record its buttons again. If another S&D action already uses the button, choose **Clear other & save** to move it here or **Cancel** to leave both alone. [Find duplicate shortcuts](#duplicate-shortcuts). If you reconnect a device or return to the game with a button held, release it before pressing again. All editions save assignments in `mod_configs\survey_design\controllers.ini`.

### Duplicate shortcuts

**Controls & bindings** shows a shortcut in red with **Also used by** when another S&D action has the same key, mouse button or controller button. When you assign a shortcut that is already taken, **Save** stays off and the editor names the other action. Choose **Clear other & save** to free it or **Cancel** to leave both alone. The map always keeps one shortcut, so you may need to give **show map** another key first. An edited INI or a new default after an update can still create one. Choose **Duplicate shortcuts** in the list beside the search box to see only those actions, then change or clear one of them. A controller button shared by two actions starts only one of them. The duplicate filter checks S&D actions only. The tracking row also flags a shared vehicle key when S&D can read the seated machine’s controls.

### Default shortcuts

[Views](#views-and-survey) · [Select](#picking-a-stake) · [Edit](#editing-sticks) · [Type a height](#type-a-height) · [Curves and bank](#curves-and-bank) · [Machines](#solo-machine-controls) · [Sharing](#sharing-and-multiplayer) · [Debug](#debug-shortcut)

**Num** means the numeric keypad. The middle column gives the setting name in the INI file.

#### Views and survey

| Key | Setting | What it does |
|---|---|---|
| **Ctrl+Home** | `show hud` | Show / hide the survey slip |
| **Ctrl+Shift+Home** | `cycle slip` | Cycle [survey slip views](#survey-slip) |
| **Ctrl+=** | `minimap zoom in` | With the map closed, zoom the visible [slip minimap](#survey-slip) in to 25 m across. |
| **Ctrl+-** | `minimap zoom out` | Zoom the same view out to 2 km across. |
| **Ctrl+End** | `show keys` | Show / hide the key card |
| **Ctrl+F3** | `show in world` | Show or hide the world overlay. Add Shift (**Ctrl+Shift+F3**) to toggle see-through lines. |
| **Ctrl+F2** | `world detail` | Cycle [detail modes](#detail-modes-ctrlf2). Continue to Alignment only and Road only after Lines only. |
| **Ctrl+F6** | `independent design` | Switch between the configured source and S&D points |
| **Ctrl+F1** | `zero stake road` | Experimental temporary road at the blade. Use a solo test site with all game groups empty on a supported game build. Sit in a dozer, close the map and turn off S&D points and game Hold Grade. |
| **Ctrl+M** | `show map` | Open / close the map |
| **Ctrl+F4** | `area survey` | Capture original ground; twice within 4 s re-takes it; during a capture, stops it |
| **Ctrl+PageUp** | `radius up` | Larger fallback capture area |
| **Ctrl+PageDown** | `radius down` | Smaller fallback capture area |
| **Ctrl+B** | `volumes` | Measure cut/fill volumes. Press again to hide or re-measure. With quantities on, **Ctrl+Shift+B** switches between the summary and detailed slip. |

#### Picking a stake

Aim at a stake or S&D point and tap **R** to select it. With the three- or five-button preset, you can also tap the radial menu button. **Num-** clears the selection in any preset.

| Key | Setting | What it does |
|---|---|---|
| **Num9** | `next stake` | Next stake in this colour |
| **R** | `radial key` | Tap to select or hold for the on-foot menu |
| **Mouse3** | `select target alternate` | Deselect with the default preset. With the 3-button preset, tap to select or hold for the radial menu. |
| **Ctrl+Mouse3** | `clear target alternate` | 3-button preset: deselect |
| **Mouse4** | `select target` | 5-button preset: tap to select or hold for the radial menu |
| **Mouse5** | `clear target` | 5-button preset: deselect |
| **Num7** | `previous stake` | Previous stake in this colour |
| **Num1** | `next colour` | First stake of the next colour or point of the next S&D element |
| **Num3** | `nearest stake` | Stake or point nearest to you. Press again to step through points stacked at the same place. |
| **Num-** | `clear selection` | Clear selection and the S&D placement destination. During height entry, delete a digit. |

With nothing selected the slip has no distance or bearing to a stake (STAKE reads `none`), the world overlay
rings no stick and (in **Focus** detail) shows every colour as a faint line, and the map highlights nothing. Your position, heading and the
design under you (HERE) still show. **Num9** or **Num1** then starts at the first stick, **Num3** picks the
nearest. Keys that change a stick (raise, move here, bank and the rest) say `Select a stake first` and do nothing.
A new site or load starts with nothing selected.

#### Editing sticks

In **Game stakes**, stow Grade Sticks on foot and select a wooden stake. These shortcuts work with the map closed. Dirt Town rounds marks to `0.02 m` steps. Check the grade preview before planting a short leg, where a small change in height can make a big difference.

| Key | Setting | What it does |
|---|---|---|
| **Num8** | `raise stake` | Raise by `edit step` (default 0.1 m) |
| **Num2** | `lower stake` | Lower by `edit step` |
| **Num5** | `type height` | [Type an exact height](#type-a-height) |
| Numpad * | `level colour` | Set every stick of the colour to the selected stick's height |
| **Num/** | `grade road` | Grade an open road with at least three sticks or the stretch between RAMP FROM and TO. Loops require both marks. |
| **Num4** | `move stake here` | Move the stick to where you stand (keeps its height) |
| **Alt+Insert** | `add point here` | On foot, add a point where you stand to the road or pad you edited last |
| **Num6** | `snap to curve` | Snap onto the nearest ring of another colour's curve (30 m) |
| **Ctrl+Num4** | `snap to edge` | Snap a pad stick or road end onto the nearest edge of another road (30 m), at its height |
| **Ctrl+Num0** | `delete stake` | Delete the selected stick |
| **Ctrl+Z** | `undo edit` | Undo the last edit, import or bake (`undo steps`, 50 by default). History clears on site or save change. [Check skipped edits](#when-undo-skips-a-stake) |
| **Ctrl+Y** | `redo edit` | Redo what undo last took back; a new edit clears it |

#### Type a height

Press **Num5** and look for **SET HEIGHT** on the slip. Dirt Town rounds wooden stake heights to 0.02 m.

| Key | While typing |
|---|---|
| Numpad digits and **Num.** | Enter the number |
| **Num+** | Toggle negative |
| **Num-** | Delete the last digit (cancels if empty) |
| **Enter** | Apply |
| `Num*` or **Ctrl+D** | Cancel. Height entry also closes after 30 seconds without typing. |

> [!WARNING]
> **Never press Backspace** while typing a height — it is the game's respawn key. Use **Num-** instead, and keep a copy of your save before heavy editing.

#### Curves and bank

| Key | Setting | What it does |
|---|---|---|
| **Ctrl+Num8** | `curve radius up` | Next larger bend radius (3–200 m) |
| **Ctrl+Num2** | `curve radius down` | Next smaller bend radius |
| **Ctrl+Num9** | `curve bank up` | Increase bank by 0.5° up to 45° |
| **Ctrl+Num3** | `curve bank down` | Decrease bank by 0.5°. Press again at 0° for auto or default. |
| **Ctrl+Num5** | `place curve sticks` | Use **Place Curve Stakes** for a second game colour or **Curve points** for a separate S&D road through the rings. |
| **Ctrl+Num6** | `bake bank to pad` | Open the map and preview the selected road as a game pad. Choose **Confirm bake** to plant. |
| **Ctrl+Num7** | `loop road` | Close a road. On a loop, press once to reopen in S&D points. In Game stakes, press once to tidy or twice within 4 seconds to reopen. |
| **Ctrl+Num1** | `loop stick later` | Swap the selected stick with the next one on the loop |

#### Solo machine controls

| Key | Setting | What it does |
|---|---|---|
| **Ctrl+T** | `follow curves` | Toggle experimental tracking or the bucket limiter on the S&D road or pad [under the blade](#sd-contour-tracking-ctrlt), or the Game stakes under it in [multiplayer](#track-together-in-multiplayer). |
| **Alt+T** | `toggle limiter` | Switch the [bucket limiter](#excavator-buckets) between Off and your last braking mode. Tracking stays armed. |
| **Alt+F5** | `cycle limiter` | Cycle the bucket limiter through Off, Soft and Hard. |
| **Alt+I** | `machine inspector` | Inspect a solo machine. Use **Observe** and **F8** to sample a pose, then **Alt+I** to review. |
| **Alt+V** | `choose machine` | Choose an available machine from the list in solo play. |
| **Alt+PageDown** | `cycle machine forward` | Enter the next available machine. |
| **Alt+PageUp** | `cycle machine backward` | Enter the previous available machine. |
| **Alt+Home** | `return to machine` | Go back to the machine you last switched away from on this site. |
| **Ctrl+F5** | `calibrate vehicle` | Open tool calibration while seated in solo play with the map closed and both grade controls off. |

#### Sharing and multiplayer

| Key | Setting | What it does |
|---|---|---|
| **Ctrl+E** | `export design` | Export to `share\` and `civil3d\` |
| **Ctrl+Insert** | `import design` | Preview the newest compatible file. Press again within 10 seconds to append project elements or plant game stakes. |
| **Ctrl+G** | `group owners` | Open / close the Group Owners panel |
| Map > File | — | [Automatic sync](#automatic-sync-on-steam), or [send or open a multiplayer snapshot](#send-or-open-a-multiplayer-snapshot) of Game stakes. |

#### Debug shortcut

| Key | Setting | What it does |
|---|---|---|
| **Alt+End** | `debug bookmark` | In [debug mode](#debug-recorder), release the keys to bookmark a problem and request an F8 dump with screenshots. |

## Menus

Use the [map](#site-map) to plan from above, the [radial menu](#on-foot-radial-menu) to edit on foot and the [survey slip](#survey-slip) to check the ground from the cab. [Settings](#map-settings) controls the units and display.

### Site map

**Ctrl+M** opens a top-down map of the site with contours, pads, roads, curve guides, every stick and an arrow for you. Your mouse is free while it is open.

| To do this | Do this |
|---|---|
| Pan | Drag empty map |
| Zoom (about the cursor) | Mouse wheel |
| Select a stick | Click it |
| Select nothing | Right-click empty ground in **View** or **Edit**. In **View** you can also left-click empty ground. **Num-** clears the selection and the S&D placement destination. |
| Mark a ramp on a road | **Ctrl+Shift+click** two sticks of the road (or **Ramp from / to**, or right-click a stick) (see [Ramping part of a road](#ramping-part-of-a-road-ramp)) |
| Pin or turn the design vehicle | **Shift+right-click** pins or releases the preview, **Ctrl+wheel** turns it, **Ctrl+right-click** lines it up with the road again |
| Pick the design vehicle | The button beside **Vehicle** (e.g. **HAUL TRUCK >**): click for the list, right-click for the one before |
| Close the map | **Ctrl+M** or the **X** |
| Move or resize the map | Drag an empty part of the sheet (the margin or the title) to move it; drag its bottom-right corner to resize |
| Full screen | The square left of the **X**; click it again to go back |

The line under the map reads out position and ground height at the cursor, plus original ground, design and cut or fill where they apply. Contours fill in over about a second as the mod reads the terrain.

The red outline marks your current machine and points along its heading. If the direction is unavailable, an upright red vehicle symbol marks it instead. Blue-green markers show other machines when the game supplies their locations, with a name beside each one. Machines that arrive after you load the site appear without a rescan, and markers follow machines as they move. Mod machines show the ID from their mod, and a machine without a readable name says **machine**. Machines close together share one marker, so **dozer +2** means a dozer and two more. Zoom in to separate them. Names give way to survey points and labels, and disappear when you zoom far out. Attached stock buckets and loose pipes are left out. These symbols show positions only. Use the design vehicle preview to check clearance.

#### See gravel and tracks from above

Choose **Layers > Satellite** to colour the ground by what lies on it. Gravel, sand, pavement and bare tracks stand out from grass, so you can find a road that has no S&D points. New gravel and digging show up within a few seconds. Fade it with **Ground** in the **Opacity** row if it competes with your design. The map remembers whether you left it on.

On level ground, the map hides brown contour rings around isolated dips shallower than 5 mm when the surrounding surface lies exactly at the contour elevation. The height readout, proposed contours and cut/fill calculations still use the original samples.

The right end of that line is a status bar:

- **GRADE**: the steepest grade of the design at the cursor, or **GROUND GRADE** off the design. Green, amber and red follow the `grade ok percent` and `grade max percent` settings.
- **SNAP**: what snapping will do now. In New Road and New Pad it shows `on`, `on, grid 5 m`, `off`, or `off (Alt held)`. In EDIT it shows `Shift: rings`; while you drag a stick with Shift it shows `rings (Shift)`, then `ring` once the stick snaps onto one.
- The tool in use: **VIEW**, **EDIT**, **MEASURE**, **MOVE ALL**, **NEW ROAD** or **NEW PAD**.

The map remembers its size, its place, full screen and the folded legend between sessions, in `map_window.txt` in the output folder. A place saved on a bigger screen is fitted onto this one.

#### The toolbar

**View** is read-only for Game stakes and S&D points. You can select points, inspect Properties and Profile, and preview a bake. To switch modes with one key, assign **Toggle View / Edit** in [Controls & bindings](#change-keys). Choose **Edit** before changing a design, importing, confirming a bake or using Undo and Redo. Closing the map restores on-foot editing shortcuts.

**Right-click empty ground** to clear one point or the whole selection. A right-drag pans. Right-clicking a point or road opens its menu. Cancelling a tool takes the first right-click. In View, a vehicle preview also takes priority until you release the pin and hide the preview.

**Right-click a road between two points** to work on that stretch without picking its ends. **Edit segment**, **Edit entire road** and **View profile here** open the right place and change nothing. In **Edit**, **Select entire road** is available when you right-click a point or a segment. It picks every point on the road so you can move or edit them together. You can also insert a point, continue or branch the road, set its width or crossfall and save it to the shelf. **Preview bake** shows the whole road and **Preview section bake** only that stretch. Both still need **Confirm bake**. Rows that cut the road are at the bottom. If someone moves the road while the menu is open, right-click it again.

**Right-click a point** for the same places. **Open Properties** works on road and pad points. Road points also have **Edit entire road** and **View profile here**. **Preview bake** covers that road or S&D pad. With two or more points of one road selected, **Preview section bake** covers the stretch between the outermost ones.

![Right-click the first point on R02 in Edit. Open Properties and View profile here are at the top. Preview bake is near the bottom.](images/road_point_menu.jpg)

Press **F1** or **?** for map controls. Hover **Keys F1** for help. **Tab** toggles Focus except while drawing, when it cycles snaps. **Ctrl+D** cancels a tool or clears selection.

Choose [Controls & bindings](#change-keys) to edit a shortcut. With **Place stick** or **Place point** active, left-click open ground to place and right-click to stop.

| Place | Controls |
|---|---|
| Previous / Next (arrows) | Return to an earlier map view or go forward again without changing sticks |
| ME / FIT | Follow your position or fit all sticks on the map |
| MEASURE | [Check a distance or a whole road](#measure-a-distance-or-a-road) in View or Edit |
| Undo / Redo | Hover for the name of the edit each button will undo or redo |
| FILE | [Export, Import, Files and How to share](#folders-export-and-import) |
| SETTINGS | [Change units and display settings](#map-settings). Press Enter to apply a typed value. |
| Keys F1 | Open map controls or [change your shortcuts](#change-keys) |
| GAME STAKES / S&D POINTS | [Choose the layout](#choose-a-design-source) you want to view or edit |
| COLOURS / ELEMENTS | Find a group of wooden stakes by colour or [a project road or pad](#independent-sd-elements) by name or code |
| PADS | [Preview a game pad](#plant-a-project-pad-as-game-stakes), bake a roadway section or share a multiplayer snapshot |
| PROFILE / CHECK DESIGN | Inspect the [road profile](#road-profile) or [design findings](#check-design) |
| SURVEY | Check [original ground, the selected bend and volumes](#survey-panel) |
| LAYERS | Contours, [Satellite](#see-gravel-and-tracks-from-above), Step and Detail; Proposed, Curves, Bank diagram and Grades; Cut / fill, vs now / vs original, Shade, Band and C/F lines; Vehicle, the design vehicle and **Follow road** (after manual `Ctrl+wheel` rotation) |
| QUANTITIES | [Check remaining work](#check-what-is-left-after-a-pass), set tolerance or highlight unfinished areas. Open the [Earthwork report](#earthwork-report). |
| EDIT | PLACE STICK, ADD TO, **NONE** (placement off), pad / road type, DRAW, RAMP, MOVE ALL, DELETE, CANCEL and MORE |
| DRAW | [New road and New pad](#drawing-roads-and-pads) |
| MORE | In S&D points, make curve points, bake a bank or [adjust a fork](#start-a-branch-at-a-trunk-point). Check the active colour or element before using Clear. |
| RAMP | [Mark a stretch of road](#ramping-part-of-a-road-ramp), apply a ramp or clear the marks |

Contour **Step** cycles auto, 0.5, 1, 2 and 5 m. A label such as `Step 0.5 > 2` means the map draws a coarser interval at this zoom. **Detail** cycles Low, Normal and High. Layer controls include the colour and shading options under [cut and fill](#seeing-cut-and-fill-on-the-map).

**Below the map**, use **Prev**, **Next** or **Nearest** to pick a stick. **To ground** changes its height. **World** and **HUD** show or hide the overlay and slip.

In **S&D points**, open [**Passes**](#deep-cuts-in-steps) to plan a cut in steps. The button stays highlighted while you have a plan, even with the panel closed.

**Terrain depth** hides overlay lines behind hills and machines. Click it to switch to **See-thru**. **Detail** changes how much of the design you see. **Side slopes** switches just the road slopes on or off. Hover over **Passes**, **World**, **Terrain depth** or **Detail** to check your shortcuts.

Check **COLOURS** for the number of sticks on each pad or road. **[M]** marks a road with manual pathing. Use **QUANTITIES** to compare colour counts with the site total.

#### Measure a distance or a road

Open **Measure** beside **Fit** in either **View** or **Edit**. Finish or cancel a drawing first. The ruler works with Game stakes and S&D points and leaves your selection in place.

- **Point to point**. Click the start, move the cursor to preview the distance and click again to keep the reading. A nearby point supplies its design height. Open ground uses terrain height. The ruler shows horizontal distance and compass bearing. With both heights it also shows straight slope length, rise and grade. Click again to start a new measurement.
- **Entire road**. Click a road line or one of its points. The highlighted centreline shows the horizontal length, including the closing leg of a loop. Turn on **Layers > Curves** to include fitted bends. Turn it off to measure the straight links.

![From R02.1 to R02.2, the road rises 0.75 ft over 77.33 ft horizontally. The grade is +0.97%.](images/measure_leg.png)

![Entire road follows the highlighted centreline for 188.25 ft, including the bend.](images/measure_centreline.png)

Distances use the units in Settings. Drag to pan, or right-click the map or press **Ctrl+D** to stop measuring.

**Rise** is the signed height change from start to end. Reverse the same two points to see the sign change.

#### The legend (top left)

- **Click Colours** to fold the list. Each row gives the type and stick count.
- **Click a name** to choose the colour for **Add to** and **Clear**. Click again to release it. Double-click to zoom.
- **Click a swatch** to toggle world visibility. A hollow swatch means hidden.
- **Right-click a name** to select all or hide it. Choose **Edit** to rename or lock it. **Hide on the map** stops picking and snapping there. Design checks, quantities and shading still include the colour. Guest names and locks last only for the session.

![Right-click Red in COLOURS to see how many sticks you will edit. The map and world have separate visibility controls.](images/colour_menu.png)

To raise this road without moving the Blue pad, enter **Edit** and choose **Select all 6 sticks (edit)**. Check the selection count, then click **+0.1** once to raise all six marks by 10 cm. **Ctrl+Z** restores all six together. If Select all is grey, check for a lock before editing.

#### The selected-stick card (top right)

Select one point to open **Properties**. Both Properties and **Bank diagram** have movable headers. Drag to move, double-click to dock or use **Hide** and **Show** to fold and reopen. Drag the diagram's top or left edge to resize it. Double-click the edge to reset its size. While **Profile** is open, the diagram moves off the map and into the Profile drawer.

A road point has four tabs. The line below them names what the controls change, and pointing at the panel marks it on the map.

- **Point**: height, position, snapping, joins and bend radius.
- **Segment** shows width, sides, grade and crossfall between two points. At a shared point, use the numbered buttons above the cross-section to switch legs.
- **Road**: width, crown and **Rough** or **Finished** for the whole road.
- **Transitions**: banking, runoff and vertical curves.

A dot on a tab means it holds its own values. A red dot means a warning to check. The cross-section shows the road as it is now. Opening a tab changes nothing. Pads and several selected points keep one list.

In **Edit**, under **HEIGHT**, type an elevation in the displayed units and press **Enter** or click **Set**. This sets the target height directly. To raise the mark by a small amount instead, use the step buttons. Press **Ctrl+Z** to undo the edit.

Compare **HEIGHT** with **GROUND** to see how far you need to dig or fill at that stick. **ORIG** gives the original elevation if you have a survey. **E / N** locates the stick on site.

In **Game stakes**, **PATH** shows automatic order, a manual chain or an unlinked stick. In **S&D points**, **POINT** shows the point’s position in its element. **TO PREV** and **TO NEXT** give the length and grade to each neighbour. If a leg reads **RISKY** or **TOO STEEP**, [check its profile](#road-profile) before changing the height. For a tight bend, [check the vehicle footprint](#check-a-turn-before-widening-the-road).

A slope over the grade limits reads amber `RISKY` or red `TOO STEEP`. On a bend, a
**VEHICLE** row says when the design vehicle cannot drive it (`R 6.0 under the haul truck's 7.0: too tight`, in red)
or how much wider the road should be for its rear wheels (`widen 0.3 m for the haul truck`).

#### Read a busy map

1. Click **FIT** to find the site. If one road fills only a corner of the map, double-click its colour name in the legend.
2. Open **LAYERS v**. To trace a road across dense contours, click **Ground 100%** twice in the **Opacity** row to fade the contours to 50%. Leave **Design** at 100%. Right-click the same control to step back.
3. To see which legs are steep, switch off **Cut / fill** and switch on **Grades**. Here red means a steep leg. When checking depths later, switch **Grades** off so you can read red as cut and blue as fill.
4. If another colour gets in the way of snapping, right-click its name and choose **Hide on the map**. Use **Show on the map** on the same row when finished. The swatch controls visibility in the world.

**Which line follows the stakes?** In **Layers > Design**, leave **Curves** and **Grades** on. Switch **Lines** off to hide the straight links between stakes. The labels, fitted bend and grade stay visible. This changes the display only. To change the wooden path, [place curve stakes](#guide-road-and-real-road).

![Lines on. The red links meet at the corner while the numbered rings follow the bend.](images/lines_on_bend.jpg)

![Lines off on the same bend. The straight red links disappear. The rings, stakes and grade remain.](images/lines_off_bend.jpg)

#### Survey panel

Choose **Survey** on the map toolbar. If the panels are hidden, leave **Focus** with **Tab** after you finish drawing.

| Readout | What to check |
|---|---|
| **Original ground** | Capture progress, then the size, coverage and date of your [ground snapshot](#ground-survey). |
| **World overlay** | The current [detail mode](#detail-modes-ctrlf2). If the camera is unavailable, look around and wait a few seconds. |
| **Selected bend** | Bend geometry, tangent and arc lengths (**T / L**) and bank for the selected curve. |
| **Original cut / fill / net** | Press **Ctrl+B** to measure [volumes](#volumes-ctrlb). Compare the original job with **Remaining** and **Complete** after each pass. |

### On-foot radial menu

[Try a two-point road](#quick-start-with-the-radial-menu) or edit an existing point. Close the map, get out of your machine and stow **Grade Sticks**. Tap **R** to select the gold target. If several points share a spot, keep aiming there and tap again or release the wheel on **Select** to cycle through them. The center hint names the next point. Move to an edit wedge to work on the current gold target. Turquoise brackets mark the selection. **A gold target takes priority** over that selection. Aim at open ground to use the selected point.

Hold **R** or the mouse button below to open the wheel. Check the point ID before you act.

**Multiplayer guests.** While you follow the host’s Game stakes, the wheel lets you select and inspect. For stake edits, use a [local Game stakes view](#guest-experience) with permission. For survey work, switch to [S&D points](#share-sd-points). If you see **Waiting for your player slot**, let the join finish. Release and reopen the wheel after access changes. Tap **R** or release in the centre to select a point. Scroll in the centre to switch pages.

| Preset | Open radial | Deselect |
|---|---|---|
| `3 button` | Hold Mouse3 (middle button) | Ctrl+Mouse3 |
| `5 button` | Hold Mouse4 | Mouse5 |
| `right mouse` (default) | Hold right-click | Mouse3 |
| `off` | Hold the radial key (default **R**) | **Num-** |

- **Select or cancel.** Release in the centre to select the target. After you visit a wedge the centre changes to **Cancel**. Return there and release to skip the action.
- **Adjust as you scroll.** Hover over **Height**, **Radius**, **Bank** or **Grade break**. Scroll up to increase or down to decrease. Each notch takes effect immediately. Release to close and use **Ctrl+Z** to undo an edit. Grade break uses 0.5 m steps. Decrease past zero for Auto.
- **Release to act.** **To ground** sets just the target to the ground beneath it. **Delete** removes the target. **Move** keeps the height. Check the preview links before releasing.

![The wheel targets R05 point 1. Release in the centre to select it, or keep holding R and scroll there for Road tools.](images/wheel_select.jpg)

![Keep holding R. Scroll over the centre when the hint says Scroll here for Road tools. Releasing on Cancel closes the wheel.](images/wheel_centre.jpg)

#### Adjust one leg on foot

1. Stand on foot with the map closed and Grade Sticks stowed. Aim at a road point and hold **R**. Check the point ID.
2. Scroll over the centre to open **Road tools**. Scroll there again to return. Changing pages leaves the road alone.
3. Hover over **Leg width**. Check the point number below the wheel. It identifies the leg ahead, or the previous leg at the last point of an open road. Scroll down to narrow or up to widen. Each notch takes effect immediately.
4. Release to close. Use **Ctrl+Z** to undo an edit. **Road width** adjusts the whole road in steps of 0.5 m or 1 ft and replaces any leg and lane widths.

**Other Road tools.** These change the same leg as **Leg width**. The hint names both ends, such as `Leg 2 to 3`.

- **Left lane** and **Right lane** move one edge by 0.5 m or 1 ft per notch, measured from the survey line. The gold line shows which edge moves. Left and right follow the point numbers, not the way you are facing.
- **Leg grade** changes the slope by 0.5% per notch. The first point keeps its height and the ringed point moves. It needs an open road.
- **Cross fall** tilts the leg by half a degree per notch in **S&D points**. Scroll up to fall right or down to fall left, passing through **Level**. Bends keep their own bank. To return to the road's crown, choose **Automatic crossfall** in **Properties**.
- **Level** sets the entire element to the target's height when you release.
- **Bake road** opens the [bake preview](#baking-a-banked-road-to-pad-sticks-ctrlnum6) on the map without planting.

To snap a point to another road, use **Ctrl+Num4** for its edge or **Num6** for a curve ring. **To road** and **Road centre** are on the map. You can also give them keys in **Controls & bindings**.

**Alt+Insert** adds a point at ground height under your feet to the road or pad you edited last. If you have not edited one, it uses the selected element. It skips baked pads and locked elements.

**Place** does the same from the wheel and lets you choose the element. In **S&D points**, release over **Place** to open the element picker every time. Click a road, a pad or **New** to start a road. Scroll if there are more elements and right-click to cancel. In **Game stakes**, **Place** uses the selected stake’s colour or opens the colour picker when no stake is selected. Start [pads on the map](#build-a-rectangular-or-freeform-pad).

When you place a single S&D road point on foot or with **Place point** on the map, the nearest road leg splits if your placement falls between its ends. The new point keeps the position and elevation where you placed it. Placing beyond the end of an open road extends the road.

### Survey slip

**Ctrl+Home** shows or hides the **SURVEY** slip. It works on foot and in machines. Set `hud corner` to move it.

**Minimap.** Close the map and finish any text entry. Press **Ctrl+Shift+Home** once per view. Look for **FULL** or **LITE** at the top. Minimap only hides the title. **Ctrl+Home** hides or restores the same view. Cycling while hidden shows the next view.

- **Full** is the default when you launch Dirt Town. It shows the minimap and all the readings below.
- **Lite** keeps the minimap, elevation and heading. With a design loaded, it also shows **HERE**.
- **Minimap only** leaves room for warnings and brief messages. Press the shortcut again to return to **Full**.

**Upgrading from an earlier slip shortcut?** The old **Ctrl+Shift+End** default moves to **Ctrl+Shift+Home** if the new shortcut is free. Custom shortcuts stay in place. Press **Ctrl+End** and look for **cycle slip view**, or change it under [Keys F1 > Controls & bindings](#change-keys).

The centre arrow points along your heading. A dot means the heading is unknown. North stays up as you move. With the slip visible and the site map closed, use **Ctrl+=** to zoom in and **Ctrl+-** to zoom out. The view starts at 100 m across and ranges from 25 m to 2 km. The scale bar shows the width of one grid square. Blue-green markers show [other machines](#site-map), with names up to 400 m across. Your zoom stays the same when you hide the slip or change views. The site map and survey radius have separate controls.

**Only the grid and arrow?** Check the active design source in **Full**. An empty source has no lines to draw. Road centrelines and pad outlines follow the visibility settings on the site map. Press **Ctrl+M** to edit the design or hide individual elements there. To hide both roads and pads on the minimap, turn off **Map > Settings > Units & HUD > Minimap lines**. The grid stays visible and the site map and world overlay stay unchanged. If **Partial design** appears, the inset has reached its limit of 1,800 visible segments. Open the site map to see the rest.

Typing a height temporarily brings up **Full**. Arming S&D tracking also switches a visible slip to **Full** until you disarm it.

#### Position and heading

| Row | What it tells you |
|---|---|
| **E**, **N** | Your easting and northing |
| **ELEV** | Ground height where you stand, or under your machine |
| **HEADING** and compass | The way the camera looks. A `~` means it is taken from your direction of travel instead. |

#### The STAKEOUT block

With wooden stakes or a design file, look for **STAKEOUT**. In **S&D points**, the same part of the slip reads **S&D ELEMENT** and identifies the selected **POINT** by road or pad.

| Row | What it tells you |
|---|---|
| **STAKE** | The selected stick, for example `Red pad 3/8  ID 4` (stick 3 of 8, then the game's own id for the stick) |
| Arrow, distance, **BRG** | Where the selected stick is, relative to the way you face |
| **DESIGN** | The height of the selected stick |
| **HERE** | How the ground under you compares with the design surface **where you stand** |
| **GAME / MOD** | Expand **More point info**. This row appears when the game's design height under you and the mod's own estimate differ by 1 cm or more. **HERE** uses the game's figure. |

Walk away from the selected point on a slope. **DESIGN** stays at the point’s height. Watch **HERE** for how much to dig or fill at your feet.

![The selected stake is 4.81 m away at a bearing of 219°. HERE shows that the ground under you needs 0.64 m of fill.](images/stakeout_target.png)

**HERE** reads one of four things:

| Reading | Meaning |
|---|---|
| **CUT 0.25** | The ground is `0.25 m` too high. Dig. |
| **FILL 0.25** | The ground is `0.25 m` too low. Add dirt. |
| **ON GRADE** | You are within `0.03 m` of the design. |
| **off design** | You are not inside a pad, or within `road half width` (default `4 m`) of a road. |

![CUT in red means remove 3.28 ft of material.](images/here_cut_en.png)

![FILL in blue means add 3.28 ft of material.](images/here_fill_en.png)

On a [banked road](#banked-curves-superelevation), **CROSS** shows the slope under you. Expand **More point info** for the selected bend’s **BEND**, **CURVE** and **BANK** readings.

#### Tracking and point details

- **S&D Contour Tracking** starts **OFF**. Check [blade modes](#sd-contour-tracking-ctrlt) or [bucket readings](#excavator-buckets) before moving. **READY** means armed. **GAME HOLD** shows Dirt Town’s separate control.
- **`[+] MORE POINT INFO` / `[-] LESS POINT INFO`:** click to expand or collapse extra details for the selected stick (coordinates `PT E` / `PT N`, bend angle and radius, curve length and bank rise) while keeping the default slip compact.

Until you first open the map each launch, the slip shows hints for the map and keys. It also warns if Num Lock is off and an active binding needs it.

#### Stick names and colour letters

In the world and on the map, each stick has a short tag: a colour letter and a number. On a **road** the numbers run
**along the road**, in the order the game links the sticks (see "How the game links a road's sticks"): `R1` is the
road's start and the last number its end, so the map card's "stick 3 of 5", **TO PREV** / **TO NEXT** and next /
previous stake all follow the road. A stick you add later in the middle of a road takes its place in the count, and
the sticks after it move up one. On a **pad** the number is the placement order: `G1` is the first green stick
placed. The game itself shows no stick numbers (its log names sticks by an internal id), so these are the mod's own.

| Letter | R | B | Y | G | K | P | p | C |
|---|---|---|---|---|---|---|---|---|
| Colour | Red | Blue | Yellow | Green | Black | Purple | Pink (lower-case) | Cyan |

### World overlay

A yellow crosshair and point ID mark your selection through terrain, trees and machines. The centre marks the design height, which can be below ground. Hide the element or switch off the world overlay to hide its target.

**Ctrl+F3** toggles the overlay on foot and in machines. Read **HERE** for your current spot. Use the colours to plan the next pass.

![Walk the route before you dig. The red strip on the left needs cutting. The blue strip on the right needs fill.](images/walk_grade.jpg)

[![On a different road beside the lake, follow the transverse lines across the design. Blue marks where the ground needs fill.](images/lakeside.jpg)](media/ride.mp4)

![Red marks a cut. Follow the centreline as the dozer pushes material along the road.](images/dozer_cut.jpg)

![Blue marks fill. The ground by the excavator needs more material to reach the design.](images/excavator_fill.jpg)

**Ctrl+Shift+F3** switches between the default depth view and see-through lines. Use it to inspect a buried road or look through a machine.

![Depth-tested world overlay (default): the banked curve and cyan vertical transition hide cleanly behind the wheel loader and bulldozer](images/world_depth_on.jpg)

![See-through world overlay (Ctrl+Shift+F3): the same lines draw through the machines with a WORLD OVERLAY: SEE-THROUGH banner](images/world_depth_seethrough.jpg)

#### What you see

- **Lines at design height:** closed outlines for pads, and segments in stick order for roads, plus **cyan** vertical transition curves at smoothed grade breaks.
- **Pad surfaces** use the road colours. Red means cut, blue means fill and green means the ground is within 3 cm of grade. Grey means no ground reading. **Focus** and **Everything** shade all visible pads nearby. Trimmed gaps stay clear.
- **The selected pad** has a yellow border around its coloured outline. Other visible pads keep a plain outline in their own colour.
- **The pad you are tracking** has short white marks along the inside of its edge.
- **Pads in grass:** in depth view the outline and colours show over the grass on the pad. Hills and machines still hide them, apart from the lowest part of a machine parked in that grass.
- **Pad outlines over ground left to cut:** in depth view the outline lies on the ground, so dirt no longer buries it. Over fill it stays at design height. See-through always shows the design height. Beyond 250 m the outline is straight and ground can hide it.
- **A post** from the ground to each stick, with the stick's tag and height. When a stake's base or mark is underground (a cut stake), the first-person targeting ring and selection circle stay visible above ground.
- **CUT**, **FILL** or **ON GRADE** at the post.
- **Leg length and slope** between sticks. `+` means it climbs in stick order. A leg steeper than `grade ok percent`
  (default 15 %) reads amber with `RISKY`; one steeper than `grade max percent` (default 25 %) reads red with `TOO STEEP`. These
  limits are adjustable (see [Design vehicle and grades](#design-vehicle-and-grades)).
- **Faint triangle lines** inside a pad that has sticks in its middle.
- **A circle** round the selected stick. Its label stays readable from much further away.

Most labels appear only when you are reasonably close.

#### Detail modes (Ctrl+F2)

Press **Ctrl+F2** or click **Detail** on the map to cycle through the views in order. The map's **WORLD OVERLAY** row shows the current mode.

| Mode | S&D points | Game stakes |
|---|---|---|
| **Focus** (default) | Full labels on the selected element | Full labels on the selected colour |
| **Everything** | Labels on all elements, visible from farther away | Labels on all colours, visible from farther away |
| **Points only** / **Stakes only** | Point labels and lines without curves or rings | Stick labels and lines without curves or rings |
| **Lines only** | Lines without point posts or labels | Lines and posts with only the selected stick labelled |
| **Alignment only** | Yellow road centreline | Yellow road centreline |
| **Road only** | Centreline and cut/fill ribbon | Centreline and cut/fill ribbon |

**Side slopes.** Lighter faces show the cut or fill beside a road or pad. See roads in **Road only**, **Everything** or **Focus** on the selected road. See pads in **Everything** or **Focus** on the selected pad. Faces begin at the road shoulder or pad edge. Cut rises to the original ground and fill falls to it. Each stops at the first ground crossing, survey gap or reach limit. Beside a pad, road and pad faces meet halfway between their edges. This holds even when **Detail** shows only one of them. Use **See-thru** to see a cut below the ground. Up to three faint blue dashes show the slope continuing just past first contact. They stop sooner at the reach limit, a survey gap or a joined surface. This extension is a visual reference only. Quantities and machine guidance stop at the solid boundary. The face, crossbars and boundary use the same live cut, fill and on-grade colors. If the original survey is still running, wait for it to finish.

**Around a pad**, each face starts at the edge’s own height, so one pad can show cut on one side and fill on the other. Slopes fan round outside corners and meet along inside corners. A trimmed pad slopes from the edge you see. Where a road or another pad meets the edge, the pad’s face stops, and beside it the face ends halfway to the other surface’s own slope.

Use **Side slopes** beside **Detail** or **Settings > Units & HUD > Side slopes** to hide or restore the faces. This leaves the road or pad, map contours, quantities and [tracking](#sd-contour-tracking-ctrlt) unchanged. Change the ratios or reach under **Slopes & Pad trimming** to change the design itself.

**Which view do I need?** Use **Road only** to see where to cut and fill, **Alignment only** to follow the centreline and **Focus** to work on one element. If a hill or machine hides the lines, click **Terrain depth** on the bottom toolbar to switch to **See-thru**. Colours show the work left. Red is cut, where the ground is above the design. Blue is fill, where it is below.

Turn on **World** and cycle past **Lines only** to follow a bend in **Alignment only**. The yellow line follows the fitted curve. Press **Ctrl+F2** again for **Road only** to see where to cut or fill across the road. Both views hide the straight coloured lines between stakes, posts, rings, labels, pads and the cyan pass grid. The next press returns to **Focus**.

In **Focus**, other roads appear as faint lines. Other pads keep a plain outline and their cut and fill colours. Press **Num1** to move to the next element or colour. Clear the selection with **Num-** to dim the entire design.

Compare the same stretch of road in **S&D points**. Watch the labels over the ruts and the line crossing the road ahead.

![Everything shows the crossing road and the cut and fill along the route.](images/detail_everything.jpg)

![Points only keeps point labels and lines. The coloured surface disappears.](images/detail_points.jpg)

![Lines only hides the point labels. Follow the bend in the teal line.](images/detail_lines.jpg)

![Focus brings back the selected road’s surface and dims the crossing road.](images/detail_focus.jpg)

#### Hiding a colour

Open the map (**Ctrl+M**) and click a colour's **swatch** in the legend. Click it again to bring the colour back. This hides it in the world overlay. It stays on the map, and the legend marks it `(world off)`.

### Map settings

Open **Tracking & Bucket Limiter** for S&D tracking, Hard or Soft bucket braking, and the **OFF PLANE** warning threshold. The threshold only changes when the warning appears. **Roads & Curves** covers road geometry and vertical transitions. **Banking** covers design speed, bank angles and runoff.

See the [settings reference](#settings-reference) for defaults, ranges and the INI file.

**Language.** Open **Settings > Units & HUD > Language (pilot)**. Choose `fr` for the French preview, `de` for the German preview, `zh-CN` for the Simplified Chinese preview or `en` for English. Switching keeps your designs, units and bindings. Some labels and warnings still appear in English, including when the game font lacks a required character.

**Deutsch.** Wähle unter **Settings > Units & HUD > Language (pilot)** die Option `de`. Zurück zu Englisch kommst du über **Einstellungen > Einheiten & HUD > Sprache (Test) > en**. Auf dem Messblatt bedeutet **ABTRAG**, dass du Boden abtragen musst. Bei **AUFTRAG** fehlt Material. **IM SOLL** bedeutet, dass die Höhe um weniger als 3 cm vom Soll abweicht.

For a partial translation and bilingual reference, look for **Simplified Chinese Guide** in the GitHub release assets or Nexus Optional Files. Extract it anywhere outside the game folder.

#### Choose metric or standard units

Open the map with **Ctrl+M** and go to **Settings > Units & HUD > Readout units**. Choose **metric** for metres, centimetres, square metres and km/h, or **standard** for decimal feet, inches, square feet and mph. This choice applies across saves, including both Game stakes and S&D points.

Enter heights, distances and speeds in the units shown in game. Numeric values in the INI file and exported coordinates stay metric. Switching units leaves your design, slopes and angles unchanged. Road width buttons use the selected units. Most examples in this guide use metric units.

**Volume units** set to **auto** shows cubic metres in metric and cubic yards in standard. If you upgraded with an existing `m3` or `yd3` setting, choose **auto** to make volumes follow the global choice.

#### Make smaller height adjustments

1. Open the map (**Ctrl+M**) and choose **SETTINGS**. Hover over a field for help.
2. Find `edit step` and note your current value. Enter `0.02` m or `0.066` ft and press **Enter** to apply it. For settings outside the panel, use the [INI file](#settings-reference).
3. Select a stick, close the map and press **Num8** once. Its mark should rise by 2 cm. **Num2** brings it back down. Restore your previous step when you finish fine grading.

## Design tools

Choose your [design source](#choose-a-design-source) before editing. Then pick the task you need.

- **Lay out the site.** [Edit points](#editing-on-the-map), [draw roads and pads](#drawing-roads-and-pads) or [snap to a road edge](#snap-to-a-road-edge-ctrlnum4).
- **Shape a road.** [Set widths](#set-road-and-leg-widths), [add a crown](#crown-a-road), [ramp a stretch](#ramping-part-of-a-road-ramp), [fit a curve](#road-alignments-and-curves), [choose a transition](#choose-a-transition) or [bank a bend](#banked-curves-superelevation).
- **Check the plan.** Inspect the [road profile](#road-profile), [design warnings](#check-design) and [vehicle clearance](#design-vehicle-and-grades).
- **Measure the job.** Compare [original ground](#ground-survey), [cut and fill](#seeing-cut-and-fill-on-the-map) and [remaining work](#remaining-work-and-grade-completion).
- **Work from the cab.** [Bake to wooden stakes](#plant-a-project-pad-as-game-stakes) for Hold Grade or try [solo tracking](#sd-contour-tracking-ctrlt), [dig passes](#deep-cuts-in-steps) and the [bucket limiter](#excavator-buckets).

### Choose a design source

Before editing, check **Design source** on the map or slip (**Ctrl+Home**). Finish or cancel active tools and remove any temporary test road before switching with **Ctrl+F6**.

| Task | Game stakes | S&D points (experimental) |
|---|---|---|
| Start a layout | Choose one of eight game colours | Start a named road or pad under **Elements** |
| Join roads | [Manual path and Connect](#connect-a-branch-in-the-same-colour) change the mod's links | [T fork or Via](#start-a-branch-at-a-trunk-point) fits a branch. **Connect** joins ends and **Unlink** separates a point. [Join pad](#join-a-road-to-a-pad) fits a yard entrance. |
| Set a width | [Whole road or one leg](#set-road-and-leg-widths) | [Whole road or one leg](#set-road-and-leg-widths) in Properties |
| Bake a road | Create a pad of wooden stakes in a spare colour | In **Bake**, choose a game pad or a read-only project strip |
| Grade from the cab | Dirt Town's Hold Grade uses the game layout | [Experimental tracking](#sd-contour-tracking-ctrlt) follows a selected project road or pad. Available controls depend on the machine. |
| Keep or share the work | Sticks live in the game save. Export a [share file](#folders-export-and-import). | S&D saves edits to a [project file](#per-save-files). Use **Ctrl+E** to share a copy. [Bake one road or pad](#plant-a-project-pad-as-game-stakes) from **Bake**. |

**Switching does not copy a layout.** A blank first project is expected. Switch back to see your existing sticks. If you set `stakeout from = design`, the other source is **Design file**, a read-only view. To edit wooden stakes, close the game and set `stakeout from = sticks`.

**Put away the game's Grade Sticks.** That tool can change wooden stakes even with S&D points highlighted. Use the mod's [on-foot menu](#on-foot-radial-menu) to work on the highlighted design.

![Game stakes selected. Dirt Town’s Hold Grade follows the wooden stakes on this slope.](images/sd_source_stakes.jpg)

![Flower Hill with S&D points highlighted, Saved project and R01 point 4 selected on the slip, a coloured approach and wooden stakes in the grass](images/sd_source_points.jpg)

### Editing on the map

Click **EDIT**. The table below covers **Game stakes**. Edits go through Dirt Town's stick tool and update the game's ghost lines. In **S&D points**, use **Place point** and pick an element instead of a colour. See [project controls](#independent-sd-elements) for placement, selection and snapping. **Design file** is view only.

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
| Move the whole design | **Move all** then drag, or **Alt+drag** any stick. Check the ghost and offset. Right-click to cancel. Heights and bend settings stay fixed. |
| Type a stick's height in map mode | Select a stick and press **Num5**: a live `SET HEIGHT` banner and panel readout show what you type (`Num0`–`Num9`, `Num.`, `Num+` sign, `Num-` delete, `Enter` commit; empty `Enter` after `Num-` cancels cleanly). |

Each of these edits is one undo step: a single **Ctrl+Z** brings back a cleared colour, a cleared site or a moved design.

Closing the map leaves **EDIT** mode and turns off **MOVE ALL**.

#### Selecting and editing several sticks

Open **Ctrl+M > Edit** and stop placement. In **Game stakes** or **S&D points**, click the first point, then **Ctrl+click** to add or remove others.

For a box, hold **Shift** and drag with the left button from empty ground. Drag **left to add** or **right to replace**. Check **ADD** or **REPLACE** before you release. Hold **Ctrl** as you start to add in either direction. Right-drag still pans.

In **View** you can inspect a group before editing it. Hover over the **point count** at the top of Properties for help moving and docking the panel. Click the triangle beside **Selected points** to fold the list. Folding keeps the selection.

![The folded list still shows two points on R03. Click the triangle to see their numbers and heights.](images/selection_folded_en.png)

Expand the list and scroll to check heights. Hover over a row to locate a point. Click minus to deselect it and keep it in the design.

Near the bottom of the map, right-click a point to open its menu above it. Scroll if needed.

![After you release the mouse, rings mark all four selected corners of the red pad.](images/selected_sticks.jpg)

| Goal | Use these controls in Properties |
|---|---|
| Lift a road without changing its slope | Under **Raise / Lower**, click **+0.1** to add 10 cm to every selected height at the default step. The middle buttons use `edit step`. The outer pair moves 1 m (3.28 ft). |
| Shift all selected heights by a specific amount | Type a signed amount in **Offset** and press **Enter** or click **Offset**. In metres, `+2.35` raises each S&D point by 2.35 m. Game stakes use the nearest 0.02 m step for the whole group, so they rise 2.36 m. Use a minus sign to lower the group. |
| Set one exact elevation | Type the target height in the displayed units and click **Set all**. To match an existing point, select it first and use **Level to first**. A box starts in design order. |
| Average the heights | Choose **Level to mean**. |
| Match the ground | Choose **To ground**. Each point takes the height directly beneath it. |
| Set a slope | Select consecutive points on one open road. Enter **Grade %** and click **Apply grade**. The lowest numbered point stays fixed. `-2` drops 20 cm every 10 m towards higher numbers. |

**Ctrl+Z** undoes a batch. **Ctrl+Y** redoes it. Drag any selected point to move the group or use the compass buttons for 0.5 m steps. Confirm group deletion with a second click within three seconds.

> [!NOTE]
> The game's limits still apply: sticks must be at least `0.5 m` apart, and each colour holds up to `256`. In multiplayer, [guest edits](#guest-experience) need host confirmation.

#### When Undo skips a stake

Use **Ctrl+Z** to undo and **Ctrl+Y** to redo in the active source. After changing a stake with the game's own tool, read the message before pressing the shortcut again.

| Message | What to do |
|---|---|
| **Undo paused** or **Redo paused** | Check the named colour and whether it is still a road or a pad. Compare the current game stakes before retrying. |
| **Needs live sticks** | Wait until the game stakes return, then retry. The step is still available. |
| **Original stake missing** | The original is gone. Check the map. Another Undo can affect an earlier edit. |
| **Partial Undo** or **Partial Redo** | Only some changes applied. Compare the reported count with the branch, links and widths on the map. The opposite command can reverse only the changes that succeeded. |
| **Too close to a stick** | The game refused to replant a stake. Check the coordinates and blocking colour in the message. Clear the obstruction and retry the indicated command. A new mod edit clears redo. |

### Independent S&D elements

Use **Ctrl+F6** to [switch layouts](#choose-a-design-source). Each solo save remembers your choice. Switching stops tracking and clears the selection and quantities display.

Dirt Town controls when the game saves. S&D writes successful edits separately.

- **New project** appears until your first edit creates a project.
- **Saved project** means S&D has linked a file in `site_data/<site>/<save>_points.sdpoints`.
- **Draft** means S&D is keeping your edits until the game confirms a save. S&D can finish linking the draft when you reopen the site.
- **Unlinked draft** means S&D could not link the project to this slot. If the slot already has a project or source choice and S&D cannot verify that the game deleted the old save, it protects both and keeps your draft in `pending/`. Further autosaves to that slot won’t resolve the conflict. [Check the files before editing further](#recover-a-project).

**Starting a new element.** In **S&D points**, open **Edit > Add to**. Choose **New road** or **New pad** to start the same draft as **Draw**. Choosing an existing road or pad saves each point as you place it.

![New road and New pad start drafts. The rows with point counts add to existing elements.](images/add_to_drafts.jpg)

![The first point in Draw. Add to gives you the same preview and Finish button.](images/add_road_preview.jpg)

Before drawing, check that **Element** is set to **Auto** for a new element. On a road, click the first point and follow the preview. Add the rest of the road and choose **Finish**. For a rectangular pad, the second corner finishes the pad immediately.

To start over, choose **Cancel** once to clear the draft. Choose **Cancel** again to leave the tool. Right-click the map to do both at once.

**Adding to a road.** Choose the road in **Place point**. Place between two points to split their leg, including the closing leg of a loop. Beyond an open road, the point connects to the nearer end. Use **Draw** to extend an open road with several points at once. The drawn extension stays together and connects to the end nearest its first point.

Select a road point in Edit and use the bottom toolbar.

- **Connect** joins two road ends. The first road keeps its name and code. Pick opposite ends of the same road to close a loop. Pick a branch end and an interior point on another road to create a T fork with road curves enabled.
- **Unlink** detaches a fork or pad join first. On an ordinary road it separates the selected point and leaves the remaining stretches as separate roads. To cut just one leg, right-click it and choose **Break link here**. **Ctrl+Z** undoes one operation.
- **Ramp** grades the road between its ends. Use **Ctrl+Shift+click** twice to mark a shorter range. For a specific slope, select consecutive points on an open road and use **Apply grade**.
- **To road** keeps the selected point's position and takes the height of the visible road under it, including its grade and bank at that offset. It works only inside the road's width, not on its side slopes. Where roads overlap, the tooltip names the road that owns the spot. **Road centre** moves the point onto the nearest visible road's centreline at its height there.
- **Snap curve** and **Snap edge** copy a position and elevation from another visible road. Use **Properties** for [whole-road and leg widths](#set-road-and-leg-widths). S&D stores custom widths in project format 6 or later and backs up older named projects when upgrading.

**How many roads and pads?** S&D has no fixed gameplay limit on the number of elements. The list shows eight at a time and reuses swatches. The game's eight-colour and 256-stake limits apply when you [bake to game stakes](#plant-a-project-pad-as-game-stakes). Large projects can slow the map and use more memory for Undo.

**Finding a road.** Use **Elements** to search by name, code or type. **R01.6** means point 6 on road R01. Inserting a point can change its number. Click a row to focus the road or pad and keep the list open. Right-click a row in **Elements** or the compact **S&D Elements** slip for the same actions. The Elements list keeps your search and scroll position. Move the entire element, confirm deletion, bake the whole road or pad, rename, choose a display colour, zoom, select its points, hide it on the map or in the world, or lock it. The actions use that row even if another element is selected. Click a slip swatch to toggle world visibility.

**Two roads the same colour?** Check their codes. In **Edit**, open **Elements** and right-click an unlocked row. Check the code at the top of the menu, especially if another row is highlighted. Choose a swatch under **Display colour**. **Automatic** restores its assigned colour. Scroll over the expanded **S&D Elements** list to see the next eight entries.

When points overlap, click to open the point chooser. It shows the element code, point number, height, and any baked or locked status. Hover a choice to locate it on the map. To move a point, choose it and then drag it in Edit. Shift-drag still draws a selection box on empty ground, and Ctrl-click still toggles points in a group. Display colours can repeat.

![Both points sit at 59.57 ft. Choose R13 point 4 to work on the through road, or R01 point 1 for the branch.](images/point_chooser.jpg)

**Sharing a position.** Shift+click in **Place point** or Shift+drag onto another point to copy its coordinates. Turn placement off, click the shared spot and pick the row you want under **Choose a point**. **Alt+drag moves the entire project.** Right-click during a drag to cancel.

**Protect an element.** Right-click its legend row or a point and choose **Lock**. The padlock marks protected elements, including those on later legend pages. Unlock before changing the element or moving or clearing the entire project. Hover over **Undo** or **Redo** to see which action comes next.

**Grade a stretch.** Right-click a road point and choose **Start a ramp from here**. Right-click a later point and choose **End a ramp here**. Leave at least one point between them. Apply the ramp, then mark just the next end to continue from the last endpoint. The **Ramp** menu lists saved stretches. Choose one to zoom to it. The map and Profile show where each stretch runs. A changed stretch is marked edited. Deleting its points or splitting them across roads removes the record.

**Work with curves and loops.** Select a road with curves enabled. **Edit > More > Curve points** (**Ctrl+Numpad 5**) creates a separate road with a point at each ring. On a closed loop, **Swap next** (**Ctrl+Numpad 1**) exchanges the selected point with its neighbour, including across the closing link.

**Start between points.** Right-click a road segment and choose **Continue from here**. Review the fitted start and height, then click the next point to place the linked branch. The through road keeps its points and grade.

**Project compatibility.** When you share a project, use the same S&D version on both PCs. Locks and ramps need at least file version 8, drawn pad outlines need 9 and a stored outline with interior points needs 10. Custom display colours can raise the file version to 11. Keep the original project and its pre-upgrade backup if you plan to roll back. An older build may refuse a newer file.

### Drawing roads and pads

Open **Edit > Draw**. Choose **New road** for a line of connected points or **New pad** for a surface. Check the active colour or element before placing the first point.

- **Undo point** removes only the last draft point.
- **Cancel** clears the draft. Click it again to exit, or right-click the map to clear and exit in one step.
- **Finish** completes a road or freeform pad. A rectangle finishes when you click the opposite corner.

| What you want to build | Example |
|---|---|
| Wooden stakes for Hold Grade | [Draw a road at a set grade](#draw-a-road-and-control-its-grade) or [lay out a pad](#build-a-rectangular-or-freeform-pad) |
| A separate solo project | [Draw a yard and approach](#plan-a-solo-road-and-yard-in-sd-points) or [connect four pads](#connect-four-pads) |
| A branch or entrance | [Choose a junction](#branches-and-junctions) or [join a road to a pad](#join-a-road-to-a-pad) |

**Check the destination.** **Auto** uses a free colour or S&D slot. To extend a road, pick the existing road and check its colour or element code in the banner. Right-click the picker to return to Auto.

**Read the preview.** **Cut** means dig down and **Fill** means add material. The pad summary shows the largest depths at the corners. If a point is blocked, check the reason by the pointer, then move it or adjust the lock.

#### Place a point precisely

**New road** starts with **Precision** closed. You can draw, preview, undo a point and finish without opening it. Open **Precision** for the four locks, **Level**, **Reverse** and parallel offsets. Close it again to hide unused tools. Active locks still apply. A bound shortcut opens its folded group when the tool is available. Click a locked value to release it or right-click to change it.

- **Pick a snap.** Move near a stick, end, midpoint, centreline, road edge or curve ring. Read the snap name by the pointer. Release **Shift** before pressing **Tab** to cycle competing candidates, including parallel and perpendicular alignments. Hold **Alt** for one free click.
- **Space points on a grid.** Enable **Snap**, then click **Grid off** to cycle through 1, 2, 5 and 10 m. Right-click to go back a step. Check the preview for the grid snap before clicking.
- **Lock a value.** Place the first road point and move the pointer to preview the next leg. Click **Lock Length**, **Lock Grade**, **Lock Height** or **Lock Bearing** to keep the preview value. Click the value to release it.
- **Type a value.** Right-click a lock, type the number and press **Enter** or click **Lock**. For length enter at least 0.5 m or 1.641 ft. Bearing accepts 0–360°. Entering a grade releases the height lock. **−** and **+** adjust the last lock by 1 m, 0.5 percentage points, one height step or 5°.

For example, right-click **Lock Grade**, enter `-2` and choose **Lock**. A 20 m leg drops 0.40 m.

#### More road tools

- **Ctrl+click** with two or more points drawn puts a new point on the nearest side of the drawing, so you can add a bend without starting again.
- **Shift+click** before the first point inserts a stick on a nearby unlocked game road. In S&D, [snapping to a visible point](#start-a-branch-at-a-trunk-point) starts the branch draft there. Use a segment away from points for an insertion.
- **Level** locks the next point's height to the last point's (or to the end of the road you are continuing).
- **Reverse** turns the drawing round, so the last point becomes the first. It needs two points. In **Game stakes**, automatic links depend on position. Reversing the drawing changes which end you draw from and leaves those links unchanged.
- **Offset left** and **Offset right** plant a parallel copy of the selected road in the next free colour. Type a positive distance in the field beside them and press Enter before choosing a side. The starting distance is 6 m (19.69 ft) and the maximum is 20 m (65.62 ft). Select a road point to enable both buttons.

### How pads take their shape

- A pad's edge is the **convex hull** of its sticks: the outermost ones make the outline, and a notch is filled in.
- A stick **inside** the outline lifts or drops the middle, so you can build a **peak** or a **dip**.
- Give the corners different heights to make a **sloped pad**. Then cut it down a layer at a time, watching **HERE** as you go.
- In **S&D points**, a pad can follow its **drawn outline** instead. Its points, in the order drawn, make the edge, so a notch beside a road stays open. Pads drawn on the map start this way. Older pads keep the hull until you click **Outline** in Properties. With **Place Point**, a click outside the outline or within 1 m of its edge adds an outline point on the nearest edge. A click further inside adds a point that lifts or drops the middle, as in a hull pad, and the outline stays as drawn. Switching to the hull and back keeps the same outline. If the outline crosses itself, or an inside point is moved outside it, the pad uses the hull and Properties says why. **Game stakes** always use the hull: baking a notched pad fills the notch, and the bake preview warns you.

Look for diamonds inside the pad and circles on the boundary. In the [loop example](#loop-roads-ctrlnum7), P11.7 is an interior point. The thin brown lines show the triangles that meet there.

The mod's own height figure inside a pad is an estimate that matches flat and evenly sloped pads. On an irregular pad, the game's surface may differ (see **GAME / MOD** above).

#### Long triangles (`pad max edge m`)

**S&D points** uses the same edge limit for ordinary pads, except pads that follow their drawn outline: the outline is already their shape, so they are never trimmed. When the limit is shorter than every triangle, nothing is trimmed and Properties shows the smallest limit that would trim. Properties shows how many triangles a trimmed pad **KEPT**. If most are gone, try **Outline: as drawn** instead. The world overlay uses the same diamonds and circles as the map. Baked road strips keep their original faces. If trimming removes faces from a pad with a road transition, increase **Pad max edge** or set it to **0** to restore the whole pad and resume the transition.

The game joins **every** stick of a pad colour. A row of sticks along a road plus a few sticks up a hill gives long,
thin faces fanning from the far sticks, and a long chord across the inside of a curved row: a "pyramid".

Set `pad max edge m` (for example `20`) to leave out every triangle with an edge longer than that:

- The outline follows the triangles that are left, so a curved row stays curved. On the map the left-out
  triangles are faint dashes; a stick that only sat on them says **left out (pad max edge)** on its card.
- HERE, volumes and proposed contours use the trimmed pad. The game grid and Hold Grade use the original game geometry.
- Within **1 m** of a shared edge, the trimmed pad blends the slopes of the two triangles. The height on
  the crease stays the same. A removed triangle has no effect on the slope along the new outline.
- A pad with no triangle that long is left to the game as before. A pad that would lose every triangle stays whole.
- The limit is local to your PC. It applies to **Game stakes** and editable **S&D points** pads using the hull.
  Other players use their own limit. CAD exports retain the original points. In Civil 3D, set the surface's **maximum triangle length** to the same value.

### Ramping part of a road (RAMP)

> [!WARNING]
> Check the heights on the slip after a ramp.

**Solo example · S&D points.** The last leg of a three-point approach climbs **28.9%**. In **Edit**, click the shared end. **Choose a point** lists both roads at 5.02 m. Pick **R04 point 3** to change the approach. With no range marked, choose **Ramp** on the bottom bar. Check the grade and use **Ctrl+Z** to undo if you chose the wrong road.

[![Ramp keeps both ends at their original heights and raises the low middle point. The green line shows an even +3.4% from R04 point 1 to point 3.](media/start-ramp.jpg)](media/start-ramp.gif)

**Game stakes.** **Num/** on its own ramps a whole open road, from its first stick to its last. To ramp only part of it, mark the two
ends on the map first:

1. Set the heights of the two sticks where the ramp starts and ends (**Num5**, **Num8** / **Num2**).
2. Open the map (**Ctrl+M**). Select the start stick and choose **EDIT > RAMP v > Ramp from**, then select the end stick and choose **Ramp to**. In the EDIT card the same buttons read **From here** and **To here**. Or **Ctrl+Shift+click** the two sticks: the first is FROM, the second TO. After an applied stretch, the last TO can supply the next FROM. (Plain **Ctrl+click** adds a stick to the selection.)
3. The marked stretch is dashed, with **FROM** and **TO** squares and the planned height changes. Once applied and read back from the game, it is solid with a check mark and grade.
4. Press **Num/** with a stick of that road selected, or choose **APPLY RAMP** in **EDIT > RAMP v**. The sticks between FROM and TO take an even slope, by distance along the road. FROM, TO and the
   rest of the road keep their heights. The slip says e.g. `Blue B2 to B6 ramped 10.00 to 12.40 (+4.8%): 3 stick(s)
   changed`.

You can also right-click the start point and choose **Start a ramp from here**, then right-click the end point and choose **End a ramp here**. Choose **Apply ramp** in that menu. For a large change, check the preview and choose **Apply ramp now** to confirm. If a point in the range changes, check the new preview. Selecting a different road clears the marks, even when both roads use the same colour.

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

### Road profile

Select a road and choose **Profile**. Switch to **Edit** before dragging a marker. Brown shows original ground, grey current ground and blue the proposed road. Drag a point vertically to change height. Ramp marks flag later edits. Distance follows curves when enabled, otherwise straight links. A loop ends at point 1. Junctions may extend beyond the first or last point.

![Game stakes with Profile and Cut/fill open together. The blue road climbs at 7.2% and drops at 5.9% beyond the crest.](images/stake_profile.jpg)

If the blue line climbs too sharply, [ease the steep leg](#ease-a-steep-leg). For an abrupt change between two grades, [smooth the crest or dip](#smooth-a-crest-or-dip).

**See the road from edge to edge.** Choose **Cross-section** in **Profile**, or click the chart away from the markers. Drag along the chart to move the station, type a distance, or step it by 1 m or 1 ft with **-** and **+**. A dashed line on the chart and a blue line across the road on the map show where you are. Turn on **Bank diagram** as well to plot both edges below the profile on the same stations. Click or drag either chart to move the station.

**On a small screen**, opening **Cross-section** can scroll the profile chart out of sight. Scroll up inside the panel to see it again. Here the station is 30.19 m along a level road. Each edge is 3 m from the survey line and both read 0 cm of fall. The full width is 6 m.

![A level cross-section with both edges at 30 m elevation. The scale below the drawing applies to heights only.](images/section_level.jpg)

The drawing runs from the left edge to the right one, as you look ahead from the first point. Below it are the distance from the survey line to each edge, how far that edge falls or rises, and its height. It is the road as drawn, so one-sided widths, crowns, banks and the rolls into a bend all show. Small falls are hard to see at true scale, so heights are drawn up to ten times taller. The scale is under the drawing.

Looking changes nothing, so it also works on a locked road. Click a marker or select another point to take the section there.

### Check design

**CHECK DESIGN** lists errors, warnings and advisories for stick spacing and capacity, road grades, bend radii and road connections, including near misses and height differences. Hover over a finding for a correction tip. Click it to select the affected points. Locked points stay unselected. Use the vehicle limits as a guide. Adjust the thresholds to suit your machine.

| Finding | When it shows |
|---|---|
| Road ends near another road | A road end is more than 1 m but within 3 m of another colour's road without joining it |
| Join heights differ | A road end within 1 m of another colour's road is more than 0.15 m above or below it |
| Short road | A road with one stick, or under 2 m long end to end |
| Small pad | A pad with fewer than 3 sticks |
| Grades | A leg over `grade ok percent` (advisory) or `grade max percent` (warning) |
| High bank | Advisory above about 5.71° (10% cross-slope). The limit is 45°. |

![Check design flags two steep legs. Blue stick 4 meets the Red road 0.78 m above it.](images/check_design.png)

Click a **warning** to jump to a steep leg or a mismatched road join. Click an **advisory** to inspect a steep OK-band leg or a high bank. Changing a bend's bank leaves the grade warnings on other legs unchanged.

![The selected warning covers R3 to R4 at 15.2%. The advisory covers the next leg from R4 to R5 at 13.6%.](images/grade_findings.png)

Here both legs share **R4**. Click each row in turn to centre the map on the corresponding pair. Open **PROFILE** and click marker **4** to select R4 alone. Check both grades after changing its height. Leave **CHECK DESIGN** open while you edit or undo to see which findings remain.

The list keeps at most 40 findings of each type (for example, 40 "Road ends near another road") and counts the rest in one summary line, so fix the first ones and check again.

Use the selected finding to [fix a missed join](#fix-a-missed-join) or [check a tight turn](#check-a-turn-before-widening-the-road).

### Design vehicle and grades

> [!WARNING]
> Use the turning circle as an estimate. Default grade warnings begin above 15% and 25%. Check **Settings > Grades & Vehicle**.

**Layers > Vehicle** draws a machine at the cursor. The arrow marks the front. The dashed turning circle and **R min** show how much space it needs.

- **Shift+right-click** pins or releases the preview. In Edit, leave placement with **Ctrl+D** first. A plain right-click on the map exits **Swept path** in either mode. For the plain Vehicle preview in View, right-click releases a pin or hides the preview.
- **Ctrl+wheel** turns it by 15° per notch. **Ctrl+right-click** realigns it with the nearest road.
- Click the button beside **Vehicle** to open the list, right-click it for the previous machine. The list holds the stock machines and the vehicle mods your game has loaded. **Use current** picks the vehicle you are sitting in. **Settings > Grades & Vehicle** has the same list.
- Your choice is saved. If its mod is switched off or removed, S&D says so and uses the haul truck until the mod is back.
- A red ring marks bends tighter than **R min**. Check **Vehicle** on the point card for widening advice.

Try [checking a turn before widening the road](#check-a-turn-before-widening-the-road) with the machine you plan to drive.

**Mod vehicles.** S&D measures them from the mod's own files and draws the real outline, so a grader's wide blade shows in the footprint and turning circle. **R min** uses the tyres. Tracked machines can pivot in place. A wheeled machine with no usable turning limit appears under **Not available**. Vehicles it cannot measure are listed under **Not available** with the reason. None of these limits have been checked by driving yet.

**Stock machines.**

| Preset (`design vehicle`) | The game's machine | Size (length x width) | R min | Turns in |
|---|---|---|---|---|
| haul truck (1) | articulated hauler | 8.0 x 2.9 m | 7.0 m | 14.6 m |
| dump truck (2) | hook truck | 8.3 x 2.5 m | 8.5 m | 21.5 m |
| loader (3) | large wheel loader (bucket carried) | 8.5 x 3.0 m | 6.3 m | 14.1 m |
| excavator (4) | excavator (tracks) | 4.7 x 3.5 m | turns on the spot | 5.8 m |
| pickup (5) | pickup | 5.6 x 2.0 m | 5.8 m | 14.3 m |
| dozer (6) | dozer (blade 4.1 m wide) | 5.6 x 4.1 m | turns on the spot | 6.9 m |

The excavator's house swings its tail out to about 3.4 m from the centre, wider than its tracks.

To use your own numbers for a stock machine, set `vehicle wheelbase m`, `vehicle width m`, `vehicle length m` and `vehicle steer deg`
(0 keeps the preset's). They do not change a mod vehicle. R min is wheelbase / tan(steer) + width / 2. For the articulated haul truck and loader,
steer is the hinge angle: each axle runs its own circle, and the wider one plus half the width is R min. The haul
truck's hinge sits well forward of the middle, so its rear wheels still cut inside a bend.

**Grades** colours each road leg and pad edge by its slope, with the grade beside it when the leg is long enough
on screen:

- **green** up to `grade ok percent` (15 %): machines manage it;
- **amber** up to `grade max percent` (25 %): at your own risk;
- **red** steeper: too steep.

Up and down count the same: a loaded truck has to brake on the way down. The same colours show on the stick card
and on the leg labels in the world.

### Road alignments and curves

Select a point on the map or use **Num7** / **Num9** with Num Lock on.

With `road curves = on` (the default), every road of **3 or more sticks** is drawn as a proper road alignment:

- Each inner stick is a **PI** (point of intersection): the corner where two straight legs meet.
- The corner is rounded by a **circular arc** that starts at the **PC** (point of curvature) and ends at the
  **PT** (point of tangency).
- **Numbered rings** sit along each arc, every `curve stick spacing` metres (default 5 m), each tagged
  `start`, `PC`, `PT`, `end` or `tie` and labelled with its design height.
- Along an arc the height changes evenly from the PC's height to the PT's. On the straights it runs in a straight
  line between sticks.

![An S-curve on the map: PC, PT/PC and PT tags and numbered rings 1 to 11 along the arcs](images/road_curves_map.jpg)

*Two bends in a row: the first bend's PT is the second bend's PC, so the tag reads `PT/PC`.*

The curve guide is drawn in yellow (white on a yellow road).

#### Guide road and real road

**Why does the dozer cut across my bend?** S&D draws a smooth curve through the bend. Dirt Town’s **Hold Grade** follows straight legs between wooden stakes. The numbered rings show where extra stakes can bring those legs closer to the curve.

1. **Start with a guide road.** Stow Grade Sticks. Open **Ctrl+M > Game stakes > Edit**. Use your existing road or choose **Draw > New road**. Check **Colour**, click the start, corner and end, then choose **Finish**. Set the radius on the corner. Leave another colour empty, unlocked and available to you.
2. **Select the corner stake.** In the **Point** panel, scroll below **Radius**. Open **More tools**, then scroll farther to **Road tools**. If the button says **Hide tools**, the section is already open.

![Three red stakes define the bend. The Point panel shows the Hold Grade hint and Place Curve Stakes under Road tools.](images/curve_stakes_tools.jpg)

3. **Place once.** Choose **Place Curve Stakes** or press **Ctrl+Num5**. This immediately plants wooden stakes in a second colour. Dirt Town can autosave them. In the public 1.5.0.0 release the button is called **Curve sticks**.
4. **Read the legend.** Keep **[Guide]** for editing. Use **[Grading]** for Hold Grade. Here three Red stakes remain, four Blue stakes were planted and two rings were skipped. The total is seven stakes. Your colours and count will depend on the road.

![The result names Blue for Hold Grade and Red as the guide. Four new stakes follow the bend.](images/curve_stakes_result.jpg)

5. **Check the grid before driving.** Select the new colour in **Dirt Town**. Walk the bend and both ends. A ring within about 0.5 m (1.64 ft) of another stake can be skipped. If the grid cuts a corner or leaves a gap, use **Undo** once on the map before another edit. The new group disappears and the original road stays. Adjust the guide or spacing before trying again.

**The labels last for this session.** Editing the guide later does not move the planted stakes. [Hiding a colour](#hiding-a-colour) does not change which grid Hold Grade follows.

For manual placement, follow ring numbers in a second colour and [snap each stake with Num6](#staking-the-curve-ctrlnum5-and-num6). In **S&D points**, [track the fitted road](#sd-contour-tracking-ctrlt) directly. **Curve points** creates another S&D road and leaves wooden stakes alone.

#### How the game links a road's sticks (`GameRoadOrder`)

Dirt Town starts with the two farthest sticks and inserts the rest where they add the least distance. Check for shortcuts across a switchback. Add intermediate sticks or split the legs into different colours and [join them](#forks-and-junctions). **Manual path** changes the mod’s display. Game Hold Grade still follows the game order.

#### Loop roads (`Ctrl+Num7`)

**S&D points.** In **Edit**, select an unlocked road with at least three points. **Ctrl+Num7** closes it in project order. Press once more to reopen it. **Ctrl+Num1** swaps the selected point with the next, including across the closing link.

[![The last leg closes around the pad. Trace both edges through the closing bend before checking the grade in Profile.](images/road_loop.jpg)](media/loop.mp4)

To reopen a loop in **S&D points**, select the road in **Edit** and click **Open loop** on the bottom toolbar. Check where the two ends land before extending the road.

![R12 closes around pad P11. Follow the left edge past R12.1. The brown diamonds inside the yard mark interior points.](images/yard_loop.jpg)

![After Open loop, the left edge has a gap. R12.1 is the start and R12.7 is the end. The pad stays in place.](images/yard_open.jpg)

**Game stakes.** Turn off **Manual path** first. Game lines and Hold Grade can cut across a loop. Check the closing leg in **Check design** and **Profile** before grading.

- **Ctrl+Num7** closes the road in placement order, using the shortest route if it crosses itself. Press again on a loop to tidy its order, or twice within four seconds to reopen it.
- **Ctrl+Num1** swaps the selected stick with the next. Moving a stick preserves order. New sticks slot between neighbours. **Ctrl+Z** undoes changes.
- To ramp a stretch, mark **From** and **To** without crossing the seam from last to first. **New road** can snap to the closing leg but cannot extend the loop.
- Host or solo only. Unlock the colour first. The order lives in `<save>_loops.txt`. Exports list each stick once.

#### Setting a bend's radius

| Key | What it does |
|---|---|
| **Ctrl+Num8** | Next larger radius |
| **Ctrl+Num2** | Next smaller radius |

The radius steps through a fixed list: **3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 50, 60, 80, 100, 150, 200 m**.

In **Edit**, select a bend and open **Properties > Point**. The buttons below **Radius** show how much one click will change it. The step gets smaller near the limit.

![This bend has a radius of 78.74 ft. One click adds or removes 3.28 ft.](images/radius_step.jpg)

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

- **Ctrl+Num5 (Place Curve Stakes)** plants at ring heights in the first empty, unlocked game colour you can edit. Rings within about 0.5 m (1.64 ft) of any stake can be skipped, including the guide endpoints. Check the resulting grid and select the new colour for **Hold Grade**. **Ctrl+Z** removes the new stakes in one step. The binding is still named `place curve sticks`.
- **Num6 (snap to curve):** select a stick of *another* colour and press it. It jumps onto the **nearest ring of
  another colour's road curve within 30 m**, taking the ring's position and height. A ring shows as filled once a
  stick of another colour stands on it. Num6 does nothing while Ctrl is held (Ctrl+Num6 is the bake).

On the map, hold **Shift** while dragging a stick in **Edit** mode to snap it to the nearest ring within 3 m.

To put a pad stick or a road's end on the **edge** of a road instead of its centreline, use **Ctrl+Num4** (see
[Snap to a road edge](#snap-to-a-road-edge-ctrlnum4)).

#### Forks and junctions

For **S&D points**, follow [T fork or Via](#start-a-branch-at-a-trunk-point). For **Game stakes** in one colour use [Manual path and Connect](#connect-a-branch-in-the-same-colour). For a separate game colour, use a tangent join.

1. Place the branch’s first or last stick within 1 m of a straight stretch of the main road. Add at least one more branch stick.
2. Look for **PC tie** or **PT tie**. The curve takes the main road’s height and grade there and turns in the direction requiring the least steering.
3. Adjust the radius with **Ctrl+Num8** or **Ctrl+Num2**. If no tie appears, slide the endpoint away from bends and road ends so the curve fits.

Each game colour can hold 256 sticks.

### Choose a transition

Enable **Settings > Roads & Curves > Road curves**. Start with **Auto**, then check the road in **Profile**.

| Problem | What to change | How to check |
|---|---|---|
| The road crests sharply or bottoms out | Select the middle point and adjust [Grade break](#smooth-a-crest-or-dip). | Read the teal transition length and inspect the vertical curve in **Profile**. |
| The road rolls sideways too fast | Turn on [Smooth bank entry](#runoff-how-the-bank-comes-in-and-out) and increase runoff. | **Bank Diagram** shows how fast the high edge rises. |
| A side road meets the through road abruptly | Fit a [T fork or Via](#start-a-branch-at-a-trunk-point). | Check which way traffic enters, then lengthen the fork if needed. |
| A road ends at the wrong yard height | Select a road point and choose [Join](#join-a-road-to-a-pad) in Properties. | Check the approach in **Profile** and the cut/fill at the pad edge. |

**Example.** A road climbs at 5%, then descends at 5%. Select the crest and enter `40` in **Vertical R (m)**. The 10-point grade change gives a 4 m transition if space permits. To keep a turn level through the same crest, set its **Bank** to `0`.

### Banked curves (superelevation)

Bank raises the outside edge and lowers the inside. Select a fitted bend on the map. Open **Properties > Transitions > Banking**. For a 6% bank, enter `6` in **BANK %** and press **Enter**. In degrees, the same bank is about 3.43°. The limit is 45° or 100%. Buttons, wheel and shortcuts still move in half-degree steps. Close **Banking** to keep the angle in view while hiding the controls. Check the high-side arrow and the slip’s **CROSS** reading before digging.

**On foot**, stow Grade Sticks, aim at the bend and hold **R**. Hover over **Bank** and scroll. Check the point number below the wheel. Each step changes the angle by 0.5° immediately.

![Check the target before scrolling. Bank is set to 1.5° on R02 point 2.](images/bank_wheel.jpg)

#### Where a bend's bank comes from

The slip shows **set** for a manual or imported angle, **auto** for an angle calculated from speed and radius, or **default** when neither applies. A manual value takes priority.

#### Per-bend bank keys

| Key | What it does |
|---|---|
| **Ctrl+Num9** | Increase bank by 0.5° up to 45° |
| **Ctrl+Num3** | Decrease bank by 0.5°. Press again at 0° to restore Auto or the default. |

A manual **0°** keeps the bend level, or at the crown on a [crowned road](#set-road-and-leg-widths). Release **Shift** before using these keys and check the slip after each press. If the controls are missing, select a bend with a fitted curve (green or orange).

#### Auto bank from a design speed

Choose a **Design speed** above zero in **Banking**. Tighter bends get more bank, up to **Max auto bank**. If the slip warns **R below min**, increase the radius or lower the speed. The calculation uses approximate friction values for gameplay.

#### Runoff: how the bank comes in and out

1. Select a banked bend. Open **Properties > Transitions > Banking**. Turn **Smooth bank entry** on. With it off, the road tips abruptly at the curve.
2. In **Banking**, set **Bank runoff**. Use `0` for the automatic distance based on width, bank and speed. A positive value sets a minimum. Increase it if the vehicle rolls too quickly.
3. Set **Runoff on tangent**. With 20 m of runoff and a share of `1`, the road starts tilting 20 m before **PC** (curve start). With `0.67`, it starts about 13 m before PC and reaches full bank 7 m into the turn.
4. Check **Bank Diagram**. If the curve ends before the road reaches full bank, move more of the transition onto the straight or give the bend more room.

#### Curves close together: reverse vs compound

Close bends share a transition. On an S-bend the high side changes, so the diagram crosses level. On two turns in the same direction the road can stay banked between curves.

#### What you see in the world (Ctrl+F3)

The ribbon samples live ground in strips about 1 m wide, up to 12 across the road. After a pass the graded lane can turn green while the shoulders stay red. The tint and crossbars every 3 m show red for cut, blue for fill, green within 3 cm and grey without a reading. The arrow points to the high side. In **Focus**, select the road to see **level** and **full bank**. If the ribbon is hidden, change detail with **Ctrl+F2**.

#### What you see on the map (Ctrl+M)

Enable **Curves** to see edge shading and the high-side arrow. Turn off **Layers > Lines** to hide the straight links between points and see the curve and grades alone. Points and labels stay. **Bank Diagram** plots the left edge in blue and the right in red, looking ahead from the first point. Positive means above the centreline. Yellow spans run from PC to PT. The dashed lines mark the transitions.

![The Bank Diagram traces three bends on R01. Follow the red edge up through each yellow band and back towards level.](images/loop_bank.jpg)

#### What you see on the survey slip

Expand **More point info**. **BEND** gives turn angle and radius. **BANK** gives the selected bend’s target and the rise at the outside edge. **CROSS** gives the actual slope and high side where you stand. Through a transition it can differ from the target.

#### Where banks are stored

Moving a stick keeps its bank. Replacing it loses the override. Game stakes use [per-save files](#per-save-files). Project and share files keep cross-slope percentages for compatibility. No conversion is needed when entering an angle on the map.

### Copy between game stakes and S&D points

**Game stakes to S&D points.** Open **Ctrl+M > Game stakes > Edit**. Choose what to copy, then confirm within 10 seconds.

- **Whole colours.** Open **Bake > Convert to S&D** or **File > Import**. Under **Game stakes to S&D points**, check the highlighted colours. Click a colour to include or exclude it. Choose **Copy to S&D**, then **Confirm copy**.
- **One colour.** Right-click its row in the map legend and choose **Copy to S&D**. Only that colour starts selected. Check the count, then choose **Copy to S&D** and **Confirm copy**.
- **Selected stakes.** Click a stake and **Ctrl+click** the others. Choose **Bake > Copy selected stakes to S&D**, check the counts and choose **Confirm copy**. Include at least two stakes on each road or manual path and three forming a triangle on each pad. The new road connects the chosen stakes in road order, skipping any you left out. A partial loop becomes an open road. Leave out unlinked stakes.

Each colour becomes an editable road or pad, with separate roads for manual paths. The copy keeps heights, bend radius, bank, grade settings and names from the legend. The wooden stakes stay in place. **Ctrl+F6** switches to S&D points. One **Undo** there removes the whole copy.

**Multiplayer.** Hosts and guests can copy live game stakes to their own project. Turn off **Auto sync** and close any snapshot to return to local editing. If you share your project, first switch to **S&D points > Multiplayer** and untick **Share my project this session**. Sharing it again includes the new elements. Copying sends no stake requests to the host.

**S&D points to game stakes.** In solo play, open **Game stakes > Edit > File > Import**. Under **S&D points to game stakes**, click up to 8 roads or pads. The game has 8 stake colours, so each chosen element gets its own colour. S&D picks an empty unlocked colour first. Use the colour list beside an element to change it. A colour that already has stakes says **replaces** and loses those stakes. Choose **Plant in game** to preview the stake count, conversion warnings and colours being replaced. Review these and choose **Confirm plant** within 30 seconds. Changing a destination stake after preview requires a new preview, even if the count stays the same. If the check fails, the panel explains what to fix and leaves your stakes unchanged. One **Ctrl+Z** in Game stakes restores the previous stakes.

- Each colour holds up to 256 stakes, at least 0.5 m apart. S&D refuses the whole copy and names the point when a stake would be too close to another, including a stake in a colour you keep.
- A point shared by two chosen roads, such as a fork, is planted once. If points at the same position differ in height by more than 1 mm, the copy stops. Move one point or match their heights before trying again.
- Baked strips are sampled to edge pairs, plus a stake on the crown of a [crowned road](#set-road-and-leg-widths), as in [Bake to game stakes](#plant-a-project-pad-as-game-stakes). Pads need 3 to 256 points.
- Closed roads become loop roads. If Dirt Town would link a road's stakes in a different order, the copy keeps the S&D order as a manual road path. Game Hold Grade still follows the game's own order.
- A road's crown and leg crossfall are lost, because the copy plants its points only. The preview starts with a warning for each road affected. To keep the shape, cancel and use **Bake > Bake roadway to game pad**.
- Fitted forks, pad transitions, per-leg widths, ramps and locks stay in S&D. The game stakes are a snapshot. Later S&D edits do not move them.

### Baking a banked road to pad sticks (`Ctrl+Num6`)

**How baking works.** S&D points and road curves are a plan that only S&D can read. A bake copies that shape into Dirt Town's own wooden stakes so the game can grade it.

1. **Preview.** Press **Ctrl+Num6**, release over **Bake road** on the wheel's Road tools page, or open **Bake** on the map. S&D shades the area and names the empty colour and stake count. Nothing is planted yet.
2. **Confirm bake.** S&D plants stakes along both road edges in that colour. The road you drew stays unchanged.
3. **Check, then grade.** Close the map, select the new colour in Dirt Town and compare its grade grid with the road before using **Hold Grade**.
4. **Redo after changes.** A bake does not follow later edits. In solo play, check the preview for a replacement colour and count. If you need to keep the old pad, lock its colour first. Guests should ask the host to check the pad first.

Choose **How baking works** in the **Bake** menu to see these steps in the game.

#### Plant a project pad as game stakes

Baking copies a road or pad into an empty game colour. Dirt Town can autosave the wooden stakes. Anyone on the site can use **Hold Grade** on the new pad, even without S&D.

**Start with the design.** Open **S&D points** and leave one game colour empty and unlocked. For a road, turn on **Road curves**. If the road is closed, choose **Open loop**. Bake before joining it to another road or pad, or detach the fork or pad transition first.

**Choose the road.** Select a point on the map and open **Bake**, or right-click the road in **Elements**. Choose **Bake roadway to game pad** in either menu. For a pad, use **Bake > Bake design pad to game pad**.

![In View, right-click R02 in Elements and choose Bake roadway to game pad to see the preview.](images/bake_elements.jpg)

**Bake**, **Elements** and the road’s right-click menu use the same whole-road preview. It usually fits in one colour. When one pad would bridge separate legs, the preview can split the road across spare colours. Read the colour list before confirming. **Auto subdivide** in **Bake** fits a whole road or selected section across as many spare colours as needed. **Draw > New pad** authors a pad in the current source. **Bake > Create S&D surface strip** keeps a read-only copy of a road surface in the project.

**Read the preview.** Check the road or pad name, destination colour and stake count. The shaded triangles estimate where Dirt Town will grade. Orange marks extra ground the game may also grade inside a bend. This is advice, so you can still confirm. Compare the extra area with the total in the message. If the pad cuts across ground you want to leave alone, choose **Cancel** and try a shorter section. Cancelling keeps the current source and plants nothing.

![R02 would plant 38 Red stakes. The orange wedge cuts across the inside of the bend. Cancel and try a shorter section if you need to keep that ground clear.](images/bake_inside.jpg)

**Check the full pad.** On a different bend below, the preview calls for 42 stakes. If **Pad max edge** hides triangles in S&D, set it to **0** to see the whole pad. Hold Grade uses the full game pad even when S&D hides part of it.

![R02 previews 42 Red stakes. With Pad max edge at 9.84 ft (3 m), S&D shows only 3 of 60 triangles. Hold Grade uses all 60.](images/bake_coverage_notice.png)

![The orange area inside this bend accounts for 2,553.8 of the 6,248.9 square feet the game may grade.](images/bake_orange_bend.png)

**Check a notch before baking.** On a pad, look for shading across any opening you need to keep clear. If the game would grade across it, choose **Cancel**.

![The preview for P03 warns that the game may grade across the notch. All six stakes fit in Red.](images/notch_warning.png)

![In the preview, a shaded triangle bridges the corner between points 3 and 5.](images/notch_game_preview.png)

![After Cancel, the outline still turns at point 4. The notch is clear.](images/notch_after_cancel.png)

**Plant and check.** Choose **Switch to Edit** from a **View** preview. This keeps the preview open. Choose **Confirm bake** separately to plant. S&D stops tracking, switches to **Game stakes** and plants the pad. Compare the count with the preview. **Ctrl+Z** in Game stakes undoes the whole planting in one step.

![On the 42-stake bend, Switch to Edit revealed these two choices. Cancel left the road unchanged.](images/bake_confirm.png)

**Check the result.** Read the planting notice for the colour, stake count and Undo shortcut. Check both rows along the road edges. If the pad crosses ground you meant to leave alone, undo it before making another edit.

![Back on the 38-stake bend, Game stakes shows both Red rows. The notice confirms the count and gives the Undo shortcut.](images/bake_result.jpg)

**Walk the bend.** Close the map and compare the game grade grid with the intended road before using **Hold Grade**. These views show the same spot. Use the orange truck as a landmark.

![Before baking, the blue S&D road bends past the orange truck.](images/bake_before.jpg)

![After baking, red-topped stakes mark the edges. Check where the game grid crosses the grass inside the bend.](images/bake_after.jpg)

**Bake a section.** Select the first point and Ctrl+click the last on the same open road. Choose **Bake > Bake roadway section**. The outermost selected points define the range in road order. It includes the intervening points and keeps the fitted widths, banking and grade. A selected bend ends the section halfway around its curve. If the edges fold, look for the red marks on the S&D map. Ease the bend, narrow the roadway or choose a shorter section.

**Continue a planted section.** Start at the last point you baked. For example, after points 1 through 4, return to **S&D points**, select point 4, Ctrl+click point 7 and choose **Bake > Bake roadway section**.

- **Check the circled row.** S&D tries to overlap the pads. Compare **Longer overlap** and **Shorter overlap** when both fit. Beside tightly spaced stakes, the row can move into the new section instead. Read the distance and check both grade grids for a gap before using **Hold Grade**.
- **Check both edges.** S&D can slide or skip new stakes to clear any game colour. This can cut across a bend by up to 0.3 m (1 ft). Your design and existing stakes stay put. If there’s no room, the preview marks the conflicts.
- **Cancel** leaves both layouts alone. After planting, use **Ctrl+Z** in **Game stakes** to undo the last section.

**Bake the same road again.** After editing a road, preview its bake again. If there is no room beside the road's own earlier bake, the preview says which colour it replaces and how many stakes that removes. Nothing changes until you confirm. The new bake uses an empty colour, so keep one free. One **Undo** in **Game stakes** brings the old stakes back. S&D replaces a colour only when the whole pad lies along the stretch you are baking. In multiplayer it leaves every planted stake alone. It never replaces a locked colour. Lock a colour to keep it.

**Try the suggested endpoints.** S&D checks that the rest of the requested road can also fit with the suggested section in place. Keep two colours free. If a bank changes too quickly, lower **Bank** at the named point and preview again.

![Selecting points 1 and 5 on this road gives a preview of 34 Red stakes.](images/bank_section_count.png)

![The shorter section fits. Check the orange area inside the bend before deciding whether to plant.](images/bank_section_preview.png)

**Split a long road across colours.** In **Game stakes** or **S&D points**, select one point on an open road and choose **Bake > Auto subdivide road**. To split just part of the road, select its two ends and choose **Bake > Auto subdivide section**. The preview lists each empty, unlocked colour in road order with its stake count. A short road can fit in one colour. If the whole selection cannot fit safely, nothing is planted. Try a shorter section or free another colour.

![This 266-stake preview uses Red for the first 256 and Blue for the last 10. Select each colour separately for Hold Grade.](images/bake_colour_counts.png)

**Bake a switchback.** Legs that run close together can confuse one game colour, even well below 256 stakes. **Bake roadway to game pad** and **Copy selected points to game stakes** then split the road by themselves, using as few empty, unlocked colours as they can and five at most. The preview lists the colours in road order. The road's own points keep their places. If too few colours are free, or the road needs more than five, the message gives both counts and nothing is planted. Free a colour or bake a shorter section. A road that fits one colour still uses one. A guest bake stays on one colour. Use **Auto subdivide road** there.

**Check adjoining sections.** Automatic sections overlap slightly so the game can use separate stakes at each join. Check the grid on both colours there, then select each colour in turn for **Hold Grade**. If planting stops partway through, avoid grading and use **Ctrl+Z** in Game stakes to remove the batch. One Undo also removes a completed batch.

**If the preview cannot fit**, check the eight game colours. Each section needs its own empty, unlocked colour. Each colour holds up to 256 stakes. The usual minimum spacing is 0.5 m. S&D fits short bank transitions within that spacing where it can and leaves the road unchanged.

**Find a spacing problem.** [See the half-metre rule and a worked example](#why-stakes-need-half-a-metre). Compare the gap with the minimum in the warning. Choose **Show on map** to find the marked pairs. The sample numbers identify proposed stakes along the edge. Use the road point numbers in the suggested section when you try again.

![On this whole-road preview, samples 22 and 23 are 1.287 ft apart. The minimum is 1.64 ft.](images/spacing_warning.png)

![Show on map marks the two rejected samples with red circles on the blue edge beside the bend.](images/spacing_locator.png)

**After an edit**, the wooden stakes still show the old design. The bake is a snapshot. Return to **S&D points** with **Ctrl+F6** to continue designing.

**Keep a strip in S&D.** Use **Bake > Create S&D surface strip** to create a read-only pad in **Elements**. To plant it later, use **Bake design pad to game pad** on the strip, or switch to **Game stakes** and plant it with [Copy between game stakes and S&D points](#copy-between-game-stakes-and-sd-points). No external file is needed.

For a road already drawn in **Game stakes**, **Ctrl+Num6** opens the same preview.

#### Before you bake

- In solo play or as host, use **Game stakes** and enable **Road curves**. Guests should follow the [guest bake steps](#guest-experience).
- Finish the widths, radii and bank settings. Leave one unlocked colour empty.

#### Bake selected points

Select points from one S&D element and choose **Bake > Copy selected points to game stakes**. The preview lists the selected point numbers, destination colour, stake count and native road or pad mode. Keep the preview open while S&D checks the available game colours. Confirm to switch to Game stakes and plant in the empty colour. One Game stakes Undo removes the planted group. S&D keeps the source points.

- Select at least two consecutive road points. A gap or a whole closed loop is refused. If the game would link the points out of order, as on a tight switchback, the copy uses several colours. Each cut adds two stakes on a straight leg, so the colours overlap there. The game uses straight links at the selected heights rounded to its 2 cm steps.
- Select every pad boundary point. Interior points are optional. The game forms its own surface from the chosen points. A notched outline needs the whole-pad preview so you can review the extra coverage.
- A mixed-element selection can still move, even when its elements share a colour. Unlock an element before baking its points. To bake a read-only strip, use the whole-pad action. To change its height, edit its source road and bake a new strip.

#### Bake a Game stakes road

1. Select a road with at least three sticks. Choose **Bake > Bake roadway to game pad** or select the ends and use **Bake roadway section**. Review the coverage. Choose **Confirm bake** in **Edit**. You can also choose **Switch to Edit** in a **View** preview. **Cancel** leaves the stakes unchanged. **Ctrl+Num6** opens the preview for the whole road and never plants by itself.
2. Select that colour for Hold Grade. Compare the grid, contours and slip heights, especially at crests, dips and any skipped pairs.
3. To redo a fresh bake, press **Ctrl+Z** once, adjust the road and bake again.

**Set the bank before baking.** If you bake Blue into Green and then change Blue, Green keeps its old heights. During the same site session, S&D warns the host or solo player and names both colours on the survey slip. This also applies to a section when its source road changes. Restoring the road or removing the old pad clears the reminder.

To keep your changes, check the old pad colour before clearing it, then bake the edited road again. Compare the new pad's grid before using Hold Grade. After reloading a site, check the grid yourself because S&D no longer knows which road produced the pad.

#### What it builds

Each pair spans the local roadway width. Heights follow the bank and round to 2 cm. Extra pairs cover bends, grade changes and runoff. A junction stops at its tie to the main road.

#### When it refuses (nothing is planted)

| Message says | Why | Fix |
|---|---|---|
| `road width too small…` | The width is under 1.1 m somewhere along the bake | Widen that segment |
| `a curve of R x is too tight for a 6 m road` | A radius under half the width + 1 m | Raise that bend's radius |
| `needs N sticks, a colour holds 256` | Too many stick pairs | Narrower road, larger radii, fewer curves, longer runoff, or bake part of the road |
| `too short to bake` | Under 2 stations | Lengthen the road |
| `the pad's outline would not be one loop` | Legs too close (hairpins) | Bake the curves one by one, or give the legs more room |
| `N triangle(s) would reach across to another part of the road` | The game's pad would bridge two legs | Same as above |
| `N triangle(s) off the design` | The predicted height at the centre of a road triangle differs from the design by more than 2 cm | Smooth the grade change or bake a shorter section |

#### Tips and limits

Pairs within 0.5 m of another stick can be skipped. A game pad can extend past its stakes, so check the ends. If the original road remains, choose the baked colour explicitly instead of **Nearest**.

## How-to examples

Try one task at a time on a new solo site. Each example names the layout it uses. Point numbers and heights vary between jobs. For help with a control, see [Menus](#menus) or [Design tools](#design-tools).

| Goal | Start here |
|---|---|
| Learn on foot | [Place two points with the wheel](#quick-start-with-the-radial-menu) · [Find a wooden stake](#find-a-stake-and-check-the-ground-between-stakes) |
| Build a pad | [First level pad](#your-first-level-pad) · [Freeform pad](#build-a-rectangular-or-freeform-pad) · [Level one edge](#level-just-one-edge-of-a-pad) |
| Lay out roads | [Set a grade](#draw-a-road-and-control-its-grade) · [Vary the width](#set-road-and-leg-widths) · [Check a turn](#check-a-turn-before-widening-the-road) |
| Connect a site | [Road and yard](#plan-a-solo-road-and-yard-in-sd-points) · [Join an entrance](#join-a-road-to-a-pad) · [Four pads](#connect-four-pads) · [Branches](#branches-and-junctions) |
| Check the work | [Fix a join](#fix-a-missed-join) · [Ease a slope](#ease-a-steep-leg) · [Smooth a crest](#smooth-a-crest-or-dip) · [Measure progress](#check-what-is-left-after-a-pass) |

### Quick start with the radial menu

For this short road, switch to a separate solo layout. Stow **Grade Sticks** and select **S&D points** on the map. Get out of the machine and close the map.

1. **Start.** Hold **R**, point to **Place** and release. Click **New** on the second wheel.
2. **Extend.** Walk a few metres, repeat **Place** and click the road you just created. Press **Ctrl+F3** if the road is hidden.
3. **Raise a point.** Look back. Tap **R** on the gold ring. Hold **R**, hover over **Height**, check the point ID and scroll up one notch. Release and press **Ctrl+Z** to undo.
4. **Adjust the approach.** Hold **R** over a road point. Scroll in the centre for [Road tools](#adjust-one-leg-on-foot), then hover over **Leg width** and check the other end before scrolling.

Return to the centre and release to cancel **before** scrolling over a setting. Scroll edits apply immediately. **Ctrl+End** shows your keys. Press **F1** in the map for map controls.

### Pads and roads with Game stakes

Open the map (**Ctrl+M**) and check **Design source**. The steps below use **Game stakes** and plant wooden stakes when you finish. In multiplayer the host does the drawing. For a separate solo layout, [draw a project road and pad](#plan-a-solo-road-and-yard-in-sd-points) in **S&D points**.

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

Use **Parallel** to align the next edge with a road leg. Read the pad height beside the pointer while drawing.

**Ctrl+D** cancels the drawing, then leaves the tool on a second press. A right-click on the map does both at once, as in most CAD software. Once planted, the whole drawing is one undo step (**Ctrl+Z**).

#### Check a level pad before digging

Before planting, compare **Corner H** with **ground** at the pointer. The **CUT** or **FILL** beside the pointer applies to that proposed corner. The range for the whole pad can include deeper cuts or fills elsewhere.

Click the planted corner furthest downhill. Compare **HEIGHT** with **GROUND** to see how much fill it needs. Then check the uphill corner for cut. A level pad can need both. If the earthwork is too deep, undo the pad and start at a different height.

![Green corner G4 needs 0.96 m of fill to bring the ground from 7.68 m up to the 8.64 m mark.](images/pad_corner_fill.png)

#### Level just one edge of a pad

Click the corner to keep and **Ctrl+click** its neighbour. **Level to first** matches both to the original corner. **Level to mean** puts corners at 20.00 and 20.40 m at 20.20 m each. **Level colour** affects the whole colour.

#### Draw a road and control its grade

1. Choose **EDIT > DRAW v > NEW ROAD**. Read **Colour** before clicking the map. **Auto** picks an empty colour. To extend an open road, cycle **Colour** to that road and look for **continuing**. Your first new leg starts at its last stick.
2. For a new road, click the start. Move the pointer to the next bend and pause. The dashed line shows the proposed leg. Read **L** for length, **B** for bearing, **H** for the next height and **grade** for the slope.
3. To set a grade, open **Precision**. Press **Level** for a flat leg. For a slope, right-click **Lock Grade**, enter −100 to +100 and press **Enter**. `-2.375` drops 2.375 m in 100 horizontal metres. Use **+** or **−** for half-point steps. Click the locked value to release it.
4. Click each bend in travel order. Press **Backspace** (or **Undo point**) to take back a point; a right-click cancels the whole drawing and leaves the tool. After the last click press **Enter** or choose **Finish**. Select the road and open **PROFILE** to check the grades.

**On grade** means the proposed end is at ground height. The leg can still be steep. For example, a drop of 0.96 m over 9.51 m gives a grade of about −10.1%. Move the end farther out at the same height to reduce the slope.

**Game stakes with automatic links.** Solid lines show the connections you will get if you finish now. Dashed lines show the links the next click would add. On a tight turn or a road that doubles back, the game can reconnect earlier sticks. Watch for the **Auto links** warning and check the solid lines before finishing. Length, bearing and grade locks still measure from the last point in your drawing.

After **Reverse**, move the pointer back onto the map to preview the next leg from the new end. Check the length, grade and bearing before locking them. If a lock asks you to point at the map, wait for the preview to update and try again.

After drawing, [select consecutive points to apply a grade](#selecting-and-editing-several-sticks). Game heights round to 2 cm steps.

**Split or branch.** In **EDIT**, right-click the line between two sticks on an unlocked open road. Zoom in if the stick menu opens. The menu shows the empty colour the new road will use.

- **Split road** moves the higher-numbered side to a free colour. Each side needs at least two sticks. Heights, bend settings and surviving leg widths follow the split. Check automatic links, Manual path, widths and ramp marks if refused.
- **Start branch here** starts a **NEW ROAD** draft at the height interpolated between those sticks. Leave enough room from other sticks. Click the next point and **Finish**, or right-click to cancel. The original road stays intact.

Each completed edit takes one **Ctrl+Z** to undo.

#### Set road and leg widths

In **S&D points** or **Game stakes**, you can narrow an 8 m haul road to 5 m at the yard entrance. Enter the **full width** of each stretch. A leg is the stretch between two neighbouring points or sticks.

1. Select one stick on the road. In **Properties**, open **Road** and type `8` in **WHOLE ROAD WIDTH (m)** and press **Enter**. This also sets the width for future extensions.
2. Right-click the road just before the yard and choose **Set width...**, or select the stick and open **Segment**. Check the point numbers and distances under the tabs. In **WIDTH TO #** enter `5` and press **Enter**. The edges taper into the narrower stretch. The button for the other leg shows it still reads 8 m. **Use road width** removes a leg's own width and sides.
3. In **Road**, **Varies** now means the legs have different widths. **New legs** tells you what the next extension will use. To make every leg 6 m, type `6` over **Varies**. One **Ctrl+Z** restores the mixed widths. **Ctrl+Y** reapplies 6 m.

[![The leg towards R4 narrows while the approach from R2 stays at 8 m.](media/width.jpg)](media/width.mp4)

![At R3, Width to #2 reads 8 m and Width to #4 reads 5 m. The edges taper at the bend. New legs still start at 8 m.](images/road_leg_width.jpg)

**Widen one side.** Under each **WIDTH TO #**, type a new **LEFT** or **RIGHT** width and press **Enter**. Left and right are as you look ahead from the road's first point. For a passing bay on a 6 m road, set **RIGHT** to `8` on one leg. The right edge moves out while the points and left edge stay put. Changing the full width later moves both edges by the same amount. **WHOLE ROAD WIDTH** makes both sides equal again.

[![On the stretch from point 5 to 6, 10 ft left and 20 ft right make a 30 ft road. The blue peak stays on the survey line.](media/start-sides.jpg)](media/start-sides.gif)

#### Save and reuse a road

In Edit, select a road and choose **File > Saved roads**. Name it and choose **Save road**. The site keeps up to 64 finished designs across saves, including widths, bank, crown and crossfall. Saving in Rough leaves your working road in Rough. Junctions to other elements detach. Save a single connected road per Game stakes colour.

Use **Find** for a live road. For a changed road, **Restore copy** keeps both versions. **Update saved** is available only for a matching alignment in its original save and point source. Check the named target, then confirm within four seconds. Its saved name stays unless you edit it. An exact match takes priority. If several versions tie, use **Save road** with a new name. Check the destination and terrain notes, then confirm within 15 seconds. Restore into a free S&D slot or an empty unlocked Game stakes colour. Use S&D points for crown or crossfall, then bake to a game pad for Hold Grade. Game stakes round heights to 2 cm and keep their existing colour names. Guests cannot restore. **Undo** removes a restored copy. Removing a shelf entry leaves the working road alone.

**Recently cleared** can recover up to 12 roads cleared through S&D. Save important designs before clearing. Clearing with the game's own tool bypasses this list.

#### Rough and Finished

Select an S&D road point in Edit and open **Properties > Road**. **Finished** is the default. Use **Rough** for an initial pass with a straight blade. It keeps the grade, bank and one-way fall. At every station the plane rises just enough to clear the finished road at both edges and the centre. Between two close bends it rolls straight from one bank to the next, as the finished road does. On a centred 8 m road with a 3% crown, Rough runs at centre height, 12 cm above both edges. In World, Finished slopes down to both edges and Rough is flat across, so the cut and fill colours near the edges can change. A Rough road also carries a **ROUGH** tag on the map and in World. World shows it for the selected road in the focus view, and for every road in the everything, points only and road only views. The rest of the plan view looks the same. Without a crown the two stages match, and the Road tab says so. Changing stage leaves the authored road intact. Switch back to Finished to restore both lanes, or use Undo. Projects saved in Rough use format 15.

Check the cross-section, tracking stage and Passes before moving. At a junction, **ROAD STAGE** on the slip shows the road under the blade. Rescan after changing stages. Offsets and pass depth still apply. A negative offset can cut below the finish. For Hold Grade, use **Bake > Bake roadway to game pad** directly. Rough uses two edge stakes per station. The preview checks rounded marks and the triangles between them against the finished design. Where a triangle would cut it, S&D raises stakes by one 2 cm mark and tries closer stakes if that is not enough. A raised stake can sit up to 3 cm above rough grade. If the pad would still cut the finish, the preview refuses. On a climbing switchback the ground the game fills between the legs can cut into the next leg, so that is checked too. Try a shorter section or track the S&D road directly. Creating a detached S&D pad from Rough would lose the finished reference. Existing game pads stay as planted when the stage changes. Preview and bake again for the finish pass. Terrain resolution, blade position and vehicle movement can still affect the result.

#### Change the crossfall on one straight

In S&D points, select a road point in Edit. In **Properties > Segment**, choose the leg by its point numbers. Under **Crossfall** choose **Automatic** to follow the road, **Normal crown** to drain both sides at a chosen rate, **Level** for zero, or **Fall left** or **Fall right** for one plane. Directions follow the point order, whichever end you select. A new rate starts at the road crown or 2% if the road is level. Enter a positive rate up to 10° (about 17.6327%) and press Enter. For a centred 6 m leg, **Fall right** at 2% raises the left edge 6 cm and lowers the right edge 6 cm. Unequal widths change the two heights in proportion. The survey line stays put.

A straight needs only two points. Adjacent choices blend over up to 5 m inside each edited leg. Short legs shorten the blend. Fitted curves and their runoff take priority. If they leave no room, the leg keeps its banking, **Properties** says so and **Check design** lists it. Inspect the profile cross-section before baking. Enable Road curves for baking. Use Automatic to remove an override or Undo to go back. Keep a backup for older builds. Crossfall overrides need project format 14 or later.

#### Crown a road

**Choose crown and bank units.** Open **Map > Settings > Units & HUD > Crown & bank units**. **Degrees** is the default. Choose **Percent** to enter the rise or fall per 100 horizontal units. The choice applies to every save, including **Default bank** and **Max auto bank** under **Banking**. Changing units keeps the original slopes and adds no Undo step. Grades and runoff distances keep their own units.

A crowned road is highest along the survey line so water drains to both sides. In **S&D points** with **Road curves** on, select a point and open **Properties > Road**.

1. Check the unit beside **Crown**. In the clip, enter `2` in **Crown °** and press **Enter**. That sets a 2° slope (about 3.49%) along the whole road. The points keep their heights.
2. Read the drop at each edge. The diagram exaggerates the slope. To check another station, open the [cross-section](#road-profile) in **Profile**.
3. Enter `0` to return to a level road. Crown starts off and goes up to 10° (about 17.6327%).

**Working in percent?** A 2% crown is about 1.15°. On a centred 6 m road, each edge sits 6 cm below the line.

[![With a 2° crown, both edges here are 6.2 in below the survey line. The Road tab applies the crown to all six segments.](media/start-crown.jpg)](media/start-crown.gif)

Bends still bank as one plane. Before the bend, the outside lane rolls up from the crown to level and on to the full bank. The inside lane keeps the crown until the bank is steeper. A bend set to **0°** keeps the crown all the way round, which suits gentle bends. **Check design** flags the tight ones. S-bends with little room between them roll straight from one bank to the other.

While tracking with the blade across the crown, S&D holds it just high enough to leave the crown uncut. The rest of that pass sits slightly high. Blade warnings and the return from Hold Grade allow for that height. Keep the blade in one lane at a time to finish each side.

Both roads need the same crown and stage before **Connect** can join them end to end. A single point takes both from the road it joins. **Curve points** copies the crown, and the crossfall of its straight legs, to the new road.

Baking a crowned road plants three stakes at each station: both edges and the crown. A colour then holds up to 85 stations instead of 128, so a long road needs **Auto subdivide** sooner. Each lane must be at least as wide as the game's stake spacing, usually 0.5 m.

S&D [volume estimates](#volumes-ctrlb) follow the road and leg widths. For Game stakes, check the separate `road half width` setting. It defaults to 4 m on each side of the centreline. **In the development build**, if widths differ, Quantities, the earthwork report and the Game stakes bake preview show both. For example, an 8 m measurement strip can include ground beyond a 6 m road. A range means the drawing uses more than one width.

The **−** and **+** buttons and the width wheel step by 0.5 m in metric or 1 ft in standard units. Start at 20 ft and press **+** ten times for 30 ft. The minimum is 0.01 m. Below 1 m you'll see a warning. Anything over 25 m is limited to 25 m. [Check the turn with your design vehicle](#check-a-turn-before-widening-the-road) before digging.

In **S&D points**, choose the wider leg in **Properties > Segment** and enter a **Taper** distance below the left and right widths. For a transition from 20 to 30 ft over 40 ft, enter **40** on the downstream leg in standard units. A positive value starts at the leg’s first point in road order. A negative value starts at its other end. The taper fits within the leg and leaves room for the next width change. Enter **0** to return to the usual 2 m ease on each side of the join. Setting a whole-road width clears custom tapers. Use **Bake** to carry the shaped roadway into game stakes.

![In S&D points, Segment shows Left 9.84 ft, Right 20 ft and Taper 30 for the leg from #4 to #5. On the map, the right edge moves out gradually from the bend at #4 while the left edge stays parallel to the road.](images/road_leg_taper.jpg)

An S&D project with a custom taper saves as project format 16. Older S&D versions cannot open it. Keep a copy of a project before adding tapers if you still use an older version.

#### Check a turn before widening the road

1. Turn on **Road curves** in **Settings > Roads & Curves**. Leave **EDIT** off. Open **LAYERS v**, turn on **Vehicle** and click the button beside it to pick the machine you plan to drive.
2. Move the cursor along the approach. Shift+right-click to pin the footprint at the tightest spot. Use **Ctrl+wheel** to see where the corners swing, then **Ctrl+right-click** to restore road alignment.
3. Select the bend stick. For a red **R min** warning, try a larger bend radius. For a **widen** message, check the inside edge for rear-wheel clearance. The dashed circle shows the space for turning round.
4. **Shift+right-click** again to release the pin. Check the exit too. If the bend is too tight, switch to **Edit**, select the bend and press the **+** button under **Radius**. It shows how much the radius will change. Return to **View** to check again.

**Experimental trailer turns.** Open **Layers > Vehicles...** and choose a **Vehicle** and **Trailer** there. The vehicle is the same [design vehicle](#design-vehicle-and-grades) the footprint and bend warnings use. The lists hold the stock vehicles and the mods installed and switched on for your own game. In multiplayer each player sees their own list. After adding or removing a mod, restart and press **Rescan**. Move the pointer along the road. The blue band shows the space the bodies sweep through. Watch the orange tyre tracks on the inside of the bend. The red bend rings check the vehicle alone, without its trailer.

[![A haul truck towing the forward station exceeds its steering limit at 5 m. At a 12 m radius the warning clears and the trailer tracks inside the turn.](media/start-turn.jpg)](media/start-turn.gif)

**Read the warning first.** If the path says **unreliable**, ease the bend before judging clearance. Here the road stayed 6 m wide. The preview estimates a slow forward turn on level ground. Leave extra room and try the route before digging.

### Plan a solo road and yard in S&D points

Stow Grade Sticks. Press **Ctrl+M** and choose **S&D points**. Use a solo test site for this exercise. See [sharing in multiplayer](#share-sd-points) before joining friends.

1. **Draw a yard.** Choose **Edit > Draw > New pad**, a new element, **2 corners** and **Level**. Click the corner that sets the height, then the opposite corner.
2. **Draw the approach.** Choose **New road** and a new element. Click two or three points in order, ending just inside the pad. Press **Enter**.
3. **Fit the entrance.** With **Road curves** on, select any road or pad point. Choose [Join](#join-a-road-to-a-pad) in **Properties** and check **Profile**.
4. **Check the work.** Turn on **Layers > Cut / fill**. Red means cut, blue means fill. Close the map, walk onto the pad and read **HERE**. **Ctrl+B** measures quantities.
5. Press **Ctrl+F6** to see your original stakes. Press again to return to the project.

[![Here the road came first. With Pad Rot at 15°, the yard lines up with the approach. The first corner fixes the height at 4.71 m. Move the opposite corner to compare cut and fill, then click to place P05.](media/yard.jpg)](media/yard.mp4)

#### Join a road to a pad

[![Drag R04.1 from the red ring to the green edge of P05. The road edges follow when you release. Next, use Join in Properties to fit the grade.](media/approach.jpg)](media/approach.mp4)

1. In **S&D points**, turn on **Road curves**. Place either end of an open road on or inside a hand-drawn pad. The heights can differ.
2. Select any point on the road or pad. **Properties** shows each entrance and its **Auto** length from the pad edge. Choose **Join R01 #4 to P02** to connect point 4 of R01 to P02. Repeat for each approach you want.
3. On the pad, choose **Select R01 (joined)** to work on that road. Check **Profile** and **Cut/fill**. Use **+5 m** for a gentler approach or **Auto** to refit it.

**Detach pad** restores the original road profile. Detach before extending the joined end, moving it off the pad or baking the road.

![The blue profile shows the approach to P02. On the map below, R01 ends inside the pad at 8.30 m. The separate South entrance comes in from the bottom.](images/sd_join_pad.jpg)

A road with a pad connection must be detached from the pad before joining other roads. A baked strip cannot receive a join. To track the approach and pad together, select the joined road and follow the [tracking steps](#sd-contour-tracking-ctrlt). Joining leaves game stakes untouched.

### Connect four pads

In **S&D points**, [draw each pad](#plan-a-solo-road-and-yard-in-sd-points) as a separate element. Use **Freeform** for clipped corners. Draw a new road for each link. End it inside a pad, turn on **Road curves** and use **Join** in [Properties](#join-a-road-to-a-pad) to fit the entrance.

![1. Place four pads. The two rectangular pads sit between the larger yards.](images/site_pads.jpg)

![2. Link the top three pads directly. Curve the return road through the lower pad.](images/site_roads.jpg)

![3. Extend both ends and turn on Cut/fill. The west pad needs a cut on the left and fill on the right.](images/site_balance.jpg)

### Branches and junctions

In **S&D points**, fit a T fork or a curved Via approach. In **Game stakes**, keep one colour with [Manual path](#connect-a-branch-in-the-same-colour) or use [a separate colour](#forks-and-junctions) for the branch.

#### Start a branch at a trunk point

In **S&D points**, right-click the exact road point or segment and choose **Continue from here**. The map marks the start, shows its height and previews the link to the cursor. Click to place the next point at the previewed ground height, or right-click to cancel. An open endpoint extends that end of the same road. An interior point or segment creates a fitted branch and preserves the through road. If a bend control point lies outside the road, the map marks the nearby fitted join and asks you to accept it by placing the next point. Undo restores the previous road and removes the branch in one step.

![Before fitting a fork, R02 starts at the middle point of R01 and drops 4 m over 45 m. The red ring marks the shared position.](images/sd_t_junction.jpg)

**Build a T-junction in S&D points.** Enable **Road curves**. Use two open roads. For wooden stakes, see [same-colour branches](#connect-a-branch-in-the-same-colour) or [different colours](#forks-and-junctions).

1. Draw through road **R01** and press **Enter**. Two points are enough.
2. Choose **Edit > Draw > New road** with **Snap** on. Start or finish the branch **R02** on a segment of R01, or Shift+click an existing interior point. Press **Enter** to finish. The drawing toolbar gives way to the edit controls.
3. In **Properties**, look for **Join R02**. You can select any point on either road to bring it back. A segment join inserts the missing point at the through road's height when you choose an approach. **Ctrl+Z** undoes the join and insertion together. Snapping by itself leaves the roads independent.
4. Choose **T fork** to go straight into the through road. Choose **Via** for a curved entry from the indicated neighbour. On a new segment join the buttons use the point numbers you see before insertion. The through road keeps its grade.
5. Select either road to adjust its junctions in **Properties** or **Edit > More**. Choose another approach directly, use **Auto** for the shortest fit, or adjust the transition length. **Detach fork** leaves the points in place. Each junction has its own controls.

![Edit > More shows a fitted T fork from R02 point 2 to R01 point 2. Auto gives a 12 m transition. Choose Via R01 1 or Via R01 3 to change the approach.](images/fork_menu.jpg)

**Which way should the bend run?** At this junction, the branch is R01 and the through road is R13. In **Edit > More**, choose the neighbour on the side traffic will approach from. Each **Via** choice changes the curve immediately.

![Via R13 3 brings the turn in from the top of the map. The yellow markers trace a 178.8 ft transition.](images/fork_via_3.jpg)

![Via R13 5 brings the turn in from below. The same junction now has a 60.7 ft transition.](images/fork_via_5.jpg)

**Already drew the branch?** In **Edit**, turn **Place point** off. Drag its end onto the through road, or Shift+drag until **SNAP point** appears over an interior point. Check the road codes in Properties. If a choice is unavailable, read the reason below it. A steep or short approach may need a longer branch or a smaller height difference. Baking is a separate operation.

**Multiple junctions.** Several branches can meet a through road. A branch can also carry branches of its own, and both its ends can join other roads if the transitions fit without overlapping. Each branch end can join once. Multiple junctions on one road require project version 7 or later. The mod backs up the earlier file on upgrade.

![The Midpoint prompt names R01 and shows the proposed height of 7.56 m. The ground is 7.78 m, so the cut is 0.22 m.](images/sd_midpoint.jpg)

#### Connect a branch in the same colour

In **Game stakes**, use **Manual path** to keep a switchback in order or join a side road without using another colour. Manual path and Connect change the links in the S&D map and world overlay. Dirt Town's grade grid and Hold Grade use the native road order. Start in **EDIT** on an unlocked road.

1. **Keep the current links.** Select a road stick and click **Manual path** below the map. Look for **[M]** in **COLOURS**. Drag a stick past a neighbour and check that the same two sticks still connect to it. Undo the move if you were just checking.
2. **Make a separate branch.** If you already have one, skip this step. Otherwise right-click a straight segment and choose **Start same-colour branch here**. This plants a starting stick. Choose that colour under **Add to**, left-click nearby to extend the branch and press **Ctrl+D** to finish placing sticks. To separate an existing stretch, right-click the unwanted leg and choose **Break link here (same colour)** near the bottom of the menu.
3. **Join the roads.** Select the branch end, click **Connect** and click an interior stick on the main road. Check that the main road continues through the junction. **Ctrl+D** cancels before the second click. **Ctrl+Z** undoes a completed connection.

![The branch runs from B2 towards B2.1 while the main road continues to B3. Click the stick marker at B2 to connect.](images/road_connect.jpg)

**Which stick you click matters.** Two ends of separate paths join into one road. Connecting the two ends of one road with at least three sticks closes a loop. To make a T, use an end on one path and a middle stick on another.

**Unlink** detaches a stick and disables its automatic snapping. **Relink** allows snapping again. Use **Connect** and click the neighbour’s stick marker. The number beside the marker shows road order. Clicking **Manual path** again resets the entire colour to game ordering, so check every branch before grading.

For a branch in a different colour, use **Start branch here** and see [Forks and junctions](#forks-and-junctions).

### Fix design problems

#### Fix a missed join

1. In **Game stakes**, open **Check design** and click a **Road ends near another road** finding. Zoom in on the two colours and identify the loose end.
2. Open **EDIT**. Drag the end towards the other road's centreline. At a bend, hold **Shift** within 3 m of a curve ring to snap to it. Keep at least 0.5 m from other sticks.
3. Run [Check design](#check-design) again. If **Join heights differ** appears, adjust the end stick's height to meet the other road at the join. Check the slope back to the previous stick as well.

#### Ease a steep leg

![Red road stick R4 sits on grade at 40.20 m but the 39.9 m leg to the previous stick reads -42.5% TOO STEEP](images/steep_leg.jpg)

1. In **Game stakes**, select the flagged stick. Here **GROUND** matches **HEIGHT** at R4, but **TO PREV** flags the stretch between R3 and R4. Check both ends before deciding which one to move.
2. Open **PROFILE** and find the steep blue segment. If R4 has to meet a yard at 40.20 m, leave it there. Select R3 and drag its marker towards R4's height, or use the height buttons for small changes.
3. Check the grades on **both** sides of R3. If the next leg is now too steep, undo the edit. With both ends fixed, lengthen the route in plan view or spread the rise over a longer stretch with [RAMP](#ramping-part-of-a-road-ramp).
4. Run **CHECK DESIGN** again and inspect the cut/fill tint. A gentler grade may require more excavation or fill.

#### Smooth a crest or dip

1. Enable **Road curves**. In **Roads & Curves**, start with **Grade radius** 30 m and **Max grade length** 6 m. Zero in either global setting turns smoothing off.
2. Select the point where the grade changes. In **Properties > Transitions**, open **Grade transition**. Under **Grade break**, choose **Auto** for the global settings. A bend shows **In** and **Out** in travel order.
3. For more gradual changes, enter a larger **Vertical R** (0–200 m) and press **Enter**. For a fixed distance, enter **Length** (0–30 m) instead. The last entry replaces the previous choice. A fixed length applies to both ends of a bend. Enter `0` for a sharp break.
4. Check the actual length in the panel. The maximum and the adjoining legs can shorten it. In **Profile**, the smoothed surface passes below a crest or above a dip. The point heights stay put.

![Grade transition settings with Grade radius at 30 m and Max grade length at 6 m. Hover over Grade radius for its range.](images/grade_transition.png)

### Check what is left after a pass

![HERE reads ON GRADE at the dozer, but the red strip still needs cutting farther along the road.](images/grade_pass.jpg)

1. Open the map and choose **Quantities**. If you see point counts without cut and fill totals, choose **Refresh quantities** and wait for the measurement to finish.
2. Read the site totals. In **Game stakes**, select a stick to check its colour separately. **Original** tells you what the job called for. **Remaining** tells you how much to cut and fill now. **Refresh quantities** keeps the original survey. To start over from today’s ground, [retake the completed survey](#manual-capture-with-ctrlf4) with **Ctrl+F4** twice within four seconds.
3. Set **Tolerance** to the finish you want. It starts at 3 cm. Each click adds 1 cm up to 50 cm, then wraps to 1 cm. With volumes on, changing it remeasures. With volumes off, use **Refresh quantities** to start.
4. Turn on **UNFINISHED**. Use **LAYERS v > Cut / fill > vs now** to find cut and fill outside tolerance. Check **HERE** before digging.
5. Read **Ground change beyond tolerance** before refreshing. After every pass, choose **Refresh quantities** even if the count is zero. Keep the same tolerance.

Refreshing updates Remaining and resets its timer. Original stays fixed unless the design changes. For a single stretch, see the [Earthwork report](#earthwork-report).

Compare three readings in **Quantities**.

- **Original footprint surveyed** shows survey coverage. At 0%, there is no original footprint data.
- **Ground change beyond tolerance** compares heights with the last Remaining measurement. Here, none of 512 samples rose or fell by more than 1.18 inches in 142 seconds.
- **Footprint complete** compares the measured ground with finished grade. Only 0.3% was on grade.

![No change beyond tolerance at 512 locations. The survey has 42 missing footprint readings.](images/ground_change.png)

S&D rechecks up to 512 fixed road and pad locations when the menu opens and about once a second while open. Zoom, pan and **Unfinished** keep the same locations. Side slopes are excluded. A narrow pass can fall between samples. **Samples unavailable for recheck** counts skipped locations. If all are missing, the menu says **No ground samples available for comparison**.

## Surveys and quantities

Check the [original ground](#ground-survey) before digging. Use [Volumes](#volumes-ctrlb) to estimate the job, then [refresh the remaining work](#check-what-is-left-after-a-pass) after each pass.

### Ground survey

Digging changes the ground. To measure the real size of a job, the mod keeps a snapshot of each site as it was before you started: `site_data\<site>_original_ground.dteg`.

#### Automatic capture

A few seconds after a site loads for the first time with the mod, it captures the **whole map** in the background at **0.5 m** spacing (coarser on a very big map). The slip shows **CAPTURING** with a progress bar, and you can keep playing.

- Loading the site again, or a later save, **does not replace** the snapshot.
- If you had already dug the site before installing the mod, "original" means the ground as it was when the mod first saw it.
- To change the spacing, set `survey spacing` (`0.25` to `10 m`). A site keeps the spacing of its first capture until you re-take it.

#### Manual capture with Ctrl+F4

| Situation | What Ctrl+F4 does |
|---|---|
| No snapshot, or only part of the map | Captures, keeping any readings already taken |
| Already captured | Press **twice within 4 seconds** to re-take from the current ground (after a map reset, say). The old file is kept as `.dteg.bak`. |
| A capture is running | Stops it. A stopped re-take keeps your earlier snapshot; a stopped first capture saves nothing. |

A press within 0.8 seconds of starting a re-take or stopping a capture is ignored, so a hurried double-tap does no harm.

If the game reports no map size, **Ctrl+F4** captures your design plus 20 m around it. With no design, it captures a square around you, and **Ctrl+PageUp** / **Ctrl+PageDown** set its half-width from 10 to 200 m.

#### Custom maps that change

The mod remembers which version of a map each snapshot came from. If the map file has changed, the old snapshot is **not used** and is not overwritten on its own. Press **Ctrl+F4** when prompted to capture again; the old file is kept as `.dteg.bak`.

### Volumes (Ctrl+B)

**Ctrl+B** measures the earth your pads and roads move, sampling every `0.5 m`. A progress bar shows while it works.

For example, 12 m³ of original cut and 8 m³ of original fill leaves 4 m³ **spare**. Reverse the amounts and you’re 4 m³ **short**.

**Planning a delivery?** Open **Ctrl+M > Quantities** and choose **Refresh quantities**. Read **Remaining** for the work left today. **Site original** describes the job before you started.

![Two roads and a pad still need 1,883 m³ of fill. Reusing all 237 m³ of cut leaves 1,646 m³ to bring in. The negative net shows the shortfall.](media/start-soil.jpg)

The survey slip shows **CUT LEFT**, **FILL LEFT** and **COMPLETE** after measuring the current ground. With quantities on, press **Ctrl+Shift+B** to see the original earthwork and net balance as well. If you changed the `volumes` binding, hold **Shift** with your assigned key.

**Small screens.** On foot, the **Full** summary puts current quantities and warnings above the selected point. Look below them for distance, bearing, design height and **HERE**. Press **Ctrl+Shift+B** for warning counts or open **Ctrl+M > Quantities > Earthwork report > Whole project**.

If the lower controls are out of view, press **Ctrl+B** to hide current quantities. The hint near the top follows your shortcut or points to the map if none is available. Press **Num-** on foot to clear a selection.

![“No S&D point selected” confirms the selection cleared. Shift+Ctrl+B returns to the summary.](images/slip_clear_en.png)

**Why does HERE say ON GRADE when the job is only 0.3% complete?** You’re standing on a spot that meets the design height within tolerance. **COMPLETE** covers the measured area across the project. The summary below shows this spot with R03.2 and R03.4 selected.

![All three earthwork warnings fit above the selected road point. HERE shows ON GRADE at your feet.](images/slip_summary_en.png)

**Which fill figure do I need?** The road total covers all of R03, including the rounded ends. The selected points differ from the summary above. For a delivery between two points, use [Road section](#earthwork-report).

![R03 Road originally needed 362.5 m³ of fill. Remaining shows 29,129.0 m³ of fill across the site.](images/slip_road_en.png)

| Row | Meaning |
|---|---|
| **ORIGINAL CUT** | Dirt above the design, to dig out, measured against the original ground |
| **ORIGINAL FILL** | Space below the design, to bring dirt into |
| **ORIGINAL NET** | Cut minus fill. **spare** = leftover dirt; **short** = you need more. |
| **REMAINING** | Cut and fill still to do against the ground as it is now. Shown once both measurements are done. |
| **COMPLETE** | The share of the measured road or pad footprint within tolerance. Missing readings are excluded and flagged separately. |
| Selected colour or element | Original cut and fill for the entire colour or element. Appears when the design has more than one. |

- **ORIGINAL** uses the captured ground. Gaps stay out of the estimate even if you edit the design. In earlier builds, local estimates used the current ground to fill gaps. A [multiplayer snapshot](#send-or-open-a-multiplayer-snapshot) showing **Original HOST** keeps gaps on both PCs. **REMAINING** always uses the ground as it is now.
- Roads count `road half width` (default `4 m`) each side of the centreline. Ground where pads and roads overlap is counted once, as pad.
- Side slopes count towards cut and fill. S&D samples outwards from the edge at intervals of up to 0.5 m and stops at the first ground crossing it detects. A narrow dip or ridge between samples can be missed. If the slope reaches `slope reach m` (15 m by default) first, the report flags it as clipped. Set `cut slope` and `fill slope` to `0` to leave slopes out. Both default to `2` (2:1).
- **Quantities** reports missing readings inside the footprint as a percentage. It counts missing readings in the surrounding slope search band separately. A gap in that band may lie beyond where the slope meets the ground, so the count alone cannot tell you how much earthwork is missing.
- Volumes follow [Readout units](#choose-metric-or-standard-units) unless you select a fixed volume unit.
- If **Quantities** says the measurements are stale after a design or slope change, choose **Refresh quantities** before relying on the totals. **Ctrl+B** also remeasures stale quantities. With nothing changed, it hides the numbers.

#### Earthwork report

Open **Ctrl+M > Quantities > Earthwork report**. **Whole project** shows the original and remaining site totals, then the work left on each road and pad. The report starts measuring if quantities are off. After grading, choose **Refresh quantities** to update the remaining work.

In **Whole project**, read **On grade %** under **Remaining by element** to see how much of each road or pad is within your current tolerance. For example, if 75 of 100 measured footprint cells are on grade, the row shows 75.0%. Missing readings and side slopes stay out of this percentage. A dash means no usable footprint readings. Check the warnings before treating a high percentage as a finished job.

![On grade % shows 1.0% for road R01 and 0.5% for pad P06. The asterisk beside R01 warns of missing readings or clipped slopes.](images/earthwork_project.jpg)

Drag the title bar beside the stretch you want to inspect. Click the triangle beside **Earthwork report** to fold the window down to its title. Click it again to restore the figures in the same place. Double-clicking the title bar works too.

![The right-pointing triangle opens the collapsed report.](images/report_collapsed.jpg)

![The restored window keeps its position. Choose Whole project or select two road points for Road section.](images/report_restored.jpg)

Pan, zoom, use **Focus** or select points while the report stays open. **Close** dismisses the report. Closing the map also closes it.

To plan a delivery for one stretch of road, use **Road section**.

1. In **View**, click one point, then **Ctrl+click** another on the same open, linked road. Pick either end first. The report lists them in road order.
2. Choose **Road section**. If you selected the points before opening the report, it opens on that section. Check the point numbers above **Fill left**.
3. **Fill left** measures to finished grade, even when working in lifts. If you reuse all the cut, **Net to bring in** is the extra material you need. **Net to haul away** is the surplus.
4. Choose **Whole project** to compare totals. Both **Whole project** and **Close** keep your selection.

**Check the endpoints before ordering.** For the short stretch below, click R03.2 and Ctrl+click R03.4. The two legs need 40.3 m³ of fill. With no cut to reuse, the full 64.5 t must come in.

![Road section shows R03.2 to R03.4. Fill left is 40.3 m³ at 1.6 t/m³.](images/section_delivery.png)

For a longer stretch, click R03.2, then Ctrl+click R03.11. Check the new range and the coverage warning.

![After a pan and zoom, the report still shows R03.2 to R03.11 beside the bend. Check the warning about missing readings before ordering fill.](images/earthwork_section.jpg)

The stretch shown above needs **259.9 yd³** or **198.7 m³** of fill. Either way, the estimate is **317.9 t** at 1.6 t/m³. Change [Volume units](#choose-metric-or-standard-units) to match the supplier. The point heights can stay in feet.

The section follows the bend and stops at the selected points. Even a section from the first point to the last leaves out the rounded ends. The whole-road figure includes them.

**Why is Road section greyed out?** Check both road codes in **Properties**. With points on different roads, opening the report gives you **Whole project**. Close the report, right-click empty ground to clear the selection, then pick exactly two points on one open, linked road.

Check coverage before ordering a load. A star beside an element flags missing readings or clipped slopes. Its total may be low. A dash means the measurement is unavailable.

For example, a section needs 50 m³ of fill and has 15 m³ of usable cut. Reuse it all and you need to bring in 35 m³. At 1.6 t/m³ that is about 56 t, or three trips with a 20 t truck. The report always estimates weight in metric tonnes (t), even when volumes use cubic yards. Allow for changes in volume when material is dug or compacted.

#### Seeing cut and fill on the map

Open **Layers** on the map and click **Cut / fill** to toggle the tint. The shading and comparison options are in the same row. The **vs now / vs original** button changes what the map compares against. It does not change the **Ctrl+B** totals.

![Layers with Cut / fill on. Cut the red stretch and use that soil to fill the blue area at point 5.](images/layers_cut_fill.jpg)

| Shade | Look |
|---|---|
| **classic** (default) | Flat tint: green on grade, then three strengths of red or blue (under 0.5 m, under 1.5 m, 1.5 m and over) |
| **smooth** | A continuous red-to-blue ramp on a finer grid, full strength at 3 m, with a key at bottom right |
| **bands** | Stepped depth bands sized by the **Band** button, with a key at bottom right |

**C/F lines** draws contours of equal depth (red = cut, blue = fill) every `0.1`, `0.25` or `0.5 m`. The **bold 0 line** is the daylight line, where the ground meets the design and cut turns to fill.

Move the pointer from the road across the lighter band beside it. **DESIGN** gives the road surface height. **SLOPE** gives the height where the side slope runs out towards the terrain. Beyond the band, the footer shows ground alone. Use the label to tell which surface you are checking.

**Settings > Slopes & Pad trimming** sets one cut ratio, fill ratio and reach for the site calculation. A slope stops at the first ground contact or the reach limit. The calculated slope contributes to cut and fill. Tracking and road bakes use the designed road or pad surface.

![On the side slope the target is 7.88 m. The ground is 7.70 m, so the cursor shows 0.18 m of fill.](images/slope_readout.png)

![Cut/fill tint on curved roads and pads: red marks cut and blue marks fill along the curved Blue and Red roads, Pink pad and Purple pad, with teal vertical transitions](images/map_cutfill_curved.jpg)

### Remaining work and grade completion

At the default **3 cm** tolerance, ground within 3 cm of design counts towards **COMPLETE**. Stepping the tolerance up counts wider tolerances as complete. Some ground can already be within tolerance before you dig. **Missing** reports gaps in ground readings separately.

![After a pass, 1.7% of the measured area is within tolerance. The remaining work is 8,272 m³ of cut and 3,971 m³ of fill.](images/remaining_work.png)

**COMPLETE** measures area within tolerance. It can rise even when the remaining volume increases. Here the remaining cut is 6 m³ higher than the original estimate. Check the tint to see where the next pass is needed.

If you see `Volumes: not refreshed (still measuring the original, or the design changed meanwhile)`, let the original measurement finish, then refresh again with the design unchanged.

Follow the [after-pass checklist](#check-what-is-left-after-a-pass) to find patches outside your tolerance.

## Machines and tracking

In multiplayer, use [S&D tracking](#track-together-in-multiplayer) on your own points or Game stakes. You can also use Dirt Town's **Hold Grade** on [Game stakes](#check-a-banked-road-with-a-guest). The other tools below are for solo play. You can [inspect the controls](#machine-inspector), [change machines](#switch-machines-in-solo-play) or [follow a project road or pad](#sd-contour-tracking-ctrlt).

### Machine Inspector

The **Close** button stays in place as samples arrive. **Last F8** shows speed and yaw when the sample includes both readings.

**Experimental, solo only.** Sit in the machine, close the map and press **Alt+I**. You can inspect a truck or test an implement without selecting a road or pad. The inspector reads the machine and leaves the controls and calibration profile alone.

1. Check the machine and attachment. **Joints** shows known axes and declared limits. **Controls** separates defaults found in vehicle files from saved binding overrides. A dash means unknown. Check active bindings in Dirt Town.
2. Choose **Observe** to return to driving. Park with room for the implement. Press **F8** at rest, move one control by hand, then press **F8** again. Wait for the sample count to advance each time. Each press creates a [game debug dump](#f8-debug-dumps-and-bug-reporting).
3. Press **Alt+I** to review. **Inputs** shows scalar channels, including some the machine may never use. Observed travel covers only the poses you sampled. A live cutting edge, when available, shows the current position independently of F8.
4. Select **Export JSON** before closing, changing seats or tools, or switching away from the game. Find the report in `machine_inspections` under your output folder. It includes the sampled world positions and rotations of machine bodies and confirmed attachments when available. After 128 samples, export and choose **Reset samples** to start another set.

Use **Ctrl+F5** for [tool calibration](#calibrate-a-vehicle-or-attachment). Inspection reports do not change the tool profile or enable automatic motion.

### Switch machines in solo play

**Experimental, solo only.** Park first. Stow Grade Sticks, close the map and calibration panel, then press **Alt+V** on foot or in a cab. Select a machine to enter it. The list skips your current seat and unavailable machines. Press **Alt+V** again to close it.

Use **Alt+PageDown** and **Alt+PageUp** to cycle, or **Alt+Home** to alternate between two machines. The last machine appears in gold. S&D forgets it when the site reloads. Switching releases S&D tracking. Check your tool and target before rearming. You can assign spare controller buttons under **Map > Keys F1 > Controls & bindings**.

After a switch, the chase camera reaches a nearby machine in about 0.3 seconds and cuts straight to one 45 m or more away. Entering a machine with the game's own controls keeps the usual camera motion.

### S&D Contour Tracking (`Ctrl+T`)

**Experimental, on supported game builds.** Try a disposable site first. The blade can move as soon as tracking starts. In multiplayer, always turn off Hold Grade first. See [Track together in multiplayer](#track-together-in-multiplayer).

1. Enable **S&D tracking** in **Settings > Tracking & Bucket Limiter**. Choose **S&D points**. Roads need at least two points and **Road curves** enabled under **Roads & Curves**.
2. Stop and check **GAME HOLD** on the slip. It must be **OFF** unless you are playing solo in the stock dozer and want [both controls on](#hold-grade-and-sd-tracking-together). For a dozer, put the whole blade over the pad or the blade midpoint over the road. For an excavator, [check the bucket type](#excavator-buckets). Check that **TARGET** names the road or pad you want. Press **Ctrl+T** or click **Tracking** once. Check the slip for the mode your machine supports.
3. While armed, press **Ctrl+T** again to disarm. Confirm **OFF** before repositioning, pausing or leaving the seat. Manual blade input, float, Game Hold Grade on any machine except the solo stock dozer, invalid tool position, a seat or target change, a surface change, a pause or an expired countdown releases tracking. Use **Ctrl+T** to rearm.

**What Ctrl+T picks.** With tracking off, **TARGET** on the slip shows what the next press will track.

![At this junction the dozer is already tracking R02 Road. The slip shows S&D Contour Tracking ON and GAME HOLD OFF.](images/tracking_junction.jpg)

- **Your selection comes first** while the blade is on it.
- **Otherwise S&D selects and tracks the road or pad under the whole blade.** On a pad with one joined road it picks the road, so the approach is included. With several joined roads it picks the pad alone.
- **Overlapping surfaces are your choice.** The slip names them. Select one and press **Ctrl+T** again.
- **Nothing under the blade** leaves tracking off and names the nearest road or pad with its distance. An excavator can still start on your selection before the bucket reaches it.

**Grade a road side slope.** With Game Hold Grade off and no dig pass planned, place the whole cutting edge on one cut or fill face. Check **TARGET** on the full survey slip, then press **Ctrl+T**. The slip identifies **Cut slope** or **Fill slope**. The usual machine mode applies. A blade tip hanging over the shoulder while the midpoint is on the road still follows the road top.

With **Under blade**, an excavator using the bucket limiter on the road top can also brake on that road's side slope once the whole edge is on the surveyed face. Watch **SLOPE** for the change. To work a narrow strip, turn the bucket edge parallel to the shoulder. The limiter resumes on the road top when you return. A slope selected when arming stays locked to that face. **Selected only**, powered height control and planned passes do not switch automatically.

Stop with **Ctrl+T** and rearm to switch between a slope and the road, or between cut and fill. The slope target stops at the road ends and where the original survey runs out, meets the slope or reaches the distance limit. Beyond coverage, move the whole edge back onto the same face. Changing slope ratios, reach or the survey requires rearming. A road or pad directly under the blade takes priority over another road's slope in **Under blade** mode.

**Driving between S&D roads.** With **Under blade**, arm on the first road and drive across the shared endpoint. If exactly one visible road continues at matching height and cross slope, the blade follows it and **TARGET** changes to that road. Either drawing direction works. The roads stay separate in the project. Crossing another road or reaching a choice of branches does not switch targets. If the blade loses coverage, control waits for a stable return. An active pass plan keeps its own road. Elements hidden on the map are never picked. To track only what you select, set **Settings > Tracking & Bucket Limiter > Track target** to **Selected only**.

**What is supported.**

| Vehicle | What S&D does |
|---|---|
| Stock dozer | Automatic lift and tilt |
| Stock excavator with its own digging bucket | Bucket limiter. You dig, S&D brakes near grade. |
| Stock wheel loaders | **Work in progress.** Bucket height through the game's own Hold Grade. |
| Modded machines whose own Hold Grade works on game stakes | **Work in progress.** [Height through that Hold Grade](#buckets-that-use-hold-grade). This covers loaders, excavators, graders, scrapers and dozers. |
| Modded shovels without a grade control, such as the Liebherr R9800 and Komatsu PC7000 | **Work in progress.** Bucket limiter. You dig, S&D brakes near grade. |
| Modded dozers with a standard Hold Grade blade script | Automatic lift and tilt. The Cat D6XE pack (all eight versions) and the JK K11 Giant qualify. The K11, D6XE LGP, RMC D11 and Titan SD-575 have been driven on a road. The Komatsu D475A, both Komatsu D575As, John Deere 850 P-Tier, Cat D11 Mining Dozer pack and itsfor's Cat D11 Carrydozer also qualify, but have not been driven with S&D yet. Try those on a disposable site. The Carrydozer cuts deep areas in several passes and does not lower while reversing. |
| Reviewed graders and scrapers | **Work in progress.** Automatic height, plus cross slope on graders. See the next table. |
| Other modded machines and attachments without a Hold Grade | **Work in progress.** Guidance only. The slip and **Ctrl+F5** say so. |

**Workshop graders and scrapers (work in progress).** S&D drives the blade itself on the Cat 24M (from pack v39), the GH MG140 v88 without the front blade, the DRM 140H, the 627F and the Caterpillar 657. The scrapers follow height only. Keep control of the machine and check the mode on the slip.

**When a pack updates.** S&D reads the blade controls in the new files. If they match a reviewed version, tracking works as before and **Ctrl+F5** says **reviewed blade controls in newer vehicle files**. If they changed, or S&D cannot read them, it uses the machine's own [Hold Grade](#buckets-that-use-hold-grade) instead. The front-blade MG140 works that way too. Cat 24M packs newer than v39 have not been driven with S&D yet, so try them on a disposable site.

| Machine | S&D moves | You keep |
|---|---|---|
| Cat 24M, MG140, DRM 140H | Blade height and cross slope | Driving, steering, articulation, wheel lean, circle rotation, sideshift and blade pitch |
| 627F, Cat 657 | Bowl height | Driving, steering, apron and ejector. The bowl cannot tilt on its own. |

**Read the tracking row.** Find **S&D Contour Tracking** on the slip. **GAME HOLD** can say **OFF** while S&D is moving the tool. Check **TARGET** for the road and **ROAD STAGE** for the [surface you chose](#rough-and-finished).

[![Cat 24M on R01, Finished. ON means S&D controls blade height and tilt. You steer.](media/grader-on.jpg)](media/grader-on.mp4)

[![627F on R01, Rough. LIFT controls bowl height only. Moving the bowl by hand changes LIFT to OFF.](media/scraper-lift.jpg)](media/scraper-lift.mp4)

**Check for a shared key.** On the 24M, pressing **Ctrl+T** can also bend the frame. On the Ovlov L180, **Ctrl+T** can also operate **Hitch**. S&D warns when you take the seat and repeats the warning on the first tracking attempt. Change the vehicle control in Dirt Town or open **Map > Keys F1 > Controls & bindings** and search for **follow curves**. The tracking row names the shared vehicle control. Choose a different main key. If a vehicle’s script has stopped, check the game log. The 24M v41 script cannot run on this public build.

**Two sticks on the 24M.** With tracking off, open **Ctrl+F5**. Check for a shared input before driving. For combined blade control, use left Y for travel, left X for steering, right Y for moldboard height and right X for cross slope. Clear the separate left and right moldboard lifts from both stick slots. An inverted axis still counts as the same input. Reopen the panel after saving the game bindings.

**First pass.** Select an S&D point on a wide, flat pad, turn game Hold Grade off and position the entire cutting edge over the pad. Raise the blade first if there is anything under it. Park, close the panel and press **Ctrl+T**. The blade moves to grade from any height as soon as you arm it. Moving the blade height or tilt by hand, or the bowl height on a scraper, releases tracking. The controls you keep do not. If the cut is too deep, tracking stays on and the slip suggests a shallower pass. If a parked grader stays high, S&D tries easing the blade up slightly. Watch the front wheels and release tracking if they start to lift. Drive ahead and the cut resumes.

Scraper height follows the point along the lip closest to cutting below the local design, even if the other end sits lower in the world. The slip judges a scraper by that low side. On a sloping road the far side can sit higher because the bowl cannot tilt. Watch for a note when the difference above grade exceeds 15 cm. Watch both ends. A nose-down 627F can put a side cutter below the lip. The 657 reference can sit slightly above the shoe when pitched. These limits still need driving checks.

**Grade a pad.** Select a point on a pad with at least three points that form a triangle. Check for its **P** code on the slip. Keep the whole blade inside the pad, clear of notches and trimmed areas. You can work with **Road curves** off. To cut it down in stages, see [deep cuts in steps](#deep-cuts-in-steps). If passes are planned for another road or pad, choose **Passes > Clear plan** first.

**Grade the approach too.** Select the [joined road](#join-a-road-to-a-pad) in Properties with **Select R01 (joined)** or pick one of its points. Tracking follows that approach and the pad. Selecting the pad alone keeps tracking inside its boundary, even when several roads join it. Crossing another road or pad creates no connection.

To select a nearby point and toggle tracking from the cab, [bind two joystick or controller buttons](#joysticks-and-controllers). Check the selected road or pad on the slip before arming.

![In S&D points the green ON indicator shows lift and tilt are armed for R01 Road. GAME HOLD is OFF. Check the target before moving.](images/tracking_target.jpg)

| Slip reading | What to check |
|---|---|
| **READY** | Armed and waiting for machine updates. On an excavator, check the limiter and clearance rows below. |
| **ON** | Automatic lift and tilt, as on the stock dozer. Leave tilt control on automatic. |
| **LIFT** | S&D controls height only. Use manual tilt if fitted. On a scraper, watch both ends of the lip because the bowl cannot tilt independently. |
| **HOLD GRADE** | Stock dozer with both controls on. The game's Hold Grade is moving the blade and S&D is waiting for the road. |
| **GUIDE** | Move the tool yourself. **Manual** gives the height correction. Use this reading when a vehicle mod or attachment lacks automatic control. |
| **WAIT 5.0 s** | Automatic blade control is idle. Steer back over the same local stretch. The centre and both tips must regain stable coverage before the countdown ends. Change the wait from 5 to 60 seconds with **Coverage wait** in **Settings > Tracking & Bucket Limiter**. Tracking resumes by itself, so choose a short wait if people work nearby. At a tight switchback, a tip over the neighbouring leg can trigger this wait. |
| **SETTLING** | The blade is coming down toward grade just after you engage tracking. This lasts up to one second. Automatic control stays active. |
| **OFF PLANE** | The centre or a tip has stayed outside tolerance (15 cm by default). **BLADE HIGH** (+) or **BLADE LOW** (−) identifies the largest error and where it occurs. |
| **LIFT LIMIT** or **TILT LIMIT** | S&D can verify the joint is at the end of travel in the direction needed. Disengage tracking and try a shallower pass for lift, or reposition the tracks for tilt. Supported dozers say **Blade is all the way down** instead. Machines without joint readings show the blade error alone. |

**Dozer blade coverage.** On a side slope, keep the entire blade on that face. On the road top, keep the midpoint on the road. Each tip can extend past the shoulder by 30% of blade width, with a minimum allowance of 1.25 m. If the blade is wider than the road, add half the difference. That blade allowance stops at 2.25 m per tip. Each tip also gets a shoulder allowance of one third of the local road width. S&D uses the larger allowance. On a 24 ft (7.32 m) road, the shoulder allowance gives each tip 8 ft (2.44 m) past the edge. S&D continues the local cross slope under an overhanging tip. The allowance ends at road ends and pad boundaries.

**When the blade is all the way down.** On staging5, watch the stock dozer blade yourself. Its full-down message is available on the public build only. A dozer blade reaches only a limited depth below the tracks, with S&D or with game Hold Grade. If the slip says **Blade is all the way down**, leave tracking on and drive ahead. The tracks follow the blade into the cut and it works down to grade over the next few metres. If it says **Blade still high at full down**, S&D has been asking the blade to lower fully without getting closer to grade. Tracking stays on. Disarm with **Ctrl+T** and try a shallower pass before returning to finished grade.

**On a bank**, check how the tracks sit across the slope. In **ON**, you still control dozer blade angle and pitch. If the blade reaches **TILT LIMIT**, turn tracking off, reposition the tracks and try a shallower pass.

![The K11 has reached TILT LIMIT on a bank. BLADE HIGH shows that one tip is still 0.95 ft above the target.](images/dozer_tilt_limit.jpg)

#### Hold Grade and S&D tracking together

**Experimental, stock dozer only, solo.** Try it on a disposable site first.

Turn on Dirt Town's Hold Grade and S&D tracking in either order. S&D moves the blade on its selected road or pad. Hold Grade moves it elsewhere, following game stakes. Only one of them moves the blade at a time, and **BLADE CONTROL** on the slip names it. With just one turned on, each works as before.

- **Leaving the design or turning tracking off.** Hold Grade takes over when its surface is within the **Hold Grade handover** distance of the blade centre and both tips. Otherwise S&D releases Hold Grade, shows a warning and leaves the blade to you.
- **Coming back.** S&D takes over again once the blade is steady over the selected surface and within the same distance of it. If the surface is farther away, Hold Grade keeps the blade. Move the blade closer by hand, then press **Ctrl+T** to rearm.
- **Set the distance.** Choose **Off** or 5 to 50 cm under **Settings > Tracking & Bucket Limiter**. The default is 15 cm. **Off** always releases Hold Grade when S&D gives up the blade.
- **Starting tracking.** The distance applies to handovers. Pressing **Ctrl+T** on the road or pad moves the blade to the S&D surface straight away, as it does with Hold Grade off.
- **Turning Hold Grade off.** S&D tracking carries on alone.
- **After the handover.** The limit applies when control changes hands. After that Hold Grade follows the game's rules. On **Nearest** it can switch to another colour's height, so pick a fixed colour near other designs.
- **Grade offset.** With both on, S&D uses the game's grade offset from the moment you press **Ctrl+T**. The design in **World** moves by the same amount. If you change the offset, turn tracking off and on to use it. An active [pass](#deep-cuts-in-steps) replaces the offset.

Moving the blade by hand turns S&D tracking off. The lift may respond faster than with S&D alone.

#### Track an S&D road beside game stakes

[S&D tracking](#sd-contour-tracking-ctrlt) follows the selected project surface. The game grid follows wooden stakes and may show a different height. Check the source before engaging the blade.

On a side hill, keep **Tilt lock** (**H**) automatic. Bench the slope down in passes until the tracks sit close enough to grade for the blade to tilt into the bank.

#### Deep cuts in steps

**Passes** gives tracking and the bucket limiter a temporary target above the selected pad or the road's [Rough or Finished grade](#rough-and-finished). The same offset applies across banks, joined roads and a joined pad. Crossing roads stay separate.

1. With tracking off, select a point on the S&D road or pad. Open **Passes** beside **Tracking** on the bottom map toolbar. Check the road or pad code.
2. Enter **Pass depth** in the displayed units (default 0.50 m) and choose **Plan passes**. Check the active and next targets after the scan. The stepped preview marks your pass among up to five offsets in metres or feet.
3. Turn on **World** and **Current pass in World (cyan)**. Use **Rough design in World** or **Finished design in World** to compare the grid with the design. Close the map and check the road code and pass number on the slip before tracking.
4. After each pass, turn tracking off. Choose **Next pass** or **Previous** in **Passes** or on the slip with a free pointer. From the seat with the map closed, the defaults are **Alt+.** for next and **Alt+,** for previous. Check the offset before re-engaging.

For a sampled cut of 2.70 m with 0.50 m steps, the six offsets are 2.20, 1.70, 1.20, 0.70, 0.20 and 0 m. The last step is just 0.20 m. High spots between samples, missed material and machine movement can still produce a deeper cut.

**Pads.** A pad's plan covers that pad only, even when roads join it. To cut the pad and its approach together, select the [joined road](#join-a-road-to-a-pad) and plan from there. Keep the whole blade inside the pad while tracking.

**Can't change passes?** Turn tracking off and select the planned pad or a road in the plan, even on a joined pad. If you select a joined branch, **Passes** shows it alongside the planned road. The panel and slip show only the assigned keys you can use.

Open **Plan settings** after the scan to check **Sampled max cut**. With tracking off, choose **Rescan selected road** or **Rescan selected pad** to plan from current ground after changing **Pass depth** or switching to a separate road. To set your own first target, enter its height above grade and choose **Set starting offset**.

**Missing cyan grid?** In **Passes**, choose **Turn on World** if the overlay is off. In **Road only** or **Alignment only**, choose **Use Focus** or cycle to **Focus** with **Ctrl+F2**. For a hidden road or pad, choose **Show in World** or right-click its row in **Elements** and choose **Show in the world**.

Choose **Jump to rough grade** or **Jump to finished grade** to go straight to zero offset for the active stage. The grid meets the design. Use **Previous** to return to a higher pass.

With tracking off, **Clear plan** removes the target even on a separate road. Rescan or clear the plan after a design edit. Switching design sources or leaving the site clears it. Passes leave the design, game stakes, map cut/fill and quantities unchanged.

**If a fork stops the plan,** read the reason in **Passes**. Amber and red grade warnings never block a plan. A fork does need a through road it can fit: at the join, grade and bank or crossfall together can reach about 20%. Above that the panel shows **Through road is too steep or changes grade too abruptly**. Ease the through road there or **Detach fork** and plan each road alone. **Could not measure all of R02** names the road to check for missing ground or a broken join. Fix it and rescan.

#### Excavator buckets

**Liebherr R9350 v2 and CAT 245B ME Classic v32.** With the supported fixed bucket, select an S&D road or pad with game Hold Grade off and press **Ctrl+T**. Dig manually. **Hard** and **Soft** can reduce lowering, stick and curl input as the teeth approach grade. Lift and swing stay free. **Off** gives clearance only. The **~** marks an estimated tooth line. Approach slowly and compare the teeth with the ground at different curls. Hydraulic motion can continue after release. The limiter cannot protect the heel of a curled bucket. The CAT has a slower hydraulic response. Start with the engine running and approach a wide, level pad on Hard before combining movements. The estimate assumes the original machine geometry and default hydraulic settings.

**Modded excavators with guidance only.** **BUCKET LIMITER · Inactive** means you must stop the cut yourself. The slip shows the lowest clearance, including the tips. If a tip leaves the design, the reading disappears until the whole edge returns. A mount change ends this guidance.

Choose **Hard**, **Soft** or **Off** in **Settings > Tracking & Bucket Limiter**. In the cab, **Alt+T** switches between Off and your last braking mode and **Alt+F5** cycles all three. Neither key arms or disarms tracking. With game Hold Grade off, select an S&D road or pad and press **Ctrl+T** once. Check the slip. **GUIDE** means you control the tool manually with no braking. **READY** means the bucket control is armed. Press **Ctrl+T** again to disarm.

**Stock excavator with the standard digging bucket.** Dig manually. For a fine cut, keep the whole edge over the design and ease two or three controls together. Hard and Soft give you more room to blend boom, stick and curl when the teeth approach grade slowly. Braking increases as you close the gap or pick up speed. It never raises the boom or blocks a swing. Changing the attachment disarms it.

**Swinging back below grade with the stock bucket.** To dig out a rock, swing the bucket centre outside the selected surface. At **OUTSIDE**, you can dig freely while the limiter stays armed. You can swing back below the target. Braking resumes on cutting inputs as coverage returns. With the centre and both tips covered, **BELOW GRADE** appears when the lowest reading is more than 5 mm below the target and braking is inactive. **Raise the boom yourself** to recover. The distance measures bucket position relative to the target. Use **Quantities** to check the remaining earthwork.

**Supported fixed-bucket excavators**, such as the fixed PC900 versions in pack v81, can also follow grade automatically. Lift, swing out to dump and return high. Leave the control armed through the swing. Bring the centre and both tips over the target, lower slowly, release the boom and steady the bucket. Watch **LOW TIP** or **CENTRE** for the smallest clearance. The edge can enter **TRACKING** from 15 cm (6 in) above grade to 30 cm (12 in) below. If deeper, lift manually first. At **MANUAL**, release the boom to let tracking take over. On a bank the opposite tip may still be high.

| Limiter reading | What it means |
|---|---|
| **HARD** | Default for bulk digging. Braking begins earlier. If a tip leaves the surface while the centre stays over it, **EDGE** means braking is still available over the covered portion. |
| **SOFT** | Gives more room for feathering with stick and curl. If a tip leaves the design, **OUTSIDE** means all controls are free. |
| **OFF** | No braking. The slip still shows clearance and warns when you are below grade. **OUTSIDE** appears when a tip leaves the design. Buckets that follow grade automatically still do so. |
| **LIMIT** | S&D has reduced a cutting input. This takes priority over **EDGE** and **BELOW GRADE**. Hard and Soft limit boom down and, on supported axes, stick or curl motion into the surface. Lift, swing and reversing out remain free. Momentum can still carry the bucket below grade. |

**Moving along a slope.** Move the boom and stick together. As the bucket rises, stick and curl travel returns gradually instead of all at once. If braking still feels too early, try **Soft**.

Use Dirt Town’s Hold Grade for game stakes. Its colour does not change S&D’s target. Except on [buckets that use Hold Grade](#buckets-that-use-hold-grade), turn it off before tracking. Its grade offset applies only on the stock dozer with [both controls on](#hold-grade-and-sd-tracking-together).

#### Buckets that use Hold Grade

**Work in progress.** Try it on a disposable site first. This covers the stock wheel loaders, the stock excavator with tools other than its digging bucket, and Workshop machines whose own Hold Grade works on game stakes. Graders, scrapers and dozers that S&D has not reviewed work this way too. S&D turns on the machine's Hold Grade and gives it the S&D surface to follow. You need no calibration, no game stakes and no baking.

1. Turn the game's Hold Grade off. Select an S&D road or pad and press **Ctrl+T**. The slip says **READY** and nothing moves yet.
2. Lower the bucket close to grade and hold it still. Wheel loaders engage up to **2 ft (61 cm)** above grade by default. For an earlier catch, choose **3 ft (91 cm)** under **Settings > Tracking & Bucket Limiter > Loader capture height**. For a closer approach choose 5 to 30 cm in 5 cm steps. Saved heights still apply. Rearm after changing the setting. Other machines still engage from 15 cm above grade. All can engage as far as 30 cm below grade. Once engaged, **GAME HOLD** turns **ON** and the slip says **TRACKING**. The lowest point of the edge follows the design.
3. On a loader, grader or scraper, drive ahead. On supported Workshop loaders, **LIFT LIMIT** means the arm is fully lowered but the bucket is still above grade. Reposition or take a shallower pass. Increasing capture height only changes when tracking starts. On an excavator, work the stick. The machine moves its own boom or blade.
4. Raise the boom or blade to take it away. The slip says **MANUAL** and the bucket is yours. Raise it above the capture height, or swing off the design, then lower it again to resume.
5. Press **Ctrl+T** to finish. This turns off the Hold Grade that S&D started.

The levers that release Hold Grade depend on the machine, exactly as they do on game stakes. S&D ignores the game's grade offset here. Use [passes](#deep-cuts-in-steps) to work above the design. If you turn on Hold Grade yourself, S&D tracking stops and the game's hold stays on.

**In multiplayer** this works for the host and for guests, each in their own machine. It has not been checked with a second player yet. As a guest you drive the host's version of a Workshop pack, so S&D reads that version.

#### Automatic vehicle profiles

**Development build.** Start Dirt Town as usual. Once the game reports which packs it loaded, S&D reads the format-2 vehicle definitions from Workshop and manually installed packs. You can enter a cab while the scan finishes. Discovery leaves the controls alone.

Park in solo play, close the map and turn off tracking and Hold Grade. Press **Ctrl+F5**. **From files** shows the joint and control counts. **Declared width** comes from the cutting tool's definition when available. Compare it with the live edge and check **Standard tracking** before starting. Swap a bucket and check again. Removing a bucket clears its readings.

**Estimated midpoint from files** is halfway between the declared limits. The actual position at spawn can differ. To keep a known rest, record it before moving the tool. For a fixed blade you can also [record both stops](#calibrate-a-vehicle-or-attachment). Your matching **Local** measurements take priority over a **Reviewed** setup.

For troubleshooting, open `vehicle_profiles\detected.json` under the S&D output folder. It lists the latest drafts, matching presets and unresolved items. A preset still needs a live check. The scan refreshes the report when packs change on restart or site load. It leaves saved `.sdcal` files alone. An F8 dump from the seat can also include the machine and mounted tool in `survey_design.machine.json`.

**Optional ZIP check.** Set `vehicle zip folder` to the full path of a local folder containing downloaded vehicle ZIPs, then restart. S&D reads supported definitions directly from the archives into `vehicle_profiles\candidates.json`. It never installs or runs a download. Candidates stay separate from loaded vehicles. Leave the setting blank to skip this check. Any earlier report remains on disk.

#### Calibrate a vehicle or attachment

A stop against soil cannot establish the end of travel. Ground probes can miss narrow ridges and soil between rows. Without declared limits, both ends must stop clear of the ground for the range to be saved. An incomplete sweep leaves automatic tracking off.

Scroll the details to see more readings or automatic calibration options. **Skip axis** and **Review** stay below the scrolling list while editing a range. **Guidance only this seat** and **Close** stay in the footer.

In solo play, **Ctrl+F5** opens tool calibration while seated. It does not open by itself when you enter a vehicle, except as a short hint in [debug mode](#debug-recorder). Dirt Town uses **F9** for Record take. If an older configuration shares that key, change `calibrate vehicle` to `Ctrl+F5`. Calibration is optional. You can keep driving or choose **Guidance only this seat** to leave the tool under manual control.

**Add a modded vehicle.** Park, close the map and turn off both grade controls. Press **Ctrl+F5** and check the tool, edge width and tracking mode. Choose **Add vehicle** to save this setup without moving the tool or measuring any joints. Tracking stays off. Select an S&D road or pad and press **Ctrl+T** to start. With **Guidance only**, move the tool yourself. Adding a vehicle cannot give it automatic lift or tilt.

Reopen the panel to check for **Local**. S&D checks the game build, vehicle revision, attachment and edge width before reusing the registration. **Close** or **Esc** discards unsaved ranges. If the edge is unavailable, check the mounted tool before trying again.

**Reviewed** means the loaded definition matches a built-in preset. Check **Standard tracking** to see what **Ctrl+T** can do. Presets cover specific revisions of the K11, K8, R9800 and PC900. They carry no measured travel or response data. Watch the two tip heights and centre height as you position the tool. If S&D cannot confirm the midpoint, level the tool and check again.

**PC900 quick coupler.** In pack v114 the dig and grade buckets each have a preset. The rock tool is now a screen without a cutting edge, so it offers guidance only. The fixed versions are no longer in the pack. Pack v81 keeps its presets for all three buckets and the fixed versions. Check the attachment and width under **Ctrl+F5** before starting automatic height control on an S&D road. A swap releases control. Check the new mount and start again. Other attachments may offer only guidance.

**Test boom response (experimental).** Some fixed buckets, including the reviewed R9800, use a boom lever without a grade controller. On a disposable solo site, park with the bucket in mid-air and clear space above and below. With both grade controls off, choose **Ctrl+F5 > Test boom response**. The boom moves briefly in each direction. **Esc** stops the test. Check the speed, delay and distance travelled after release for both directions. If the test stops early, check clearance and the control directions before retrying.

Select an S&D road or pad. Position the whole cutting edge over it with the lowest point between 15 cm above and 30 cm below the target. Choose **Start tested boom height control** and hold still. Look for **BOOM** and **Tested height** on the slip. Only the boom follows grade. Losing coverage suspends movement. Manual lever input or **Ctrl+T** disarms it. Use the panel to start it again. Leaving the seat clears the test. A local profile or **Ctrl+T** alone cannot start tested boom control.

**Automatic calibration (experimental).** Use a disposable solo site. The tool can dig, hit objects or lift the vehicle. Allow clearance in both directions. The tool stays where it stops.

1. With tracking and game Hold Grade off, park and open **Ctrl+F5 > Automatic calibration**. Compare the implement list with Dirt Town's bindings. S&D shows the mod defaults and saved overrides. It uses the machine's controls directly, so a keyboard remap does not require changing your keys.
2. Choose **Move to all extents + record** to review before saving. For a single run, select an S&D road or pad first and choose **Sweep, save and track** when offered. Check the target shown. A complete sweep updates the profile and tries to arm tracking immediately. A partial sweep stops at Review. Changing the target or pass cancels the single run.
   Leave the controls alone. S&D requests an F8 dump at the starting position, then tries each listed axis in both directions, one at a time. It waits for the cutting edge to settle before each capture. **Ctrl+F5** stops the sweep. **Esc** stops and closes the panel.
3. Check the ranges in Review. Automatic movement covers supported fixed blades and buckets, matched PC900 quick-coupler buckets and stock dozer lift and tilt. Check the listed direction for each lever, especially if its ends are reversed. Steering, driving, swing and other controls marked manual stay with you. Some scripts read a lever without moving a joint. Missing readings and short travel on a declared axis leave its previous range unchanged. Use manual recording below if needed.
4. Choose **Save local profile** to leave tracking off. To start now, check clearance and the [selected S&D road or pad](#sd-contour-tracking-ctrlt), then choose **Apply and start tracking** when available. The tool can move immediately. Check the slip before driving. **Bucket braking only** on a compatible fixed bucket reduces downward input near grade for this seat. Dig and raise the boom yourself. Press **Ctrl+T** to disarm.

**Cat D6XE Workshop pack 3855290306, revision 12-7268123333846727397.** Automatic calibration can move blade lift and tilt on the verified linkage. Blade angle, blade pitch and ripper lift are manual in Options and Review. Check the bindings for your devices, keep the verified range selector steady and leave float off. Keep the full blade and ripper travel clear of the ground and objects, including below the cutting edge. The first powered movement lowers the blade. Keep **Esc** ready throughout. The stop log can identify changed controls, expired input or an interrupted sweep. Powered travel and stopping on this revision still need a live check.

**Fixed modded blades (development build).** If you cannot reset the blade, choose **Record both ends** and follow the two F8 prompts. When both readings reach the declared limits, S&D labels their midpoint as estimated rest. A complete automatic sweep uses the same estimate unless you recorded or entered a rest. Use **Edit > Use midpoint for rest** to update an existing range, then review and save. This changes the reference only. The blade stays where you left it.

For a known starting pose, choose **Record three positions** and take the first reading before moving the tool. For example, lift limits of -8 and +15 degrees give a midpoint of +3.5 degrees. A newly spawned machine can start elsewhere.

**Manual recording**

1. Park with space to move the tool. Close the map and turn off both S&D tracking and game Hold Grade.
2. Press **Ctrl+F5**. If the panel says **Fixed bucket**, no attachment check or F8 dump is needed. For a detachable tool, check the name. **Check mount** reads the attachment without exporting a dump. If it says **none**, mount the tool first.
3. Continue only if the panel offers joint measurements. Enter the values directly or use **Record three positions**. Each **F8** press exports a game debug dump. Leave the tool still and press **F8** for **Rest** before moving it. Wait for the next prompt after every capture.
4. Move only the named control to the first limit. Hold the tool still and press **F8**. Repeat at the opposite limit. **Blade tilt** raises one corner. **Blade angle** swings one end forward. If another control moved, check the bindings and retry the requested position.
5. Check the directions and units. Use **Retake** for one position, enter values you know, or skip the axis. **Zero** enters zero. **Ctrl+F5** returns to the panel during recording.
6. Choose **Review**, then **Save local profile**. Only complete ranges with measurable movement are saved. A reversed range means the second lever direction gives a smaller reading.

S&D stores the profile and JSON report under `vehicle_profiles` in the output folder. To share the finished measurements, take a fresh **F8** after saving, in the same seat. Wait a few seconds and check for `survey_design.machine.json` in the [dump](#f8-debug-dumps-and-bug-reporting). It can include key assignments, joint readings and world positions from the sweep. Review the ZIP before sharing. Nothing is uploaded automatically.

## Multiplayer

**If you and a friend both have S&D**, use **S&D points**. You see and [track each other’s roads and pads](#share-sd-points), even if the host plays without S&D.

**To grade with everyone**, use **Game stakes**. Dirt Town shares the wooden stakes with everyone. The [host](#check-a-banked-road-with-a-guest) can bake a road into a pad for **Hold Grade**. [Guest baking](#guest-experience) is experimental. If you edit the road later, the pad keeps its old shape.

**To see the host’s curves and banking in S&D**, each viewer needs the mod. Use a [snapshot](#send-or-open-a-multiplayer-snapshot) or [Steam auto sync](#automatic-sync-on-steam). Both give guests a read-only view.

### Multiplayer menu at a glance

**Windows beta.** Open **Ctrl+M > Multiplayer**. Everyone using S&D needs the same numbered beta.

| Setting | What it does | Starts |
|---|---|---|
| **Share my project this session** | Sends all your S&D roads, pads and later edits to every connected S&D player. They can view, track and bake them. | Off |
| **Allow P1 to edit** · **Allow all to edit** · **Revoke all** | Choose who can edit your unlocked design. These appear once you share. Both **all** buttons act on the players listed at that moment. New and returning players need approval. | View only |
| **Share driver labels this session** | Shows who is driving which machine on the map. Both players must tick it. | Off |
| **Auto sync** | Guests follow the host’s **Game stakes** design. Separate from sharing S&D points. | On |
| **Group owners** | The host picks who can change each stake colour. | All players |

1. **Host:** save the game once. On a new site the sharing box stays off until your draft links to that first save.
2. **Each player with a design to show:** choose **S&D points**, open **Multiplayer** and tick **Share my project this session**.
3. **Check the counts** of connected players and projects received. Shared roads carry their owner’s number, such as **P1:R01**.
4. **To edit together,** tick each player you trust or choose **Allow all to edit**. P0 is the host. A guest can edit your project while keeping their own private.

Untick sharing to withdraw your project.

**After someone rejoins.** Sharing always turns off for the player who left or reconnected. Choose **S&D points** and check your own roads before sharing again. If the map shows **New project**, [recover a guest copy](#share-sd-points) first. To share, open **Multiplayer** and tick **Share my project this session** again. Until then the others see **P2 Not sharing** and only their own roads. Everyone who stayed connected keeps sharing. See [Share S&D points](#share-sd-points) for baking, edit limits and where your points are saved.

### Guest experience

**Only you need S&D to try this on a friend’s site.** The host can run plain Dirt Town. Guest editing is experimental. Placement passed in simulation and still needs a live multiplayer check.

> [!WARNING]
> Ask the host to back up the site first. Interrupted moves can duplicate stakes. Only the host can split a road. If a guest edit stops partway, compare both views and reload before editing again.

1. **Set up your view.** Agree on a road colour and stow **Grade Sticks**. Open **Ctrl+M > Game stakes**. In **File**, turn off **Auto sync** and close any snapshot.
2. **Test one stake.** Place one point on the agreed colour in **Edit** or use **R > Place** on foot. Wait for **Guest edit observed** and ask the host to check the position and height.
3. **Preview a short road.** Once the host confirms the first stake, finish an open road with at least three stakes. Turn on **Road curves** and select a road point. Choose **Bake > Bake roadway to game pad**. Check the empty pad colour, count and coverage with the host. Orange shows extra ground the game may grade.
4. **Plant and compare.** With the host’s agreement, choose **Confirm bake**. Keep the map open until it finishes. Both of you select the new pad colour in Dirt Town and compare the grade grid. Use **Hold Grade** only if the grids match.

**Starting with your own S&D road?** In this beta, select an open road in **S&D points**. Use **Bake > Bake roadway to game pad**, the road wheel’s **Bake** action or **Ctrl+Num6**. A locked game colour cannot receive the pad. Check the proposed colour before confirming. Keep the map open in Game stakes while requests are pending. If the host changes or the shared source vanishes, check for partial stakes with the host before trying again.

**Too long?** A single guest bake allows up to **40 m** and **24 pad stakes**. Try **Bake roadway section** or **Auto subdivide road**. Agree on every destination colour first.

**If an edit stops**, check both PCs for partial changes and reload before retrying. **Esc** stops remaining requests. Accepted changes can stay. Avoid simultaneous edits on the same road.

**In the development build**, a partial edit disables guest editing until you reload. A stopped move names the stake to check for duplicates. Only the host can split a road.

### Host and client permissions

The player who starts the session is the **host**. Everyone who joins is a **client**, called a **guest** in S&D. Following the host’s Game stakes gives guests a read-only view. The host assigns colours separately. Each S&D project owner controls access to their own survey points.

| Task | Host | Client (guest) |
|---|---|---|
| Inspect a road in S&D | Select stakes and measure | Select and measure in **View** |
| Change wooden stakes | Edit any colour | Use Grade Sticks or [experimental guest placement](#guest-experience) on permitted colours |
| Edit in S&D, import or bake a pad | Use **Edit**, **File** or **Bake** | Use a local view. Guests can request a bake from Game stakes or [S&D points](#share-sd-points). |
| Set colour permissions | Assign players with **Ctrl+G** | Check your number and rules with **Ctrl+G** |
| Use [S&D contour tracking](#track-together-in-multiplayer) | On S&D points or Game stakes, in your own machine | On S&D points or Game stakes, in your own machine |
| Use [S&D points](#share-sd-points) | Edit your own, saved with your save. See and track everyone else’s. | Edit your own, saved on your PC for this host. See and track everyone else’s. |

### Track together in multiplayer

**Experimental and not yet checked with a second player.** Try a disposable site first. The blade can move as soon as tracking starts.

Every player with S&D can use **Ctrl+T**, as host or guest. Each copy of S&D moves only the machine its own player is driving. The host can run plain Dirt Town. Stock and modded machines work as they do in solo play, including those that use [their own Hold Grade](#buckets-that-use-hold-grade).

1. Choose the design. **S&D points** covers your own roads and pads and [the ones other players share](#share-sd-points). **Game stakes** also works for players without S&D, who can use Hold Grade on the same stakes.
2. Turn on **Road curves**. On **Game stakes**, if the host has S&D, use [auto sync](#automatic-sync-on-steam) or a [snapshot](#send-or-open-a-multiplayer-snapshot) so everyone tracks the same curves, widths and banks. Without it, each player follows their own settings and the finished surfaces can differ.
3. Sit in your machine, turn off game **Hold Grade** and put the blade over the road or pad. Check that **TARGET** on the slip names it, then press **Ctrl+T**. If surfaces overlap, [select the one you want](#sd-contour-tracking-ctrlt).

Tracking lets go when that road or pad changes, you select another one, or you leave the seat or session. Check the design, then press **Ctrl+T** again. Edits to other roads leave it on. Tool calibration stays in solo play. Profiles you saved there still work.

### Share S&D points

**Your project starts private.** Back up first and use a disposable project. Use the same numbered beta. Players without S&D see only the Game stakes you plant.

Open **Ctrl+M > Multiplayer** on each PC. The same menu is available in Game stakes and S&D points, including in View. It shows your player number, other connected S&D players and projects received. From Game stakes, choose **Open S&D points**, then reopen **Multiplayer**. **File > Import > Share folder** lists files exported on this PC. It never starts live sharing.

**Host setup.** On a new site, save the game once. Until then the sharing box is off and the menu says **Save the game first**. **Unlinked draft** is a different case. Those points do not belong to the current save, so saving again under the same name will not help. Use **Export** to preserve a copy and save the game under an unused name. Recheck the warning before sharing. If it persists, stop and [protect the draft](#recover-a-project). Repeated autosaves to the same occupied slot cannot resolve that conflict.

Review your project and tick **Share my project this session**. All your roads, pads and later edits go to every connected S&D player, including later arrivals. Each player who wants to show their own work must tick the box. You can receive projects while keeping yours private. An empty project has nothing to show until you draw something.

The button changes to **Multiplayer • Sharing**. Check the number of received projects and each player’s access. **P2 Not sharing** means that player’s project is private or empty. Select **S&D points** to see them. Closing the panel or switching to Game stakes keeps your project visible. Untick sharing to withdraw your live copy. You cannot recall data already sent or undo planted stakes this way. Opt in again after rejoining or changing saves.

For example, the host (P0) and guest P1 both share a project. A new guest P2 running S&D can see both while keeping their own points private. Players without S&D need [Game stakes](#plant-a-project-pad-as-game-stakes).

1. **Open S&D points** with **Ctrl+F6** or on the map. A notice names each player who shares. Their elements carry their player number, such as **P4:R01** or **Host:R01**.
2. **Track one.** Put the blade over it, check its player number in **TARGET** and press **Ctrl+T**. If it overlaps another design, select the one you want first. It keeps its owner’s widths, curves and banks. If its owner changes that road, tracking lets go. Edits to other roads leave it on.
3. **Edit together.** Sharing starts view-only. Open **Multiplayer** and select **Allow P1 to edit** for that player, or choose **Allow all to edit** for everyone listed right now. The button reads **Multiplayer • Shared edits**. Untick a player to revoke only their access, or choose **Revoke all**. Someone who joins later starts view-only. Each project owner chooses independently.
4. **Bake for players without S&D.** Use **Bake** on any S&D road or pad, yours or shared. A guest’s bake goes to the host as stake requests, in an empty, unlocked colour agreed with the host. Compare stake counts and slopes on every PC before grading. Stop on any mismatch.

**Edit a shared design.** In **Edit**, select the owner’s road or pad. Use Properties or the on-foot wheel for road width, leg width, individual lane widths, grades, crown and crossfall. You can also edit points together, change curves and transitions, extend and join roads within the same project, rename elements and delete an unlocked element with confirmation. Quick height and width steps combine when you pause. Wait for both maps to update before a separate edit. The owner’s PC checks and saves every change.

**Undo a shared edit.** In S&D points, **Undo** and **Redo** follow your own steps in order, including edits to other players’ projects. For example, move a point on your road, then add one to P1’s pad. The first **Undo** asks P1’s PC to remove the added point. The next reverses your move. If S&D says it is waiting, let the map update and press again.

The owner’s PC accepts only if your edit is still the newest step in that project, sharing and permission are still on and you have not reconnected since. Otherwise nothing changes and the notice gives the reason. Press again within 10 seconds to skip that step and leave it in place, then once more for your next step. Later presses ask the owner’s PC again. Both players need a build with shared Undo.

**If the owner’s PC doesn’t answer.** S&D waits 10 seconds, then tells you. The step may still have gone through, so check the map before repeating it. S&D never sends it again for you. Your older steps stay in place. Press **Undo** or **Redo** for the explanation, then again within 10 seconds to skip the unanswered step. A late answer updates only that step. If you already skipped it, a notice says it went through. After 32 unanswered steps S&D sends that owner no more edits until they answer, you skip one or you reconnect.

Your **undo steps** limit counts a shared edit once the owner accepts it. A declined edit never uses up an older step.

In your own project you can still use **Undo** on another player’s saved edit. **Redo** restores it. If they reversed it themselves, only they can bring it back.

**Edit limits.** Work in one shared project at a time. New drawings start in your own project. To draw in another player’s project, choose their destination, such as **P1:New**, in **Draw** before finishing the road or pad. Locks, files and sharing stay with the owner. Stop tracking and finish any active drawing on the owner’s PC first. If two people change the same revision, the first save wins. Check the latest geometry and retry. Anyone joining or reconnecting starts view-only. Other players keep their access. Switching the owner to Game stakes or withdrawing the project ends all grants. Game stake permissions stay separate.

**Copy a guest’s road or pad into your project (host only).** Use this when you want your own version of a shared design. Ask the owner first. Their lock settings aren’t shared, so S&D can’t tell if they locked it.

1. Ask the owner to share their project and allow you to edit it.
2. In **S&D points > Edit**, open **Elements**, right-click their road or pad and choose **Copy to my project**.
3. Read the prompt. If the owner agrees to you keeping a copy, choose **The owner agreed. Copy it**. **Cancel copy** or closing the menu changes nothing.

The copy gets its own number and stays in your project after the owner leaves. It keeps the name, points, heights, curves, widths, grades and banking. Saved ramps are not included. One **Undo** removes it. The owner’s design is unchanged and later edits on either side stay separate. If you are sharing your project, everyone connected sees the copy too.

S&D cancels the copy if the owner edits the project, withdraws it or removes your access while the prompt is open. An element joined to another road or pad cannot be copied. Ask the owner to detach it first. If your bank, grade or pad settings would change its shape, match the owner’s settings and try again.

**Bake a private design for the crew (experimental).** Ask the host to back up the site and agree on empty, unlocked colours. In **S&D points**, open **Elements**, right-click your road or pad and choose **Bake roadway to game pad** or **Bake design pad to game pad**. For individual points, use **Bake > Copy selected points to game stakes**. Review every colour and count. Cancel leaves the stakes alone.

Choose **Edit** and **Confirm bake** to switch to Game stakes. With project sharing off, only the resulting stakes are shared. Guests send requests through Dirt Town. Keep the map open until they finish. **Esc** stops remaining requests. A partial bake can leave stakes behind. If interrupted, check both PCs and reload before retrying. Compare the pad colour, heights and grade grid with the host before using Hold Grade.

**If someone reconnects during a bake**, check the live stakes together before trying again. A new connection invalidates the old guest preview even if the player number stays the same. A bake that has already started can leave some stakes behind. Check the colour is still empty and permitted before making a new preview.

**Where your points go.** Host points stay with the host’s save. Guest projects stay on the guest’s PC. Rejoining the same identified Steam lobby reopens your guest project even if your player number changes. A new lobby starts a separate project, including when the same host reopens a saved world. If S&D cannot identify the lobby, it keeps that join separate. Earlier guest files stay on disk and do not load automatically into a new lobby.

**Recover a guest copy.** Joining a friend through Steam can leave the lobby unidentified. If you see **New project**, keep sharing off and choose **S&D points**. Recovery opens on the map when earlier projects are available for an unidentified join. You can also open **Edit > File > Import > Recovery**.

1. Check the date and time. The list includes other sessions with this host on this map, even in different worlds. Use **All files** for older entries.
2. Choose **Edit**, then **Add** to preview the element and point counts. Close the panel to cancel.
3. Choose **Sure? add** within 10 seconds to append a copy. Check the road before sharing. **Undo** removes the copy and leaves the earlier file intact. Sharing includes the entire current project.

When S&D detects a disconnect, their roads and pads disappear and tracking on those targets stops. If two players claim the same number, neither design appears until the number is unique. After reconnecting, wait for the road to return, check its owner and select it again before restarting tracking. Saved roads and recovery of solo drafts still need solo play. You can [copy Game stakes into your private project](#copy-between-game-stakes-and-sd-points) as a host or guest. If Steam relays a player through the host instead of linking you directly, you cannot share points with them.

### Driver labels

**Windows beta, off by default.** On both PCs open **Ctrl+M > Multiplayer**. Tick **Share driver labels this session**. You can close the panel and drive. Reopen it to stop sharing. Check the box again after a reconnect.

Zoom in on the site map or minimap. **P2  dozer** means player 2 reported driving that dozer. **P0** is the host. Your own marker stays red. Groups show a count until you zoom in. Missing labels can mean a player opted out, a report expired, or the PCs disagree about the machine. Never assume a machine is empty from the map.

For extra diagnostics, the beta road test panel (**Ctrl+Shift+F9** while the map is open) shows your player number, machine index and game ID. Leave the test unarmed. **SIM** identifies the PC the loader reports as simulating the machine. **?** means unavailable, including in Standalone. An empty vehicle can still be simulated by the host. Labels grant no control or ownership.

Opted-in players exchange player numbers, a site identifier, a machine index and a fingerprint of the machine ID over the Shared Points link. Labels expire after 1.5 seconds without a fresh answer. You can leave **Share my project this session** off while using driver labels. Use a disposable site with no private designs.

### Solo rehearsal

**Windows beta only.** Back up first. Select **Flower Hill**. Choose **Play** for a fresh site or **New** if you already have a save. Wait for a named save you can discard. Leave the site untouched. Start with no S&D points or game stakes. Stay on foot, stow Grade Sticks and turn Road curves on.

Open **Ctrl+M > S&D points > Edit** and press **Ctrl+Shift+F9**. Look for **SOLO / RED**. To plant real stakes, unlock Red and check **Bake once**. Leave it unchecked for road edits alone. Click **Solo Rehearsal** and leave the map and panel open.

Watch S&D draw one 24 m road, insert a midpoint, raise it 2 cm and restore its height. If you chose Bake, S&D switches to Game stakes, plants Red and checks the pad against the preview. **Stop test** or **Esc** cancels future steps. Edits save as you go. Start the next run on a fresh save.

The panel shows the result. Look for `solo-*.jsonl` in the output folder under `evidence`. This local run checks the editing and baking tools. Sharing, guest permissions and synchronized changes need two PCs.

### Paired multiplayer test

**Windows beta only, two PCs.** Back up first. Use the same numbered beta on the same supported Steam build. Synchronize both PC clocks. Select **Flower Hill**. Choose **Host** for a fresh site or **Host New** if you already have a save. Leave the new site untouched. Wait for a named save and invite one guest. Rejoining the same lobby can reopen a guest project. If either project has points, stop and use a fresh lobby. Leave shared editing off for this automated test. Never clear existing work for a test. Stay on foot with Grade Sticks stowed. Leave automatic Game stakes sync off and Road curves on. Keep both S&D projects and every stake colour empty. The checks cannot prove the whole terrain is untouched.

On both PCs open **Ctrl+M > S&D points > Edit**, then **Ctrl+Shift+F9**. Both players must tick **Share my project this session**. Choose the same Bake option and click **Arm paired test**. Turning project sharing off stops the local test. Keep the map open. The host can wait up to 24 hours, the guest up to five minutes. Once paired, the test has two minutes. Each PC draws a 24 m road, inserts a midpoint, raises it 2 cm and restores its height. Each edit saves. The test waits for both copies between steps.

**Bake once on BOTH PCs** starts unchecked. With both players opted in, the test switches to Game stakes and plants real pads. Unlock Red and Blue and allow the guest to use Blue in **Ctrl+G**. The host plants Red and the guest requests Blue. Both PCs check the resulting pad positions, heights and counts. The test never drives or arms tracking.

**Stop test** or **Esc** cancels further work. Changes remain and late placements are possible. Check both PCs before leaving. Keep each PC's `pair-*.jsonl` in the [output folder](#folders-export-and-import) under `evidence`. Compare the run number, stage and UTC time. A missing or stopped log leaves the result open. Review files before sharing privately. Full **F8** dumps are optional and manual.

### Send or open a multiplayer snapshot

**Experimental.** Use **File**. Opening or exporting a snapshot pauses auto sync on that PC. A `.sdsync` file shows banks, curves, grades, widths, paths, loops, slopes and pad trim without changing stakes or saved settings.

1. **Host** — Open **Ctrl+M > File > Export design**. When **Exported** appears, click **Open share folder**. Send guests only the listed `.sdsync` file.
2. **Guest** — Save the file anywhere. On the same site, choose **Ctrl+M > File > Open snapshot**. Check **Design view MATCH** and compare revisions. **Close snapshot** restores your local view.
3. **After a change** — Send and open a fresh copy. An old revision can still show **MATCH** if only the bank changed. If stakes differ, wait for the game to catch up and check the file. Never use **Plant** to refresh the view.

### Automatic sync on Steam

**Experimental.** Use the same build on the host and guests. Join a Steam game with **Game stakes** selected. **Ctrl+M > File > Auto sync** starts on for the session. The host shares the current design, colour permissions and available original-ground survey with connected S&D guests. No shared folder is needed.

1. As a guest, check **File** for **Synced** and **Design view MATCH**. Compare the revision with the host. A change to the bank or road width should appear even if no stake moved. If stakes differ, the guest temporarily sees their own design until the game's stakes agree.
2. Press **Ctrl+G** and look for **Live host rules**. [Check your colour](#multiplayer-group-owners-ctrlg) before placing stakes.
3. To [compare cut and fill](#compare-quantities-with-the-host), wait for the original survey. Large surveys can take several minutes.

**Did the host move a stake?** Moves, height changes, ramps and Undo should reach everyone through Dirt Town, including players without S&D. A change to banking alone needs a synced design or a fresh snapshot. For Hold Grade, check the baked pad separately.

**After rejoining**, check your player number in **Ctrl+G**. If you paused **Auto sync** and your number changes while the site stays loaded, the old snapshot closes and sync stays paused. Reopen the file or turn **Auto sync** back on. A fresh site load starts with sync on.

You may see your local view briefly while queued updates arrive. On a downloaded custom map, automatic sync can work even when folder names differ. A manual file can still say **Wrong site. Local view.**

**To pause**, turn **Auto sync** off in **File**. Opening or exporting a manual snapshot pauses sync on that PC too. Turn it back on to resume. Leaving restores the guest’s local view. If the connection stays waiting, compare versions and take [F8 reports](#f8-debug-dumps-and-bug-reporting) on both PCs before trying a manual snapshot.

### Multiplayer group owners (`Ctrl+G`)

Open **Ctrl+M > Multiplayer > Group owners** from either design source, even with no point selected. The defaults are **Ctrl+G** for Group owners and **Ctrl+Y** for Redo. The Multiplayer menu shows your current assignments. Press **F1** on the map to check a conflict. Group owners controls wooden stakes. Give access to survey points separately under [Share S&D points](#share-sd-points).

Give each crew a colour and select that colour in Dirt Town for grading. **Checking** controls guest stake edits. Editing also requires a local view.

#### Host setup

1. Press **Ctrl+G** to open the **GROUP OWNERS** panel (works in single player too, to set things up in advance).
2. Turn **Checking: on**. Leave it off to allow guest edits on all colours.
3. For each of the eight colours pick **All** (everyone), **Host** (host only), or toggle players **1–7**. The host
   (player 0) can always edit.
4. Every change is saved to `site_data\<site>\<save>_owners.txt` and copied to `share\<save>_owners.txt` for your guests.

Only the host sees a refusal such as `Group owners: player 2's stick on Blue refused`.

#### Guest permissions

When the host runs S&D, press **Ctrl+G** to check your player number. With automatic sync connected, look for **Live host rules**. For a manual copy, ask the host for the rules file. Put `<save>_owners.txt` in `import\` and click **Read again**. Check the copy with the host after any change. If the copy has a mistake, the clear rules apply and unclear colours are left to the host. If S&D cannot open it, it keeps the last rules it read, or leaves every colour to the host, and tries again.

To edit a bend, wait for your player number. If following the host design, turn off **File > Auto sync** or close the manual snapshot. In Game stakes, your radius, bank and width edits stay on your PC for this session. Changing wooden stakes sends a request to the host. Imports need empty permitted colours. Guest locks, paths and loops also end with the session.

#### Current limitations

- If a guest's stake never appears, ask the host to check for a refusal. The guest may see a timeout without the reason.
- **Host permissions unknown** means no live rules or valid copy. Ask before placing stakes.
- Rules follow session numbers. Check your number again after rejoining.
- Test permissions on a disposable site on Steam 27700264. Reconnect testing is still open.

### Compare quantities with the host

For snapshots, **Export with survey** includes the host's original ground when available. This can add up to 64 MB. **Export design** sends a smaller file. **Quantities LOCAL** uses each PC's own survey.

With either sharing method, open **Quantities** or press **Ctrl+B**. Compare the short code beside **Original HOST**, then compare coverage and totals in the same units. The host’s tolerance applies while viewing. **REMAINING** and **COMPLETE** depend on live ground, so pause grading and refresh before comparing them.

### Check a banked road with a guest

A shared design shows the bank in S&D. Dirt Town’s **Hold Grade** needs a baked pad to follow the bank. Try this on a disposable site.

1. As host, select a banked bend in **Game stakes** with **Road curves** on. Leave one unlocked colour empty. Choose **Bake > Bake roadway to game pad**, review the coverage and confirm. Wait for the new pad colour and count. Stop if the bake is incomplete or the pad cannot be verified.
2. Both players select the **new pad colour** in Dirt Town. Compare the grade grid across the same bend, including which edge is higher. If the grids agree, try Dirt Town’s **Hold Grade** on that colour. To follow the banked road itself instead of the baked pad, [use **Ctrl+T**](#track-together-in-multiplayer).
3. If the pad is missing or the grids differ, stop before grading. Take matching screenshots and press **F8** on both PCs before undoing or changing the road. Include both game builds, S&D editions and versions, the pad colour and the host’s reported count in your [private report](#f8-debug-dumps-and-bug-reporting).

Once you agree on the design and colour, use the [common keys](#common-keys) to inspect the work or [check what is left after a pass](#check-what-is-left-after-a-pass).

## Project files and sharing

To see the host's design during a session, use [multiplayer sync](#multiplayer). To work on your own copy, [export or import a design](#folders-export-and-import). If a saved project is missing, [check the save and its backups](#recover-a-project) before importing anything.

### Where your files live

At game startup, Survey and Design creates `share\`, `import\`, `civil3d\`, `site_data\` and a `README.txt` in `<game folder>\mod_configs\survey_design\` unless you set a custom `output folder`. You can put designs in `import\` before loading a site. On the map, **FILE v > Files** opens the output folder in Explorer.

| Folder or file | What is in it |
|---|---|
| `share\` | Exported designs (`.sdpoints` and `.dtdesign`), snapshots (`.sdsync`) and `<save>_owners.txt` |
| `import\` | Received designs (`.sdpoints`, `.dtdesign`, `.sticks.csv`) and `_owners.txt` files |
| `civil3d\` | LandXML, PNEZD CSV, `.sticks.csv` and original-ground surfaces |
| `site_data\` | Original-ground snapshots, S&D projects and source choices, plus each save's bend radii, banks, loops, ramps, colour locks and multiplayer group owners ([per-save files](#per-save-files)) |
| `map_window.txt` | Where the map window sits, its size, full screen and the folded legend |
| `evidence\` | Test records (`playtest mode`) and the hitch log; only when that setting is on |
| `diagnostics\` | Private status and bookmark files for an optional [test host helper](#debug-recorder) |
| `<game folder>\mod_configs\survey_design.ini` | Settings and key bindings (written on the first run) |

On first launch, S&D moves data from the old mod folder (0.6.0–0.8.0) or copies it from `Documents\Dirt Town Surveys` (through 0.5.0). Keep the output folder with your backups even if you remove the mod.

### Per-save files

Stick ids are only unique within one save, so per-bend settings are kept **per save** in `site_data\<site>\`:

| File | Holds |
|---|---|
| `<save>_points.sdpoints` | Solo project, including names, points, forks, pad joins, widths, locks and saved ramps |
| `<save>_design_source.txt` | The source the solo save opens on |
| `<save>_points.sdpoints.pre-v…-….bak` | A copy from before an upgrade of the project file format |
| `pending/` | Drafts waiting for a named save or kept separate after a conflict |
| `retired/` | Previous projects and settings from confirmed slot reuse |
| `<save>_curve_radii.txt` | The radius you chose for each bend |
| `<save>_curve_bank.txt` | Manual banks, grade break lengths, vertical radii and custom road widths |
| `<save>_road_paths.txt` | Manual road connections, branches and detached sticks |
| `<save>_names.txt` | Custom names from the colour legend |
| `<save>_owners.txt` | Multiplayer group owners ([group owners](#multiplayer-group-owners-ctrlg)) |
| `<save>_loops.txt` | The order of each loop road (see [Loop roads](#loop-roads-ctrlnum7)) |
| `<save>_ramps.txt` | The ramp stretches you applied (see [Ramping part of a road](#ramping-part-of-a-road-ramp)) |
| `<save>_locks.txt` | Which colours you locked in the legend. A multiplayer guest's locks are not written to disk. |

- `<save>` is the save's file name slugged, e.g. `flower_hill.7.save` → `flower_hill_7`.
- Dirt Town sets the save name and timing. Before the first autosave, temporary game stake settings may start with `~unsaved_`.
- When the slot changes, S&D protects any existing destination project and source choice. A slot without settings can inherit older per-map radius and owner files.

### Recover a project

**Starting again on the same map?** If you delete a solo save in Dirt Town and a new game takes its name, S&D checks the game log. When it can verify the deletion and the new game’s first save, it archives the previous project and settings under **retired** and links the new design. An ordinary **Save As** to an occupied slot still protects the destination.

**Seeing an older road after reloading?** Stop before clearing points or saving over the project. A reused save slot can reopen the earlier layout while your new road remains in a separate draft. **Saved project** tells you a file is linked. Check the road numbers and endpoints to see which design opened.

**Bring back a design.** Back up the site folder first. In solo play, choose **S&D points > Edit > File > Import > Recovery**. Look for **Draft** or **Archive** by date. Choose **All files** for older work. Check that you’re on the right terrain.

- Choose **Add** once to preview the element and point counts. Close the panel to leave the design alone.
- Choose **Sure? add** within 10 seconds to add a copy alongside the current design. **Ctrl+Z** undoes the import. The original stays in its folder.

For backup instructions, open **File > How to share** and scroll to **Recover a project**.

1. Check the site, profile, output folder and [active source](#choose-a-design-source). Allow time for Dirt Town to identify the slot.
2. If the layout differs or the project is still a draft, back up the whole `site_data\<site>\` folder, including `pending\` and any `~unsaved_` files. Keep both the draft and the named project. An existing project can take priority over newer unlinked edits.
3. If S&D cancels an edit because the project exists, changed or became unreadable, check disk space, folder permissions, file sync and other running copies. Reopen the site once the file is stable.
4. For a damaged file, close Dirt Town and [restore the matching backup](#upgrade-from-0933). A `.pre-v` copy predates the format upgrade and may lack recent edits.

### Folders, export and import

**S&D points.** Press **Ctrl+E** or choose **File > Export** to save a shareable `.sdpoints` copy in **share** and LandXML and PNEZD files in **civil3d**. Send the project file to preserve point order, heights, names, junctions, road widths, locks and saved ramps. The recipient should use the same map. Project files do not identify the terrain.

Open **S&D points** on the destination map. Put the file in **import** and choose **Edit > File > Import > Add**. Confirm within 10 seconds. **Ctrl+Insert** previews the newest file and a second press confirms. Import appends new elements, assigning free slots as needed. **Ctrl+Z** removes the entire import. Existing elements and wooden stakes stay in place.

You can also add `.dtdesign` and `.sticks.csv` files to an S&D project. Manual stake chains become separate roads. Branches copy the anchor position. Fit the junction in Properties if needed.

**Game stakes.** Use the [share and import folders](#where-your-files-live) to exchange wooden stake designs. You can also [plant an individual S&D pad](#plant-a-project-pad-as-game-stakes) there.

#### Export (`Ctrl+E` or map **FILE v > Export**)

Writes `share\<site>_<date-time>.dtdesign` plus a CAD folder in `civil3d\`. The `.dtdesign` is plain text in game
coordinates, one line per stick:

```text
colour,mode,x,z,y,ground,radius,bank
```

- A `.dtdesign` can include manual paths and branches. Send custom road and leg widths separately so the recipient can enter them in Properties.
- A road stick can have a line directly below it with `grade_length_m` (full length) or `grade_radius_m` (vertical radius). Zero keeps a sharp break. No line means automatic.
- Designs with pads include `pad_max_edge_m`, and closed loops include `loop <colour>` so exported loops round-trip automatically on import. (Older exports without `loop` can be closed after import with `Ctrl+Num7`.) Older mods skip extra lines and use their own defaults. The CAD and `.sticks.csv` files omit these settings.
- Exporting inside full-screen map mode shows a confirmation toast at the top of the map.
- `ground` is the ground under the stick (used for the terrain check), `radius` a bend's chosen radius, `bank` a
  bend's **set** bank %. Empty means "use the default".
- The header says `design v1`, `v2` (radii present) or **`v3`** (set banks present). An older mod refuses a newer
  version and asks to be updated.
- The `.sticks.csv` header is `colour,mode,x,z,elev,radius,bank`.

#### Import (`Ctrl+Insert` or map **FILE v > Import**)

1. Put the file in `import\` (or switch to your `share\` folder directly with **IMPORT FOLDER** / **SHARE FOLDER**) and load the map it was made for (`stakeout from = sticks`).
2. Open the map (**Ctrl+M**) and choose **FILE v > Import**. Use **REFRESH**, **OPEN FOLDER** and **CLOSE** to manage the list. The list shows files from the **last 7 days**, newest first; **ALL FILES** shows older ones too.

3. Each row shows the file's date, site, stick count and a **terrain check**:

   | Check | Meaning |
   |---|---|
   | **same terrain** (green) | The map grid and the ground under its sticks match |
   | **can't tell** | Older file without ground heights, or ground differs a little (dug since?) |
   | **made on another map / other terrain** (red) | Different map, sticks off the map, or ground well off. It will not sit right here |

4. In **Edit**, press **PLANT**. Check which colours it replaces. The button now reads
   **SURE? PLANT**. Press again **within 10 s** to plant. Preview again if the destination stakes changed, including after Undo. The same check applies to the shortcut.

**Ctrl+Insert** skips the list: the first press previews the **newest** file in `import\`, a second press within 10 s
plants it.

- If pad trim differs, **File > Import** shows both values. **Plant** and **Ctrl+Insert** keep your setting. Choose **Apply to all pads** separately to save the file's maximum edge length for every pad, including existing ones. Zero turns trimming off. Undoing an import leaves this setting in place.
- Every colour in the file is cleared and replanted, with its pad/road mode, radii, banks and manual grade breaks. Colours not in the
  file are left alone.
- Sticks within `0.5 m` of another, or past `256` in a colour, are skipped, and the message says how many. Other
  stick edits wait until planting finishes.
- **Ctrl+Insert** with nothing in `import\` opens the folder in Explorer.
- To try it on your own, copy a `.dtdesign` from `share\` into `import\`.
- **Ctrl+Z** undoes the whole import in one step.
- Guests can request imports only into empty permitted colours. Check the result with the host.

#### Import preflight

Before importing, run the read-only preflight tool from the optional tools download (`survey_design-tools` zip, `tools\` folder; needs Python 3). It checks the design without changing it or the save:

```powershell
python tools/dt_preflight.py design.dtdesign --save site.save --extent XMIN ZMIN XMAX ZMAX
```

Use `--help` for options, including `--origin` and `--keep`. `--save` reads existing sticks. Supply `--extent` in game coordinates to check map bounds, because the tool does not decode map extents from saves. Without it the report says that bounds need checking. The tool prints its findings; add `--report report.md` or `--report report.json` to write a report.

## Setup and troubleshooting

### Check your installation

If **Ctrl+M** does nothing, check your edition below, then see [Troubleshooting and FAQ](#troubleshooting-and-faq). For a fresh install, start with [Installation](#installation).

**Offline help.** Use the beta guide supplied with the announcement. The [public 1.5.0.0 PDF](https://srp1612.github.io/dirttown-survey-design/Survey-and-Design-1.5.0.0.pdf) covers the earlier release. Standalone and Complete include `KEYS.txt` beside `README.txt`. For the plugin, look in `mods\survey_design\docs\` inside the ZIP.

#### S&D Complete

[Install Complete](#install-steps) with its built-in [Dirt Town Mod Loader 4.1.7](https://github.com/veilednet/DirtTownModLoader/tree/f60fa7cb5d05145b75dde9f7ba62a5d00a8ec115). To check startup, look in `mods\modloader.log` for `starting built-in survey_design` and `ready: frame 1, ground yes`.

**F10 machine menu.** Mod Loader 4.1.7 turns it on for new installs. If the main menu says **F10 menu off**, close Dirt Town, set `spawner = true` in `mod_configs\mod_loader.ini` and restart. Set it to `false` to keep the menu off. If you changed `spawner menu`, use that key instead of F10.

**Updates and removal.** For full loader removal, first follow the cleanup steps in `README.txt`. Close the game and move Complete's `version.dll` out of the game folder. This removes S&D and its loader together. Other plugins need a compatible loader.

#### Standalone

[Install Standalone](#install-steps). For Nexus mods, follow the author's instructions for playing without Mod Loader. Standalone cannot load plugins from `mods`.

**Updates and removal.** Close the game and move Standalone's `version.dll` out of the game folder. Your settings and survey data stay in place.

### Upgrade from 0.9.3.3

1. [Back up the game save, mod, settings and survey data](#updating-or-switching-editions).
2. [Install one edition](#install-steps). Open a copy of a familiar site. Choose **Game stakes** and check the old heights before you edit, clear a colour or confirm a replacement import. These actions change real stakes.
3. Before driving, open the map (**Ctrl+M** by default), press **F1** and select **Controls & bindings**. Check **HUD key card** and **S&D contour tracking** first. You can use **Pick from list** to change a shortcut without pressing it.

**Two older keys can stay active.** A 0.9.3.3 INI can keep **Numpad .** for the key card (new default **Ctrl+End**) and **Numpad +** for `follow curves` (now **Ctrl+T**). That action now arms [experimental S&D tracking](#sd-contour-tracking-ctrlt) on a selected project road or pad. The blade can move immediately. Use Dirt Town’s Hold Grade for wooden stakes.

**Excavator shortcuts.** Dirt Town still reads the boom, bucket and thumb keys while you hold Ctrl. On the first run, S&D checks these six bindings. It moves an exact match only when the new shortcut is free in S&D. If it’s taken, the old key stays active. Other custom bindings and lists of alternatives stay as saved.

| Action | Old shortcut | New default |
|---|---|---|
| Survey slip | Ctrl+U | **Ctrl+Home** |
| Key card | Ctrl+K in earlier previews | **Ctrl+End** |
| World detail | Ctrl+I | **Ctrl+F2** |
| World overlay | Ctrl+O | **Ctrl+F3** |
| Capture original ground | Ctrl+L | **Ctrl+F4** |
| Preview or confirm import | Ctrl+J | **Ctrl+Insert** |

Hold **Shift** with your world overlay key for see-through lines (**Ctrl+Shift+F3** by default). Check game and other mod bindings separately. If an old radial shortcut uses **V**, it can trigger Look behind. Hold **R** or the right mouse button for the radial menu with the default preset.

**Check the source.** Switching layouts keeps your game stakes. To place one, choose **Game stakes > Edit > Place stick**, pick a colour under **Add to** and left-click open ground. **Ctrl+D** stops placement. **Delete** removes a selected stake.

**Using Save As?** Choose a fresh name. Wait for **Saved project** and check the new slot’s `_points.sdpoints` file. Reusing a name can leave an older project in place even if the game overwrites the save. If you see **Unlinked draft**, [keep both files](#recover-a-project).

**Sharing a PC?** Set a different `output folder` for each profile. Identical site and save names in one folder can share project data.

**Rolling back?** Close the game and keep a copy of newer work. Restore the whole backup together. Restoring only the game save leaves the latest S&D project in place. Editing a bend with 0.9.3.3 can erase custom widths and banks above 30% cross-slope.

### Settings reference

Settings live in `<game folder>\mod_configs\survey_design.ini`. The mod re-reads it about once a second, so changes
usually apply without a restart. Restart after changing the vehicle ZIP folder. Your own values are kept when you update the mod.

| Setting | Default | Range | What it does |
|---|---|---|---|
| `radial key` | `R` | Key binding | Tap to select or hold for the on-foot menu with any mouse preset. |
| `radial mouse` | `right mouse` | `3 button`, `5 button`, `right mouse`, `off` | Choose the [on-foot controls](#on-foot-radial-menu) in **Controls & bindings** after choosing a shortcut cell. Off leaves the radial key active. |
| `select target alternate` | `Mouse3` | Key binding | Select or hold for the radial in 3-button mode. Deselect in right-mouse mode. |
| `clear target alternate` | `Ctrl+Mouse3` | Key binding | Deselect in 3-button mode |
| `select target` | `Mouse4` | Key binding | Select or hold for the radial in 5-button mode |
| `clear target` | `Mouse5` | Key binding | Deselect in 5-button mode |
| `hud corner` | `top left` | `top left`, `top right`, `bottom left`, `bottom right` | Where the survey slip sits |
| `world side slopes` | `on` | `on` / `off` | Show road and pad side slopes in the world overlay. Guidance stays available when hidden. |
| `minimap lines` | `on` | `on` / `off` | Show roads and pads on the [slip minimap](#survey-slip) |
| `world depth` | `on` | `on` / `off` | Depth-tested 3D world overlay hidden behind terrain and machines (`Ctrl+Shift+F3` toggles depth-tested vs. see-through while playing) |
| `readout units` | `metric` | `metric`, `standard` | Global units for the map, survey slip, world overlay and in-game entry |
| `language` | `en` | `en`, `zh-CN`, `fr`, `de` | English, Simplified Chinese preview, French preview or German preview |
| `volume units` | `auto` | `auto`, `m3`, `yd3` | Follow readout units or choose fixed units for cut and fill |
| `edit step` | `0.1` | 0.02–5 m | Height step for Num8 / Num2 (rounded to 0.02 m) |
| `stakeout from` | `sticks` | `sticks`, `design` | `sticks` reads the game's live sticks (needed for game stick editing, import and bake); `design` stakes out from `design file`, view only |
| `design file` | *(empty)* | Path | LandXML, PNEZD, `.dtdesign` or `.sticks.csv` used when `stakeout from = design` (a `.dtdesign` or `.sticks.csv` keeps its bend radii and banks) |
| `road half width` | `4` | 0.5–50 m | Half-width either side of a road centreline for cut/fill, volumes, map tint and the slip's CROSS row |
| `road curves` | `on` | `on` / `off` | Enables curves and rings at bends. Banking, baking, road tracking, forks and pad joins require it. Pad tracking works with it off. A straight S&D road can track with two points. |
| `curve radius` | `15` | 2–1000 m | Starting radius for new bends |
| `curve stick spacing` | `5` | 1–100 m | Distance between numbered rings along a curve |
| `coverage wait s` | `5` | 5 to 60 s | How long S&D tracking waits for the blade to return to the selected surface before turning off |
| `hold grade handover cm` | `15` | `off` or 5–50 cm | Stock dozer with both controls on. How far the Hold Grade and S&D surfaces may be from the blade when one hands over to the other |
| `loader capture cm` | `60.96` | 5–30 cm in 5 cm steps, 60.96 (2 ft) or 91.44 (3 ft) | Maximum height above grade for a wheel loader to engage Hold Grade |
| `off plane tolerance m` | `0.15` | 0.02–2.0 m | Maximum edge deviation before S&D tracking can show OFF PLANE |
| `track target` | `under blade` | `under blade` / `selected` | `under blade` prefers your selection when covered and follows a unique matching S&D road at a shared end. `selected` never changes the selection. |
| `excavator limiter` | `hard` | `off` / `soft` / `hard` | Choose the mode in **Tracking & Bucket Limiter** for the stock digging bucket or supported fixed buckets. Off never brakes. |
| `excavator limiter resume` | `hard` | `hard` / `soft` | Braking mode that `toggle limiter` restores. Saved automatically. |
| `blades follow curves` | `on` | `on` / `off` | Enables the experimental **S&D tracking** option in **Tracking & Bucket Limiter**. Tracking itself starts off on vehicle entry. |
| `bank units` | `degrees` | degrees or percent | Map entry and display for crown and banking. The two bank angle keys below always store degrees. |
| `bank angle deg` | `default` | 0–45° or `default` | Default bank when design speed is off. `default` uses the older setting or 0°. |
| `bank max deg` | `default` | 0–45° or `default` | Upper limit for automatic banking. `default` uses the older setting or about 4.57°. |
| `design speed kmh` | `0` | 0–200 (0 = off) | Auto bank from speed and radius |
| `grade radius m` | `30` | 0–200 m | Vertical radius for S&D surfaces. Zero disables smoothing. |
| `grade length m` | `6` | 0–30 m | Maximum transition length, shortened on short segments. Zero disables smoothing. |
| `bank auto transition` | `on` | `on` / `off` | Smoothly ramps a flat road into banked curves using at least the auto runoff length; `off` starts bank abruptly at the curve PC |
| `bank runoff m` | `20` | 0–500 m | Minimum distance to reach full bank. Zero uses the automatic distance. |
| `bank runoff on tangent` | `1` | 0–1 | Share of the runoff on the straight: 1 = all, 0.67 = two thirds |
| `cut slope` | `2` | 0 = none, up to 20 (run:rise) | Side slope (2 = 2:1) from a road shoulder or pad edge up to the ground where the design is below it; the cut / fill tint, proposed contours and volumes follow it to the daylight line |
| `fill slope` | `2` | 0 = none, up to 20 (run:rise) | Side slope from a road shoulder or pad edge down to the ground where the design is above it |
| `pad max edge m` | `0` | 0 = off, 2–1000 m | Leaves long triangles out of the mod's pad surface. Dirt Town's grade grid and Hold Grade use the original game pad. See [Long triangles](#long-triangles-pad-max-edge-m). |
| `slope reach m` | `15` | 0–100 m | How far past the edge a side slope is followed. A slope stops where it meets the ground (daylight) or at this reach, whichever comes first. One that has not met the ground by the reach is left short (volumes say so) |
| `road width m` | `6` | 0.01–25 m | Default full width for both sources. Set individual road and leg widths in Properties. The map warns below 1 m. |
| `design vehicle` | `haul truck` | haul truck, dump truck, loader, excavator, pickup, dozer (or 1–6), or `mod:` and a loaded vehicle's ID | The machine the map's **Vehicle** button draws to scale and checks bends against. Pick it from the list beside **Vehicle** on the map |
| `vehicle wheelbase m` | `0` | 0.5–30 m, 0 = preset | Front axle to rear axle |
| `vehicle width m` | `0` | 0.5–20 m, 0 = preset | Overall width |
| `vehicle length m` | `0` | 0.5–40 m, 0 = preset | Overall length. It is never set shorter than the wheelbase |
| `vehicle steer deg` | `0` | 5–60 degrees, 0 = preset | Most the front wheels turn. Tightest bend = wheelbase / tan(steer) + width / 2 (articulated haul truck and loader: steer is the hinge angle) |
| `grade ok percent` | `15` | 0.5–100 % | Map **Grades**: legs up to this grade (up or down) show green |
| `grade max percent` | `25` | 0.5–100 % | Legs up to this show amber (at your own risk); steeper show red. It is never set below `grade ok percent` |
| `undo steps` | `50` | 1–500 | **Settings > Units & HUD > Max undo steps**. History clears on loading another save or site. |
| `playtest mode` | `off` | off, benchmark, record, guided, debug | Benchmark logs timings. Record adds events and F8 snapshots. Guided also shows the test panel. [Debug](#debug-recorder) adds automatic recording and bookmarks. |
| `external diagnostics` | `off` | on, off | Write local [session status](#debug-recorder). A multiplayer host in debug mode can also accept bookmark requests. |
| `debug sample hz` | `5` | 1 to 10 | Samples per second around bookmarks and alerts. |
| `debug limit mb` | `64` | 1 to 512 | Budget in MiB for extra debug data per session. Regular events, timings and F8 captures are separate. |
| `async save io` | `off` | off / on | Background file writes and log polling. Let saves finish before quitting. Forcing the game closed can leave the previous file on disk. |
| `survey spacing` | `0.5` | 0.25–10 m | Grid spacing for original-ground capture |
| `origin easting` | `0` | −1,000,000,000 to 1,000,000,000 | Added to easting (`easting = x + origin easting`) |
| `origin northing` | `0` | −1,000,000,000 to 1,000,000,000 | Added to northing (`northing = −z + origin northing`) |
| `vehicle zip folder` | *(empty)* | Local folder path | At startup, list downloaded vehicle definitions in `vehicle_profiles\candidates.json` without installing them. Leave blank to skip. |
| `output folder` | *(empty)* | Folder path | Root for `share\`, `import\`, `civil3d\`, `site_data\`. Empty = `<game folder>\mod_configs\survey_design` |

The vehicle overrides apply to whichever `design vehicle` preset is picked. A value of `0` keeps the preset's own size.

**INI only.** Edit `stakeout from`, `design file`, custom vehicle dimensions and steering, `survey spacing`, origins, `vehicle zip folder`, `output folder`, `playtest mode`, `external diagnostics`, `debug sample hz`, `debug limit mb` and `async save io` in `survey_design.ini`.

**Hitch log.** All active playtest modes log the first 600 frames over 100 ms in `<output folder>\evidence\`. Each record breaks down game and mod time by layer and hook. Later hitches are counted only.

### Troubleshooting and FAQ

**Why does an empty colour still say the stakes are too close?** Dirt Town checks the horizontal gap across all colours. Use **Show on map** to [find the pair and clear the 0.50 m minimum](#why-stakes-need-half-a-metre).

**I drew a road but Hold Grade can’t see it.** Check the highlighted source. [Bake the S&D road into a game pad](#how-do-i-turn-the-lines-into-wooden-stakes), then choose that pad’s colour in Dirt Town. Switching layouts alone leaves the wooden stakes unchanged.

**Why does my approach dip between two good ends?** Check the middle point in **Profile**. On an open road, select a point and use **Ramp** to spread the rise evenly between the ends. On one three-point approach, the last leg climbed **28.9%**. Ramping the road gave it an even **+3.4%**. [Watch the ramp example](#ramping-part-of-a-road-ramp) or mark a shorter stretch to keep the rest unchanged.

**Why does blue shading spill past my pad?** Fill slopes down from the level edge to the ground. At the default **2:1**, each metre of drop takes two metres of horizontal space. Check **Settings > Slopes & Pad trimming**. To compare just the footprint, note your settings, set **Cut slope** and **Fill slope** to **0**, then choose **Quantities > Refresh quantities**. Restore both values and refresh again when you finish.

**How much soil do I need to bring in?** Read **Remaining** under **Quantities**. Subtract the cut you can reuse from the fill you need. For example, **1,883 m³** of fill minus **237 m³** of cut leaves **1,646 m³** to bring in. [Check the survey coverage](#volumes-ctrlb) before planning the haul.

**Will a wider road fix a tight turn?** Check the [vehicle preview](#check-a-turn-before-widening-the-road). If the bend radius is below the vehicle’s minimum, ease the bend first. Widening gives the wheels room but leaves the centreline just as tight.

**My points disappeared.** [Check the source](#choose-a-design-source), then check **Elements** for a hidden road or pad. Switching clears the selection. In Focus view, select a point to see the full overlay again. For save warnings, follow [Recover a project](#recover-a-project).

**Standalone does not appear.** Check `survey_design.log` beside `dirttown.exe` for `S&D frame active` or a message about an unsupported build. [Check the standalone install steps](#standalone) if there is no log.

**The plugin does not appear.** If `modloader.log` says `Native plugins skipped`, [check your game build](#what-you-need). Reinstalling the ZIP cannot fix an unsupported build. Otherwise, check for the Mod Loader banner on the main menu and make sure either
the zip sits directly in `<game folder>\mods\` or `mod.toml` and `survey_design.dll` sit directly in
`<game folder>\mods\survey_design\`, not both. A leftover `mods\survey_design\` folder without the DLL can hide the
zip: delete or rename it once your files have moved. Look for `survey_design` lines in
`<game folder>\mods\modloader.log`.

**Numpad keys do nothing, or turn the camera.** Turn **Num Lock** on.

**A key does nothing, or does something else.** The game or another mod may use the same key. Open **Map > Keys F1 > Controls & bindings** to pick another shortcut. If you cannot open the map, close the game and restore `show map = Ctrl+M` in `mod_configs\survey_design.ini`. An older INI can keep previous bindings.

**I can't see the world overlay, or a colour is missing.** Press **Ctrl+F3**, and check the map legend for a hollow
`(world off)` swatch. If **Map > Survey > World overlay** keeps saying `no camera yet`, report it with the `dt_game: camera` lines from
`survey_design.log` (standalone) or `modloader.log` (Complete or regular plugin).

**My character respawned while I typed a height.** **Backspace** is the game's respawn key. Use **Num-** to delete.

**Editing, import or bake say they need the game's sticks.** Set `stakeout from = sticks` (the default). For **Ctrl+T**, switch to S&D points with **Ctrl+F6** and select an S&D road or pad.

**ELEV shows `--`, or live sticks / the world overlay stopped after a game update.** The mod does not recognise this
game build (or you are off the map). On an unknown build it turns its live features off. Check your edition’s log, report the build and wait for a mod update.

**The stakeout block is missing.** With `stakeout from = design`, `design file` must be the full path of a file
that exists. With `sticks`, the site needs at least one stick.

**Imported sticks vanished.** The game was still in the site and saved over the file. Go to the main menu, then
import again (restore from `backups\` if a tool wrote into the save).

**A pad fills in a corner I wanted left out.** The game draws a pad's outline round the **outside** of its sticks,
so an L-shaped or other concave pad fills its inside corner. Split it into two pads (two colours).

**A switchback road joins its legs with a straight.** The game links a road's sticks by position ([road order](#how-the-game-links-a-roads-sticks-gameroadorder)), so a
deep U can link across its opening. Put each leg in its own colour and tie them with a junction.

**A ring road cuts across the middle or veers off.** Make it a loop road ([Ctrl+Num7](#loop-roads-ctrlnum7)) for the S&D overlay. Game Hold Grade follows the game order.

**A junction will not tie.** It is on the other road's bend or inside its curve, or at its very end. Move it onto a
straight part, as the slip says.

**After a game update.** Check your edition’s log and [the required build](#what-you-need). Standalone stays off on unsupported builds. Mod Loader can skip native plugins entirely. Live stakes, multiplayer permissions and S&D tracking depend on the game build.

**Uninstalling.** For Complete, follow [updates and removal](#sd-complete). For standalone, close the game and move Standalone's `version.dll` out of the game folder. For the regular plugin, close the game and remove the mod ZIP or extracted `mods\survey_design\` folder. Keep your INI and output folder with your saves. Independent layouts and baked project strips live there. Wooden stakes and baked game pads stay in the game save.

### Debug recorder

For a local playtest, set `playtest mode = debug` in `mod_configs\survey_design.ini` before starting Dirt Town. Play normally. S&D records map actions, selections, project saves, frame timings and available machine readings. You can record video separately in Bandicam.

When something looks wrong, **tap Alt+End and release both keys**. The bookmark message appears below the last result, so a refused bake stays readable in the screenshot. Stay in the game and keep playing for five seconds. S&D bookmarks up to 30 seconds before the press and five seconds after it. Once you release the keys, it also requests an [F8 dump](#f8-debug-dumps-and-bug-reporting) with screenshots and game data. You can change `debug bookmark` under **Map > Keys F1 > Controls & bindings**.

Finish typing or changing a key before you use the shortcut. Switching windows or holding Alt for two seconds cancels the pending F8 request. If S&D cannot confirm the dump, check **Esc > Open Dumps Folder**. Press **F8** yourself if the ZIP is missing. Automatic alerts for failed saves, tracking stops and sustained off-plane readings only mark the journal.

Turn recording off when done. Keep dumps and journals private. Journals in `<output folder>\evidence\` can include save names, coordinates and inputs.

**Optional helper for multiplayer test hosts.** Set `external diagnostics = on` in the same INI to let a trusted program on the host PC read `<output folder>\diagnostics\status.json`. While a site is loaded, S&D reports the session role and game and mod builds. Treat a missing status or a heartbeat at least 10 seconds old as unavailable. The host's save identifier can reveal the save name. Use a nickname in chat and keep this folder private.

To accept bookmarks, also set `playtest mode = debug` and host a multiplayer session. Finish typing and release modifier keys. The game can be minimized, but the screenshots then leave out menus and overlays. Ask the affected guest to take their own F8 when the problem occurs.

When `request_id` in the status file has a value, the helper can write that single-use ID as one line in `bookmark.request`. Check the matching ID in `bookmark.result.json`. A queued journal bookmark and a completed F8 dump are separate results. Check the ZIP before trying again, especially on Proton.

This feature uses local files only. The helper handles chat and keeps the tester's note separately. See `docs/EXTERNAL_DIAGNOSTICS.md` in the source repository for the file format. Turn both settings off after testing. **Alt+End** works in debug mode without the helper.

### F8 debug dumps and bug reporting

**F8 is the game's own debug-dump key** (not a mod setting). Press it the moment something goes wrong.

- **Find the ZIP** by date and time under **Esc > OPEN DUMPS FOLDER**. On Windows, look in `%APPDATA%\Dirt Town\<account>\dumps\`.
- **Linux (Proton).** The button may open a tiny Windows file browser showing `C:\`. Note the ZIP name. In your Linux file manager, that drive is `pfx/drive_c` for the copy you launched.
- **Steam install.** Right-click **Dirt Town > Manage > Browse local files**. Go up two levels to `steamapps` and look in `compatdata/5275590`. A **non-Steam shortcut** can use a different numbered folder. Search your Steam libraries’ `steamapps/compatdata` folders for the ZIP name if needed.
- **Inside the numbered folder**, open `pfx/drive_c/users/steamuser/AppData/Roaming/Dirt Town/`. Choose the account you played on and bookmark its `dumps` folder.
- **Inside the ZIP**, use `shot_ui.jpg` for a screenshot with the slip, overlay and map, or `shot.jpg` for the 3D view alone. The ZIP also contains `state.txt` (including the camera), `sticks.toml` (grade sticks) and game logs.
- **S&D log in the ZIP.** On a loaded site, give S&D a few seconds after the game finishes the dump. It adds a short `survey_design.log` in the background, even with playtest mode off. It includes the edition, build, startup checks and shortcuts. When S&D sees the keypress it also records map, machine and camera details where available. The full loader log and debug journal stay separate.
- **Multiplayer reports.** Take both dumps after planting finishes. The excerpt records role, player number, sync state and revision. For each colour it lists mode, count and checksums for positions, heights and IDs. **Design checks** compares the full stake layout, effective engineering settings, road overrides, calculated geometry and original ground. You can compare these without exchanging INIs.
- **If the excerpt is missing**, keep the ZIP. S&D may have failed to start, or the ZIP may have been unavailable for writing. Check the full log from the same launch before restarting. Complete and the regular plugin use `<game folder>\mods\modloader.log`. Standalone uses `<game folder>\survey_design.log`.

**To report a bug**, use the Nexus **Bugs** tab or [open a GitHub issue](https://github.com/SRP1612/dirttown-survey-design/issues).

1. Include your mod version, game build and edition (Complete, standalone or regular plugin). For the plugin, include the loader version from `modloader.log`. State whether the slip showed Game stakes, S&D points or Design file.
2. List the steps, expected result and what happened. Include the exact message if an edit was refused.
3. Keep the original F8 ZIP and log locally. In public posts, share only a screenshot or log excerpt with private details removed.

> [!IMPORTANT]
> The ZIP name can include your Steam account number. Check the contents for account details, folder paths, save names and design coordinates before sharing. Renaming the ZIP changes only its name.

**Optional private evidence.** After reviewing the screenshots and logs, send the matching F8 ZIP and journal privately in a Discord DM to Stickypow2821 (username `stickypow_2821`). Include the dump date and time in your bug report. Keep files and full filenames out of public posts; ask for help without posting files if you cannot send a DM.

## Civil 3D integration

Survey and Design moves surveys and grading designs between Dirt Town and Autodesk Civil 3D (or any CAD tool that reads LandXML 1.2, Esri ASCII DEM grids, and PNEZD point files).

Only the optional scripts need Python 3.8+. You can [export from the game](#exporting-terrain-and-designs) and [bring a design back](#bringing-a-civil-3d-design-back-into-dirt-town) without Python.

### Overview and coordinates

#### What goes each way

1. **Out of Dirt Town:** export the site's original-ground snapshot and your grade sticks in game with **Ctrl+E** (LandXML surfaces, Esri ASCII `.asc` DEM grids, LandXML feature lines, and PNEZD point CSVs), or survey the live ground with `tools\dt_survey.py`.
2. **In Civil 3D:** lay out pads and road centrelines against the site surface using site feature lines.
3. **Back into Dirt Town:**
   - **In game (recommended, no Python needed):** preview and stake out the file with `stakeout from = design`, or convert it with **Ctrl+E** and plant it live with **Ctrl+Insert**.
   - **Direct save write (alternative):** write feature lines or CSVs into a `.save` file with `tools\dt_sticks.py` while the game is closed or at the main menu.

#### In-game tools vs optional Python scripts

- **In-game export and live planting need no Python.** **Ctrl+E**, `stakeout from = design`, and **Ctrl+Insert** are available in every edition. This is the recommended way to export a site and bring a Civil 3D design back in.
- Download the optional Python scripts from the [GitHub tools folder](https://github.com/SRP1612/dirttown-survey-design/tree/main/tools) or the **Civil 3D tools** ZIP on Nexus.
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

### Exporting terrain and designs

Press **Ctrl+E** to export the active layout and any captured original ground. For live terrain, use `tools\dt_survey.py` with a compatible loader.

#### Option 1: in-game export (`Ctrl+E` or map **FILE v > Export**)

With at least one game stake, an S&D point or a loaded `design file`, press **Ctrl+E** or choose **FILE v > Export** on the map (**Ctrl+M**).

Files go under `<game folder>\mod_configs\survey_design\` unless you set `output folder` in `survey_design.ini` (**FILE v > Files** on the map opens it). The following example uses **Game stakes**. S&D writes a `.dtdesign` in `share\` and a timestamped CAD folder. In **S&D points**, the share file is [a separate `.sdpoints` project](#folders-export-and-import) and the CAD design files are LandXML and PNEZD.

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

**Exporting a fresh map with no sticks yet.** Wait until **CAPTURING** finishes on the slip. In solo play, place one S&D point and press **Ctrl+E** to export the captured ground without planting a wooden stake.

#### Option 2: live ground survey (`tools\dt_survey.py`)

**This Python survey tool requires a loader with the kit command interface. Standalone lacks that interface.** `dt_survey.py` reads the **current** ground of a running site through the loader's `mods\kit_cmd.txt` and `mods\modloader.log`. It works on a site with no sticks, and reflects any digging already done.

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

### Importing Dirt Town files into Civil 3D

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

### Drawing and naming feature lines in Civil 3D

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
- **Roads link by position (`GameRoadOrder`):** `stakeout from = design` draws a LandXML road in vertex order, but live game sticks link spatially ([road order](#how-the-game-links-a-roads-sticks-gameroadorder)). Tight switchbacks or U-turns in one colour can cross-link across their legs; split them into two road colours joined at the turn.
- **`0.02 m` height steps and `0.5 m` stick spacing:** grade stick heights snap to `0.02 m` steps, and consecutive vertices within `0.01 m` are merged. The game's stick tool requires `0.5 m` horizontally between sticks: in-game planting (**Ctrl+Insert** / map **IMPORT**) skips sticks closer than `0.5 m`, whereas `dt_sticks.py` warns and writes them into the save.

---

### Exporting from Civil 3D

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

### Bringing a Civil 3D design back into Dirt Town

#### Recommended: preview and plant live in game (no Python, no restart)

##### 1. View-only stakeout (`stakeout from = design`)

To check a Civil 3D design in the world overlay (**Ctrl+F3**) and site map (**Ctrl+M**), measure **Ctrl+B** volumes, or stake it out without changing your sticks (and without the 8-colour or 256-stick game limits on LandXML and PNEZD files), edit `<game folder>\mod_configs\survey_design.ini` while playing:

```ini
stakeout from = design
design file = C:\path\to\design.xml
origin easting = 0
origin northing = 0
```

- Reads LandXML (`.xml`), PNEZD (`.csv` / `.txt`), `.dtdesign`, and `.sticks.csv`.
- Reloads within a second whenever you save `survey_design.ini` or overwrite `design.xml` from Civil 3D.
- View-only: it does not plant grade sticks, so the file is unavailable to game Hold Grade. Switch back to `stakeout from = sticks` for stick editing.

##### 2. Convert and plant as live grade sticks (`Ctrl+E` then `Ctrl+Insert`)

In **Game stakes**, **Ctrl+Insert** and map **FILE v > Import** preview `.dtdesign` and `.sticks.csv` files from `import\` before planting. To convert and plant a Civil 3D `.xml` (or PNEZD `.csv`) without leaving the game:

1. Give each feature line in your file its own colour name (up to 8 colours, one pad or road per colour, at most 256 vertices per colour after `5 m` arc splitting).
2. Set `stakeout from = design` and `design file = C:\path\to\design.xml` in `survey_design.ini` (with matching `origin easting` and `origin northing`) and check **Design file** on the map. If **S&D points** is highlighted, switch to the configured source first.
3. Press **Ctrl+E** (or **FILE v > Export** on the map). The mod converts the loaded design to game coordinates and writes `share\<site>_<YYYYMMDD-HHMMSS>.dtdesign`.
4. Choose **FILE v > Files** on the map (**Ctrl+M**) and copy that newest `.dtdesign` from `share\` into `import\`.
5. Set `stakeout from = sticks` in `survey_design.ini` and save. Confirm that **Game stakes** is highlighted before importing.
6. Press **Ctrl+Insert** twice within 10 seconds (or choose **Edit > FILE v > Import** on the map, check that it says **same terrain**, and click **PLANT** > **SURE? PLANT**). The sticks plant through the game's stick tool; **Ctrl+Z** undoes the whole import in one step.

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

### Troubleshooting Civil 3D tools

- **`dt_survey.py` says the game did not take the commands:** load a site and unpause the game, then run it again.
- **Imported sticks vanished after loading the save:** the game was still inside the site when `dt_sticks.py` ran and saved over the file on exit. Exit to the main menu (or close the game), restore from `backups\` if needed, and run the import again.
- **`dt_sticks.py` says `stick section not found exactly once`:** the save format may have changed in a new game build. Use the in-game route (`stakeout from = design`, **Ctrl+E**, then **Ctrl+Insert**) instead.
- **Sticks are refused for being `100000 m or more out`, or land in the wrong place:** check that `origin easting` and `origin northing` in `survey_design.ini` match `--origin E0 N0` on `dt_survey.py` and `dt_sticks.py`, and that you did not pass an `easting,northing` headered CSV directly to the in-game loader.

## Command reference

[Everyday keys](#common-keys) · [Change a binding](#change-keys) · [Default shortcuts](#default-shortcuts)

### Additional commands

<!-- BEGIN generated action bindings -->
Assign these under **Map > Settings > Controls & bindings**. Use panel commands with their panel open. Aim at the desired entry for pointer actions. For two-press tools, mark the start and end with the same button.

#### Field

| Default | Setting | Action |
|---|---|---|
| none | `world depth toggle` | Toggle depth or see-through |
| none | `volume detail` | Toggle cut and fill detail |
| none | `grade transition up` | Grade transition up |
| none | `grade transition down` | Grade transition down |
| none | `to ground` | Snap selected point to ground |
| none | `to road surface` | Snap selected point to road surface |
| none | `to road centre` | Snap selected point to road centre |
| none | `road width increase` | Road width increase |
| none | `road width decrease` | Road width decrease |
| none | `leg width increase` | Leg width increase |
| none | `leg width decrease` | Leg width decrease |
| Ctrl+Alt+PageDown | `key card next` | Next page of shortcuts |
| Ctrl+Alt+PageUp | `key card previous` | Previous page of shortcuts |
| none | `open controls` | Open Controls & bindings |

#### Map

| Default | Setting | Action |
|---|---|---|
| none | `map zoom in` | Map zoom in |
| none | `map zoom out` | Map zoom out |
| none | `map pan west` | Map pan west |
| none | `map pan east` | Map pan east |
| none | `map pan north` | Map pan north |
| none | `map pan south` | Map pan south |
| none | `vehicle turn left` | Vehicle turn left |
| none | `vehicle turn right` | Vehicle turn right |
| none | `map primary` | Select or place at pointer |
| none | `map secondary` | Context menu or cancel at pointer |
| none | `map middle` | Finish drawing at pointer |
| none | `map add selection` | Toggle selection at pointer |
| none | `map ramp mark` | Mark ramp start or end at pointer |
| none | `map snap cycle` | Map snap cycle |
| none | `map cancel` | Map cancel |
| none | `map finish` | Map finish |
| none | `map undo point` | Map undo point |
| none | `map focus mode` | Map focus mode |
| none | `map key reference` | Map key reference |
| none | `menu pads` | Bake menu |
| none | `menu layers` | Menu layers |
| none | `menu draw` | Menu draw |
| none | `map fullscreen` | Toggle full screen |
| none | `map settings` | Map settings |
| none | `map previous view` | Map previous view |
| none | `map next view` | Map next view |
| none | `map follow me` | Centre on me |
| none | `map fit` | Fit design to map |
| none | `map edit` | Toggle View / Edit |
| none | `map profile` | Map profile |
| none | `map check design` | Map check design |
| none | `map survey` | Map survey |
| none | `map place point` | Map place point |
| none | `map move all` | Map move all |
| none | `map drag point` | Move point or selection in two presses |
| none | `map box select` | Box selection in two presses |

#### Drawing

| Default | Setting | Action |
|---|---|---|
| none | `draw new road` | Draw new road |
| none | `draw new pad` | Draw new pad |

#### Measure

| Default | Setting | Action |
|---|---|---|
| none | `measure points` | Measure points |

#### Layers

| Default | Setting | Action |
|---|---|---|
| none | `layer contours` | Layer contours |
| none | `layer satellite` | Layer satellite |
| none | `layer proposed` | Layer proposed |
| none | `layer grades` | Layer grades |
| none | `layer cut fill` | Layer cut fill |
| none | `layer vehicles` | Layer vehicles |

#### Passes

| Default | Setting | Action |
|---|---|---|
| Alt+, | `pass previous` | Previous dig pass |
| Alt+. | `pass next` | Next dig pass |

#### Settings

| Default | Setting | Action |
|---|---|---|
| none | `cycle world side slopes` | Cycle world side slopes |

#### Radial

| Default | Setting | Action |
|---|---|---|
| none | `radial choose` | Radial choose |
| none | `radial clear` | Radial clear |
| none | `radial cancel` | Radial cancel |
| none | `radial place` | Radial place |
| none | `radial wheel up` | Radial increase or next page |
| none | `radial wheel down` | Radial decrease or previous page |
| none | `radial confirm colour` | Radial confirm colour |

<details><summary>Commands shown only when assigned</summary>

If your setup already uses one of these shortcuts, it still works. Clearing its last binding removes the row from Controls & bindings.

| Default | Setting | Action |
|---|---|---|
| none | `map legend fold` | Map / Map legend fold |
| none | `map legend next` | Map / Map legend next |
| none | `map legend previous` | Map / Map legend previous |
| none | `menu file` | Map / Menu file |
| none | `menu measure` | Map / Menu measure |
| none | `menu elements` | Map / Menu elements |
| none | `menu quantities` | Map / Menu quantities |
| none | `menu ramp` | Map / Menu ramp |
| none | `menu more` | Map / Menu more |
| none | `map undo` | Map / Map undo |
| none | `map redo` | Map / Map redo |
| none | `map view` | Map / Map view |
| none | `map game stakes` | Map / Switch to configured source |
| none | `map design points` | Map / Switch to S&D points |
| none | `map cut fill` | Map / Map cut fill |
| none | `map add target` | Map / Map add target |
| none | `map road or pad` | Map / Map road or pad |
| none | `map delete` | Map / Map delete |
| none | `map cancel edit` | Map / Map cancel edit |
| none | `profile lower` | Map / Profile lower |
| none | `profile raise` | Map / Profile raise |
| none | `survey close` | Map / Survey close |
| none | `help close` | Map / Help close |
| none | `keys close` | Map / Keys close |
| none | `vehicle pin` | Map / Vehicle pin |
| none | `vehicle align` | Map / Vehicle align |
| none | `vehicles fallback` | Map / Vehicles fallback at pointer |
| none | `plant colour` | Map / Plant colour at pointer |
| none | `element pick` | Map / Element pick at pointer |
| none | `map add colour` | Map / Map add colour at pointer |
| none | `map add element` | Map / Map add element at pointer |
| none | `check show finding` | Map / Check show finding at pointer |
| none | `map overlap pick` | Map / Map overlap pick at pointer |
| none | `bank fold` | Map / Bank fold |
| none | `bank dock` | Map / Bank dock |
| none | `bank reset size` | Map / Bank reset size |
| none | `properties dock` | Map / Properties dock |
| none | `profile cross-section` | Map / Toggle road cross-section |
| none | `profile previous station` | Map / Previous cross-section station |
| none | `profile next station` | Map / Next cross-section station |
| none | `profile pick` | Map / Profile pick |
| none | `legend zoom` | Map / Legend zoom |
| none | `legend select` | Map / Legend select |
| none | `legend world` | Map / Legend world |
| none | `legend menu` | Map / Legend menu |
| none | `map drag and snap` | Map / Move and snap in two presses |
| none | `map drag design` | Map / Move design in two presses |
| none | `map box add` | Map / Add a box in two presses |
| none | `report whole project` | Report / Report whole project |
| none | `report road section` | Report / Report road section |
| none | `report refresh` | Report / Report refresh |
| none | `report close` | Report / Report close |
| none | `vehicles rescan` | Vehicles / Vehicles rescan |
| none | `vehicles use current` | Vehicles / Vehicles use current |
| none | `vehicles close` | Vehicles / Vehicles close |
| none | `vehicles select row` | Vehicles / Vehicles select row at pointer |
| none | `copy toggle colour` | Transfer / Copy toggle colour at pointer |
| none | `copy to design` | Transfer / Copy to design |
| none | `plant toggle element` | Transfer / Plant toggle element at pointer |
| none | `plant in game` | Transfer / Plant in game |
| none | `selection remove row` | Transfer / Selection remove row at pointer |
| none | `selection set all` | Transfer / Selection set all |
| none | `selection offset` | Transfer / Selection offset |
| none | `properties more tools` | Selection / Properties more tools |
| none | `properties move here` | Selection / Properties move here |
| none | `properties snap curve` | Selection / Properties snap curve |
| none | `properties snap edge` | Selection / Properties snap edge |
| none | `properties place curve points` | Selection / Properties place curve points |
| none | `properties loop` | Selection / Properties loop |
| none | `properties swap next` | Selection / Properties swap next |
| none | `selection previous` | Selection / Selection previous |
| none | `selection next` | Selection / Selection next |
| none | `selection nearest` | Selection / Selection nearest |
| none | `selection ground` | Selection / Selection ground |
| none | `selection snap curve` | Selection / Selection snap curve |
| none | `selection snap edge` | Selection / Selection snap edge |
| none | `selection to road` | Selection / Selection to road |
| none | `selection centre` | Selection / Selection centre |
| none | `selection level` | Selection / Selection level |
| none | `selection move here` | Selection / Selection move here |
| none | `selection ramp` | Selection / Selection ramp |
| none | `selection loop` | Selection / Selection loop |
| none | `selection manual path` | Selection / Selection manual path |
| none | `selection connect` | Selection / Selection connect |
| none | `selection unlink` | Selection / Selection unlink |
| none | `selection tracking` | Selection / Selection tracking |
| none | `selection dig passes` | Selection / Selection dig passes |
| none | `selection world` | Selection / Selection world |
| none | `selection depth` | Selection / Selection depth |
| none | `selection detail` | Selection / Selection detail |
| none | `selection hud` | Selection / Selection hud |
| none | `selection owners` | Selection / Selection owners |
| none | `draw colour` | Drawing / Draw colour |
| none | `draw select colour` | Drawing / Draw select colour at pointer |
| none | `draw snap` | Drawing / Draw snap |
| none | `draw grid` | Drawing / Draw grid |
| none | `pad decrease dimension` | Drawing / Pad decrease dimension at pointer |
| none | `pad edit dimension` | Drawing / Pad edit dimension at pointer |
| none | `pad apply dimension` | Drawing / Pad apply dimension |
| none | `pad increase dimension` | Drawing / Pad increase dimension at pointer |
| none | `pad rotate left` | Drawing / Pad rotate left |
| none | `pad angle` | Drawing / Pad angle |
| none | `pad apply rotation` | Drawing / Pad apply rotation |
| none | `pad rotate right` | Drawing / Pad rotate right |
| none | `pad freeform` | Drawing / Pad freeform |
| none | `pad height mode` | Drawing / Pad height mode |
| none | `draw undo` | Drawing / Draw undo |
| none | `draw finish` | Drawing / Draw finish |
| none | `draw cancel` | Drawing / Draw cancel |
| none | `draw precision` | Drawing / Draw precision |
| none | `lock length` | Drawing / Lock length |
| none | `lock grade` | Drawing / Lock grade |
| none | `lock elevation` | Drawing / Lock elevation |
| none | `lock bearing` | Drawing / Lock bearing |
| none | `draw apply lock` | Drawing / Draw apply lock |
| none | `draw decrease` | Drawing / Decrease active precision lock |
| none | `draw increase` | Drawing / Increase active precision lock |
| none | `draw level` | Drawing / Draw level |
| none | `draw reverse` | Drawing / Draw reverse |
| none | `draw offset left` | Drawing / Draw offset left |
| none | `draw offset right` | Drawing / Draw offset right |
| none | `draw offset distance` | Drawing / Draw offset distance |
| none | `draw colour auto` | Drawing / Draw colour auto |
| none | `draw previous grid` | Drawing / Draw previous grid |
| none | `pad reset dimension` | Drawing / Pad reset dimension at pointer |
| none | `pad reset angle` | Drawing / Pad reset angle |
| none | `map stop placing` | Drawing / Map stop placing |
| none | `pad previous height` | Drawing / Pad previous height |
| none | `draw type lock` | Drawing / Draw type lock at pointer |
| none | `draw previous offset` | Drawing / Draw previous offset |
| none | `pad auto length` | Joins / Pad auto length |
| none | `pad shorter` | Joins / Pad shorter |
| none | `pad longer` | Joins / Pad longer |
| none | `pad detach` | Joins / Pad detach |
| none | `pad join target` | Joins / Pad join target at pointer |
| none | `pad show joined road` | Joins / Pad show joined road at pointer |
| none | `pad fit join` | Joins / Pad fit join at pointer |
| none | `junction type` | Joins / Junction type at pointer |
| none | `detach fitted join` | Joins / Detach fitted join at pointer |
| none | `fork auto` | Joins / Fork auto at pointer |
| none | `fork shorter` | Joins / Fork shorter at pointer |
| none | `fork longer` | Joins / Fork longer at pointer |
| none | `fork detach` | Joins / Fork detach at pointer |
| none | `sync automatic` | File / Sync automatic |
| none | `sync export design` | File / Sync export design |
| none | `sync export survey` | File / Sync export survey |
| none | `sync share folder` | File / Sync share folder |
| none | `sync open snapshot` | File / Sync open snapshot |
| none | `sync close snapshot` | File / Sync close snapshot |
| none | `file export` | File / File export |
| none | `file import` | File / File import |
| none | `file folder` | File / File folder |
| none | `file help` | File / File help |
| none | `element rename` | Element Menu / Element rename |
| none | `element save name` | Element Menu / Element save name |
| none | `element clear name` | Element Menu / Element clear name |
| none | `element select all` | Element Menu / Element select all |
| none | `element move` | Element Menu / Element move |
| none | `element bake` | Element Menu / Element bake |
| none | `element display colour` | Element Menu / Element display colour at pointer |
| none | `element delete` | Element Menu / Element delete |
| none | `element keep` | Element Menu / Element keep |
| none | `element zoom` | Element Menu / Element zoom |
| none | `element map visibility` | Element Menu / Element map visibility |
| none | `element world visibility` | Element Menu / Element world visibility |
| none | `element lock` | Element Menu / Element lock |
| none | `element path mode` | Element Menu / Element path mode |
| none | `measure road` | Measure / Measure road |
| none | `measure stop` | Measure / Measure stop |
| none | `quantities unfinished` | Quantities / Quantities unfinished |
| none | `quantities tolerance` | Quantities / Quantities tolerance |
| none | `quantities refresh` | Quantities / Quantities refresh |
| none | `quantities report` | Quantities / Quantities report |
| none | `quantities previous tolerance` | Quantities / Quantities previous tolerance |
| none | `layer interval` | Layers / Next contour interval |
| none | `layer detail` | Layers / Layer detail |
| none | `layer lines` | Layers / Layer lines |
| none | `layer curves` | Layers / Layer curves |
| none | `layer bank diagram` | Layers / Layer bank diagram |
| none | `layer reference surface` | Layers / Layer reference surface |
| none | `layer shade` | Layers / Layer shade |
| none | `layer band` | Layers / Layer band |
| none | `layer cut fill lines` | Layers / Layer cut fill lines |
| none | `layer vehicle` | Layers / Layer vehicle |
| none | `layer vehicle type` | Layers / Layer vehicle type |
| none | `layer swept path` | Layers / Layer swept path |
| none | `layer flip route` | Layers / Layer flip route |
| none | `layer follow road` | Layers / Layer follow road |
| none | `layer terrain opacity` | Layers / Layer terrain opacity |
| none | `layer design opacity` | Layers / Layer design opacity |
| none | `layer label opacity` | Layers / Layer label opacity |
| none | `layer previous interval` | Layers / Layer previous interval |
| none | `layer previous detail` | Layers / Layer previous detail |
| none | `layer previous shade` | Layers / Layer previous shade |
| none | `layer previous band` | Layers / Layer previous band |
| none | `layer previous vehicle` | Layers / Layer previous vehicle |
| none | `layer previous opacity` | Layers / Layer previous opacity at pointer |
| none | `ramp from` | Ramp / Ramp from |
| none | `ramp to` | Ramp / Ramp to |
| none | `ramp apply` | Ramp / Ramp apply |
| none | `ramp clear` | Ramp / Ramp clear |
| none | `ramp saved row` | Ramp / Ramp saved row at pointer |
| none | `more curve points` | More / More curve points |
| none | `more swap next` | More / More swap next |
| none | `more bake bank` | More / More bake bank |
| none | `more loop road` | More / More loop road |
| none | `more clear colour` | More / Clear colour (confirm twice) |
| none | `more clear all` | More / Clear all (confirm twice) |
| none | `bake help` | Bake / Bake help |
| none | `bake show fault` | Bake / Bake show fault |
| none | `bake adjust ends` | Bake / Bake adjust ends |
| none | `bake dismiss fault` | Bake / Bake dismiss fault |
| none | `bake switch edit` | Bake / Bake switch edit |
| none | `bake confirm colour` | Bake / Bake confirm colour at pointer |
| none | `bake cancel` | Bake / Bake cancel |
| none | `bake subdivide` | Bake / Bake subdivide |
| none | `bake section` | Bake / Bake section |
| none | `bake selected` | Bake / Bake selected |
| none | `bake design pad` | Bake / Bake design pad |
| none | `bake game pad` | Bake / Bake game pad |
| none | `bake roadway` | Bake / Bake roadway |
| none | `import local` | Import / Import local |
| none | `import share` | Import / Import share |
| none | `import recent` | Import / Import recent |
| none | `import all` | Import / Import all |
| none | `import refresh` | Import / Import refresh |
| none | `import folder` | Import / Import folder |
| none | `import close` | Import / Import close |
| none | `import apply all pads` | Import / Import apply all pads |
| none | `import selected file` | Import / Import selected file at pointer |
| none | `point continue` | Point Menu / Point continue |
| none | `point break link` | Point Menu / Point break link |
| none | `point break same colour` | Point Menu / Point break same colour |
| none | `point branch same colour` | Point Menu / Point branch same colour |
| none | `point split road` | Point Menu / Point split road |
| none | `point start branch` | Point Menu / Point start branch |
| none | `point lock` | Point Menu / Point lock |
| none | `point connect` | Point Menu / Point connect |
| none | `point unlink` | Point Menu / Point unlink |
| none | `point ramp from` | Point Menu / Point ramp from |
| none | `point ramp to` | Point Menu / Point ramp to |
| none | `point ramp apply` | Point Menu / Apply marked ramp from point menu |
| none | `point select road` | Point Menu / Select entire road from point menu |
| none | `point auto snap` | Point Menu / Point auto snap |
| none | `point cap` | Point Menu / Cap or uncap endpoint |
| none | `point detach junction` | Point Menu / Point detach junction |
| none | `point raise` | Point Menu / Point raise |
| none | `point lower` | Point Menu / Point lower |
| none | `point ground` | Point Menu / Point ground |
| none | `point level selection` | Point Menu / Point level selection |
| none | `point level colour` | Point Menu / Point level colour |
| none | `point delete` | Point Menu / Point delete |
| none | `point zoom` | Point Menu / Point zoom |
| none | `point deselect` | Point Menu / Point deselect |
| none | `properties fold` | Properties / Properties fold |
| none | `properties pad outline` | Properties / Properties pad outline |
| none | `properties lower metre` | Properties / Properties lower metre |
| none | `properties lower` | Properties / Properties lower |
| none | `properties raise` | Properties / Properties raise |
| none | `properties raise metre` | Properties / Properties raise metre |
| none | `properties narrow` | Properties / Properties narrow at pointer |
| none | `properties widen` | Properties / Properties widen at pointer |
| none | `properties smaller bend` | Properties / Properties smaller bend |
| none | `properties bigger bend` | Properties / Properties bigger bend |
| none | `properties bank down` | Properties / Properties bank down |
| none | `properties bank up` | Properties / Properties bank up |
| none | `properties smooth bank` | Properties / Properties smooth bank |
| none | `properties grade down` | Properties / Properties grade down |
| none | `properties grade up` | Properties / Properties grade up |
| none | `properties auto grade` | Properties / Properties auto grade |
| none | `properties west` | Properties / Properties west |
| none | `properties north` | Properties / Properties north |
| none | `properties south` | Properties / Properties south |
| none | `properties east` | Properties / Properties east |
| none | `properties level first` | Properties / Properties level first |
| none | `properties level mean` | Properties / Properties level mean |
| none | `properties apply grade` | Properties / Properties apply grade |
| none | `properties ground` | Properties / Properties ground |
| none | `properties remove` | Properties / Properties remove |
| none | `properties apply ramp` | Properties / Properties apply ramp |
| none | `calibration test boom` | Calibration / Calibration test boom |
| none | `calibration start boom` | Calibration / Calibration start boom |
| none | `calibration automatic` | Calibration / Calibration automatic |
| none | `calibration record extents` | Calibration / Calibration record extents |
| none | `calibration back` | Calibration / Calibration back |
| none | `calibration sweep and track` | Calibration / Calibration sweep and track |
| none | `calibration record ends` | Calibration / Calibration record ends |
| none | `calibration record positions` | Calibration / Calibration record positions |
| none | `calibration record row` | Calibration / Calibration record row at pointer |
| none | `calibration zero row` | Calibration / Calibration zero row at pointer |
| none | `calibration midpoint` | Calibration / Calibration midpoint |
| none | `calibration previous` | Calibration / Calibration previous |
| none | `calibration next` | Calibration / Next axis, skip or review |
| none | `calibration review` | Calibration / Calibration review |
| none | `calibration edit axis` | Calibration / Calibration edit axis at pointer |
| none | `calibration save` | Calibration / Calibration save |
| none | `calibration apply and track` | Calibration / Calibration apply and track |
| none | `calibration check mount` | Calibration / Calibration check mount |
| none | `calibration add vehicle` | Calibration / Calibration add vehicle |
| none | `calibration read joints` | Calibration / Calibration read joints |
| none | `calibration guidance` | Calibration / Calibration guidance |
| none | `calibration close` | Calibration / Calibration close |
| none | `inspector observe` | Inspector / Inspector observe |
| none | `inspector reset` | Inspector / Inspector reset |
| none | `inspector export` | Inspector / Inspector export |
| none | `inspector close` | Inspector / Inspector close |
| none | `inspector joints` | Inspector / Inspector joints |
| none | `inspector controls` | Inspector / Inspector controls |
| none | `inspector inputs` | Inspector / Inspector inputs |
| none | `owners close` | Owners / Owners close |
| none | `owners checking` | Owners / Owners checking |
| none | `owners all` | Owners / Owners all at pointer |
| none | `owners host` | Owners / Owners host at pointer |
| none | `owners player` | Owners / Owners player at pointer |
| none | `owners reload` | Owners / Owners reload |
| none | `pass scan` | Passes / Pass scan |
| none | `pass clear` | Passes / Pass clear |
| none | `pass finished grade` | Passes / Pass finished grade |
| none | `pass starting offset` | Passes / Pass starting offset |
| none | `pass show working` | Passes / Pass show working |
| none | `pass show finished` | Passes / Pass show finished |
| none | `picker close` | Machines / Picker close |
| none | `picker enter machine` | Machines / Picker enter machine at pointer |
| none | `slip more` | Machines / Show more or less on the slip |
| none | `cycle excavator limiter` | Settings / Cycle excavator limiter |
| none | `cycle track target` | Settings / Cycle track target |
| none | `cycle hold grade handover cm` | Settings / Cycle hold grade handover cm |
| none | `cycle loader capture cm` | Settings / Cycle loader capture cm |
| none | `cycle bank units` | Settings / Cycle crown and bank units |
| none | `cycle readout units` | Settings / Cycle readout units |
| none | `cycle language` | Settings / Cycle language |
| none | `cycle volume units` | Settings / Cycle volume units |
| none | `cycle hud corner` | Settings / Cycle hud corner |
| none | `cycle design vehicle` | Settings / Cycle design vehicle |
| none | `cycle minimap lines` | Settings / Cycle minimap lines |
| none | `cycle road curves` | Settings / Cycle road curves |
| none | `cycle blades follow curves` | Settings / Allow or disable S&D tracking |
| none | `cycle bank auto transition` | Settings / Cycle bank auto transition |
| none | `edit setting edit step` | Settings / Edit edit step |
| none | `edit setting undo steps` | Settings / Edit max undo steps (1-500) |
| none | `edit setting road half width` | Settings / Edit grading half-width |
| none | `edit setting curve radius` | Settings / Edit default curve radius |
| none | `edit setting curve stick spacing` | Settings / Edit curve stick spacing |
| none | `edit setting coverage wait s` | Settings / Edit coverage wait |
| none | `edit setting off plane tolerance m` | Settings / Edit off-plane tolerance |
| none | `edit setting bank angle deg` | Settings / Edit default bank |
| none | `edit setting bank max deg` | Settings / Edit max auto bank |
| none | `edit setting design speed kmh` | Settings / Edit design speed |
| none | `edit setting grade radius m` | Settings / Edit grade radius |
| none | `edit setting grade length m` | Settings / Edit max grade length |
| none | `edit setting bank runoff m` | Settings / Edit bank runoff |
| none | `edit setting bank runoff on tangent` | Settings / Edit runoff on tangent |
| none | `edit setting cut slope` | Settings / Edit cut slope |
| none | `edit setting fill slope` | Settings / Edit fill slope |
| none | `edit setting slope reach m` | Settings / Edit slope reach |
| none | `edit setting pad max edge m` | Settings / Edit pad max edge |
| none | `edit setting grade ok percent` | Settings / Edit grade ok limit |
| none | `edit setting grade max percent` | Settings / Edit grade max limit |
| none | `guide skip` | Guided Test / Skip guide step |
| none | `guide next` | Guided Test / Next guide step |
| none | `height digit 0` | Height Entry / Height digit 0 |
| none | `height digit 1` | Height Entry / Height digit 1 |
| none | `height digit 2` | Height Entry / Height digit 2 |
| none | `height digit 3` | Height Entry / Height digit 3 |
| none | `height digit 4` | Height Entry / Height digit 4 |
| none | `height digit 5` | Height Entry / Height digit 5 |
| none | `height digit 6` | Height Entry / Height digit 6 |
| none | `height digit 7` | Height Entry / Height digit 7 |
| none | `height digit 8` | Height Entry / Height digit 8 |
| none | `height digit 9` | Height Entry / Height digit 9 |
| none | `height decimal` | Height Entry / Height decimal |
| none | `height sign` | Height Entry / Height sign |
| none | `height delete` | Height Entry / Height delete |
| none | `height cancel` | Height Entry / Height cancel |
| none | `height accept` | Height Entry / Height accept |

</details>

<!-- END generated action bindings -->
