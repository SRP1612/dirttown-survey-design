# Survey and Design 1.5.0.0: keys

**Windows beta from B034.20** · All three editions support Dirt Town 0.2.0 public 27535554 (8bc760ee0dcf) and staging5 27700264 (d92831bb5c11). Use one edition. Complete includes Mod Loader 4.1.7. Plugin needs it separately. Standalone uses the in-game station. Older downloads follow their original branch labels.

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

Stow **Grade Sticks**. They always edit wooden stakes. **Game stakes** changes real stakes and supports Hold Grade and multiplayer. **Shared points beta.** Use **Ctrl+M > Multiplayer** in either map view. Open **S&D points** and choose **Share my project this session** on each PC to share both projects. Tick **Allow P1 to edit** or choose **Allow all to edit** to grant design access. **Revoke all** ends it. New and returning players need approval. Use disposable projects and back up first. **Group owners** sets Game stakes permissions. The menu shows the current Group owners and Redo keys. **Ctrl+F6** switches layouts without copying points. Check the slip with **Ctrl+Home**.

**Start on the map.** In **S&D points**, choose **Edit > Add to > New road**. Click three points and press **Enter**. Switch to **View > Layers > Vehicle** to [check the turn](GUIDE.md#check-a-turn-before-widening-the-road). Try a larger radius if the bend is too tight. [First road walkthrough](GUIDE.md#your-first-road-on-the-map)

**Start on foot.**

1. On foot with the map closed in **S&D points**, hold **R**, point to **Place** and release. Left-click **New** to start a road at your feet.
2. Walk a few metres, repeat **Place** and click your road. Aim back at the first point and tap **R** on the gold ring to select it.
3. Hold **R**, hover over **Height** and scroll one notch. Release to close. **Ctrl+Z** undoes the edit. [All radial controls](GUIDE.md#on-foot-radial-menu)

**Change one leg.** Hold **R** over a road point. Scroll in the centre for **Road tools**, then hover over **Leg width** and check which point the leg leads to. Scroll up to widen or down to narrow. **Left lane** and **Right lane** move one edge. **Road width** replaces all leg and lane widths. [Adjust one leg on foot](GUIDE.md#adjust-one-leg-on-foot)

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
| Ctrl+F1 | `zero stake road` | Experimental temporary road at the blade. Use a solo test site with all game groups empty on either supported build. Sit in a dozer, close the map and turn off S&D points and game Hold Grade. |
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
| Numpad 3 | `nearest stake` | Select the nearest stake or point. Press again to cycle through points stacked at the same corner. |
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
| Ctrl+Numpad 5 | `place curve sticks` | **Game stakes** — [Place Curve Stakes](GUIDE.md#guide-road-and-real-road) immediately plants wooden stakes. Keep **[Guide]**, check the grid and select **[Grading]** in Dirt Town for Hold Grade. Undo once before another edit to remove the new group. **S&D points** — Curve points makes a separate S&D road. |
| Ctrl+Numpad 9 | `curve bank up` | Increase bank by 0.5° up to 45° |
| Ctrl+Numpad 3 | `curve bank down` | Decrease bank by 0.5°. Press again at 0° to restore Auto or the default. |
| Ctrl+Numpad 6 | `bake bank to pad` | Open the map and preview the selected road as a game pad in both point sources. Nothing is planted until you choose **Confirm bake**. See [how baking works](GUIDE.md#baking-a-banked-road-to-pad-sticks-ctrlnum6). |
| Ctrl+Numpad 7 | `loop road` | Close a road with at least three points. On an S&D loop, press once to reopen. On a Game stakes loop, press once to tidy or twice within 4 seconds to reopen. |
| Ctrl+Numpad 1 | `loop stick later` | Swap the selected point or stick with the next one on its loop. |
| Ctrl+T | `follow curves` | Toggle experimental tracking or bucket limiting on an S&D road or pad, or a Game stakes road or pad in multiplayer. Check **TARGET** on the slip before pressing the key. The blade can move immediately. See [cab controls](#in-the-cab). |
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
- In **S&D points**, select the road or pad and open [Passes](GUIDE.md#deep-cuts-in-steps) next to **Tracking**. Turn tracking off, then press **Alt+.** for the next pass or **Alt+,** for the previous one.
- Drag a selection to move it. **Alt+drag** moves the whole design. Right-click to cancel. **Delete** removes selected points. Set **Max undo steps** under **Settings > Units & HUD**.
- While drawing, **Alt** bypasses snapping, **Backspace** removes the last point, **Enter** finishes and right-click cancels. **Shift+click** a point with Snap on to [start an S&D branch](GUIDE.md#start-a-branch-at-a-trunk-point).
- **Ctrl+Shift+click** two road points to mark a ramp. Leave at least one point between them. Select a bend and type **Bank** in degrees. See [transition controls](GUIDE.md#choose-a-transition).
- Right-click a legend name to rename, select all, lock or hide. Double-click to zoom. Click the swatch for world visibility.
- With **Vehicle** on, **Shift+right-click** pins or releases it. In View, right-click releases the pin or hides the preview. **Ctrl+wheel** turns the preview 15° per notch and **Ctrl+right-click** restores Follow road.

## In the cab

For [experimental solo tracking](GUIDE.md#sd-contour-tracking-ctrlt), enable **S&D tracking** in **Tracking & Bucket Limiter**. In **S&D points**, select a pad point and keep the whole blade inside the pad. Roads also need **Road curves** enabled. To track a [joined approach and pad](GUIDE.md#join-a-road-to-a-pad) together, select the road in Properties with **Select R01 (joined)**. Release game Hold Grade before pressing **Ctrl+T**, except in the stock dozer in solo play, where [both can stay on](GUIDE.md#hold-grade-and-sd-tracking-together). Press again to disarm and check **OFF** before pausing or leaving the seat.

- **Blade.** Stop with the midpoint on the surface before arming. The blade can move immediately. **ON** controls lift and tilt. **LIFT** controls elevation only. **GUIDE** leaves you in manual control.
- **Passes.** The cyan grid shows the active target for tracking and bucket braking. The map and quantities use finished grade. Disarm, then press **Alt+.** for the next pass or **Alt+,** to go back.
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

## Report a problem

| Default | Setting | Action |
| --- | --- | --- |
| Alt+End | `debug bookmark` | In [debug mode](GUIDE.md#debug-recorder), bookmark the problem and release the keys to request an F8 dump with screenshots. |

Press **F8** when the problem happens, then **Esc > OPEN DUMPS FOLDER**. Check the ZIP for account details, screenshots and logs before optionally sending it in a private Discord DM to Stickypow2821 (`stickypow_2821`). Give the dump date and time in your bug report and keep the full filename private.
