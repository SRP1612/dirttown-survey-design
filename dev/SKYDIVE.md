# Dirt Town • Survey and Design • Skydive playbook

Each take should teach one action a player can repeat. **Stay on foot or in the site map.** The player handles all vehicle testing, including map vehicle previews, turning checks, driving, blade tracking and earthmoving.

## Copy into Skydive

Attach this file or open it where Skydive can read it. Use a session with direct access to the game window.

> Follow the Skydive playbook in Dirt Town. Run the input check, then A and B on the confirmed disposable solo site. Stay on foot and skip every vehicle feature. Capture each tool in use and its visible result. Inspect the screen after each action. Skip blocked takes and continue independent ones. Stop on lost focus, unexpected save, or player takeover. Return a take log with timestamps, missing shots and confusing controls. Leave the map in VIEW.

**Full tour** — Replace “A and B” with “A through E, then three unused variations”. For repeat sessions attach the previous log, reuse verified setups and prioritize missing shots. If the yard or road already exists, confirm which colours are available for edits before reusing them.

## Player setup

- Load a disposable single-player save in daylight. Stand on foot beside a gentle hillside with open space and at least two unused colours. Confirm the site is safe to edit. Start with the map closed.
- Use 1920×1080 or higher at 16:9, Num Lock on, preferably `stakeout from = sticks`, `road curves = on` and the top-left HUD. Let automatic original-ground capture finish.
- For GIFs, start Bandicam or OBS with the cursor visible. Check a short recording for a readable map and moving pointer. Note the start time. F8 alone produces stills. Optional `playtest mode = record` adds evidence for [later review](PLAYTEST.md). Run only one input controller.

## Input check and capture rules

1. Confirm the game has focus, the player is on foot and no dialog is open. Without a confirmed disposable save, only view. Never manage saves, import, clear a site, replace original ground, change bindings or publish anything.
2. Press **Ctrl+M** once. Look for contours and the toolbar. Read the active tool. Stop if someone else's draft is open. Choose **VIEW**. Open **KEYS** and check the bindings, then close the panel. Prefer displayed bindings over defaults.
3. Zoom one wheel step over a landmark. Drag empty map a short distance in VIEW and release. Verify the landmark moved. If dragging fails use **ME**, **FIT** when sticks exist, and wheel zoom. Skip drag-only takes. If the map won't open, stop and report what happened.
4. Press **F8** for a test still. Allow more than five seconds between dumps. If F8 fails use confirmed video timestamps. If neither capture method works, stop before editing. A keypress alone cannot verify a saved frame.

**For each loop** hold the starting frame two seconds, point to the control, act once and hold the result two seconds. Aim for 5–10 seconds. Keep setup and F8 hitches outside the loop. For a fleeting message capture immediately and use video for the other frame. Keep zoom and angle fixed for comparisons. Show the selected ID, changed geometry and value together. Park the cursor clear of text.

**Before editing** check the tool, colour and selection count. Edit only this run's creations or explicitly designated demo colours. Inspect the screen before retrying any input. Right-click on the map cancels your own active drawing but can plant a stick in ordinary EDIT. **Ctrl+D** cancels a tool or deselects. Verify the toolbar after cancellation. **FOCUS** hides controls while leaving tools active.

## Capture route

### A • Turn a hillside into a level yard

- [ ] **A1 Preview** — Near the player choose **EDIT → DRAW → NEW PAD**, an empty colour, **2 corners**, **Level**. Click the first corner midslope. Move diagonally across contours. Pause on the outline and estimates. The second click plants the rectangle.
- [ ] **A2 Result** — Click the opposite corner. Select two corners separately to show matching **MARK** heights. Enable **CUT/FILL**. Frame red cut uphill and blue fill downhill if both appear.
- [ ] **A3 Map to ground** — Return to VIEW. Close the map with **Ctrl+M**. Show the slip with **Ctrl+U** if hidden. Frame the yard on foot and toggle **Ctrl+O** to capture overlay off and on. Reopen the map.

### B • Show what an edit changes

- [ ] **B1 Batch edit** — In EDIT select one yard corner, then **Ctrl+click** its neighbour. Verify exactly two selected. Capture rings and count. Click **+0.1** once if shown. Inspect the raised edge.
- [ ] **B2 Undo loop** — Hover **UNDO** to confirm the action. Record **Ctrl+Z**, pause, **Ctrl+Y**, pause, then **Ctrl+Z** to restore the level yard. Check heights. Stop if history names a different edit. Use toolbar buttons if shortcuts fail.

### C • Draw a road and read its grades

- [ ] **C1 Draft** — Choose **EDIT → DRAW → NEW ROAD**. Verify an empty colour without “continuing”. Start near the yard. Pause over the next point with dashed length, bearing, height and grade visible. Click it, add a bend, then demonstrate **Undo point** and replace the bend.
- [ ] **C2 Profile** — Make a six-point open S across the slope. Leave long approaches and a yard corner within 30 m of the road edge. Press **Enter** or **Finish**. Select an interior road stick and open **PROFILE**. Show the blue design and ground lines. Click a chart marker and show the matching map selection.
- [ ] **C3 Diagnosis** — Enable **LAYERS → Grades**. Zoom until percentages fit. Open **CHECK DESIGN** and click a grade finding if present. Frame the row and highlighted pair together. If none appears, try V5 later.

