# Feature ledger (what is waiting for an in-game test)

## Shared points beta

- **DT-0544.** Check **Multiplayer** from both map sources on two PCs with the same beta. Compare the Group owners and Redo shortcuts with F8. Verify [default privacy](CHECKLIST.md#choose-when-to-share-your-project), independent edit permission for each project and [single-point changes](CHECKLIST.md#edit-a-shared-point-with-its-owners-permission) in both directions. Rejoin the same lobby and then a fresh lobby on the same map. Check the guest wheel with the host's Game stakes visible. Keep live results separate from offline simulations.

## Vehicle controls and tracking

- **DT-0499 / DT-0500 / DT-0501.** Check the first and second delivery of a reviewed grader and scraper. With full coverage and a matching profile, there should be no request to add the machine. Inspect and separate shared stick inputs, then verify parked manual release before travel. Check the native servo digging bucket in guidance and recheck after a mount swap. Check the calibrated PC7000 limiter separately. See [machine.tracking](CHECKLIST.md#arm-and-release-tracking).

## On-foot wheel

- **Road tools page.** Leg grade, left and right lanes and Cross fall replace the four road snaps. Follow [radial.road](CHECKLIST.md#road-wheel) in S&D points and Game stakes. Check that the gold edge and ring match what moves, on a bend and at a road's last point. Offline tests only so far.

## Satellite map layer

- **DT-0523.** Ground colours under the Survey Map, from **Layers > Satellite**. Find an unmarked gravel road with it, then dump and dig with the map open and watch the picture follow. Check that it lines up with the world, survives a change of site and holds the frame rate. See [map.satellite](CHECKLIST.md#satellite-ground-view).

## World overlay

- **DT-0521.** Pad outlines in the world. Stand by an S&D pad with ground left to cut and check its outline lies on the ground, then hides behind a machine and a hill. Switch to see-through and compare. Select another pad for the yellow border and track one for the white inner marks. Hide it with its swatch. Watch for flicker while driving. See [display.world](CHECKLIST.md#world-overlay-and-depth).

## Vehicle list and map markers

- **DT-0330** Compare [Layers > Vehicles](CHECKLIST.md#read-a-swept-path-from-a-scanned-vehicle-prototype) as host and guest with one shared mod and a different enabled mod on each PC. Each list should match that player's setup. Remove one mod, restart and rescan. Only that player's list should change.
- **DT-0331** Spawn a second stock vehicle beside the player and check [both maps](CHECKLIST.md#find-the-work-site) at near and far zoom. Verify the seated heading through a turn, move both vehicles and reopen the map. Check that host and guest each see the other's vehicles move.

- **DT-0475** Pick a loaded wheeled mod vehicle in [Layers > Vehicle](CHECKLIST.md#check-clearance-for-a-design-vehicle). Check its outline and R min against the machine, restart to see it kept. In a separate test, switch its mod off and look for the haul truck note. Try **Use current** in a stock and a mod vehicle, on Plugin and Standalone.

## Released in 1.5.0.0 on 30 December 2026

[Survey and Design 1.5.0.0](HANDOFF.md#1500-and-the-next-owner-beta) for Steam public 27535554 adds overlap choices beside planted stakes, solo pad replacement, Satellite, lane tapers and Road tools on the wheel. S&D points stay private. Use Game stakes for a shared layout.

The owner tested most tutorial cases. Carry unfinished parts of the [15 scenarios](TESTING.md#release-1500-check) into shared points beta testing. Check both grids at the join before Undo, compare warm map performance with 1.4.0.1 and repeat multiplayer privacy and ownership tests.

## Released in 1.4.0.1 on 28 December 2026

[Nexus downloads](https://www.nexusmods.com/dirttown/mods/397?tab=files) cover Steam public and staging5 in all three editions. For staging4 choose Complete or Plugin. Standalone remains at 1.4.0.0 on that branch. Check the [build numbers](releases/1.4.0.1-staging.md) before installing.

The [GitHub hotfix](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.4.0.1) for Steam public 27535554 updates segmented dozer blade tracking, vehicle detection and tracking-key warnings. Hosts and guests can track Game stakes and their own S&D roads and pads. Guest projects stay local for each host and map. The [live driving and multiplayer checks](TESTING.md#release-1401-check) remain open. Automatic sharing of S&D points and guest baking from these projects are reserved for beta testing.

## Released in 1.4.0.0 on 28 December 2026

[Public, staging4 and staging5](releases/1.4.0.0-staging.md) include one-sided road widths, crowns and crossfall, Rough and Finished passes, and recovery previews. The stock dozer full-down indicator applies only to the public build. Solo tracking and multiplayer remain experimental. Keep the machine checks above and the [owner follow-ups](HANDOFF.md#earlier-owner-betas-for-14) open. New translations were deferred.

## Released in 1.3.0.0 on 24 December 2026

See the [release record](HANDOFF.md#1300-published-on-24-december-2026) for the public build and the separate staging4 beta.

Guest placement, other guest edits, vehicle discovery and the trailer preview are included for the public game build. Keep guest editing and trailer turns experimental. Simulation covers requests and partial failures. The [live checks](TESTING.md#13-experimental-checks) remain open.

## Released in 1.2.0.0 on 22 December 2026

The [release record](HANDOFF.md#build-and-release-status) covers the earthwork report, ground change, map tools, multi-colour baking, survey slip, experimental Steam sync, solo machine tools and Simplified Chinese preview. Complete includes Mod Loader 4.1.1.

[Three checks passed](signoff/1.2.0.0.md) including QTY-REPORT and QTY-JOIN on Complete and the offline ZH-REVIEW. [Ten gameplay checks](TESTING.md#release-1200-check) were deferred for 1.2.0.0 only. Preserve the remaining checks below and retest the [Chinese cubic unit wrap](releases/1.2.0.0.toml) in the next localization pass. The vehicle scanner and swept paths were private in 1.2.0.0.

## Small-window and translation checks

At 1280 × 800 on foot, lock the cursor and compare [Full summary and detail](CHECKLIST.md#check-a-grading-pass) in English and Simplified Chinese. With two road points selected and again after clearing, check the remaining quantities, completion and all three warnings through the final glyph during and after a notice. In summary, check point guidance below the warnings. Verify the hide and summary hints with default, changed and unbound keys. Compare the [group count and list heading](CHECKLIST.md#box-select-and-move-a-group) across both languages. Check the plugin, Standalone and Complete separately.

## B019 ground checks

Verify **Ground change beyond tolerance** at fixed sample locations with layers off, across different zoom levels and after grading. Check missing readings and refresh in each edition.

## B018 quantity checks

Check [progress by element](CHECKLIST.md#compare-whole-project-earthwork) in Whole project. Verify the measured footprint percentage, coverage warning and missing value for a road and a pad. Compare refreshed quantities and survey coverage after grading.

## B017 checks still open

Check [report navigation](CHECKLIST.md#review-earthwork-while-navigating-the-map) at low resolution and [new S&D drafts](CHECKLIST.md#start-a-new-sd-element-from-add-to) through Finish, Undo and adding to an existing road. Check the translated controls and Game stakes separately. Repeat both workflows in the plugin and Standalone.

## Private B010 pending live verification

[Hosted road edits after autosaves](CHECKLIST.md#edit-a-hosted-road-after-autosaves) passed offline in `93eef89`. Confirm host width, Unlink and Undo after repeated autosaves, guest restrictions and agreement after reconnect. Keep multiplayer experimental.

## Released in 1.1.0.0 on 22 December 2026

[GitHub](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.1.0.0) and [Nexus](https://www.nexusmods.com/dirttown/mods/397?tab=files) carry the verified release. Complete includes Dirt Town Mod Loader 4.1.1.

| Shipped | Live evidence still needed |
|---|---|
| Pad outlines and interior points, Road tools, View and Edit, point selection and labels | Check the packaged controls and edits across a save and reload. |
| Stake conversion, road section baking and preview | The [three deferred bake findings](releases/1.1.0.0.toml) are fixed for 1.1.0.1 and pass offline. In game, check Switch to Edit, the orange legend and a bake of the B007 road R02 with point 7 at 10 degrees. Compare the grid through the bank change. |
| Experimental read-only co-op snapshots | Compare host and guest revisions, permissions and reconnects. Multiplayer remains unverified. |
| Solo switching, Inspector, tracking and debug recording | Check machine changes, tracking release and rearm, and large-site performance. |

The owner tested B007 solo and waived the [22 release gameplay cases](signoff/1.1.0.0.md). Keep those cases open for evidence.

## Work started after 0.9.3.1

**2026-12-17 local build.** All nine features are committed on main. Auto-follow and pad creases landed in `92e3ec2`, followed by the remaining seven in `b3fe242`. The 0.9.3.1 release includes only global smoothing for grade breaks.

Focused automated checks passed, including 801 headless map checks. All nine features still need live validation and release.

| Feature | In-game acceptance check | Implemented behaviour | Automated checks passed | Source | Released version | In-game evidence |
|---|---|---|---|---|---|---|
| Grade breaks | Switch one crest and one bend between Auto, length and radius. Reload and compare both grid and hold with a nearby unchanged break. | Auto, length 0–30 m or vertical radius 0–200 m | Bank geometry, map UI, storage and restoration | `b3fe242` | Unreleased | Pending |
| Bend radius | Enter a decimal horizontal radius, check fit and reload. Reject invalid input without losing the last value. | Typed horizontal radius 3–200 m | Map UI | `b3fe242` | Unreleased | Pending |
| New Road grade | Enter positive, negative and zero grades. Check the planted elevation against length and grade. | Signed entry from −100% to +100% | Map UI | `b3fe242` | Unreleased | Pending |
| Batch grade | Select out of order, verify the anchor and signed elevations, then undo once. Check locked colours. | Consecutive sticks on one open road, lowest number fixed | Road tools and map UI | `b3fe242` | Unreleased | Pending |
| Split and branch | Check both sides of a split, branch tie height, colour exhaustion, cancellation and undo after a reload of the original fixture. | Transfer later sticks to a free colour or start a draft at link height | Road tools, map UI and split regression below | `b3fe242` | Unreleased | Pending |
| History | Mix keyboard, map and radial edits to bank, radius, transitions and loops. Undo and redo in order, then reload. | Radius, bank, grade overrides and loop edits | Undo, loop and split regression below | `b3fe242` | Unreleased | Pending |
| Auto-follow | Cross a road and pad in both directions and pause at the boundary. Compare Nearest with a fixed colour and capture F8 data. | Nearest blends road targets and eases onto pads | Blade Nearest tests | `92e3ec2` | Unreleased | Pending |
| Sharing | Round-trip Auto, zero, length, radius and pad trim on a different save. Check legacy files and unrelated pads. | Grade overrides and optional site-wide pad trim on import | Stakeout and import UI | `b3fe242` | Unreleased | Pending |
| Pad creases | Compare a known crease against game heights on both sides and at the edge. Check planar sections stay unchanged. | Trimmed pads blend within 1 m of shared edges | Pad trim tests | `92e3ec2` | Unreleased | Pending |

**Split regression.** [UndoTop](../mod/src/undo.h) processes pulls before replants in both directions, preserving order within each group. The [road tools test](../mod/tests/road_tools_test.cpp) passed eight alternating undo/redo operations with replacement IDs, retained bend and grade settings, and zero refused or missing sticks. Repeat in game to check link order and persistence. Applying a shared pad trim setting affects every pad and is independent of import undo.

## Historical merge ledger through Wave 7

One row per merge to `main` since the game was last available. Work down it in order at the next play-test. A feature
that fails and can't be fixed quickly: `git revert -m 1 <merge>`. Workflow: `archive/WAVE5.md`, "Offline workflow".

Game status: `untested` / `passed` / `failed` / `reverted`. Risk: what could hurt a player's save or game if it's wrong.

| # | Feature | Branch | Merge | TESTING.md section | Setting toggle | Risk | Game status |
|---|---|---|---|---|---|---|---|
| 0 | Waves 1-4 (as one block; merged before this ledger) | `wave1-*`..`wave4-fixes` (deleted) | up to `6d02498` | W1, W1G, W2, W2G, W3C, W3O, W3G, W4, DD | - | medium | untested |
| 1 | Hitch log: frames > 100 ms write the mod's per-layer/per-hook cost (`hitch` events); review lists spike frames | `w5/hitch-log` | `aa09083` | Wave 5: hitch log (HL-1..5) | `playtest mode` (off unless benchmark/record/guided) | low (evidence-only; timers already existed) | untested |
| 2 | Loop roads: a road colour closed in the mod's order (Ctrl+Num7 on / tidy / twice off, Ctrl+Num1 swap), graded via the blade hook; road edges along whole roads; **blades follow curves on by default** | `w5/closed-loop` | `d8baf89` | Wave 5: loop roads (LP-1..12) | `blades follow curves` (now default on; off = old behaviour) | medium (per-save `<save>_loops.txt`; default change affects every road with a curve) | untested |
| 3 | Legend shows locked colours: padlock on the swatch, "LOCKED", empty locked colours listed; full lock tooltip | `w5/legend-locks` | `9426d5b` | Wave 5: legend shows locked colours (LL-1..4) | - | low (map drawing only) | untested |
| 4 | Loop fixes: order kept while a load settles (R-LOOP-1); undo keeps a loop's slots / survives CLEAR; closing leg drawn; profile stretch from R1; loops not read from the per-map seed; export once per stick; cross-slope wraps the seam; loop keys need CanEdit | `w5/loop-load-guard` | `0130214` | Wave 5: loop roads (LP-5/6/8/10/11 extended, LP-13..17) | - | medium (loop order file written on sync / undo / save prune) | untested |
| 5 | ImGui context bound at the top of each frame, before `Update` reads it (Gemini R2 #1: likely first-frame crash after a load) | `w5/imgui-context` | `df16bd4` | Wave 4 (W4-04, W4-04b) | - | low (one frame-order change; rig covers no-ImGui and bound frames) | untested |
| 6 | NEW ROAD Lock buttons lock the value the preview showed (were 0.50 m / 0 % / H 0 / 0 deg); refuse with a note before any preview (Gemini R2 #3) | `w5/pen-locks` | `4aff562` | Wave 2 (W2-5), Wave 4 (W4-09b) | - | low (map tool UI only) | untested |
| 7 | Round-2 playtest fixes: deleted-stick undo keeps road/pad mode (#28); freeform pad readout (#4); locked colours refuse typed heights, the stick menu and ramp/finding clicks (#5, #6/#18); cancelled box select never pans (#20); first-person cycle survives camera sway (#14) | `w5/r2-fixes` | `1516f08` | Wave 5: round-2 playtest fixes (R2-4..R2-28); RR1/RR6/LP-3/W2G-1/W3C-01 text | - | low (map UI and refusals; one FP targeting rule) | untested |
| 8 | Road profile along the curved centreline (arc chainage, the overlay's heights on arcs); a bend's stick at its arc's middle; ties to another road shown; curves off: old chords | `w5/profile-arc` | `c380e06` | Wave 5: profile arc chainage (PA-1..7) | `road curves` (off = old chord profile) | low (PROFILE panel display only; marker drags still edit sticks) | untested |
| 9 | Hitch log I/O accounting: `spike_mod_ms` no longer counts I/O twice; I/O timers on ramps, export, import scan, open folder, `.bak` copy (6.2e) | `w6/hitch-io-accounting` | `ddb5206` | Wave 5: hitch log (HL-6) | `playtest mode` | low (evidence only) | untested |
| 10 | Colour locks kept per save (`<save>_locks.txt`, `locks-v1`); cleared on a new site or game, carried on save-as; guests never write it (6.5) | `w6/persistent-locks` | `50c0097` | Wave 6: colour locks kept per save (PL-) | - | low (one small per-save file) | untested |
| 11 | Round-3 review fixes: the save's own curve bank wins over the legacy per-map seed (R2#10); Reverse / back / Esc drop a stale New Road preview before Lock; typed heights refused for guests | `w6/r3-fixes` | `9e93eed` | Wave 6: round-3 fixes (R3-1..3) | - | low | untested |
| 12 | Loop roads, closing leg in six more places: edge snap legs, Shift+click insert, parallel offset (mitred all round), snap join angle, snap-to-edge refuses loops, bank ticks across the seam. Limits: an offset copy of a loop is planted open (Ctrl+Num7 closes it); an inserted stick's loop slot comes from its nearest neighbours, not the clicked leg | `w6/loop-legs` | see git log | Wave 5: loop roads (LP-18..23) | - | low | untested |
| 13 | Round-1 fixes, locks and guests: import refuses to replant a locked colour (names it); bake / curve sticks skip locked empty colours; radius/bank on a locked stick give the lock message; guests never write `_ramps.txt` | `w6/r1-locks-guests` | `cfa9ccb` | Wave 6: round-1 fixes (R1-1..4) | - | low | untested |
| 14 | Round-1 fixes, rest: original cut/fill re-runs after any original-ground capture; the first-person radial keeps its target and isn't cancelled by ImGui once open; undo/redo refuse a step touching a locked colour; NaN height = level | `w6/r1-rest` | see git log | Wave 6: round-1 fixes (capture, radial, undo locks) | - | medium (radial input and undo gate) | untested |
| 15 | Map window (6.3) and status bar (6.4): full-screen button beside the X; place, size, full screen and folded legend kept in `map_window.txt` (output folder), fitted to a smaller display; legend COLOURS header folds the list; status bar at the right of the line under the map: grade at the cursor (design, else ground), snap mode, tool | `w6/map-window` | `09382db` | Wave 6: map window and status bar (MW-1..7) | - | low (one small per-PC file; map UI only) | untested |
| 16 | Shared pad triangulation, boundary processing and reuse of unchanged meshes | `w7/shapepad-delaunay` | `ba61cb8` | Wave 7 pad geometry (SP-1..3) | - | medium (surface heights and volumes) | untested |
| 17 | Time budget for proposed surface sampling during map redraws | `w7/map-perf-real-draw` | `22bc4dc` | Wave 7 map performance (MP-1..3) | - | medium (overlay refresh latency) | untested |
| 18 | Background save writes, snapshot reads and log polling | `w6/save-io` | `1f78c7c` | Wave 6 async save I/O (IO-1..4) | `async save io` (default off) | high (save ordering and threading) | untested |
| 19 | Filter overlay samples by row and reach | `w7/overlay-sampling` | `92a6bb9` | Wave 7 overlay sampling (OS-1..2) | - | medium (surface coverage) | untested |
| 20 | Guests can't change bend radius/bank (gate at the shared step functions; no radii/bank file writes); Ctrl+Shift+click ramp hint; Num Lock warning lists loop keys; mod.toml help (6.6A) | `w6/audit-controls` | `a375c01` | Wave 6: guest radius/bank gate and control hints (AC-1..7) | - | low (refusals only; AC-1..4 need two players) | untested |
| 21 | Overlay fill row kept in `MapState` between frames (6.8); no measurable speed change | `w6/overlay-row` | `d18b29f` | Wave 7 overlay sampling (OS-1..2) | - | low (map drawing only) | untested |
| 22 | Map polish: every dashed layer clipped by one helper; HOW TO SHARE names the real folders; Ground/Design/Labels opacity on every sheet layer + Layers > OPACITY buttons (100/75/50/25 %, session only); proposed index contours no longer fade with Labels | `w7/map-polish` | `85ddf08` | Wave 7: map polish (MP2-1..5) | - | low (map drawing only) | untested |
| 23 | Pads: the mod triangulates a pad's sticks in the game's (x, z) order, so the placing order no longer changes a rectangle pad's diagonal or which of two coincident sticks counts (map, volumes, bake check) | `w7/pad-order` | `f44fa42` | Wave 7: pad order (PO-1..4) | - | low (pad surface; rectangle diagonals may flip vs 0.8.x) | untested |
