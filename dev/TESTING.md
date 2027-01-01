# In-game test checklist

## Release 1.5.0.0 check

Compare main with 1.4.0.1 on public 27535554. Use disposable copies. Record the exact build, edition, starting layout, controls and result. Repeat shared actions in Plugin and Standalone and check Complete integration. Keep beta evidence separate. Stop on an unexpected edit, movement, wrong target or failed release.

- [-] BAKE-FIT. Preview a bend from Road tools and the map. Check orange coverage, stake count and colour. Preview a neighbouring straight, compare both overlap lengths and cancel. Bake 1 through 4 then 4 through 7 at a bend. Check both grids, including the inward shift beside dense older stakes. Verify the points and existing pad stay fixed. Try a blocked section and inspect the marked spacing conflicts and suggested endpoints. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] BAKE-SPLIT. Preview the whole road and a two-end section. Compare proposed colours for Auto subdivide, including insufficient colours, a locked colour and a tight switchback. Cancel with the old grid intact. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAP-GROUND. Toggle Layers > Satellite over gravel and grass, adjust Ground opacity and reopen the map. Compare contours and the road against the terrain. Check that the road stays aligned as you pan and zoom. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAP-EDIT. Search Elements, switch rows, inspect a segment and confirm the list keeps its search. Move and dock Properties. Compare Profile and Bank diagram at the same station. Check View and Edit menus and right-click exit from Swept path. Assign Toggle View / Edit and try both directions and an unfinished draft. Verify radius increments in both units, Cut / fill under Layers and the absence of an autosave countdown. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] ROAD-TAPER. Widen one lane from 20 to 30 ft over 40 ft. Check the opposite edge, both taper directions, zero reset and Undo. Compare Profile, quantities and the stake preview. Recheck repeated width steps and offset entry in feet and metres. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] ROAD-WHEEL. Cycle stacked corners with Num3 and radial Select. Change each lane, grade and crossfall, then Undo. Check map snap actions. Change a ramp endpoint between preview and confirmation and verify the old ramp cannot apply. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] PAD-VIEW. Walk a pad above and below grade in Focus and Everything. Check boundary visibility, red cut and blue fill, selection and hidden elements. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAN-KEYS. Back up your bindings. Try assigning an occupied shortcut in Controls & bindings and verify the editor refuses it. With the game closed, set the same shortcut on two actions in a disposable INI copy. Load that copy, filter Duplicate shortcuts and check both rows. Clear one binding and reopen. Check the other action survives, the conflict clears and previously bound hidden actions still work. Restore your bindings. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAN-BAKE. On a solo copy plant a bend and a neighbouring straight. Check 0.5 m horizontal separation, both native grids and Hold Grade at the join. Compare a whole road and sections 1–5 then 5–6. Undo and verify only the last batch goes away. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAN-REPLACE. Revisit a road with a prior bake. Verify the replacement colour and count, Cancel, confirm with a free colour, Undo and reload. Reject locked, mixed and longer pads. Check unrelated stakes and the source survive each step. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAN-UPGRADE. Back up a 1.4.0.1 save and project together. Check a legacy road, crown, pad and controller bindings. Save a custom taper, reopen format 16, verify the original and recovery copy remain usable. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAN-TARGET. On a flat test site compare TARGET with Under blade and Selected only, an overlap, bare ground and a hidden pad. Cross one matching end and a fork. Verify manual lift, tilt, float, seat exit and Hold Grade release. Check the tracked pad marking and the excavator limiter. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAN-COOP. Owner joins a real host on the main candidate. Confirm each player sees only their own S&D points, including after rejoin. Check a plain host, Game stakes, manual and auto sync, guest permissions and refused replacement. Compare both grids and verify no existing pad is removed. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAN-INPUT. Reconnect two identical controllers in reverse order. Check independent buttons, one-action presses, Clear, restart and retained shortcuts. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).
- [-] MAN-PERF. On a warm system, preview R02 to Yellow beside Red and Blue on Flower Hill. Cancel, reopen and watch for stalls on the map with recording off. Separate reload and dump time from map frames. Compare matched passes with Satellite off and on. Check material updates after digging, map reopen, texture clearing after a site change, frame pacing and memory. Compare base dozer tracking and release against 1.4.0.1. waived: Owner tested most items and deferred remaining checks to the next beta (1.5.0.0 plus shared points).

## Release 1.4.0.1 check

Compare with 1.4.0.0 on public Dirt Town 0.2.0 (Steam 27535554). Use disposable copies. Record the build, edition, vehicle revision and bindings. Check shared paths on Plugin, Standalone and Complete. Stop on unexpected movement, failed release or a mismatched design.

- [-] MAN-BLADE. Reproduce the D575A Extra Power refusal with a tilted blade. Check arming, centre height and both tips on a flat pad and a bank. Repeat on the Titan at steep tilt and a D6XE U-blade. Verify hand lift, tilt and float each stop control without restarting. waived: Owner accepted the remaining live-test uncertainty for 1.4.0.1 only on 2026-12-28. Offline evidence only for this candidate.
- [-] MAN-VEHICLE. Reopen a save with several Workshop packs. Confirm D6XE and RMC D11 lift and tilt, stock dozer tracking and manual override. Check the Carrydozer in reverse and a deep cut. Compare the new dozer profiles on a flat pad. waived: Owner accepted the remaining live-test uncertainty for 1.4.0.1 only on 2026-12-28. Offline evidence only for this candidate.
- [-] MAN-KEY. Check the one-time 24M articulation and D6XE ripper notices. Rebind tracking to an unused key and confirm the vehicle no longer reacts. Check the stopped-script message on v41 and lift, tilt and manual release on v42. waived: Owner accepted the remaining live-test uncertainty for 1.4.0.1 only on 2026-12-28. Offline evidence only for this candidate.
- [-] MAN-POINTS. Run points.coop as host and guest. Track a private road and pad in each seat. Check the other PC sees neither layout, multiplayer project baking is unavailable and Game stakes stay unchanged. Repeat with a plain host and Auto sync off. waived: Owner accepted the remaining live-test uncertainty for 1.4.0.1 only on 2026-12-28. Offline evidence only for this candidate.
- [-] MAN-STAKES. Run tracking.coop on a road and pad. Check only the local seat moves, unrelated edits leave tracking on and a target edit, Hold Grade, seat change or disconnect releases it. Repeat with a plain host. waived: Owner accepted the remaining live-test uncertainty for 1.4.0.1 only on 2026-12-28. Offline evidence only for this candidate.
- [-] MAN-SAVES. Check a host Save As, guest rejoin and switching hosts on the same map. Confirm each player recovers their own layout, other projects stay private and the original save and solo projects remain unchanged. waived: Owner accepted the remaining live-test uncertainty for 1.4.0.1 only on 2026-12-28. Offline evidence only for this candidate.

## Release 1.4.0.0 check

Express carries the open 1.3.1.0 freeze cases below forward. Gameplay is outside the Express gate. Leave each case open until verified on the named build.

- [ ] MAN-CROWN. Compare Rough and Finished on the map and in World. Check a wide first pass and each lane, then preview a crowned bake, plant on a copy and Undo.
- [ ] MAN-RECOVERY. Reuse a deleted solo slot on a disposable save. Restart, reload, preview Recovery, add a copy and Undo. Verify the archived and neighbouring projects remain intact.
- [ ] MAN-TRACKING. Check manual release, parked grader easing and the scraper far-side note on a crossfall. Compare a steady pass at speed. Stop on unexpected motion or failed release.
- [ ] MAN-ROAD-EDIT. In Edit, check Select entire road and the stage help. Save a road, clear it and restore a copy without replacing other work.

Compare with 1.3.0.0 on public Dirt Town 0.2.0 (Steam 27535554). Use disposable copies. Record edition, build, settings and evidence privately. Check host-specific changes on Mod Loader, Standalone and Complete. See the [historical 1.3.1.0 freeze scope](RELEASE_1.3.1.md).

