# Survey and Design 1.4.0.1: keys

Survey and Design 1.4.0.1 requires Dirt Town 0.2.0 public build 8bc760ee0dcf (Steam 27535554). Complete includes Mod Loader 4.1.7 with its F10 machine menu enabled on fresh installs. Standalone uses the in-game station.

**Guest placement (experimental).** With the host’s permission, open **Ctrl+M > Game stakes**, turn off **File > Auto sync**, close any snapshot and choose **Edit**. [Check one stake together](GUIDE.md#guest-experience). **Esc** stops pending work. Interrupted moves can leave a duplicate stake. Check both PCs and reload before editing again. Ask the host to split roads.

**Upgrading?** The old **Ctrl+Shift+End** slip default moves to **Ctrl+Shift+Home** if free. Custom bindings stay in place.

By default, **Ctrl+End** shows your current bindings and **Ctrl+M** opens the map. With the map focused, **F1**, **?** or **KEYS** opens the map controls. Turn **Num Lock** on for keypad edits.

To rebind a shortcut, open **Map > Keys F1 > Controls & bindings**. Choose the keyboard, mouse or joystick cell for an action, press and release the shortcut, then choose **Save**. **Esc** stops listening. The editor captures normal game input until you release the shortcut. Use **Pick from list** to avoid pressing a key. Use **Default** or **Clear** and save to reset or disable that action. The map always needs a shortcut. [Changing keys and using multiple shortcuts](GUIDE.md#change-keys)

**Joystick or controller (experimental).** In **Controls & bindings**, select **follow curves** for contour tracking, choose **Joystick / controller**, press and release a spare button, then **Save**. Repeat for **nearest stake** to select a nearby point from the cab. Your keyboard shortcuts still work. Dirt Town can also react to the button, so use one that is free in the game. **Clear** beside a button in the list removes it at once. Shortcuts used by two S&D actions are red. [Find duplicates](GUIDE.md#duplicate-shortcuts). [Supported inputs and setup](GUIDE.md#joysticks-and-controllers)

**[Machine Inspector](GUIDE.md#machine-inspector) (experimental, solo only).** Press **Alt+I** while seated. Choose **Observe**, sample with **F8**, then press **Alt+I** to review and export before closing.

**[Switch machines in solo play](GUIDE.md#switch-machines-in-solo-play) (experimental).** Park, stow Grade Sticks and close panels. **Alt+V** opens the list. Switching ends S&D tracking. Distant switches can snap the chase camera to the new machine.

Open **Map > Settings > Controls & bindings** for **Common & assigned**. Search by action, shortcut or device, or choose **All actions**. Rarely used actions appear only if you already assigned them. Select the keyboard, mouse or joystick cell, press and release the input, then save. Other columns stay assigned. **Ctrl+Alt+PageDown** and **Ctrl+Alt+PageUp** page through Ctrl+End. With the main map closed, **Ctrl+=** and **Ctrl+-** zoom the visible minimap.

## Radial quick start

**Test a copy of an old save.** [Back up the save and project together](GUIDE.md#upgrade-from-0933). Restoring the game save alone leaves the latest project in place.

Stow **Grade Sticks**. They always edit wooden stakes. **Game stakes** changes real stakes and supports Hold Grade and multiplayer. **Shared points beta.** Joining over Steam can automatically share existing roads and pads with other beta players, even in **Game stakes** with Auto sync off. Use a disposable project with no private designs. Back up first. Read BETA.txt before joining. Other players can track your designs. Only you can edit them. **Ctrl+F6** switches layouts without copying points. Check the slip with **Ctrl+Home**.

**Start on the map.** In **S&D points**, choose **Edit > Add to > New road**. Click three points and press **Enter**. Switch to **View > Layers > Vehicle** to [check the turn](GUIDE.md#check-a-turn-before-widening-the-road). Try a larger radius if the bend is too tight. [First road walkthrough](GUIDE.md#your-first-road-on-the-map)

**Start on foot.**

1. On foot with the map closed in **S&D points**, hold **R**, point to **Place** and release. Left-click **New** to start a road at your feet.
2. Walk a few metres, repeat **Place** and click your road. Aim back at the first point and tap **R** on the gold ring to select it.
3. Hold **R**, hover over **Height** and scroll one notch. Release to close. **Ctrl+Z** undoes the edit. [All radial controls](GUIDE.md#on-foot-radial-menu)

**Change one leg.** Hold **R** over a road point. Scroll in the centre for **Road tools**, then hover over **Leg width** and check which point the leg leads to. Scroll up to widen or down to narrow. **Left lane** and **Right lane** move one edge. **Road width** replaces all leg and lane widths. [Watch the change](GUIDE.md#adjust-one-leg-on-foot)

## Older bindings

Before driving, open **Map > Keys F1 > Controls & bindings**. A 0.9.3.3 INI may keep **Numpad .** for the key card and **Numpad +** for `follow curves`. The latter now arms experimental tracking and can move a blade immediately. Use Dirt Town’s Hold Grade for wooden stakes.

**Moving from older defaults?** S&D moves the temporary test road from **Ctrl+F7** to **Ctrl+F1** and the limiter cycle from **Alt+F7** or **Alt+Y** to **Alt+F5**. This leaves both F7 shortcuts for AutoDump recording and avoids the excavator coupler. Add point here moves from **Alt+P** to **Alt+Insert** to avoid recording a route in Operations. Each upgrade checks exact old defaults once. Other custom bindings stay in place. If another S&D action uses the new shortcut, the moved action stays unbound. Choose a free key under **Map > Keys F1 > Controls & bindings**.

On first run, S&D moves six old Ctrl shortcuts off excavator controls when the old binding matches exactly and the new shortcut is free in S&D. Other custom bindings stay in place. Check the [old and new keys](GUIDE.md#upgrade-from-0933) if a shortcut still moves the machine. Add **Shift** to the world overlay shortcut to change depth.

Upgrading from 0.9.0 also moves the original **Numpad 0** undo shortcut to **Ctrl+Z** once. Use **Controls & bindings** to reassign it.

## Before you edit

| If you want to | Use |
|---|---|
| Check the active layout | Show the slip with **Ctrl+Home** if hidden. Use the map buttons or **Ctrl+F6** to change source. |
| Find a point behind another | Turn placement off and click the shared position again in S&D points. |
| Leave a tool | **Ctrl+D** in the map. On foot, return from a wedge to **Cancel** and release. Use **Ctrl+Z** for changes already made by scrolling. |
| Clear the next placement | **Num-** clears the selection and S&D destination. During height entry it deletes a digit. |
| Check an undo | **Ctrl+Z** operates on the active source. [Check skipped or partial changes](GUIDE.md#when-undo-skips-a-stake) before pressing it again. |

[Compare the two sources](GUIDE.md#choose-a-design-source).

## Views, survey and files

| Default key | Setting name | What it does |
|---|---|---|
| Ctrl+Home | `show hud` | Show or hide the survey slip |
| Ctrl+Shift+Home | `cycle slip` | Cycle [Full, Lite and Minimap only](GUIDE.md#survey-slip). Cycling shows the next view even when hidden. |
| Ctrl+= | `minimap zoom in` | With the map closed, zoom the visible [slip minimap](GUIDE.md#survey-slip) in to 25 m across. |
| Ctrl+- | `minimap zoom out` | Zoom the same view out to 2 km across. |
| Ctrl+End | `show keys` | Show or hide the key card |
| Ctrl+F4 | `area survey` | Capture the original ground (automatic on a site's first load); twice to re-take it; while capturing, stop |
| Ctrl+PageUp | `radius up` | With no design loaded, a bigger original-ground capture round you (10, 25, 50, 100, 200 m half-width) |
| Ctrl+PageDown | `radius down` | With no design, a smaller capture round you |
| Ctrl+F3 | `show in world` | Show or hide the design drawn in the world |
| Ctrl+Shift+F3 | Shift with `show in world` | Find **Overlay type** under **Survey & world**. Hold Shift with the current world shortcut to switch between depth-tested and see-through. Assign an extra button on this row if desired. The selected target stays visible in both modes. |
| Ctrl+F2 | `world detail` | Cycle [Focus, Everything, Points or Stakes only and Lines only](GUIDE.md#detail-modes-ctrlf2). Continue to Alignment only (yellow centreline) and Road only (centreline and cut/fill ribbon). |
| Ctrl+F6 | `independent design` | With the map open or closed, switch between S&D points and the configured source (usually Game stakes). Switching clears selection and stops S&D tracking. The slip highlights the saved choice. |
| Ctrl+F1 | `zero stake road` | Experimental temporary road at the blade. Use a solo test site with all game groups empty on public build `8bc760ee0dcf`. Sit in a dozer, close the map and turn off S&D points and game Hold Grade. |
| Ctrl+M | `show map` | Open or close the map. With the map focused, F1 shows the map controls. |
| Ctrl+B | `volumes` | Measure cut and fill. Press again to hide current totals or remeasure stale ones. With quantities on, **Ctrl+Shift+B** toggles the slip between summary and detail (Shift plus your volumes key). Use detail for warning counts. A short Full slip shows the shortcut to hide current quantities or return to summary. If unavailable, it points to the map. Use **Quantities > [Earthwork report](GUIDE.md#earthwork-report)** for the whole project or a road section. |
| Ctrl+E | `export design` | Export LandXML and PNEZD plus an `.sdpoints` project in S&D points, or a `.dtdesign` share and sticks CSV in Game stakes. |
| Ctrl+Insert | `import design` | Preview the newest design in the import folder. Press again within 10 seconds to append S&D elements or plant game stakes. Ctrl+Z undoes the import. |

## Select a point

In **S&D points**, use the same keys to step through points within one element. **Numpad 1** selects the first point of the next element.

| Default key | Setting name | What it does |
|---|---|---|
| Numpad 9 | `next stake` | Next stake of the selected colour |
| Numpad 7 | `previous stake` | Previous stake of the selected colour |
| Numpad 1 | `next colour` | First stake of the next colour |
| Numpad 3 | `nearest stake` | Stake nearest to you |
| R | `radial key` | Tap to select or hold for the on-foot menu with any mouse preset |
| Mouse3 | `select target alternate` | Deselect on the default preset. On the 3-button preset tap to select or hold for the radial |
| Ctrl+Mouse3 | `clear target alternate` | 3-button preset: deselect |
| Mouse4 | `select target` | 5-button preset: tap to select or hold for the on-foot radial |
| Mouse5 | `clear target` | 5-button preset: deselect |
| Numpad - | `clear selection` | Clear selection and the S&D placement destination. While entering a height, delete one digit. |

## Edit points and sticks

In **S&D points**, edits affect the selected project point or element. In **Game stakes**, they change wooden stakes in the save.

| Default key | Setting name | What it does |
|---|---|---|
| Numpad 8 | `raise stake` | Raise the selected stick by the edit step |
| Numpad 2 | `lower stake` | Lower the selected stick by the edit step |
| Numpad 5 | `type height` | Type the selected stick's height |
| Numpad * | `level colour` | Set every stick of the colour to the selected stick's height |
| Numpad / | `grade road` | Grade an open road or the stretch between RAMP FROM and TO. Loops require both marks. |
| Numpad 4 | `move stake here` | Move the selected stick to where you stand, keeping its height |
| Alt+Insert | `add point here` | On foot, add a point where you stand to the road or pad you edited last |
| Numpad 6 | `snap to curve` | Snap the selected stick onto a ring of another colour's road curve |
| Ctrl+Numpad 4 | `snap to edge` | Snap the selected pad stick or road end onto the nearest edge of another colour's road, at its height |
| Ctrl+Numpad 0 | `delete stake` | Delete the selected project point or game stake. Ctrl+Z undoes the edit. |
| Ctrl+Z | `undo edit` | Undo an edit or batch, including bend radius, bank, grade, path and width changes (50 steps by default) |
| Ctrl+Y | `redo edit` | Redo what undo last took back (a new edit clears it) |

## Roads, tracking and multiplayer

| Default key | Setting name | What it does |
|---|---|---|
| Ctrl+Numpad 8 | `curve radius up` | Bigger radius for the selected bend |
| Ctrl+Numpad 2 | `curve radius down` | Smaller radius for the selected bend |
| Ctrl+Numpad 5 | `place curve sticks` | Create a separate S&D road with a point on each ring, or plant curve sticks in a free game colour. |
| Ctrl+Numpad 9 | `curve bank up` | Increase bank by 0.5° up to 45° |
| Ctrl+Numpad 3 | `curve bank down` | Decrease bank by 0.5°. Press again at 0° to restore Auto or the default. |
| Ctrl+Numpad 6 | `bake bank to pad` | Open the map and preview the selected road as a game pad in both point sources. Nothing is planted until you choose **Confirm bake**. See [how baking works](GUIDE.md#baking-a-banked-road-to-pad-sticks-ctrlnum6). |
| Ctrl+Numpad 7 | `loop road` | Close a road with at least three points. On an S&D loop, press once to reopen. On a Game stakes loop, press once to tidy or twice within 4 seconds to reopen. |
| Ctrl+Numpad 1 | `loop stick later` | Swap the selected point or stick with the next one on its loop. |
| Ctrl+T | `follow curves` | Toggle experimental tracking or bucket limiting on an S&D road or pad, or a Game stakes road or pad in multiplayer. Check the slip and [cab controls](#in-the-cab). |
| Alt+T | `toggle limiter` | Switch the [bucket limiter](GUIDE.md#excavator-buckets) between Off and your last braking mode. Tracking stays armed. |
| Alt+F5 | `cycle limiter` | Cycle the bucket limiter through Off, Soft and Hard. |
| **Alt+I** | `machine inspector` | Inspect a solo machine. Use **Observe** and **F8** to sample a pose, then **Alt+I** to review. |
| **Alt+V** | `choose machine` | Choose an available machine from the list in solo play. |
| **Alt+PageDown** | `cycle machine forward` | Enter the next available machine. |
| **Alt+PageUp** | `cycle machine backward` | Enter the previous available machine. |
| **Alt+Home** | `return to machine` | Go back to the machine you last switched away from on this site. |
| Ctrl+F5 | `calibrate vehicle` | [Add a modded vehicle or calibrate a tool](GUIDE.md#calibrate-a-vehicle-or-attachment) while seated in solo play with the map closed and both grade controls off. F8 measurements export game dumps. Ctrl+F5 returns to the panel. F9 records a Dirt Town take. |
| Ctrl+G | `group owners` | The host assigns colours in Group owners. After rejoining, guests check their player number and **Live host rules** with [Steam auto sync](GUIDE.md#automatic-sync-on-steam). |

## On foot

- Stow **Grade Sticks**. Tap **R** to select the gold target. Hold **R** or, by default, right-click and hold for the radial menu. A gold target takes priority over the turquoise selection. Check the point ID.
- Scroll over **Height**, **Radius**, **Bank** or **Grade break** to adjust immediately, one step per notch. Release to close. Scroll in the centre to switch pages. **To ground** changes one point. Road tools adjusts widths, lanes, leg grade and cross fall. **Level** there sets the whole element to the target height. Release over **Cancel** before scrolling a value to leave it unchanged.
- **Move** relocates the point. **Place** creates one at your feet. In **S&D points**, click the road, pad or **New** each time. Scroll for more entries. Right-click cancels the picker. **Num−** clears selection and the S&D placement destination.
- **Map > Keys F1 > Controls & bindings > shortcut cell > Radial mouse preset** saves immediately. Choose **Right mouse**, **3 button** (Mouse3), **5 button** (Mouse4) or **Off** to disable the preset shortcuts. The radial key still works. If an older **V** binding triggers Look behind, rebind **radial key** to **R**.

## On the map

- **View** lets you select and inspect points. Choose **Edit** for design changes, imports, **Undo** and **Redo**. Editing shortcuts also work with the map closed.
- **Right-click empty ground** to clear a single point or a group. Right-drag pans. A tool cancellation, vehicle action or context menu takes priority.
- **F1** or **?** opens map help. **Tab** hides panels or cycles snaps while drawing. **Ctrl+D** cancels a tool or clears selection.
- **Ctrl+click** toggles a point. **Shift+left-drag** from empty ground to the left adds a box and to the right replaces the selection. Start with **Ctrl+Shift** to add in either direction. Check **Properties > Selected points** before you [adjust several heights](GUIDE.md#selecting-and-editing-several-sticks) with **Raise / Lower**. Enter a signed **Offset** to keep the slope or use **Set all** for a single elevation.
- **[Earthwork report](GUIDE.md#earthwork-report)** opens on **Road section** if you click one point and **Ctrl+click** another on the same open road in View. Pan and zoom with the report open. Drag its title to move it. Click the triangle or double-click the title to fold or restore it.
- **[Ground change beyond tolerance](GUIDE.md#check-what-is-left-after-a-pass)** appears in **Quantities**. Read it before **Refresh quantities** starts a new comparison.
- **[Measure](GUIDE.md#measure-a-distance-or-a-road)** works in View and Edit. Click two locations or an entire road. Right-click the map or press **Ctrl+D** to stop.
- **Long roads.** Select one point or two section ends and choose **Bake > Auto subdivide road** or **Auto subdivide section**. Review the colours and counts. **Switch to Edit** keeps the preview open. **Confirm bake** plants, **Cancel** leaves stakes alone. [Check the joins](GUIDE.md#plant-a-project-pad-as-game-stakes).
- In **S&D points**, select the road and open [Passes](GUIDE.md#deep-cuts-in-steps) next to **Tracking**. Turn tracking off before choosing **Next pass**.
- Drag a selection to move it. **Alt+drag** moves the whole design. Right-click to cancel. **Delete** removes selected points. Set **Max undo steps** under **Settings > Units & HUD**.
- While drawing, **Alt** bypasses snapping, **Backspace** removes the last point, **Enter** finishes and right-click cancels. **Shift+click** a point with Snap on to [start an S&D branch](GUIDE.md#start-a-branch-at-a-trunk-point).
- **Ctrl+Shift+click** two road points to mark a ramp. Leave at least one point between them. Select a bend and type **Bank** in degrees. See [transition controls](GUIDE.md#choose-a-transition).
- Right-click a legend name to rename, select all, lock or hide. Double-click to zoom. Click the swatch for world visibility.
- With **Vehicle** on, **Shift+right-click** pins or releases it. In View, right-click releases the pin or hides the preview. **Ctrl+wheel** turns the preview 15° per notch and **Ctrl+right-click** restores Follow road.

## In the cab

For [experimental solo tracking](GUIDE.md#sd-contour-tracking-ctrlt), enable **S&D tracking** in **Tracking & Bucket Limiter**. In **S&D points**, select a pad point and keep the whole blade inside the pad. Roads also need **Road curves** enabled. To track a [joined approach and pad](GUIDE.md#join-a-road-to-a-pad) together, select the road in Properties with **Select R01 (joined)**. Release game Hold Grade before pressing **Ctrl+T**, except in the stock dozer in solo play, where [both can stay on](GUIDE.md#hold-grade-and-sd-tracking-together). Press again to disarm and check **OFF** before pausing or leaving the seat.

- **Blade.** Stop with the midpoint on the surface before arming. The blade can move immediately. **ON** controls lift and tilt. **LIFT** controls elevation only. **GUIDE** leaves you in manual control.
- **Passes.** The cyan grid shows the active target for tracking and bucket braking. The map and quantities use finished grade. Disarm before changing passes.
- **Stock digging bucket.** Choose **Hard**, **Soft** or **Off** under **Tracking & Bucket Limiter**, or press **Alt+F5** to cycle. **READY** means armed. **GUIDE** with the limiter Off means no braking. **LIMIT** means braking. Swing outside to dig out a rock and you can return below the target. At **BELOW GRADE**, raise the boom manually.
- **Supported fixed buckets** can also follow grade. Centre both tips over the surface, release the boom near grade and hold steady. Look for **TRACKING**. [Bucket coverage and recovery](GUIDE.md#excavator-buckets)
- **Automatic calibration.** A sweep moves the tool. Park in clear space on a disposable solo site. **Ctrl+F5** stops the sweep. **Esc** stops it and closes the panel.
- **Modded buckets.** Use **Ctrl+F5** to check a PC900 quick-coupler attachment or run a [boom response test](GUIDE.md#calibrate-a-vehicle-or-attachment) when offered. Start tested boom control from that panel. **Esc** stops a test. **Ctrl+T** disarms tracking.

## While typing a height

These built-in keys remain available alongside custom height bindings after **Numpad 5**.

| Key | What it does |
|---|---|
| Numpad 0 to 9, Numpad . | Type the height |
| Numpad + | Make the height negative (press again for positive) |
| Numpad - | Delete a character (cancels if nothing is typed) |
| Enter | Set the height |
| Numpad * | Cancel (also cancels after 30 seconds without typing) |

Do not use **Backspace**: it is the game's respawn key.

## Additional commands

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
| none | `map view` | Map view |
| none | `map edit` | Map edit |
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
| none | `pass previous` | Pass previous |
| none | `pass next` | Pass next |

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
<!-- END generated action bindings -->

## Report a problem

| Default | Setting | Action |
| --- | --- | --- |
| Alt+End | `debug bookmark` | In [debug mode](GUIDE.md#debug-recorder), bookmark the problem and release the keys to request an F8 dump with screenshots. |

Press **F8** when the problem happens, then **Esc > OPEN DUMPS FOLDER**. Check the ZIP for account details, screenshots and logs before optionally sending it in a private Discord DM to Stickypow2821 (`stickypow_2821`). Give the dump date and time in your bug report and keep the full filename private.
