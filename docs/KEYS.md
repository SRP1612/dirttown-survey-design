# Survey and Design: keys

Numpad keys need **Num Lock on**. To change a key, edit `<game folder>\mod_configs\survey_design.ini` using the
setting name below; `none` turns a key off. In game, **Num.** shows a card with your own keys.

| Default key | Setting name | What it does |
|---|---|---|
| Ctrl+U | `show hud` | Show or hide the survey slip |
| Numpad . | `show keys` | Show or hide the key card |
| Ctrl+L | `area survey` | Capture the original ground (automatic on a site's first load); twice to re-take it; while capturing, stop |
| Ctrl+PageUp | `radius up` | With no design loaded, a bigger original-ground capture round you (10, 25, 50, 100, 200 m half-width) |
| Ctrl+PageDown | `radius down` | With no design, a smaller capture round you |
| Ctrl+O | `show in world` | Show or hide the design drawn in the world |
| Ctrl+I | `world detail` | Cycle the overlay's detail: focus on the selected colour, everything, stakes only, lines only |
| Ctrl+M | `show map` | Open or close the map window (contours, design, curves, sticks; click a stick to select it, click empty map to select none; EDIT: drag to move, right-click to add (ADD TO picks the colour, or starts a new pad / road), Delete or middle-click to pull; FILES opens the output folder, CLEAR <colour> twice to remove a colour) |
| Ctrl+B | `volumes` | Measure cut and fill of the design against the ground; again to hide or re-measure |
| Ctrl+E | `export design` | Export the shown sticks or design (LandXML, PNEZD, sticks CSV) and a `.dtdesign` share file |
| Ctrl+J | `import design` | Import the newest shared design from `<output folder>\import`: once to see what it holds, again within 10 s to plant it (or IMPORT on the map); Numpad 0 undoes it |
| Numpad 9 | `next stake` | Next stake of the selected colour |
| Numpad 7 | `previous stake` | Previous stake of the selected colour |
| Numpad 1 | `next colour` | First stake of the next colour |
| Numpad 3 | `nearest stake` | Stake nearest to you |
| Numpad - | `clear selection` | Select no stake (the slip, the world and the map highlight none); a click on empty map with EDIT off does the same |
| Numpad 8 | `raise stake` | Raise the selected stick by the edit step |
| Numpad 2 | `lower stake` | Lower the selected stick by the edit step |
| Numpad 5 | `type height` | Type the selected stick's height |
| Numpad * | `level colour` | Set every stick of the colour to the selected stick's height |
| Numpad / | `grade road` | Even slope from a road's first stick to its last, or only between the sticks marked RAMP FROM / TO on the map (marks not yet tried in game) |
| Numpad 4 | `move stake here` | Move the selected stick to where you stand, keeping its height |
| Numpad 6 | `snap to curve` | Snap the selected stick onto a ring of another colour's road curve |
| Ctrl+Numpad 4 | `snap to edge` | Snap the selected pad stick or road end onto the nearest edge of another colour's road, at its height *(not yet tried in game)* |
| Ctrl+Numpad 0 | `delete stake` | Remove the selected stick (through the game's stick tool); undo plants it back |
| Numpad 0 | `undo edit` | Undo the last stick edit (up to `undo steps`, default 50) |
| Ctrl+Numpad 8 | `curve radius up` | Bigger radius for the selected bend |
| Ctrl+Numpad 2 | `curve radius down` | Smaller radius for the selected bend |
| Ctrl+Numpad 5 | `place curve sticks` | Plant a stick on every ring of the selected road's curves, in a free colour; undo removes them |
| Ctrl+Numpad 9 | `curve bank up` | 0.5 % more bank on the selected bend (outside of the curve up) *(experimental)* |
| Ctrl+Numpad 3 | `curve bank down` | 0.5 % less bank on the selected bend; at a set 0 % once more: back to auto (design speed) or the default *(experimental)* |
| Ctrl+Numpad 6 | `bake bank to pad` | Bake the selected road (curves, banks, run-offs) into a pad of grade sticks along both edges, in a free colour, so the game itself has the banked road; undo removes them *(experimental)* |
| Ctrl+Numpad 7 | `loop road` | Make the selected stick's road a closed loop, linked in the order its sticks were placed, or an ordinary road again. With Shift: tidy the loop to the shortest way round *(experimental, not yet tried in game)* |
| Ctrl+Numpad 1 | `loop stick later` | Move the selected stick one place later round its loop *(experimental, not yet tried in game)* |
| Numpad + | `follow curves` | Blades follow curves on / off: the game's grade hold, grade grid and contours follow the road curves and banks, or the straight lines between sticks again *(experimental)* |
| Ctrl+G | `group owners` | Multiplayer: open the group owners panel, where the host picks who may edit each stick colour *(experimental)* |

The editing keys (Numpad 8, 2, 5, *, /, 4, 6, 0 and Ctrl+Numpad 4) work on the game's sticks, with `stakeout from = sticks`.

On the map *(not yet tried in game)*: **Ctrl+Shift+click** two sticks of a road to mark RAMP FROM and TO for Numpad / (plain Ctrl+click adds a stick to the selection; Shift+drag boxes several).
With **VEHICLE** on, **right-click** pins the design vehicle (again lets it go; in EDIT use **Shift+right-click**),
**Ctrl+mouse wheel** turns it and **Ctrl+right-click** lines it up with the road again. The button beside VEHICLE
picks the vehicle (click: next, right-click: the one before).

The start state of blades follow curves and the banks' defaults are settings (`blades follow curves`, `bank percent`,
`design speed kmh`, `bank max percent`, `bank runoff m` (0 = auto), `road width m`, see the player guide). The hold itself is the game's own **Hold grade** control.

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