- [ ] MAN-ROAD-VIEW. Orbit a banked road on uneven ground from the dozer and on foot with cut and fill visible. Check both depth modes for a crash, lost edges or stray colour.
- [ ] MAP-EDIT. Pan and zoom a large selection. Edit ground, pick the same point, undo an edit and verify the geometry and selection.
- [ ] MAN-SAVE. Save and reopen a copy. Compare older symmetric widths and a new uneven leg. Check the originals are intact.
- [ ] MAN-FOCUS. Return from Alt+Tab five times while parked. Check the bound controller after each return for freezes or lost input.
- [ ] MAN-PACING. Compare the same route for two minutes with the overlay shown and two hidden. Record hitches separately from focus changes and F8 captures.
- [ ] ROAD-SIDES. Widen one side only. Check the centre, opposite edge, bank, radius step labels, quantities and bake preview. Undo and compare.
- [ ] BAKE-PREVIEW. Add a point on foot with Alt+Insert. Open the road and bank previews including Ctrl+Num6. Cancel without planting and check the help and result.
- [ ] MAP-LAYERS. Toggle Lines and check curves and grades remain. Compare adjacent vehicle markers and local vehicle entries at normal and maximum minimap zoom.
- [ ] MAN-KEYS. Compare fresh and upgraded bindings with custom conflicts. Verify Ctrl+F1 and Alt+F5 on the key card and preserve unrelated shortcuts.
- [ ] MAN-PAD-TRACK. On a copied solo site select a sloped standalone S&D pad with no road. Start tracking with Ctrl+T and compare guidance at two different heights. Check boundary loss, invalid geometry and a target change. Confirm no stale target drives the blade. Stop on unexpected motion.
- [ ] BIND-LIST. Compare the full action inventory, including map, panel and radial commands, against Controls & bindings. Search for minimap zoom in both directions. Compare the assigned controls with map help and on-foot Ctrl+End at a small window size.
- [ ] MAN-BIND-INPUT. Assign a previously menu-only command to a key, a mouse button and a button on each joystick in turn. Check conflicts, persistence after reload, reset and suppression in text fields or unavailable contexts.
- [ ] MAN-PAD-BIND. Bind contour tracking to a joystick button. On a disposable solo site check one toggle per press on a selected pad, manual override and safe release. Repeat on a road and a joined surface. Stop on unexpected motion.
- [ ] MAN-DOZER. Check stock dozer handover on and off the road, coverage timeout and manual override. Stop on unexpected motion.
- [ ] MAN-BUCKET. With a grounded stock bucket, check Alt+F5, Alt+T, Hard, Soft and Off on the same slope. Stop on release or unintended movement.
- [ ] MAN-DESIGN-VEHICLE. In Layers > Vehicle select a loaded wheeled mod vehicle, compare outline and R min and restart with the same mods. Verify the saved selection. Separately check pivoting tracks, unavailable steering data and missing-mod fallback.
- [ ] MAN-GRADE-PACKS. Follow [machine.tracking](CHECKLIST.md#arm-and-release-tracking) for both 24Ms, MG140 and both scrapers. Record game and file revisions. Check guidance on a mismatch and the front-blade MG140. Stop on unexpected motion or failed release. Check [machine.sweep](CHECKLIST.md#measure-implement-travel-automatically) for soil stops.
- [ ] MAN-MACHINE. Check camera return, K11 lift and tilt, K8 and PC900 attachment recognition and grader readouts. Compare a first and numbered delivery. An automatic tool should skip the Add vehicle hint. Interrupt calibration and confirm the previous ranges survive.
- [ ] MAN-GUEST. With a consenting host and guest on a disposable site, verify placement, refused split, interrupted move warning and edit lock. Compare both PCs before reloading.
- [ ] MAN-SYNC. Compare guest bake counts, heights and persistence after reconnect. Check sync pause, revision and group permissions on matching builds.
- [ ] MAN-UPGRADE. Check English and Simplified Chinese bake help, Undo, tooltips and units at small window sizes. Verify F8 output with and without Operations.

## 1.3 experimental checks

These live checks are open. Express omits gameplay. Keep the public and staging builds separate.

- With an unmodded public host and a guest running S&D, back up a disposable site. Stow Grade Sticks, select Game stakes in the guest's local view and disable Auto sync. Agree on a colour and place one stake. Compare position, height and count on both PCs, then reconnect and reload the host save. Check guest bake separately. If a move stops partway, check the named stake on both PCs, confirm guest editing stays off and reload before retrying. Try a guest split and confirm that it is refused with no stake changes. Preserve the original save.
- For road.lowboy compare the inner tyre and deck corners with the preview on a level 20 m bend in both directions. Follow the [driving comparison](research/lowboy.md#pending-owner-tests-roadlowboy). Record the largest error. The playtest clip demonstrates radius changes only.

For game updates and machine switching, see [loader checks and solo trials](LOADER_UPDATES.md).

For foreground controls, illustrated evidence notes and multiplayer reports, see [Agent-assisted solo playtests](PLAYTEST.md).

Tick items as you go (`[x]`). Make an F8 dump when something looks wrong and note the item number.
Before you start: Num Lock on; load a site with some grade sticks (`stakeout from = sticks` is now the default in
`<game folder>\mod_configs\survey_design.ini`).

Ticks record the build tested. An empty box includes partial results and discrepancies. Older branch notes describe
the original test plan. See Done for build `5c25db8fe242`. For current runs use the Ctrl+End key card and configured keys.
Since 0.9.1, plain Num0 in older undo steps means Ctrl+Z by default. Redo is Ctrl+Y (also Ctrl+Shift+Z in the
focused map). Ctrl+Num0 still deletes. Right-click a legend name to open its menu, then choose Lock or Unlock.
Per-save files: bend radii, banks, loops, ramps, colour locks and group owners live in
`mod_configs\survey_design\site_data\<site>\<save>_*.txt` (`~unsaved_*` for a new game before its first save;
up to 0.8.0 they were in `mods\survey_design\sites\`).

## Stock wheel loader input check

Use [machine.loader](CHECKLIST.md#separate-wheel-loader-lift-from-bucket-curl) in an approved disposable solo session with debug recording. Keep the loader parked and both grade controls off. Confirm the stock bucket, clearance and actual bindings first. Check neutral, short manual lift, release, short lower, release and isolated curl. Allow at least one second of neutral and wait for motion to settle between inputs. If approved, compare curl under native Hold and turn it off before leaving the seat. Stop for unexpected movement, lost focus, contact or a change of machine or attachment.

Filter the recorder timeline for `debug_loader`. Compare the game input readings and timing with lift and tilt angles in the paired game dumps, edge height and the continuous clip. Keep motion after release separate from sustained input. Missing samples cannot establish neutral. This check provides no automatic height control or calibration.

## Parked loader height prototype

Use `machine.loader_height` only for an approved powered test in an isolated solo game. Confirm the ordinary tracking action uses the game's Hold Grade on the stock large loader (`machine.hold_bucket`). For a separate prototype launch, set `SD_LOADER_HEIGHT_TEST=arm-only-v1` in that game process's environment only and enable debug recording. A normal launch leaves the test off.

1. Park on flat ground with the standard bucket level, empty and suspended well clear of contact. Switch off native Hold and float. Confirm neutral controls and stable readings. Select a straight, flat S&D road wide enough to cover the centre and both tips. Set the design 5 cm above the current lowest edge, accounting for any pass offset.
2. Use the tracking action (default Ctrl+T) once. Leave the controls neutral. Expect one upward correction and automatic release. Wait at least a second after release and check for coast. Stop on unexpected movement, loss of focus, contact, missing evidence or failure to release. A second tracking press while armed cancels the test.
3. After confirming direction, repeat with the target 5 cm below the new edge. On separate attempts check manual lift and curl override. Verify refusal with Hold on, partial coverage or a different tool. Check pause, target and seat changes independently. Leave tracking off.

Pair the clip with `debug_loader` and `debug_tracking_stop`. Compare `sd_lift_command` (signed S&D contribution), `sd_lift_steps` (cumulative nonzero calls) and `sd_lift_error_m` (positive requests lift) with neutral player inputs, joint response and edge height. A sampled zero can miss a short command. Confirm motion and release independently. Entry requires a gap within 12 cm and a nearly level edge. Demand is capped at 12% and ends within 12 mm of target or on a guard. These are prototype limits, not a measured accuracy claim.

## Continuous loader height prototype

Use `machine.loader_follow` in a separately approved, isolated solo test with debug recording and `SD_LOADER_HEIGHT_TEST=follow-v1` set only for that process. Ordinary launches use the game's Hold Grade. The parked flag still selects one correction. Use the stock large wheel loader and empty standard bucket. Leave native Hold and float off.

1. Choose clear, level ground and one wide, straight S&D road. Use zero crossfall and a longitudinal rise of 2% or less. Start with the whole bucket suspended near design height, including any pass offset. Leave enough clearance for the entire run. Avoid crowned or banked lanes, junctions and pads. A pad top cannot arm FOLLOW, and switching to another road or leaving the current surface ends it.
2. Park with neutral controls. Press the tracking action once. Wait for FOLLOW after the 0.2 second stationary check. Creep forward at 1 m/s or less, stop, and reverse along the same clear path. Verify upward and downward response, a neutral interval at grade and continued tracking with no second press. Steering and travel remain manual.
3. On separate attempts check manual lift, curl and pause. Expect OFF and no automatic restart. Verify full coverage and release at a shoulder on a clear fixture. Stop on unexpected movement, missing evidence or unreliable control. Use the tracking action again to disarm if needed.

The controller stops commanding inside 8 mm and starts another stroke at 15 mm. It limits lift to 12% and disengages beyond 12 cm of error, excessive tip mismatch, discontinuous coverage, stalled or wrong-way arm motion, stale steps or more than 2 m/s of horizontal cutting-edge travel. The speed limit measures the edge, so steering also contributes. These are test limits.

**Roll and crossfall.** During entry and travel the bucket tips may differ in height by at most 25 mm. The spread of the two tip and centre clearances must also stay within 25 mm. Across 2.7198 m this is about 0.92% (0.53 degrees) of bucket roll on a level road or crossfall under a level bucket. Use the millimetre limit at the boundary. Even a small steering roll can end a run.

**Speed and grade.** On a level chassis the rise rate required in m/s is travel speed times longitudinal grade as a fraction. Keep this at or below 0.02 m/s for the first test (1 m/s at 2%). The synthetic replay assumes 1.25 m/s at full lift, so 12% demand provides 0.15 m/s. At 1.5 m/s on 12% the road rises at 0.18 m/s, enough to fall behind and release even below the travel cutoff. Actual gain and chassis motion under throttle still need measurement.

Review `debug_loader` with `debug_tracking_stop`. Compare `sd_lift_mode`, `sd_edge_speed_mps`, `sd_lift_error_m`, `sd_lift_steps` and `sd_follow_guard`. Check `sd_lift_gain` (game hydraulic multiplier) and `sd_lift_dt_s` on the current call. The last successful geometry sample supplies `sd_last_plus_error_m`, `sd_last_minus_error_m` and `sd_last_roll_deg`. These may predate a rejected step and are null before the first sample.

Both prototypes report `sd_lift_armed` and the current `sd_lift_command`. During WAIT the moving mode is armed with `sd_follow_ready=false` and F8 following off. The command reads zero after cancellation even when pause prevents another hydraulic call. `sd_lift_last_applied` retains the last nonzero contribution for comparison. Use joint angles and edge travel to check actual motion.

## Startup vehicle profiles

Run `.\mod\tests\one_test.bat vehicle_catalog` to check revision changes, estimate provenance, matching presets, missing files and duplicate IDs. After `.\mod\build.bat both`, run `.\mod\tests\standalone_smoke.bat` to test startup in a disposable account. It exercises manual and Workshop packs, separate ZIP candidates, unchanged restarts, removal and preservation of an existing calibration.

For a local comparison, run `.\mod\tests\build\vehicle_catalog_test.exe "path\to\workshop-mods"` with optional extra pack roots. It scans **every** subdirectory, assumes game build `8bc760ee0dcf` and prints a private JSON report. In game the current run log selects loaded packs. Keep offline results separate from [live checks](CHECKLIST.md#check-automatic-vehicle-profiles).

## Offline vehicle suite

Run from the checkout root with Python 3.11+ and Visual Studio C++ installed.
Each command builds the probe against the current shared S&D headers. No game
launch, mod installation, subscription or DLL rebuild is involved.

| Command | Purpose |
|---|---|
| `python -I dev/vehicle_suite.py` | Scan the local Workshop and compare it with the accepted baseline. |
| `python -I dev/vehicle_suite.py --accept` | After review, rescan and save the current files and expected results as the baseline. |
| `python -I dev/vehicle_suite.py --replay` | Exercise the accepted files without reading the live Workshop. Append a full baseline ID for an older run. |
| `python -I dev/test_vehicle_suite.py` | Run regression tests using disposable definitions, independent of Steam. |

Use `--manual-root "path\to\mods"` for a directory containing manually installed pack folders; repeat it for additional roots. Each pack keeps its source, and duplicate item IDs across sources remain unresolved. For a manual-only scan, supply an empty directory with `--workshop`. Missing referenced definitions or scripts fail collection; missing reviewed attachments are reported unresolved. Replay uses only frozen files.

With multiple accounts, select one using `--workshop "path\to\workshop-mods"`
and keep a separate `--store` directory per collection. The default is
`%LOCALAPPDATA%\DirtTown-Testing\vehicle-suite`. Keep this folder private.
It holds copies of the referenced mod manifests, definitions and step scripts
as text, plus approved results and reports. Scripts are never executed.

Open `report.md` for the latest scan or `replay.md` for a frozen run. Each has
a JSON companion. The first scan inventories the collection. Once accepted,
the suite compares the new reader on frozen files with the original results,
then compares frozen and current files using the same reader. It flags both
lost and newly detected capabilities, including reviewed attachment matches.
A version or file change alone is informational. Changed results, unresolved
IDs and failed scans return nonzero. Check the exit status because a failed
collection can leave the last successful report in place.

The suite treats collected format-2 Workshop and manual item packs as loaded together. The report also compares each item with the startup catalog scanner.
It cannot confirm the actual loaded set, working edge, tool mount or lever
response. Guidance is also the fallback for non-grading items. Use the
[field cases](CHECKLIST.md#add-a-modded-vehicle-to-contour-tracking) for
in-game verification. The suite never writes a calibration profile.

## Machine Inspector

Run `.\mod\tests\run_tests.bat machine_inspector_test` and `.\mod\tests\run_tests.bat calibration_test`. The inspector test also accepts a local replay with `.\mod\tests\build\machine_inspector_test.exe <machine-name> <dump.zip>`. Use the exact name from the seated section. Optionally append a vehicle definition path (or `-` to skip it) and a player bindings path to exercise control discovery. Keep real dumps and reports out of Git.

For a recorded evidence review, run `mod\tests\build\machine_inspector_test.exe --compare <seated-name> <profile.sdcal> <pack-directory> <game-build> <dump.zip> [dump.zip ...]`. Build it first with the inspector test command above. The pack directory must contain the matching `mod.toml`, vehicle definition and referenced step script. Use only captures from the same seat and setup. The resolver verifies the pack revision and profile identity; the build is supplied by the operator and cannot be checked from `state.txt`. Attached tools are refused because their revision cannot be established from the dump. The profile is read only.

The output compares saved lever-order endpoints with observed extrema, including reversed axes. A match allows 0.25 degrees or 0.005 metres of rounding and jitter; an end not visited means the dumps do not reach an endpoint. A reading beyond that tolerance is outside the saved range. Missing readings and invalid inputs return nonzero, as does an outside-range reading. Unsaved axes are not compared; midpoint rests are estimates, not observed poses. Select relevant dumps using the capture index and keep the results private. A profile always matches the sweep dumps it was built from. To check it independently, pass only dumps taken after the save, with the tool moved by hand or by tracking.

- [ ] In solo play, open **Alt+I** in a truck without a selected design. Check that the inspector opens even when calibration has no tool to offer. An existing dump should leave the count at zero.
- [ ] In a dozer, choose **Observe**. Check that the mouse returns to the cab. Take a rest sample with **F8**, move the blade manually, then take a second sample. Wait for the count after each press. Review with **Alt+I**. Compare the live edge to the last F8 readings and confirm no profile changed.
- [ ] In a loader, export with a bucket mounted. Confirm that the two samples have separate body transforms, the bucket is listed under `tool.` and saved binding overrides stay distinct from file defaults. Detach the bucket and confirm the old session closes.
- [ ] Check **Esc**, seat exit, focus loss and map opening. Confirm the mouse returns and the next session starts empty. Verify the panel stays unavailable in multiplayer.

## Private beta B020

Use B020 Complete on a copy of a save. Confirm **BETA B020** on Ctrl+End first.

- [ ] Road section on a joined road. Join a road a few metres from the end stake of another road, with a radius large enough for the join curve to use the whole lead-in. Measure with **Ctrl+B**, select the first two points and open **Quantities > Earthwork report > Road section**. Expect totals instead of "Cannot locate both endpoints". Repeat in the opposite selection order, with the join at the road's other end and on a road joined at both ends. On an ordinary join, check that two adjoining sections add up to the section across both.
- [ ] Short-screen slip. At 1280 × 800 on foot in **Full**, select a point, close the map and lock the cursor. Check that cut and fill left, completion and every warning are readable above the point guidance without scrolling. Toggle detail with **Ctrl+Shift+B**, clear the selection and repeat. Follow the hide and summary hints. ZH-FIELD below covers both languages and changed bindings.

## Private beta B019

- [ ] Open **Quantities** on unchanged ground with all design layers off. Check **Ground change beyond tolerance** at Fit and zoomed in, pan away, then toggle **Unfinished**. Both counts should stay fixed while readings remain available. Grade a patch covering known samples, check the changed count before refreshing, then refresh and confirm it returns to zero. Test unreadable ground separately.

## Private beta B018

- [ ] [Progress by road and pad](CHECKLIST.md#compare-whole-project-earthwork). Compare two elements with different measured progress. Verify missing cells and slopes stay out of the percentage. Check a measured zero and an unmeasured footprint, change units, refresh and check the last row on a small display.

## Private beta B017

- [ ] [Report window](CHECKLIST.md#review-earthwork-while-navigating-the-map). Pan and zoom, toggle Focus, collapse and restore, then change the selected pair. Check for click-through and stale totals. At low resolution, confirm the title stays reachable and the last element can scroll into view.
- [ ] [Add to drafts](CHECKLIST.md#start-a-new-sd-element-from-add-to). Compare both new elements with Draw. Cancel and Undo, then verify direct placement on an existing road and the Game stakes colour picker.

## Release 1.2.0.0 check

Quick review against 1.1.0.0 on public Dirt Town 0.2.0 (`8bc760ee0dcf`). Use disposable copies. Record edition, build, settings and evidence privately. Reuse verified steps only where inputs still match. Repeat affected host controls on plugin, Standalone and Complete. The tractor and trailer scanner and swept path are excluded.

- [x] QTY-REPORT. Open Quantities > Earthwork report. Pan, zoom, move and collapse it without click-through. Compare two elements, a measured zero and a missing reading. Check tonnes, on-grade percentages, units and the last row at low resolution.
- [x] QTY-JOIN. Select two road points across a join whose curve consumes the entire lead-in. Check totals in both orders, at either end and both ends. Compare adjacent subtotals with their union. Clear the pair and reject a loop or different roads.
- [-] MAN-GROUND. Measure with layers off. Grade a sampled patch. Expect a positive changed count before Refresh quantities and zero after. Original stays fixed. Check unavailable samples separately. waived: Owner deferred MAN-GROUND for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0005.
- [-] MAP-TOOLS. Compare Add to and Draw for new roads and pads. Cancel and Undo. Check existing-element placement, directional box selection, IDs, move, cancel, Undo and reload. Measure snapped and ground heights and a closed curve. Check both lower corners at scale. waived: Owner deferred MAP-TOOLS for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0006.
- [-] MAN-BAKE. Reverse the long section. With one free colour expect refusal and no mutation. With two, confirm separately in Edit, inspect spacing, both grids and Hold Grade at the join. Undo once and compare both colours and source. Verify a banked single pad and near-limit refusal. Double-click Switch to Edit without planting. waived: Owner deferred MAN-BAKE for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0007.
- [-] FIELD-VIEW. Cycle Ctrl+F2 through Alignment only, Road only and Focus. Check Ctrl+Shift+Home, hidden slip, occupied keys and custom bindings. Approach overlapping labels and check the selected ID in motion. Compare quiet views with recording on and off for stutter. waived: Owner deferred FIELD-VIEW for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0008.
- [-] MAN-MP-MOVE. On matching Steam builds edit road width after autosave, Unlink after another and Undo each. Check guest restrictions and visibility of moves, heights and ramps with and without S&D. waived: Owner deferred MAN-MP-MOVE for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0009.
- [-] MAN-MP-REJOIN. Change bank and permissions during transfer. Compare MATCH, revision, guest rules and Original HOST. Reconnect in another slot on a renamed custom map. Verify manual pause, resume and restoration on leave. Check multiple guests and mixed builds. waived: Owner deferred MAN-MP-REJOIN for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0010.
- [-] MAN-TOOL. Register a parked modded setup without movement. Reload, check centre and tips, override and coverage loss. On a clear disposable site verify sweep and boom cancellation, saved response and disarm when changing attachments. waived: Owner deferred MAN-TOOL for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0011.
- [-] MAN-UPGRADE. Check clean install and upgrade from 1.1.0.0 and a private beta. Verify the loaded DLL, plain Ctrl+End headings in both layouts, migrated and custom bindings, designs, snapshot import, loader notices and rollback with matching data. waived: Owner deferred MAN-UPGRADE for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0012.
- [-] ZH-UI. On the packaged plugin, Standalone and Complete, open Settings > Units & HUD > Language (pilot). Switch to zh-CN, reopen the map and compare Full and Lite. Check a narrow map, both unit systems, visible Chinese glyphs and English fallback. Select two points on one road. Check that Properties translates the count and Selected points heading while preserving the road code. On foot, clear the selection and check the notice in both S&D points and Game stakes. Return to en with the same design, shortcuts and units. Record edition, game language and build. waived: Owner deferred ZH-UI for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0013.
- [-] ZH-FIELD. On a sloped pad compare HERE above and below design in both languages. Cancel a one-corner draft, compare original and remaining quantities and switch map layers. At 1280 × 800 on foot in Full, select R03.2 and R03.4, close the map and lock the cursor. Measure with Ctrl+B. In both languages check cut and fill left, completion and all three warnings through the last glyph during the notice and after it clears. Compare the point, distance, bearing, design height and HERE below the summary warnings with the prior Complete retest. Reuse matching summary evidence where applicable. Toggle detail with Ctrl+Shift+B and verify the warning counts. Clear the selection and repeat both views. Follow the hide and summary hints with default and changed volume bindings. Check the map hint when unbound. An unbound key or a pause menu covering the slip must not be presented as a way to scroll. Check cut and fill direction, signs, colours and guest editing restrictions. waived: Owner deferred ZH-FIELD for 1.2.0.0 only on 2026-12-22 after focused Complete testing. Follow up under DT-0014.
- [x] ZH-REVIEW. Run `python -I mod/locales.py --strict` and `python -I dev/translation_review.py --check`. Open the bilingual sheet from the candidate homepage, follow a phrase link and check the copyable correction instructions.

## Release 1.1.0.0 check

Scope frozen 2026-12-21 for public build 8bc760ee0dcf. Use disposable copies.
Record edition, build, session, result and evidence for each run. Keep beta observations
separate from packaged sign-off. Repeat shared controls in Standalone, Complete and the plugin.
Capture the starting state, the named action and its result for each case.

### Solo map and on-foot checks

- [-] VIEW-11. In both point modes select a point in View. Inspect Properties, Profile and a bake preview. Confirm edits, undo and redo are blocked. Enter Edit, change height, undo and redo. Return to View and verify no further mutation. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] SELECT-11. Select several points. Right-drag to pan without clearing. Right-click empty ground to cancel placement, then again to clear. Check point menus still win and Elements stays open on a row menu. Verify the properties text fits. Reuse a Display colour on two elements and distinguish them by code. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] PAD-11. In S&D points draw a 20 m square. Place a centre point and change its height. Confirm a diamond, four boundary circles and 400 m² in map and world. Switch to hull and back. Draw a notch, check the outline survives Max edge and confirm the bake preview warns about filling the notch. Cancel. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] ROAD-11. Draw a loop with unequal bend radii on the closing leg. Compare fitted limits with the displayed limits, step down once and check the seam. On an open road try To road just outside a sharp corner and beyond the end. Only the corner should snap. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] RADIAL-11. On foot hold R, choose a destination and split a leg. Open Road tools, change width and bend, use To ground on one point and undo. Compare Level on Road tools, then undo the whole-element change. Check cancellation leaves the road unchanged. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] LABEL-11. Crowd labels by a bend, then approach and stand still. Equal priorities should stay steady. Select a hidden point and check its yellow crosshair and ID through scenery. Check name and cut or fill text stay together. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] BAKE-11. Preview an entire road then select two ends on an open road and preview only the section. Check limits, free colours and cancel without planting. Check a full colour list cannot overwrite stakes silently. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] SITE-11. On a disposable solo layout check a level yard, a banked road and a junction. Compare Profile and overlay grades. Change a height, refresh Quantities and Unfinished, undo and refresh again. Check the original cut and fill return. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.

### Player checks

- [-] MAN-INSTALL-11. Follow each packaged README on clean copies. Check one S&D instance, map and key card, removal and restart. Test the external plugin on 4.1.7. For Complete check F10 on a fresh install, a saved opt-out and a custom menu key. Check Standalone leaves native deliveries available. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-UPGRADE-11. Back up a 1.0.0.1 site and a legacy 0.9.3.3 site. Upgrade copies, check designs, older hull pads, original ground, custom shortcuts and controller bindings. Save a drawn pad in hull mode, reload and restore its outline. Verify rollback of the entire backup. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-IMPORT-11. In File > Import copy game colours to a project. Preview planting two roads with coincident points more than 1 mm apart vertically. Confirm refusal leaves stakes intact. Check warnings, cancel and confirm a valid replacement. Undo once and compare originals. Check partial redo skips missing stakes. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-GRADE-11. Bake a selected road section to a free colour. Check game Hold Grade follows the copy and source edits warn in the same session. Compare a whole road and a notched pad. Check undo and save persistence. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-SYNC-11. Feedback follow-up only. On two PCs share a banked curve on existing Game stakes. Check the guest sees MATCH, revision and read-only geometry. Edit bank only and compare the old and new revisions. Reopen the new file, try a wrong site and differing stakes, close the snapshot and compare private settings. Capture paired F8 reports. waived: Owner approved release without two-PC verification on 2026-12-21. Multiplayer remains experimental. Follow up on player reports.
- [-] MAN-COOP-11. Feedback follow-up only. Set colour owners, check allowed and refused edits on both PCs, reconnect and check ownership and stakes. Confirm a guest without S&D can grade the baked road. Verify machine switching and Inspector stay unavailable to host and guest. waived: Owner approved release without two-PC verification on 2026-12-21. Multiplayer remains experimental. Follow up on player reports.
- [-] MAN-TRACK-11. In a solo dozer test both shoulders just inside and outside the larger of the blade allowance and one third of local road width. Compare a narrow road with a wide one. Test a brief coverage gap, manual override and pause. Verify no commands on pause or automatic rearm on resume. Check Ctrl+T, game Hold Grade, dismount and focus loss. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-SWITCH-11. Follow dev/LOADER_UPDATES.md on two parked machines. Check Alt+V, both cycle keys, Alt+Home, camera and native controls. Switching must disarm tracking. Test blocked contexts, a held controller button and history reset on reload. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-INSPECT-11. Use the Machine Inspector cases in dev/TESTING.md. Check Alt+I, two distinct F8 poses, manual controls, export, attachment changes and exit. Verify observation leaves calibration untouched. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-BUCKET-11. Check a fixed bucket and stock excavator against CAL-FIXED-1 and EXC-RETURN-1 in dev/POST_RELEASE_1.0.md. Test low tip, recovery at 22 cm, manual recovery beyond 30 cm and no unintended boom input. Compare Hard and Soft. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-KEYS-11. Check 3 button, 5 button, Off and right mouse radial presets and restore the original. Rebind a keyboard shortcut, spare button and hat. Check duplicate, clear and reconnect. Toggle Ctrl+End above the map and check focus, one action per press and native excavator controls. Verify a pinned preview takes right-click priority. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-DEBUG-11. Compare default logging with optional debug mode. Release Alt+End, wait five seconds and review the private F8 excerpt, revision, screenshots and bookmark timing. Restore the original setting. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-RELOAD-11. Save and reopen a Workshop site and check the site key and project stay paired. Check the public recipe ID where available, then test recovery on a disposable copy. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] MAN-PERF-11. Compare 1.0.0.1 and 1.1.0.0 on the same large site, camera route and settings. Record frame times and memory with map, labels and tracking active. Investigate regressions. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.

## Release 1.0.0.1 check

Hotfix for 8bc760ee0dcf. The owner deferred live checks on 20 December 2026.
Keep the [seven outstanding 1.0 retests](POST_RELEASE_1.0_RETEST.md) open separately.
Record edition, game and mod build, device, session and capture IDs when resuming.

- [-] MAN-HF-INSTALL. On clean disposable copies, test Standalone and Complete separately. Follow README.txt, copy only version.dll, launch, check automatic folders, Ctrl+M, Ctrl+End, edit and undo. Remove and relaunch. Check existing DLL guidance and Complete plugin cleanup. waived: Owner deferred live installation and removal checks for 1.0.0.1.
- [-] MAN-HF-UPGRADE. Upgrade a backed-up 1.0.0.0 site with custom shortcuts. Check designs, original ground and keyboard bindings after reload. Switch editions and restore the backup. Check the plugin separately with a compatible loader. waived: Owner deferred live upgrade and rollback checks for 1.0.0.1.
- [-] MAN-HF-BUTTONS. In each edition use Ctrl+M > Keys F1 > Controls & bindings > Joystick / controller cell. Record a spare button and a hat direction, retry a duplicate and cancel. Save, reload, clear and recheck the keyboard binding. Confirm separate devices can use the same button number. waived: Owner deferred physical controller checks for 1.0.0.1.
- [-] MAN-HF-FOCUS. In a disposable solo site check nearest stake and follow curves while parked. Check Ctrl+T and one toggle per press. Hold through focus loss and reconnect, then release. Verify no unintended tracking or radial edit. Check native input, Grade Sticks priority and Hold Grade. waived: Owner deferred in-game device and vehicle checks for 1.0.0.1.

## Release 1.0.0.0 check

Candidate scope. Add one numbered case per new behaviour. MAN items are player-only.
Run `release.bat playtest` to regenerate the [operator prompts](RELEASING.md).

Reviewed 2026-12-19 on 702dc5f, Dirt Town 25c710534b58, local loader 4.0.6.
Session 134421870026441088_54696. Times below are offsets in the 14:50:42 Bandicam recording.
These checks cover this build only. Loader 4.0.5 and the patched build still need their own evidence.

| Case | Reviewed evidence |
| --- | --- |
| MAP-1 | 04:27-04:36, empty road draft cancelled, Elements empty, play continued. Journal #79 and #84 both have zero points. |
| PAD-1 | 04:46-04:57, 0 to 90 degrees. F8 145530, 145536, 145542 and #104 show P01 level, four of four points. |
| SDE-1 | 04:10-04:20 and 10:03-10:36, empty S&D project to nine elements. P01 unnamed and P09 Baked S Road share a swatch. F8 150115 and 150141, #222 and #235. |
| SDE-7 | 06:16-06:50, R03 #3 at 9.04 m over P01 at 8.04 m. Visual comparison of profile, contours and fill at the 7 m transition. F8 145658, 145704, 145710, 145725, 145731. |
| SDE-8 | 06:30-07:17, 12 m then 7 m Auto, detach and history, steep R04 refused before a milder join. R03 heights unchanged in #129 and #157. |
| SDE-16 | 10:03-10:23, P09 height refused, first undo removes the bake, redo restores it. All 97 point records match between #222 and #235. |

Use checklist IDs below over provisional operator IDs. Place is SDE-6, baked refusal is SDE-16.
The later radial segment changed R03 #2 and added R06 #4 (ID 100). The final capture #478
has 98 points. Do not reuse that project as the 97-point baseline. The fork choices were visible but the short branch did not fit.

### Pass 2 on 2026-12-19

[Evidence review and remaining checks](archive/PASS2_2026-12-19.md) for session `134421897433020853_10468`,
`702dc5f-dirty`, loader 4.0.6. The bank reset passed on the archived patch. Leave SDE-14 open
for the ribbon comparison. Retest SNAP-1, MAN-PAUSE-1 and CAPTURE-1 on the new build.
The other ticks above belong to the earlier session only.

### Pass 3 on 2026-12-19

[Evidence review and midpoint discrepancy](archive/PASS3_2026-12-19.md) for session `134421945805081202_32832`,
`3ed2d55`, loader 4.0.6. CAPTURE-1, SDE-11 and SDE-12 passed on this build. The SNAP-1
branch fix passed. A separate issue affected the exact position of a deliberate insertion.
Retest MIDPOINT-1 on `f697e43` and leave MAN-PAUSE-1 to the player. SDE-3 still needs
the Place point and nearby distinct point checks. SDE-14 needs a clear world view.

### Pass 4 on 2026-12-19

[Evidence review](archive/PASS4_2026-12-19.md) for session `134421974194222775_41904`, `f697e43`,
loader 4.0.6. Both midpoint trials and the Game stakes export and import passed. SDE-3
still needs distinct nearby points. The clear ribbon comparison and player pause retest
remain open. The earlier ticks above and below retain their original build references.

### Packaged run on 2026-12-19

Session `134422076766852681_61816`, source `64ab824`, public `25c710534b58`, loader 4.0.6.
The installed and packaged ZIPs matched SHA-256 `9da10ed42919c5509eda6473dfb284a36b17ed41b365d6f0f9a94af5808c8dae`.
The road preview retest passed (#55 and #61), as did pad rotation (#117). #82 shows
8 m and 5 m legs, Varies and the taper. Still check extension, history and limits.
Manual path and a branch were visible. Drag, Connect, Unlink and Relink remain open.
The map's KEYS panel did not establish the Ctrl+K card's stacking order.
The 84% bank shot used Game stakes. SDE-14 needs a separate S&D ribbon.
The menu folders were present. Fresh startup, restart and custom paths remain open.

### Blue Creek Claims, Workshop solo run on 2026-12-19

Session `134422151855507028_58328`, 1.0.0.0 `c5515ab-dirty`, public `25c710534b58`,
Loader 4.0.6. Six dumps matched. The installed ZIP changed after play. Keep this
evidence separate from the packaged run above and from the later installed build.
Local evidence is under `surveys/evidence/134422151855507028_58328/`.

- CM1 partial. The first capture covered 100% of 1024 × 1008 m. Live and original
  ground readings are present from #19. The snapshot metadata has the right bounds
  and hash `4be63a24d97eb554` (recomputed from `alaska_claims4.toml`), but the source
  field is empty. RelSource recognizes /sites/ and misses /workshop/. Retest the
  source field and a Game stakes export on a Workshop map. This site is below
  the 2 km CM3 threshold.
- SDE-15 partial. #19 shows a four-stick red pad and three-stick blue road. #29
  shows an empty S&D project after Ctrl+F6. #50, #58 and #70 show nine project
  points across P01 and R02. The native sticks.toml records in all five dumps
  are byte-identical after removing the changing tick/player header. No native
  stake disappeared during the switch. Still verify the return to Game stakes,
  re-entry to S&D, controls and reload. The log shows 10 m on the native road
  and 6 m in S&D. The independent source uses the shared width setting.
- SDE-10 partial. The on-foot tracking request was refused and #70 shows tracking
  off. Repeat in both sources with immediate before/after captures.
- Offline checkout checks passed separately. The standalone suite included 1,717
  map UI checks and 20 map performance checks. The integration fixture passed
  RR4 and RR5, and all 49 Python tests passed. These do not establish live
  multiplayer, vehicle or persistence results. MAN-3 and CM5 remain open.

### Solo upgrade and retests on 2026-12-20

The private Flower Hill archive under `surveys/evidence/overnight-20261220/` has
the capture index and step reviews. These were earlier builds on public
`25c710534b58` with Loader 4.0.6. Keep the raw sessions private.

| Build and session | What the paired captures establish |
|---|---|
| 0.9.3.3 `134422179293465162_56132` #138 → a1093e4 `134422186458908694_24632` #4 and #34 | The eight wooden stakes matched in order, position and height. Blue 2 retained its 84% bank. |
| 1f52997 `134422200967386306_59668` #16 and #136 → 7f1ff5c `134422206376945424_27128` #5, #13, #17 and #28 | The earlier startup stalled. On 7f1ff5c Continue restored Saved project, both source switches worked and R01 retained its own 84% bank. |
| d35301d `134422269134568277_61380` #76, #95, #100, #153, #164 and #169 | Main-chain grading with a separate branch and branch redo worked. Connect made a T. Relink restored automatic snapping. |
| f850f94 `134422363232328821_25776` #4–84 | Detach then Undo preserved the detached project in a new pre-v5 backup. The original four backups and native stakes were unchanged. |
| f850f94 `134422370408553695_39320` #205–250 and #397–452 | The moved loop had crossing edges. Redo described four stakes when only three returned. Retest LOOP-SEAM-1 and MAN-PARTIAL-1 on the packaged build. |

See [the offline audit](research/migration_2026-12-20.md) for the tagged rollback
reader, simulated Save As, preview projects and the separate Workshop checks.
The on-foot results do not establish machine or multiplayer behavior.

### Player compatibility checks

**Vehicle calibration replay, 2026-12-20.** Run `20261220-074229.58392`
on game `25c710534b58` paired 26 captures with game dumps. Flower Hill
captures 163–183 show the WA900 carrying no attachment. Its GP bucket
was a separate machine. Seven poses gave approximately −3.95 to 89.99°
of lift and −60.02 to 54.99° of bracket curl. The declared lift minimum
is −1°. Treat the extremes as observations pending a mounted retest.
Captures 194–218 show the stock excavator carrying its bucket. Its
1.397 m edge provided guidance. Eight poses covered boom −44.78 to
64.98°, stick 35.03 to 165° and bucket −40 to 119.89°. The C++ reader
also replayed seven K11 captures from run `20261220-073401.42144`.
All captures predate the wizard.

**Flower Hill, 2026-12-20, 39cf71c-dirty.** Session 134422627974430481_51400,
captures #10, #21, #26 and #30. The stock excavator_2 carried delivered_excavator_bucket.
At #26 the 1.397 m edge had full coverage on R01 with Hard saved. The driver was
guidance only, with 761 updates and zero lift reads. The 11:54:26 Bandicam clip
shows GUIDE and manual corrections. The 11:54:44 clip shows the player scrolling
past the limiter in Roads & Banking. This session does not exercise PC900 braking.

- [-] EXC-UI. Open Settings > Tracking & Bucket Limiter. Verify Hard and Soft are visible without scrolling. Change the mode, reopen Settings and check persistence. Choose Guidance only this seat and arm the stock excavator on R01. Check GUIDE, manual correction and the inactive limiter message. Switch to PC900 and run EXC-1. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] EXC-KEYS. Seated in the stock excavator with default controls, toggle the slip (Ctrl+Home), key card (Ctrl+End), detail (Ctrl+F2), world (Ctrl+F3) and depth (Ctrl+Shift+F3). On a disposable site with an existing snapshot and empty import folder, press Ctrl+F4 and Ctrl+Insert once each. Verify no boom, curl or thumb input. Check I/K, J/L and O/U still work. Swing out and return below grade with levers released. Expect OUTSIDE then BELOW GRADE, no automatic lift, LIMIT on a downward command and READY on lifting clear. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] EXC-STOCK. In solo S&D points mode, mount the standard digging bucket on the stock excavator and select R01. Release Hold Grade, press Ctrl+T and check READY. Capture F8 while lowering slowly from high above and again at LIMIT. Compare Hard and Soft at the same speed. Check stick, curl, reversal, free lift and swing, OUTSIDE and re-entry, one tip outside, a bank, a linked pad and a raised pass. Capture F8 at each change. Verify the limiter never powers the boom from neutral. Check pause, Hold Grade, dismount and bucket removal disarm. Check the F8 driver, lowest clearance and per-axis braking counts. Compare boom, stick and curl inputs and outputs on a gentle combined cut and on a faster approach. Leave open until live verification. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] EXC-1. In the fixed-bucket PC900, arm Ctrl+T. Lower over a bank, check LIMIT near grade, ease off and check TRACKING. Lift, swing out for five seconds and return high. Expect OUTSIDE then READY with no powered descent. In Hard and Soft, verify LOW TIP, gentle upward recovery at 22 cm below and no powered descent from high return. Check lift, swing and reversals stay free. Compare stick and curl braking, including Hard with a single tip out. Capture F8 in each state. Check Ctrl+T, Hold Grade, seat changes and pause disarm. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] CAL-1. On a solo site use Ctrl+F5, confirm no Dirt Town take starts, record rest and both ends, retake a single endpoint, enter zero, reverse an axis and skip a second axis. Save and reload. Check the local profile and JSON. Test a second vehicle version and tool. No automatic control should start. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] CAL-2. Check Ctrl+F5 recognizes the fixed PC900 bucket without asking for F8. Verify the WA900 mount refreshes without creating a dump. Repeat unmounted and after a tool change. Check that F8 never mixes ranges and that changing seats, multiplayer and game Hold Grade close the panel. Verify guidance-only resets on leaving the seat. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.

**Integrated Complete preview, 2026-12-20 (live and clean startup).**
On Dirt Town `25c710534b58`, Flower Hill run `20261220-072146.49688`
showed the S&D Points map in dump 10 and the survey HUD in dump 22.
Complete DLL `e16f228d94a6` started S&D once with zero external native
plugins. Existing settings enabled F10. The site catalog had 91 rows,
including 57 from mods.

Installed ZIP `f76824ba4b9f` via `Install.cmd` into a separate copy with
only the stock game files and empty app data. Repeated the test with
the newer Steam install's Complete package (`1b4826518a12`) in another
clean copy. For each package, two `dirttown.exe --version` launches
each initialized S&D once with zero external native plugins.
The first created both default INIs with the spawner off. Enabling it
for the second registered F10 and detected 34 stock rows. This startup
check did not enter a site.

**Flower Hill reload and K11, 2026-12-20.** Run `20261220-073401.42144`
on Complete `1b4826518a12` recovered the previous six-point draft for
`flower_hill_15`. The player confirmed F10. Dirt Town recorded the K11
delivery at tick 11912 and saved 15 machines at tick 21695. Capture 55
showed 237 lift and tilt reads. The two releases after the bend changed
from 2 to 10 degrees each followed 12 tip misses. Captures 71, 76 and 79
show lift near +15 degrees and pitch near -10. These poses alone cannot
identify the cause of a release. Retest on the revised controller.

Use `python dev/scan_grade_axes.py <vehicle.toml> [dump.zip ...]` with the
matching local mod definition. Compare declared limits with observed poses.
Keep unmeasured axes open. Check one lever at a time, both ends and neutral,
with tracking off. Capture F8 before arming, while following, and on release.
Verify the attachment and its lever directions before approving support.

**Integrated Complete preview, 2026-12-20 (offline).** Built the pinned
4.0.6 source with the S&D object linked into `version.dll`. The
`mod\tests\complete_smoke.bat` host suite covered loader exports, F10 catalog
updates, mod discovery, settings migration, duplicate S&D suppression,
dependent mods and rejection of an unsupported executable. The host exercises
discovery only. It never starts gameplay. `python -I mod\tests\complete_install.py`
now checks the manual one-DLL install, safe extraction, checksum, removal
and settings preservation. Run `python -I mod\tests\standalone_install.py`
for the same checks on Standalone.

For an in-game check on the public build, use a disposable install with
no separate S&D ZIP. Confirm `starting built-in survey_design` and one
`ready: frame 1, ground yes` in `mods\modloader.log`. Open the map, then
check F10 with a second trusted plugin on fresh 4.1.7 settings. Restart
with `spawner = false` and check that only F10 is disabled. Confirm the
other plugin and Ctrl+M still work. Follow README.txt for loader cleanup and move the Complete DLL out
before switching back to veilednet's loader and the regular plugin.

**Superseded two-component bundle, 2026-12-20 (offline).** ZIP `66a309ca15b8`
contained the exact plugin ZIP `2b8b2403bed9` (S&D DLL `239f4d910e81`).
All four files from veilednet’s 4.0.6 player ZIP matched byte for byte.
`python -I mod\tests\complete_install.py` passed in a temporary folder,
including a clean installation, an existing loader, duplicate plugins,
damaged downloads, settings preservation and retry. The simulated host
passed the standard plugin checks in `mod\tests\standalone_smoke.bat`.
These are SHA-256 prefixes. No live install or gameplay is implied.

**December 20 playtest follow-up.** At 06:48:20 the slip showed no point.
At 06:48:44 it showed R04 and a tip outside the design. At 06:49:09 the
prompt asked for the full 24.28 ft blade. The standalone log recorded
seven updates, twelve tip misses and one recovery. For the K11 on a
6 m straight, the old limit left 5 cm of steering room per side. An
intermediate fix gave 75 cm on that straight. These captures predate the fix.

**Valley, 2026-12-20, cf190c9.** Session 134422575177815529_23428, R10 Timber Road.
The 7.4 m K11 blade reached 2.039 m beyond the 9.14 m road shoulder in #480.
The centre was still on the design. The previous 1.25 m allowance refused
that pose. Two later tracking attempts stopped at 50 missed steps each.
The Bandicam segments starting 10:49:55 (+13 s) and 10:50:16 (+2 s) show
the releases. Neither stop has a simultaneous pose snapshot. #494 shows
full coverage with tracking off. Replay both poses in contour_control_test.
#447 shows the four-axis excavator in guidance and #454 shows the
11-axis 770 grader in lift and tilt. Both calibration screens show unset
positions. These frames do not verify a recorded travel range.

**Flower Hill, 2026-12-20, b5d109e-dirty.** Session 134422607415407504_51812,
eight F8 dumps, #9 through #86. In the Bandicam segment starting 11:18:49,
R01 extends from the far end around +77 s. The pass dialog splits words.
At +167 s the 20.48 ft cut has 13 passes and the first target is +18.84 ft.
By +187 s Next pass has reached finished grade. All six captures from #48
onward show zero offset. The old renderer suppressed the cyan grid there.
Stock dozer #82 has 1,153 updates and zero tip misses. #86 shows manual
blade control and a tip outside after release. This run does not cover K11.

- [-] MAN-PASS-R01. Repeat in S&D points. Check the dialog wraps at spaces. Close the map with World on at passes 1, 13 and 12. Verify cyan at +18.84 ft, finished grade and +0.79 ft for the same sampled cut. Toggle each surface separately. Extend an open road near both ends using Place point and Draw, then undo and redo. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAP-HEIGHT-1. Open Keys F1. Select two points, raise both, then set both to one height in feet and metres. Undo once per edit. Lower Max undo steps to 2 and check undo and redo in both sources. Restore the previous limit. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] BANK-DEG-1. Enter 12.75 degrees on both sources. Check 0.5 degree nudges, 45 degree limit and manual zero. Reload after autosave. An old 100 percent bank must show 45 degrees. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-PAD-COPY-1. In solo open S&D points and bake a bend. Switch to Game stakes, File > Import. Check the destination before confirming. Compare a yard and a curved strip with the native grid, including the inside bend. Verify Undo, occupied colours, spacing refusal, and that the source survives. Check the baked colour in an unmodded session after autosave. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-K11-1. With the K11 Giant on a 6 m straight select the road and arm Ctrl+T. Check sustained lift and tilt at 0.25, 0.70, 1.20 and 1.55 m lateral offset on flat and 10 degree banked passes. Verify sustained tip loss past 1.55 m on level ground, manual release, road ends and a linked pad boundary. On Valley R10 at 9.14 m wide, recheck the #480 approach and the turn toward Log Yard. Capture TIP OUT and recovery within 50 steps. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.


**Standalone preview, 2026-12-20.** On public `25c710534b58`, session
`134422430539334584_33900` paired 16 Flower Hill F8 dumps with captures
#5–391. The installed `version.dll` matched the standalone `SurveyDesign.bin`
(SHA-256 `4da63942825935c54abe93e5594b93ccbf79721d59b8af76392cd7d743e3f5f3`).
`survey_design.log` reported `ready: frame 1, ground yes` and `S&D frame active`.
Capture #380 showed the S&D points map with three roads, one pad and 19 points.
The game log recorded 14 distinct Workshop mods loaded by Dirt Town. Five
autosaves targeted the same slot, which already had an older S&D project
and source choice. The map warned that the project was unlinked. All 19
points remained in `pending`. Further writes to the same slot did not link
the draft. This confirms startup and map use only. Save/reload and sustained
blade tracking remain unverified. The preview ZIP with payload `fa6e45fd`
differs from this live build. Both sets of setup scripts passed the temporary
folder checks for preserving an existing loader, installing and disabling.

The local 4.0.6 version.dll matched the [official player ZIP](https://github.com/veilednet/DirtTownModLoader/releases/tag/v4.0.6)
byte for byte (SHA-256 `a330c0da145836afef6f368674541659d4ef473e0630a3ae9de3e5ee229efadc`).
The local SDK's modloader.h matched the 4.0.1, 4.0.4, 4.0.5 and 4.0.6 tags after
normalizing line endings. Only 4.0.6 has a packaged gameplay result in this pass.

**MAN-STAGING-1 blocked at startup, 2026-12-19.** Steam installed staging3 27535554,
Dirt Town 0.2.0 `8bc760ee0dcf` (34,397,464 bytes). With the same 1.0.0.0 ZIP, Loader
4.0.6 detected one native plugin, identified the build as unsupported and skipped
native plugins. No save was opened. Private evidence in
`surveys/evidence/staging3-27535554/startup.log`, lines 1–17. The previous staging3
27489676 (`6b14b4017d86`) is a separate target.

An offline comparison of the existing checks against both executables found all
three stock dozer and six D11 instruction checks matched public and none matched
this staging build. The old staging ground, design height, rebuild and stick edit
checks also failed at their recorded locations. The controller replay passed with
simulated machines. These results do not establish live blade control.

Retest after the loader supplies frame and tick events and loads the native DLL.
Validate the new game bindings, solo session, seat, native hold, float, manual input
and blade pose before enabling a driver. Verify the stock dozer and D11 separately.
Keep Ctrl+F7 disabled until its separate site checks pass. Use MAN-6 and MAN-7 on
each newly supported pair, including both pauses, manual override and tip loss.

Use the same 1.0 ZIP throughout. Close the game before changes, back up saves, settings
and site data, and use a separate disposable project per combination. Preserve each
`mods/modloader.log` before the next launch. Record branch, Steam build, game ID, loader,
ZIP hash, session and result. If the game is unknown, the DLL fails to load, or ground
or stick bindings fail, stop before loading a site. Record the limitation and narrow the
support claim. Restore the starting branch, loader and settings after testing.

For each recognized pair, check the slip and live ground, map and world lines, edit
and undo a Game stake, equip Grade Sticks and check the mod yields. Stow them, switch
with Ctrl+F6, draw an S&D road and verify the native points stay unchanged. Save the
copy, exit and reload. Compare both sources and keep F8 evidence and logs. Record
startup, editing, persistence and tracking separately. An SDK match alone proves none of these.

**Current public target, 2026-12-20.** Steam 27535554, game ID `8bc760ee0dcf`,
signed Windows executable SHA-256
`9f02cd8c62056b51927afb3ed1f094f2ffa8d0e5589c74083d604a2231cc906c`.
The earlier staging result applies to the unmodified loader. The Complete preview
has its own port. Treat all older gameplay results above as historical evidence.
Offline checks and a version-only launch do not establish site compatibility.

- [-] MAN-LOADER-406. On public 27535554 test Complete and standalone separately. Check startup, slip, ground, map, overlay, Game stake edit and undo, Grade Sticks priority, an S&D road, native isolation and reload. Keep logs and F8 evidence for each edition. Use the game station for deliveries. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-STAGING-1. Repeat the same checks with the regular plugin when an external loader supports native plugins on 27535554. Record the loader version. Stop if the DLL, ground or stick bindings are missing. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-SEAT-1. Order two stock dozers of the same model on a disposable solo site. Start tracking in the first, switch to the other and confirm tracking releases without moving the second blade. Return the first and verify tracking stays off. Repeat MAN-6 and MAN-7 for each supported driver. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.

### Workflow checks

- [x] PICK-1. Pick the higher, later-numbered road point first. Ctrl+click the lower point. Use Level to first and check both heights against the first click. Undo. Reverse the picks and repeat, checking IDs and heights. Try both Game stakes and S&D on disposable roads.
- [x] MENU-1. On the full-screen map leave More open while joining a road and changing its approach by 5 m. Read the entire status message. Open New road and New pad, with Properties open. Check instructions, legend, scale, corner preview and an invalid placement. Hover Manual path in both sources and check its hint clears the inventory strip.
- [x] MANUAL-HINT-1. On a disposable Game stakes road, enable Manual path. Check the message distinguishes the mod route from game Hold Grade. Undo, then compare native records and bank. No vehicle is needed.
- [x] UPGRADE-1. On a disposable solo site with 0.9.3.3, draw a pad and road. Record native areas, order, positions and heights from the game dump. Reopen with the candidate, check the same data, then draw a separate S&D road. Switch both ways and reopen the save again. Compare game records and S&D project IDs, heights and last source.
- [x] SOURCE-1. In a named solo save with Game stakes and no project, switch with Ctrl+F6. Check New project before drawing and Saved project after the first edit. Record undo depth for each source. Switch back and restart on S&D. Compare the actual native records in the game dumps and the S&D point IDs in the survey snapshots.
- [x] SLIP-1. On foot, closed map and a design on known original ground, use Ctrl+B. Compare remaining cut, fill and completion on the slip to the recorded values. Press Ctrl+Shift+B for original, balance and remaining. Return to summary. Edit the design and remeasure. Check Ctrl+B hides the section.
- [x] PEN-1. Start a new two-corner pad. Hold the pointer still after the first click and check the opposite-corner prompt. Finish the rectangle. Repeat with a new road. Look for the next-point prompt, then Finish. A deliberate duplicate or genuinely too-close Game stakes click must still be refused.
- [x] BANK-LOAD-1. In Game stakes set a bend to a manual bank above 30. Reload after autosave. Compare the bank and native marks. In a separate S&D project set a bend to 84, switch both ways and reload to verify the same point and bank. Keep the pre-upgrade files.
- [-] MAN-COPY-1. Back up two disposable named sites and all companion files. Observe the first autosave before opening the map or S&D. Check the project and colour names followed. If Dirt Town reuses a slot with a project, verify the existing project and choice stay protected and the new draft remains in pending. Use the migration fixture for simulated slot changes. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-CONFLICT-1. On an isolated copy with backups, open a saved S&D project. While it is open, replace only its project file with a different valid test copy. Try one height step. Confirm the edit is cancelled, the replacement is unchanged and the site reloads that copy. Check the original backup separately. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-PARTIAL-1. On a disposable four-stake Game stakes road move one stake with the mod, pull that stake with the game tool and stow it. Undo the move, then undo the road and redo once. Verify the missing stake was skipped, only three returned and Redo identifies a partial operation. Compare F8 records at each step. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] LOOP-SEAM-1. On a four-corner Game stakes loop with 15 m automatic radius, move corner 3 so corner 4 nearly doubles back. The Flower Hill example ends at these approximate E/N pairs in order (88.53, -142.25), (99.64, -142.25), (82.54, -152.88), (88.53, -132.79). Inspect the closing edge and bend fits, undo and repeat in reverse order. Check for displaced or crossing edges and invalid fitted radii. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] TAPER-1. Set adjacent Game stakes loop legs to 11 m and 3 m at a straight post. Inspect the taper on each side. On a second road let two banked arcs meet with no straight. Check edge width and smooth bank entry in Profile, Bank Diagram and the overlay. Undo the width edit and compare. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] PATH-UNDO-1. With a connected same-colour branch and mixed widths, delete its end, undo, redo and undo again. Verify the re-planted point keeps the branch, widths and links while the trunk and other colours remain unchanged. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-WORKSHOP-1. Use a new disposable Workshop site. Check the original-ground source records the public Workshop ID and recipe without a player path. Compare the existing site key, matching terrain hash and native marks before and after changing source. Confirm a different terrain cannot silently replace the original. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [x] MIDPOINT-1. On a sloping S&D road, use New road with Snap on. Shift+click slightly off centre while Midpoint is previewed. Verify one insertion on the previewed road at the exact mean of both endpoint coordinates and heights in the survey JSON. Undo to the original IDs and count. Repeat near a second road and confirm it stays unchanged.
- [x] SHARE-1. On an empty disposable solo site, record the S&D project and check Export and Import are disabled there. In Game stakes export a two-stick road, compare the CAD files and copy the new .dtdesign from share to import. Check both lists. Raise one endpoint, let the first Plant preview expire, then confirm a new preview. Verify replacement, undo, cleanup to zero stakes and the unchanged S&D project. See Pass 4 E2–E7.
- [x] SDE-1. On foot with the map closed, press Ctrl+F6 and verify S&D points. Open Ctrl+M. Draw roads and pads until there are at least nine elements. Record codes and names for the first and ninth. Verify the ninth is independent even when swatches repeat.
- [x] CAPTURE-1. In record mode compare three short F8 taps and a held press with the corresponding ZIP times, survey snapshots and journal. Space each capture at least six seconds apart. Verify one snapshot each, source, selected point and tracking state.
- [x] SDE-2. With nine or more S&D elements, scroll on the legend to change pages without changing zoom. Right-click a later row to rename it. Search Elements by ID, partial name, road and pad. Choose a result and check the first point, active row and map position.
- [-] RAD-1. On foot, tap R to select a gold target and check the turquoise brackets. Hold R or the preset mouse button. Check the eight labels and centre at the current UI scale. Release in Select, return from Delete to Cancel, press Esc during Move and release after scrolling. Check the rebound keyboard shortcut with each preset. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] RAD-2. On a disposable four-corner loop, target the far corner and walk away. Hover Move. Check the ID, distance, grey old links and gold proposed links. Cancel, then repeat and release. Confirm only the named point moved. Repeat at the same position and check F8 undo depth. Undo once to restore the original. Repeat on an auto-linked road and an S&D road. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] RAD-3. Equip game Grade Sticks with a target selected. Try R, Mouse3 and Num4/6/8/2/5. Check F8 for grade_sticks_equipped, unchanged coordinates and undo depth. Check Road/Pad while adjusting a native stick. Stow the tool with a key held and check for delayed edits. Pull a moved stake in game and verify a missing-stake undo reports failure. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.

- [x] SDE-3. Put two S&D points on the same plan position using Shift+click in Place point. Turn placement off. Vary one height and click repeatedly. Verify both IDs cycle, the selected point alone drags and undo restores it. Hide one on the map and confirm it is skipped. Check two very close but separate points too.
- [x] SDE-4. Hide a later S&D element in the world and on the map independently. Verify an earlier element with the same swatch stays visible. Reveal the later one via Elements. Verify its world visibility stays off. Clear it, create a replacement and check for a fresh ID and visible state.
- [x] SDE-5. With eight S&D elements and curves enabled, bake a curved road. Inspect the new pad on the second legend page, hide the road and check the inside bend for a shortcut line. Undo and redo. Switch out with Ctrl+F6 with the map closed and compare the original game groups.
- [x] SDE-6. With the radial enabled in S&D on foot, press Num- to clear the destination and selection. Use Place. Page to a later road, place a point and confirm only that road changed. Clear the destination and selection, then repeat with New. Verify no wooden post appears.
- [-] MAN-FOLDERS-1. Start with only the candidate ZIP installed for Survey and Design and a fresh output folder. At the main menu, before loading a site, check for site_data, import, share, civil3d and both README.txt files (root and import). Add a test file to import, restart and check it survived. Repeat with a custom output folder. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-5. SDE migration. On a disposable copy of a named v3 project, create a ninth element. Inspect the pre-v4 backup and reload. Check IDs, shared coordinates, forks and baked faces. Check the copy again after the next autosave. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] SDE-BAKE-1. In solo play use Properties > Bake to game stakes on a road beyond the eighth element. Compare code, destination colour and actual count. Cancel and verify the S&D project and game stakes are unchanged. Repeat and confirm. Check both edges, grade grid and one-step undo in Game stakes. Try an ordinary pad, a baked strip, a joined road, eight occupied or locked colours and a spacing conflict. No existing stakes should be replaced. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] SDE-PANELS-1. Open Layers > Bank diagram on a road with Properties open. Check the default layout in windowed and full screen. Drag, fold, reopen and double-click each header to dock again. Resize the diagram, shrink the map and check that both headers remain reachable and no point moves. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] SDE-PAD-1. In S&D, put the start of one road and the end of another inside one pad. Select a pad corner and check both road codes, endpoint numbers and Auto lengths. Join one, then select a non-contact point on the second road to join it. From the pad, select each joined road and compare its length with the preview. Adjust one entrance and detach it. Verify the other stays linked. Repeat with Road curves off and with a short, steep approach. Check that Properties explains each refusal before any edit. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [x] SDE-7. On foot in S&D, draw a level rectangular pad and a 40 m open road ending just inside it. Set the road 1 m higher. With road curves on, verify overlap alone leaves the heights independent. Select the endpoint, choose Edit > More > Join pad and check the proposed profile, contours and cut/fill across the boundary.
- [x] SDE-8. On a joined road, try +5 m, Auto and Detach pad. Confirm the original heights survive detach, undo and redo. Try a very short, steep approach. A refused fit must leave the last design intact.
- [x] SDE-9. Connect another approach to the same pad using the opposite road end. Check both road codes. Hide the pad on the map and check that new joins are unavailable. Show it on the map and hide only its world overlay. The join should remain available. Check that a baked strip cannot receive a join. Switch sources and compare the pre-existing game points.
- [x] SDE-10. On foot in game stake mode, then in S&D points mode on a selected road, press Ctrl+T. Verify tracking stays off and no points change. Check the Roads & Banking setting, map tooltip and separate S&D and game hold indicators where available. Stay on foot throughout.
- [x] SDE-11. In S&D with Snap on, Shift+click a trunk point in New road on a fresh element. Check that the first click creates a draft only. Finish a long perpendicular branch and confirm the original trunk count and both anchor coordinates (SNAP-1). Before joining, change one height and verify the other stays fixed. Undo to exact coincidence. Select the endpoint and check Edit > More offers the correct pair of codes, T fork and Via options.
- [x] SDE-12. On the isolated pair, join via a neighbouring trunk point. Record the fitted length, try +5 m and Auto, then raise an anchor one step and check both heights. Undo, detach, verify independent heights and undo the edit. Try T fork on the coincident detached pair. Record refusals and check for partial edits.
- [x] SDE-13. On a demo bend hold the configured radial button. Scroll Height, Radius and Bank one notch at a time, checking the resulting values. Releasing after scrolling must add no extra step. Check centre cancel, undo and redo against the same point ID.
- [x] SDE-14. On an unlinked S&D bend, check the bank readout at 0, 84 and 100 on the bank scale (0, about 40 and 45 degrees). Verify out-of-range input cannot exceed the limit and restore the starting bank. Compare the section diagram, map and world ribbon. Set 0.5, step down once to manual zero and again to Auto or default. Undo and redo the reset. Repeat from typed zero (BANK-1).
- [x] SDE-15. In S&D compare the legacy-only Manual path, Connect, ramp, edge snap and individual width controls with their disabled or hidden states. Switch to Game stakes with the map closed and compare native counts and marks with the initial capture. Re-enter S&D and verify IDs, names and joins without editing native data.
- [x] SDE-16. Select a point on a freshly baked S&D strip and attempt one height step. Check that the read-only pad refuses the edit, the source and footprint are unchanged and the rejected edit adds no undo entry. Never clear an existing design.
- [-] MAN-6. SDE tracking. On a disposable solo site on build 8bc760ee0dcf, try the stock dozer and D11 separately. Select an S&D road joined to a pad. Stop with the whole blade inside and game hold off. Start Ctrl+T. Compare empty groups with an overlapping game road at a different height, fixed game colour and nonzero game offset. Capture F8 before, during the blend, on the pad and after Ctrl+T stops. Check enabled=1 following=1 nativeHold=0, driver=stock or script, rising updates, matching target codes and actual blade tilt and elevation settling toward the S&D target. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-7. SDE coexistence. Verify normal game Hold Grade on native stakes. With it active, Ctrl+T must leave it alone. Release game hold, start S&D, then engage game hold. Verify S&D stops, game hold works normally and releasing it never restarts S&D. Repeat S&D with manual lift, tilt, float, Esc site menu and seat change. Capture paused and resumed frames before rearming (MAN-PAUSE-1). Check lateral tip allowance (1.25 m minimum, 30% of blade width plus the excess-width adjustment, 2.25 m maximum), TIP OUT recovery before step 50, sustained tip loss above a valid native surface and immediate release on centre loss. Try game hold during TIP OUT. Check no automatic fallback or restart, no change to game selector, offset, grid, points or elevations. Save F8 before and after each transition. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-8. SDE v5 migration. On a copy of a v3 or v4 project join a road to a pad, verify the backup and reload after autosave. Check automatic and manual fits, names, original point heights and pad links. Detach the last connection and verify compatibility with the oldest applicable v3 or v4 format. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [x] KEYS-1. On foot, compare KEYS with configured bindings. On defaults Ctrl+K opens and closes the key card. Check that the old binding does not also toggle it.
- [-] MAN-KEYS-1. Retest KEYS-LAYER-1 with a physical keyboard (default Ctrl+End). In full-screen map VIEW toggle the card, middle-drag, refocus the map and toggle twice. Repeat with a window overlapping the card. Record the card staying above the map, pan working and one toggle per press. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-KEYS-2. In each edition, stand still with the map open. Choose Controls & bindings, select a Keyboard cell and hold W. Check that W appears without moving the player. Release it and cancel without saving. Start again, press Esc and check that listening stops without opening the pause menu. Try switching windows while listening. On return, verify normal movement and Esc work again and the old shortcut is unchanged. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [x] MAP-1. In the map, start a new road on an unused colour. Cancel with the displayed cancel binding. Verify no draft remains, the game is not paused and no extra stick was planted.
- [x] MAP-2. Select a demo stick and enter an exact height in the right panel. Compare the map and slip, then undo. Verify the bottom toolbar and hovering hints remain readable near the bottom edge.
- [x] MAP-3. Toggle World and HUD using the bottom toolbar, compare with their configured shortcuts, then restore both. Check one action per click.
- [x] PATH-1. In a separate approved Game stakes fixture, enable Manual path on a disposable road. Drag an interior stick past a neighbour and verify the original connections stay intact. Compare with game auto-pathing on a separate demo road.
- [x] PATH-2. With a separate same-colour branch, use Connect to join a trunk stick. Inspect the junction and confirm the unrelated legs retain their order. Test Unlink and Relink on a demo stick.
- [x] PAD-1. Choose an unused colour in NEW PAD. Preview a two-corner pad at 0 and 90 degrees. Check the clockwise orientation. Finish and compare the legend count for the colour and the site total.
- [x] ROAD-WIDTH-1. In a separate approved Game stakes fixture with a disposable road of three or more legs and a bend, set WHOLE ROAD WIDTH to 8 m in Properties. Check each leg, then extend the road and check the new leg inherits 8 m.
- [x] ROAD-WIDTH-2. Set WIDTH TO a single neighbour to 5 m. Check the other legs remain 8 m, Varies appears and the drawn edges taper at the join.
- [x] ROAD-WIDTH-3. Set the whole road to 6 m. Undo once to restore mixed widths, redo to restore 6 m. Verify the selected IDs and both adjacent widths after each action.
- [x] ROAD-WIDTH-4. Try 26 m on one leg. Verify the 25 m cap. Try 0.5 m and verify the narrow-road warning. Restore the original value.
- [x] GRADE-1. On foot, raise the radial grade break length on a short leg. Verify it stops at the usable transition length and repeated input cannot exceed it.
- [-] MAN-1. Check S&D stays off on vehicle entry. Follow MAN-6 and MAN-7. Confirm OFF PLANE appears only while tracking outside tolerance for 250 ms. Verify native hold on an unsupported machine. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-2. Compare a clean install and upgrade from 0.9.3.3 with customized bindings on copies. Verify site data, per-leg widths and settings survive save, exit and reload. Confirm recovery using the backup. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-3. Compare host and guest permissions and design state after reconnecting. Keep both perspectives. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.
- [-] MAN-4. Compare a large-site map, contours and editing against the previous release on the same machine. Record frame times and any new stalls. waived: Owner deferred this check to prioritize user reports. See dev/POST_RELEASE_1.0.md.

## Release 0.9.3.1 check

Use a copy of a save with a road bend and the packaged 0.9.3.1 build.

- [-] PK931-1. Tap Mouse3 and Mouse4 to select a stick. Clear with Ctrl+Mouse3 and Mouse5. Hold to open the menu, point to Delete, then release over Cancel. Confirm the stick remains. waived: Owner deferred remaining checks for the 0.9.3.1 GitHub release.
- [-] PK931-2. On the bend, try Height, Radius and Bank. Left-click twice and right-click once while holding the menu open. Verify one net increase and no extra step on release. Shift-release once to return to the original value. waived: Owner deferred remaining checks for the 0.9.3.1 GitHub release.
- [-] PK931-3. Choose EDIT and DRAW. Check Tab cycles snaps during drawing. Finish the road and toggle FOCUS with Tab. Verify the toolbar and legend return and VIEW still allows panning. waived: Owner deferred remaining checks for the 0.9.3.1 GitHub release.

## Release 0.9.3 check

- [-] PK93-1. Load the packaged build on a Flower Hill 3 copy. Enter 12.75% on yellow, step to 13.25%, check the 30% limit and reload. waived: Owner deferred manual checks for 0.9.3.
- [-] PK93-2. Create a crest and dip on green. Compare hold and grid with smoothing on and off, then repeat on a bend with Nearest. waived: Owner deferred manual checks for 0.9.3.

### Screenshot evidence reviewed December 16

- PK93-1 and S8. [Bank entry](https://github.com/SRP1612/dirttown-survey-design/blob/v1.0.0.1/docs/images/bank_entry.png) shows Red 5 at 12.75% with a 12.8% map label. [The map](https://github.com/SRP1612/dirttown-survey-design/blob/v1.0.0.1/docs/images/bank_limit.png) and [the slip](https://github.com/SRP1612/dirttown-survey-design/blob/v1.0.0.1/docs/images/bank_world_30.jpg) agree at 30%, with CROSS up N and a 90 cm rise at 6 m width. Still verify the Yellow half-step, limit enforcement, runoff and persistence after restart.
- PK93-2. [Grade settings](../docs/images/grade_transition.png) shows 30 m and 6 m with the radius tooltip. Hold and grid comparisons on the straight and bend remain unverified.

## Release 0.9.2 check

Use a fresh launch with the DLL from `dist/survey_design-0.9.2.zip` and a disposable save. Record the package hash,
game build, session and capture numbers. The packaged run below covers all three checks.

- [x] PK-1. Confirm the loader reports 0.9.2 on the supported build with no new errors. Open the slip and map, select a road stick and open PROFILE. Its marker selects the matching stick.
- [x] PK-2. On sloping ground preview a LEVEL rectangle at a cut corner and a LEVEL freeform pad at a fill corner. Each preview must name the right direction and agree with the planted corner within one 0.02 m step. Undo each pad in one step.
- [x] PK-3. Lock a road colour, confirm an edit is refused and the menu clearly offers Unlock. Unlock, raise an interior stick and grade a marked range in both directions. Undo between directions. Check that each undo restores the raised stick, both directions give equal final heights and the labels agree with the marked direction.

### Packaged run on 2026-12-16

Flower Hill 3, disposable copy. Game 0.2.0 build 25c710534b58, mod 0.9.2 at 1182065,
session 134419256585745354_32304. ZIP SHA-256
`59dc1b87fd4b0d75094b7588faa559d58c0dacb2877bc8140e54da7401b6a818`.
Installed DLL matched the ZIP. Local screenshots are under `surveys/playtest/pkg092/`.

- PK-1 passed. Loader reported the supported build without new errors. Slip and map visible.
  PROFILE showed R4 at #28. Clicking marker 3 selected Red 3/6 ID 3 at #32.
- PK-2 passed. LEVEL rectangle Y3 preview CUT 0.80 m, planted CUT 0.79 m.
  LEVEL freeform Y4 preview and planted FILL 4.52 m. One undo each (#99 and #110)
  removed Yellow. See local cut-* and fill-* screenshots. These are direct window captures.
- PK-3 passed. Locked Red disabled +0.1 and kept R3 at 8.02 m. Menu offered Unlock Red.
  Raised to 8.12 m (#51). R2 to R4 (+1.1%, #59, capture #63) and R4 to R2
  (-1.1%, #80) both gave 8.02 m. Each undo (#67, #84) restored 8.12 m.
  Undo #86 removed the initial raise.
- Human setup verified after Leave Site and reload (#133). Yellow opposing bends, green
  straight grade, purple rectangle and cyan freeform join the original red road and blue pad.
  See local ROUTE.md. Physical keyboard and multiplayer checks remain open.

## Recorded solo runs on 0.9.1

### Flower Hill map playtest · 2026-12-16

Tested 0.9.1 `1e5d3a0-dirty` on game `25c710534b58`, 2560 × 1440, journal `134419037145123511_42384`.
Use the [offline review command](PLAYTEST.md) with that session and the capture numbers below. These results apply to the loaded DLL.

- DD-2 passed. LAYERS stayed open through contours off and on (#65, #71, #75). Excavator advanced to Pickup and right-click restored Excavator (#81, #85).
- DD-3 passed. DRAW showed the three tools (#116). NEW ROAD (#121), NEW PAD (#145) and EDIT (#160) each showed the active label and a separate options row.
- DD-7 passed. Both the map hint and the inactive curves explanation wrapped inside their panels (#55).
- DD-1 and MW-2 remain partial. Two toolbar rows in the floating window (#55), one maximized (#60). All five menus opened. RAMP closed on an outside click (#131, #136). The window returned to its prior position and size (#175). The second run confirmed selection retention (#289, #294). Restart still pending.
- MW-5 differs from the expected result. Over RAMP, YOU still showed GROUND GRADE 7.9% (#131). On the terrain, CURSOR showed 10.6% (#136). Road grade colours still need a dedicated check. MW-6 remains partial. VIEW, NEW ROAD and EDIT labels were verified, with no drag or modifier tests.

### Flower Hill road and pad · continuation on the same DLL

The save was `flower_hill_2`. Six Red road sticks (#259) and a four-corner Blue pad (#278) remain on the site. Capture #505 confirms the final heights. No reload or persistence check.

- MS1 passed on the map. R1, R4 and R6 showed three rings and the newest stick card. Ctrl-click removed R4 then R6. After adding R4 again, clicking R2 alone cleared the others (#312-340).
- DD-5 passed. Shift-drag selected six sticks across both colours (#303). Clicking empty ground cleared them (#307). DD-6 differs from the checklist. DELETE 6 fits but shares a row with TO GROUND.
- DD-4 passed. RAMP showed R2 > R5 (#367). APPLY RAMP changed only R3 and R4 from 7.38 and 6.84 m to 8.02 and 8.18 m (#374). Undo (#385) and redo (#391) restored the exact heights. The applied status returned alongside the historical “edited since” label. This run used the button. See the later Num/ run below.
- MS4 passed using toolbar Undo. R3 and all four Blue corners rose 1 m (#406), leveled to first at 8.02 m (#420) and leveled to mean at 7.50 m (#436). One undo after each operation restored all ten marks (#412, #426, #442). The old Num0 binding was not tested.
- LL-1 passed. Blue showed the padlock and LOCKED (#462), blocked mixed-colour redo (#468), and unlocked through the stick menu (#472, #477). Redo then worked (#482) and was undone (#488). The misleading “Unlock Blue (stops edits)” label in #472 needs a live retest after rebuilding.
- MW-4 remains partial. Folding and reopening the legend retained the selection (#448, #453). Restart not tested. RR1 remains open. RAMP FROM left the pad unmarked, but the disabled controls looked active (#283, #289).

### Flower Hill solo follow-up on the same DLL

[Detailed results and reproduction steps](signoff/2026-12-16-solo.md) cover #582-1705. The loaded DLL differed
from the checkout. The final ten sticks matched #582. No reload was performed. Undo here used Ctrl+Z. Later snapshots #1793, #1805 and #1812 show R3 still selected before, during and after opening the map. They add no restart coverage.

**Demonstrated on 0.9.1**

- G2, W3O-01, W3O-02, UB-5. The loader found the required functions. PROFILE showed all three surfaces over 68.9 m, selected R4 and prompted for a road on a pad or empty selection (#600-620, #1356). Zero bank gave no advisory (#626).
- QS-1, QS-4. Refresh started measurement with volumes off (#783-787). Clear, repeated clear and immediate reselect left no stale note (#851-865).
- PC2, PC3. Tint changed at 20%, 10% and zero bank (#963-1014). The road, side slope and ground beyond showed DESIGN, SLOPE and ground alone (#1023-1033).
- DM-1, DM-4, DM-5. Red's menu listed six sticks and the expected actions (#1047). Lock disabled Select all. After unlocking, raising all six left Blue unchanged, undo restored Red and Zoom to framed it (#1079-1127).
- W2-8, LP-14, W2-1. Undo and redo grouped the eight-point Yellow road (#1194-1214) and Green rectangle (#1396-1412). Undoing Clear Yellow restored loop order (#1323-1337). Pad creation passed independently of the preview error below.
- R2-28, U5. Deleted loop and pad sticks returned to the right kind (#1290-1297, #1474-1481). Undo followed G4 from ID 12 to 13 and restored 8.74 to 8.64 m (#1468-1486).
- R3-2. Reverse invalidated Length, Grade and Bearing until a fresh preview (#1523-1560).
- RR3, RR5, W4-08. Num/ on Red R2-R5 corrected only R3 from 8.12 to 8.02 m (#1604-1610). Reverse gave identical heights (#1631-1636). The log named R2 to R5 in ascending order. Reapplication reported zero changes and left one stored stretch (#1657).
- MS8, TF-2. Empty click cleared selection (#307), drag panned and wheel zoomed (#1682-1694). Both endpoint cards fit the no-bend text (#953, #1504).

**Findings and incomplete checks**

- W2-2, R2-4. LEVEL said "on grade" before a 0.94 m cut (#1391, #1417) and a 0.96 m fill (#1452, #1462). Count and corner range appeared. Repeat after changing height mode, including Slope and Offset.
- LL-3, TF-3, RP1, RR2, RR5. Legend, CHECK DESIGN and ramp text split words (#1042, #1065, #1351, #1604). Open panels suppressed their tips (#1347, #1356). Check remaining tips, range controls and disabled states. Reverse showed applied +1.2% beside R5-R2 -1.2% (#1636). Check direction separately from heights and historical "edited since" (#1644).
- RR7, W4-09b. FROM alone refused Num/ (#1599). Still try Clear then whole-road grading. Fresh locks held 13.43 m, +47%, 8.94 m and 270 degrees (#1546-1560). Check refusal before any preview or after Back.
- W3C-01 through W3C-03. The 15.2% warning and 13.6% advisory selected and centred pairs and refreshed on undo (#647-667). Smoothness, imported gap and tight bend remain open.
- QS-2, QTY-1, QTY-2. Tolerance 3/4/3 cm was quiet with volumes off (#672-682). With volumes on, completion went 6.2/9.0/6.2%, missing stayed zero and UNFINISHED toggled (#787-806). Check refusals during measurement and repeat after digging.
- UB-1, UB-3, UB-4. Undo preserved then lowered an existing R1 (#1565-1577). A 15 m bend flagged at 20%, selected R2 and cleared at 10% (#948-988). Repeat with a hand-planted stick, 30 m radius and automatic bank.
- DM-6, DM-7, LL-4, R2-5, R1-7, W4-01. World hide/show and lock indicators worked (#1052-1093). Typed height and undo were refused. Map hide cleared selection, prevented click/box picks and retained tint (#1136-1158). Check hidden snapping, lock persistence, remaining edit paths and both history stacks.
- LP-1/2/3/5/7/8/10/15/22, PA-4. The closing leg warned at 29.2%, PROFILE returned to Y1 at 75.6 m, unmarked grading and both endpoint snaps refused (#1224-1249). Export had eight unique rows per file and closed LandXML (#1255). Swap, tidy, reopen and delete/undo worked (#1266-1297). Still check world joins, key conflicts, insertion, marked seam grading and shading, snap controls and re-import.
- HL-3 through HL-6. Journal #1364 recorded 1,613.63 ms of file I/O in a 1,639.15 ms frame with async off and standalone tests running. The operation is unknown. Trace file activity with async off/on without concurrent builds or repeated captures.

## Stake conversion checks (#45, not yet tried in game)

Use a solo copy of a save. View **Game stakes** and open **File > Import**.

- [ ] SC-1. Copy two colours, one road with a set bend radius and bank and one pad, to S&D. Confirm the wooden stakes are unchanged. In S&D points check two new elements, their names, radius and bank. One Undo removes both.
- [ ] SC-2. Copy a colour with a manual road path and a branch. Check one S&D element per chain.
- [ ] SC-3. Plant an S&D road and pad into an empty colour and an occupied colour. Check the replaced colour, road/pad mode, bend settings and the grade grid. One Ctrl+Z restores the previous stakes.
- [ ] SC-4. Try a ninth element, a locked colour, a point 0.3 m from a stake in a colour you keep, and a 257-point road. Each is refused with nothing planted.
- [ ] SC-5. Plant a forked pair of roads and a baked strip. The shared fork point is planted once and the strip is sampled. Check the notes in the log.
- [ ] SC-6. Plant a zig-zag road whose game order differs. Check its manual path on the map and how game Hold Grade links it.
- [ ] SC-7. Repeat SC-1 and SC-3 with the standalone edition.

## Remaining test runs

- **Automation.** Run standalone mod and tools tests on the candidate. Use recorded solo input and fresh dumps for repeatable map, history and preview checks. Standalone results cannot establish live passes.
- **Manual solo.** With a physical keyboard check S1 (1.5% displayed 4 cm vs expected 4.5 cm), S5 (automated Ctrl+Shift+Num9 raised bank, #878-900) and QS-3 (Shift+Ctrl+B left the summary unchanged, #815-836). Include clean install, restart, slot migration, first-person aiming, digging, other maps and dense-site timing. Vehicle measurements remain deferred.
- **Multiplayer.** Use a host and guest for ownership, guest edits and local data isolation, including AC-1 through AC-4, LP-17, PL-4, RF-3, DM-8, LL-4 and guest IO-2.

### Broader regression route

Use a copy of a save. Record the commit, game build and dump IDs. A tick on an earlier build is history.
This is a suggested run order. The historical route below is separate from the packaged smoke checks.

1. Start with the map window and status bar, drop-down toolbar, selection and first-person checks. Use FILE for import/export, LAYERS for visibility and DRAW for editing.
2. Work through open 0.8.2 checks and Waves 1-5 on the same site. Keep deferred vehicle measurements separate. Capture [guide shots](SCREENSHOTS.md#current-main-capture-order) while the scenes are set up.
3. Run the Wave 6 save and lock checks with two slots. Compare IO-1 through IO-4 with async writes off and on. Reserve host/guest checks for multiplayer.
4. Use a dense site for SP-1 through SP-3, MP-1 through MP-3 and OS-1 through OS-2. Keep timings with the hitch log.

A timed run order with shots and capture-first notes is in [signoff/0.9.0-route.md](signoff/0.9.0-route.md).

## Release 0.9.0 check (historical route candidates)

These stops preserve the original suggested order.

- Stop 1: G2, W4-04b, W1G-03
- Stop 2: DD-1, DD-2, DD-3, DD-7, MW-4, MW-5, MW-6, LL-1, LL-3
- Stop 3: MS1, MS2, DD-5, DD-6, HI1, R2-5, R2-6, R2-20, R1-7
- Stop 4: PC1, PC2, PC3, DD-4, RR1, RR2, RR3, RP1
- Stop 5: W3O-01, W3O-02, W3O-03, PA-1, PA-2, W3C-01, W3C-02, QTY-1, QTY-2
- Stop 6: W2G-1, W2G-2, W2G-4, R2-14, R1-6, SE1, SE6, S1, S8
- Stop 7 (disposable save): LP-1, LP-3, LP-6, LP-14, S13, S15, PL-1, PL-2, PL-3, PL-5, IO-1, U3
- Stop 8 (needs two players): AC-1, AC-2, AC-3, AC-4 (guest radius / bank), LP-17, PL-4, R1-4, R3-3, U10, IO-2 (guest part)

## First-person controls

- [ ] W2G-1 (not yet tried in game): Tap select target (Mouse4); hold and release over each radial sector or centre to cancel. Shift lowers radius/bank. Radius/bank edits are not on the undo stack (keys and radial alike): Num0 must not undo them.
- [ ] W2G-2 (not yet tried in game): Verify suppression with the map open or ImGui owning the mouse. Vehicle detection is unavailable; vehicle conflicts remain unverified.
- [ ] W2G-3 (not yet tried in game): Rebind select target, clear target and cycle target; check walking and vehicle conflicts. Wheel height editing is omitted because vehicle suppression cannot be verified.
- [ ] W2G-4 (not yet tried in game): Cycle overlapping targets; check highlight, selected colour, ID, height and bend radius/bank. Verify nearest stake remains separate.

## Release 0.8.1 check (historical GitHub release)
Build (`mod\build.bat`), package (`package.bat`), then test with `dist\survey_design-0.8.1.zip`. Start from a game
folder that has 0.8.0 installed as a folder, with some original ground and bend radii / banks in a save (for DZ1-DZ3).
- [x] R0. `modloader.log` has `survey_design: survey_design 0.8.1 on game build 25c710534b58` (startup line).
- [x] R1. After DZ1: the slip, map (Ctrl+M), world overlay (Ctrl+O) and volumes (Ctrl+B) work as in 0.8.0.
- [x] R2. (2026-12-14, zip from main ce9cfe8: tar -tf of both zips matches) The zip holds only `mods\survey_design\` (mod.toml, survey_design.dll, README.txt, docs\GUIDE.pdf,
      KEYS.txt, CHANGELOG.txt, LICENSE.txt); the tools zip holds `tools\` and LICENSE.
Gate: DZ1, DZ2, DZ3, DZ4, DZ5, DZ6, DZ7

Everything else can ship as before. Can't run one? Waive it: `- [-] DZ5. ... waived: <why>`.

## 0.8.2 feature checks: game-PC session, in this order (#6 #7 #10 #11 #12; built with MSVC)
From branch `features-0.9` (PR #13, merged into main 2026-12-14 after 0.8.1 went out as a GitHub-only release). Five
features written on the code-only PC, reviewed and built with MSVC on the game PC (unit tests pass). Work down the
sections below in order: build and tests, the machines (sizes done from the game's files; circle and grade tests
deferred), then the features. Send back the SE0 choice and an
F8 dump for anything that looks wrong (note the item id).

Settings are in `<game folder>\mod_configs\survey_design.ini`; the mod reads changes within about a second.
New settings on this branch (all in mod/mod.toml): `undo steps` (50), `design vehicle` (haul truck),
`vehicle wheelbase m`, `vehicle width m`, `vehicle length m`, `vehicle steer deg` (0 = the preset's), `grade ok
percent` (10), `grade max percent` (15). New key: `snap to edge` (Ctrl+Num4). Num/ (`grade road`) and Num0
(`undo edit`) change what they do; the map gets a RAMP group and SHOW > Vehicle / Grades.

## 0.8.2 step 1: build and unit tests
- [x] FB1. (build part done 2026-12-14 on the game PC: MSVC /W3 clean, no warnings; `install` NOT done, so the
      game keeps 0.8.1 for its release check) `mod\build.bat` (MSVC) builds with no errors or new warnings: the first MSVC build of ramp.h, edgesnap.h,
      cutfill.h, turn.h, undo.h and the mapview.h `(long long)(x)` fix. Then `mod\build.bat install` with the game
      closed.
- [x] FB2. (2026-12-14, game PC, MSVC, after the review fixes) `mod\tests\run_tests.bat` passes: every `== <name>_test` line, new ones included (ramp_test,
      edgesnap_test, cutfill_test, turn_test, undo_test), then the mapview test.
- [x] FB3. Start the game, load Flower Hill: `modloader.log` has the `survey_design ... on game build` startup line
      and no new errors; the slip (Ctrl+U), key card (Num.) and map (Ctrl+M) open as before.

## 0.8.2 step 2: the machines and grades (#12) - sizes done from the game's files; the rest DEFERRED
- [x] VM1. **Sizes.** Done 2026-12-14 without a tape: the game's own spec files (`machines/<class>.toml` in
      data.pack, read with the loader's `tools/dt_files.py`) give axle positions, track, tyres, steer lock, hinge
      positions and collision boxes. Checked against an F8 dump in the hauler (its two bodies 4.27 m apart, the
      spec's hinge points 4.275 m). Now the `kPreset` rows in `mod/src/turn.h`; working in
      `dev/research/machine_specs_2026-12-14.md`.

| Preset | Game class | Length m | Width m | Wheelbase m | Steer deg | Kind |
|---|---|---|---|---|---|---|
| haul truck | `hauler` | 8.0 | 2.86 (tyres 2.78) | 4.35 (1.325 ahead of the hinge, 3.025 behind) | 45 (hinge) | articulated |
| dump truck | `hooklift` | 8.26 | 2.49 | 5.085 (to the tandem's middle) | 35 | rigid |
| loader | `large_loader` | 8.5 with the bucket carried | 3.02 (bucket) | 3.52 (hinge in the middle) | 40 (hinge) | articulated |
| excavator | `excavator` | 4.7 (tracks) | 3.48 | - | turns on the spot | tracks |
| pickup | `truck` | 5.6 | 2.0 | 3.327 | 35 | rigid |
| dozer | `dozer` | 5.6 (blade to rear) | 4.08 (blade; tracks 3.0) | - | turns on the spot | tracks |

- [ ] VM2. **DEFERRED (2026-12-14, user):** drive a full-lock circle to check the spec-derived turning circles
      (tyre slip could make the real one a little wider). When picked up: flat ground, full lock, a stick at the
      outer front tyre, drive until the slip's HEADING has turned 180 degrees, a second stick at the same tyre; the
      distance is D. Compare with the map's `turns in` for the haul truck and dump truck.
- [ ] VM3. **DEFERRED:** only needed if VM2 disagrees by more than about 0.5 m: work the steer angle back from D
      (rigid: `Ra = sqrt((D/2)^2 - L^2) - W/2`, steer `= atan(L / Ra)`) and set it in `kPreset`.
- [ ] VM4. **DEFERRED (2026-12-14, user): grades.** The spec files give power and rimpull, not a climbable
      slope. When picked up: the steepest slope a loaded / empty haul truck climbs and comes down under control,
      measured with two sticks; the loaded climb sets `grade ok percent`, the steepest it manages at all sets
      `grade max percent`. Until then 10 / 15 % stay first guesses (mod.toml defaults, turn.h fallbacks, GUIDE).

## 0.8.2 step 3: design vehicle and grades on the map (#12)
Uses the presets as built (the game's machine sizes).
- [x] VM5. **Scale bar.** Zoom in and out: the bar under the map always shows a round length (1, 2, 5, 10, 20, 50
      ... m) and is never longer than about 160 px. It agrees with the tape (two sticks a known distance apart).
- [x] VM6. **Vehicle** (SHOW row): a blue footprint (axles, a front arrow) and a dashed circle follow the cursor,
      labelled e.g. "haul truck 8.0 x 2.9 m, R min 7.0" and "turns in 14.6 m". Near a road it lines up with the
      road (curves too). Off the map it sits on you, facing your way. The line under the map describes it.
- [x] VM7. **Pin and turn.** Right-click pins it (label says "(pinned)"); the mouse moves freely; right-click again
      lets it go. Ctrl+wheel turns it 15 degrees a notch and does not zoom; the wheel alone still zooms. A
      right-drag still pans and does not pin. In EDIT a right-click still adds a stick (no pin).
- [x] VM7a. **Back to the road.** Ctrl+wheel the vehicle round: the line under the map adds "Ctrl+right-click
      follows the road again". Ctrl+right-click: it lines up with the nearest road again and the note goes. Pinned
      and turned: Ctrl+right-click lines it up but it stays where it is pinned. Pin, then right-click to let it go:
      it still follows the roads (pinning no longer freezes its heading).
- [x] VM7b. **Pin in EDIT.** EDIT and VEHICLE on: Shift+right-click pins it (no new stick), again lets it go, also
      with the cursor on a stick. Ctrl+wheel and Ctrl+right-click turn / line it up, no stick changes. A plain
      right-click still adds a stick. The EDIT line under the map names Shift+right-click.
- [x] VM8. **Settings.** `design vehicle` = loader / excavator / 2 / dump: the label and sizes change within a
      second. `vehicle length m = 12`: the footprint gets longer; back to 0: the preset's size again. Excavator and
      `dozer` (6): "turns on the spot", no axles, two track lines; the dozer is 4.1 m wide (its blade).
- [x] VM8a. **Vehicle button.** The button beside VEHICLE says e.g. HAUL TRUCK >. Click: DUMP TRUCK, LOADER ...
      DOZER, then back to HAUL TRUCK; right-click goes back one. The footprint, labels, red bend rings and the stick
      card change at once, a toast names it, and `design vehicle` in mod_configs\survey_design.ini now holds it (kept
      after a restart). Edit the ini to another preset: the map follows within a second. With `vehicle length m = 12`
      every preset picked is 12 m long.
- [defer] VM9. **Too-tight bends.** A road bend with curve radius 6 (Ctrl+Num2) and the haul truck: a red ring and
      "R 6.0 < 7.0 min" on the map; the stick card has VEHICLE "R 6.0 under the haul truck's 7.0: too tight" (red).
      In the world (Ctrl+O, the road focused) the bend's label is red with "< R min 7.0". Radius 15: no flag; the
      card says "widen 0.2 m for the haul truck" (its hinge sits forward, so the rear still cuts in).
      `design vehicle = loader`: no widening (hinge in the middle).
- [defer] VM10. **Grades** (SHOW row): road and pad legs get a green / amber / red band under the line and their grade
      ("+6.0%") when long enough on screen. Raise a stick (Num8) until a leg passes 10 %: amber; past 15 %: red.
      The stick card's TO PREV / TO NEXT rows say RISKY / TOO STEEP in that colour.
- [defer] VM11. **World labels** (Ctrl+O): a leg's "20.0 m +6.0%" label stays white up to `grade ok percent`, then
      amber with "RISKY", red with "TOO STEEP" over `grade max percent`. Changing either setting moves the bands
      within a second (map and world).

## 0.8.2 step 4: snap to a road edge (#10, Ctrl+Num4)
Setup: a road with a bend (`road curves = on`), a straight 2-stick road in another colour, and a pad in a third
colour beside them. The snap uses `road half width` (default 4 m: the half width the cut / fill tint, volumes and
the slip's HERE use). The banked ribbon, the map's banked edges and the bake use `road width m` / 2 (default 3 m).
- [just pick one and we'll work it out over time ] SE0. **Decide the snap width.** Bank a bend (Ctrl+Num9 a few times) and snap a pad stick to it
      (SE1): it lands 4 m out, the drawn ribbon edge is 3 m out. With the haul truck's width (2.86 m) and the
      offtracking the stick card gives on your tightest bend, choose: (a) keep `road half width` (the road as cut /
      filled and measured), (b) `road width m` / 2 (the road as drawn and baked), or (c) make one setting drive
      both. Write the choice here: ______ ; the code PC changes `edgesnap::Nearest(..., g_roadHalf, ...)` in
      survey_design.cpp to match (and the GUIDE). Test SE1-SE7 with the build you have; the distances below say
      4 m (the current code).
- [x] SE1. Select a pad stick near the straight road, **Ctrl+Num4**: the stick jumps onto the road's nearer edge,
      4 m from its centreline, and takes the road's height there (the game's ghost lines redraw). The note says which
      edge (left / right, going from the road's first stick to its last), the distance and the height.
- [x] SE2. **Num0** puts the stick back (one undo step, place and height).
- [x] SE3. A pad stick outside the curved road's bend: it lands on the outside edge of the curve (the dashed curve
      4 m out), not on the corner of the straight legs. Inside the bend: on the inside edge.
- [x] SE4. Bank the bend (Ctrl+Num9 a few times): snap a stick to the outside edge mid-curve. Its height is above
      the curve's centre (slip HERE / map readout at the stick agree); on the inside edge it is below.
- [x] SE5. Select a road's first or last stick, Ctrl+Num4: it moves onto the other road's edge. An inner stick of a
      road is refused with a note. A stick past the end of the other road lands on the edge's end (beside its end
      stick).
- [ ] SE6. No other road within 30 m: a note says so; nothing moves. Plain **Num4** (`move stake here`) still works
      and does not fire with Ctrl held.
- [x] SE7. The Num. key card lists `snap to edge` with Ctrl+Num4.

## 0.8.2 step 5: ramp part of a road (#6, map `Ramp v` menu, Ctrl+Shift+click, Num/)
Use a road of 6 or more sticks at different heights (e.g. Green), `stakeout from = sticks`.
- [ ] RR1. The map toolbar has a `Ramp v` menu after `Draw v`: Ramp from, Ramp to, Clear. With a pad stick (or nothing)
      selected, Ramp from / to are greyed out. Turning EDIT on and off keeps the Ramp menu in its place.
- [ ] RR2. Select G2, press **Ramp from**: the button reads `From G2`, the stick gets an orange square and FROM.
      Select G5, press **Ramp to**: `To G5`, TO at G5, an orange band along the road from G2 to G5. The line under
      the map says `RAMP G2 to G5: Num/ grades the sticks between`.
- [x] RR3. Press **Num/** (`grade road`): only the sticks between G2 and G5 change, on an even slope from G2's
      height to G5's (check the marks on the slip or the map card; each is on a 0.02 m step). G2, G5 and every other
      stick keep their heights. The message names the range: `Green road G2 to G5 ramped ... : n stick(s) changed`.
- [x] RR4. **Num0** once puts every stick of that ramp back (one undo step). 2026-12-14, 0.9.0 `cd83749`,
      playtest journal `134417866024206957_22988` entries 48 and 51: Red R1 to R4 ramp (2 sticks), one undo restored
      both, verified by reading the heights back.
- [x] RR5. Mark them the other way round (FROM at G5, TO at G2): Num/ gives the same heights as RR3.
- [ ] RR6. (Once a ramp stretch exists, the first Ctrl+Shift+click pre-fills FROM with the last TO, so that click is
      TO; start from Clear.) **Ctrl+Shift+click** a stick: it becomes FROM; Ctrl+Shift+click another: TO; a third starts again from
      FROM. A plain click only selects (plain **Ctrl+click** adds to the selection since wave 1: MS1). Ctrl+Shift+click two sticks next to each other, Num/: "Ramp: no sticks between
      from and to", nothing changes.
- [ ] RR7. Only FROM marked, Num/: "mark the end too", nothing changes. **Clear**: the marks go; Num/ ramps the
      whole road first to last (as before).
- [ ] RR8. With a range marked, select a stick of another colour (map click, or Ctrl+Up / Ctrl+Down): the marks go.
      Delete a marked stick (EDIT, middle-click): that end's mark goes.
- [ ] RR9. Load another save (or the same one again): the marks are gone. Close and reopen the map: the marks stay.
- [ ] RR10. On a road with a bend: the heights follow distance along the road (round the bend), not the straight
      line from FROM to TO.

## 0.8.2 step 6: banked curves in cut / fill colours (#11)
Replaces the grey -> orange bank ribbon (same ribbon, new colours). A road with a banked bend (Ctrl+Num9), part
dug, part not.
- [x] BC1. **World (Ctrl+O).** The bank ribbon (edges, cross-bars, faint fill) is no longer grey / orange. Where the
      ground is above the bank surface it is red, below it blue, within 3 cm green. Deeper cut or fill = darker red
      or blue; past 30 cm it stops getting darker. Compare the shades with the game's own grade grid (G) on the
      same spot and note any that read wrong (the RGB values are guesses).
- [x] BC2. Each bar has two halves: a bar can be red on the high side and blue on the low side. The labels
      (`level`, `full bank`, `bank 6%  R 25  high side ->`) keep their orange colour.
- [x] BC3. Dig or fill under the ribbon with a machine: the colour follows within about a quarter second. With
      `blades follow curves` on (Num+) and the game's Hold grade on, grade through the bend until the slip says ON
      GRADE: the ribbon there goes green.
- [x] BC4. **Map (Ctrl+M), Curves on.** The banked road edges use the same colours (on an ink rim) and match the
      world ribbon at the same spot. With Cut / fill **vs original**, the edges measure against the original ground
      like the tint. Where the map has not read the ground yet the edges are grey. The Curves tooltip says so.
- [x] BC5. No frame-rate drop with a long road of several banked bends in view (world and map). The log shows no
      new errors.
- [x] BC6. Off the edge of the map (no ground) the ribbon is grey, not green.

## 0.8.2 step 7: undo, `undo steps` setting (#7)
Undo stack in `mod/src/undo.h` (unit test `undo_test`). Find the practical limits; note the time and stick counts.
- [ ] U1. **Default cap.** `undo steps` absent / 50. Make 55 single edits (Num8 nudges on one stick, or 55 moves on
      the map). Num0 55 times: 50 undo ("Undone: 1 stick(s) back"), then "Nothing to undo"; the stick ends at its
      height after edit 5, not its first height.
- [ ] U2. **Setting.** `undo steps = 3`: make 5 edits, undo works 3 times. `= 0` and `= -4` act as 1; `= 9999` as
      500; `= abc` as 50. Lowering it with steps held drops the oldest at once (within 1 s).
- [ ] U3. **Big steps.** CLEAR ALL on a site with many sticks (e.g. 8 colours, several hundred sticks), then one
      Num0: all planted back, colours keep pad / road mode, no hitch longer than ~1 s. Same for an import of a full
      design, and MOVE ALL. With `undo steps = 500` and 20+ such big steps held, note any memory / frame time change
      (F8 dump).
- [ ] U4. **Refused plant.** Delete a stick (Ctrl+Num0), plant a stick by hand within 0.5 m of where it was, Num0:
      "... 1 the game refused ... press undo again"; nothing else lost. Move the hand stick away, Num0: back.
- [x] U5. **Re-planted id followed.** Nudge a stick's height (Num8), delete it (Ctrl+Num0), Ctrl+Z (back, new id),
      Ctrl+Z again: the re-planted stick's height goes back to before the nudge (not "no longer there").
- [ ] U6. **Across a save.** Make 3 edits, save (same slot): Num0 still undoes them. Save-as (a new slot): still
      undoes them (same sticks).
- [ ] U7. **Another save.** Make edits, load ANOTHER save of the same site (and also: back to the menu, reload the
      same save): Num0 says "Nothing to undo" and no stick in the new save moves. Log: `site: a new load ...` or
      `undo: another save opened, undo steps cleared`.
- [ ] U8. **Game's own edits between.** Make a mod edit, then plant / pull sticks with the game's own stick tool,
      then Num0: the mod's stick goes back by id; a stick the game pulled meanwhile reads "no longer there".
- [ ] U9. **Not live.** Only when the game's sticks are lost for a moment (the log's "sticks: the game's 8 areas"
      line appears again mid-site): Num0 then says "Undo: needs live sticks (the step is kept)" and a later Num0
      undoes it. Hard to provoke; tick if never seen wrong.
- [ ] U10. **Multiplayer guest.** In the guest's local Game stakes view, change a bend radius and use Undo.
      Check that only the guest's radius changes back. The host's own Undo history must stay intact.

## 0.8.2 step 7b: no stake selected (new; built + unit-tested, not yet tried)
New key `clear selection` (Num-). Any site with sticks of 2+ colours, `stakeout from = sticks`.
- [x] NS1. Load a save: nothing is selected. The slip's STAKEOUT reads STAKE `none`, with no arrow / distance and
      no DESIGN row; E / N / ELEV / HEADING and HERE (on a pad or road) still show.
- [x] NS2. In Focus (Ctrl+I), select a stick with two colours visible. Only its colour shows posts and dots.
      Press Num- to clear selection. All colours show faint lines only, with no posts, dots, rings or labels.
      The map highlights no stick. Cycle to Everything and check that posts and dots return for both colours.
- [x] NS3. Num9 selects the first stick, Num1 the first stick of the first colour, Num3 the nearest. Num- then
      clears it again ("No stake selected"); the key card lists `clear selection`.
- [x] NS4. With none selected, each of Num8, Num2, Num5, Num4, Num6, Num*, Num/, Ctrl+Num4, Ctrl+Num8 / 2,
      Ctrl+Num9 / 3, Ctrl+Num5, Ctrl+Num6, Ctrl+Num0 says "Select a stake first ..." and no stick changes (watch
      stick 1 of the first colour). Num0 still undoes the last edit.
- [x] NS5. Map, EDIT off: a click on empty map clears the selection; a click on a stick selects it; a drag still
      pans and keeps it; Ctrl+click / Shift+click on empty map, a click on the legend or the bank diagram keep it.
- [x] NS6. Map, EDIT on: a click on empty map does nothing (MOVE ALL still drags the design). Right-click with
      nothing selected and ADD TO "as selected": "pick a colour ..." note, nothing added. Num- works in EDIT too.
- [x] NS7. Typing a height (Num5 on a selected stick): Num- still deletes a digit and does not clear the selection.
- [x] NS8. **Focus detail** (Ctrl+I until the slip's WORLD says focus), with several colours on the site: the
      selected colour has all its labels; every other colour is a faint thin line only (no stick names, numbered
      rings, yellow curve lines or bank ribbon). Num- (nothing selected): every colour faint. Ctrl+I to everything:
      all labels back.

## 0.8.2 step 7d: label fixes (from dumps 211000 / 211603; built + unit-tested, not yet tried)
- [ ] LB1. Ctrl+B volumes with a pad selected whose numbers are long (e.g. Green pad, fill 5978): the slip's colour
      row shows the name, then the cut / fill on its own line under it, nothing written over.
- [ ] LB2. Map with CONTOURS / PROPOSED on: every stick has its name even where a contour number would sit (Valley
      Red pad R5 at E 265.6 N -83.4 had none). Contour numbers may be partly covered by a stick name's patch.

## 0.8.2 step 7c: road stick numbers run along the road (fix; built + unit-tested, not yet tried)
- [x] RN1. Map, EDIT: on a road of 3+ sticks, add a stick mid-road and one at the start (right-click): numbers run
      along the road, the card's N of M, TO PREV / TO NEXT and start / end agree; raise / type height on it changes
      that stick only. (Also Num9 / Num7 walk the road in order; Num*, Num/ and Num4 / delete hit the selected stick.)

## 0.8.2 step 7e: pad max edge (`pad max edge m`; built + unit-tested, not yet tried)
Setup: the Green pad from the 2026-12-14 dumps (a row of sticks snapped along the Red road, three sticks up the
hill), `stakeout from = sticks`. Unit test: 19 triangles; at 20 m 4 go (15 kept) and the 11 m stick up the hill is
left out.
- [ ] PM1. `pad max edge m = 0`: nothing changes (map and world as before; the log has no "pad max edge" line).
- [ ] PM2. `pad max edge m = 20` (the ini, within a second): the map's Green outline follows the road row instead of
      the long chord; the left-out triangles are faint dashes; the 11 m stick's card says "left out (pad max edge)".
      The world overlay draws the same outline. The log says "pad max edge 20 m: the machines follow 1 trimmed pad(s)".
- [ ] PM3. **The machines follow it.** G grid on, Hold grade on the Green colour: in the old road bay (between the
      row and where the 34 m chord was) the grid / hold read the level height of the nearest row edge, not the old
      chord's slope. Inside the kept part: the same as with 0 (compare one spot, slip HERE vs the grid's colour).
- [ ] PM4. HERE / volumes / proposed contours: the bay is "off design" for the pad (or the road's, within road half
      width); Ctrl+B volumes no longer count the bay as pad.
- [ ] PM5. Move or add a Green stick with the setting on: the outline and the hold update within a second. `= 15`:
      the pad narrows further (it may pinch at a stick); `= 2`: the pad stays whole (nothing would be left).
- [ ] PM6. With `blades follow curves` on as well: curved roads still follow (FOLLOWING CURVES box) and the pad too.

## 0.8.2 step 8: screenshots
Once the features above pass, [check existing F8 dumps for matches](SCREENSHOTS.md#dump-matching)
against the 0.8.2 retakes and new GUIDE shots. Capture only missing or unsuitable views. Record each
source dump and shot number alongside the relevant test ID. Keep visual approval separate from test results.

## Release 0.7.0 check (released 2026-12-14; confirm on the shipped zip)
Anyone testing can tick items here and add notes (what you saw, game build, F8 dump name).
Install from `dist\survey_design-0.7.0.zip` into the clean game folder (game closed), then:
- [x] R0. `modloader.log` has `survey_design: survey_design 0.7.0 on game build 25c710534b58` (startup line).
- [x] R1. Map EDIT > ADD TO list opens with no Dear ImGui "Missing PopFont()" box.
- [x] R2. Default settings, a road with bends: no banked ribbon or BANK changes appear (bank 0 %, design speed off).
- [ ] R3. Ctrl+Num6 on a 3+ stick road: a pad appears in the first empty colour; one Num0 removes it all; the pad
      does not vanish on save / reload.
- [x] R4. **new** The installed `mods\survey_design` has `docs\GUIDE.pdf` and `docs\KEYS.txt`, the README / CHANGELOG
      open as .txt in Notepad with normal line breaks, and no `dt_survey.py` / `dt_sticks.py` (they are in the
      separate tools zip).
- [ ] R5. G2, G7, CI1, CI2, CM8, IS3, MA1, MA2, MA6, L1 below.

Everything else (B*, P*, S*, CM1-7, IS1-2, MA3-7, L2) can ship; B*, P* and S* are marked experimental in the docs.

## Game update: build 25c710534b58
The game updated on 2026-12-13. The **official Mod Loader 4.0.1** supports this build and is installed. Move
**CAEG Smooth Grading** and **Road Stake Grades** out of `mods\` until they are updated (both only work on the old
build). If G1 or G2 fails, stop and send `<game folder>\mods\modloader.log`.
- [x] G1. The game starts with mods on. `modloader.log` starts with `Dirt Town Mod Loader 4.0.1`, has
      `game: Dirt Town 0.2.0 25c710534b58`, and no line saying the loader's hooks are not in.
- [x] G2. The log has `survey_design: dt_game: game 25c710534b58: ground height on, ... map rectangle on, camera
      the game's render camera` and `gamefn: design height found, rebuild found, stick edit found`.
- [x] G3. On foot: the slip (Num.) shows ground and stakeout numbers; **Ctrl+O** lines and posts sit on the sticks.
- [x] G4. In a machine (chase and cab view): the overlay stays on the sticks (the camera moved in this build).
- [x] G5. Map: covers the whole site (not a small square), contours draw, legend shows the groups.
- [x] G6. Ctrl+L says the original ground is already captured (your old snapshots still load). Ctrl+B gives
      volumes; Num4 / Num6 on a stick moves it and the game's guide lines redraw.
- [ ] G7. EXPORT and IMPORT on the map still work (a quick E2 + I2).

## Clean install (2026-12-13 late)
- [x] CI1. Load a site with NO grade sticks (or clear them), Ctrl+J a .dtdesign: no "plant one stick first";
      modloader.log says "sticks: ... (none planted yet)"; only the file's colours appear, no stray stick.
- [x] CI2. Fresh `mod_configs\survey_design.ini` (delete it): stakeout from = sticks; import and map EDIT work at once.

## Bend radii and owners per save (new; built 2026-12-14, not yet tried)
Flower Hill, a road colour with a bend.
- [x] PS1. Save A: set a bend's radius (Ctrl+Num8) to e.g. 25, save. `sites\flower_hill\<save A>_curve_radii.txt`
      exists. Load save B of the same map, set the same stick to 40, save. Reload A: 25; reload B: 40.
- [x] PS2. Save-as: from save A, save to a new name C. `<save C>_curve_radii.txt` appears with A's radii; changing
      a radius in C leaves A's file alone.
- [x] PS3. New game on Flower Hill: set a radius before saving: `unsaved_curve_radii.txt`. First save: the radius is
      kept under the new save's name.
- [x] PS4. An old save with no file of its own: its radii come from the old per-map `sites\flower_hill_curve_radii.txt`
      once (the old file is left in place).
- [x] PS5. On the main menu, change nothing, quit: no new files written in `sites\`.
- [ ] PS6. Ctrl+G owners: a change saves `sites\<site>\<save>_owners.txt` and the guests' copy `share\<save>_owners.txt`.

## Bend radii in shared designs (new; built 2026-12-14, not yet tried)
- [x] RX1. Set a custom radius on two bends, Ctrl+E: the `.dtdesign` says `design v2` (v3 if any bank is set) and
      those rows end in the radius; the `.sticks.csv` has a `radius` column, empty for default bends.
- [x] RX2. Import it (Ctrl+J twice) into another save: the bends show the same radii (slip / map card).
- [x] RX3. `stakeout from = design`, `design file` = that `.dtdesign` (or `.sticks.csv`): it loads, with its radii.

## Map closing (new; not yet tried)
- [x] MC1. Map in EDIT with MOVE ALL on and CLEAR armed: close with the red X. Reopen: view mode, MOVE ALL off,
      CLEAR not armed. Same with the map key (Ctrl+M) and while dragging a stick (the stick is dropped, not moved).

## Custom maps (new, built + installed 2026-12-13 late, not yet tried)
Built: per-map files are keyed by the map's FOLDER (`flower_hill`, `valley`, `test_site`) from the game log's
`N row(s) from <path>'s recipe` line (the display name only when the log names no file). Beside each
`<map>_original_ground.dteg` is `<map>_original_ground.source.txt` (map file, its hash, map rectangle); a mismatch on
load = "this map has changed since it was captured", the snapshot is NOT used, Ctrl+L captures afresh (old kept as
.bak). Stock maps live inside data.pack (no file to hash): for them only the map file path and rectangle are compared
(Valley's path changed with the 12-13 update: versions/9f2e.../valley.toml -> valley/valley.toml). `.dtdesign` gains
`source <hash> <map file>`; import adds "(made on another version of this map)" / "(made on map X)".
Setup: a packaged site (the loader copies `mods\<mod>\sites\<site>\<site>.toml` into your profile's sites folder,
where the mod can hash it). Start from a site exported by the game (loader docs, MAKING_MODS) or a downloaded custom
map: `<game folder>\mods\test_site\sites\test_site\test_site.toml`, own display name, restart; it should be on the
map list.
- [ ] CM1. Load the test site: SURVEY slip shows, HUD E/N/Elev and ground height work, Ctrl+M map shows the whole
      site, first visit captures original ground as `sites\test_site_original_ground.dteg` + `.source.txt`
      (source `test_site/test_site.toml`, a 16-digit hash, the map line).
- [ ] CM2. Plant sticks, Ctrl+E export, Ctrl+J import on the test site: works as on Flower Hill; the .dtdesign has a
      `source` line.
- [ ] CM3. Big map: a site TOML with a larger rectangle (2 km+): capture coarsens its spacing, no "exceeds maximum
      size", the map view stays usable.
- [ ] CM4. Import a Flower Hill .dtdesign on the test site: the summary says the site differs, "(made on map
      flower_hill)".
- [ ] CM5. Multiplayer (if possible): a guest on the host's custom map sees the same site name and map rectangle;
      note which `sites\` file names the guest gets (log "original ground: ... from ...").
- [ ] CM6. Change a few terrain rows in `mods\test_site\...\test_site.toml` (the loader re-copies it), restart, load:
      "this map has changed since it was captured ... not used. Press Ctrl+L"; modloader.log "original ground: NOT
      USED ... (map file ... changed)"; cut/fill and the map's vs-original layer show nothing from the old snapshot;
      Ctrl+L re-captures, `.bak` made; reload: no message.
- [ ] CM7. Two sites with the same display name (test_site copied as test_site2, same name): separate
      `sites\test_site_*` and `sites\test_site2_*` files.
- [ ] CM8. Flower Hill / Valley: existing `flower_hill_original_ground.dteg` etc. still found (no re-capture), and a
      `.source.txt` appears beside it on first load (adopted, no "changed" message).
- [ ] CM9. Import a .dtdesign exported before this build (no source line): imports as before, no version note.

## Files in the mod's folder
Default `output folder` (empty). Nothing should be written to Documents / OneDrive any more.
- [x] F1. Load Flower Hill: a note says it copied N files from Documents\Dirt Town Surveys.
      `<game folder>\mods\survey_design` now has `share\`, `import\`, `civil3d\`, `sites\` and `README.txt`; `sites\`
      holds `flower_hill_original_ground.dteg`, `flower_hill_curve_radii.txt`, `valley_original_ground.dteg` and
      `moved_from_documents.txt`. The old Documents folder is unchanged.
- [x] F2. The slip still shows CAPTURED Dec 13 (the snapshot loaded from `sites\`, no new capture). Load Valley: same.
- [x] F3. FILES on the map opens `mods\survey_design`; EXPORT writes into its `share\` and `civil3d\`. Reload: no
      second "copied" note.
- [x] F4. Change a curve radius, quit and restart: it is kept (then `sites\flower_hill_curve_radii.txt`; since 0.6.0
      per save, see PS1).

## Import picker, map check, legend
- [x] I1. Export twice (two files in `share\`), copy both into `import\`. Map > **IMPORT**: a panel lists both,
      newest first, each "same terrain" in green with site, date, sticks. IMPORT again closes it.
- [x] I2. **PLANT** on the older one: note says what it plants; the button reads SURE? PLANT; press again: planted.
      Num0 undoes.
- [x] I3. **Wrong map**: load Valley with a Flower Hill file in `import\`: the panel says "made on another map" in
      red; PLANT warns "MADE ON ANOTHER MAP ... plant anyway" (allowed if pressed twice; Num0 undoes).
- [x] I4. Rename the `site` line in a Flower Hill file and import on Flower Hill: still "same terrain".
- [x] I5. **Legend**: click a colour's **name**: it gets an outline, ADD TO shows that colour, CLEAR <colour> names
      it. Click the **box**: world overlay hides / shows it. Tooltips say which part does what.
- [x] I6. **CLEAR** works on the active colour without selecting a stick first.

## Map: import list, HOW TO SHARE, closing on a new load (installed 2026-12-13 21:18)
- [x] IS1. IMPORT lists only files from the last 7 days, each with its date; with older files there, "n older files
      hidden" and ALL FILES (n) show them. Many files: the list scrolls; PLANT twice still plants the file you clicked.
- [x] IS2. HOW TO SHARE (next to FILES) opens a slip with the share / import steps; Close shuts it.
- [x] IS3. Open the map, quit to the menu: the map closes. Start or load a game: the map is closed and the mouse works
      the game. modloader.log may say "site: a new load at the same address".

## Map: move all / clear all (new; not yet tried)
- [x] MA1. Map > **EDIT** > **MOVE ALL** on, drag the empty map: a ghost of every colour follows with `dE / dN`; let
      go: all sticks move together, the game's ghost lines redraw for every colour, heights (marks) unchanged.
- [x] MA2. **Num0** once: every stick is back where it was. The selected stick is still selected after the move.
- [x] MA3. MOVE ALL off, **Alt**+drag a stick: the whole design moves (not just that stick). Plain drag still moves
      one.
- [x] MA4. Right-click or **Esc** during the drag: nothing moves. Drag toward the map edge: the ghost stops at it
      ("MAP EDGE").
- [x] MA5. A road with a custom curve radius (Ctrl+Num8): after MOVE ALL the radius is the same.
- [x] MA6. **CLEAR ALL** once: the line under the map says "press again ... (N sticks in M colours)"; wait 3 s:
      disarmed. Twice: every stick goes. **Num0**: all come back, each colour still a pad / road as before.
- [x] MA7. CLEAR ALL with 100+ sticks: no hitch; other edits during it say "wait, the sticks are being cleared".

## Ctrl+L stop (new; not yet tried)
- [x] L1. On a captured site press Ctrl+L twice (re-take starts), then Ctrl+L again after a second: it stops and says
      the earlier snapshot is still in use; volumes and map still use the old ground.
- [x] L2. Tap Ctrl+L three times fast: the third tap is ignored (re-take keeps running). A tap right after stopping is
      ignored too.

## Blades follow curves, banked turns (new; not yet tried)
*Dump check 2026-12-14 evening: B1-B8 were ticked, but the 21:05 session ran with `blades follow curves = off`,
`bank percent = 0` (ini saved 21:05) and modloader.log only keeps the last session, so no dump or log shows
them. Keep the ticks if you tried them earlier; next time check B1's log lines before closing the game.*
Needs G1-G2 first, with CAEG Smooth Grading out of `mods\` (B7 waits for a CAEG update). Settings in
`survey_design.ini`; a road colour with 3 sticks making a ~60-90 degree bend, R 15.
- [x] B1. `blades follow curves = on`. Log: "blades follow curves: ... call at +0x... hooked" six times and "the
      grade hold follows the curves". No game slowdown with the grid on.
- [x] B2. Grid On (G): the grid's colours along the bend now say on-grade on the yellow arc, not on the chord.
      Walk the arc's middle: the slip's GAME / MOD row shows no difference.
- [x] B3. Dozer / grader on that colour, hold on: drive the arc; the blade holds to the arc's heights (cut / fill
      readout near 0 on a graded arc). Then drive the old chord: it reads off-grade where the arc is away.
- [x] B4. A pad colour and a straight road colour: hold behaves exactly as before (log line every 30 s shows the
      curved colour count).
- [x] B5. `bank percent = 4`: the banked ribbon (S2) on every curve in the world, edges + arrow on the map (the orange
      ticks were replaced by the ribbon on 2026-12-13); "bank 4%" label mid-curve. With hold on, a tilting blade
      tilts outside-up on the arc (survey: outside edge ~4 cm/m higher), level again 20 m past the PT.
- [x] B6. Move a stick of the curved colour (Num4 or the map): within a frame the hold follows the new curve; with
      `blades follow curves = off` the hold goes back to the chords at once.
- [skip] B7. *(un-ticked 2026-12-14 dump check: CAEG is not in mods\, so this could not have run)* *(skip until CAEG Smooth Grading supports the new build)* CAEG on (F7): the curved colour follows this mod's
      arc; another road colour still gets CAEG's smooth vertical curve. Log says "after another mod's hook".
- [x] B8. Excavator with grade hold on the curved colour: the bucket follows the same surface.

## Superelevation: a bank per bend (new 2026-12-13; built + installed)
A road colour with 3+ sticks and a ~60-90 degree bend, R 15 or more, `road curves = on`, world detail "focus" (Ctrl+I).
- [ ] S1. Select the bend's middle stick (Num7 / Num9), Ctrl+Num9 three times: the note says e.g. "B2 bank 1.5%:
      outside edge +4.5 cm, inside -4.5 cm at 6 m wide (R ..)"; the slip shows BANK 1.5% and "outside +4.5 cm at
      6 m". Plain Num9 / Num3 (no Ctrl) still step / pick stakes and do NOT change the bank; Ctrl+Num9 does not move
      the stake.
- [ ] S2. In the world along that bend: two edge lines 3 m either side of the yellow curve, bars across every 3 m and
      a faint fill, coloured red / blue / green by cut / fill against the ground (BC1; no longer grey -> orange); the
      outside edge visibly higher. Mid-curve: "bank 1.5%  R 15  high side ->" (orange text) with the arrow pointing to
      the outside of the bend.
- [ ] S3. Labels "level" where the ribbon starts and ends (20 m before the PC / after the PT with the default runoff)
      and "full bank" at the PC and PT. Set `bank runoff on tangent = 0.67`: "level" moves to ~13 m before the PC and
      "full bank" ~7 m into the curve.
- [ ] S4. Ctrl+I to "stakes only" / "lines only": the ribbon and its labels go with the curves. Another colour's
      banked road (not selected) shows the ribbon but no labels in "focus".
- [ ] S5. Ctrl+Num3 down to 0: the ribbon disappears ("bank 0%: level across"). Ctrl+Num9 on a straight stick or a
      road end: "Bank: select a road stick with a stick either side". Ctrl+Shift+Num9 does nothing.
- [ ] S6. Two bends banked differently (e.g. 3 % and 6 %): each ribbon shows its own bank; on an S-bend with a short
      straight between, the ribbon goes straight from one side high to the other, passing level in between.
- [ ] S7. Map (Ctrl+M): the road's edges drawn over each banked span with bars at the level / full stations and an
      arrow "bank 6%" to the high side. BANK DIAGRAM button: a panel bottom right with blue (left edge) and red
      (right edge) cross-slope lines, PC / PT shaded, "lvl" / "full" dashes, "you x%" where you stand.
- [ ] S8. *(dump 211329: CROSS `12.0% up NW` on the R 30 bend, world "high side bank 12% R 30"; per-save
      `flower_hill_3_curve_bank.txt` holds 12. Still to see: the runoff toward level, and banks back after a restart.)*
      Walk onto the banked curve: the slip's CROSS row reads e.g. "6.0% up NE" (the compass way to the high
      side) on the arc, falls toward "level" through the runoff. Restart the game, reload the save: the banks are
      back (`sites\<site>\<save>_curve_bank.txt` beside the radii file).
- [ ] S9. With `blades follow curves = on`: the hold tilts outside-up by each bend's own bank (B5 per bend).

## Superelevation: auto bank, bake to pad, banks in shares (new 2026-12-14; built + installed, not yet tried)
- [ ] S10. `design speed kmh = 30`: a bend you have not banked (R 50) shows BANK "6.5% auto"; one you set with
      Ctrl+Num9 shows "... set". A bend of R 15 at 30 km/h: the note "R below min for 30 km/h (R min 29 m)" under
      BANK. Speed back to 0: unset bends go back to `bank percent` ("default").
- [ ] S11. On a set bend, Ctrl+Num3 down to 0 % ("level across (bank down again: back to auto)"), once more: "bank
      back to auto: x%" and the row says auto again. Restart: set banks are back, auto ones follow the speed.
- [ ] S12. `bank runoff m = 0`: an 8 % curve's ribbon starts ~30 m before the PC on a 6 m road (20 km/h row; less
      with a smaller bank, never under 10 m). The BANK DIAGRAM's level / full dashes move to match.
- [ ] S13. *(dump 211122: "Baked 54 sticks into Yellow pad from Red road; undo removes them"; the modloader.log
      line is gone, overwritten by the next run.)* Bake: select a stick of a banked road (3+ sticks, one free colour), Ctrl+Num6: "Bake <road>: planting N
      sticks as <Colour> pad...", then "Baked N sticks into <Colour> pad from <road>; undo removes them". Pairs of
      sticks along both edges; the game's grade grid / contours (hold that colour's stick tool) show the outside edge
      high on the curve. modloader.log: "bake <road>: ... offline pad: ... across 0".
- [ ] S14. *(dump 211434, `pad max edge m = 0`: the Yellow pad's outline closes with a long straight chord from
      near R1 to Y53, so the game's pad fills the whole inside of the bend. Try it again with `pad max edge m = 20`.)*
      Hold that pad colour's grade: the blade follows the bank across the road (vanilla, no
      blades-follow-curves). Save, reload: the pad is still there. Check the pad looks whole (the game clears a pad
      whose outline is not one loop; the offline check says one loop, but the game's own handling of the pairs'
      cyclic quads is untested).
- [ ] S15. Numpad 0 right after a bake: every baked stick is pulled, the colour empty again.
- [ ] S16. Refusals: a long winding road -> "refused, needs N sticks, a colour holds 256"; a hairpin with legs a few
      m apart -> "refused, ... would reach across to another part of the road"; all 8 colours used -> "every colour
      has sticks". Num6 with Ctrl held does not snap; plain Num6 still snaps.
- [ ] S17. Ctrl+E with banks set: the .dtdesign says `design v3`, rows of set bends end in ",<bank>"; the .sticks.csv
      header is colour,mode,x,z,elev,radius,bank. Import it (Ctrl+J twice) in another save: those bends show "set"
      at the same banks. A file without banks still imports.
- [ ] S18. **new** `road width m = 8`: the ribbon's edges move to 4 m either side, the slip's "outside +x cm at 8 m"
      grows to match, and a bake (S13) puts its edge sticks 8 m apart. `bank max percent = 6` with a design speed:
      no auto bank above 6 %.

## Proposed cut / fill follows curves, side slopes (0.7.2, built + installed 2026-12-14)
A road of 3+ sticks with a bend (e.g. the screenshot's R1-R2-R3), Cut / fill on in the map.
- [ ] PC1. The tint runs along the dashed curve, `road half width` either side: no tint on the outside corner at the
      middle stick (the PI), tint on the inside of the curve where the straight legs left it bare.
- [x] PC2. Beside the road a band of lighter cut / fill fades out where the 2:1 side slope meets the ground (the
      daylight line); the readout under the map says SLOPE there, DESIGN on the road.
- [x] PC3. Set a bend's bank (Ctrl+Num9): the tint changes across that curve (outside higher: more fill / less cut).
- [ ] PC4. Ctrl+B volumes: numbers change against 0.7.1 (curve + slopes). `cut slope = 0`, `fill slope = 0` in the
      ini: the tint stops at the road edge again; volumes match the top only.
- [ ] PC5. Stand on the curve: HERE matches the map readout. With blades follow curves OFF the slip shows a GAME
      height beside it on the curve (the game's own straight legs).
- [ ] PC6. Frame rate with the map open while a machine digs near the design: the tint redraws as the ground changes
      (slopes follow the ground), without stutter.

## Map speed (retest)
- [x] M1. **Valley**, map open, zoomed out: contours appear almost at once (drawn from the original-ground snapshot),
      then settle as live reads finish ("reading the ground N%" goes faster than before). Zoom in / out by a step
      and pan: no blank stretch while it refills. Frame rate should not drop noticeably while it reads.
- [x] M2. **Valley** contours: zoomed to ~150 m wide, Step 0.5 should now draw 0.5 m lines (much more detail in the
      "flat" areas). Zoomed further out it now keeps the 0.5 m interval as long as it can (sampling the ground more
      coarsely) before falling back; only then does it say e.g. **STEP 0.5 > 2** (drawing 2 m lines instead).

## Map cut / fill detail
- [x] M3. **Default look & Shade cycling.** Open the map: **Shade: classic** is selected by default and looks
      unchanged (3-step flat red / blue tint, no ramp legend). Click **Shade: classic** to switch to **Shade:
      smooth**: finer grid with smooth per-vertex red / blue shading fading to paper near zero, plus a compact
      **FILL / CUT** colour scale legend bottom-right. Pan and zoom: frame rate stays smooth.
- [x] M4. **Banded shading & step sizes.** Click **Shade: smooth** to switch to **Shade: bands**: discrete stepped
      cut / fill bands appear and the legend updates to match. Click **Band 0.25** to cycle **0.1 / 0.25 / 0.5 m**:
      bands sharpen or widen without shifting any toolbar buttons. Toggle **vs now / vs original** (on a captured
      site) and check the bands update to match.
- [x] M5. **Cut / fill contour lines.** Click **C/F lines**: red cut and blue fill contour lines appear at the
      selected **Band** step (0.1 / 0.25 / 0.5 m), with the **0** (daylight) line bolded in ink over a light halo
      where cut meets fill. Turn **Cut / fill** tint off with **C/F lines** on: the contours and daylight line stay
      visible. Zoomed far out, the footer says when C/F lines are drawn coarser than the band step ("C/F lines every
      X m").

## Shared points beta on two PCs

- [ ] MP-POINTS. Run `points.privacy` and `points.edit` with the same numbered build. Compare a newly created road on each PC, individual access for two guests, road, leg and lane widths on the host’s road, owner Undo and the reverse direction. Check private, withdrawn, stale, locked and simultaneous changes. Game stakes and permissions must stay unchanged.
- [ ] MP-ADOPT. Run [`points.adopt`](CHECKLIST.md#copy-a-guests-road-or-pad-into-the-host-project). Get the owner’s agreement, copy one road and one pad, then compare shape, widths and banks. Check cancel, a guest edit and lost access while the prompt is open. The guest’s project must stay unchanged and the copies must survive a host reload after the guest leaves.
- [ ] MP-HISTORY. Run [`points.history`](CHECKLIST.md#undo-and-redo-a-shared-road-on-both-maps) on the guest’s four-point road. Check that the waiting message clears after each host move. Watch both maps for a one-frame rollback during ten idle seconds. Compare each of three guest Undos and three Redos, then verify the final guest edit survives rejoining and sharing again.
- [ ] MP-LOBBY. Run the rejoin checks in `points.coop`. Change slots in the same lobby, then start a fresh one with the same host and map. Only the original lobby should recover its guest project. Confirm neither a new connection nor a replacement player inherits edit access.
- [ ] MP-WHEEL. Check `radial.actions` as a guest. The read-only host view must offer S&D points. Only a missing slot should prompt the player to wait. Verify the held wheel cannot edit through a permission change.

## Multiplayer: group owners (needs a multiplayer session; community feedback)
- [ ] MP-MOVE. Host a test copy with a guest watching the same stakes, first with S&D on the guest, then without it.
      In S&D the host moves one stake, raises one by 1 m, uses Move All, then Undoes each. The guest must see every change
      within about a second with no native stick edit in between, and an S&D guest returns to Design view MATCH.
      The guest's game log shows `sticks area N from the host` for each. Offline tests cover the flag, not delivery.
- [ ] MP-REJOIN. With two guests, one drops its connection and returns, then leaves and a third player joins. Kick one player
      and repeat. Each S&D guest must reach MATCH without the host rehosting. Include a joiner who downloads mods first.
      Repeat once on a custom map whose folder name differs from its title.
      On the same loaded site, open a manual snapshot and change guest slots while paused. Expect local view and
      Auto sync still off. Resume explicitly and check the current bank, rules and survey. A fresh load starts on.
      Have the host edit during a slow join. Check the guest waits through queued updates and reaches the current revision.
- [ ] MP-AUTO. Host a test copy with Game stakes. Join using the same beta without exchanging files.
      Confirm File > Auto sync is on and the guest sees Design view MATCH. Change only a bank and a colour rule.
      Check the revision, the guest bank and live Ctrl+G rules. Compare Original HOST codes and quantities after
      the survey completes. Rejoin with a different slot. Check manual fallback, resume and a guest without S&D.
      Repeat with seven guests and record paired F8s on any mismatch. Check local settings again after leaving.
All of these except P1 need two games in one session; we cannot run them ourselves. Ask testers for the host's
`mods\modloader.log` lines starting `survey_design: group owners`.
- [ ] P1. **Single player unchanged.** No `group owners` lines in the log except after pressing Ctrl+G; Ctrl+G opens
      the panel with "Not in a session"; changes save `sites\<site>\<save>_owners.txt`.
- [ ] P2. **Host, checking off.** Host a session: log "group owners: in a session as the host, player 0, checking
      off". No hooks are put in (no "sender hooks" line). Guests edit any group as before.
- [ ] P3. **Host turns checking on.** Log "group owners: build <id>, sender hooks 1 1, apply hook 1: guests' stick
      edits are checked".
- [ ] P4. **Refused.** Blue = HOST. A guest plants a Blue stick: it does not appear for anyone; the host gets
      "Group owners: player N's stick on Blue refused (host only)" and a log line. Same for pull, height (scroll),
      road / pad switch and "remove sticks" on Blue.
- [ ] P5. **Allowed.** Blue = 1 (the guest's number from its own panel). The guest's Blue edits work; its Red edits
      (Red = HOST) do not. Red = ALL again: they work.
- [ ] P6. **Host never refused.** With every group = HOST and checking on, the host's own stick tool, map edits and
      import all work.
- [ ] P7. **Guest's view.** Switch off Auto sync and compare Ctrl+G with F8. An unassigned guest sees a waiting message. Without a valid
      rules file, permissions are unknown. Put the host's `share\<save>_owners.txt` in the guest's `import\` and
      choose Read again. Verify the panel and restricted map labels identify an imported copy.
- [ ] P8. **Rejoin.** Reconnect on the same site with a different slot. Check that Ctrl+G follows the current
      player number, including guests 4 through 7 on an eight-player server. Retry P4 and P5 with the current number.
- [ ] P9. **No side effects.** With checking on for a whole session: no desync, stalls or dropped players; the
      game's own log shows no "malformed" or "refused" net lines it did not show before.

## Files in mod_configs, drop-in zip (0.8.1, NOT built or tried in game; #9)
Built on a PC without the game: check each step and the `survey_design` / `sites:` lines in `mods\modloader.log`.
- [x] DZ1. **Upgrade from a 0.8.0 folder.** With the 0.8.0 folder in place (its `sites\`, `share\`, `import\`,
      `civil3d\` holding files), unzip the 0.8.1 zip into `<game folder>\` and replace the files. Start, load Flower
      Hill: a note says the files moved. `<game folder>\mod_configs\survey_design\` has `share\`, `import\`,
      `civil3d\`, `site_data\` (with `flower_hill_original_ground.dteg` and `flower_hill\<save>_curve_radii.txt`) and
      a README.txt. `mods\survey_design\` keeps only mod.toml, the DLL, README.txt and docs\. The log shows
      `folders: moved ... to ...` per folder.
- [x] DZ2. The slip still shows the old CAPTURED date (no new capture); bend radii and banks of the save are as
      before; FILES on the map opens `mod_configs\survey_design`.
- [x] DZ3. **The loader's site copies go.** Before DZ1, look in `%APPDATA%\Dirt Town\<account>\sites\flower_hill\`
      for `*_curve_radii.txt` and `modloader-installed.txt` (the bug). After DZ1, restart the game once more: the
      log says `sites: ... uninstalled (its mod folder ... is gone)` and those copies are gone.
- [x] DZ4. **Drop-in zip.** Quit. Delete `mods\survey_design\` and put `survey_design-0.8.1.zip` into `mods\`.
      Start: the log shows `mods: survey_design-0.8.1.zip unpacked to ...\mods\.unpacked\...` and
      `code mod loaded`; the slip appears; your radii, banks and original ground are all there (still read from
      `mod_configs\survey_design`). Nothing new is written under `mods\.unpacked\`.
- [x] DZ5. **Zip next to a folder.** With both the zip and a `mods\survey_design\` folder, the log says the folder is
      used, not the zip (the loader's rule). Remove one.
- [x] DZ6. **Own output folder.** Set `output folder` to a folder holding an old `sites\`: on start it is renamed
      `site_data\` (note on screen), nothing else in it moves, and nothing is written to `mod_configs\survey_design`.
- [x] DZ7. **Copy, not move.** With `mod_configs\survey_design\site_data\` already there (e.g. after DZ1) and a
      `sites\` folder put back in `mods\survey_design\`: on start its files are copied in (none overwritten) and it
      is renamed `sites_old`.

## Map toolbar groups (installed 2026-12-14)
- [x] TB1. The toolbar shows muted labels on the left: VIEW (Centre on me, Fit design) | SHARE (Export, Import, Files,
      How to share) on the top row, then SHOW (Contours, Step, Proposed, Cut / fill, ...), then EDIT.
- [x] TB2. EDIT is the first button on its row; turned on, Add to / Is / Delete / Clear / Move all / Clear all follow it
      on the same row, wrapping under the first button (not under the label).
- [x] TB3. A narrow map window: SHARE drops to its own row; wrapped buttons line up past the label column.
- [x] TB4. With **Cut / fill** off, Shade and Band are greyed out, and turning Shade / Band / vs now on and off moves
      no other button (M3-M5 again on the new layout).

## Keys card in two columns (built 2026-12-14 06:28, not yet tried)
- [x] KC1. Num. (`show keys`): the KEYS card is wider and shorter, two columns (SURVEY, STAKEOUT, EDIT STICKS left;
      ROAD CURVES and OTHER right); every key still listed; the note at the bottom spans the card.
- [x] KC2. Keys card and map open together (Num., Ctrl+M), first time the map opens (delete the map's entry in
      `imgui.ini`, or a fresh install): the map opens right of the card (~840 px in), not over it. With the slip in a
      right-hand corner the map opens near the left edge instead. Screens under ~1400 px wide still centre the map.

## Wave 1: selection, panel, menu, history, ramp preview (Claude A; built + unit-tested)
Open the map (Ctrl+M) on a site with a few roads and pads, `stakeout from = sticks`.
- [x] MS1. **Ctrl+click** adds: select R1, Ctrl+click R4, Ctrl+click R6: three sticks have an orange ring, the slip
      follows the newest one, the panel says `3 sticks (Red)`. Ctrl+click R4 again: it leaves. Ctrl+click down to one
      stick: the panel is the single-stick one. A plain click on any stick drops the others.
- [ ] MS2. **Shift+drag** on empty map draws a dashed box with a live `n sticks` count; letting go selects every
      stick inside (all colours). Ctrl+Shift+drag adds to the selection. A bare drag still pans; Shift+click on empty
      map does nothing; Esc or a right-click during the drag cancels; Esc with the map focused drops a multiple selection.
- [ ] MS3. **Selection panel** appears below the stick card only when a stick is selected, **Hide** folds it.
      One stick: HEIGHT buttons -1, -step, +step, +1 change the height (one Num0 each; the step is `edit step`).
      The ground shows beside the height. On a bend: RADIUS - / + show the change each press makes. BANK -0.5 / +0.5 act as the curve keys.
- [x] MS4. **Batch raise / lower / level:** select 5 sticks of two colours, +1: all five go up 1 m, **one** Undo puts
      them all back (the button reads `Undo: Raise 5 sticks (Red, Blue)`). Level to first / to mean: every selected
      stick on that height, one Undo.
- [ ] MS5. **Batch move:** the panel's W / N / S / E move the selection 0.5 m; in EDIT, drag one stick of the
      selection: all follow (ghosts show where) and land by the same offset; one Num0 puts them back. Drag the
      selection so one stick would end within 0.5 m of a stick outside it: refused as a whole, the message names
      the stick, nothing moved. Dragging past the map edge: refused, nothing moved.
- [ ] MS6. **Batch delete:** panel DELETE reads `Delete 5`, then `Sure? delete 5`; it disarms after 3 s or when the
      selection changes. Confirmed: the sticks go in one step; Num0 plants them all back (new ids, pad / road
      mode, bend radius and bank), then Ctrl+Y (redo) pulls them again.
- [ ] MS7. **Right-click a stick** (EDIT on or off): a menu with ramp from / to, raise, lower, level colour, delete,
      zoom to selection, select none; the stick is selected. On a stick of a multiple selection the menu acts on all
      of it (delete asks twice). With VEHICLE on and EDIT off a right-click still pins the vehicle; Alt+right-click
      opens the menu. Right-click on empty map: unchanged (EDIT adds, VEHICLE pins).
- [x] MS8. Empty-map gestures outside EDIT are unchanged: a plain click selects none, drag pans, wheel zooms.
- [ ] HI1. **Labels and redo:** make a move, a height change and a delete; the toolbar's UNDO button names the
      newest (`Undo: Delete 1 stick (Red)`), REDO is greyed. Num0 or the button undoes it: REDO now names it. Ctrl+Y
      (map focused) or the REDO button puts it back, and so on for each. Any new edit greys REDO. Load another save:
      both grey.
- [ ] HI2. Redo of a move, a height change, a ramp, a planted stick and a deleted one each restore exactly what undo
      took (check the heights on the slip). Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z with the map focused do the same as the
      buttons; they do nothing while typing a height.
- [ ] HI3. A refused plant on undo (stick planted by hand within 0.5 m of the deleted one) keeps a smaller step with
      the same label and says which stick is in the way; REDO has only what was undone.
- [ ] RP1. **Marked versus applied:** mark FROM and TO on a road whose middle sticks are off the line: the stretch is
      drawn **dashed**, each stick that would move shows its change (e.g. `+0.40`), and `marked +3.1%: press Num/ to
      ramp` is at its middle; the panel and toolbar have **Apply ramp**. Press it (or Num/): the stretch turns solid
      green with a check mark and `applied +3.1%  heights read back`, the labels go, the button greys out.
- [ ] RP2. Edit one of its sticks by 2 cm or more (Num8): the stretch goes back to dashed with that stick's change.
      Within 1 cm of the line it stays applied.
- [ ] RP3. **Big change:** a ramp that would move a stick more than 3 m (e.g. a stick 13 m off the line): the first
      Num/ or Apply ramp only says `would move a stick 12.92 m (the plan is on the map)`, nothing moves, the label
      goes red and the button reads `Sure? apply`; pressing again within 20 s applies it, one Num0 undoes it. After
      20 s, or after marking another range, it only shows the plan again. Same for a whole-road ramp (no marks).

## Done
Export / import walkthrough E1-E8 passed 2026-12-13 (on the old build 5c25):
- [x] E1. **Load Flower Hill.** Folder gains `share\`, `import\` (with `README.txt`), `civil3d\` and `README.txt`.
      Slip still shows CAPTURED Dec 13 (no new capture).
- [x] E2. **EXPORT** on the map (or Ctrl+E). Note: "Exported N sticks. To share: send
      share\flower_hill_<time>.dtdesign ...". Folder: one `.dtdesign` in `share\`, one `flower_hill_design_<time>\`
      folder in `civil3d\`. Nothing new in the top folder.
- [x] E3. **IMPORT** with `import\` empty: note says there is no design file yet, and Explorer opens `import\`.
      Copy the `.dtdesign` from `share\` into `import\`.
- [x] E4. **Change the design** so you can see the import work: e.g. CLEAR one colour, move a few sticks.
- [x] E5. **IMPORT** once: nothing planted yet; note "Ctrl+J (or IMPORT on the map) again within 10 s to plant N
      sticks, replacing M colours (...)"; the button reads **SURE? IMPORT**. Wait 10 s: it goes back to IMPORT.
- [x] E6. **IMPORT**, then **SURE? IMPORT**: progress note, then "Design imported: N stick(s) planted, M replaced".
      The design matches what you exported (cleared colour back, moved sticks back); the game's guide lines redraw.
- [x] E7. **Num0** once: your changed design from E4 comes back exactly.
- [x] E8. Open the `.dtdesign` in Notepad, change the `site` line to another name, save, IMPORT: the note says
      "MADE ON <name>" (still allowed). Num0 afterwards.

Passed 2026-12-13 (1-20b and 26-32; the overlay in machines included):
- [x] 1. **Num4 / Num6** on a stick: the game's own guide lines / grid redraw at the new spot at once.
- [x] 2. **Ctrl+Num5** on a curved road stick: sticks appear on every ring in a free colour; **Num0** removes them.
- [x] 3. **Ctrl+Num0** deletes the selected stick; **Num0** puts it back.
- [x] 4. **Ctrl+B** volumes look sensible; HERE on the slip follows the pad / road shapes.
- [x] 5. `<game folder>\mods\modloader.log` has `gamefn: design height found, rebuild found, stick edit found`.
- [x] 6. **Automatic capture**: load a site with no snapshot (or delete
      `Documents\Dirt Town Surveys\<site>_original_ground.dteg` with the game closed). About 5 s after loading:
      "first visit to this site, capturing the whole map", a CAPTURING bar, then ORIGINAL with the size, % and
      today's date.
- [x] 7. Reload the site: no new capture; ORIGINAL row is back with the same date.
- [x] 8. **Ctrl+L once**: a message says it is already captured. **Ctrl+L twice within 4 s**: re-takes it (a
      `.dteg.bak` appears). **Ctrl+L while capturing** stops it and keeps the old one.
- [x] 9. Dig inside the design, then **Ctrl+B**: cut / fill doesn't jump where the ground was captured.
- [x] 10. **Ctrl+E**: the new export folder has `_original_ground` files (xml, csv, asc, png).
- [x] 11. The map opens to the right of the slip and the key card (Num.), not over them.
- [x] 12. Contours are 0.5 m by default (footer says "contours every 0.5 m" when zoomed in); "Step" button cycles.
- [x] 13. **EDIT**: the edit tools sit on their own second row (since the toolbar groups: they follow EDIT on its
      row, TB2); cycling **ADD** through the colours (yellow!) and
      toggling **New pad / New road** never moves any button.
- [x] 14. Drag a stick to move it; **Shift**-drag snaps to a ring; right-click empty ground adds one; **Num0** undoes.
- [x] 15. With a capture: **vs now / vs original** next to Cut / fill; the readout shows ORIG where you've dug.
- [x] 16. **Pyramid**: add a stick inside a pad, raise it (**Num8**): clean outline, faint lines to the peak;
      HERE and volumes follow it.
- [x] 17. **New road**: ADD to an empty colour, New road, right-click 3 times: a new road.
- [x] 18. **Middle-click** a stick deletes it; **Clear <colour>** twice removes the colour; **Num0** brings all back
      (still a pad / road).
- [x] 19. On foot: lines and posts sit on the sticks. Ctrl+I cycles detail; labels don't overlap. *(you said: still OK)*
- [x] 20. **In a machine (real fix, retest).** The mod was rejecting the game's camera in machines and falling back
      to a stale copy. On the bike / in a machine, chase view: posts and lines on the sticks while driving and
      turning the camera; cab view too; start a session already seated. `modloader.log` F8 line should say
      `(render camera)`, not `(fallback search)`.
- [x] 20b. **Cab view on a slope** (C in a machine, parked across a side slope): posts stay upright with the 3D
      sticks. If they lean the opposite way to the screen, tell me (the roll sign is one line).
- [x] 26. ORIGINAL row reads like `128x264 m 100%` with a separate CAPTURED date row; nothing overlaps.
- [x] 27. **Legend** top-left of the map: each colour in use, pad / road, stick count. **Click a row**: that colour
      disappears from the Ctrl+O world overlay (row says `(hidden)`, hollow swatch); click again to bring it back.
- [x] 28. Click a stick: a **card** top-right with E, N, mark, ground + cut/fill, original + cut/fill, and for a road
      the distance / grade to the neighbours (and the bend note on curves).
- [x] 29. EDIT: **ADD TO** opens a list (colour, pad / road, count); pick one. The next button says **IS: ROAD** /
      **IS: PAD** for a colour with sticks, **STARTS: PAD / ROAD** (clickable) for an empty one.
- [x] 30. Hover any map button: a tip appears (paper coloured, readable). Footer in EDIT mentions middle-click.
- [x] 31. **Files** (FILES button now sits next to EXPORT / IMPORT): your `output folder` setting is now blank (as a
      new player has it). Load a map: the folder `Documents\Dirt Town Surveys\import` exists with a README. The map's
      **FILES** button opens `Documents\Dirt Town Surveys` in Explorer. Your original ground was copied there, so the
      slip should still show CAPTURED Dec 13 (not a new capture).
- [x] 32. **Ctrl+E** says the full path of the export and share file. **Ctrl+J** with an empty import folder opens it.

## Wave 1 map performance (not yet tried in game)

- [ ] W1-P1. Check default layers show ground contours, outlines and sticks, with Proposed and cut/fill off; cursor design elevation remains available.
- [ ] W1-P2. Cycle Low, Normal and High detail and check contour appearance and terrain fade in edit mode.
- [ ] W1-P3. Pan, zoom and drag with Proposed and cut/fill enabled; check responsiveness and refinement after input settles.

## Wave 2: New Road / New Pad / snapping

- [x] W2-1. **New pad, 2-click**: map, NEW PAD, click two corners: a rectangle of sticks at the first free colour
      (pad), one **Ctrl+Z** removes the whole thing, redo restores it as a pad.
- [ ] W2-2. **New pad, freeform / sloped**: Freeform, click 4+ points, Enter (or double-click). Try Level, Slope
      (grade % + direction) and Offset-from-design heights; the live cut/fill readout matches the result.
- [ ] W2-3. **New road**: NEW ROAD, click 4+ points, Enter. Spacing stays >= the game's gap; stops at 256 sticks
      with a message. Esc cancels (nothing planted); Backspace / right-click removes the last point.
- [ ] W2-4. **Continue / branch**: pick an existing road's colour in the colour cycle and click: the new points
      start from its last stick. Shift+click on an existing road inserts one point. **Risk**: the game's link order
      for an inserted stick is unknown; check the road still connects in order.
- [ ] W2-5. **Road tools**: Reverse, Offset left/right (parallel copy), match elevation; locks (length, bearing,
      grade, elevation) hold while you place.
- [ ] W2-6. **Snapping**: endpoint, stick, midpoint, centreline, road edge, curve ring, perpendicular, parallel,
      grid. **Tab** cycles candidates, **Alt** disables snapping while held; a join that is too sharp or too close
      shows why it is blocked.
- [ ] W2-7. **Locked colour / full / too close**: a locked colour or a gap violation refuses the whole feature with
      a message and plants nothing.
- [x] W2-8. **Grouped undo/redo**: after a generated road or pad, one **Ctrl+Z** undoes it all ("New Green pad (4)")
      and redo brings it all back.

- [ ] QTY-1. **Remaining cut/fill** capture original ground, grade part of a site, refresh quantities and check original, remaining and missing coverage for the site and selected colour.
- [ ] QTY-2. **Grade completion** change tolerance and toggle UNFINISHED; check cut and fill highlights and missing coverage against the graded site.

- [ ] W1G-01. Open Settings, edit each group, and verify clamped and refused values are reported on the slip.
- [ ] W1G-02. Check grading half-width and banked road width change independently and survive reload.
- [ ] W1G-03. Rebind map and help, check slip hints, and toggle Num Lock with numpad bindings.

- [ ] W3C-01. Open the map, press Check design; confirm findings are grouped Error / Warning / Advisory, and load an imported design with two sticks under 0.5 m apart (a drag or snap cannot make the gap) to see a gap error naming both.
- [ ] W3C-02. Click a finding: its sticks should select (two or more become a multiple selection) and the map centres on them; edit a stick and confirm the list updates without a stutter.
- [ ] W3C-03. Build a road steeper than Grade max, and a bend under the design vehicle's minimum radius; check the grade warning, and that the bend finding says "vehicle limits not verified in game".
- [ ] W3C-04. End a road 2 m short of another colour's road (near miss) and at a different height (height mismatch); check each is reported, and a clean join is not.

## Map: drop-down toolbar and selection fixes (2026-12-15, branch map-fixes-0815; built + unit-tested)

From the 2026-12-15 07:33 test (dumps `..._073346_t3232`, `..._073353_t3676`): menus cluttered, could not deselect,
text cut off, pad settings only in the ini.

- [ ] DD-1. **One toolbar row**: CENTRE ON ME, FIT DESIGN, UNDO, REDO | FILE v, SETTINGS, PROFILE, CHECK DESIGN, LAYERS v, QUANTITIES v,
      DRAW v, RAMP v. Each menu opens under its button, stays open while its toggles are clicked, closes on a click
      outside or on its button. Closing a menu by clicking the map does not drop the selection.
- [x] DD-2. **Layers** groups GROUND (contours, step, detail), DESIGN (proposed, curves, bank diagram, grades),
      CUT/FILL (cut/fill, vs now, shade, band, C/F lines), VEHICLE (vehicle, preset; right-click = previous).
- [x] DD-3. **Draw**: EDIT / NEW ROAD / NEW PAD; the active tool's options (Add to, Clear, Move all; snap, grid,
      locks...) still show on their own row under the toolbar. The button reads "DRAW: EDIT" etc. while one is on.
- [x] DD-4. **Ramp** button shows the marked range ("RAMP: R3 > R7").
- [x] DD-5. **Deselect**: with several sticks selected (Shift+drag box), a plain click on empty map (EDIT off) clears
      all of them (it used to keep the multiple selection).
- [ ] DD-6. **Multiple-selection panel**: DELETE N is on its own row (it was off the panel's right edge).
- [x] DD-7. **Cut-off text**: the hint line under the map wraps; the survey sheet's "CURVES: NOT IN EFFECT" reason
      wraps inside its box.
- [ ] DD-8. **Pad settings in game**: SETTINGS > Slopes & Pad trimming > Pad max edge changes trimming without the ini.

### W3 OpenAI C: interactive road profile

- [x] W3O-01. Open Profile for a road; check original, current and proposed lines, cut/fill shading, grades and chainage.
- [x] W3O-02. Click a profile marker and confirm the map selects the same stick; try a pad or no selection.
- [ ] W3O-03. Drag a marker vertically, then use + and -; verify heights, one undo/redo step per action, and locked colours refuse edits.
- [ ] W3O-04. Change the ground or select another road and confirm the profile refreshes.

- [ ] W3O-20. Apply marked and whole-road ramps; verify labelled stretches on the map and profile, and start the next ramp from the previous end.
- [ ] W3O-21. Save, reload, save-as and first-save migration preserve stretches per save; moving, changing or removing a stick and undoing a ramp show edited stretches. Verify guests do not prune them.

### W3G: Civil 3D preflight

- [ ] W3G-01. Compare a preflighted LandXML road and pad with the in-game design-file view and planted sticks.
- [ ] W3G-02. Compare spacing and capacity warnings with sticks skipped during planting, including existing colours.
- [ ] W3G-03. Check a real Civil 3D curve, missing elevation and site extent against the reported findings.

### W4 review fixes

- [ ] W4-01. Lock a colour (right-click its legend name, or the stick menu's Lock item); then try Add, Move, Delete, Clear, Move all, the ramp, a typed height, the raise/lower keys and the radial menu on it. Each is refused with a message; Clear all skips the locked colour; unlock lifts it. Check persistence separately in PL-1 through PL-5.
- [ ] W4-02. NEW ROAD / NEW PAD where the game refuses a point part-way (a stick 0.5 m away that the mod could not see): the planted points come back, the undo and redo history are untouched, and the message names any that could not be taken back.
- [ ] W4-03. Open the radial menu on a stick, delete or move it from the map or another key, then pick an entry: it cancels with a message. In a design file (no live sticks) the radial menu does nothing.
- [ ] W4-04. Click a text setting in SETTINGS and type with the numpad: no height typing, selection or edit keys fire.
- [ ] W4-04b. (`w5/imgui-context`) start the game and load a save with the slip hidden and no design (nothing of the mod on screen), then a save with sticks: no crash on the first frame; W4-04 still holds. (Before: `Update` read ImGui before the context was bound.)
- [ ] W4-05. Change "design vehicle" in SETTINGS after using the map's vehicle button: the VEHICLE footprint follows the setting.
- [ ] W4-06. With volumes on, start an original-ground capture: the original cut/fill wait and restart when it finishes; the REFRESH button after changing the design remeasures or says why not.
- [ ] W4-07. UNFINISHED overlay on a huge design stays smooth; REMAINING cut/fill drop to 0 where the ground is within the tolerance.
- [x] W4-08. Apply a ramp over a road already ramped: the old overlapping stretch is replaced (no duplicate in the list); applying the same ramp twice adds nothing.
- [ ] W4-09. NEW ROAD with the length/bearing/height lock moving a snapped point: the snap marker drops to the cursor and no join is claimed; a midpoint snap refuses a shallow join like a centreline does.
- [ ] W4-09b. (`w5/pen-locks`) NEW ROAD, place a point, point at the map 10 m away, then click each Lock button on the toolbar: it locks the value the preview showed (not 0.50 m / 0 % / H 0.00 / 0 deg). Before any preview (or after Back), a Lock click refuses with a note.
- [ ] W4-10. CHECK lists a too-tight or too-sharp road bend against the design vehicle.

## Wave 5: hitch log (branch `w5/hitch-log`; built + unit-tested)

In benchmark, record, guided and debug modes, a frame over 100 ms writes a `hitch` event.
It records the scene, frame interval and measured S&D work. At most 600 hitches are
recorded per session. A `hitch_limit` event marks the first omitted spike.

- [ ] HL-1. With `playtest mode = benchmark`, play for at least five minutes. Open and close the map.
      In the latest `mod_configs\survey_design\evidence\*.jsonl`, check that each hitch has a scene,
      including the first frame after a five-second window. A smooth run may have no hitches.
- [ ] HL-2. Compare smoothness with logging on and off at the same location and settings.
- [ ] HL-3. Run `python -I dev/evidence.py --no-shots`. Compare the S&D share counts with Performance >
      Spike frames. Check the largest measured part and any warning about omitted spikes.
- [ ] HL-4. Compare the same stationary view with recording on and off. Exclude startup, exit and F8
      intervals. Report measured S&D time separately. The remaining time can include game work,
      recording and other system activity. A low S&D share alone cannot identify the cause.
- [ ] HL-5. Opening a save / F8 capture during a hitch: `io_ms` / `capture_ms` show the file work in that frame.
- [ ] HL-7. With a controller shortcut saved, Alt+Tab away and back 5 times: no hitch with a large `hooks.controllers_ms`. `hooks.startup_ms` covers vehicle discovery. Both are inside `update_ms`.
- [ ] HL-6. A hitch during export or import scan shows the time under `hooks.io_ms`, and `spike_mod_ms` does not count it twice.
- [ ] HL-8. In debug mode view a road with world depth on. Check `depth_prepare_ms`, `depth_upload_ms`
      and `depth_draw_ms` in performance windows and any hitch's `hooks`. Switch to see-through and
      then hide the overlay. Expect zero depth work in complete windows after pending draws finish.
      Restore the original view. These CPU timings may overlap frame work and stay outside `mod_ms`.

## Wave 5: loop roads (branch `w5/closed-loop`; built + unit-tested)

Replaces the older "Loop roads" checks (LR1-LR8 of branch `closed-loop`; LR8 was the Shift+Num7 Num Lock bug, fixed).
Settings: `stakeout from = sticks`, `road curves = on`, `blades follow curves` left at its new default (**on**).
Record `road width m` and `bank percent`. Keys: **Ctrl+Num7** `loop road`, **Ctrl+Num1** `loop stick later`.

- [ ] LP-1 Eight or more sticks of one road colour placed round a ring. Before: the mod's line cuts across or veers.
      Ctrl+Num7 on one of them: the slip says it is a loop in placing order; map and world close the ring, every
      stick has a curve, the numbers run round it, the road edges join up where the ring closes.
- [ ] LP-2 Place a ring out of order: Ctrl+Num7 says the order crossed itself and takes the shortest way round.
      Ctrl+Num7 on a loop: "tidied" / "already tidy". Ctrl+Num1: the stick swaps with the next one (numbers change).
- [ ] LP-3 Ctrl+Num7 twice within 4 s on a loop: an ordinary road again (the game's order). With Num Lock on (off, the keys send Home/End and the mod warns).
      Plain Num7 / Num1 still step to the previous stake / next colour; with Ctrl held they don't.
- [ ] LP-4 A fresh install (no `blades follow curves` in the ini): the map Settings panel shows it **on**; a dozer with
      the grade hold on the loop's colour follows the loop all the way round (FOLLOWING CURVES lamp). Num+ turns it
      off and the dozer goes back to the game's straight lines.
- [ ] LP-5 Add a stick on the loop (game stick tool or the map's New Road into another colour, then not): a new stick
      in the loop's colour slots in between its neighbours. Delete one (Ctrl+Num0 / the panel): the loop closes past it.
      Undo the delete: the stick comes back in the same slot round the loop, also on a hand-swapped (Ctrl+Num1) order.
- [ ] LP-6 Save, quit to the menu, load: still a loop, same order (`<save>_loops.txt` beside `_curve_radii.txt`).
      Save as: the file follows. A new game's first save: `unsaved_loops.txt` moves to the save's name.
      Two saves with a loop in the same colour, different (hand-fixed) orders: load one, then the other from the game:
      each keeps its own order (R-LOOP-1: no sync while the load settles). An old per-map `_curve_radii.txt` beside a
      save without its own radii file does not hide the save's loop (#10).
- [ ] LP-7 CHECK DESIGN on a loop: a steep closing leg (last stick to first) is flagged; no "ends ... without joining"
      for the loop; every stick checked against the vehicle's turn. Another road ending near the loop still is.
- [ ] LP-8 PROFILE of a loop: runs from R1 round to R1 again at the loop's length (the closing leg is the last span).
      An applied ramp from (or to) R1 is shaded from the chart's left edge, not across the other half (#8).
- [ ] LP-9 New Road with the loop's colour picked: refused ("is a loop road: it has no end to continue"). In another
      colour, the pen snaps to the loop's closing leg (centreline / midpoint); R1 and the last stick snap as sticks,
      not road ends. Dragging the first or last stick in EDIT shows rubber bands to both neighbours round the loop.
- [ ] LP-10 Num/ (ramp) on a loop with no RAMP FROM / TO: refused with the RAMP hint. With FROM and TO marked: ramps
      between them along the loop's order: from the lower-numbered stick to the higher, the way R1, R2 ... run, whichever
      was marked FROM; never across the seam (R6 to R1 on a 6-stick loop ramps the long way, R2..R5 between: R-LOOP-4).
      A locked colour refuses Ctrl+Num7 / Ctrl+Num1.
- [ ] LP-11 Road edges (cut / fill colours) run along straights too, not only banked curves, on roads of 3+ sticks
      (a lone 2-stick straight has no alignment, so no edges), on the map and in the world. R-LOOP-2 watch: with many
      long roads on screen, compare the hitch log (`hitch` events, `layers` / world ms) to before; note any `mod` spikes.
- [ ] LP-12 Delete every stick of a loop colour, then plant a new road of 3+ sticks in it: an ordinary road (log "has
      none of its loop's sticks left"), and New Road can continue it. Save over a slot that had a loop while this
      session has none: load it again, no loop comes back.
- [ ] LP-13 Curves off (`road curves = off`): the map's colour line of a loop still closes (R4 back to R1) (#2).
- [x] LP-14 CLEAR (or Clear all) on a loop colour, then Undo: the sticks come back and it is still a loop, same order (#11).
- [ ] LP-15 Export (Ctrl+E) a loop: `.csv` / `.sticks.csv` / `.dtdesign` list each stick once; the LandXML line closes
      back to R1; re-importing the `.dtdesign` skips no stick (#13).
- [ ] LP-16 A banked loop with long run-offs (bank percent 6, runoff 40) on a small ring: no step in the road edges or
      the grade hold where the loop closes (the seam, on its longest leg) (#26). A too-tight bend beside it names real
      sticks ("move R4 or R2"), never "R0".
- [ ] LP-17 Multiplayer guest. Try Ctrl+Num7 and Ctrl+Num1 on a local Game stakes road. Check that the host geometry and guest loops file stay unchanged (#24).

- [ ] LP-18 With curves off, snap another road end to the closing edge of a loop; compare an open road edge.
- [ ] LP-19 Shift+click the closing leg of a loop and check the planted stick's position and loop order.
- [ ] LP-20 Offset a loop and check both seam corners and the closing leg. The copy is planted open (an ordinary road, FEATURES row 12): Ctrl+Num7 on it closes it.
- [ ] LP-21 Start a road near the final loop stick and check its join angle uses the closing leg.
- [ ] LP-22 Snap to edge from the first and last loop sticks; both should say the loop has no ends. Check a pad and open road end still work.
- [ ] LP-23 Bank a loop curve with runoff across the seam; bank ticks should continue on both sides of the seam.

## Wave 5: legend shows locked colours (branch `w5/legend-locks`; built + rig-tested)

Lock a colour: right-click its name in the map legend, or "Lock <colour>" in a stick's right-click menu. Locks are kept per save (`<save>_locks.txt`, see PL-1..PL-5).
(Since Wave 7 D the legend's right-click opens the colour menu: pick Lock / Unlock there; see DM-7.)

- [x] LL-1 Lock a colour with sticks: its legend row gets a small padlock on the swatch, greys out and ends in "LOCKED".
      Unlock via the colour menu: the padlock and LOCKED go, the row is dark again.
- [ ] LL-2 Lock a colour, then take its sticks away with the game's own stick tool (the mod refuses edits to a locked
      colour): the legend keeps a row "Purple empty  0  LOCKED". New Road skips that colour; right-clicking the row
      unlocks it, and the row goes once unlocked.
- [ ] LL-3 Hover a legend name: the tooltip ends "Right-click the name: its menu (rename, select all, zoom, hide on the map,
      lock: no edits until unlocked)", or "unlock: LOCKED, ..." on a locked colour. The whole sentence shows.
- [ ] LL-4 A locked + hidden colour shows both "(hidden)" and "LOCKED"; in multiplayer the "edit: <names>" still follows.

## Wave 5: round-2 playtest fixes (branch `w5/r2-fixes`; built + unit/rig-tested)

- R2 #3 (Lock buttons) is W4-09b, fixed on `w5/pen-locks`.
- [ ] R2-4 New Pad, freeform: the cursor readout lists the corner count, H and the corner cut/fill, as a rectangle
      lists W x D.
- [ ] R2-5 Lock a colour. Typing a height on one of its sticks is refused when typing starts. Right-click a locked
      stick on the map: the menu has only Unlock, and the stick is not selected.
- [ ] R2-6 Lock a colour. Ctrl+Shift+click its stick: no FROM/TO mark. Check design: clicking a finding does not
      select that colour's sticks.
- [ ] R2-20 Start a box select, press Esc (or right-click) with the left button still down, keep dragging: no box and
      no panning until the button is let go; the next drag works as normal.
- [x] R2-28 Delete a road stick on the map, Ctrl+Z: the stick comes back on the road (pad sticks back on the pad).
- [ ] R2-14 First person: Shift+Mouse4 (`cycle target`; Mouse5 is `clear target`) cycles to the second target; stand still and let the camera sway: the target stays.
      Turn about 2 degrees or more: it goes back to the nearest.
- Row 1 (ImGui context crash) is fixed on `w5/imgui-context`, not here.

## Wave 5: profile arc chainage (branch `w5/profile-arc`; built + unit-tested)

With road curves on, the PROFILE panel runs along the curved centreline (as volumes and the cut/fill overlay do), not
stick-to-stick chords. Curves off: as before.

- [ ] PA-1. A road with one sharp bend (radius 15): the chart's length is shorter than the sum of the legs, and the
      chainage at the far stick matches the distance along the yellow curve path on the map.
- [ ] PA-2. The proposed line on the chart follows the overlay's design height through the bend (no step at the PC or
      PT); a bend's stick marker sits at the middle of its arc. Dragging a marker / +/- still changes that stick (one undo).
- [ ] PA-3. Change a bend's radius (Num8 / Num2): the chart's length and the bend stick's chainage update.
- [ ] PA-4. A loop road: stick 1 at 0 and again at the end, sticks in order round it; a ramp stretch from R1 shades
      from 0 (LP-8 still holds).
- [ ] PA-6. A road tied to another road (its end on the other one's side): the chart starts at the tie (stick 1 a little
      way in, on its arc), like the yellow path on the map.
- [ ] PA-7. A road that doubles back close past one of its own bend sticks: the markers stay in order and on their bends.
- [ ] PA-5. Road curves off (setting): the chart is the old stick-to-stick one (length = sum of legs).


## Wave 6: colour locks kept per save

- [ ] PL-1. Lock a colour, save and reload; verify it remains locked and blocks edits.
- [ ] PL-2. Load another save and verify its own locks are loaded.
- [ ] PL-3. Start a new game and verify no colours are locked.
- [ ] PL-4. As a multiplayer guest, toggle a lock and verify no locks file is written.
- [ ] PL-5. Save under a new name and verify the locks carry over when reloaded.


## Wave 6: map window and status bar (branch `w6/map-window`; built + rig-tested)

- [ ] MW-1. Open the map, drag it somewhere else and resize it by its corner. Close and reopen it, then quit the game and
      start it again: the map opens where you left it, the same size. `map_window.txt` is in the output folder.
- [ ] MW-2. Click the square left of the X: the map fills the screen (it cannot be moved or resized). Click it again: it
      goes back to its old place and size. Quit while full screen, then restart: the map opens full screen, and the
      button still takes it back to the old place.
- [ ] MW-3. Change the game's resolution to a smaller one (or edit `map_window.txt` to a window larger than the screen):
      the map opens whole and inside the screen.
- [ ] MW-4. Click the legend's COLOURS header: the list folds to one line, `COLOURS (n)  +`. The click does not select
      or deselect anything. Click it again to open the list. The choice survives a restart.
- [ ] MW-5. The status bar (right end of the line under the map): on a slope off the design it shows GROUND GRADE about the
      slope you see; on a road it shows GRADE in green, amber or red by the grade settings. With the cursor off the map,
      no grade.
- [ ] MW-6. The status bar's tool and snap: VIEW (no SNAP); EDIT shows `SNAP Shift: rings`; drag a stick with Shift
      held: `rings (Shift)`, then `ring` when it snaps. NEW ROAD: `SNAP on`; hold Alt: `off (Alt held)`; GRID 5 m:
      `on, grid 5 m`; SNAP button off: `off`. MOVE ALL: no SNAP.
- [ ] MW-7. Full screen with the PROFILE, CHECK and IMPORT panels open, and with the selection panel: nothing is cut off,
      and the hitch log shows no new spike frames from the map.


## Wave 6: round-3 fixes

- [ ] R3-1. With legacy map radii present and no save radii file, give the save its own curve bank; reload and verify the save bank is used. Remove the save bank and verify the legacy bank is used instead.
- [x] R3-2. In New Road, place two points and preview another; click Reverse, then Lock Length, Grade or Bearing with the cursor off the map. Verify stale values are refused until a new preview is shown.
- [ ] R3-3. As a multiplayer guest, type a selected stick's current height. Verify the host-only refusal remains visible and the stick is unchanged. Repeat while an import or clear is in progress.


## Wave 6: round-1 fixes (locks and guests)

- [ ] R1-1. Lock two colours present in a shared design, then import it. Verify the refusal names both colours and no existing or imported sticks change. Unlock them and verify the import works.
- [ ] R1-2. Lock the first empty colour, then bake a road and use Curve sticks on a loop road. Verify each uses the next unlocked empty colour; when all empty colours are locked, verify each refuses.
- [ ] R1-3. Select a locked road stick and change Radius and Bank using both the keys and radial menu. Verify each reports the lock and leaves the bend unchanged.
- [ ] R1-4. As host, save a ramp and record the contents of the save's `_ramps.txt`. Join as a guest and trigger a stretch to be marked edited; verify the in-memory status updates but the file remains unchanged. Repeat after reloading as host to verify host saves still work.

The real map draw performance test runs in `mod\tests\run_tests.bat`. On a slow or loaded PC, set `MAP_PERF_SCALE=3` (or another positive factor) to scale its wall-clock budgets; vertex and correctness limits remain unchanged.

## Wave 6: round-1 fixes (capture, radial, undo locks)

- [ ] R1-5. Finish a volumes run, then capture or re-take original ground. Verify original cut/fill runs again after capture and reflects the new ground; repeat with volumes already running and with a short capture.
- [ ] R1-6. Hold select to open the first-person radial on a stick; move the aim and cursor over an ImGui window, then pick an action. Verify the menu stays open and acts on the original stick. Verify mouse capture blocks opening a new menu.
- [ ] R1-7. Edit sticks, lock a touched colour, and undo. Verify the colour is named and neither stack nor sticks change. Unlock and undo; lock again and verify redo is refused, then unlock and redo. Repeat with a multi-colour step.
- [ ] R1-8. Exercise level with a NaN target in the integration rig: it levels to the first selected height; infinity is refused.

## Guest bend edits and control hints

Use a host and guest on the same disposable site for AC-1 through AC-4. Record the host and guest file times for
`site_data\<site>\<save>_curve_radii.txt` and `_curve_bank.txt`. Give the guest a player number and a local Game stakes
view with Auto sync off and any shared snapshot closed. Check an unlocked road with Road curves on.

- [ ] AC-1. **Guest, numpad.** Select a bend. Change radius with Ctrl+Num8 / Ctrl+Num2 and bank with Ctrl+Num9 /
      Ctrl+Num3. Only the guest sees the new values. Check that both PCs retain the original files.
- [ ] AC-2. **Guest, radial.** On the same bend, use Radius and Bank, then repeat with Shift held.
      Verify that the host's design stays unchanged and no wooden stakes move.
- [ ] AC-3. **Guest, map.** Check local bend changes in Properties. Open a shared snapshot and check the
      view-only guidance. Rejoin with a local view and verify that the previous session's overrides are gone.

- [ ] AC-4. **Host still edits.** The host changes a radius and a bank by keys, radial and map: they apply and the
      host's files are written. Repeat alone (single player): they apply. During an import or CLEAR ALL a step says
      "wait" and changes nothing.
- [ ] AC-5. **Ramp hint.** Mark only RAMP FROM on a road and press Num/: the message says "(RAMP TO, or
      Ctrl+Shift+click)", and Ctrl+Shift+click on a stick does mark TO.
- [ ] AC-6. **Num Lock note.** Num Lock off, every binding but loop road / loop stick later rebound off the numpad:
      the slip still shows "Num Lock is off; numpad bindings may not work." Turn Num Lock on: it goes.
- [ ] AC-7. **Help text.** In the loader's settings, bake bank to pad and place curve sticks say "first unlocked colour
      with no sticks"; curve radius up / curve bank up explain session-local guest changes; grade road
      describes the RAMP marks.

## Wave 7 pad geometry

- [ ] SP-1. Place an interior peak and a stick near a long edge. Compare pad heights and cut/fill near that edge with the game.
- [ ] SP-2. Edit a height, move a corner and delete a stick with several dense pads visible. Check the other pads retain their heights and outlines.
- [ ] SP-3. Change the pad edge limit and restore it. Compare the result with a reload.

## Wave 7 map performance

- [ ] MP-1. Open a dense site with proposed contours, tint, cut/fill and side slopes. Record time to the complete overlay and check cursor input while it fills.
- [ ] MP-2. Pan and zoom repeatedly. Compare the final contours to a fresh open at the same extent.
- [ ] MP-3. Drag a stick while the overlay fills. Check the final tint and readout match the last position. Check the hitch log for long frames.

## Wave 6 async save I/O

- [ ] IO-1. With async save io off, edit a ramp, bank, radius, lock and loop. Save and reload. Repeat with the setting on and compare.
- [ ] IO-2. After autosave, switch slots and return through the menu. Check each slot keeps its own settings and a guest cannot overwrite host ramps.
- [ ] IO-3. Capture original ground, retake it and verify the backup. Reload and start volumes during the read. Check original cut/fill uses the completed snapshot.
- [ ] IO-4. Toggle async save io off during a write. Change a height and save again. Check the latest edits survive reload and compare hitch logs with the setting on and off.

## Wave 7 overlay sampling

- [ ] OS-1. Repeat MP-1..3 on a dense site and time the overlay after opening, panning and zooming. Check that inputs remain responsive.
- [ ] OS-2. Check tint and contours at road shoulders, pad edges and overlapping side slopes against the cursor elevation. Repeat with side slopes off.

## Wave 7: map polish (branch `w7/map-polish`; built + rig-tested, not yet tried in game)

- [ ] MP2-1. **Dashes clipped.** Trim a pad (pad max edge) so some triangles are cut, mark a RAMP range, and start a
      NEW ROAD draft. Zoom in as far as the map goes on a cut edge, a dashed ramp leg and the draft's dashed leg, then
      pan: the dashes stay put on the ground (they do not slide while panning), the map stays smooth, and nothing is
      drawn outside the map's sheet. Alignment paths (Curves on) stay dashed yellow at extreme zoom (a very long leg
      used to vanish).
- [ ] MP2-2. **HOW TO SHARE names the folders.** File > How to share: it says EXPORT writes `<site>_<date>.dtdesign`
      into share, FILES opens the mod's files folder `mod_configs\survey_design` (not the mod's own folder), and the
      grey line at the bottom shows your real folder with share, import, civil3d, site_data. Press FILES: Explorer opens
      that folder and its README.txt agrees. Export once: the file in share is named `<site>_<date>.dtdesign`. Hover
      File > Import: the tip names your undo key (rebind undo to check).
- [ ] MP2-3. **Opacity, design.** With a road, a trimmed pad, Grades, Proposed, C/F lines, Cut / fill and a ramp range
      on, press Layers > OPACITY > Design 100% three times (75, 50, 25 %): the design's lines, pads, sticks, tint,
      purple and cut / fill contours, grade bands, road edges, stretches and the ramp range all fade together; the
      ground contours, the legend and the stick card do not. Right-click the button: back one step.
- [ ] MP2-4. **Opacity, labels and ground.** Labels 25 %: every label patch (stick names, grades, contour heights,
      bank %, stretch names), the E / N grid and its numbers, the alignment path, its rings and the bend warnings fade;
      the legend, the scale bar and the north arrow do not. Ground 25 %: only the brown contours fade (in EDIT they are
      half that again). Back to 100 %: everything looks as before Wave 7.
- [ ] MP2-5. **Tools stay solid.** At 25 % on all three: the player arrow, VEHICLE, a dragged stick's ghost and
      readout, a NEW ROAD / NEW PAD draft, the crosshair and the selection box are drawn solid. Close and reopen the
      map: the opacities are kept for the session; a game restart puts them back to 100 %.

## Wave 6: review fixes (branch `w6/review-fixes`; built + rig-tested, not yet tried in game)

From [REVIEW_W6.md](archive/REVIEW_W6.md) and [RELEASE_VERIFY_6.6D.md](archive/RELEASE_VERIFY_6.6D.md).

- [ ] RF-1. **An early lock is kept.** Load a save and open the map at once (within the first seconds, before the log
      names the site); lock a colour in the legend ("kept per save"). Wait 5 s: the colour is still locked and the map
      refuses to edit it; `site_data\<site>\<save>_locks.txt` now exists. Same on a new game: the lock survives, and
      the first save carries it to the new save's `_locks.txt`.
- [ ] RF-2. **Ctrl+L stop, first visit (async save io on).** Turn on `async save io`, go to a map with no
      original-ground snapshot (or move its `.dteg` away); the automatic capture starts. Press Ctrl+L: it says
      "stopped (nothing saved)", not "your earlier snapshot is being read back". With a snapshot there, start a
      re-take and stop it: "being read back", and the HUD's ORIGINAL line comes back.
- [ ] RF-3. **Guest locks and loops (two players).** On the guest's PC, first play the save alone and lock a colour
      (its `_locks.txt` is written) and make a loop road. Then join the host on that map as a guest: no colour shows
      LOCKED on the guest's map until the guest locks one, and after 10 s and a host save the guest's own
      `<save>_locks.txt` and `<save>_loops.txt` are unchanged (time and size).
- [x] RF-4a. [Default key card](https://github.com/SRP1612/dirttown-survey-design/blob/v1.0.0.1/docs/images/key_card.png) (e133de1). PICKING lists Mouse4 for select and radial, Shift+Mouse4 for cycle and Mouse5 for clear. OTHER lists Ctrl+G for group owners.
- [ ] RF-4. Rebind one of those actions in `survey_design.ini`, press Num. and verify the changed key and full card fit on screen at 1080p.

## Wave 7: design manager (branch `w7/design-manager`; built + rig-tested)

The map's legend is the list of the design's colours (name, road / pad, stick count, locked, hidden). Right-click a
colour's name for its menu. Plan and limits: [DESIGN_MANAGER.md](archive/DESIGN_MANAGER.md).

- [x] DM-1. **The list.** Open the map with two or three colours in use: each row shows the colour, road / pad and its
      stick count as before. Right-click a name: a menu opens (it no longer locks at once) headed by the colour, its kind
      and stick count, with Rename..., Select all N sticks (edit), Zoom to, Hide on the map, Hide in the world, Lock.
- [ ] DM-2. **Rename.** Rename... shows a box with the current name; type `North haul` and press Enter: the row reads
      `Red "North haul" road  5`, and the slip says `Red is now "North haul"`. Rename again and press CLEAR NAME: back to
      `Red road  5`. A very long name is cut at 32 characters; the game's stick colours do not change.
- [ ] DM-3. **Names are kept per save.** Name two colours, then reload after autosave: the names
      are back (`site_data\<site>\<save>_names.txt`). Load another save of the same map: its own names (none if it has
      none). A simulated slot change carries the names with it. A new game named before its first save: the names are kept and
      move to the save's file at the first save (no `unsaved_names.txt` left).
- [x] DM-4. **Select all (edit).** Pick it: every stick of the colour is selected (the selection panel shows them all)
      and the colour is the active one; Raise, Level or a drag then act on all of them. On a locked colour the item is
      greyed out.
- [x] DM-5. **Zoom to.** Pick it: the map centres on the colour's sticks and zooms to fit them (as a double-click on the
      name does).
- [ ] DM-6. **Hide on the map.** Pick it on a colour with a selected stick: its lines, sticks, labels, grade bands,
      curves, road edges and stretches leave the map; the selection goes; the row stays, greyed with a strike over the
      swatch and `(map off)`. Clicking where its sticks are, or a Shift+drag box over them, picks nothing of it; NEW ROAD
      does not snap to it (but still keeps the 0.5 m gap from its sticks). CHECK DESIGN, volumes, the cut / fill tint
      and the world overlay (Ctrl+O) still include it. Show on the map brings it all back; another site starts with
      everything shown.
- [ ] DM-7. **World and lock from the menu.** Hide in the world / Show in the world does what the swatch click does
      (`(hidden)`, hollow swatch). Lock / Unlock does what it did on right-click before (padlock, `LOCKED`, per save).
- [ ] DM-8. **Multiplayer guest.** As a guest, rename a colour: the slip adds "(this session: a guest's names are not
      saved)", and no `_names.txt` is written on the guest's PC. The host's names are not shown to the guest.

## Wave 7: pad order (branch `w7/pad-order`; built + unit-tested, not yet tried in game)

The mod's pad triangulation (map, volumes, bake check) now inserts the sticks sorted by (x, then z), as the game's
`BuildAreaGeometry` does, so the order the sticks were placed in no longer picks a rectangle's diagonal.

- [ ] PO-1. **Rectangle, two orders.** On flat ground, place a 4-stick pad about 20 x 6 m with uneven corner heights
      (say +1.0, +3.0, +1.5, +4.0 m, no two diagonal pairs adding up the same) going round it from the west-south
      corner. Let the game shape it. On the map, read the elevation at the pad's middle and along both diagonals; walk
      the ground there with the stick readout: they agree (within a few cm, the game blends near the crease). The
      crease runs along the diagonal from the low-x, high-z corner to the high-x, low-z corner (x then z sorted).
- [ ] PO-2. **Same pad, other order.** Remove it and place the same four sticks at the same spots and heights in a
      different order (start at the opposite corner, go the other way round). The game's ground and the mod's map and
      VOLUMES come out the same as in PO-1 (same crease, same middle height, same cut / fill total).
- [ ] PO-3. **Two sticks on one spot.** Place a pad with one corner stick twice at the same spot (different heights).
      The mod's height at that corner matches the game's ground (which of the two the game keeps for an exact repeat
      is not known; record which).
- [ ] PO-4. (Only if a dev tool for it exists by then; none does yet.) Read the game's pad cache +0x00 (triangles,
      indices into the area's stick vector) for the PO-1 / PO-2 pads and compare with the mod's triangles.


## Text fit checks

- [ ] TF-1. At 2560x1369, check the slip curves reason, coordinates and stale/clipped volume notes wrap at word boundaries and numbers stay whole.
- [x] TF-2. Select an endpoint road stick; confirm the no-bend message fits the selection card. Check the other card labels and notes.
- [ ] TF-3. Hover PROFILE and CHECK DESIGN with each panel closed and open; confirm open panels and the EDIT row are unobscured, and other tooltips still appear.

## Wave 9: quantities and status (branch `w9/qty-status`; built + unit-tested)

- [x] QS-1. **Refresh with volumes off.** With volumes off, map QUANTITIES > Refresh quantities turns volumes on and
      starts measuring ("Volumes: measuring cut and fill..."), no "not refreshed" refusal.
- [ ] QS-2. **Tolerance steps are quiet.** With volumes off, click Tolerance (and right-click) several times: no toast
      and no modloader.log "Volumes: not refreshed" lines. With volumes on, the numbers update. The refusal text appears
      only when the Refresh button is clicked while the original is still being measured, once per click.
- [ ] QS-3. **COMPLETE wording.** Before digging, the slip reads `COMPLETE 3.9 % within tolerance (missing x %)`: the
      share of cells already within the tolerance of the design.
- [x] QS-4. **Stale "No stake selected".** Press the clear key with nothing selected: no toast. Clear a selected stake
      (toast shows), then select one at once (STAKEOUT or radial menu): the footer note disappears and never shows next to
      a selected stake.

## Undo of NEW ROAD, and the bank advisory (w9/undo-bank)

- [ ] UB-1. Plant a Red stick by hand, raise it, then draw NEW ROAD in another colour; Num0 (undo) once removes only the road and the stick keeps its raised height; undo again lowers it. (Video review 6: a NEW ROAD only goes into an EMPTY colour, so it can never have included an older stick.)
- [ ] UB-2. Plant a stick, pick it up in the game itself (not the mod), then undo its Height step: "no longer there" is the expected message, not a bug.
- [ ] UB-3. Make a bend (R 30), set its bank to 20 % (Ctrl+Num9). CHECK DESIGN lists an Advisory "Red stick N (Red road): bank 20.0% is over the advisory limit 10.0%", and clicking it selects that stick.
- [ ] UB-4. Set that bank to 10 % or less: the advisory goes away (the list refreshes without reopening). Auto bank from a design speed counts too.
- [x] UB-5. A straight road, or a bend at 0 % bank, shows no bank advisory.


## Issue tracker batch (#18-#29, 2026-12-18; built + unit-tested)

- [ ] IT-1. **S&D Contour Tracking.** Use MAN-6 and MAN-7 above. Also try the slip and map tracking button. Vehicle entry must leave game hold alone. The old native capture experiment is retired.
- [ ] IT-2. **#18 Expandable extra point info.** With mouse cursor free (e.g. map open or free cursor), click `[+] MORE POINT INFO` on the Survey Slip to expand coordinates, `ON`, bend/bank, and `GAME / MOD` diff; click `[-] LESS POINT INFO` to collapse.
- [ ] IT-3. **#19 Map Edit cancel (`Ctrl+D`).** In Map > Edit, press `Ctrl+D` to cancel active drag, box select, Move All, explicit add colour, selection, or keybinds panel — confirm it never opens Dirt Town's Escape pause menu.
- [ ] IT-4. **#21 Manual height empty Enter.** Press `Num5`, type a digit, delete it with `Num-`, then press `Enter`: confirm it says `Height: cancelled` (no `"" is not a number`).
- [ ] IT-5. **#26 Vehicle overlay follow road.** Turn on Map > Display > Vehicle, rotate manually with `Ctrl+wheel`: confirm the on-map tag shows `(manual - Ctrl+R-click: follow road)` and Display shows a `Follow road` button; confirm both `Follow road` and `Ctrl+right-click` return the vehicle to auto-aligning with the road.
- [ ] IT-6. **#27 Underground stake selection circle.** Place a stake in deep cut (mark/base underground): confirm First Person aiming still targets it with the yellow circle above ground, and the world overlay white selection circle + label stay visible above ground with `world depth = on`.
- [ ] IT-7. **#28 Vertical transitions, 40° bank & smooth bank entry.** Set a road bend's bank up to `84%` (~40°) and check the degree readout; toggle `Smooth bank entry: ON / OFF` and confirm runoff ramps smoothly when ON and starts abruptly at PC when OFF; enter a Vertical R value and verify proposed vertical transitions appear in teal on the Map, cyan in the 3D World Overlay, and smoothed in Road Profile.
- [ ] IT-8. **#29 Reevaluated steepness bands.** Confirm default grades ≤ 15% show green (works), 15–25% amber (`RISKY`), and > 25% red (`TOO STEEP`) in the world overlay and Map > Grades.


## Release 0.9.3.3 check

Verified live on Dirt Town 0.2.0 (`25c710534b58`) with the 0.9.3.3 `survey_design.dll` build on site `sd1218` (with 3 F8 debug dumps recorded):

- [x] R933-1. **World depth & Ctrl+Shift+O (#25).** Depth-tested world overlay occludes banked curves and cyan vertical transitions behind vehicles and terrain; `Ctrl+Shift+O` toggles `WORLD OVERLAY: SEE-THROUGH`.
- [x] R933-2. **Survey slip & S&D Contour Tracking (#18).** Compact slip displays orange `OFF` before curved roads and green `ON` once curved roads exist; `[+] MORE POINT INFO` / `[-] LESS POINT INFO` expands and collapses cleanly.
- [x] R933-3. **Map Edit, Keybinds, Ctrl+D, Num5 & Import (#17, #19-#24, #26).** In-map `KEYS` panel (`F1`/`?`), `ADD TO: NONE`, `Ctrl+D` cancel without Escape pause menu, live `Num5` entry and clean empty-Enter cancel, Import/Share folder switcher + export toast, and Vehicle `(manual - Ctrl+R-click: follow road)` + `FOLLOW ROAD` verified live.
- [x] R933-4. **Underground stakes, 40 deg banking & vertical transitions (#27, #28).** Underground Green pad stakes keep their world selection circle and label above ground; Red road bends accept 45%/70% bank (up to 84% / ~40 deg) with `SMOOTH BANK ENTRY: ON`, teal/cyan vertical transitions, curved Road Profile, and resizable Superelevation diagram.
- [-] R933-5. **Packaged zip re-check.** Re-run on the packaged `dist/survey_design-0.9.3.3.zip` after `package.bat`. waived: Owner requested immediate 0.9.3.3 release after live DLL verification on `sd1218`.
