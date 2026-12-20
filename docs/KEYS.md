# Survey and Design 1.0.0.0: keys

Survey and Design 1.0 requires Dirt Town 0.2.0 public build 8bc760ee0dcf (Steam 27535554). Use the in-game station for deliveries.

By default, **Ctrl+End** shows your current bindings and **Ctrl+M** opens the map. With the map focused, **F1**, **?** or **KEYS** opens the map controls. Turn **Num Lock** on for keypad edits.

To rebind a shortcut, open **Map > Keys F1 > Change keys**. Select an action, press and release the shortcut, then choose **Save**. **Esc** stops listening. The editor captures normal game input until you release the shortcut. Use **Pick from list** to avoid pressing a key. Use **Default** or **Clear** and save to reset or disable that action. The map always needs a shortcut. [Changing keys and using multiple shortcuts](GUIDE.md#102-keys)

## Radial quick start

**Test a copy of an old save.** [Back up the save and project together](GUIDE.md#upgrade-from-0933). Restoring the game save alone leaves the latest project in place.

Stow **Grade Sticks**. They always edit wooden stakes. **Game stakes** changes real stakes and supports Hold Grade and multiplayer. **S&D points is experimental and solo only.** It starts blank and saves separately. **Ctrl+F6** switches layouts without copying points. Check the slip with **Ctrl+Home**.

1. On foot with the map closed in **S&D points**, press **Numpad −** to clear the destination. Hold **R**, point to **Place** and release. Left-click **New** to start a road at your feet.
2. Walk a few metres and repeat **Place**. Aim back at the first point and tap **R** on the gold ring to select it.
3. Hold **R**, hover over **Height** and scroll one notch. Release to close. **Ctrl+Z** undoes the edit. [All radial controls](GUIDE.md#on-foot-radial-menu)

## Older bindings

**Upgrading from 0.9.3.3?** Check `show keys` (formerly Numpad .) and `follow curves` (formerly Numpad +). Your existing `<game folder>\mod_configs\survey_design.ini` may keep those bindings. In 1.0, `follow curves` controls experimental S&D tracking. Use the game's own Hold Grade for game stakes. Set a key to `none` to turn it off. [Upgrade and rollback guide](GUIDE.md#upgrade-from-0933).

**Upgrading from 0.9.0?** If undo was still on **Numpad 0**, 0.9.1 switches it to **Ctrl+Z** once. Other bindings stay as you set them. You can switch back to **Numpad 0** in the ini after the first run.

## Before you edit

| If you want to | Use |
|---|---|
| Check the active layout | Show the slip with **Ctrl+Home** if hidden. In solo play use the map buttons or **Ctrl+F6** to change source. |
| Find a point behind another | Turn placement off and click the shared position again in S&D points. |
| Leave a tool | **Ctrl+D** in the map. On foot, return from a wedge to **Cancel** and release. Use **Ctrl+Z** for changes already made by scrolling. |
| Clear the next placement | **Num-** clears the selection and S&D destination. During height entry it deletes a digit. |
| Check an undo | **Ctrl+Z** operates on the active source. [Check skipped or partial changes](GUIDE.md#when-undo-skips-a-stake) before pressing it again. |

[Compare the two sources](GUIDE.md#choose-a-design-source).

## Views, survey and files

| Default key | Setting name | What it does |
|---|---|---|
| Ctrl+Home | `show hud` | Show or hide the survey slip |
| Ctrl+End | `show keys` | Show or hide the key card |
| Ctrl+F4 | `area survey` | Capture the original ground (automatic on a site's first load); twice to re-take it; while capturing, stop |
| Ctrl+PageUp | `radius up` | With no design loaded, a bigger original-ground capture round you (10, 25, 50, 100, 200 m half-width) |
| Ctrl+PageDown | `radius down` | With no design, a smaller capture round you |
| Ctrl+F3 | `show in world` | Show or hide the design drawn in the world |
| Ctrl+Shift+F3 | `world depth` | Toggle world overlay between depth-tested (default, hidden behind terrain and machines) and see-through |
| Ctrl+F2 | `world detail` | Cycle the overlay's detail: focus on the selected colour, everything, stakes only, lines only |
| Ctrl+F6 | `independent design` | In solo play with the map open or closed, switch between S&D points and the configured source (usually Game stakes). Switching clears selection and stops S&D tracking. The slip highlights the saved choice. |
| Ctrl+F7 | `zero stake road` | Experimental temporary road at the blade. Use a solo test site with all game groups empty on public build `8bc760ee0dcf`. Sit in a dozer, close the map and turn off S&D points and game Hold Grade. |
| Ctrl+M | `show map` | Open or close the map. With the map focused, F1 shows the map controls. |
| Ctrl+B | `volumes` | Measure cut and fill. Press again to hide or re-measure. With quantities on, **Ctrl+Shift+B** toggles the slip between summary and detail (Shift plus your volumes key). |
| Ctrl+E | `export design` | Export LandXML and PNEZD plus an `.sdpoints` project in S&D points, or a `.dtdesign` share and sticks CSV in Game stakes. |
| Ctrl+Insert | `import design` | Preview the newest design in the import folder. Press again within 10 seconds to append S&D elements or plant game stakes. Ctrl+Z undoes the import. |

## Select a point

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

## Edit sticks

| Default key | Setting name | What it does |
|---|---|---|
| Numpad 8 | `raise stake` | Raise the selected stick by the edit step |
| Numpad 2 | `lower stake` | Lower the selected stick by the edit step |
| Numpad 5 | `type height` | Type the selected stick's height |
| Numpad * | `level colour` | Set every stick of the colour to the selected stick's height |
| Numpad / | `grade road` | Grade an open road or the stretch between RAMP FROM and TO. Loops require both marks. |
| Numpad 4 | `move stake here` | Move the selected stick to where you stand, keeping its height |
| Numpad 6 | `snap to curve` | Snap the selected stick onto a ring of another colour's road curve |
| Ctrl+Numpad 4 | `snap to edge` | Snap the selected pad stick or road end onto the nearest edge of another colour's road, at its height |
| Ctrl+Numpad 0 | `delete stake` | Remove the selected stick (through the game's stick tool); undo plants it back |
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
| Ctrl+Numpad 6 | `bake bank to pad` | In Game stakes, bake a road into a spare colour. In S&D points, create a read-only strip. For a direct copy, choose [Properties > Bake to game stakes](GUIDE.md#plant-a-project-pad-as-game-stakes). |
| Ctrl+Numpad 7 | `loop road` | Make the selected stick's road a closed loop, linked in the order its sticks were placed. On a loop: tidy it to the shortest way round; twice within 4 s: an ordinary road again |
| Ctrl+Numpad 1 | `loop stick later` | Swap the selected point or stick with the next one on its loop. |
| Ctrl+T | `follow curves` | Experimental solo tracking on an S&D road. Check the slip for ON (lift and tilt), LIFT (height only) or GUIDE (manual). For the stock digging bucket or supported fixed buckets, choose Hard or Soft under **Tracking & Bucket Limiter**. READY means armed. LIMIT means braking. Game Hold Grade takes priority. |
| Ctrl+F5 | `calibrate vehicle` | Open tool calibration in a solo seat with both grade controls off. Attachment checks are automatic. Optional F8 measurements export game dumps. Ctrl+F5 returns to the panel. F9 records a Dirt Town take. |
| Ctrl+G | `group owners` | Multiplayer: open the group owners panel, where the host picks who may edit each stick colour *(experimental)* |

## On foot

- Stow **Grade Sticks**. Tap **R** to select the gold target. Hold **R** or, by default, right-click and hold for the radial menu. A gold target takes priority over the turquoise selection. Check the point ID.
- Scroll over **Height**, **Radius**, **Bank** or **Grade break** to adjust immediately, one step per notch. Release to close. For other actions, release over the wedge to apply or return to the centre to cancel.
- **Move** relocates the point. **Place** creates one at your feet. **Num−** clears selection and the S&D placement destination. Use **Place** again to pick an element.
- `radial mouse` accepts `right mouse`, `3 button` or `5 button`. If an older `V` binding triggers Look behind, close Dirt Town and set `radial key = R`.

## On the map

- **F1** or **?** opens map help. **Tab** hides panels or cycles snaps while drawing. **Ctrl+D** cancels a tool or clears selection.
- **Ctrl+click** adds or removes points. **Shift+drag** from empty ground selects a box. Hold **Ctrl** too to add a box. In **Properties**, [adjust several heights](GUIDE.md#selecting-and-editing-several-sticks) with **Raise / Lower**. Enter a signed **Offset** to keep the slope or use **Set all** for a single elevation.
- In **S&D points**, select the road and open [Passes](GUIDE.md#deep-cuts-in-steps) next to **Tracking**. Turn tracking off before choosing **Next pass**.
- Drag a selection to move it. **Alt+drag** moves the whole design. Right-click to cancel. **Delete** removes selected points. Set **Max undo steps** under **Settings > Units & HUD**.
- While drawing, **Alt** bypasses snapping, **Backspace** removes the last point, **Enter** finishes and right-click cancels. **Shift+click** a point with Snap on to [start an S&D branch](GUIDE.md#start-a-branch-at-a-trunk-point).
- **Ctrl+Shift+click** two road points to mark a ramp. Leave at least one point between them. Select a bend and type **Bank** in degrees. See [transition controls](GUIDE.md#choose-a-transition).
- Right-click a legend name to rename, select all, lock or hide. Double-click to zoom. Click the swatch for world visibility.
- With **Vehicle** on, right-click to pin or release (**Shift+right-click** in Edit). **Ctrl+wheel** turns the preview and **Ctrl+right-click** restores Follow road.

## In the cab

For [experimental solo tracking](GUIDE.md#74-sd-contour-tracking-ctrlt), enable **Road curves** in **Roads & Curves** and **S&D tracking** in **Tracking & Bucket Limiter**. Select an S&D road. From a [linked pad](GUIDE.md#join-a-road-to-a-pad), choose the approach in Properties, for example **Select R01 (joined)**. Stop with the blade midpoint on the surface. Release game Hold Grade before pressing **Ctrl+T**. The blade can move immediately. Press again and check **OFF** before pausing or leaving the seat.

## While typing a height

These are fixed keys, active only after **Numpad 5**.

| Key | What it does |
|---|---|
| Numpad 0 to 9, Numpad . | Type the height |
| Numpad + | Make the height negative (press again for positive) |
| Numpad - | Delete a character (cancels if nothing is typed) |
| Enter | Set the height |
| Numpad * | Cancel (also cancels after 30 seconds without typing) |

Do not use **Backspace**: it is the game's respawn key.

## Report a problem

Press **F8** when the problem happens, then **Esc > OPEN DUMPS FOLDER**. Check the ZIP for account details, screenshots and logs before you [upload it privately to Stickypow via Dropbox](https://www.dropbox.com/request/gxbbn5achicwwceaolnk). Uploads are optional. Give the dump date and time in your bug report and keep the full filename private.
