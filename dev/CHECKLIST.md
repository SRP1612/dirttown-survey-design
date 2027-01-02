# Survey and Design tool checklist

177 scenarios cover 96 map event names, 556 settings and 16 radial labels. These are inventory counts. Linked tests are related sources, never proof of a pass.

Choose a [playtest run](checklist/RUNS.md) or [update private progress](checklist/README.md#choose-cases-for-a-recording) for the tested build and edition. Edit the linked TOML files and run `python -I dev/checklist.py --write` to regenerate this page.

[Bake](#bake)
[Bank](#bank)
[Complete](#complete)
[Curve](#curve)
[Data](#data)
[Design](#design)
[Display](#display)
[Draw](#draw)
[Edit](#edit)
[Evidence](#evidence)
[Junction](#junction)
[Keys](#keys)
[Machine](#machine)
[Map](#map)
[Owners](#owners)
[Pad](#pad)
[Path](#path)
[Points](#points)
[Project](#project)
[Radial](#radial)
[Road](#road)
[Share](#share)
[Snap](#snap)
[Source](#source)
[Survey](#survey)
[Tracking](#tracking)

## Bake

### Bake a long road across colours

[`bake.divide`](checklist/editing.toml) · [Plant a project pad as game stakes](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) · [bake_sections_test](../mod/tests/bake_sections_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Use an open road with enough bends or grade changes to need over 256 stakes. Leave two empty colours. Select one point and choose Bake > Auto subdivide road. Cancel, lock the second colour and retry. Unlock it, select the two end points in reverse order and use Auto subdivide section. Confirm and check both game grids at the join. Undo. Repeat from S&D points.
- **Expect** The preview lists colours and counts in road order, with no more than 256 stakes per pad. Cancel and insufficient colours leave all stakes untouched. The two grids overlap at the join without duplicate stakes, a gap or a step in grade. Hold Grade works on each colour. One Undo removes the batch and preserves the source road.
- **UI and guide capture** Capture the ordered colour counts and join markers, the refusal with one spare colour and both grade grids at the same join. In zh-CN and en, compare the same view. Show the proposed colour order and confirm button, then a refusal with no free colours. Compare spacing and nearest-point advice, the selected point list and multiline planting notes. Check that a language switch leaves the reviewed plan unchanged.
- **Actions and defaults** `BakeBank`, `PreviewGameBake`, `ConfirmGameBake`

### Try one guest bake with an unmodded host

[`bake.guest`](checklist/design.toml) · [Guest experience](../docs/GUIDE.md#guest-experience) · [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [test_compare_stakes](../dev/test_compare_stakes.py)

- **Try** On an authorized disposable copy, agree on an empty colour. Only the guest runs S&D. Use a build with guest requests enabled and Road curves on. Check that no guest bake switch appears in Settings. Select a short open three-stick Game stakes road in View. In Bake choose Bake roadway to game pad. Cancel once, then preview again and confirm with host consent. Repeat as guest and host from private S&D points using Elements on R01, a pad and selected points. Lock Red, check the next permitted destination and retry after a reconnect.
- **Expect** For a short road or section check the guest preview. Try Auto subdivide and verify each permitted empty destination with the host. A build with guest requests disabled must block the bake even with an old On setting. Cancel sends nothing. A stale preview cannot plant after rejoin. The private layout stays local. Only confirmed stakes appear in empty permitted colours. Stop on refusal, conflict, timeout or partial placement. After an untouched minute compare the previewed pad mode, count and marks on both PCs with F8. If they agree, raise and restore one stake in the game, compare F8 again, check Hold Grade and repeat F8 after rejoin. A local observation alone cannot verify the other PC.
- **UI and guide capture** Capture the guest build without a Settings switch, disabled Pads action in a build with guest requests off, preview with colour, count and consent, progress and final result. Compare the same colour on the host before any height change. Keep F8 data private and omit player details.
- **Actions and defaults** `BakeBank`, `PreviewGameBake`, `PreviewSelectedBake`, `ConfirmGameBake`, `road curves = on`

### Verify a plant and Undo against existing stakes

[`bake.restore`](checklist/editing.toml) · [Plant a project pad as game stakes](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) · [bake_test](../mod/tests/bake_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [road_strip_test](../mod/tests/road_strip_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [test_compare_stakes](../dev/test_compare_stakes.py)

- **Try** Use a disposable named solo save with an unrelated native stake group and an empty unlocked colour. Take F8 before planting. In S&D points Edit use a 6 m road with a banked turn and Pad max edge at 3 m. Preview the whole road from Elements, cancel and repeat via Bake > Bake roadway to game pad. Verify the spare colour, confirm, capture F8, undo once in Game stakes and capture again.
- **Expect** Elements closes for the preview. Orange marks extra game coverage across the bend. The message reads as advice, is not red and says you can still confirm. It reports the area and how many triangles S&D keeps when trimmed. HERE distinguishes trimmed faces from ground outside the pad. Both edges and the count match the plan. The unrelated group survives. Compare native records before and after Undo with dev/compare_stakes.py. Missing sticks.toml leaves restoration unverified. Check the source road again in S&D points.
- **UI and guide capture** Show the uncovered controls, orange and teal coverage, trim warning, game grid, HERE on a removed face, colour counts and post-Undo view. At 1600 × 1000 with the default right-hand map, capture the full bake and Undo notices while the toolbar stays in place. Keep dumps private.
- **Actions and defaults** `PreviewGameBake`, `ConfirmGameBake`, `Undo`, `road curves = on`, `pad max edge m = 0`

### Preview a fitted roadway section

[`bake.section`](checklist/editing.toml) · [Plant a project pad as game stakes](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) · [road_strip_test](../mod/tests/road_strip_test.cpp), [stake_convert_test](../mod/tests/stake_convert_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On an open banked S&D road pick a bend, then Ctrl+click an earlier point with intervening points. Choose Bake > Bake roadway section. Cancel, then try a tight return where the edges fold. Check a closed loop and a fork in Elements and Bake. On an open road try a steep grade change and a dense banked bend. Preview a road whose bank rolls in over about 5 m to 10 degrees, then raise that bank to 20 degrees. Bake points 1 through 5, then preview 5 through 6 with a different colour near point 6. Compare both overlap options when offered. Bake 1 through 4 and then 4 through 7 in both orders. Repeat beside an older pad with rows 0.8 m apart at the join. Cancel, preview again, confirm and undo. Block both ends and repeat. Bake a tight S&D bend, change its grade and bake the same stretch again. Repeat with the first colour locked.
- **Expect** Coverage follows both edges in road order, includes intervening points and ends halfway around the selected bend. Cancel leaves game stakes untouched. A fold highlights the bad edge in red without planting. Loop and junction actions explain why they are disabled. If no accurate fit clears the game gap, Show on map locates the red pair. The 10 degree road fits with stakes at least 0.5 m apart and the project bank unchanged. At 20 degrees the refusal names the leg and the point whose Bank to lower. A capacity failure shows the fitted count. Preview any suggested section to check the count. The circled row clears existing stakes by at least 0.5 m without moving design points. If there is no room for overlap at a shared point, check the inward distance and inspect the gap between grids. Undo removes only the new pad. Show on map marks each conflict separately. A suggestion needs room for both sections. A repeat bake fits beside the first or names the colour it replaces and the stake count. Cancel keeps both. Confirm removes only that bake and one Undo restores it. A locked bake is never replaced, and in multiplayer none is.
- **UI and guide capture** Capture Bake, the shaded section with colour and count, the disabled command, the red pair with measured spacing and the suggested section preview. Show the adjusted end stakes, extension or inward distance, overlap control and multiple red pairs.
- **Actions and defaults** `PreviewGameBake`

### Bake selected points only

[`bake.selected`](checklist/editing.toml) · [Bake selected points](../docs/GUIDE.md#bake-selected-points) · [playtest_integration](../mod/tests/playtest_integration.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [stake_convert_test](../mod/tests/stake_convert_test.cpp)

- **Try** Select four corners of a rectangular S&D pad with a raised centre. Preview Bake > Copy selected points to game stakes and cancel. Include the centre, preview again and cancel. Repeat without one corner.
- **Expect** The first preview lists four pad stakes, the second five. Cancelling preserves the source and native layout. A missing corner blocks the copy even with the centre selected.
- **UI and guide capture** Record the map from opening the preview through cancellation to check responsiveness. Capture the numbered points, pad mode and count, then the refusal.
- **Actions and defaults** `PreviewSelectedBake`

### Copy consecutive road points as straight links

[`bake.span`](checklist/editing.toml) · [Bake selected points](../docs/GUIDE.md#bake-selected-points) · [stake_convert_test](../mod/tests/stake_convert_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** In S&D points select #3 then #2 on a banked open road. Preview Bake > Copy selected points to game stakes and cancel. Try #1 and #3, then two roads with identical display colours and finally a whole closed loop. Try two consecutive points 25 cm apart.
- **Expect** Only the consecutive pair previews as a road. A gap, mixed elements and an entire loop cannot plant. A valid copy uses straight links and 2 cm height steps. Native numbering may reverse without changing the path. A spacing refusal identifies both selected point numbers and the minimum gap.
- **UI and guide capture** Show the selected numbers, road mode, height and banking note, then each disabled action or refusal. Flag any text promising identical numbering.
- **Actions and defaults** `PreviewSelectedBake`

### Bake a switchback without shortcuts

[`bake.switchback`](checklist/editing.toml) · [Plant a project pad as game stakes](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) · [bake_sections_test](../mod/tests/bake_sections_test.cpp), [stake_convert_test](../mod/tests/stake_convert_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On a disposable solo site draw an S&D road of four 120 m legs, 14 m apart, with a point at each end and the middle of every leg. Leave four colours empty. Select every point and choose Bake > Copy selected points to game stakes. Cancel, lock one colour and retry. Unlock it, preview and confirm. Undo. Then use Bake roadway to game pad with four and five empty colours. Repeat the copy with six legs, and with one gentle bend. On the four-leg road set a 2% crown. Preview the pad, lock the destinations and retry, then unlock, confirm and Undo.
- **Expect** The copy previews four colours in road order. In the game each colour follows its own leg, with no link between legs, and the colours overlap in the middle of a leg. With three free colours the message says four are needed. The pad needs five colours and is refused with four. Six legs exceed the limit of five and give both counts. Every refusal leaves the design and stakes unchanged. The gentle bend stays on one colour. One Undo removes each batch. A crowned pad keeps both lanes and the middle row in each colour. Rejected plans plant nothing and preserve the source.
- **UI and guide capture** Capture the four colour labels, their separate lines and the ordered counts, the refusal with both counts and the game's own links along every leg after planting. Compare both lanes of the pad grids across a hairpin, including the crown row and all split warnings.
- **Actions and defaults** `PreviewSelectedBake`, `PreviewGameBake`, `ConfirmGameBake`

### Find grading and sharing controls in Bake

[`bake.toolbox`](checklist/editing.toml) · [Check a banked road with a guest](../docs/GUIDE.md#check-a-banked-road-with-a-guest) · [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Select one road, a pad and a mixed group at two UI scales. Create an S&D pad. In co-op open Bake as host and guest after a host bake.
- **Expect** Properties has no bake button and notes wrap between words. A project strip stays local. In a build with guest requests disabled, guests see grey bake actions and can still open the snapshot and check MATCH and revision. Only the host plants.
- **UI and guide capture** Capture Properties, the Bake actions and both snapshot panels with revision visible.
- **Actions and defaults** `BakeBank`, `DesignSync`

### Preview and plant a whole element

[`bake.whole`](checklist/editing.toml) · [Plant a project pad as game stakes](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) · [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [stake_convert_test](../mod/tests/stake_convert_test.cpp)

- **Try** On a solo copy with a spare unlocked colour, right-click a notched pad in Elements and choose Bake design pad to game pad in View. Double-click Switch to Edit, check nothing was planted, then cancel. In Edit compare Bake > Bake design pad to game pad, confirm and undo in Game stakes.
- **Expect** Both previews warn that the game fills the notch. View offers Switch to Edit in place of Confirm bake. Switching keeps the preview and plants nothing until Confirm bake is clicked separately. Cancel keeps S&D points active. Confirmation plants the previewed pad. One Undo removes it and the source notch survives.
- **UI and guide capture** Capture the source outline, warning and destination with Switch to Edit in View, then Confirm bake in Edit. Compare the game grid across the notch and the restored source.
- **Actions and defaults** `PreviewGameBake`, `ConfirmGameBake`

## Bank

### Set a bend bank

[`bank.angle`](checklist/design.toml) · [Banked curves (superelevation)](../docs/GUIDE.md#banked-curves-superelevation) · [bank_test](../mod/tests/bank_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [settings_spec_test](../mod/tests/settings_spec_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** At 1280 x 800 select a fitted bend, open Properties > Transitions > Banking and set a manual bank. Choose Percent in Units & HUD and type 6. Check default and maximum automatic bank. Switch back to Degrees, reopen and reload. Reject negative values, a crown above 10 degrees and banking above 100%. Fold the controls, undo and reopen. Set a bank again, step it up and down and lower it to zero. Step down once more to return to Auto.
- **Expect** Each step changes bank by half a degree. Manual zero keeps any crown. Unit changes leave geometry and Undo history unchanged. Six percent is about 3.43 degrees. Auto restores the configured bank at zero design speed.
- **UI and guide capture** Show the manual value, outer-edge rise and the return to Auto on the same bend. In zh-CN and en, compare the same view. Show radius, bank angle and the smooth entry toggle on a fitted bend. Compare the graph legend and the entry and exit lengths with the vertical curve tooltip.
- **Actions and defaults** `Bank`, `SetBank`, `curve bank up = Ctrl+Numpad9`, `curve bank down = Ctrl+Numpad3`, `bank angle deg = default`, `bank units = degrees`

### Bake a banked road to game stakes

[`bank.bake`](checklist/design.toml) · [Bake a Game stakes road](../docs/GUIDE.md#bake-a-game-stakes-road) · [bake_test](../mod/tests/bake_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On a disposable solo Game stakes site with curves enabled, select a three-stick banked bend in Edit. Choose Bake > Bake roadway to game pad. Check the preview, confirm into an empty unlocked colour and undo. Repeat with Ctrl+Num6 and with Bake road on the second wheel page, in Game stakes and S&D points. Open How baking works in Bake. Repeat the preview with no spare colour. Compare a 6 m Game stakes road with a 4 m grading half-width.
- **Expect** Every entry opens the same map preview in Edit and plants nothing until Confirm bake. Pressing the shortcut again never confirms. The help lists four steps and the original road stays unchanged. Paired edge heights follow local width and bank. One undo clears the baked pad. With no spare colour the bake refuses without planting.
- **UI and guide capture** Show the new pad colour, reported count and edge pairs at the bend. Capture the refusal separately. Show 8 m measured and 6 m drawn with the preview and confirmation controls.
- **Actions and defaults** `BakeBank`, `ConfirmGameBake`, `bake bank to pad = Ctrl+Numpad6`, `road width m = 6`

### Compare a baked bank with a guest

[`bank.coop`](checklist/design.toml) · [Check a banked road with a guest](../docs/GUIDE.md#check-a-banked-road-with-a-guest) · [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On a disposable co-op site, have the host bake a banked three-stick road into an empty colour. Compare that colour on both PCs before using Hold Grade. Try S&D tracking as a guest.
- **Expect** Check whether both grade grids show the same high edge. Stop on any mismatch or incomplete bake and collect paired F8 reports. With Hold Grade off, the guest can track the selected Game stakes road in their own seat without changing the stakes.
- **UI and guide capture** Capture the host's new pad colour and count, both game grids at the same bend and the guest TARGET with Hold Grade off.
- **Actions and defaults** `BakeBank`, `ToggleFollowCurves`, `bake bank to pad = Ctrl+Numpad6`, `follow curves = Ctrl+T`

### Warn when a baked road changes

[`bank.rebake`](checklist/design.toml) · [Bake a Game stakes road](../docs/GUIDE.md#bake-a-game-stakes-road) · [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** As host, bake a flat Blue bend into Green. Edit another road, then raise Blue's bank to 11.5 degrees in several clicks. Restore the original bank, change it again, then remove the old pad. Repeat solo with a section.
- **Expect** Only Blue triggers the warning. One toast per change from current to outdated, with a reminder on the slip. Green stays unchanged. Restoring the road or removing the pad clears the reminder. No warning for a cancelled preview or failed bake.
- **UI and guide capture** Capture both colour names on the slip and full-screen map, then the cleared reminder after restoring the bank.
- **Actions and defaults** `BakeBank`, `ConfirmGameBake`, `bake bank to pad = Ctrl+Numpad6`

### Compare automatic bank and runoff

[`bank.runoff`](checklist/design.toml) · [Banked curves (superelevation)](../docs/GUIDE.md#banked-curves-superelevation) · [bank_test](../mod/tests/bank_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On two long bends set a positive design speed and a maximum auto bank. Open Properties > Transitions > Banking, enable Smooth bank entry, set 20 m runoff and compare tangent shares of 1 and 0.67.
- **Expect** The tighter bend gets at least as much bank within the cap. On an unconstrained approach the tilt starts about 20 m then 13 m before the curve. Restore settings.
- **UI and guide capture** Capture the Bank Diagram with curve start and both transition lengths readable.
- **Actions and defaults** `design speed kmh = 0`, `bank max deg = default`, `bank auto transition = on`, `bank runoff m = 20`, `bank runoff on tangent = 1`

### Keep a baked road in the project

[`bank.strip`](checklist/design.toml) · [Plant a project pad as game stakes](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) · [road_strip_test](../mod/tests/road_strip_test.cpp), [independent_test](../mod/tests/independent_test.cpp)

- **Try** In S&D points, select a banked road with curves enabled. In Edit choose Bake > Create S&D surface strip. Find the new strip in Elements and try to edit one point.
- **Expect** The strip is a separate read-only pad. Its source road remains editable and no game stakes are planted.
- **UI and guide capture** Capture the strip and source road codes with the read-only state visible.
- **Actions and defaults** `BakeBank`, `road curves = on`, `bake bank to pad = Ctrl+Numpad6`

## Complete

### Complete and the F10 machine menu

[`complete.spawner`](checklist/controls.toml) · [S&D Complete](../docs/GUIDE.md#sd-complete) · [complete_host](../mod/tests/complete_host.py), [manual_install](../mod/tests/manual_install.py)

- **Try** On a disposable Complete install with fresh loader settings and a second trusted plugin, open F10 in solo play and close without ordering. Check Ctrl+M and the other plugin. Quit, set spawner = false in mod_configs/mod_loader.ini, restart and repeat. Restore the settings.
- **Expect** The loader reports 4.1.7. Only the first run opens the machine menu. Neither run places an order. The map and the other plugin work on both runs.
- **UI and guide capture** Capture the loader version, the machine menu and the F10 menu off message after restart.

## Curve

### Step down from a fitted loop radius

[`curve.loop`](checklist/design.toml) · [Road alignments and curves](../docs/GUIDE.md#road-alignments-and-curves) · [align_test](../mod/tests/align_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Load a 20 m square loop with curves on and saved radius requests of 30 m and 10 m on adjacent bends and 4 m on the other two. Step down once on the 30 m bend. Repeat with the two requests swapped.
- **Expect** Both adjacent bends initially fit 10 m. One step down from the capped bend selects the next preset, 8 m.
- **UI and guide capture** Show RADIUS m, Fits and both arcs before and after the step, including the closing leg.
- **Actions and defaults** `Radius`, `road curves = on`, `curve radius down = Ctrl+Numpad2`

### Fit a horizontal bend

[`curve.radius`](checklist/design.toml) · [Road alignments and curves](../docs/GUIDE.md#road-alignments-and-curves) · [align_test](../mod/tests/align_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Enable Road curves on a road with a short bend. Compare the default radius with a typed decimal radius. Step it up and down, then request a larger radius than fits.
- **Expect** The displayed fitted radius respects the available legs. An invalid text entry preserves the last valid radius.
- **UI and guide capture** Show the requested radius, Fits value and matching bend colour without obscuring the arc.
- **Actions and defaults** `Radius`, `curve radius up = Ctrl+Numpad8`, `curve radius down = Ctrl+Numpad2`, `road curves = on`, `curve radius = 15`

### Plant stakes along a curve

[`curve.rings`](checklist/design.toml) · [Road alignments and curves](../docs/GUIDE.md#road-alignments-and-curves) · [align_test](../mod/tests/align_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select a curved Game stakes road with a free colour. Compare two ring spacings and restore the setting. Check the hint before opening More tools. Use Place Curve Stakes, undo and repeat with the rebound shortcut.
- **Expect** Show the guide and grading colours and actual count. Check the new colour on the game grid before Hold Grade. Skip crowded rings and locked colours. One undo removes the planted group and its labels. No success on refusal. S&D Curve points creates no wooden stakes.
- **UI and guide capture** Capture the hint, then the placement message and both legend roles with a skipped ring visible. Confirm the original stakes remain.
- **Actions and defaults** `PlaceCurveSticks`, `place curve sticks = Ctrl+Numpad5`, `curve stick spacing = 5`

## Data

### Export for Civil 3D

[`data.coordinates`](checklist/field.toml) · [Exporting terrain and designs](../docs/GUIDE.md#exporting-terrain-and-designs) · [stakeout_test](../mod/tests/stakeout_test.cpp), [test_dt_sticks](../tools/tests/test_dt_sticks.py)

- **Try** Export a known layout with a nonzero false origin to a test folder. Compare one off-axis point in the CAD and game-coordinate files.
- **Expect** Easting equals x plus origin easting. Northing equals origin northing minus z. Height stays metric.
- **UI and guide capture** Pair the export confirmation with a redacted coordinate example showing column order.
- **Actions and defaults** `Export`, `origin easting = 0`, `origin northing = 0`, `output folder (empty)`

### Import a single colour offline

[`data.return`](checklist/field.toml) · [Bringing a Civil 3D design back into Dirt Town](../docs/GUIDE.md#bringing-a-civil-3d-design-back-into-dirt-town) · [test_dt_sticks](../tools/tests/test_dt_sticks.py)

- **Try** With the game closed, use dt_sticks.py on a disposable save copy. Import a two-colour CAD fixture to a separate output with --only green and a known false origin. List the result.
- **Expect** Only green changes. Its first and last points match the game coordinates after reversing the false origin. The input stays untouched.
- **UI and guide capture** Show the filtered colour count and coordinates in a redacted listing without save or account paths.

### Survey terrain with the optional tool

[`data.terrain`](checklist/field.toml) · [Exporting terrain and designs](../docs/GUIDE.md#exporting-terrain-and-designs) · [test_dt_survey](../tools/tests/test_dt_survey.py)

- **Try** With a compatible loader and an unpaused site, use the terrain survey dry run on a bounded map before sampling a small rectangle. Compare the planned spacing with the output grid.
- **Expect** Dry run reports the estimated count without doing the full survey. The sample respects the chosen spacing.
- **UI and guide capture** Show the estimate and a short redacted grid excerpt with units.

## Design

### Follow the Steam host automatically

[`design.auto`](checklist/design.toml) · [Automatic sync on Steam](../docs/GUIDE.md#automatic-sync-on-steam) · [sync_log_test](../mod/tests/sync_log_test.cpp), [sync_steam_test](../mod/tests/sync_steam_test.cpp), [sync_wire_test](../mod/tests/sync_wire_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Use the same beta on two PCs with different local banks and surveys. Join a hosted Game stakes road. Change a bank from 12.5 to 24 degrees and change a colour rule while the survey is transferring. Reconnect in a new slot with sync on, then again while paused on the same loaded site. Resume explicitly, then leave and reload. Repeat with seven guests and a mixed crew.
- **Expect** Automatic sync follows the current revision and live permissions, waits on differing stakes and gets matching Original HOST codes after transfer. A paused guest changing slots returns to local values and stays paused until resume. A fresh site load starts with sync on. No guest setting or game stake is overwritten. Guests without S&D can still play.
- **UI and guide capture** Show File > Auto sync, revision and MATCH, live Ctrl+G rules, local quantities during transfer and matching Original HOST codes afterward. Check the waiting and manual states. Hide identities.
- **Actions and defaults** `DesignSync`, `GroupOwners`

### Send a Game stakes snapshot

[`design.sync`](checklist/design.toml) · [Send or open a multiplayer snapshot](../docs/GUIDE.md#send-or-open-a-multiplayer-snapshot) · [design_sync_test](../mod/tests/design_sync_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On an authorized two-PC Game stakes site, host exports via File > Export design and locates the .sdsync with Open share folder. Guest uses Open snapshot on a local copy. Change only the host bank from 12.5 to 24 degrees. Compare revisions before and after opening a fresh export. Change a stake height, then close the snapshot.
- **Expect** Manual export and open pause Auto sync. The guest can still see MATCH on an older revision. Only opening the newer file updates the bank in manual mode. Different stakes suspend the view. Close snapshot restores local inputs. No setting writes.
- **UI and guide capture** Capture both File menus, How to share and the Export tooltip distinguishing .dtdesign from .sdsync. Show Design view MATCH with both revisions, both bank values, mismatch warning and Close snapshot. Exclude picker paths. In zh-CN confirm that 设计视图 can still show 一致 on the older revision. Compare the revision and survey code with en, then check that 关闭快照 restores the local view.
- **Actions and defaults** `DesignSync`

### Compare quantities with different local settings

[`design.sync.quantities`](checklist/design.toml) · [Send or open a multiplayer snapshot](../docs/GUIDE.md#send-or-open-a-multiplayer-snapshot) · [design_sync_test](../mod/tests/design_sync_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Use a 7 m road with a 3.5 cut slope and 9 cm tolerance. Guest uses 10 m, no slopes and 2 cm. Open the small snapshot, then a new Export with survey attachment while measuring. Try a damaged attachment, close the view and disconnect.
- **Expect** The small file shows local quantities. A single file with survey gives matching original totals and missing areas. Measurement restarts when the reference changes. A damaged copy is refused. Local settings, controls and survey survive closing.
- **UI and guide capture** Pair Quantities LOCAL with Original HOST and its short code. Compare both PCs in the same units while grading is paused. Show File checks, Close snapshot at small map size and restored guest tolerance.
- **Actions and defaults** `DesignSync`, `ToggleVolumes`, `road width m = 6`, `cut slope = 2`, `fill slope = 2`, `slope reach m = 15`, `volumes = Ctrl+B`

## Display

### Check label stability in a crowded bend

[`display.labels`](checklist/controls.toml) · [Detail modes (Ctrl+F2)](../docs/GUIDE.md#detail-modes-ctrlf2) · [label_place_test](../mod/tests/label_place_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp)

- **Try** Set world detail to Everything. Walk toward a crowded bend until a second point label appears. Stop well inside range. At a road and pad with points snapped together, hide the pad in the world overlay, then reveal it. Move the camera slightly and select the pad point. Restore visibility, selection and detail.
- **Expect** Equal-priority labels settle without swapping or flickering. Where both fit, the road ID keeps its place when the pad returns. Each cut or fill line stays with its ID. Selecting the pad gives its point priority and shows its crosshair and ID.
- **UI and guide capture** Record the approach and several stationary seconds. Keep both IDs in view through the reveal, small camera movements and selection. Capture the road alone, both labels and the selected pad. Distinguish range changes from flicker.
- **Actions and defaults** `CycleWorldDetail`, `World`, `Select`, `world detail = Ctrl+F2`, `show in world = Ctrl+F3`

### German and Simplified Chinese language previews

[`display.language`](checklist/controls.toml) · [Map settings](../docs/GUIDE.md#map-settings) · [settings_spec_test](../mod/tests/settings_spec_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [test_guide_test](../mod/tests/test_guide_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp), [standalone_smoke](../mod/tests/standalone_smoke.cpp)

- **Try** Select a corner of a sloped pad and stand away from it. Compare the slip and More point info in en, fr, de and zh-CN via Settings > Units & HUD. In Bearbeiten > Zeichnen > Neues Planum and 编辑 > 绘制 > 新建场坪 hover both shapes and cycle Height. Begin a rectangle, right-click to cancel and walk across cut and fill. Restore en via Einstellungen > Einheiten & HUD > Sprache (Test) and 设置 > 单位与 HUD > 语言（试行）.
- **Expect** ELEV follows the ground while DESIGN stays at the selected point height. Coordinates, bearing, units and IDs match. HERE keeps the correct direction, colour and depth. The shape toggle and cancel work without planting. Missing glyphs use English. Restoring en preserves the design.
- **UI and guide capture** Record game language and capture all four language choices, paired slip readings, drawing toolbar, draft footer and both shape tooltips at normal and narrow widths. In de check HÖHE, a road named Straße 1, ABTRAG above design, AUFTRAG below and IM SOLL for a difference under 3 cm. Check all six settings headings, the tracking shortcut, bucket limiter choices and vehicle list. Check for clipping, missing glyphs, punctuation starting a line and split angle or Enter instructions.
- **Actions and defaults** `Setting`, `language = en`

### Side slopes around a pad

[`display.pad_slopes`](checklist/controls.toml) · [Detail modes (Ctrl+F2)](../docs/GUIDE.md#detail-modes-ctrlf2) · [pad_slope_test](../mod/tests/pad_slope_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp)

- **Try** On a surveyed hillside select a level S&D pad that is cut uphill and filled downhill, with a road joined to one edge. In Focus walk round it in See-thru and Depth. Toggle Side slopes beside Detail. Cycle every Detail mode, then select the road and return to Everything. Change cut, fill and reach separately. Repeat on a sloped pad, a drawn pad with an inside corner and a pad trimmed by Pad max edge. In Everything compare roads that leave a pad straight, at an angle and on a curve. End another road about 1 m inside a pad's far edge. Move one point and watch the faces follow.
- **Expect** Faces start at the pad edge at its own height. Cut rises and fill falls to first ground contact, a survey gap or the reach limit. The change from cut to fill along an edge is clean. Outside corners fan round and inside corners meet without overlapping. Trimmed edges slope from the kept outline. No face crosses the joined road or a neighbouring pad. Road and pad faces meet on one line with no darker overlap. A road that ends inside the pad leaves the far edge's face whole. Focus shows the selected pad's faces and Everything shows all visible pads nearby. Points or Stakes only, Lines only, Alignment only and Road only show none. The switch hides road and pad faces together and persists. Tint, tracking, map contours, quantities and saved points stay unchanged.
- **UI and guide capture** Pair Side slopes on and off from one camera on the hillside. Include the cut to fill change, one outside corner, the joined road and the yellow pad border.
- **Actions and defaults** `CycleWorldDetail`, `World`, `Select`, `Setting`, `world detail = Ctrl+F2`, `world side slopes = on`, `cut slope = 2`, `fill slope = 2`, `slope reach m = 15`, `pad max edge m = 0`

### Follow a bend without stake lines

[`display.roads`](checklist/controls.toml) · [Detail modes (Ctrl+F2)](../docs/GUIDE.md#detail-modes-ctrlf2) · [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp), [road_slope_test](../mod/tests/road_slope_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Face a curved road beside a pad and a straight road. Starting at Lines only, use Ctrl+F2 for Alignment only and map Detail for Road only. Hide and restore the bent road with its swatch. Cycle back to Focus. Repeat in Game stakes and S&D points. On a surveyed hillside compare a straight road and a banked bend. Toggle Side slopes beside Detail, reopen the map and change cut, fill and reach separately. Compare Terrain depth and See-thru at a shallow first crossing, then excavate the cut.
- **Expect** The yellow centreline follows both roads. Road only adds the cut/fill ribbon. With depth on, red lies on ground above the design and the ribbon stays on while you turn the camera. Neither view shows pads, stake connectors, labels, posts, rings or the cyan pass grid. A hidden road disappears. Focus restores the selected road's detail. The switch persists and hides just the faces. Faces start at shoulder height and end at first ground contact, a survey gap or the reach limit. See-thru alone adds up to three faint dashes past contact. A gap or the reach limit can end them sooner. The solid face, bars and edge follow live terrain colors together. A zero ratio removes that face. Map contours and volumes stay unchanged when toggling visibility.
- **UI and guide capture** Match the camera through Lines only, Alignment only, Road only and Focus. Include a bend with visible cut and fill and check the overlay mode names. Pair the two Road only views and the Side slopes switch.
- **Actions and defaults** `CycleWorldDetail`, `World`, `Select`, `world detail = Ctrl+F2`, `show in world = Ctrl+F3`, `road curves = on`, `world side slopes = on`, `cut slope = 2`, `fill slope = 2`, `slope reach m = 15`

### Survey slip

[`display.slip`](checklist/controls.toml) · [Survey slip](../docs/GUIDE.md#survey-slip) · [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp), [minimap_test](../mod/tests/minimap_test.cpp), [settings_spec_test](../mod/tests/settings_spec_test.cpp)

- **Try** Select a point near a curved road and pad. Walk and turn, switch HUD corners, then cycle Full, Lite, Minimap only and Full with Ctrl+Shift+Home. With the map closed, zoom in with Ctrl+= and out with Ctrl+- through both limits. Check the key card with Ctrl+End. Hide and restore the slip with Ctrl+Home. Hide it again and press Ctrl+Shift+Home. Toggle Minimap lines off and on under Settings > Units & HUD. In Lite, start a height entry and cancel.
- **Expect** North stays up as the marker turns. The slip starts 100 m wide. Zoom spans 25 m to 2 km and survives cycling and hiding the slip. The scale bar matches one grid square. Other machines appear with names up to 400 m across and markers alone beyond that. Zoom keys have no effect during text entry, with the slip hidden or with the main map open. The main map scale and survey radius stay unchanged. Moving or hiding the slip preserves coordinates and selection. The lines match the visible map design and toggle together without changing World. Lite keeps elevation, heading and HERE. Height entry temporarily restores Full. Cancel returns to Lite with the height unchanged. Each cycle press advances one view and shows the slip. Ctrl+Home only toggles visibility. Ctrl+End opens the key card without cycling.
- **UI and guide capture** Compare all three views from one position. Capture both zoom limits, the default width and scale labels in metres and feet. Keep the scale, heading, road and pad clear of the game HUD. Show Full coordinates, target and height difference, then the same position with lines off. Expand point info at a banked bend in zh-CN. Compare cross slope, bank, outside rise and the radius warning with en. Compare Lite elevation, heading and HERE in both languages.
- **Actions and defaults** `ToggleHud`, `Setting`, `show hud = Ctrl+Home`, `hud corner = top left`, `cycle slip = Ctrl+Shift+Home`, `minimap zoom in = Ctrl+=`, `minimap zoom out = Ctrl+-`, `minimap lines = on`

### Readout and volume units

[`display.units`](checklist/controls.toml) · [Map settings](../docs/GUIDE.md#map-settings) · [settings_spec_test](../mod/tests/settings_spec_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Compare a known road length and cut total in metric and standard units. Set a fixed volume unit, switch readouts back, then restore.
- **Expect** Auto converts quantities with the readout. A fixed volume unit stays fixed and geometry does not change.
- **UI and guide capture** Capture the settings and matching length and volume suffixes on the map and slip. Check Edit step, Off-plane tolerance, radius and design speed tips against the converted bounds in en and zh-CN. Show a width and vertical transition length before and after a standard-unit step.
- **Actions and defaults** `Setting`, `readout units = metric`, `volume units = auto`

### World overlay and depth

[`display.world`](checklist/controls.toml) · [World overlay](../docs/GUIDE.md#world-overlay) · [world_mesh_test](../mod/tests/world_mesh_test.cpp), [world_depth_test](../mod/tests/world_depth_test.cpp), [pad_outline_test](../mod/tests/pad_outline_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Show two colours behind a parked machine. Toggle a legend swatch, switch between Terrain depth and See-thru on the bottom toolbar, then cycle Detail through Focus and restore. Select each of two partly buried S&D pads, then track one. Compare Focus and Everything over cut, fill and level ground with a trimmed gap. Turn tracking off, plan a road cut and close Passes. With Current pass in World checked, try World off, Road only, Alignment only and a road hidden in the world via Elements, one at a time. Follow each hint in Passes. Hide the road again and restore it via Elements. Check the toolbar hints with a reassigned shortcut. Clear the plan and close the panel.
- **Expect** The swatch affects its own colour. On supported builds Terrain depth hides lines behind hills and machines. See-thru reveals them. In Focus the selected crosshair and ID remain visible through the machine until the element or overlay is hidden. Focus dims unrelated elements. With depth on, a pad outline stays on top of ground left to cut and hides behind machines and hills. Focus shades the selected pad, Everything shades all visible pads. Red means cut, blue fill and green on grade. Trimmed gaps stay clear. The selected pad has a yellow border. The tracked pad has white marks inside its edge. With the panel closed, Passes stays highlighted until the plan is cleared. Turn on World, Use Focus and Show in World each restore the grid for the matching cause without changing the pass. Toolbar hints match the assigned keys.
- **UI and guide capture** Pair depth and see-through views from the same camera with the selected label visible. In zh-CN and en, compare the same view. Compare Survey and the bottom toolbar in both modes at normal and narrow widths. Show the Passes highlight with the panel closed and the hidden grid hint with Use Focus. Show all three grade colours inside the outline, plus a selected, a tracked and an unselected pad.
- **Actions and defaults** `World`, `ToggleWorld`, `ToggleWorldDepth`, `CycleWorldDetail`, `show in world = Ctrl+F3`, `world depth = on`, `world detail = Ctrl+F2`, `world depth toggle = none`, `selection dig passes = none`, `selection world = none`, `selection depth = none`, `selection detail = none`, `pass show working = none`

## Draw

### Start a new S&D element from Add to

[`draw.add`](checklist/design.toml) · [Independent S&D elements](../docs/GUIDE.md#independent-sd-elements) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** In S&D points, use Edit > Add to > New road. Cancel after one point, then draw and finish a bend. Repeat with New pad and two corners. Compare both with Draw. Choose an existing road under Add to and place one point.
- **Expect** Each new element uses the matching Draw preview and starts with a free destination, even after continuing a road. Cancel leaves the project unchanged. Undo removes a finished element in one step. An existing destination still adds one point per click.
- **UI and guide capture** Show both new choices beside an existing road, then match the draft tools and preview to Draw. Check both languages.
- **Actions and defaults** `Add`, `PlantMany`

### Draw a sloped freeform pad

[`draw.freeform`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [mapview_test](../mod/tests/mapview_test.cpp), [shapepad_test](../mod/tests/shapepad_test.cpp)

- **Try** Choose Freeform and Sloped in New pad. Set +2% east, include a corner 10 m east of the first and finish with Enter.
- **Expect** The east corner is 0.20 m higher. Undo and repeat with Offset over uneven ground. Each corner follows the underlying design plus the offset.
- **UI and guide capture** Show slope, uphill direction, corner count and area beside the preview. Check the planted height in Properties. In zh-CN check the signed offset and distinguish Undo point, Finish and Cancel. Cross two sides and capture the refusal before redrawing. On a spare draft, Cancel clears first and exits on the next click.
- **Actions and defaults** `PlantMany`

### Offset a road

[`draw.offset`](checklist/design.toml) · [Drawing roads and pads](../docs/GUIDE.md#drawing-roads-and-pads) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select a straight Game stakes road with a spare colour. Open Draw > New road > Precision. Enter 6 m and choose Offset left. Undo, switch to standard units and enter 25 ft before choosing Offset right. Try entering zero.
- **Expect** Each copy is parallel at the typed distance on the chosen side. Zero keeps the previous distance. Clearing selection disables the offset tools.
- **UI and guide capture** Show the editable distance and unit beside Offset left and Offset right in en and zh-CN. Show the selected road and both colour labels.
- **Actions and defaults** `PlantMany`

### Rotate a level pad

[`draw.rectangle`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** In Game stakes choose New pad > 2 corners > Level. Set Pad Rot to 90 degrees. Click one corner and then its opposite.
- **Expect** The second click plants four corners at the first height. Undo removes all four. Switching to Freeform after one click clears the draft.
- **UI and guide capture** Capture the rotated preview with dimensions, cut and fill estimates and active colour. Compare the 90° rotation control, Apply, corner prompts and right-click reset in en and zh-CN. Check that corner depths, area and height match in both languages and the preview clears the legend.
- **Actions and defaults** `PlantMany`

### Draw a road at a set grade

[`draw.road`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** In Game stakes choose Edit > Draw > New road. Preview a three-point road without opening precision settings, then cancel. Start again in an empty colour, lock grade at -2% for a 20 m leg, fold the controls and add a level leg after releasing the lock.
- **Expect** The first preview needs no precision settings. The active grade stays visible and still applies while folded. The first leg drops 0.40 m and the second stays level. Undo removes both. Right-click cancels a new draft without planting.
- **UI and guide capture** Compare the dashed leg and signed grade with both finished legs in Profile. In zh-CN capture the New road tooltip, grade entry, Level and Finish. Compare Reverse before and after two points. Check the Undo hint against the current binding. Compare Auto and continuing a road in en and zh-CN. Confirm the banner, locked rows, colour names and S&D codes agree with the legend.
- **Actions and defaults** `PlantMany`

### Choose a snap and lock dimensions

[`draw.snap`](checklist/design.toml) · [Drawing roads and pads](../docs/GUIDE.md#drawing-roads-and-pads) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Near a leg midpoint, cycle competing drawing snaps with Tab. Try a 2 m grid, lock length and bearing, fold and reopen the controls, then release the locks and hold Alt for a free point.
- **Expect** Each preview follows the active constraint. The locked dimensions stay visible when folded and retain their values when reopened. Alt bypasses snapping for that click. Backspace removes only the last draft point.
- **UI and guide capture** Frame the snap name, pointer and locks together. Check that the label clears on free placement. Compare Snap and Grid in en and zh-CN on a road and a pad, including the same spacing in feet. Capture the first-point warning, a 10 ft length entry and the bearing popup at narrow width. Reject 361°, accept 360° as north and check that en restores the same values. Capture the Ctrl insertion hint and a refused snap with the minimum gap in both languages.

## Edit

### Add a point to the last edited road or pad

[`edit.addhere`](checklist/editing.toml) · [On-foot radial menu](../docs/GUIDE.md#on-foot-radial-menu) · [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On foot on a disposable solo site, raise a point on one road, then select a point on another. Stand beyond the first road's end and press Alt+Insert with Operations loaded at its defaults. Repeat in S&D points and Game stakes, from a machine, with the map open and with the target locked.
- **Expect** The point joins the road edited last, at ground height under the player. Operations stays idle with no new route. One Undo removes it. A machine, an open map, a lock or a baked pad adds nothing.
- **UI and guide capture** Show the new point under the player and its road name. Capture the message from a machine.
- **Actions and defaults** `add point here = Alt+Insert`

### Clear one colour or all stakes

[`edit.clear`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [mapview_test](../mod/tests/mapview_test.cpp), [undo_test](../mod/tests/undo_test.cpp)

- **Try** On a disposable two-colour layout, use More to clear the active colour with two clicks, then undo. Let Clear all expire once before confirming it and undoing.
- **Expect** The first operation spares the other colour. Expiry preserves both. One Undo restores both groups after the full clear.
- **UI and guide capture** Compare the named colour prompt with the full-site warning and its total counts.
- **Actions and defaults** `Clear`, `ClearAll`

### Confirm a batch deletion

[`edit.deletegroup`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [mapview_test](../mod/tests/mapview_test.cpp), [undo_test](../mod/tests/undo_test.cpp)

- **Try** Select two unlocked sticks in Edit. Click Delete once and wait beyond three seconds. Start again and confirm within the window.
- **Expect** The expired request removes nothing. Only the selected pair is deleted on confirmation and one Undo returns both.
- **UI and guide capture** Capture the count on the confirmation button and its return to the idle label.
- **Actions and defaults** `DeleteMany`

### Move a single stake

[`edit.drag`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** In Game stakes Edit, drag a stick to open ground, cancel with right-click, then repeat and release inside the map.
- **Expect** Cancellation leaves the original position intact. The second drag moves just that stick, preserving its height.
- **UI and guide capture** Capture the drag preview and the refreshed road links after release.
- **Actions and defaults** `Move`

### Match points to terrain

[`edit.ground`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select two unlocked S&D points above different known ground elevations and choose To ground.
- **Expect** Each point takes the ground height directly below it without moving sideways. Undo restores both original marks.
- **UI and guide capture** Capture the two selected markers and compare each new elevation with the ground readout.
- **Actions and defaults** `ToGround`

### Enter a precise stake height

[`edit.height`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** In metric Game stakes, type 20.40 m for a selected stick, cancel and then repeat with Enter.
- **Expect** Cancellation leaves the prior mark. Enter sets only the chosen stick to 20.40 m.
- **UI and guide capture** Capture matching digits in the Set height banner and selection panel, then the final elevation.
- **Actions and defaults** `SetHeight`, `type height = Numpad5`

### Limit, undo and redo edits

[`edit.history`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [undo_test](../mod/tests/undo_test.cpp), [settings_spec_test](../mod/tests/settings_spec_test.cpp)

- **Try** On a scratch layout set Max undo steps to two. Make three distinct moves, try three undos, redo once and make a new move. Restore the limit.
- **Expect** The first move survives because it aged out. A new move clears the outstanding redo. Repeat in the other source.
- **UI and guide capture** Capture the toolbar's next action and unavailable history controls at the limit. In zh-CN compare the translated Move step with its original count and colour names. Switch languages with a named ramp and a multi-colour height edit in history. Check the same labels on Redo, a partial Undo with blocked coordinates, rebound keys and map shortcuts.
- **Actions and defaults** `Undo`, `Redo`, `undo edit = Ctrl+Z`, `redo edit = Ctrl+Y`, `undo steps = 50`

### Rename and recolour an element

[`edit.identity`](checklist/editing.toml) · [Independent S&D elements](../docs/GUIDE.md#independent-sd-elements) · [design_names_test](../mod/tests/design_names_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** In Edit, select one road. Search Elements for a different S&D road, right-click its row, rename it and commit. Find it by the new name, choose a swatch shared with a third road and reload after saving.
- **Expect** Right-click keeps the filtered list and scroll position beside the actions. Only the targeted row changes. The new name survives reload and identical swatches keep distinct codes.
- **UI and guide capture** Show the search match and distinct codes for the two same-colour roads.
- **Actions and defaults** `NameColour`, `RecolourElement`

### Level a selection or colour

[`edit.level`](checklist/editing.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [selection_test](../mod/tests/selection_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select two game pad corners at 20.00 and 20.40 m. Try Level to mean, undo, then Level to first. Compare with Level colour from the first corner.
- **Expect** Mean sets both to 20.20 m and first uses 20.00 m. Only Level colour changes the remaining corners of that colour.
- **UI and guide capture** Show the two selection actions alongside the selected count and the whole-colour control.
- **Actions and defaults** `Level`, `level colour = NumpadStar`

### Protect an element

[`edit.lock`](checklist/editing.toml) · [Independent S&D elements](../docs/GUIDE.md#independent-sd-elements) · [mapview_test](../mod/tests/mapview_test.cpp), [independent_test](../mod/tests/independent_test.cpp)

- **Try** Lock an S&D element on the second page of Elements. Try to move one of its points, then unlock and repeat.
- **Expect** The locked point stays fixed. Unlock permits the move and leaves neighbouring elements unchanged.
- **UI and guide capture** Capture the padlock after paging away and back and the locked edit feedback.
- **Actions and defaults** `LockColour`

### Offset an entire layout

[`edit.moveall`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** With two unlocked game colours, start Move all, drag and cancel. Repeat with a known offset and commit.
- **Expect** Cancel leaves every stick in place. Both colours then shift together without changing heights or bend settings. Undo restores the layout.
- **UI and guide capture** Show the offset beside the ghost layout, then verify the preview disappears on cancellation.
- **Actions and defaults** `MoveAll`

### Move a stick to the player

[`edit.movehere`](checklist/editing.toml) · [Default shortcuts](../docs/GUIDE.md#default-shortcuts) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On foot with Grade Sticks stowed, stand clear of other sticks and move a selected wooden stake here. Clear selection and repeat the command.
- **Expect** The stake takes the player's horizontal position and keeps its height. The second attempt moves nothing.
- **UI and guide capture** Show the player marker at the moved stick and the selection warning on retry.
- **Actions and defaults** `MoveHere`, `move stake here = Numpad4`

### Box-select and move a group

[`edit.multiselect`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [selection_test](../mod/tests/selection_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Stop placement in Edit. Shift-drag right around two corners, then left around a third. Use Ctrl+Shift+drag to add another group. Scroll Selected points, hover a row and use minus or Ctrl+click until two remain. Move the pair one compass step. Undo, pan with right-drag and right-click empty ground.
- **Expect** Right replaces and left adds. Ctrl adds in either direction. A cancelled box keeps the selection. Minus only deselects. Only the remaining pair moves by 0.5 m. Undo restores both. Panning preserves selection and a right-click clears it.
- **UI and guide capture** Capture ADD and REPLACE boxes, the scrolling list with the hovered point highlighted, the two remaining rings and the cleared selection. In zh-CN and en, compare the count, element code, Selected points heading and hover text. Switch languages with the list collapsed and check that it stays closed. Contrast Set all with Offset. Check drag distance, point count and a rebound snap shortcut. Capture the count on the first delete click, then let it expire.
- **Actions and defaults** `Select`, `MoveMany`

### Find and clear a stake

[`edit.navigate`](checklist/editing.toml) · [Default shortcuts](../docs/GUIDE.md#default-shortcuts) · [mapview_test](../mod/tests/mapview_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp)

- **Try** On foot beside a known stake in a two-colour layout, select nearest, cycle next and previous across the end of a colour, advance a colour and clear selection. Where two elements share a point, press select nearest repeatedly. Repeat the clear with an S&D point. Try both sources in en and zh-CN.
- **Expect** Cycling wraps within the colour. Repeated nearest presses step through every point at the shared place, then wrap. Next colour picks its first stake. Clearing removes the target and leaves the player position visible. The slip names the cleared source in the selected language. Clearing again with nothing selected shows no new notice.
- **UI and guide capture** Compare map rings and slip point numbers, then capture the empty STAKE readout and both brief slip notices in each language.
- **Actions and defaults** `SelectNearest`, `SelectNext`, `SelectPrev`, `SelectNextColour`, `nearest stake = Numpad3`, `next stake = Numpad9`, `previous stake = Numpad7`, `next colour = Numpad1`, `clear selection = NumpadMinus`

### Raise, lower and offset points

[`edit.offset`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [mapview_test](../mod/tests/mapview_test.cpp), [selection_test](../mod/tests/selection_test.cpp)

- **Try** At a 0.10 m edit step, raise and lower a stick. In Properties, apply a +2.35 m offset to two points in each source.
- **Expect** The opposite steps cancel. Both S&D points rise 2.35 m and both game stakes rise 2.36 m, preserving each pair's height difference.
- **UI and guide capture** Capture the signed Offset field, units, affected count and resulting marks.
- **Actions and defaults** `Heights`, `raise stake = Numpad8`, `lower stake = Numpad2`, `edit step = 0.1`

### Choose between overlapping points

[`edit.overlap`](checklist/editing.toml) · [Independent S&D elements](../docs/GUIDE.md#independent-sd-elements) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Shift-place an S&D point on a point of another element. Stop placement, click the shared location and hover each choice before selecting one.
- **Expect** Both points retain distinct identities. Moving the chosen point in Edit leaves the other in place.
- **UI and guide capture** Show the chooser with both element codes, point numbers, elevations and the hovered marker.
- **Actions and defaults** `Add`, `Select`, `Move`

### Add and remove a game stake

[`edit.place`](checklist/editing.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [mapview_test](../mod/tests/mapview_test.cpp), [undo_test](../mod/tests/undo_test.cpp)

- **Try** In Game stakes Edit, choose an empty colour under Add to, start a road, place a stick and stop placing. Select the stick and delete it.
- **Expect** Only the chosen colour gains a road stick. Stopping placement prevents an extra stick. Undo restores the deletion.
- **UI and guide capture** Capture the change from Starts to Is with the destination colour and count readable.
- **Actions and defaults** `Add`, `Select`, `Delete`, `delete stake = Ctrl+Numpad0`

### Reach point actions near the screen edge

[`edit.pointmenu`](checklist/editing.toml) · [The toolbar](../docs/GUIDE.md#the-toolbar) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Right-click points at both lower map corners in View and Edit. Repeat in full screen and at a larger UI scale. Scroll to Select none, then reopen and dismiss the menu outside.
- **Expect** The menu opens above low points, clear of the game tool bank. All actions are reachable. Dismissing the menu makes no edit.
- **UI and guide capture** Capture a bottom-right point with the last menu row and the game tool bank both visible. In zh-CN and en, compare the same view. Show signed raise and lower steps and the disabled branch command.
- **Actions and defaults** `Select`

### Target an element from either list

[`edit.rows`](checklist/editing.toml) · [Independent S&D elements](../docs/GUIDE.md#independent-sd-elements) · [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** In S&D points Edit select a pad. Open Elements, type a search and click a road row. With the list still open, right-click a different unlocked road, choose Move entire element and drag the group by a visible offset. Undo. From the compact S&D Elements slip open Delete element... on that road and choose Keep element.
- **Expect** Left-click focuses the road and keeps the Elements list and search open. The move selects and shifts only the right-clicked road. Undo restores its points. Keep element cancels without deleting anything or placing a point underneath.
- **UI and guide capture** Show the list still open after a selection, both codes, the move selection count and the confirmation with Keep element.
- **Actions and defaults** `Select`, `MoveMany`, `Undo`, `Clear`

### Inspect a road without editing it

[`edit.view`](checklist/editing.toml) · [The toolbar](../docs/GUIDE.md#the-toolbar) · [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Select a road point in View. Right-click between two points and try Edit segment, View profile here and Break link here. Right-click a road point and a pad point and try Open Properties, then Edit entire road and View profile here on the road. Open all four Properties tabs, then try a height change in Properties, dragging a Profile marker, the raise shortcut and Undo. Repeat for Game stakes and S&D points.
- **Expect** Selection and navigation work. The road, heights and history stay unchanged. In Edit, break the link and undo it. Return to View and verify Redo is disabled. An assigned Toggle View / Edit key switches both ways and does nothing while a drawing has points.
- **UI and guide capture** Capture the View and Edit buttons with the current mode highlighted. At 1280 x 800 in en and zh-CN, check that the road menu fits, the four tabs stay readable and pointing at each tab marks its point, segment or whole road. In Edit, choose Select entire road from a road point and then from a segment. Show every point selected each time. In the Road tab show the stage note with and without a crown. Set the road to Rough and show its ROUGH tag on the map and in World, in both languages, then Finished with no tag.
- **Actions and defaults** `Select`, `PathBreak`, `Heights`, `SetHeight`, `Undo`, `Redo`, `raise stake = Numpad8`, `undo edit = Ctrl+Z`, `redo edit = Ctrl+Y`, `map edit = none`

## Evidence

### Verify the support log inside the game ZIP

[`evidence.attachment`](checklist/field.toml) · [F8 debug dumps and bug reporting](../docs/GUIDE.md#f8-debug-dumps-and-bug-reporting) · [dump_log_test](../mod/tests/dump_log_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On a normal profile inspect completed F8 ZIPs after the background write finishes on a loaded site. Check both map states and repeat with playtest mode off in a separate session. Save a tool calibration and take a fresh F8 in the same seat, then one on foot.
- **Expect** Each ZIP opens with its screenshots and exactly one readable survey_design.log. The seated dump after calibration also holds one valid survey_design.machine.json for that vehicle and tool. The on-foot dump has none. Compare edition, build, bindings and available map details. If missing, retain the ZIP and check the same launch log before restart.
- **UI and guide capture** Capture the map state and a redacted archive listing. Record attachment failures independently of screenshot pairing.
- **Actions and defaults** `playtest mode = off`

### Mark a debug event

[`evidence.bookmark`](checklist/field.toml) · [Debug recorder](../docs/GUIDE.md#debug-recorder) · [debug_recorder_test](../mod/tests/debug_recorder_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [test_evidence](../dev/test_evidence.py)

- **Try** For a debug-enabled beta, check that a new INI selects debug and an existing off stays off. After 30 seconds on site in debug mode select a point, tap Alt+End, release both keys and continue five seconds. Repeat with a rebound shortcut. Restore Alt+End and try holding Alt for over two seconds. Restore original settings.
- **Expect** With a refused bake on screen, the bookmark status appears below the refusal and both show in the F8 screenshot. Each quick tap leaves the seat unchanged and produces one bookmark, one matching F8 ZIP and one S&D snapshot. Holding Alt keeps the bookmark but cancels F8. Automatic alerts only mark the journal. Check for the ZIP before any manual F8.
- **UI and guide capture** Capture the selected point and bookmark toast, the matching shot_ui.jpg and a sanitized timeline. Check the skipped F8 message on timeout.
- **Actions and defaults** `playtest mode = off`, `debug bookmark = Alt+End`, `debug sample hz = 5`, `debug limit mb = 64`

### Compare host and guest support reports

[`evidence.coop`](checklist/field.toml) · [F8 debug dumps and bug reporting](../docs/GUIDE.md#f8-debug-dumps-and-bug-reporting) · [design_sync_test](../mod/tests/design_sync_test.cpp), [dump_log_test](../mod/tests/dump_log_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On two authorized PCs wait for planting to finish. Take paired F8s on the same site with a matching snapshot. Compare again after a host bank edit before the guest opens the new revision.
- **Expect** Check roles, revision, per-colour counts and position, height and ID checksums. An unchanged stake layout can accompany different geometry. Compare Design checks and survey source before attributing differences to failed planting.
- **UI and guide capture** Pair both revision panels and the same bend. Record differing log fields privately and omit player identifiers.
- **Actions and defaults** `DesignSync`

### Capture an F8 report

[`evidence.dump`](checklist/field.toml) · [F8 debug dumps and bug reporting](../docs/GUIDE.md#f8-debug-dumps-and-bug-reporting) · [evidence_test](../mod/tests/evidence_test.cpp), [test_evidence](../dev/test_evidence.py)

- **Try** With recording enabled select a point. Take F8 with the map closed and again with it open more than five seconds later. Dismiss search or rename focus first. Pair each game ZIP with its S&D snapshot and journal entry.
- **Expect** The site, selection, time and map state agree. A snapshot without a matching game ZIP leaves that pair unverified. Check the support log separately.
- **UI and guide capture** Pair the world target with the map selection card and toolbar in shot_ui.jpg. Keep identifiers private.
- **Actions and defaults** `playtest mode = off`

### Request a bookmark from a local test host helper

[`evidence.external`](checklist/field.toml) · [Debug recorder](../docs/GUIDE.md#debug-recorder) · [external_diagnostics_test](../mod/tests/external_diagnostics_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Use a private output folder. Check a fresh profile with external diagnostics off. Enable it on a multiplayer host, first without debug recording and then in debug mode. With the game focused, have a local helper copy the current request_id from status.json into bookmark.request. Play for five seconds, check the result and replay the same ID. Request again with the game visible but unfocused, then minimized. Try an old ID after reloading and check a guest session. Restore both settings.
- **Expect** Off produces no updates. Check the role, host save identifier, game and mod builds and heartbeat. Only a debug host accepts a fresh ID. Match the result to the journal bookmark and check the finished F8 ZIP separately. Unfocused and minimized requests also finish a ZIP without restoring the window. Alt+End still needs focus. Duplicate and stale IDs produce no extra dump. A helper must treat status as unavailable after ten seconds without a heartbeat.
- **UI and guide capture** Compare the host view with shot_ui.jpg and a redacted result. Keep the request ID, save name, account and paths private. Record a missing ZIP separately from a queued bookmark.
- **Actions and defaults** `external diagnostics = off`, `playtest mode = off`

### Match a bookmark to the recorded action

[`evidence.timeline`](checklist/field.toml) · [Debug recorder](../docs/GUIDE.md#debug-recorder) · [debug_recorder_test](../mod/tests/debug_recorder_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [test_evidence](../dev/test_evidence.py)

- **Try** At 1600 × 1000 with the default right-hand map open and Debug recorder on, press Alt+End and release it for F8. Review the session with video using python -I dev/evidence.py --journal-only --session ID. Find the bookmark, seek to the clip and compare a visible action with its request and outcome. Check a recording gap if available.
- **Expect** The bookmark notice is readable inside the open map. History covers up to 30 seconds before and five seconds after the bookmark. Verify timing visually. Gaps stay unlinked and overlaps list all candidates. A request alone cannot prove an edit succeeded.
- **UI and guide capture** Capture the full notice with the map open. Record session, sequence, clip offset and any time correction privately. Pair a clean action frame with the visible result for the guide.
- **Actions and defaults** `playtest mode = off`, `debug sample hz = 5`, `debug bookmark = Alt+End`

## Junction

### Fit a T fork and a curved approach

[`junction.fork`](checklist/design.toml) · [Branches and junctions](../docs/GUIDE.md#branches-and-junctions) · [junction_test](../mod/tests/junction_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** With Road curves on, snap an S&D branch end to a through segment. In Properties choose T fork then Via and finally Detach fork.
- **Expect** Snapping alone leaves separate roads. The join inserts a point at through grade. Detaching keeps the points. Undo of a fresh segment join reverses insertion too.
- **UI and guide capture** Show the approach buttons with road codes, fitted transition and point numbers before and after insertion.
- **Actions and defaults** `JoinFork`, `DetachFork`

### Fit an approach to a yard

[`junction.pad`](checklist/design.toml) · [Plan a solo road and yard in S&D points](../docs/GUIDE.md#plan-a-solo-road-and-yard-in-sd-points) · [pad_transition_test](../mod/tests/pad_transition_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** End an open S&D road just inside a yard with Road curves on. Join in Properties, compare +5 m with Auto, then Detach pad.
- **Expect** The entrance follows the pad elevation. Detachment restores the original profile. Game stakes remain unchanged.
- **UI and guide capture** Show the selected entrance, fitted length from the edge and its profile together.
- **Actions and defaults** `JoinPad`, `PadLength`, `DetachPad`

### Fit a branch in another colour

[`junction.tangent`](checklist/design.toml) · [Road alignments and curves](../docs/GUIDE.md#road-alignments-and-curves) · [junction_test](../mod/tests/junction_test.cpp), [align_test](../mod/tests/align_test.cpp)

- **Try** With curves on, place the end of a two-stick Game stakes branch within 1 m of a straight main leg of another colour, away from bends and ends.
- **Expect** The tangent fit takes the main road height and grade. Moving the end well away clears the tie.
- **UI and guide capture** Capture the PC tie or PT tie annotation and the direction of the turn.

## Keys

### Source key card

[`keys.card`](checklist/controls.toml) · [Key card](../docs/GUIDE.md#key-card) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Open the key card with Game stakes active and compare it with the card in a solo S&D points fixture. On a numbered beta compare the heading with WHATS-NEW.txt. After a release repeat with the exact public ZIP installed over the beta. Check group spacing at 720p and 1440p. Page both ways if multiple pages appear, then toggle it off.
- **Expect** Edit labels reflect the active source. New numbered betas show the same number and six-character Git hash as the notes, such as B035.1 (abcdef). Ordinary builds and public downloads omit both. Closing the card preserves the selection.
- **UI and guide capture** Show the full card heading, group headings, stick numbers, minimap keys and radial commands without clipping, plus the counter on a multi-page card.
- **Actions and defaults** `show keys = Ctrl+End`

### Search, bind and use contextual commands

[`keys.commands`](checklist/controls.toml) · [Additional commands](../docs/GUIDE.md#additional-commands) · [controller_test](../mod/tests/controller_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [action_bindings](../dev/action_bindings.py)

- **Try** Compare F1 and Settings. Check Common & assigned, search for Ctrl+Shift+F3 and assign a separate overlay button. Rebind design in world and verify its Shift shortcut follows. Assign a less common action from All actions, return to Common & assigned and search for minimap. Check headings after filtering, an empty search result and a source change. Bind both directions on separate sticks using the same button number. Give Fit a keyboard, mouse and controller input. Check both zoom directions with the map closed. Check Fit with the map open and closed. Try a disabled edit, then enter Edit. Preview a bake and cancel. Start a two-press move, cancel, repeat, then undo. Bind Layer contours and Map zoom in, then press them in turn. Press Quantities tolerance, then Map cancel. Give Fit a second keyboard shortcut in the INI during play, then edit the first in Controls. Reload and clear the new inputs. Give two actions the same key in the INI, then choose Duplicate shortcuts and clear one. Assign a key another action uses, cancel, then repeat with Clear other & save. Try the only key for show map.
- **Expect** Common & assigned hides unused subtools and includes custom bindings. Rarely used actions, such as Bake dismiss fault, appear only while assigned. Overlay type shows both the linked Shift shortcut and any direct assignment. Keyboard and mouse survive joystick changes. A conflict names the other action and blocks Save. Clear other & save removes only that shortcut there. The map keeps its last key. Closed panels, text entry and disabled tools discard presses. Menus respect permissions and previews. Cancelling a move changes nothing. No held input replays. A menu opened by a shortcut never blocks the next one, and Map cancel closes any open menu outside text entry. INI edits work within a few seconds. Editing one shortcut keeps the others. Duplicates are red, name the other action and disappear once resolved. Saved assignments survive a restart.
- **UI and guide capture** Capture readable headers, one band per matching group, separate stick labels and IDs, keyboard, mouse, the duplicate warning, preview and the updated card in both languages.
- **Actions and defaults** `Rebind`, `BindController`, `world depth toggle = none`, `volume detail = none`, `grade transition up = none`, `grade transition down = none`, `to ground = none`, `to road surface = none`, `to road centre = none`, `road width increase = none`, `road width decrease = none`, `leg width increase = none`, `leg width decrease = none`, `key card next = Ctrl+Alt+PageDown`, `key card previous = Ctrl+Alt+PageUp`, `open controls = none`, `map zoom in = none`, `map zoom out = none`, `map pan west = none`, `map pan east = none`, `map pan north = none`, `map pan south = none`, `vehicle turn left = none`, `vehicle turn right = none`, `map primary = none`, `map secondary = none`, `map middle = none`, `map add selection = none`, `map ramp mark = none`, `map snap cycle = none`, `map cancel = none`, `map finish = none`, `map undo point = none`, `map legend fold = none`, `map legend next = none`, `map legend previous = none`, `map focus mode = none`, `map key reference = none`, `menu file = none`, `menu measure = none`, `menu elements = none`, `menu pads = none`, `menu quantities = none`, `menu layers = none`, `menu draw = none`, `menu ramp = none`, `menu more = none`, `map fullscreen = none`, `map settings = none`, `map previous view = none`, `map next view = none`, `map follow me = none`, `map fit = none`, `map undo = none`, `map redo = none`, `map view = none`, `map edit = none`, `map game stakes = none`, `map design points = none`, `map profile = none`, `map check design = none`, `map survey = none`, `map cut fill = none`, `map place point = none`, `map add target = none`, `map road or pad = none`, `map move all = none`, `map delete = none`, `map cancel edit = none`, `profile lower = none`, `profile raise = none`, `survey close = none`, `help close = none`, `keys close = none`, `vehicle pin = none`, `vehicle align = none`, `vehicles fallback = none`, `plant colour = none`, `element pick = none`, `map add colour = none`, `map add element = none`, `check show finding = none`, `map overlap pick = none`, `bank fold = none`, `bank dock = none`, `bank reset size = none`, `properties dock = none`, `profile cross-section = none`, `profile previous station = none`, `profile next station = none`, `profile pick = none`, `legend zoom = none`, `legend select = none`, `legend world = none`, `legend menu = none`, `map drag point = none`, `map drag and snap = none`, `map drag design = none`, `map box select = none`, `map box add = none`, `report whole project = none`, `report road section = none`, `report refresh = none`, `report close = none`, `vehicles rescan = none`, `vehicles use current = none`, `vehicles close = none`, `vehicles select row = none`, `copy toggle colour = none`, `copy to design = none`, `plant toggle element = none`, `plant in game = none`, `selection remove row = none`, `selection set all = none`, `selection offset = none`, `properties more tools = none`, `properties move here = none`, `properties snap curve = none`, `properties snap edge = none`, `properties place curve points = none`, `properties loop = none`, `properties swap next = none`, `selection previous = none`, `selection next = none`, `selection nearest = none`, `selection ground = none`, `selection snap curve = none`, `selection snap edge = none`, `selection to road = none`, `selection centre = none`, `selection level = none`, `selection move here = none`, `selection ramp = none`, `selection loop = none`, `selection manual path = none`, `selection connect = none`, `selection unlink = none`, `selection tracking = none`, `selection dig passes = none`, `selection world = none`, `selection depth = none`, `selection detail = none`, `selection hud = none`, `selection owners = none`, `draw colour = none`, `draw select colour = none`, `draw snap = none`, `draw grid = none`, `pad decrease dimension = none`, `pad edit dimension = none`, `pad apply dimension = none`, `pad increase dimension = none`, `pad rotate left = none`, `pad angle = none`, `pad apply rotation = none`, `pad rotate right = none`, `pad freeform = none`, `pad height mode = none`, `draw undo = none`, `draw finish = none`, `draw cancel = none`, `draw precision = none`, `lock length = none`, `lock grade = none`, `lock elevation = none`, `lock bearing = none`, `draw apply lock = none`, `draw decrease = none`, `draw increase = none`, `draw level = none`, `draw reverse = none`, `draw offset left = none`, `draw offset right = none`, `draw offset distance = none`, `draw new road = none`, `draw new pad = none`, `draw colour auto = none`, `draw previous grid = none`, `pad reset dimension = none`, `pad reset angle = none`, `map stop placing = none`, `pad previous height = none`, `draw type lock = none`, `draw previous offset = none`, `pad auto length = none`, `pad shorter = none`, `pad longer = none`, `pad detach = none`, `pad join target = none`, `pad show joined road = none`, `pad fit join = none`, `junction type = none`, `detach fitted join = none`, `fork auto = none`, `fork shorter = none`, `fork longer = none`, `fork detach = none`, `sync automatic = none`, `sync export design = none`, `sync export survey = none`, `sync share folder = none`, `sync open snapshot = none`, `sync close snapshot = none`, `file export = none`, `file import = none`, `file folder = none`, `file help = none`, `element rename = none`, `element save name = none`, `element clear name = none`, `element select all = none`, `element move = none`, `element bake = none`, `element display colour = none`, `element delete = none`, `element keep = none`, `element zoom = none`, `element map visibility = none`, `element world visibility = none`, `element lock = none`, `element path mode = none`, `measure points = none`, `measure road = none`, `measure stop = none`, `quantities unfinished = none`, `quantities tolerance = none`, `quantities refresh = none`, `quantities report = none`, `quantities previous tolerance = none`, `layer contours = none`, `layer satellite = none`, `layer interval = none`, `layer detail = none`, `layer proposed = none`, `layer lines = none`, `layer curves = none`, `layer bank diagram = none`, `layer grades = none`, `layer cut fill = none`, `layer reference surface = none`, `layer shade = none`, `layer band = none`, `layer cut fill lines = none`, `layer vehicle = none`, `layer vehicle type = none`, `layer swept path = none`, `layer vehicles = none`, `layer flip route = none`, `layer follow road = none`, `layer terrain opacity = none`, `layer design opacity = none`, `layer label opacity = none`, `layer previous interval = none`, `layer previous detail = none`, `layer previous shade = none`, `layer previous band = none`, `layer previous vehicle = none`, `layer previous opacity = none`, `ramp from = none`, `ramp to = none`, `ramp apply = none`, `ramp clear = none`, `ramp saved row = none`, `more curve points = none`, `more swap next = none`, `more bake bank = none`, `more loop road = none`, `more clear colour = none`, `more clear all = none`, `bake help = none`, `bake show fault = none`, `bake adjust ends = none`, `bake dismiss fault = none`, `bake switch edit = none`, `bake confirm colour = none`, `bake cancel = none`, `bake subdivide = none`, `bake section = none`, `bake selected = none`, `bake design pad = none`, `bake game pad = none`, `bake roadway = none`, `import local = none`, `import share = none`, `import recent = none`, `import all = none`, `import refresh = none`, `import folder = none`, `import close = none`, `import apply all pads = none`, `import selected file = none`, `point continue = none`, `point break link = none`, `point break same colour = none`, `point branch same colour = none`, `point split road = none`, `point start branch = none`, `point lock = none`, `point connect = none`, `point unlink = none`, `point ramp from = none`, `point ramp to = none`, `point ramp apply = none`, `point select road = none`, `point auto snap = none`, `point cap = none`, `point detach junction = none`, `point raise = none`, `point lower = none`, `point ground = none`, `point level selection = none`, `point level colour = none`, `point delete = none`, `point zoom = none`, `point deselect = none`, `properties fold = none`, `properties pad outline = none`, `properties lower metre = none`, `properties lower = none`, `properties raise = none`, `properties raise metre = none`, `properties narrow = none`, `properties widen = none`, `properties smaller bend = none`, `properties bigger bend = none`, `properties bank down = none`, `properties bank up = none`, `properties smooth bank = none`, `properties grade down = none`, `properties grade up = none`, `properties auto grade = none`, `properties west = none`, `properties north = none`, `properties south = none`, `properties east = none`, `properties level first = none`, `properties level mean = none`, `properties apply grade = none`, `properties ground = none`, `properties remove = none`, `properties apply ramp = none`, `calibration test boom = none`, `calibration start boom = none`, `calibration automatic = none`, `calibration record extents = none`, `calibration back = none`, `calibration sweep and track = none`, `calibration record ends = none`, `calibration record positions = none`, `calibration record row = none`, `calibration zero row = none`, `calibration midpoint = none`, `calibration previous = none`, `calibration next = none`, `calibration review = none`, `calibration edit axis = none`, `calibration save = none`, `calibration apply and track = none`, `calibration check mount = none`, `calibration add vehicle = none`, `calibration read joints = none`, `calibration guidance = none`, `calibration close = none`, `inspector observe = none`, `inspector reset = none`, `inspector export = none`, `inspector close = none`, `inspector joints = none`, `inspector controls = none`, `inspector inputs = none`, `owners close = none`, `owners checking = none`, `owners all = none`, `owners host = none`, `owners player = none`, `owners reload = none`, `pass previous = Alt+,`, `pass next = Alt+.`, `pass scan = none`, `pass clear = none`, `pass finished grade = none`, `pass starting offset = none`, `pass show working = none`, `pass show finished = none`, `picker close = none`, `picker enter machine = none`, `slip more = none`, `cycle excavator limiter = none`, `cycle track target = none`, `cycle hold grade handover cm = none`, `cycle loader capture cm = none`, `cycle bank units = none`, `cycle readout units = none`, `cycle language = none`, `cycle volume units = none`, `cycle hud corner = none`, `cycle design vehicle = none`, `cycle world side slopes = none`, `cycle minimap lines = none`, `cycle road curves = none`, `cycle blades follow curves = none`, `cycle bank auto transition = none`, `edit setting edit step = none`, `edit setting undo steps = none`, `edit setting road half width = none`, `edit setting curve radius = none`, `edit setting curve stick spacing = none`, `edit setting coverage wait s = none`, `edit setting off plane tolerance m = none`, `edit setting bank angle deg = none`, `edit setting bank max deg = none`, `edit setting design speed kmh = none`, `edit setting grade radius m = none`, `edit setting grade length m = none`, `edit setting bank runoff m = none`, `edit setting bank runoff on tangent = none`, `edit setting cut slope = none`, `edit setting fill slope = none`, `edit setting slope reach m = none`, `edit setting pad max edge m = none`, `edit setting grade ok percent = none`, `edit setting grade max percent = none`, `guide skip = none`, `guide next = none`, `height digit 0 = none`, `height digit 1 = none`, `height digit 2 = none`, `height digit 3 = none`, `height digit 4 = none`, `height digit 5 = none`, `height digit 6 = none`, `height digit 7 = none`, `height digit 8 = none`, `height digit 9 = none`, `height decimal = none`, `height sign = none`, `height delete = none`, `height cancel = none`, `height accept = none`, `radial choose = none`, `radial clear = none`, `radial cancel = none`, `radial place = none`, `radial wheel up = none`, `radial wheel down = none`, `radial confirm colour = none`

### Add a controller button

[`keys.controller`](checklist/controls.toml) · [Joysticks and controllers](../docs/GUIDE.md#joysticks-and-controllers) · [controller_test](../mod/tests/controller_test.cpp), [controller_input_test](../mod/tests/controller_input_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** While parked, bind nearest stake to both sticks and a gamepad. Change button 12 to 15 on the right stick. Clear that device in the editor, cancel, then repeat and save. Reload and test all bindings. Choose Clear beside one button in the list. Try the same button on another action. Cancel, then repeat with Clear other & save. Alt+Tab away and back, then press the button again. Restore.
- **Expect** Only the right stick changes after Save. Cancel preserves every binding. The keyboard, mouse and other controllers still work. Clear in the list removes only that button at once. A conflict names the other action and blocks Save. Clear other & save moves the button and leaves the other action's remaining shortcuts. The button works after returning to the game, without a freeze.
- **UI and guide capture** Show the device and button under New and the duplicate warning. At narrow width in English and zh-CN, scroll to each full device ID, the linked Shift shortcut, per-device Clear, Save and Cancel.
- **Actions and defaults** `BindController`

### Switch the on-foot radial mouse preset

[`keys.radial`](checklist/controls.toml) · [Change keys](../docs/GUIDE.md#change-keys) · [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [standalone_smoke](../mod/tests/standalone_smoke.cpp)

- **Try** In Controls & bindings, select a shortcut cell and note the original preset. Try 3 button, 5 button if available and Off. Cancel the shortcut draft. Reload with Off, check the card and hold R on foot with Grade Sticks stowed. Restore the original preset.
- **Expect** Each preset saves immediately without changing other shortcuts. Off survives reload and disables the preset select and clear buttons. The bound radial key works throughout. Map right-click still cancels drawing.
- **UI and guide capture** Show the highlighted preset, actual hold button, radial key and the matching on-foot key card.
- **Actions and defaults** `Setting`, `radial mouse = right mouse`, `radial key = R`

### Change a shortcut

[`keys.rebind`](checklist/controls.toml) · [Change keys](../docs/GUIDE.md#change-keys) · [settings_spec_test](../mod/tests/settings_spec_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Open F1 > Controls & bindings. Check the temporary road and limiter defaults on a fresh profile and after upgrading an old default profile. Reassign the slip shortcut, save, reopen and test it. Cancel a second change and restore the original.
- **Expect** With no conflicting custom keys, the road shows Ctrl+F1 and the limiter cycle shows Alt+F5. Both F7 recording shortcuts are free. The saved shortcut survives reopening. Cancel keeps it and the map remains accessible.
- **UI and guide capture** Capture the old and new keys before Save and the updated key card. In zh-CN and en, compare the same view. Show the current shortcut and reserved-key refusal. Compare the F1 list and Ctrl+End card after saving.
- **Actions and defaults** `Rebind`, `zero stake road = Ctrl+F1`, `cycle limiter = Alt+F5`

## Machine

### Bucket limiter

[`machine.bucket`](checklist/field.toml) · [Excavator buckets](../docs/GUIDE.md#excavator-buckets) · [contour_control_test](../mod/tests/contour_control_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [reviewed_tracking_integration](../mod/tests/reviewed_tracking_integration.cpp)

- **Try** In solo play lock a delivered digging bucket on a stock excavator. With Game Hold off, check the mount, re-enter and arm on an S&D road. Lower safely, unlock and relock. Compare Hard and Soft with the digging bucket centre over design and one tip outside. Disarm between trials. On a flat road in Hard and Soft, approach grade slowly with light stick and curl together, then add a little boom down. Reverse curl, lift away and repeat with a faster approach from higher up. Hold boom and stick together along a steep road grade and on the flat. While armed near grade, press Alt+T twice and Alt+F5 three times. On the stock digging bucket, curl away after braking without lifting the boom. On the fixed R9350 v2 and CAT 245B ME Classic v32 with default tuning, compare the estimated tooth line with a flat pad at two curls and swing one tip out and back. With room to stop, compare boom lowering and a combined stroke on Hard, Soft and Off.
- **Expect** The original and delivered stock digging buckets offer the same limiter. Detaching releases it. A new mount needs a fresh start. Unverified tools cannot arm braking. Hard can retain partial braking at the edge. Soft frees the controls outside. Neither mode blocks lifting or swinging away. A stock digging stroke that starts moving away from grade releases braking promptly. Both fixed buckets estimate clearance and only reduce closing input. On the CAT, check both stick directions and allow for hydraulic coast. Lift and swing stay free. Hard may brake on partial coverage. Beyond coverage and on Off it never brakes. With full coverage and room to stop, small combined stock inputs keep moving together. A faster approach or low tooth still brings braking. Travel along the slope stays smooth without repeated stops. Off shows GUIDE and clearance with no braking. The bucket stays attached and the coupler stays locked. Each key changes the mode without arming or disarming, and the last braking mode survives a restart. Native servo guidance reports the lowest clearance only with full coverage. The limiter stays inactive, movement stays manual and changing the mounted tool stops guidance.
- **UI and guide capture** Compare Ctrl+F5 attachment and support with F8 before and after the swap. Capture READY, then EDGE or OUTSIDE at matched positions without cutting input. Show LIMITER as OFF, SOFT and HARD on the slip. Match a slow cut and a faster approach to boom, stick and curl inputs and outputs in F8. Capture the R9350 and CAT 245B ~ estimate and limiter state, tooth contact from the side, coverage loss and return.
- **Actions and defaults** `calibrate vehicle = Ctrl+F5`, `follow curves = Ctrl+T`, `excavator limiter = hard`, `excavator limiter resume = hard`, `toggle limiter = Alt+T`, `cycle limiter = Alt+F5`

### Record, cancel and save tool ranges

[`machine.calibrate`](checklist/field.toml) · [Calibrate a vehicle or attachment](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) · [calibration_test](../mod/tests/calibration_test.cpp)

- **Try** Park in solo play with tracking and Hold Grade off. Open calibration on a detachable tool, check the mount and retake one supported axis position. Close at Review without saving and reopen. Retake it, save the local profile and re-enter the seat. If available include an axis whose second direction gives the smaller reading. On a fixed modded blade compare Record both ends with a known fresh-spawn pose, then retake a short endpoint.
- **Expect** Only the requested sample is replaced. A missing attachment prompts a mount check. Closing restores the previous ranges. Saving keeps complete ranges only, leaves tracking off and shows Local after re-entry. A reversed axis is labelled. Two confirmed stops give an estimated midpoint, preserved on reload. Short travel cannot supply it. A separately recorded rest takes precedence.
- **UI and guide capture** At 1600 x 1000 show the four-axis page, readable instructions and the guidance and Close actions; scroll the details if needed. Pair the axis prompt with the review range, direction and any reversed label, then Local after re-entry. Keep the active attachment visible. Show estimated rest and the recorded alternative.
- **Actions and defaults** `calibrate vehicle = Ctrl+F5`

### Compare nearby and distant seat changes

[`machine.camera`](checklist/field.toml) · [Switch machines in solo play](../docs/GUIDE.md#switch-machines-in-solo-play) · [contour_control_test](../mod/tests/contour_control_test.cpp)

- **Try** Player only, in solo chase view with parked machines. Switch with Alt+V to a machine 20 to 40 m away and then one over 100 m away. Use Alt+Home twice in quick succession. Repeat a distant switch from on foot. Then walk to a machine and enter it with the game's own key.
- **Expect** Under 45 m the chase camera glides to the machine in about 0.3 s. From 45 m it cuts straight there. A rapid return ends on the machine you returned to. Entering a machine with the game's own key keeps the usual camera motion.
- **UI and guide capture** Record continuous transitions with destination names and compare machine_switch times with the final seat and camera.
- **Actions and defaults** `choose machine = Alt+V`, `return to machine = Alt+Home`, `playtest mode = off`

### Switch seats

[`machine.choose`](checklist/field.toml) · [Switch machines in solo play](../docs/GUIDE.md#switch-machines-in-solo-play) · [contour_control_test](../mod/tests/contour_control_test.cpp)

- **Try** Player only, parked in solo play with Grade Sticks stowed. Open Alt+V and cancel. Select another machine, cycle both ways through wraparound and return with Alt+Home. Reload and try Alt+Home again.
- **Expect** Cancel keeps the current seat. The list skips the current and unavailable machines. Each press switches once, releases tracking and records the last seat until reload.
- **UI and guide capture** Show the last seat in gold, the available rows and the new seat with tracking off.
- **Actions and defaults** `cycle machine forward = Alt+PageDown`, `cycle machine backward = Alt+PageUp`, `return to machine = Alt+Home`, `choose machine = Alt+V`

### Change a PC900 quick-coupler bucket

[`machine.coupler`](checklist/field.toml) · [Calibrate a vehicle or attachment](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) · [vehicle_hydraulics_test](../mod/tests/vehicle_hydraulics_test.cpp), [vehicle_registration_test](../mod/tests/vehicle_registration_test.cpp)

- **Try** In solo play compare the dig, rock and grade tools with their fixed versions. Inspect the attachment and width, save a range, then change buckets. Check release after detaching during tracking on a disposable site. Try an unmatched attachment.
- **Expect** Only the matched carrier and bucket revision offer preset height control. A swap disarms tracking and drops the old readings. The new mount needs its own check. Returning to the original setup restores its profile.
- **UI and guide capture** Pair the Reviewed attachment and width with the new tool and control status after the swap.
- **Actions and defaults** `calibrate vehicle = Ctrl+F5`, `follow curves = Ctrl+T`

### Blade coverage and tolerance

[`machine.coverage`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [contour_control_test](../mod/tests/contour_control_test.cpp), [bladenear_test](../mod/tests/bladenear_test.cpp), [blade_midpoint_test](../mod/tests/blade_midpoint_test.cpp), [blade_warning_test](../mod/tests/blade_warning_test.cpp)

- **Try** On a 7.32 m solo road, centre a K11 Giant with Game Hold off. Release tracking manually, raise and tilt the blade each way and rearm while stopped. Drive out of coverage without touching the blade. Return once before the countdown expires, then stay out for the full wait. Repeat with Coverage wait set to 20 and turn around during the wait. Separately check a bank beyond the tilt range.
- **Expect** With both tips in range, rearming follows the cutting edge even when a side plate is lowest. SETTLING lasts at most one second during initial descent. Automatic output stops during WAIT. Stable coverage under the centre and both tips on the same stretch resumes tracking within five seconds. After expiry it stays off until rearmed. With Coverage wait at 20, WAIT counts down from 20 and values outside 5 to 60 are limited. Sustained mismatch reports OFF PLANE with BLADE HIGH or BLADE LOW at the worst point. LIFT LIMIT and TILT LIMIT require a measured stop in the correction direction.
- **UI and guide capture** Show the tilted blade, selected road and slip while rearming. Record WAIT and OFF with elapsed time. Compare an unreachable cut, an overcut and a steep bank at 0.15 m tolerance. Take F8 at each warning and compare blade_warning angles to the declared stops. On a machine without joint readings check that a high tip alone shows no limit.
- **Actions and defaults** `off plane tolerance m = 0.15`, `coverage wait s = 5`

### Check automatic vehicle profiles

[`machine.discovery`](checklist/field.toml) · [Automatic vehicle profiles](../docs/GUIDE.md#automatic-vehicle-profiles) · [vehicle_catalog_test](../mod/tests/vehicle_catalog_test.cpp), [standalone_smoke](../mod/tests/standalone_smoke.cpp)

- **Try** Start with a Workshop blade and a manual pack loaded. Before entering a cab, check detected.json. Park a K11, compare Ctrl+F5 with F8, then try a PC900 coupler with two buckets and detach. Restart unchanged and after removing a pack. Optionally point vehicle zip folder at a separate download with the same ID.
- **Expect** Discovery leaves controls off and preserves saved measurements. The current revision and mounted tool match the seat. Declared widths and midpoint estimates stay separate from live readings. Swapping or detaching clears the old tool. Removed items disappear. A download appears only in candidates.json.
- **UI and guide capture** Show From files, Declared width and Standard tracking, then the file midpoint before recording. Compare the attachment and edge after a swap and detach.
- **Actions and defaults** `calibrate vehicle = Ctrl+F5`, `vehicle zip folder (empty)`

### Follow S&D with a loader or excavator bucket

[`machine.hold_bucket`](checklist/field.toml) · [Buckets that use Hold Grade](../docs/GUIDE.md#buckets-that-use-hold-grade) · [hold_bridge_test](../mod/tests/hold_bridge_test.cpp), [grade_profile_test](../mod/tests/grade_profile_test.cpp), [reviewed_tracking_integration](../mod/tests/reviewed_tracking_integration.cpp)

- **Try** On a disposable site with no game stakes, use the stock large loader, a stock excavator with a planing bucket, one Workshop loader and excavator whose Hold Grade works on game stakes, and a grader or scraper that Ctrl+F5 says uses its own Hold Grade. Run it solo, then as host and as guest with a second player. As guest, also drive a Workshop pack that only the host has. With Hold Grade off, select a sloped S&D road and press Ctrl+T with the bucket 1 m up. With Loader capture height at the 2 ft default, hold still 75 cm above grade. Expect READY. Lower to 50 cm and steady the bucket. Expect loaders to track down to grade without dropping out. Choose 3 ft and rearm. Expect loaders to track from 75 cm. Choose 15 cm and rearm. Expect loaders to wait at 25 cm. Excavators should wait at 25 cm for all three settings. Lower to within 15 cm and hold still. Restore 2 ft. With the Ovlov L180, wait for the seat warning to expire. Start tracking and check the separate Hitch reminder and the warning next to the tracking binding. Rebind to a free key, check that the conflict clears and restore the original. On a falling road, check LIFT LIMIT with the arm fully lowered and the edge still high. Reposition until it clears. Drive the loader 30 m, or pull the stick through a full stroke. Raise the boom 10 cm and wait, raise it higher, swing out, return and lower again. Repeat across a flat pad and a 4 percent cross slope. Set a game grade offset and repeat once. Press the game's Hold Grade key while tracking. Swap the tool while tracking. Leave the seat while tracking, then return. Repeat once on the current Cat 24M pack.
- **Expect** Host and guest get the same result as solo, and the other player's machine never moves. The current Cat 24M gets full height and cross slope control, not guidance. Nothing moves until the bucket rests near grade. GAME HOLD then turns ON, the slip shows TRACKING and the lowest point of the edge follows the S&D surface, not game stakes or the grade offset. Raising the boom gives MANUAL and the bucket stays put until it has been clear of grade or off the design. A high return is never pulled down. A delivered stock bucket gives no attachment warning. Ctrl+T turns off the hold S&D started. The player's own Hold Grade ends S&D tracking and stays on. A new tool or an empty seat ends tracking with Hold Grade off.
- **UI and guide capture** Capture READY, TRACKING, MANUAL and OUTSIDE with GAME HOLD and the edge in view, then the cut surface from the side. Pair each with an F8 dump and its grade_hold line. Record the machine, tool, pack version and which levers released the hold.
- **Actions and defaults** `follow curves = Ctrl+T`, `calibrate vehicle = Ctrl+F5`, `loader capture cm = 60.96`

### Hold Grade and S&D tracking together

[`machine.holdshare`](checklist/field.toml) · [Hold Grade and S&D tracking together](../docs/GUIDE.md#hold-grade-and-sd-tracking-together) · [contour_control_test](../mod/tests/contour_control_test.cpp), [settings_spec_test](../mod/tests/settings_spec_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [standalone_smoke](../mod/tests/standalone_smoke.cpp)

- **Try** Player only, in the stock dozer on a clear disposable solo site. Plant game stakes beside an S&D road with surfaces a few centimetres apart at one edge and over 50 cm apart at another. Try Hold Grade alone and Ctrl+T alone first. Then turn both on and drive off and back over each edge at the 15 cm default. Repeat the close edge with Handover Off. Try a hand on the lever, Ctrl+T off near and far from the game surface, Hold Grade off, a grade offset with and without a pass, and Esc. Stop on unexpected motion.
- **Expect** Each control alone behaves as before. With both on, S&D has the blade on its road. Past the close edge Hold Grade takes over without a jump and S&D resumes on return. Past the far edge, or with Handover Off, Hold Grade is released with a warning and the blade stays put. Manual input releases S&D. Turning tracking off keeps Hold Grade within the limit. Beyond it or with Handover Off, Hold Grade is released with the same warning and the blade stays put. If Hold Grade already has the blade it carries on. Turning Hold Grade off leaves S&D on. The key, slip and map button agree. The World road matches the cut with the offset applied once, and a pass replaces it. Note whether the lift feels faster than with S&D alone.
- **UI and guide capture** Keep the blade, GAME HOLD, BLADE CONTROL and the state on the slip visible through each handover. Take F8 after each one and compare the S&D and Hold Grade line.
- **Actions and defaults** `ToggleFollowCurves`, `hold grade handover cm = 15`

### Inspect and sample a tool

[`machine.inspect`](checklist/field.toml) · [Machine Inspector](../docs/GUIDE.md#machine-inspector) · [machine_inspector_test](../mod/tests/machine_inspector_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Player only, solo with tracking off. Open Alt+I in a parked dozer. Choose Observe, press F8 at rest, wait for the count, move one control by hand and take a second F8 more than five seconds later. Review with Alt+I and export before changing seats.
- **Expect** The count advances once per new dump. The two exported poses stay distinct from the live cutting edge. Calibration stays unchanged. A fresh inspection in the next seat starts empty.
- **UI and guide capture** Show Observe, zero, one and two sample counts and reviewed travel beside the live edge. Check that Close stays in place and speed and yaw remain readable. Compare declared limits separately. In zh-CN and en, compare the same view. Show sample count, controller headings and the machine chooser with the same bindings.
- **Actions and defaults** `machine inspector = Alt+I`

### Check for unexpected tracking restarts

[`machine.interrupt`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [contour_control_test](../mod/tests/contour_control_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Player only, on a clear disposable solo site. Review separate trials of Esc and resume while armed and during WAIT, a parked seat change, manual input and Game Hold Grade takeover. Use a machine other than the stock dozer for the takeover. Start each freshly armed with Game Hold off. Stop on unexpected motion.
- **Expect** Each interruption releases S&D control. Resuming, returning to the seat or regaining coverage cannot rearm it. Distinguish native Hold Grade movement from S&D output.
- **UI and guide capture** Keep the blade, target, ON or WAIT, Game Hold state and subsequent OFF visible through each transition.
- **Actions and defaults** `ToggleFollowCurves`, `follow curves = Ctrl+T`, `blades follow curves = on`

### Brake a shovel that has no grade control

[`machine.lever_brake`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [grade_profile_test](../mod/tests/grade_profile_test.cpp), [grade_scraper_test](../mod/tests/grade_scraper_test.cpp), [reviewed_tracking_integration](../mod/tests/reviewed_tracking_integration.cpp)

- **Try** On a disposable solo site, take the Liebherr R9800 or Komatsu PC7000 without calibrating it. Select an S&D pad, press Ctrl+T and push boom, stick and bucket toward grade one at a time, then together. Raise the boom and swing away. Compare Hard, Soft and Off. Repeat with the machine parked leaning about 10 degrees to one side.
- **Expect** The bucket limiter arms without calibration, level or leaning. Raise and Lower match the middle of the bucket. Only input that moves the edge toward grade is reduced. Lifting, swinging and moving away stay free, and the bucket never moves by itself.
- **UI and guide capture** Capture LIMITER, LOW TIP and LIMIT on the slip with the teeth and grade in view for each lever.
- **Actions and defaults** `follow curves = Ctrl+T`, `excavator limiter = hard`

### Apply bucket braking to a calibrated mod

[`machine.limiter`](checklist/field.toml) · [Calibrate a vehicle or attachment](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) · [calibration_test](../mod/tests/calibration_test.cpp), [contour_control_test](../mod/tests/contour_control_test.cpp)

- **Try** Player only, on a disposable solo site. In a modded fixed-bucket excavator without automatic tracking, measure the full boom travel, select an S&D road and choose Apply and start tracking. Dig by hand toward grade, raise the boom and disarm. Leave the seat, return and try Ctrl+T. Compare Review with a partial boom range.
- **Expect** Only downward input is reduced near grade. Lift and swing stay free and the bucket never moves by itself. The choice ends on leaving the seat, so Ctrl+T then gives guidance only. A partial or reversed boom range offers no braking.
- **UI and guide capture** Capture Bucket braking only in Review, LIMIT on the slip near grade and guidance after re-entry. In zh-CN and en, compare the same view. Show the limiter state and the momentum warning. Compare working depth and finished grade.
- **Actions and defaults** `calibrate vehicle = Ctrl+F5`, `follow curves = Ctrl+T`, `excavator limiter = hard`

### Separate wheel loader lift from bucket curl

[`machine.loader`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [loader_diagnostic_test](../mod/tests/loader_diagnostic_test.cpp), [evidence_test](../mod/tests/evidence_test.cpp), [standalone_smoke](../mod/tests/standalone_smoke.cpp)

- **Try** Record a disposable solo session in debug mode. Park the stock large wheel loader with its standard bucket clear of the ground on a flat road. Turn off both grade controls. Capture neutral, then briefly raise, lower and curl separately. Release and wait for at least one second of neutral and a settled bucket between inputs. Bookmark each comparison. If approved, repeat curl with native Hold on and switch it off again.
- **Expect** Lift and lower give opposite lift readings that return to neutral on release. Curl alone can change edge height without a lift request. Match the input history to the actual joint angles and edge. S&D stays disarmed. Missing or unsupported input readings leave the check open.
- **UI and guide capture** Show the parked loader, bucket clearance, grade controls and survey slip before and after each movement. Keep a continuous clip of the releases and pair the bookmarks with their F8 dumps.
- **Actions and defaults** `playtest mode = off`, `debug bookmark = Alt+End`

### Follow grade while driving the stock loader

[`machine.loader_follow`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [loader_height_test](../mod/tests/loader_height_test.cpp), [standalone_smoke](../mod/tests/standalone_smoke.cpp)

- **Try** Use the separate follow-v1 test in TESTING.md. Arm while parked with the suspended standard bucket over a gently rising road. Wait for FOLLOW. Creep along the road, stop, then reverse on the clear path. Compare two correction directions and a neutral interval without rearming.
- **Expect** Throttle and steering remain manual. Automatic lift follows the selected surface and pass offset, stays armed at grade, and releases on lift, curl, pause, Hold, speed limit, seat or tool change, lost coverage or invalid response. After release the active command reads zero and tracking stays off.
- **UI and guide capture** Show WAIT, FOLLOW and OFF, both covered tips, the selected road and the operator's override. Match the clip to travel, command, joint and edge samples.
- **Actions and defaults** `playtest mode = off`, `debug bookmark = Alt+End`, `follow curves = Ctrl+T`

### Check one parked loader height correction

[`machine.loader_height`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [loader_height_test](../mod/tests/loader_height_test.cpp), [standalone_smoke](../mod/tests/standalone_smoke.cpp)

- **Try** Use the separately approved stock loader test in TESTING.md on a blank solo site. Check default tracking first. With the test enabled, select a flat road across the suspended bucket, target 5 cm above the edge, then 5 cm below on a fresh attempt. Test manual lift and curl separately while correcting.
- **Expect** With neutral input, only the arm receives a correction toward the road. No control persists after reaching the height band, manual input, native Hold, seat or tool change, pause or coverage loss. Curl stays manual. A missing command, unexpected motion or an unverified release leaves the check open.
- **UI and guide capture** Capture the selected road, parked loader, visible ground clearance, LIFT to OFF transition, final slip and manual release. Pair video with the input, arm command, joint and edge timeline.
- **Actions and defaults** `playtest mode = off`, `debug bookmark = Alt+End`, `follow curves = Ctrl+T`

### Cut a pad down in passes

[`machine.pad_passes`](checklist/field.toml) · [Deep cuts in steps](../docs/GUIDE.md#deep-cuts-in-steps) · [stakeless_test](../mod/tests/stakeless_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On a disposable solo site turn Road curves off and select a point on an S&D pad set about 1.5 m below ground. Open Passes, choose Plan passes and cut the first two passes with a dozer. Repeat with an excavator and the bucket limiter. Then join a road to the pad, turn Road curves on and plan from the pad, then from the road. Try a pad with trimmed corners, no selection and a road with Road curves off. Edit the pad while a plan is active.
- **Expect** The scan reports the deepest cut inside the pad and the cyan grid sits at the pass height over the pad only. Tracking and the limiter stop at that height. Next pass lowers it one step and the last pass meets finished grade. A pad plan leaves the approach out and a joined road plan includes both. The panel names what is missing when Plan passes is greyed out. An edit asks for a rescan.
- **UI and guide capture** Show Passes with a pad selected before and after planning, the cyan grid over the pad and PASS on the slip.

### Track a selected pad without a road

[`machine.pad_tracking`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [contour_control_test](../mod/tests/contour_control_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On a disposable solo site with Game Hold off and Road curves off, select a sloped S&D pad. Arm the parked dozer with Ctrl+T. Move one tip outside, return, then select another element. Repeat with Tracking on the map. Try a collinear pad, a trimmed gap, the stock bucket and a joined road with curves back on.
- **Expect** The blade follows the selected pad slope. Missing faces refuse arming. A tip or gap outside coverage pauses blade control until stable return. Changing elements disarms. The bucket limiter respects coverage. Only selecting the joined road includes its approach. Clear any road pass before tracking a pad alone.
- **UI and guide capture** Show the P code, ON, GAME HOLD OFF, WAIT at the boundary, resumed ON and OFF after changing selection. Compare the R code on the approach and the bucket clearance.
- **Actions and defaults** `ToggleFollowCurves`, `follow curves = Ctrl+T`, `blades follow curves = on`, `road curves = on`

### Dig in passes across a fork

[`machine.passes`](checklist/field.toml) · [Deep cuts in steps](../docs/GUIDE.md#deep-cuts-in-steps) · [mapview_test](../mod/tests/mapview_test.cpp), [stakeless_test](../mod/tests/stakeless_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp)

- **Try** On a disposable solo site with Game Hold off, fit a narrower T fork to a through road about 2.70 m below ground. Set Pass depth to 0.50 m and choose Plan passes on the through road. Select the branch. In Plan settings set a 2.20 m starting offset. Try Previous and Next pass in the panel and on the slip. Close the map and try Alt+. and Alt+, from a parked dozer. Try both ends. Repeat with tracking on, then with tracking off and a separate road selected. Reselect the branch, rebind one key, clear the other and check the last step in feet. Restore the bindings. Try Jump to rough grade and Jump to finished grade, rescanning after each stage change. With tracking off, rescan the separate road, reselect the branch and clear the plan. Steepen the through road past 25% at the join and plan there again.
- **Expect** The scan covers both roads. Either joined road can track and step the same plan. Each valid keypress moves one step and reports the pass and offset. The preview follows the active pass, showing five of the six targets at once. The next target from 0.20 m (0.66 ft) is zero. Trying to step past either end gives a reason. With tracking on or a separate road selected, keys, slip and panel leave the target alone and explain why. Only usable, assigned keys appear. Each jump goes to zero for the active stage and Previous still works. Rescan replaces the plan and Clear plan removes it. Amber and red grade warnings away from the join allow planning. Passes explains why a fork cannot fit.
- **UI and guide capture** Pair the slip keys with the selected branch and planned road in Passes. Show current and next offsets, the short final step in feet, Plan settings closed then open with Sampled max cut, and the grade jump separate from Clear plan. Compare a blocked selection.
- **Actions and defaults** `pass next = Alt+.`, `pass previous = Alt+,`, `pass scan = none`, `pass starting offset = none`, `pass finished grade = none`, `pass clear = none`

### Add a modded vehicle to contour tracking

[`machine.register`](checklist/field.toml) · [Calibrate a vehicle or attachment](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) · [vehicle_registration_test](../mod/tests/vehicle_registration_test.cpp), [grade_profile_test](../mod/tests/grade_profile_test.cpp)

- **Try** Park an unlisted mod with a readable edge in solo play. With both grade controls off, open calibration, choose Add vehicle and re-enter the seat. Edit one range, close without saving and reopen. Compare with a reviewed K11 or K8 and watch both tips and centre while tilting. Compare Ctrl+F5, the saved report and F8 after the blade returns from an unreadable pose.
- **Expect** Adding leaves tracking off. Local returns only for the same setup. Cancel restores the saved profile. A guidance-only vehicle still requires manual movement. Compare with a supported automatic blade. On recovery the panel and report agree on the edge width and mode without losing draft measurements.
- **UI and guide capture** Pair the Add vehicle view with Local after re-entry. Include the vehicle, edge width, attachment if present and control status. With playtest mode off, enter stock and modded vehicles and verify no calibration window appears. In debug mode an uncalibrated tool shows the 12 second hint, and an automatic vehicle does not.
- **Actions and defaults** `calibrate vehicle = Ctrl+F5`, `follow curves = Ctrl+T`

### Test a lever-driven boom before tracking

[`machine.response`](checklist/field.toml) · [Calibrate a vehicle or attachment](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) · [vehicle_hydraulics_test](../mod/tests/vehicle_hydraulics_test.cpp), [standalone_smoke](../mod/tests/standalone_smoke.cpp)

- **Try** On a disposable solo site park the R9800 clear of obstacles, with the bucket in mid-air and both grade controls off. Cancel a response test, repeat it, check both readings and capture F8. Try starting high, then near grade on a wide S&D road. Override by hand and re-enter the seat.
- **Expect** Cancel releases the lever. A complete test shows speed, delay and coast in both directions. A high start is refused. Only a settled bucket with full coverage follows grade. Manual input releases control. Ctrl+T and re-entry cannot restart tested height control.
- **UI and guide capture** Show the two readings, tip and centre heights, the explicit start action and Tested height on the slip.
- **Actions and defaults** `calibrate vehicle = Ctrl+F5`, `follow curves = Ctrl+T`

### Measure implement travel automatically

[`machine.sweep`](checklist/field.toml) · [Calibrate a vehicle or attachment](../docs/GUIDE.md#calibrate-a-vehicle-or-attachment) · [calibration_test](../mod/tests/calibration_test.cpp), [contour_control_test](../mod/tests/contour_control_test.cpp), [blade_midpoint_test](../mod/tests/blade_midpoint_test.cpp), [vehicle_hydraulics_test](../mod/tests/vehicle_hydraulics_test.cpp), [standalone_smoke](../mod/tests/standalone_smoke.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [vehicle_catalog_test](../mod/tests/vehicle_catalog_test.cpp)

- **Try** On a disposable solo site park a fixed bucket with clearance and one remapped lever. Open calibration with both grade controls off. Check the override, start the sweep, cancel during motion and retry. In separate runs touch a lever, switch window focus and press Esc. Select an S&D road and try Sweep, save and track, then repeat and change the road mid-sweep. Inspect the last ZIP. Separately, on the verified Cat D6XE v12 pack, park on a disposable site with the whole implement travel clear and both grade controls off. Leave Range 3 steady for the first motion, then stop. In separate attempts change range or touch the direct pitch or ripper input.
- **Expect** Only the listed implement axes move, one at a time. Every interruption stops motion, leaves the tool where it is and keeps saved ranges. Missing readings and short travel stay out of the draft. The report identifies the vehicle, controls and poses. A complete single run saves and tries to arm tracking. A partial run stops at Review with tracking off. On a stock dozer without declared lift limits, verify a soil stop leaves the range unsaved and tracking off. Changing the road cancels the run. The verified D6XE offers lift and tilt. Angle, pitch and ripper stay manual. A steady valid range permits the run. Selector changes, float and manual input release automatic motion without saving or starting tracking.
- **UI and guide capture** At 1600 x 1000 show automatic options with whole words and punctuation, the scrollable details and the guidance and Close actions. Show the binding list, one moving axis, the stop shortcut, review and tracking mode. On a K11 Giant v11 expect manual angle and pitch, five samples and both tilt stops even with a side plate lowest. Compare the estimated midpoint with the fresh spawn and check the saved ranges after re-entry. For the verified D6XE compare both language settings at the original layout and 1600 × 1000 and 2560 × 1440. Show formatted bindings, Skip axis and Review without scrolling, and manual-only angle, pitch and ripper on both pages. Pair the first downward lift and stopped state with the first-stop log.
- **Actions and defaults** `calibrate vehicle = Ctrl+F5`, `follow curves = Ctrl+T`

### Keep the blade on the correct leg

[`machine.switchback`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [contour_control_test](../mod/tests/contour_control_test.cpp), [bladenear_test](../mod/tests/bladenear_test.cpp)

- **Try** Player only, on a disposable solo switchback with different grades on adjacent legs. Compare a pass with a tip over the neighbouring leg against one fully over the intended leg. Stop on unexpected motion.
- **Expect** A tip on the wrong leg cannot drive a correction from that leg. WAIT gives no automatic output. Recovery needs stable local coverage before expiry, with no sudden height or tilt reversal.
- **UI and guide capture** Pair the map location with continuous video of the blade and WAIT countdown. Compare centre and tip readings where available.
- **Actions and defaults** `follow curves = Ctrl+T`, `blades follow curves = on`

### Experimental temporary road

[`machine.temporary`](checklist/field.toml) · [Default shortcuts](../docs/GUIDE.md#default-shortcuts) · [stakeless_test](../mod/tests/stakeless_test.cpp)

- **Try** In a disposable supported solo dozer fixture with empty groups, map closed, S&D points and Game Hold off, toggle the temporary road on and off.
- **Expect** The temporary banked road disappears on the second toggle. No game stakes are planted.
- **UI and guide capture** Show the temporary target and empty group counts before and after.
- **Actions and defaults** `zero stake road = Ctrl+F1`

### Track what is under the blade

[`machine.track_target`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [reviewed_tracking_integration](../mod/tests/reviewed_tracking_integration.cpp), [settings_spec_test](../mod/tests/settings_spec_test.cpp), [road_slope_test](../mod/tests/road_slope_test.cpp)

- **Try** On a disposable solo site with Game Hold off, draw two separate S&D roads, a road crossing one of them and a pad with one joined road. Clear the selection, park a dozer on the first road and read TARGET before pressing Ctrl+T. Repeat with the other road selected, on the crossing, on the pad and on open ground. While armed, drive over the crossing road. Drive both ways over two S&D roads drawn toward the same endpoint at matching grade, then try a height mismatch and a three-way choice. Set Track target to Selected only and repeat with the other road selected. With no passes, put the full blade on an uphill cut face and then a downhill fill face. Arm separately. Hide Side slopes, move beyond contact, return and change the ratio. With Under blade arm a bucket limiter on the road top and move onto the surveyed cut and back.
- **Expect** TARGET names the road before arming and one press selects and tracks it. A selection under the blade stays. The crossing refuses, names both roads and works once one is selected. The pad picks its joined road. Open ground refuses with the nearest name and distance. Under blade continues across the shared end without another keypress. TARGET and selection follow the blade. Crossings, ambiguous ends, mismatched grades, planned passes and Selected only never transfer control. Selected only refuses away from the selected road. No refusal moves the blade or changes the selection. The slip identifies cut or fill. Guidance follows the surveyed grade even when hidden. The top wins at crossings. The road limiter uses a fully covered adjacent face and resumes on the top. No tip extends beyond slope contact. The dashed projection never supplies braking. Losing coverage suspends blade control. Ratio changes disarm it.
- **UI and guide capture** Show TARGET before arming and through the shared end with tracking still on, the overlap note and None under blade. Include a side view of the blade and the full slip with slope type and tracking mode.
- **Actions and defaults** `ToggleFollowCurves`, `follow curves = Ctrl+T`, `track target = under blade`, `world side slopes = on`, `cut slope = 2`, `fill slope = 2`, `slope reach m = 15`

### Arm and release tracking

[`machine.tracking`](checklist/field.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [contour_control_test](../mod/tests/contour_control_test.cpp), [grade_scraper_test](../mod/tests/grade_scraper_test.cpp), [reviewed_tracking_integration](../mod/tests/reviewed_tracking_integration.cpp)

- **Try** In a solo dozer on a selected S&D road with curves and tracking enabled, verify Game Hold off. Arm while stopped, compare a reachable shallow pass with a deeper cut, then override manually. Capture F8 while still armed and with lift released. Repeat the deeper cut in a modded dozer (a Cat D6XE and the K11). Work in progress, separately on a solo copy: check both 24M v39 variants, MG140 v88 without front blade, 627F-style v63 and 657 v17. Park at least 50 cm high with clear ground below and arm. While tracking, turn the circle, sideshift and pitch the blade on the graders, and work the apron and ejector on the scrapers. Override with lift and test float where fitted. Only after release checks, drive slowly over a crown and crossfall both ways, leave and return high, then lower. Check MG140 reverse and return. Stop on unexpected motion or failed release. Start on a flat 20 m pad with the whole edge covered. Reopen Ctrl+F5 before and after separating 24M travel from left lift.
- **Expect** The slip identifies the correct target and mode. Check the stock dozer follows the shallow pass. On a deeper cut the slip should say the blade is all the way down as soon as the ram reaches its stop, and driving ahead with tracking on should bring it to grade. The D6XE and K11 behave the same way. Graders, scrapers, modded excavators and modded attachments show the work in progress note on the slip and in Ctrl+F5. Stock machines with stock tools and modded dozers never show it. Sustained full lowering above the stop without progress should suggest a shallower pass and leave tracking on. Manual blade input releases control and it stays off until rearmed. The blade moves to grade from any height, also on return. Circle, sideshift, pitch, articulation, apron and ejector stay manual and do not release tracking. Graders follow height and slope. Scrapers use minimum local clearance along the lip. Check both ends. A blade that cannot get down stays armed and suggests a shallower pass. A parked grader armed over a deep cut eases its blade up within a few seconds, keeps its front wheels on the ground and resumes when driven ahead. A scraper on a crowned lane shows no BLADE HIGH once its low side is on grade, and names how high the other side sits. Check 24M shared drive input warning and release only with overlapping bindings. Mismatches and front-blade MG140 stay on guidance. The panel names shared inputs before arming. Rebinding clears the warning and travel alone leaves blade height unchanged.
- **UI and guide capture** Show road ID, ON and GAME HOLD OFF together, both pass heights, any full-down warning and OFF after override. Capture the high start, shared input warning, grader tips and scraper lip against the same crossfall. Compare the conflict and corrected bindings on both 24Ms.
- **Actions and defaults** `ToggleFollowCurves`, `follow curves = Ctrl+T`, `blades follow curves = on`

## Map

### Focus and floating panels

[`map.focus`](checklist/controls.toml) · [Site map](../docs/GUIDE.md#site-map) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select a bend. Drag Properties and Bank diagram apart, fold and reopen each, then dock them. Toggle Focus while idle.
- **Expect** The panels reopen with the same selection. Leaving Focus restores controls without cycling a drawing snap.
- **UI and guide capture** Capture both panels at small window size with the selected bend and active values readable.

### Contour layers

[`map.layers`](checklist/controls.toml) · [Site map](../docs/GUIDE.md#site-map) · [contours_test](../mod/tests/contours_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a surveyed slope change contour Step and Detail, zoom out, then return to the previous zoom. Compare a flat site at a contour elevation after driving across it with a deliberate cut nearby.
- **Expect** A coarser drawn interval is identified when needed. Enclosed dips under 5 mm surrounded by level ground leave no brown ring. The cut and slope remain visible. Survey heights, proposed contours and cut/fill stay unchanged. Turning off contours leaves the design intact.
- **UI and guide capture** Show the requested and drawn step together with contour labels at both zoom levels. In zh-CN change 地面 to 50% under 不透明度. Verify the design stays at 100%. Compare stock vehicle names in the list and right-click the button for the one before.

### Map visibility and picking

[`map.legend`](checklist/controls.toml) · [Site map](../docs/GUIDE.md#site-map) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Hide one of two nearby colours on the map. Try picking the hidden road, compare quantities, then restore it.
- **Expect** Hidden points cannot be picked or snapped to. Totals still include the hidden colour.
- **UI and guide capture** Capture the legend state and visible neighbour. Distinguish map hiding from the world swatch. In zh-CN compare 在地图上隐藏 with 在场景中隐藏 and restore both. In zh-CN and en, compare the same view. Keep a named, locked row in view while opening Rename, Zoom and Delete. Compare the player name and code.

### Hide straight design lines

[`map.lines`](checklist/controls.toml) · [Read a busy map](../docs/GUIDE.md#read-a-busy-map) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a curved road and a pad, turn on Grades and Curves, then turn Layers > Lines off and on. Also try Lines off with Curves off. With the legend open and a notice showing, narrow the map window.
- **Expect** Only the straight coloured links disappear. Points, labels, curves and grade bands stay. The site and selection do not change. Notices never cover the legend, side panel or lower toolbar.
- **UI and guide capture** Pair the same bend with Lines on and off. Capture a long notice beside the legend at the default window size.

### Measure two locations and a road

[`map.measure`](checklist/controls.toml) · [Measure a distance or a road](../docs/GUIDE.md#measure-a-distance-or-a-road) · [measure_test](../mod/tests/measure_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select two points. In View choose Measure > Point to point. Click a point, preview a second point and click it. Repeat on open ground. Use Entire road on a curved loop and toggle Curves. Try feet and metres. Repeat in Edit and exit with right-click.
- **Expect** Snapped heights come from the design. Horizontal distance, bearing, slope length, rise and grade agree with known endpoints. The whole road counts its closing leg once and follows fitted bends with Curves on. A pan or cancellation leaves selection and geometry unchanged.
- **UI and guide capture** Show the dashed line and readout beside the second point, then the highlighted loop and its full length. In zh-CN reverse the two endpoints to check the signs of rise and grade. Compare the bearing and distances in both languages.

### Find the work site

[`map.navigate`](checklist/controls.toml) · [Site map](../docs/GUIDE.md#site-map) · [mapview_test](../mod/tests/mapview_test.cpp), [map_window_test](../mod/tests/map_window_test.cpp), [live_vehicles_test](../mod/tests/live_vehicles_test.cpp)

- **Try** Open the map on foot near parked machines, use Fit on a spread of points, then Me. Zoom out to the limit and back. Step back and forward through the views. Enter a machine, turn the camera, drive, then get out and reopen the map. Start with one stock vehicle, spawn a second beside you, and compare the map and minimap zoomed in and out without a restart or rescan. Sit in the second one with the map open. Move each vehicle, reopen the map, then have another player watch both move.
- **Expect** The camera returns to each view without moving any point. A seated outline follows the machine heading independently of the camera. Other machines have clear markers with the right name. A mod machine shows its own ID and an unreadable one says machine. Close machines merge with a count and separate at closer zoom. Names never cover survey points, their labels or each other, and go before the markers when zoomed far out. Attached stock buckets and pipes have no marker. The spawned vehicle appears once on both maps, also right beside the player. Both markers follow their vehicles for every player. The whole site fits at the widest zoom with readable contours. Leaving the seat restores the on-foot marker. Map picking still works through markers.
- **UI and guide capture** Show the full toolbar and extents at Fit, then the player marker at Me on foot and seated. Show named machines beside survey points, a merged group and the widest zoom at 1080p and 1440p. Check wrapping in a narrow window. Compare Me, Fit, View, Edit and the title controls in en and zh-CN.
- **Actions and defaults** `show map = Ctrl+M`

### Satellite ground view

[`map.satellite`](checklist/controls.toml) · [Site map](../docs/GUIDE.md#site-map) · [ground_photo_test](../mod/tests/ground_photo_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a site with an unmarked gravel road, open Layers > Satellite. Pan, zoom right in and fit the site. Dump gravel on grass and dig a strip through it with the map open. Turn on Cut/Fill, fade Ground opacity, enter Edit, then turn Satellite off. Load another site and turn it on again. Restart the game with it on, then with it off.
- **Expect** Gravel, sand, pavement and bare soil stand apart from grass and line up with the contours and the world. The new gravel and the cut appear within a few seconds. Contours, points, labels and cut/fill stay readable on top. Off restores the plain sheet. The second site never shows the first one's ground. Each restart keeps the last choice. Frame rate holds steady.
- **UI and guide capture** Pair the same gravel road with Satellite off and on, then the full site at the fitted zoom.

## Owners

### Check guest access by colour

[`owners.permissions`](checklist/editing.toml) · [Multiplayer group owners (`Ctrl+G`)](../docs/GUIDE.md#multiplayer-group-owners-ctrlg) · [owners_test](../mod/tests/owners_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [crew_points_integration](../mod/tests/crew_points_integration.h)

- **Try** On a disposable co-op site open Multiplayer > Group owners from Game stakes and S&D points without a selection. Close with Ctrl+G. Undo and press Ctrl+Y once, including with an alternate binding. Enable Group owners checking. Allow the guest on one colour and reserve another for the host. Try both with the guest's game tool, S&D map and radial menu and recheck the player number on reconnect. Close the shared view and change radius and bank locally.
- **Expect** The panel opens without editing the project. Redo runs once and leaves the panel closed. Only the allowed guest edit appears. The host sees a refusal for the protected colour and can still edit it. Rules follow session numbers. Bend edits change only the guest view for the session.
- **UI and guide capture** Compare the key labels and the F8 Multiplayer controls line. Capture the host grid and refusal. On join and reconnect, compare the guest number with F8. Show waiting while unassigned, unknown permissions before import and the labelled copy after Read again. Check the guest Edit notice. Exclude player identities. In zh-CN and en, compare the same view. Compare checking on and off, host-only and numbered guest access with an imported snapshot. Check the local edit and host request guidance in both languages, including when rules arrive before the host design.
- **Actions and defaults** `GroupOwners`, `Redo`, `Undo`, `group owners = Ctrl+G`, `redo edit = Ctrl+Y`

## Pad

### Legacy pad copy dispatch (offline)

[`pad.legacy`](checklist/design.toml) · [Plant a project pad as game stakes](../docs/GUIDE.md#plant-a-project-pad-as-game-stakes) · [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** In the integration fixture send PlantProjectPad for a four-corner project pad. Compare locked destinations and an oversized pad with the valid solo copy.
- **Expect** Rejected attempts plant nothing. The valid fixture copies four stakes and records one undo step.
- **UI and guide capture** The fixture has no UI. For the player guide use the current whole-pad preview and its destination colour. Do not describe a separate legacy button.
- **Actions and defaults** `PlantProjectPad`

### Keep a notch in a yard

[`pad.outline`](checklist/design.toml) · [How pads take their shape](../docs/GUIDE.md#how-pads-take-their-shape) · [outline_test](../mod/tests/outline_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Draw a notched S&D pad. Place an interior point over 1 m from the boundary and raise it. Switch Outline to hull and back.
- **Expect** The interior edit leaves the boundary intact. The hull fills the notch and switching back restores it. Crossing the outline explains the fallback to hull.
- **UI and guide capture** Compare the notch in both modes with Properties visible. Check the interior diamond and boundary circles. In zh-CN and en, compare the same view. Show the boundary circle, interior diamond and the convex fallback warning.
- **Actions and defaults** `PadOutline`

### Keep the centre point inside a saved outline

[`pad.reload`](checklist/design.toml) · [How pads take their shape](../docs/GUIDE.md#how-pads-take-their-shape) · [outline_test](../mod/tests/outline_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** In S&D points draw a 20 m square. Use Place Point at the centre and raise it. Switch to hull, wait for Saved project, reload the same copy and switch back to Outline.
- **Expect** The four corners still bound 400 m². The centre retains its raised height and stays off the boundary through both switches and reload.
- **UI and guide capture** Pair the pre-save and reloaded Properties views. Show the centre diamond and four boundary circles on the map and in the world.
- **Actions and defaults** `PadOutline`, `show in world = Ctrl+F3`

### Trim long triangles

[`pad.trim`](checklist/design.toml) · [How pads take their shape](../docs/GUIDE.md#how-pads-take-their-shape) · [padtrim_test](../mod/tests/padtrim_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a hull pad with a distant point, lower Pad max edge to exclude long faces. Inspect a shared crease and then lower the limit below every face.
- **Expect** Distant faces leave the proposed surface. Height stays continuous across a kept crease. If no face would survive the pad remains whole. Restore the original limit.
- **UI and guide capture** Capture the dashed omitted edges, KEPT count and the explanation when the limit is too small.
- **Actions and defaults** `pad max edge m = 0`

### Check the trim warning when all faces tie

[`pad.trim_equal`](checklist/design.toml) · [Long triangles (`pad max edge m`)](../docs/GUIDE.md#long-triangles-pad-max-edge-m) · [padtrim_test](../mod/tests/padtrim_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Use a 20 m square hull pad with one centre point. Compare Pad max edge at 21 m and 19 m, then restore it. Each of the four triangles has a 20 m longest edge.
- **Expect** All four faces qualify at 21 m. At 19 m none qualify so the fallback keeps all four. Flag any hint promising partial trimming separately from the geometry.
- **UI and guide capture** Show the limit, KEPT count, outline and full warning together at both values.
- **Actions and defaults** `pad max edge m = 0`

## Path

### Tie a same-colour branch

[`path.branch`](checklist/design.toml) · [Branches and junctions](../docs/GUIDE.md#branches-and-junctions) · [roadpath_test](../mod/tests/roadpath_test.cpp)

- **Try** On a manual Game stakes road start a same-colour branch on a straight segment. Extend it and Connect the branch end to an interior main stick. Detach the T-junction.
- **Expect** The main route stays continuous. Detaching removes the tie and preserves the sticks. Undo restores the junction.
- **UI and guide capture** Frame the branch label and main-road numbering with Detach T-junction on the tied end.
- **Actions and defaults** `PathBranchSame`, `PathConnect`, `PathDetachTie`

### Protect an endpoint and relink a stick

[`path.cap`](checklist/design.toml) · [Branches and junctions](../docs/GUIDE.md#branches-and-junctions) · [roadpath_test](../mod/tests/roadpath_test.cpp)

- **Try** Cap an open Game stakes endpoint and add a stick nearby. Undo the addition and uncap. Disable auto-snap on a stick and then re-enable it.
- **Expect** A capped end rejects automatic extension. The unlinked stick remains present. Re-enabling auto-snap allows it to participate again.
- **UI and guide capture** Check the context menu changes from Cap to Uncap and from Disable to Re-enable auto-snap. Include the endpoint.
- **Actions and defaults** `PathCap`, `PathAutoSnap`

### Control the links in a switchback

[`path.manual`](checklist/design.toml) · [Branches and junctions](../docs/GUIDE.md#branches-and-junctions) · [roadpath_test](../mod/tests/roadpath_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a Game stakes switchback enable Manual path. Drag a stick past its neighbour, undo the move, break a leg and reconnect the ends.
- **Expect** Manual links survive the drag. Cancelling Connect keeps the break. Completing it rejoins the stretches in S&D while the game retains native ordering.
- **UI and guide capture** Capture the [M] indicator and numbered links before and after the break.
- **Actions and defaults** `PathMode`, `PathBreak`, `PathConnect`

## Points

### Copy a guest's road or pad into the host project

[`points.adopt`](checklist/design.toml) · [Share S&D points](../docs/GUIDE.md#share-sd-points) · [crew_points_integration](../mod/tests/crew_points_integration.h), [crew_points_test](../mod/tests/crew_points_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On matching PCs in a disposable lobby the guest shares a banked road with a 9 m default width, a pad and two joined roads. The host right-clicks the road before the guest allows edits, then after. Open the prompt and cancel. Open it again while the guest moves a point, then while they untick the host. With access restored, confirm the road and the pad. Undo, redo, save and reload. The guest then leaves. Try the joined roads. Reverse roles and right-click a host road as the guest.
- **Expect** Without permission the action is disabled and explains why. Cancel, a newer guest edit, lost access or withdrawal copies nothing. The prompt asks for the owner's agreement and says locks aren't shared. Each confirmed copy takes the host's next number, matches the owner's shape, widths and banks and is one Undo. It survives a reload and the guest leaving. The guest's project, history and points stay the same. Joined roads are refused with a reason. Guests never see the action.
- **UI and guide capture** Capture the disabled row with its reason, the full prompt with both buttons, the two matching roads after the copy and the host project after the guest leaves. Check en, zh-CN, de and fr in a small window. Hide identities.
- **Actions and defaults** `PreviewAdoptElement`, `AdoptElement`, `Undo`, `Redo`

### Share and track S&D points between S&D players

[`points.coop`](checklist/design.toml) · [Share S&D points](../docs/GUIDE.md#share-sd-points) · [crew_points_test](../mod/tests/crew_points_test.cpp), [crew_points_integration](../mod/tests/crew_points_integration.h), [sync_steam_test](../mod/tests/sync_steam_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [crew_save_isolation](../mod/tests/crew_save_isolation.h), [project_draft_test](../mod/tests/project_draft_test.cpp)

- **Try** Use the same build on two PCs that join a third player hosting without S&D. Each S&D player opens S&D points and draws a banked road and flat pad. Check privacy first. Both opt in again after any rejoin. Track each locally with Hold Grade off, then swap targets. Select and track the other player's road from a stock dozer, then have its owner edit another road, then this one. As a guest with host permission, lock Red and preview your own R01 from Bake, the road wheel and Ctrl+Num6. Confirm to permitted Blue. Try switching sources while waiting. Separately preview a shared road, disconnect its owner and reuse their number. Rejoin the same lobby with another slot. Then have the same host start a fresh lobby on the same map. Repeat with an S&D host. Reconnect in the same slot before Confirm. In a separate run have the host occupy Blue during preview. Interrupt a host bake of a shared road spanning two colours by disconnecting its owner.
- **Expect** Each S&D player sees the other's road with the owner's player number and the same widths and banks. Pads match too. Each PC controls only its own seat. Shared targets start view-only. Leave shared editing off during this check. An edit to the tracked surface stops tracking. Edits elsewhere do not. Only a confirmed bake requests stakes. Compare Blue on both PCs and after host reload. A pending batch keeps Game stakes open. A lost owner clears the shared target and preview. A replacement cannot inherit either. A reconnect invalidates the preview. Occupied Blue must stay untouched. A lost source or host change stops remaining requests. Check partial stakes before retrying. Rejoining the same lobby reopens the guest’s own points. A fresh lobby starts blank and preserves older guest files, including legacy files for the same host and map. Only the agreed bake changes Game stakes. Guests’ points never replace the host’s project or a guest’s solo work. Players without S&D notice nothing until the bake.
- **UI and guide capture** Capture paired F8s with the shared roads visible, the slip tracking a shared road, the refusal to edit it and the finished bake. Show any partial stakes after a disconnect. Include the S&D points sharing line from both logs. Hide identities.
- **Actions and defaults** `SwitchSource`, `ToggleFollowCurves`, `blades follow curves = on`

### Copy live stakes to a private multiplayer project

[`points.copy`](checklist/design.toml) · [Copy between game stakes and S&D points](../docs/GUIDE.md#copy-between-game-stakes-and-sd-points) · [crew_save_isolation](../mod/tests/crew_save_isolation.h), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Host and guest turn off Auto sync and close snapshots. Try copying while sharing, then stop sharing. In Game stakes > Edit copy a whole colour as host and two of its road stakes as guest. Switch to S&D points, undo, redo and rejoin.
- **Expect** Sharing blocks confirmation. Each player gets only their own copy and can undo it locally. No game stakes change, no copies reach the other PC and rejoining restores the right file.
- **UI and guide capture** Show the sharing warning, guest selection count, both private projects and unchanged game stakes. Hide identifiers.
- **Actions and defaults** `CopyStakesToProject`, `SwitchSource`

### Identify drivers on the map without operating a machine

[`points.drivers`](checklist/design.toml) · [Driver labels](../docs/GUIDE.md#driver-labels) · [crew_points_test](../mod/tests/crew_points_test.cpp), [live_vehicles_test](../mod/tests/live_vehicles_test.cpp), [crew_rejoin](../mod/tests/crew_rejoin.h), [crew_points_integration](../mod/tests/crew_points_integration.h), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a disposable site with two parked dozers, open Ctrl+M > Multiplayer. Leave project sharing and Bake off. Enable driver labels on one PC, then both. Sit in different dozers, get out, swap drivers, then disable one checkbox. Try a quick rejoin and a replacement player. Compare Plugin or Complete with Standalone.
- **Expect** Labels start off. Both PCs must opt in. The local marker stays red. Each peer sees P0 for the host or the guest number beside the correct machine. Group markers show only a count. Leaving the seat, a conflicting simulator, a lost link or an expired report clears the driver. Standalone has an unknown simulator. A fresh session starts off. The checkbox never arms the test, edits a project, moves a machine or requests stakes.
- **UI and guide capture** Compare the Multiplayer checkbox with Ctrl+Shift+F9 without arming a test. Capture each local seat and SIM reading, the empty-seat interval and the new driver on both maps. Compare private F8 readouts. Check the panel in English, French and zh-CN. Exclude names and paths.
- **Actions and defaults** `DesignSync`

### Edit shared designs with individual player approval

[`points.edit`](checklist/design.toml) · [Share S&D points](../docs/GUIDE.md#share-sd-points) · [crew_points_integration](../mod/tests/crew_points_integration.h), [crew_rejoin](../mod/tests/crew_rejoin.h), [crew_points_test](../mod/tests/crew_points_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [sync_steam_test](../mod/tests/sync_steam_test.cpp)

- **Try** On matching PCs draw a road and a pad. Share one project. Allow P1 to edit while P2 keeps viewing. On P1 change road, leg and lane widths, taper, crown, crossfall, grade and a multi-point selection. Choose P0:New in Draw for a road and pad. Test a slot occupied mid-draft. Lower a point five times quickly at 8 cm per step and Undo on the owner. Try opposite steps. Choose Allow all to edit, then revoke one player during a burst. Choose Revoke all. Open the menu, have someone join or reconnect, then choose Allow all to edit. Try a locked road, mixed projects, a stale request, slot reuse, a late join and a reconnect. Reverse roles. Switch the owner to Game stakes, then withdraw.
- **Expect** Only approved players can edit unlocked elements. One owner save and Undo cover a change, including a 40 cm burst. Opposite steps cancel. Both maps match. A new revision or revoked permission cancels pending input. The first saved version wins. Allow all and Revoke all act on the players listed at the click. Joining and returning players start view-only without affecting existing grants. Switching to Game stakes or withdrawing resets grants. Locks, files and Game stakes permissions stay with their owners.
- **UI and guide capture** Capture the player boxes with Allow all to edit and Revoke all, including a partial grant, opposite access on two PCs, matching widths and heights, an owner Undo, a decline and a rejoin. Check en, zh-CN, de and fr in a small window.
- **Actions and defaults** `DesignSync`, `Move`, `MoveMany`, `Add`, `PlantMany`, `Heights`, `SetHeight`, `ToGround`, `Delete`, `DeleteMany`, `WholeRoadWidth`, `SegmentWidth`, `SegmentSides`, `SegmentTaper`, `RoadCrown`, `LegCrossfall`, `RoadGrade`, `Undo`, `Redo`

### Undo and redo a shared road on both maps

[`points.history`](checklist/design.toml) · [Share S&D points](../docs/GUIDE.md#share-sd-points) · [crew_points_integration](../mod/tests/crew_points_integration.h), [mapview_test](../mod/tests/mapview_test.cpp), [crew_save_isolation](../mod/tests/crew_save_isolation.h)

- **Try** Use the same beta on two PCs in a disposable lobby. In S&D points the guest shares, allows edits and draws a four-point S-bend in one draft. The host moves point 2, waits for both maps to agree, then moves point 3. Leave both maps still for ten seconds. The guest presses Ctrl+Z three times, then Ctrl+Y three times, comparing maps after each press. The guest moves point 3 again, rejoins the same lobby and shares again without enabling edits.
- **Expect** The host’s waiting message clears as each updated road arrives. Neither map flashes back to an older bend while idle. Each Undo reverses one step, first the move of point 3, then point 2, then road creation. Each Redo restores one step in reverse order. Both maps show the guest’s final move. After rejoining and sharing again, point IDs, positions, heights, curves and road edges match the final road on both PCs. Editing starts view-only.
- **UI and guide capture** Record both maps continuously from the first move through Redo. Show the waiting and saved notices, each history step and the final road before and after rejoining. Review the idle interval frame by frame and note the time and affected PC for any flicker.
- **Actions and defaults** `DesignSync`, `PlantMany`, `Move`, `Undo`, `Redo`

### Run a paired road edit and optional live bake

[`points.paired`](checklist/design.toml) · [Paired multiplayer test](../docs/GUIDE.md#paired-multiplayer-test) · [crew_points_test](../mod/tests/crew_points_test.cpp), [crew_points_integration](../mod/tests/crew_points_integration.h), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Choose Flower Hill > Host New and join on a second PC. Use a fresh named save with empty S&D projects and no Game stakes. In S&D points > Edit press Ctrl+Shift+F9. Try arming with sharing off. Tick Share my project this session on both PCs. Try different bake choices, then agree and arm. On fresh sites repeat without baking, with Blue locked and with a disconnect.
- **Expect** Arming never enables sharing. With sharing off the paired run cannot start. Different choices never start edits. Both logs pair each road creation, midpoint insert, 2 cm lift and restore. Only dual consent permits a Red host pad and Blue guest requests. Compare both copies. Stop on conflicts or disconnect and inspect partial work. Existing points or stakes prevent a fresh start.
- **UI and guide capture** Capture each role, the default unchecked box, countdown and results beside each finished pad. Keep paired logs private.
- **Actions and defaults** `PlantMany`, `Add`, `SetHeight`, `SwitchSource`, `PreviewGameBake`

### Choose when to share your project

[`points.privacy`](checklist/design.toml) · [Share S&D points](../docs/GUIDE.md#share-sd-points) · [crew_points_integration](../mod/tests/crew_points_integration.h), [crew_rejoin](../mod/tests/crew_rejoin.h), [crew_points_test](../mod/tests/crew_points_test.cpp), [sync_log_test](../mod/tests/sync_log_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Join with distinct disposable projects. Try Game stakes and S&D points with Auto sync on and off. Open Ctrl+M > Multiplayer from Game stakes. Choose Open S&D points and reopen Multiplayer. Compare File > Import > Share folder. Tick Share my project this session on one PC. Leave all player edit boxes off. Edit a road, switch to Game stakes and untick while the other player tracks it. Try a late join, reconnect and a new save. Host a new site and open Multiplayer before its first save. Then have a sharing guest leave, rejoin the same lobby with another number and look at both menus before the guest shares again. Rejoin via Steam friends without a lobby ID after saving three points with crown 2 and widths 3 and 5. In S&D points > Edit > File > Import > Recovery preview, cancel, then confirm and Undo.
- **Expect** Both start private. Only the opted-in project and its changes appear on other connected beta PCs, even after switching views. Withdrawal removes the live copy and releases tracking. Both local files remain intact. Rejoining or changing save starts private. Before the first save the disabled box says Save the game first. An occupied slot says Unlinked draft with Export instead. An identified lobby restores the project with a sharing reminder. An unidentified join offers earlier files from this host and map only. Add previews three points. Confirmation copies the road privately with crown and widths intact. Sharing blocks recovery. Undo preserves the earlier file. The host lists that player as Not sharing until then. Driver labels and Bake stay independent.
- **UI and guide capture** Capture both maps before, during and after sharing. Show Multiplayer in both views, your role, connected and received counts, both checkboxes, the separate file export note and F8 sharing state. Compare the disabled box before a first save with an unlinked host draft. Show the returning guest’s note beside the host’s Not sharing row. Show the guest Recovery list, counts, copy and Undo with sharing off. Hide names and paths.
- **Actions and defaults** `DesignSync`, `SwitchSource`, `ImportScan`, `Export`

### Rehearse road edits and optional Red bake alone

[`points.rehearsal`](checklist/design.toml) · [Solo rehearsal](../docs/GUIDE.md#solo-rehearsal) · [crew_points_integration](../mod/tests/crew_points_integration.h), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Choose Flower Hill > New in solo play. Wait for a named disposable save. With no stakes or points, stow Grade Sticks, enable Road curves, then open S&D points > Edit and press Ctrl+Shift+F9. Click Solo Rehearsal. On separate fresh saves try Bake, stop mid-countdown and check a locked Red colour.
- **Expect** Without a partner, one 24 m road gets a midpoint, rises 2 cm there and returns to grade. No stakes by default. Opting in plants only Red and checks the native pad. A private solo log records the outcome without claiming a peer match. Existing stakes or points, a locked bake destination and session changes block further writes. Esc stops future actions and leaves completed edits.
- **UI and guide capture** Show SOLO / RED, the unchecked bake option, Solo Rehearsal, countdown, Stop test and completion beside the Red pad. Keep raw logs private.
- **Actions and defaults** `PlantMany`, `Add`, `SetHeight`, `SwitchSource`, `PreviewGameBake`

### Undo your own shared edit without touching anyone else's work

[`points.undo`](checklist/design.toml) · [Share S&D points](../docs/GUIDE.md#share-sd-points) · [crew_points_test](../mod/tests/crew_points_test.cpp), [crew_points_integration](../mod/tests/crew_points_integration.h)

- **Try** Use the same beta on two PCs. Both share and allow edits. P0 moves a point on R01, then adds a point to P1's pad. Hover Undo, then press Ctrl+Z twice and Ctrl+Y twice, waiting for both maps each time. Repeat the move and add, then have P1 move a pad point before P0 presses Ctrl+Z. Press again after a second to skip, then once more. Repeat with permission withdrawn, a locked pad, P1 tracking, a rejoin and P1 on an earlier beta. Edit P0's road from P1 between P0's own steps. Set undo steps to 1, move a point on R01, have P1 lock the pad and add a point to it, then press Ctrl+Z. If an answer is ever missing for 10 seconds, note the time and press Ctrl+Z twice, a second apart.
- **Expect** Undo removes the shared point first and then reverses the local move. Redo restores the move, then the shared point. The tooltip reads Shared edit before the first Undo. In every refused case neither project changes, the notice gives the reason and the older local move stays until a separate press after the skip notice. P1's newer work is never reversed from P0. An edit its author reversed cannot be restored by the owner. With a limit of 1 the declined add still leaves the local move to undo. A missing answer ends the wait after 10 seconds with a notice. Nothing is sent again and the next press explains before a separate press skips.
- **UI and guide capture** Capture the Undo tooltip, both maps after each press, the waiting, refused, skipped and restored notices and the owner's notice. Check en, zh-CN, de and fr in a small window.
- **Actions and defaults** `Undo`, `Redo`, `Move`, `Add`, `undo steps = 50`

## Project

### Protect an unlinked draft

[`project.conflict`](checklist/editing.toml) · [Recover a project](../docs/GUIDE.md#recover-a-project) · [project_draft_test](../mod/tests/project_draft_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [migration_integration](../mod/tests/migration_integration.cpp)

- **Try** Use a prepared slot with an existing project and a conflicting draft without a confirmed deletion. As host open Multiplayer, check that sharing remains disabled and export the draft. Check that the existing file is unchanged. Reopen the slot and use S&D points > Edit > File > Import > Recovery. Preview a draft, close, then preview again, confirm and undo.
- **Expect** S&D keeps the draft separate and preserves the existing project. Another autosave cannot silently replace it. The dated draft offers a count preview. Confirmation adds a copy. Undo leaves the original project and draft intact.
- **UI and guide capture** Capture the Unlinked draft warning, the Multiplayer export option and the active source and local paths excluded. In zh-CN hover the warning and scroll to 恢复项目 in File > How to share. Confirm both the draft and saved project are identified for backup. Show the Recovery list and preview counts in both languages.
- **Actions and defaults** `ImportScan`, `Import`, `Export`, `DesignSync`

### Link the first project to a save

[`project.draft`](checklist/editing.toml) · [Independent S&D elements](../docs/GUIDE.md#independent-sd-elements) · [project_draft_test](../mod/tests/project_draft_test.cpp), [independent_test](../mod/tests/independent_test.cpp), [migration_integration](../mod/tests/migration_integration.cpp)

- **Try** On a new disposable solo site, place an S&D point before the first autosave. Wait for save confirmation and reopen the site. Delete that disposable save in game. Start again on the same site and draw a different road. Repeat across a restart and with the first save on leaving.
- **Expect** The draft becomes a saved project and the point reappears once. A different save on the site does not inherit it. After confirmed slot reuse only the new road opens. Check the previous design in Recovery and verify a neighbouring save is unchanged.
- **UI and guide capture** Capture the project status before and after linking, keeping site and profile identifiers private.
- **Actions and defaults** `Add`

### Save per-site settings in both I/O modes

[`project.persistence`](checklist/editing.toml) · [Per-save files](../docs/GUIDE.md#per-save-files) · [save_io_test](../mod/tests/save_io_test.cpp), [colour_locks_test](../mod/tests/colour_locks_test.cpp)

- **Try** On separate test copies with async save io off and on, lock a colour, wait for a save, return to the menu and reload.
- **Expect** The same lock survives either save path and remains local to its save. Restore the initial setting and lock.
- **UI and guide capture** Show the same padlock on the matching colour row before and after reopening.
- **Actions and defaults** `LockColour`, `async save io = off`

## Radial

### Point wheel

[`radial.actions`](checklist/controls.toml) · [On-foot radial menu](../docs/GUIDE.md#on-foot-radial-menu) · [fpselect_test](../mod/tests/fpselect_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Hold the radial key over a road bend. Inspect each wedge without scrolling. Return to the centre and release on Cancel. On an open S&D road try scrolling Radius and Bank at both ends and then at an interior bend. As a guest inspect the wheel while following host Game stakes and while waiting for a slot. Reopen it after switching to S&D points.
- **Expect** Available actions match the target. Cancelling preserves the point, its height and the history. At an end without a bend, Radius and Bank are disabled and scrolling adds no undo steps. An interior bend still responds. A guest following host Game stakes sees why the wheel is read-only and how to switch sources. Only a pending slot prompts waiting. A disabled hold cannot edit on release.
- **UI and guide capture** Capture the disabled Radius and Bank wedges with the bend hint, then the interior value and Cancel hub without covering the target readout. In zh-CN and en, compare the same view. Compare release to cancel, release to move and the second road page. Check radius limits, the signed snap height and a hidden target in both unit systems. Compare both guest hints with the active source and slot.
- **Actions and defaults** `Height`, `Radius`, `Bank`, `Grade break`, `Place`, `Move`, `To ground`, `Delete`

### Edit and undo from both wheels

[`radial.edit`](checklist/controls.toml) · [On-foot radial menu](../docs/GUIDE.md#on-foot-radial-menu) · [fpselect_test](../mod/tests/fpselect_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On a disposable three-point S&D road stand on foot with sticks stowed. Note the point heights. Release over To ground on the middle point and undo. Scroll the centre to Road tools, release over Level and undo. Stand beside the middle of a leg, release over Place, pick the road and undo. Repeat To ground and Level on a Game stakes road.
- **Expect** To ground changes only the target height. Level gives every point the target height. Place splits the nearest leg at ground height under your feet and preserves the other points. One Undo reverses each action.
- **UI and guide capture** Capture the gold target and hint before each release, then the changed heights and the new point number in the slip or map.

### Road wheel

[`radial.road`](checklist/controls.toml) · [On-foot radial menu](../docs/GUIDE.md#on-foot-radial-menu) · [fpselect_test](../mod/tests/fpselect_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Open the road tools page over a middle road point. Compare the road and leg width hints, hover each lane, Leg grade and Cross fall, then centre and cancel without scrolling. On a disposable S&D road scroll each one a notch and undo. Repeat at the last point, on a loop, on a pad and on a Game stakes road.
- **Expect** The hint names both ends of the leg. Cancelling changes nothing. Each lane moves only the highlighted edge. Leg grade moves only the ringed point. Cross fall passes through Level between right and left. One Undo reverses each notch. Leg grade is disabled on loops, Cross fall on Game stakes and all leg tools on pads.
- **UI and guide capture** Show the lane wedge with its gold edge in the world, the ringed point for Leg grade and the Cross fall value. Compare en and zh-CN labels.
- **Actions and defaults** `Road width`, `Leg grade`, `Right lane`, `Leg width`, `Cross fall`, `Level`, `Left lane`, `Bake road`

### Aim, select and clear

[`radial.target`](checklist/controls.toml) · [On-foot radial menu](../docs/GUIDE.md#on-foot-radial-menu) · [fpselect_test](../mod/tests/fpselect_test.cpp), [selection_test](../mod/tests/selection_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On foot with sticks stowed, aim at one point while another is selected. Tap select and clear using the active mouse preset. Repeat for the alternate bindings. At a shared corner, tap repeatedly and release the hub on Select. Hide one element and repeat. Try a height edit and cancel the wheel.
- **Expect** The aimed point takes priority and clearing removes the selection. Select cycles visible stacked points and wraps. The hub names the next pick. Editing keeps the current target and Cancel leaves the selection unchanged. Restore the initial preset.
- **UI and guide capture** Capture the gold aim ring, turquoise selection, successive point IDs in the hub hint and the preset hint.
- **Actions and defaults** `radial mouse = right mouse`, `radial key = R`, `select target = Mouse4`, `clear target = Mouse5`, `select target alternate = Mouse3`, `clear target alternate = Ctrl+Mouse3`

## Road

### Locate a steep leg

[`road.check`](checklist/design.toml) · [Check design](../docs/GUIDE.md#check-design) · [validate_test](../mod/tests/validate_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Set grade thresholds to 15% and 25%. On a test road with 10%, 20% and 30% legs, open Check design and click the steep finding. Ease the leg and recheck.
- **Expect** The finding selects the offending location. After correction below 15% its steep warning clears. Check adjacent legs and restore the thresholds.
- **UI and guide capture** Show green, amber and red grades and the finding beside its selected stick. Switch between en and zh-CN with the same report open. Compare severity counts and hover tips. Check a join above and below the other road in m and ft. At narrow width click the last line of a wrapped finding and confirm locked points stay unselected.
- **Actions and defaults** `Select`, `grade ok percent = 15`, `grade max percent = 25`

### Extend a road or branch from a segment

[`road.continue`](checklist/design.toml) · [Branches and junctions](../docs/GUIDE.md#branches-and-junctions) · [mapview_test](../mod/tests/mapview_test.cpp), [independent_test](../mod/tests/independent_test.cpp)

- **Try** In S&D points Edit use Continue from here on an open end and place the next point. Undo and repeat on an interior segment, first cancelling and then accepting. Add a second branch well away from the first, then undo each in turn.
- **Expect** The endpoint extends its road. Cancelling leaves no branch. The fitted branches preserve the through points and grade. Undo removes only the latest branch and its join each time.
- **UI and guide capture** Capture the fitted start, height and link to the cursor, both branch codes and the surviving join after the first Undo.
- **Actions and defaults** `ContinueRoad`

### Edit a hosted road after autosaves

[`road.coop`](checklist/design.toml) · [The selected-stick card (top right)](../docs/GUIDE.md#the-selected-stick-card-top-right) · [mapview_test](../mod/tests/mapview_test.cpp), [fpselect_test](../mod/tests/fpselect_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Use a disposable hosted save. After autosaves, change Blue width to 4 m, unlink an endpoint and Undo each. Allow Blue and reserve Red. On a guest compare a shared snapshot with a local view after turning off Auto sync. Try width, bank, branch, drawing, radial placement, typing a height, grading, moving, deleting, clearing and Undo. Import into an empty colour and try again once occupied. Interrupt a batch, switch player slots and rejoin.
- **Expect** Host edits survive autosaves. Guest geometry stays local. With guest requests enabled, each permitted native change must be visible on both PCs before the next step. A move needs room for the replacement before the original is pulled. A protected colour, shared snapshot, occupied import or unassigned player blocks writes. Stop on conflict or lost permission. Compare any partial result before continuing. Reload after an unknown outcome. No guest data enters a host save file.
- **UI and guide capture** Capture paired F8s before and after host Undo, guest Edit and radial placement. Show the experimental move warning, the guest split refusal, local width, shared read-only view, colour denial, an interrupted request, and the disabled build. Compare road order and selected IDs after a move. Exclude names and paths.
- **Actions and defaults** `WholeRoadWidth`, `PathAutoSnap`, `Undo`

### Set crossfall on a straight leg

[`road.crossfall`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [road_crown_test](../mod/tests/road_crown_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** In S&D Edit right-click a 6 m straight and choose Set crossfall. Set Fall right to 2%. Check both edges in section, switch to degrees, save and reload, then Undo and Redo an edit. Try Fall left, Level, Normal crown, unequal widths, a short middle leg and a banked bend. Set a crossfall on a leg that two banked bends fill and open Check design. Preview the stakes and reset to Automatic.
- **Expect** Left rises 6 cm and right falls 6 cm in road order. The survey line stays put. Cross-sections, tracking, quantities and the baked points agree within the bake tolerance. A tight fit is refused. Existing bank runoff keeps priority. A leg with no room says so in Properties and Check design. Automatic restores the original road.
- **UI and guide capture** Show the Segment tab with both leg buttons, the point numbers it changes, current units and its live cross-section. Compare it with Profile at the middle of the straight.
- **Actions and defaults** `LegCrossfall`, `bank units = degrees`

### Drain a road to both edges with a crown

[`road.crown`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [road_crown_test](../mod/tests/road_crown_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a 6 m S&D road with a banked bend and a bend set to 0 degrees, set CROWN to 1.15 degrees. Switch Units & HUD > Crown & bank units to Percent, type 2 and check the edges again. Switch back without touching the field. Compare both lanes on the straight, through each bend and in the Bank Diagram. Then preview a bake and plant it in an empty colour. Turn Road curves off and on. Connect the end of a level road to it, make the crowns equal and try again. Use Curve points. Track with a wide blade centred about a quarter of its width off the crown, then cross slowly to the other lane. Repeat on a 5% crown, stop astride it and return there from Hold Grade. Connect a single point to a Rough road.
- **Expect** Both edges sit 6 cm below the survey line on the straight. The outside lane rolls up to the full bank without a step and back again. The 0 degree bend keeps the crown and Check design flags it if it is tight. Cut and fill, tracking and the slip's CROSS reading follow the lane you are in. The bake has three stakes at each station and the game's pad rises to the crown with no flat face across it. Undo restores a level road. The crown stays visible with Road curves off. Connect refuses different crowns and changes nothing. The Curve points copy has the same crown. The blade never cuts the crown, sits slightly high while astride it and settles without hunting. No BLADE HIGH shows once it has settled there, and S&D takes the blade back from Hold Grade. A tilted or low blade still warns. The single point takes the crown and stage.
- **UI and guide capture** Show the CROWN field, the Bank Diagram with both lines below zero on the straight, and the world ribbon across the crown.
- **Actions and defaults** `RoadCrown`, `bank units = degrees`

### Apply a signed grade to several points

[`road.grade`](checklist/design.toml) · [Editing on the map](../docs/GUIDE.md#editing-on-the-map) · [road_tools_test](../mod/tests/road_tools_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select points 4, 2 and 3 on a straight open road with 10 m legs. Apply -2% in Properties. Undo and try only points 2 and 4.
- **Expect** Point 2 stays fixed. Points 3 and 4 sit 0.20 m and 0.40 m below it. A gap prevents grading.
- **UI and guide capture** Show the point rings, Grade % field and signed grades on both legs.
- **Actions and defaults** `RoadGrade`

### Close and reorder a project loop

[`road.loop`](checklist/design.toml) · [Road alignments and curves](../docs/GUIDE.md#road-alignments-and-curves) · [loop_test](../mod/tests/loop_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select a four-point S&D road and close it with Loop road. Use Swap next on the last point, undo the swap and reopen the loop.
- **Expect** The swap crosses the closing link. Undo recovers point order. Reopening removes the seam without duplicating the first point.
- **UI and guide capture** Capture the closing leg and point numbers with Profile returning to point 1.
- **Actions and defaults** `LoopRoad`, `LoopStickLater`, `loop road = Ctrl+Numpad7`, `loop stick later = Ctrl+Numpad1`

### Read a swept path from a scanned vehicle (prototype)

[`road.lowboy`](checklist/design.toml) · [Design vehicle and grades](../docs/GUIDE.md#design-vehicle-and-grades) · [swept_path_test](../mod/tests/swept_path_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [grade_profile_test](../mod/tests/grade_profile_test.cpp)

- **Try** In Layers > Vehicles, rescan and pick a tractor and matching trailer from the dropdowns. Expand Not available. On a narrow window in View, left-drag across open ground, then approach a 20 m radius bend on a road narrower than the turn needs. Pin, flip the route, rotate and realign. Pick a vehicle with no hitch, sit in one and choose Use current. Restart without the trailer mod and rescan. Hide the drawing with right-click. In multiplayer give both players one shared mod and each a different mod of their own, then compare both lists. Remove one mod on one PC, restart, rejoin and rescan.
- **Expect** Layers closes to reveal the selector. Only matching trailers are offered. Losing a hitch or a mod drops that choice with a note. Vehicles without usable sizes give a reason. Each player sees stock, the shared mod and only their own other mod. The removed mod leaves that player's list and the other list is unchanged. Machines from any mod keep their map markers. The free rig faces the drag direction. Within 6 m of a road it follows the route. The trailer cuts inside the bend, the band turns red past the road edge and the labels agree. Right-click on the map exits the swept path in View and in Edit, even while pinned. It leaves selection and undo history alone. The vehicle picked here is the design vehicle for the footprint and bend warnings too.
- **UI and guide capture** Show both selectors with the trailer list open and an unavailable entry expanded below. Capture the pinned combination with its band, tyre tracks, hitch angle and clearance, then the same location after flipping.
- **Actions and defaults** `ScanVehicles`

### Edit a crest in Profile

[`road.profile`](checklist/design.toml) · [Road profile](../docs/GUIDE.md#road-profile) · [profile_test](../mod/tests/profile_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a surveyed site open Profile for a road with a crest. Lower the middle marker and inspect both neighbouring grades. Turn on Bank diagram, then drag along each chart. Repeat on a loop.
- **Expect** The two grades and proposed line update. Original and current ground stay fixed. Undo restores the crest. The bank diagram sits below the profile with its curves at the same stations, and one dashed line crosses both. Dragging it changes nothing. Closing Profile returns the diagram to the map.
- **UI and guide capture** Capture the adjacent Profile and Bank diagram buttons, then both charts open with the station line across them. Show the marker and both grades with the blue design, brown original and grey current lines. In zh-CN compare 纵断面 in View and Edit with a locked point. Check the selected elevation, chainage, units and edited stretch label against en.
- **Actions and defaults** `SetHeight`

### Ramp a marked stretch

[`road.ramp`](checklist/design.toml) · [Ramping part of a road (RAMP)](../docs/GUIDE.md#ramping-part-of-a-road-ramp) · [ramp_test](../mod/tests/ramp_test.cpp), [stretches_test](../mod/tests/stretches_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a five-stick Game stakes road right-click stick 2 and choose Start a ramp from here. Right-click stick 4 and choose End a ramp here. Apply from the point menu and undo. Repeat with a middle point that moves more than 3 m, then try Ctrl+Shift+click and the Ramp toolbar.
- **Expect** End keeps the point menu open with Apply ramp. A large change shows the plan and Apply ramp now. Only stick 3 moves onto the slope by distance. Undo restores its height. With only a start marked the shortcut requests the end. Changing a second height while keeping the same maximum move requires a fresh preview. A different road of the same colour clears the marks. Unlinked stakes have no Select entire road action.
- **UI and guide capture** Compare the dashed FROM and TO preview with the solid stretch and its grade in Profile. In zh-CN and en, show both endpoints and the large-change confirmation.
- **Actions and defaults** `RampApply`, `grade road = NumpadSlash`

### Read a road's cross-section at a station

[`road.section`](checklist/design.toml) · [Road profile](../docs/GUIDE.md#road-profile) · [road_section_test](../mod/tests/road_section_test.cpp), [profile_test](../mod/tests/profile_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a 6 m S&D road with a 1.15 degree crown, a banked bend, a bend set to 0 degrees and one leg widened on the left only, open Profile and choose Cross-section. Drag along the chart from end to end, type a distance and step with - and +. Select another point, click a marker, then lock the road and click the chart again. Repeat on a road with Game stakes, on a loop and where the road joins a pad.
- **Expect** The straight shows both edges 3 m out and about 6 cm lower. The widened leg shows only its left width growing and its right edge unchanged. The section rolls to the full bank and back without a jump, and the 0 degree bend keeps the crown. The dashed line on the chart and the blue line on the map stay together, and the blue line ends on the drawn edges. Selecting a point takes the section there. Nothing is edited, no history step appears and the lock does not get in the way. A road without a crown or bank is level.
- **UI and guide capture** Show the crowned straight with its two falls, then the widened leg inside the banked bend with the blue line across the map. Compare m with ft and in, and en with zh-CN. Check that Left and Right match the LEFT and RIGHT widths in Properties. At narrow width check that the labels do not touch and the text wraps.

### Save, find and restore one finished road

[`road.shelf`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [saved_roads_test](../mod/tests/saved_roads_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Save a Rough road with crown, asymmetric widths and a one-way crossfall. Find it, clear it, then restore to a new slot and Undo. Compare the last clear with the Recently cleared total after clearing matching roads across saves. Try Update with different saves sharing element 1, a reused save name and two versions. Confirm the named target twice, then change it between clicks. Repeat with a connected Game stakes road and an empty unlocked colour. Change the shelf, destination or permissions after preview.
- **Expect** The finished road returns with its shape and grades. The last clear counts only retained entries. A failed write points to Undo. Exact matches use Find. A changed road needs Restore copy. The old work stays intact. Stale confirmations, guests, occupied or locked colours and native crown or crossfall restores are refused.
- **UI and guide capture** Check File > Saved roads, Recently cleared, the source save, the Finished preview notes and the second click to remove a shelf entry.
- **Actions and defaults** `SaveRoad`, `FindSavedRoad`, `PreviewSavedRoad`, `RestoreSavedRoad`, `DeleteSavedRoad`

### Add a passing bay on one side

[`road.sides`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [road_sides_test](../mod/tests/road_sides_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On a 6 m road with four S&D points, set the middle leg's right width to 8 m. Repeat on a road drawn the other way, then bake a copy.
- **Expect** Only the right edge moves and it tapers at both ends. The points and left edge stay fixed. Cut and fill, tracking coverage and the bake follow the new edge. Undo restores 6 m. With Game stakes, cut and fill keeps the road half width setting.
- **UI and guide capture** Show the bay on the map with the LEFT and RIGHT fields, then the same edges in the field.
- **Actions and defaults** `SegmentSides`

### Split a road or start a branch

[`road.split`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [road_tools_test](../mod/tests/road_tools_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** On an unlocked four-stick Game stakes road with a spare colour, right-click the middle leg and split. Undo, then start a branch there and cancel.
- **Expect** The last two sticks move to a free colour with their heights. Undo restores the original. The cancelled branch adds no stick and its preview starts at the interpolated height.
- **UI and guide capture** Show the segment menu and destination colour, then the branch height and unchanged through road.
- **Actions and defaults** `SplitRoad`, `PlantMany`

### Switch between Rough and Finished on one road

[`road.stage`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [road_crown_test](../mod/tests/road_crown_test.cpp), [bake_sections_test](../mod/tests/bake_sections_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** Choose a centred 8 m S&D road with 3% crown. Compare Finished and Rough through a bank and an asymmetric taper. Check Passes, a cross-section and the tracking label. Bake a straight, a bend onto a 10% climb, a sag, a 6% banked bend with a 2% crown and a level switchback to empty game pads. Try a switchback that climbs 0.5 m a leg. Compare an S-bend whose banks nearly meet. Join a Rough branch to a Finished road and drive across. Then restore Finished and reload.
- **Expect** Rough starts at centre height and clears both straight edges by 12 cm. The two-edge preview clears the finished design after rounding or refuses. The bends, sag and level switchback bake with no stake more than 3 cm above rough grade. The climbing switchback refuses, or its pads leave the next leg uncut. A suggested section passes its own preview. The S-bend has no hump between the banks. ROAD STAGE follows the road under the blade. Switching stage cancels stale previews and plans. The finished crown returns without changing any authored heights or existing game stakes.
- **UI and guide capture** Show the active road stage in Properties, Passes and both bake previews.
- **Actions and defaults** `RoadStage`, `road curves = on`

### Taper a road between two widths

[`road.taper`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [width_taper_test](../mod/tests/width_taper_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** On a straight S&D road with three 40 m legs, set the first to 20 ft and the other two to 30 ft. Open the second leg in Properties and set TAPER to 40 ft. Check the edges at the shared point, 20 ft in and 40 ft in. Try 1000 ft, a negative length on the first leg, 0, uneven LEFT and RIGHT widths, a bend and a closed loop. Reverse the road by joining another to it. Save, reload, Undo and Redo. Bake a copy and track along the edge.
- **Expect** The first leg stays 20 ft wide to the point. The road is 25 ft wide 20 ft in and 30 ft wide from 40 ft on. A longer value ends where the leg ends or the next width change begins. A negative length runs back from the leg's end. 0 restores the 2 m ease. Each side runs to its own width. On a bend the taper starts at the middle of the arc. The map, world edges, cut and fill, tracking coverage, edge snapping and the bake agree. Game stakes show no TAPER field and keep the 2 m ease.
- **UI and guide capture** Show the TAPER field under LEFT and RIGHT with both edges of the changed leg on the map.
- **Actions and defaults** `SegmentTaper`

### Check the Tracking button on foot

[`road.tracking`](checklist/design.toml) · [S&D Contour Tracking (`Ctrl+T`)](../docs/GUIDE.md#sd-contour-tracking-ctrlt) · [mapview_test](../mod/tests/mapview_test.cpp), [contour_control_test](../mod/tests/contour_control_test.cpp)

- **Try** On foot in solo S&D points with tracking off, select a road and click Tracking. Compare the bound shortcut with the map closed.
- **Expect** Both paths keep tracking off and explain the unmet prerequisite. No machine moves.
- **UI and guide capture** Capture the Tracking button and the refusal text with the selected road visible.
- **Actions and defaults** `ToggleFollowCurves`, `follow curves = Ctrl+T`

### Check clearance for a design vehicle

[`road.vehicle`](checklist/design.toml) · [Design vehicle and grades](../docs/GUIDE.md#design-vehicle-and-grades) · [turn_test](../mod/tests/turn_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Outside Edit, enable Layers > Vehicle. Away from roads, left-drag in four cardinal and four diagonal directions. Stop, hover and pan with right and middle drag. Click the button beside Vehicle and pick a stock machine, then a mod vehicle such as a grader. Right-click the button for the one before. Pin on a tight bend, rotate one notch, realign and unpin. Restart with the mod vehicle saved, then once more with its mod switched off. Compare a stock machine with custom dimensions and steering, then restore settings.
- **Expect** The arrow follows each drag and remains steady through hover, small pointer jitter and panning. The footprint stays pinned through the 15 degree turn and realigns to the road. A bend below the vehicle minimum shows a warning on the map, in the world and in Check design with the same vehicle and R min. The list holds stock machines and loaded mods only. A mod vehicle shows its own outline and ignores custom dimensions. It is still chosen after a restart. Tracked machines can pivot. A wheeled machine without a usable turning limit appears under Not available with a reason. Without its mod a note names it and the haul truck is used. Unpinning returns control to the pointer. Edit gestures still move points.
- **UI and guide capture** Show the front arrow after two opposite drags, then the pinned footprint, turning circle and R min warning with a stock machine and a mod grader. Show the saved choice after restart and the unavailable entry separately.
- **Actions and defaults** `Vehicle`, `design vehicle = haul truck`, `vehicle wheelbase m = 0`, `vehicle width m = 0`, `vehicle length m = 0`, `vehicle steer deg = 0`

### Smooth a grade break

[`road.vertical`](checklist/design.toml) · [Fix design problems](../docs/GUIDE.md#fix-design-problems) · [bank_test](../mod/tests/bank_test.cpp), [grade_profile_test](../mod/tests/grade_profile_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** With Road curves on compare Auto, Vertical R and Length on a crest. Use global radius 30 m and max length 6 m, then enter fixed length zero.
- **Expect** Each setting replaces the previous override. Smoothing rounds the crest below the peak without moving points. Zero gives a sharp break. Restore Auto and global settings.
- **UI and guide capture** Frame requested and fitted length with the blue crest in Profile. At a bend check In and Out in travel order.
- **Actions and defaults** `SetGrade`, `SetGradeRadius`, `AutoGrade`, `grade radius m = 30`, `grade length m = 6`

### Taper the entrance to a yard

[`road.width`](checklist/design.toml) · [Pads and roads with Game stakes](../docs/GUIDE.md#pads-and-roads-with-game-stakes) · [mapview_test](../mod/tests/mapview_test.cpp), [road_strip_test](../mod/tests/road_strip_test.cpp)

- **Try** Give a three-leg road an 8 m whole width, then set its last leg to 5 m. Replace Varies with 6 m and undo.
- **Expect** Only the entrance narrows at first. After undo the other legs and new legs retain 8 m while the entrance returns to 5 m.
- **UI and guide capture** Show the taper and both Width to fields at the transition, including Varies and New legs. In feet, widen 20 ft ten times to 30 ft and reverse on one leg. Check after reload.
- **Actions and defaults** `SegmentWidth`, `WholeRoadWidth`

## Share

### Check coincident road points before planting

[`share.conflict`](checklist/editing.toml) · [Copy between game stakes and S&D points](../docs/GUIDE.md#copy-between-game-stakes-and-sd-points) · [stake_convert_test](../mod/tests/stake_convert_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp)

- **Try** In Game stakes Edit open File > Import on a disposable copy. Preview two S&D roads sharing an endpoint, first 2 cm apart in height and then with matching heights. Include an occupied destination. Stop before Confirm plant.
- **Expect** A difference over 1 mm blocks the entire copy. Matching heights count the shared point once. Neither preview replaces stakes.
- **UI and guide capture** Capture the conflicting point IDs and height difference, then the valid count, conversion notes and replacement colour.
- **Actions and defaults** `PlantProjectElements`

### Copy a game road into S&D

[`share.copy`](checklist/editing.toml) · [Copy between game stakes and S&D points](../docs/GUIDE.md#copy-between-game-stakes-and-sd-points) · [mapview_test](../mod/tests/mapview_test.cpp), [stake_convert_test](../mod/tests/stake_convert_test.cpp)

- **Try** In solo Game stakes > File > Import, include a named road and exclude a pad. Choose Copy to S&D, confirm, then switch to S&D points and undo.
- **Expect** Only the road is added, including its name and bank. Undo removes that copy. The wooden stakes never change.
- **UI and guide capture** Show the chosen colour, excluded pad and Confirm copy button together.
- **Actions and defaults** `CopyStakesToProject`

### Export a layout from each source

[`share.export`](checklist/editing.toml) · [Folders, export and import](../docs/GUIDE.md#folders-export-and-import) · [stakeout_test](../mod/tests/stakeout_test.cpp), [independent_test](../mod/tests/independent_test.cpp)

- **Try** Use File > Export in a full-screen map with a Game stakes road, then with a named S&D road.
- **Expect** Share receives a .dtdesign and an .sdpoints file respectively. The CAD exports match their source geometry. Both layouts remain unchanged.
- **UI and guide capture** Capture the export confirmation above the map with the source still visible. Compare File > How to share in en and zh-CN for both sources with a rebound export key. Keep folder paths private.
- **Actions and defaults** `Export`, `export design = Ctrl+E`

### Browse designs and refresh the list

[`share.files`](checklist/editing.toml) · [Folders, export and import](../docs/GUIDE.md#folders-export-and-import) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Open File > Files, then File > Import. Switch between Import folder and Share folder, use Open folder and Refresh, then reveal an older fixture with All files.
- **Expect** The folder and rows agree after each switch. Older files appear with All files. Browsing never changes the design.
- **UI and guide capture** Show the selected folder, date filter and terrain status without exposing private file names.
- **Actions and defaults** `Folder`, `ImportScan`, `ImportFolder`

### Plant several project elements

[`share.plant`](checklist/editing.toml) · [Copy between game stakes and S&D points](../docs/GUIDE.md#copy-between-game-stakes-and-sd-points) · [mapview_test](../mod/tests/mapview_test.cpp), [playtest_integration](../mod/tests/playtest_integration.cpp), [stake_convert_test](../mod/tests/stake_convert_test.cpp)

- **Try** In solo Game stakes > Edit > File > Import on a test copy, preview two separated S&D elements in distinct empty colours. Let Confirm plant expire after 30 seconds. Preview again, confirm and undo. Retry with a point too close to a retained stake. Preview replacement of an occupied colour. Raise a destination stake or use Undo before confirming with the same count. Preview a road with a 2% crown and one with Fall right on a leg, then cancel.
- **Expect** Expiry makes no change. A valid preview matches both planted groups and Undo removes both. The blocked attempt plants neither group. A changed destination requires a new preview. Confirmation alone writes nothing and adds no Undo step. Each crowned or crossfall road starts the notes with a warning that the shape will be lost and names Bake roadway to game pad.
- **UI and guide capture** Capture the two destination rows and total count, then the conflict identifying the blocked point. Show the changed-stakes warning, then the renewed preview.
- **Actions and defaults** `PlantProjectElements`

### Check a design before planting

[`share.preflight`](checklist/editing.toml) · [Folders, export and import](../docs/GUIDE.md#folders-export-and-import) · [test_dt_preflight](../tools/tests/test_dt_preflight.py)

- **Try** Run the optional dt_preflight.py on a sample .dtdesign with a known out-of-bounds point. Compare runs with and without a map extent.
- **Expect** The explicit extent reports one out-of-bounds stake. Without one, bounds remain unverified. Input files stay unchanged.
- **UI and guide capture** Capture the bounds warning and count in the report with local paths hidden. In zh-CN and en, compare the same view. Check terrain and quantity text, then contrast 添加 with 放置标桩 and their 10-second prompts. Include a single replacement with a trim difference and an invalid file with a known line number.

### Append a project to an existing layout

[`share.project`](checklist/editing.toml) · [Folders, export and import](../docs/GUIDE.md#folders-export-and-import) · [independent_test](../mod/tests/independent_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** In S&D points on the same map, use File > Import > Add for an .sdpoints file containing a named road with a custom width. Confirm and undo.
- **Expect** The imported road keeps its name and width. One Undo removes the addition without changing existing elements or game stakes.
- **UI and guide capture** Show the Add confirmation and the new Elements row beside the original layout.
- **Actions and defaults** `Import`, `import design = Ctrl+Insert`

### Copy selected game stakes or a legend colour

[`share.selection`](checklist/editing.toml) · [Copy between game stakes and S&D points](../docs/GUIDE.md#copy-between-game-stakes-and-sd-points) · [mapview_test](../mod/tests/mapview_test.cpp), [stake_convert_test](../mod/tests/stake_convert_test.cpp)

- **Try** In Game stakes > Edit open Bake > Convert to S&D and cancel. Right-click a colour and copy it. Undo in S&D points. Return and Ctrl+click two stakes on a road and three corners of a pad. Choose Bake > Copy selected stakes to S&D. Change the selection before confirming, then retry. Repeat with three pad stakes in a line.
- **Expect** The legend opens only its colour. A change cancels confirmation. Only the chosen road points and pad corners appear in S&D, in design order. Collinear corners refuse the whole copy. Undo removes one batch and leaves the stakes.
- **UI and guide capture** Show the Bake shortcuts, selection counts, single highlighted legend colour and resulting editable elements.
- **Actions and defaults** `CopyStakesToProject`

### Import game stakes from a file

[`share.stakes`](checklist/editing.toml) · [Folders, export and import](../docs/GUIDE.md#folders-export-and-import) · [mapview_test](../mod/tests/mapview_test.cpp), [stakeout_test](../mod/tests/stakeout_test.cpp)

- **Try** On a disposable Game stakes site with two colours, preview a matching .dtdesign replacing one colour. Let the ten-second prompt expire, then preview again, confirm and undo. Preview replacement of an occupied colour. Raise a destination stake or use Undo before confirming with the same count. Repeat with Ctrl+Insert.
- **Expect** Expiry changes nothing. Only the listed colour is replaced, preserving its imported grade overrides. One Undo returns the original stakes. A changed destination requires a new preview. Confirmation alone writes nothing and adds no Undo step.
- **UI and guide capture** Capture the terrain check, replacement notice and Sure? plant state before confirmation. Show the changed-stakes warning, then the renewed preview.
- **Actions and defaults** `Import`, `import design = Ctrl+Insert`

## Snap

### Check To road at a sharp corner and open ends

[`snap.corner`](checklist/design.toml) · [Independent S&D elements](../docs/GUIDE.md#independent-sd-elements) · [road_target_test](../mod/tests/road_target_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Use an unbanked 8 m wide L-shaped road with straight legs and a 2 m high corner. Try To road on a separate S&D point 1 m beyond both legs on the outside of the corner. Undo and repeat 3 m beyond both, then just past each open end.
- **Expect** The first point takes the 2 m corner height without moving sideways. The diagonal 3 m offsets are outside the 4 m radius. Neither they nor the points past open ends snap.
- **UI and guide capture** Capture the selected height and owning road at the corner, then a rejected location with the road end visible.
- **Actions and defaults** `SnapToRoad`, `road curves = on`, `road half width = 4`, `road width m = 6`

### Snap to a banked road edge

[`snap.edge`](checklist/design.toml) · [Snap to a road edge (`Ctrl+Num4`)](../docs/GUIDE.md#snap-to-a-road-edge-ctrlnum4) · [edgesnap_test](../mod/tests/edgesnap_test.cpp)

- **Try** Select a Game stakes pad stick within 30 m of another colour's banked bend. Use Snap edge and compare the outside and inside on separate attempts.
- **Expect** The new position follows the configured half width and its height includes bank. The outside is higher. Undo restores the original stick.
- **UI and guide capture** Show the selected edge, colour and resulting elevation in the slip.
- **Actions and defaults** `SnapToEdge`, `snap to edge = Ctrl+Numpad4`, `road half width = 4`

### Snap to a curve ring

[`snap.ring`](checklist/design.toml) · [Road alignments and curves](../docs/GUIDE.md#road-alignments-and-curves) · [align_test](../mod/tests/align_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select a Game stakes pad stick near another colour's bend and use Snap curve. Repeat farther than 30 m from any ring.
- **Expect** The nearby stick takes the nearest eligible ring position and elevation. The distant stick stays put.
- **UI and guide capture** Capture the filled ring and the selected stick's height after the snap.
- **Actions and defaults** `SnapToCurve`, `snap to curve = Numpad6`

### Compare To road and Road centre

[`snap.surface`](checklist/design.toml) · [Independent S&D elements](../docs/GUIDE.md#independent-sd-elements) · [road_target_test](../mod/tests/road_target_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Select an S&D point off centre inside a banked road. Use To road, undo and try Road centre. Repeat To road on the side slope.
- **Expect** To road changes only elevation at the offset. Road centre moves the point to the centreline and takes its height. The side slope has no road height snap.
- **UI and guide capture** Show the owning road tooltip and compare the selected marker against the centreline in both results.
- **Actions and defaults** `SnapToRoad`, `SnapToCentre`

## Source

### Stake out a read-only design

[`source.file`](checklist/editing.toml) · [Bringing a Civil 3D design back into Dirt Town](../docs/GUIDE.md#bringing-a-civil-3d-design-back-into-dirt-town) · [stakeout_test](../mod/tests/stakeout_test.cpp)

- **Try** In a test profile, set stakeout from to design with a known LandXML design file. Open Design file and select a point. Restore the profile afterwards.
- **Expect** Stakeout matches the known coordinates. Stick editing is unavailable and no wooden stakes appear.
- **UI and guide capture** Capture Design file highlighted beside the selection readout and the read-only state.
- **Actions and defaults** `Select`, `stakeout from = sticks`, `design file (empty)`

### Switch between layouts

[`source.switch`](checklist/editing.toml) · [Choose a design source](../docs/GUIDE.md#choose-a-design-source) · [mapview_test](../mod/tests/mapview_test.cpp), [persave_test](../mod/tests/persave_test.cpp)

- **Try** On a solo save with distinct layouts, stow Grade Sticks, finish any drafts and switch from Game stakes to S&D points. Reload, then switch back.
- **Expect** The save remembers the source. Selection and quantities clear on switch. Neither layout receives a copy of the other.
- **UI and guide capture** Compare the highlighted source on the map and survey slip before and after switching in en and zh-CN. Check Multiplayer from each source, including before the guest receives a slot. Opening S&D points must not share the project.
- **Actions and defaults** `SwitchSource`, `independent design = Ctrl+F6`

## Survey

### Stop side slopes at first ground contact

[`survey.daylight`](checklist/field.toml) · [Volumes (Ctrl+B)](../docs/GUIDE.md#volumes-ctrlb) · [volumes_test](../mod/tests/volumes_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Use a pad beside rolling ground where the projected slope would cross the terrain twice. Trace the cursor across both crossings. Compare refreshed totals with reach just past the first crossing and beyond both. Keep the other edges unchanged.
- **Expect** The slope ends at first contact. Tint and slope readings stay off beyond it. Extra reach adds no second band. A missing intervening reading leaves coverage incomplete.
- **UI and guide capture** Pair the last SLOPE reading and clear ground beyond it with the reach, coverage and refreshed totals.
- **Actions and defaults** `ToggleVolumes`, `cut slope = 2`, `fill slope = 2`, `slope reach m = 15`, `volumes = Ctrl+B`

### Capture original ground

[`survey.original`](checklist/field.toml) · [Ground survey](../docs/GUIDE.md#ground-survey) · [eg_test](../mod/tests/eg_test.cpp)

- **Try** Load a fresh test site with known bounds. Open Survey during capture and after it finishes. Reload with different spacing.
- **Expect** The completed baseline survives reload with its original spacing. A settings change alone does not replace it.
- **UI and guide capture** Pair progress with the finished coverage and date. Verify the bar leaves the readouts visible.
- **Actions and defaults** `AreaSurvey`, `area survey = Ctrl+F4`, `survey spacing = 0.5`

### Refresh earthwork totals

[`survey.quantities`](checklist/field.toml) · [Volumes (Ctrl+B)](../docs/GUIDE.md#volumes-ctrlb) · [volumes_test](../mod/tests/volumes_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp)

- **Try** Measure a road on a hillside, change a slope and open Quantities. Refresh with a short reach, then restore and refresh.
- **Expect** Stale totals are marked until refreshed. A slope cut short before contact is flagged separately from missing footprint readings.
- **UI and guide capture** Show the stale indicator, refresh control and distinct coverage warnings without truncation. Repeat in zh-CN using 工程量 > 刷新工程量 and compare the counts and slope reach.
- **Actions and defaults** `ToggleVolumes`, `volumes = Ctrl+B`, `cut slope = 2`, `fill slope = 2`, `slope reach m = 15`

### Fallback survey area

[`survey.radius`](checklist/field.toml) · [Ground survey](../docs/GUIDE.md#ground-survey) · No test linked

- **Try** Use a fixture without map bounds or design. Decrease then increase the survey half-width to its limits.
- **Expect** The fallback square stays within the 10 to 200 m half-width range. Restore the previous size.
- **UI and guide capture** Show the radius feedback at both limits with units.
- **Actions and defaults** `radius up = Ctrl+PageUp`, `radius down = Ctrl+PageDown`

### Check a grading pass

[`survey.remaining`](checklist/field.toml) · [Remaining work and grade completion](../docs/GUIDE.md#remaining-work-and-grade-completion) · [volumes_test](../mod/tests/volumes_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp)

- **Try** On an unchanged design with original and current readings, expand volume details and increase tolerance. Restore it.
- **Expect** Wider tolerance cannot reduce completion on identical samples. Missing readings do not count as finished area.
- **UI and guide capture** Pair original and remaining quantities with completion, tolerance and missing readings. Compare en and zh-CN on the same samples. Check 富余 for surplus cut and 不足 for a shortage, including m³ and yd³. At 1280 × 800 on foot in Full, select R03.2 and R03.4, close the map and lock the cursor. Capture summary and detail during a notice and after it clears. Repeat with the selection cleared. Show remaining cut and fill, completion and all three warnings through the last glyph. Keep the selected point, distance, bearing, design height and HERE visible in summary. Check the hide and return-to-summary hints with default and changed volumes keys and the map fallback when unbound. Check scrolling only with the cursor free and the slip unobstructed.
- **Actions and defaults** `ToggleVolumes`, `volumes = Ctrl+B`

### Compare whole-project earthwork

[`survey.report`](checklist/field.toml) · [Earthwork report](../docs/GUIDE.md#earthwork-report) · [mapview_test](../mod/tests/mapview_test.cpp), [volumes_test](../mod/tests/volumes_test.cpp), [slip_volumes_integration](../mod/tests/slip_volumes_integration.cpp), [test_guide_test](../mod/tests/test_guide_test.cpp)

- **Try** With a road and a pad, clear the selection and turn volumes off. Open Quantities > Earthwork report. Compare Whole project with the detailed slip at the same tolerance. With layers off, check Quantities at Fit, then pan, zoom and toggle Unfinished without grading. Compare before and after a grading pass, refresh five times, then try a survey gap and a design edit. Switch volume units and restore them.
- **Expect** Measurement starts on opening. Original and remaining cut and fill agree with the slip within rounding. Each road and pad has its own On grade % in Remaining by element. Divide on-grade footprint cells by measured footprint cells, excluding gaps and side slopes. Show a dash when no footprint is measured. Changing volume units leaves the percentages unchanged. Tonnes use the displayed density and stay unchanged when switching volume units. Check net haul direction assuming reuse. Missing readings are flagged. Original stays fixed across refreshes and excludes survey gaps after a design edit. Remaining age restarts on completion. Ground change compares fixed footprint heights with the last Remaining measurement. On unchanged terrain with the same readings, zoom, pan and layer toggles keep both counts stable. Count rises or falls beyond tolerance, exclude unavailable reads and reset the baseline on refresh.
- **UI and guide capture** Show survey coverage, measurement age, ground change and unavailable samples in Quantities, then Whole project with totals, road and pad percentages, units and density. Check an unmeasured row and a measured zero. Check the smallest map size and scroll to the last element. Repeat in zh-CN. Compare the menu entry, report title, actions, section instructions, headings and net haul direction. Keep warning punctuation with the surrounding text and preserve names, IDs, amounts and units.
- **Actions and defaults** `ToggleVolumes`, `volumes = Ctrl+B`, `volume units = auto`, `language = en`

### Stop a recapture

[`survey.retake`](checklist/field.toml) · [Ground survey](../docs/GUIDE.md#ground-survey) · [eg_test](../mod/tests/eg_test.cpp)

- **Try** With a completed disposable baseline, request a retake twice within four seconds. Stop during capture after the input guard expires.
- **Expect** The first request alone leaves the original intact. Stopping the retake preserves the previous snapshot.
- **UI and guide capture** Show the confirmation prompt, progress and restored baseline details.
- **Actions and defaults** `AreaSurvey`, `area survey = Ctrl+F4`

### Estimate fill between two road points

[`survey.section`](checklist/field.toml) · [Earthwork report](../docs/GUIDE.md#earthwork-report) · [mapview_test](../mod/tests/mapview_test.cpp), [volumes_test](../mod/tests/volumes_test.cpp)

- **Try** On a curved open road with fill beyond point 4, stop placement, select point 2 and Ctrl+click point 4. Open Quantities > Earthwork report, compare Whole project and close. Reverse the endpoints. Try a pad, points on different roads and a loop.
- **Expect** The valid pair opens Road section. Both orders include the bend and exclude work beyond the ends. Remaining fill uses finished grade. Invalid pairs cannot give a section estimate. Whole project restores site totals and Close leaves geometry and selection unchanged.
- **UI and guide capture** Capture the selected endpoints, section name and range, remaining fill in volume and tonnes, density and any missing readings. Show the invalid selection guidance.
- **Actions and defaults** `Select`, `ToggleVolumes`, `road curves = on`, `volumes = Ctrl+B`, `volume units = auto`

### Cut and fill layers

[`survey.shading`](checklist/field.toml) · [Volumes (Ctrl+B)](../docs/GUIDE.md#volumes-ctrlb) · [cutfill_test](../mod/tests/cutfill_test.cpp), [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Open Layers and toggle Cut / fill off and on. Cycle classic, smooth and bands. Change comparison ground, enable C/F lines and move the cursor from design across the slope to bare ground.
- **Expect** Cut / fill appears only in Layers and toggles the tint. The comparison changes the tint without changing measured totals. The footer stops showing design values outside the footprint and slopes.
- **UI and guide capture** Show the map toolbar with Layers open. Capture the key, bold zero line and DESIGN versus SLOPE readouts. In zh-CN compare 对比原始地面 and 对比当前地面 with 挖填等值线 enabled.

### Review earthwork while navigating the map

[`survey.window`](checklist/field.toml) · [Earthwork report](../docs/GUIDE.md#earthwork-report) · [mapview_test](../mod/tests/mapview_test.cpp)

- **Try** Open Earthwork report. Drag its title aside, pan, zoom and toggle Focus. Collapse and restore the report. With placement off, select two points on the same open road and switch to Road section. Clear the pair and close the report.
- **Expect** The report stays above the map during navigation. Moving and collapsing it leave the design and selection alone. A changed selection updates section availability and never leaves stale totals. Close dismisses only the report. Closing the map dismisses it too.
- **UI and guide capture** Show the moved window over a panned map, its collapsed title and the restored section controls. Check the window stays reachable at low resolution.
- **Actions and defaults** `Select`

## Tracking

### Track the same stakes as host and guest

[`tracking.coop`](checklist/design.toml) · [Track together in multiplayer](../docs/GUIDE.md#track-together-in-multiplayer) · [reviewed_tracking_integration](../mod/tests/reviewed_tracking_integration.cpp), [fpselect_test](../mod/tests/fpselect_test.cpp)

- **Try** Use the same build on two PCs and a disposable hosted save. Plant a banked three-stick road with Road curves on and Auto sync connected. Each player sits in a stock dozer, selects the road and presses Ctrl+T on a different stretch. Then have the host move a stake on another colour, then one on this road. Repeat with a supported modded dozer, on a pad, and with a host who has no S&D.
- **Expect** Both blades follow the same surface and each PC moves only its own machine. Editing another colour leaves tracking on. Editing this road, selecting another one, turning on Hold Grade, leaving the seat or leaving the session releases it, and it never restarts by itself. The slip never says solo only.
- **UI and guide capture** Capture paired F8s while both players track, and the S&D multiplayer tracking lines from both logs. Show the slip with TARGET, a release after a stake edit, and the note while joining. Hide identities.
- **Actions and defaults** `ToggleFollowCurves`, `blades follow curves = on`
