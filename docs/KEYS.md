# Survey and Design 1.0.0.0: keys

**Ctrl+K** shows your current bindings. **Ctrl+M** opens the map. With the map focused, **F1**, **?** or **KEYS** opens the map controls. Turn **Num Lock** on for keypad edits.

**Upgrading from 0.9.3.3?** Check `show keys` (formerly Numpad .) and `follow curves` (formerly Numpad +). Your existing `<game folder>\mod_configs\survey_design.ini` may keep those bindings. Edit individual settings using the names below. Set a key to `none` to turn it off.

**Upgrading from 0.9.0?** If undo was still on **Numpad 0**, 0.9.1 switches it to **Ctrl+Z** once. Other bindings stay as you set them. You can switch back to **Numpad 0** in the ini after the first run.

## Views, survey and files

| Default key | Setting name | What it does |
|---|---|---|
| Ctrl+U | `show hud` | Show or hide the survey slip |
| Ctrl+K | `show keys` | Show or hide the key card |
| Ctrl+L | `area survey` | Capture the original ground (automatic on a site's first load); twice to re-take it; while capturing, stop |
| Ctrl+PageUp | `radius up` | With no design loaded, a bigger original-ground capture round you (10, 25, 50, 100, 200 m half-width) |
| Ctrl+PageDown | `radius down` | With no design, a smaller capture round you |
| Ctrl+O | `show in world` | Show or hide the design drawn in the world |
| Ctrl+Shift+O | `world depth` | Toggle world overlay between depth-tested (default, hidden behind terrain and machines) and see-through |
| Ctrl+I | `world detail` | Cycle the overlay's detail: focus on the selected colour, everything, stakes only, lines only |
| Ctrl+F6 | `independent design` | With the map closed in solo play, switch between S&D project points and the configured source. Right-click a row in S&D Elements to rename it. |
| Ctrl+F7 | `zero stake road` | Experimental temporary road at the blade. Requires solo play with empty game groups, S&D points off and the map closed. |
| Ctrl+M | `show map` | Open or close the map. With the map focused, F1 shows the map controls. |
| Ctrl+B | `volumes` | Measure cut and fill. Press again to hide or re-measure. With quantities on, **Ctrl+Shift+B** toggles the slip between summary and detail (Shift plus your volumes key). |
| Ctrl+E | `export design` | Export game sticks or a loaded design (LandXML, PNEZD, sticks CSV) and a `.dtdesign` share file. Unavailable in S&D points. |
| Ctrl+J | `import design` | In Game stakes, import the newest shared design from `<output folder>\import`: once to see what it holds, again within 10 s to plant it (or FILE v > Import on the map); Ctrl+Z undoes it |

## Select a point

| Default key | Setting name | What it does |
|---|---|---|
| Numpad 9 | `next stake` | Next stake of the selected colour |
| Numpad 7 | `previous stake` | Previous stake of the selected colour |
| Numpad 1 | `next colour` | First stake of the next colour |
| Numpad 3 | `nearest stake` | Stake nearest to you |
| V | `radial key` | Tap to select or hold for the on-foot menu with any mouse preset |
| Mouse3 | `select target alternate` | 3-button preset: tap to select or hold for the on-foot radial |
| Ctrl+Mouse3 | `clear target alternate` | 3-button preset: deselect |
| Mouse4 | `select target` | 5-button preset: tap to select or hold for the on-foot radial |
| Mouse5 | `clear target` | 5-button preset: deselect |
| Numpad - | `clear selection` | Select no stake (the slip, the world and the map highlight none); a click on empty map with EDIT off does the same |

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
| Ctrl+Numpad 5 | `place curve sticks` | Plant a stick on every ring of the selected road's curves, in a free colour; undo removes them |
| Ctrl+Numpad 9 | `curve bank up` | 0.5 percentage points more bank (maximum 100% / 45°) on the selected bend (outside of the curve up) *(experimental)* |
| Ctrl+Numpad 3 | `curve bank down` | 0.5 % less bank on the selected bend; at a set 0 % once more: back to auto (design speed) or the default *(experimental)* |
| Ctrl+Numpad 6 | `bake bank to pad` | Bake the road into a pad in a free game colour or a read-only strip in S&D points. Undo removes the bake. *(experimental)* |
| Ctrl+Numpad 7 | `loop road` | Make the selected stick's road a closed loop, linked in the order its sticks were placed. On a loop: tidy it to the shortest way round; twice within 4 s: an ordinary road again |
| Ctrl+Numpad 1 | `loop stick later` | Swap the selected stick with the next one round its loop |
| Ctrl+T | `follow curves` | Start or stop S&D tracking on the selected project road. The blade may move immediately. Game Hold Grade has priority. |
| Ctrl+G | `group owners` | Multiplayer: open the group owners panel, where the host picks who may edit each stick colour *(experimental)* |

## On foot

Put away Grade Sticks to use the radial and stake editing shortcuts. Tap **V** to select the gold target. Turquoise brackets mark your selection. Hold **V** to open the menu and release in the centre to select. After visiting a wedge, return to the centre to cancel. Hover **Move** to preview the old and new links, then release to relocate the named point. **Place** creates a new point. Rebind **V** with `radial key`.

Set `radial mouse` to `3 button` (default), `5 button`, or `right mouse` in `survey_design.ini`. With `right mouse`, hold right-click to open and press Mouse3 to deselect. Use this preset if right-click is free in your Dirt Town controls.

Hover Height, Radius, Bank or Grade break and scroll up or down to adjust one step per notch. After scrolling, releasing only closes the menu. For other actions, release over the wedge to use it once, or over the centre to cancel. **Place** works on open ground and plants at your feet. S&D mode places project points in the active element. Legacy mode places game stakes. Press **Num-** on foot to clear both the S&D selection and placement destination. Use **Place** again to open the picker. Scroll for more elements or choose **New** to start a road.

In the S&D map, **Elements** searches IDs, names and types. Scroll over the legend to change pages. With placement off, click a shared position repeatedly to select each visible point.

Select a road endpoint on an editable pad and choose **Edit > More > Join pad**. Use **Auto**, **-5 m**, **+5 m** or **Detach pad** on the joined road. **Ctrl+T** follows the selected S&D road onto its linked pad. Native groups and grade offsets stay separate.

The editing keys (Numpad 8, 2, 5, *, /, 4, 6, Ctrl+Numpad 4, Ctrl+Z and Ctrl+Y) work on the game's sticks, with `stakeout from = sticks`.

## On the map

- Click a stick to select it; Ctrl+click adds or removes it. Shift+drag on empty map selects a box; Ctrl+Shift+drag adds the box. **Ctrl+D** cancels a tool or clears selection without opening the pause menu.
- Press **F1** or **?** (or click **KEYS**) with the map focused to open the in-map Keybinds & Map Controls panel.
- Ctrl+Shift+click a road stick for RAMP FROM, then another for TO. Leave at least one stick between them. A positive grade climbs from FROM to TO. Use EDIT > RAMP > Clear to remove the marks. Right-click a stick for its menu; with VEHICLE on and EDIT off, Alt+right-click opens the menu.
- In Edit, drag one selected point without a modifier. **Alt+drag moves the whole design.** Right-click during a drag to cancel. With Place point active, left-click open ground to add a point. Press Ctrl+D to leave placement. Select a point and press Delete to remove it.
- Ctrl+Z (`undo edit`) undoes and Ctrl+Y (`redo edit`) redoes, map open or not; with the map focused Ctrl+Shift+Z also redoes. The toolbar's Cut/fill button tints the design red (cut) / blue (fill), the same as Layers > CUT/FILL > Cut / fill.
- With the map focused and no drawing tool active, Tab hides or restores the toolbar, legend and panels. The current tool stays active.
- While drawing a road or pad, Tab cycles snaps, Alt temporarily disables snapping, Backspace removes the last point, and **Ctrl+D** cancels. A right-click on the map cancels the drawing and lands back in EDIT mode; with MOVE ALL on, it leaves MOVE ALL. Double-click or Enter finishes a road. Use the **Colour** dropdown to choose Auto or a specific colour. In NEW ROAD, Ctrl+click puts a point on the nearest side of the drawing, and Shift+click on a segment before drawing inserts a point. In S&D with Snap on, Shift+click a visible point to start a separate branch at its position and height. NEW ROAD also has Level, Reverse and Offset left / right buttons; NEW PAD has **Pad Rot** (0°/360° = up / North, -/+ steps 5°, click to type, right-click resets to 0°) for a two-corner rectangle.
- The **bottom toolbar** (below the map canvas) provides one-click buttons for common keybind actions: stake navigation (Prev, Next, Next col, Nearest), quick editing (Raise, Lower, Level, To ground, Move to me, Snap curve, Snap edge, Ramp), and world/survey toggles (Follow curves, World, Depth, Detail, Survey ground, Volumes, HUD, Owners). The **right-hand selection panel** also exposes exact Height entry, Position/Snap tools, and Road Tools (Curve sticks, Bake bank, Loop road, Swap next).
- The **COLOURS** legend and **Quantities** menu show per-colour stake quantities and the total stake count.
- With VEHICLE on, right-click pins or releases it (in EDIT use Shift+right-click). Ctrl+mouse wheel turns it manually (showing `(manual - Ctrl+R-click: follow road)`), and Ctrl+right-click or **LAYERS > VEHICLE > FOLLOW ROAD** lines it up with the road again. The button beside VEHICLE picks the vehicle (click: next, right-click: previous).
- Right-click a legend colour name for its menu: rename, select all, zoom to, hide / show on the map or in the world, lock / unlock. A stick's right-click menu also locks its colour. Locks and names are kept per save (a guest's only for the session). Double-click a colour name to zoom to its sticks. Select all is disabled while the colour is locked.

## In the cab

S&D tracking starts off on entry. In solo play on build 25c710534b58, stop the stock dozer or supported D11 with the full blade on the S&D road and game Hold Grade off. Manual blade input, float, sustained tip loss, centre loss, Esc, exiting the seat or game Hold Grade stops S&D. Resume play and use **Ctrl+T** to restart.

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