### D • Connect the designs

- [ ] **D1 Ramp** — Choose uneven grades. **Ctrl+Shift+click** road points 2 and 5 in order, or select each and use **EDIT → RAMP → Ramp from / Ramp to**. Capture the dashed range and FROM / TO. Choose **APPLY RAMP**. Show the solid checked stretch and verify endpoint heights stayed fixed. Capture the even grade on foot if visible. Targets 36–37.
- [ ] **D2 Snap** — Select a yard corner beside the road. Frame the gap and selected ID on foot. Take the before still, wait over five seconds, then press **Ctrl+Num4** once. Capture the edge, distance and height message immediately without moving. Verify the new position. Undo only a confirmed snap. Skip if another road could be nearer or numpad input fails. Targets 38–39.

### E • Read the finished site

- [ ] **E1 Quantities** — With the map closed and slip visible, press **Ctrl+B** if totals are absent or stale. Wait for measurement. Capture CUT and FILL, then **Ctrl+Shift+B** for detail. Ctrl+B again with unchanged data hides the numbers.
- [ ] **E2 Layers** — Show map **CUT/FILL** off and on, then **LAYERS → vs now / vs original** if available. These change the tint comparison. Undisturbed terrain may look identical. Never infer progress from switching layers.
- [ ] **E3 Overview** — In VIEW use **FIT** to frame road and yard with labels, then **FOCUS** for a clean view. Restore panels. On foot select the road and cycle **Ctrl+I** through all four WORLD modes. Pause at each and restore the initial mode.

## Rotate three variations per session

Use fresh colours for new shapes. If space runs out, switch to viewing existing work. Target numbers refer to the [screenshot list](SCREENSHOTS.md). Check current coverage before treating older targets as missing.

| ID | Action | Frame to keep |
| --- | --- | --- |
| V1 | NEW PAD → Freeform. Trace a clipped-corner yard. Pause before Enter. | Five or six corners, area and estimates |
| V2 | NEW PAD → 2 corners → Sloped. Set +2% east with Grade and Dir. Rotate with Turn before starting. | Direction and grade, then differing corner marks |
| V3 | After point one of a new road, right-click Lock grade, enter -2.375, press Enter and move the pointer. | Length and height changing while grade holds |
| V4 | Select a broad bend. Use Ctrl+Num8 for radius, then Ctrl+Num9 for bank. Inspect each change. Enable Curves, Bank diagram and CUT/FILL as useful. | Separate takes of arc change and bank labels with tint (#40) |
| V5 | Draw three straight legs with successive grade locks of +5%, +12% and +18%. Finish and enable Grades. | Percentages, warning card and actual bands under current settings, then a side view on foot (#42–43) |
| V6 | In PROFILE select the high marker of a steep leg and lower it slightly. Recheck both adjacent grades and CHECK DESIGN. | Same marker and slopes before and after, even if a warning remains |
| V7 | In VIEW click a legend swatch, inspect the world, then restore it. | Hidden tag with map still populated and matching world change |
| V8 | On foot tap Mouse3 aimed at a stick. Select the next with Num9 if available. | STAKE ID and world highlight moving together |
| V9 | Shift-drag from empty map around points in VIEW. Ctrl+click one to remove it. | Box, rings and count dropping by one |
| V10 | On foot frame a line partly buried by a hill. Toggle Ctrl+Shift+O and restore it. | Same line occluded and visible |
| V11 | On a sloped pad select one corner then Ctrl+click its neighbour. Choose Level to first. | Matching MARK values on just that edge |

## Wrap and review

Finish or cancel your own draft, restore temporary visibility changes and leave the map open in VIEW. Leave demonstration designs in the disposable save. Report remaining changes. Do not overwrite guide assets or distribute dumps.

Return one line per attempt. Mark **verified** only after viewing the saved frame or clip. Otherwise use **unreviewed**, **partial** or **blocked**. For surprises record the starting selection, exact input, expectation, actual result and time. Capture the fault before recovery. Leave formal sign-off to the player.

```text
Run / build / site alias / resolution / recording start / colours created
ID | video in–out or F8 time | visible proof | status | retake or issue
Next run | missing IDs | remaining edits | input limits
```

After gameplay, match timestamps to ZIPs under **Esc → OPEN DUMPS FOLDER**. Use **shot_ui.jpg** for tools and overlays. **shot.jpg** is the clean 3D view. Keep account names, save details and logs private. Stage selections in a fresh local folder using names such as `D2_snap_before.jpg`, `D2_snap_after.jpg` and `D2_snap.mp4`.

Keep the full-resolution video master. For a GIF trim to one action, crop around control and result together, and start at 12 fps and 960 px wide. Check text at display size and watch twice. If numbers blur, pair the clip with a full-size still. See the [illustrated guide](../docs/GUIDE.md) and [default keys](../docs/KEYS.md).
