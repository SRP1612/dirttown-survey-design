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
| Ctrl+M | `show map` | Open or close the site map |
| Ctrl+B | `volumes` | Measure cut and fill. Press again to hide or re-measure. With quantities on, **Ctrl+Shift+B** toggles the slip between summary and detail (Shift plus your volumes key). |
| Ctrl+E | `export design` | Export the shown sticks or design (LandXML, PNEZD, sticks CSV) and a `.dtdesign` share file |
| Ctrl+J | `import design` | Import the newest shared design from `<output folder>\import`: once to see what it holds, again within 10 s to plant it (or FILE v > Import on the map); Ctrl+Z undoes it |

## Select a stick

| Default key | Setting name | What it does |
|---|---|---|
| Numpad 9 | `next stake` | Next stake of the selected colour |
| Numpad 7 | `previous stake` | Previous stake of the selected colour |
| Numpad 1 | `next colour` | First stake of the next colour |
| Numpad 3 | `nearest stake` | Stake nearest to you |
| Mouse3 | `select target alternate` | Tap to select the stick in view or hold for the on-foot radial menu |
| Ctrl+Mouse3 | `clear target alternate` | Deselect the current point |
| Mouse4 | `select target` | Tap to select the stick in view or hold for the on-foot radial menu |
| Mouse5 | `clear target` | Select no stake (the same as Numpad -) |
| Numpad - | `clear selection` | Select no stake (the slip, the world and the map highlight none); a click on empty map with EDIT off does the same |

## Edit live sticks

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
| Ctrl+Numpad 9 | `curve bank up` | 0.5 percentage points more bank (maximum 84% / ~40°) on the selected bend (outside of the curve up) *(experimental)* |
| Ctrl+Numpad 3 | `curve bank down` | 0.5 % less bank on the selected bend; at a set 0 % once more: back to auto (design speed) or the default *(experimental)* |
| Ctrl+Numpad 6 | `bake bank to pad` | Bake the selected road (curves, banks, run-offs) into a pad of grade sticks along both edges, in a free colour, so the game itself has the banked road; undo removes them *(experimental)* |
| Ctrl+Numpad 7 | `loop road` | Make the selected stick's road a closed loop, linked in the order its sticks were placed. On a loop: tidy it to the shortest way round; twice within 4 s: an ordinary road again |
| Ctrl+Numpad 1 | `loop stick later` | Swap the selected stick with the next one round its loop |
| Ctrl+T | `follow curves` | Toggle STD Contour Tracking. On a valid STD road this can engage Hold grade and move the tool. Toggle off to release a hold started by STD *(experimental)* |
| Ctrl+G | `group owners` | Multiplayer: open the group owners panel, where the host picks who may edit each stick colour *(experimental)* |

## On foot

Aim at a stick. Tap **Mouse3** (middle button) or **Mouse4** to select it. Hold to open the radial menu. Move to the centre to cancel before releasing.

- **Height, Radius, Bank or Grade break** — release for one increase or hold **Shift** to decrease. For repeated changes, keep holding and click left to increase or right to decrease. Release after clicking to finish without an extra step.
- **Grade break** — the usable length depends on the adjoining legs. Decrease to 0 for a sharp break and once more for Auto.
- **Delete** — releasing here removes the stick. **Ctrl+Z** undoes the edit.

## On the map

Use `stakeout from = sticks` for live edits. **Ctrl+D** cancels the active tool or clears the selection. **Esc** opens the game's pause menu.

| Task | Input |
|---|---|
| Select several sticks | Ctrl+click toggles a stick. Shift+drag from empty ground selects a box. Add Ctrl to extend the selection. |
| Move or add in Edit | Drag a stick. Shift snaps one stick to a curve ring. Right-click during a drag to cancel. Choose a colour in Add to. With Place stick active, left-click open ground to add. Right-click exits the tool. |
| Remove in Edit | Select a stick and press Delete, or right-click it and choose Delete stick. |
| Set the height without a keypad | Select one stick, type its elevation in Properties under Height and press Enter or Set. |
| Undo or redo | Ctrl+Z or Ctrl+Y work with the map open or closed. Ctrl+Shift+Z also redoes while the map has focus. |
| Mark a ramp | Ctrl+Shift+click the From and To sticks with at least one stick between. A positive grade climbs toward To. Edit > Ramp > Clear removes both marks. |
| Keep a road in order | Select one road stick and choose Manual path. Use Connect, then click a second stick of the same colour. Unlink detaches a stick. Relink enables automatic snapping. |
| Change a width | In Properties, Whole road width sets every leg and future extensions. Width to # changes one leg. Enter applies the value. |
| Manage a colour | Double-click its name to zoom. Right-click for rename, select all, visibility or locking. Check counts in Colours or Quantities. |
| Control the view | Tab hides or restores the panels when you aren't drawing. World and HUD toggle the overlay and slip. Cut/fill shades cut red and fill blue. |
| Position the vehicle preview | Shift+right-click to pin or release. Ctrl+wheel turns it. Ctrl+right-click restores Follow road. With Vehicle on outside Edit, Alt+right-click opens a stick menu. |

## While drawing

- **Tab** cycles snap targets. Hold **Alt** for free placement. **Backspace** removes the last draft point. **Ctrl+D** cancels the draft. Right-click cancels and returns to Edit.
- **New road** — double-click or press **Enter** to finish. Ctrl+click inserts a point on the nearest side. Shift+click before drawing adds a stick to the nearest unlocked road.
- **New pad** — in 2 corners mode, click **Pad Rot** to enter degrees clockwise from north. Use − or + for 5° steps. Right-click the angle to reset it. A second corner plants the pad. For Freeform, press **Enter** to finish.

## In the cab

Tracking starts **OFF** on entry. **Ctrl+T**, the slip's **STD Contour Tracking** row and the map's **Curves** button can engage **Hold grade** on a road and move the tool. **READY** means the surface is available. Look for green **ON** to confirm tracking.

Toggle off to release a hold started by STD. Releasing it with the game's own **Hold grade** control also stops tracking. A hold you started separately stays under game control.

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
