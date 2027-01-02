# Survey and Design handoff · 30 December 2026

## 1.5.0.0 and the next owner beta

[GitHub](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.5.0.0), the [website and guide](https://srp1612.github.io/dirttown-survey-design/) and [Nexus](https://www.nexusmods.com/dirttown/mods/397?tab=files) carry 1.5.0.0 for Steam public 27535554. Tag `v1.5.0.0` and site point to `41082a7`. Both release checks passed. All five GitHub downloads matched the [signed-off SHA-256 values](signoff/1.5.0.0.md). Nexus files 2914 through 2918 cleared scans in the expected slots. Verified the changelog, 15 gallery images and captions, guide, PDF and tutorial links before announcing in Discord.

The owner tested the earlier tutorial build. Complete was rebuilt from `613b220` with the translated Bake hints and installed from the scanned archive (DLL SHA-256 `2aa93d299e49293dcc12acb2a521bb4978a17e8db0d2c2f4ce032f61f5a2c6df`). Release sign-off used recorded gameplay and offline checks. The staging5 stable release stays on 1.4.0.1.

Use the published 1.5.0.0 release as the tutorial baseline. Keep `main` on Steam public and merge shared work into `beta` in `sd-beta`. Before each numbered beta, [check the latest staging build](RELEASING.md#game-branches) and port `beta` if it has changed. Keep point sharing out of the public build. Repeat the host and guest privacy check with sharing off before testing opt-in, reconnect and separate ownership.

The combined Windows beta source targets staging5 27700264 as of 31 December. It includes B034.4's machine tracking and collaborative editing, plus side slopes, pad passes, German and opt-in diagnostics. Use a new number and repeat the checks on the combined source. Keep the Apple Silicon work in `sd-macos` on `mac`.

The owner tested most of the tutorial checklist and deferred the rest. Carry forward incomplete [release checks](TESTING.md#release-1500-check) and captures. Start with the two [deferred findings](releases/1.5.0.0.toml). Check both grading grids at the section join before Undo and compare the warm map preview against 1.4.0.1. The [sign-off](signoff/1.5.0.0.md) separates recorded results from deferred checks. Use a fresh beta number and owner test before sharing.


## Shovel limiter on a slope (uncommitted in `sd-beta`, 1 January 2027)

In B034.22 the R 9800 HD never armed its limiter. Parked about 12 degrees over, the game answered with a bucket side wall 2.4 m off centre, so the centre check refused it. The slip still said Excavator armed and its distances came from the side wall. `trial::blade_row` now reads the lowest line at the middle of a lever-driven bucket, and only when that plate is central or has a matching twin. The PC7000 takes the same path. An unconfirmed bucket now says the limiter is off. Offline only. `grade_scraper_test` replays the F8 pose, and `reviewed_tracking_integration --buckets` starts both installed packs.

Owner check in the next beta: R 9800 leaning on a slope over a road. Look for **Bucket limiter armed** and a **LIMITER** row, then dig slowly toward grade.

## 1.4.0.1 tracking hotfix

[GitHub release](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.4.0.1) and [player guide](https://srp1612.github.io/dirttown-survey-design/GUIDE.html) published for Steam public 27535554. The annotated tag and site point to `edde000`. The full gate and pre-push check passed. All five GitHub downloads matched the [reviewed SHA-256 values](signoff/1.4.0.1.md). Verified the live page, guide and English PDF. The [Nexus hotfix](https://www.nexusmods.com/dirttown/mods/397?tab=files) is live for all three builds. All ten files cleared Nexus scans. See the [edition list, staging hashes and verification](releases/1.4.0.1-staging.md). Staging4 Standalone remains at 1.4.0.0. The published website still lists the previous Nexus version.

**Support going forward.** Maintain public and [only the newest Steam staging build](RELEASING.md#game-branches). As of 28 December that is staging5 (27700264). Staging4 is retired. Keep its published downloads available and skip further fixes, rebuilds and tests.

Host and guest can track Game stakes and their own privately saved S&D roads and pads. Shared S&D designs and guest baking of those designs remain a separate beta experiment. Keep the [six live checks](TESTING.md#release-1401-check) open. The owner waived them for this release only. Test a tilted D575A on a disposable pad and check release before travel. Use two PCs for seat control, save isolation and rejoining.

## Earlier owner betas for 1.4

| Game branch | Beta | Source | State |
| --- | --- | --- | --- |
| public 27535554 | `B033.42-b5b957c6-27bb536168b1` | `main` | Replaced by 1.4.0.0 Complete |
| staging4 27634278 | `B033.34-b9dc62be-4393f07df9d8` | `staging` | Retired |
| staging5 27700264 | `B033.35-f2190eb1-e015169daba5` | `staging5` | Private preview |

B033.34 and B033.35 supersede the limited B033.32 and B033.33 previews. The staging ports include machine switching, tracking, calibration, zero-stake driving, Hold Grade sharing, group ownership and terrain depth. Keep each package with its exact game build. Complete includes Dirt Town Mod Loader 4.1.7. Use the same loader version for the separate plugin. Standalone supplies its own runtime.

- **Owner check on public.** On a copied solo save, confirm 1.4.0.0 Complete with Ctrl+End. With playtest mode off, enter stock and modded vehicles and verify the calibration window stays closed. The owner install is set to debug, which still shows the hint. Check the tracking and save cases below.
- **Earlier fleet checks still open.** Park a 24M v39 over a level road with full blade coverage. Check neutral and manual lift with both holds off. Arm S&D and verify a manual raise releases tracking. Stop on unexpected movement or failed release. Design vehicle radius and crowned bake with Undo remain separate checks.
- **Staging follow-up.** Keep powered controls and calibration for a player, and verify host and guest behavior separately. Keep all previews local pending owner testing and approval.
- **staging5 port:** restarted from `staging` with offsets matched function by function against the staging4 code. The earlier inactive port stays in branch history at `8f9639a`.
- Review the six previously differing map views against the twelve reference renders in the next full regression pass. Express did not repeat this check.

## B033.42 and B033.41 owner runs (28 December 2026)

[B033.42 review](../surveys/evidence/134429419469390829_42732/tracking-review.md). First live 24M run: lift within 2 cm once on grade, in Finished and Rough. The 627F had a median error of 1.7 cm and ended 6.8 cm high at 2.5 m/s. The ROUGH tag showed in World. The owner said it all felt pretty good. Easing and the far-side note were not triggered.

[B033.41 review](../surveys/evidence/134429393687987462_30952/tracking-review.md). The DRM 140H and 627F followed a crowned road cleanly, with no false BLADE HIGH. The run did not trigger the grader easing or the far-side note, so both still need a live check. Use a deep parked start, and a crossfall steep enough to put the far side over 15 cm high.

B033.42 adds plainer Crown, Rough, Finished and Crossfall tooltips, a stage note on the Road tab, and **Select entire road** in the road menu. A Rough road carries a **ROUGH** tag on the map and in World. The full offline gate passed. The map tag, tooltips and menu row have no recorded check in the game.

## B033.40 owner run (28 December 2026)

[Review](../surveys/evidence/134429378213370832_14436/tracking-review.md). The DRM 140H grader and the 627F scraper followed R01 closely in four of five passes. Both problems below are addressed in B033.41, checked by simulation and by replaying the recorded grader passes. Live checks remain open.

- A grader armed high over uncut ground can press on its blade until the front wheels lift and it stops driving. `contour::Ease` now raises the blade slightly after one second high and still, then holds until the machine moves 25 cm. It infers this from the edge position. Wheel load is not read. Dozers are unchanged.
- A scraper on a crossfall shows BLADE HIGH throughout although its controlled side is on grade. Reviewed scrapers are now judged by the lowest point of the lip, and the slip gives the height of the far side.

At B033.40 the 24M, MG140, 657 and seat-entry change were still unchecked. See the later B033.42 run for the 24M.

## Tracking scope and B033.39 results (28 December 2026)

Owner direction: support stock vehicles and as many dozers as possible. Graders, scrapers, modded excavators and modded attachments are work in progress. `vehicle_presets::WorkInProgress` decides the label on the slip and in Ctrl+F5. Owner direction later the same day: graders and scrapers should follow automatically like the dozers. Their 15 cm start limit, the matching wait on return and the blocked blade release are gone. Circle, sideshift, pitch, articulation, apron and ejector stay manual. Simulated checks only. These changes are uncommitted source after B033.39 and first ship in B033.40.

- **Stock dozer.** Reached grade on R01 in two of three passes that began about 1 m high, by driving ahead with the full-down note showing. The first pass was released by hand at 0.26 m.
- **K11 v21.** Followed the road within a few centimetres for most of three passes. It ran out of tilt with the tracks on a side slope, and dipped 28 cm below grade for under a second when the machine tipped over an edge.
- **Stock excavator, stock bucket.** The limiter stopped the bucket about 5 cm above grade three times.
- **Not a pass.** The R956 and the DRM bucket on the stock excavator gave guidance only. The R9350 was not tried.
- **Dozer coverage.** All eight D6XE v12 variants and the K11 v21 resolve to lift and tilt with readable stops from their installed files. The D6XE LGP was driven on R01 in B033.39 from 07:07 to 07:09. It reached grade from 1.3 m high and mostly held within 2 cm.

## B033.39 tracking fixes

The B033.38 run showed both tracking problems still present. B033.39 contains the fixes below plus everything in B033.38. All three editions passed the private beta gate and Complete was installed from the verified archive. The source is uncommitted working changes on 17ebe2a, kept in the beta's source.zip. Live checks remain open.

- **Stock dozer (DT-0505).** Both stalls had the lift ram on its -16 degree stop. Game Hold Grade levelled out at the same height until the tracks followed the cut. The slip now says the blade is all the way down and to drive ahead. Lift demand is unchanged. Owner check: arm on R02, keep tracking on and drive ahead several metres.
- **R9350 (DT-0508).** The B033.38 estimate always refused because memory and F8 dumps use different body origins. Owner check: Ctrl+T on the fixed bucket over a road, then compare the teeth with the ground at two curls.

## B033.38 tracking and recovery

DT-0509 bundles DT-0505, DT-0506 and DT-0508. The three editions passed the private beta gate. Complete was installed from the verified archive. Live checks remain open.

With Game Hold off, compare a shallow stock dozer pass with Finished and bookmark while still armed. The deep-cut shortfall remains open. Check the full-down warning and manual release. On the stock digging bucket, check release as the teeth move away with and without boom lift. On the fixed R9350 v2 and CAT 245B ME Classic v32, check the estimated tooth line against a level pad at two curls. Swing one end off and back. Compare Hard, Soft and Off on single and combined inputs. Verify that lift and swing remain free and check residual travel after release.

## Reused solo saves (unreleased, public game branch)

DT-0506 follows B033.37. When the log confirms that a new game took a deleted slot, S&D archives its old project and settings before linking the first save. Keep ambiguous drafts separate. See [Recover a project](../docs/GUIDE.md#recover-a-project).

On B033.42 Complete, check [first save and reuse](CHECKLIST.md#link-the-first-project-to-a-save) and [unlinked drafts](CHECKLIST.md#protect-an-unlinked-draft) with disposable saves. Include a restart between deletion and reuse, a first save on exit and a neighbouring slot. Capture the Recovery preview in both languages.

## Vehicle controls and copies (unreleased, public game branch)

DT-0500 integrates DT-0499 with DT-0501 from the numbered vehicle worktree. Exact items take priority over numbered copies. Keep the live instance for mount changes. A native servo with the stock digging bucket can provide clearance only. A versioned pack tool cannot claim that exception. The PC7000 limiter requires calibration and a closed bucket door. The offline fleet reader now checks the reviewed grade linkage as well as the generic script.

B033.37 combines the changes above. All three editions passed the private build and verification gates. Only Complete was installed. B033.36 predates the combined changes. The new beta still needs physical controls and in-game verification. Check the automatic seat hint, shared controls, a second delivery and the locked bucket separately. See the [tracking case](CHECKLIST.md#arm-and-release-tracking). Keep travel and crossfall separate from parked checks.

## Pad tracking and action bindings (1.3.1.0 freeze history)

DT-0419 combines DT-0417 and DT-0418 on `release/1.3.1.0`. B033.20 predates both.

- **Pad tracking.** Select a pad point in solo S&D points to track just its displayed surface. A joined road still includes its approach. See [machine.pad_tracking](CHECKLIST.md#track-a-selected-pad-without-a-road).
- **Bindings.** **Map > Settings > Controls & bindings** lists 489 editable actions. A shortcut closes the menu it opened unless you still need to aim, confirm or read a value there. Editing a cell keeps the other INI alternatives. INI edits apply during play. When adding a command, update `kKeySpecs` and the handler together, then run `python -I dev/action_bindings.py --write`. See [keys.commands](CHECKLIST.md#search-bind-and-use-contextual-commands).
- **Left on the development branch.** Precision folding (and its `draw precision` binding), Banking and Grade transition sections, road width notes, changed-destination checks, guest edit wording and drainage.

Before the next numbered beta run the native and integration suites, both edition builds and paired smoke. Then check tracking from a physical joystick on a pad and a joined road.

## AutoDump shortcuts (unreleased)

DT-0385 moves the temporary road to Ctrl+F1 and the limiter cycle to Alt+F5. Use the matching playtest helper for this checkout. B033.16 and B033.17 still use the previous defaults. Verify the upgrade in both editions and check that AutoDump recording stays idle before claiming live compatibility.

## Design vehicle from the scanned list (DT-0475, unreleased)

The owner approved `9eeafca` from `8c02632` for the next local beta on 27 December 2026. Owner testing and sharing approval remain open. The six-preset button is now the scanned list. The choice sets the footprint, R min, bend warnings, Check design and swept path. It is saved in `design vehicle` as a preset name or `mod:<id>`. A saved mod vehicle triggers one scan at site load. A missing one falls back to the haul truck with a note and keeps the setting.

A hinge over the front axle (scraper_627f) now gives an R min. A wheeled power unit with no usable turning limit goes under Not available. Offline only. Limits are unchecked against driving (DT-0045).

## Workshop grader and scraper tracking (DT-0476, unreleased)

Public build `8bc760ee0dcf` only. Preserve revision, linkage and edge checks. Staging4 and staging5 need independent hook and edge review. See [pending cases](TESTING.md#release-1310-check). Check MG140 reverse and skipped updates, the 24M shared input, lip clearance on slopes. The five-tick MG140 gap is provisional. Loss of the 627F name disables lip correction. Cancellation depends on failed geometry confirmation. Probe rows can miss intervening soil. Check side cutters and shoe pitch, and check sweep drift over 1 cm. No live results.

## Vehicle scan and automatic calibration awaiting live checks

Branch `feature/auto-calibrate`, from `f6fbeca`. Not merged, packaged or installed. Merge into the next owner beta after review.

- **DT-0334** Every stop now gives a reason and a log line, releases the lever, keeps saved ranges and leaves tracking off. A partial run still offers the axes that reached both stops in Review. Closing drops an unsaved draft.
- **DT-0041** `dev/vehicle_suite.py --manual-root` adds manually installed packs. The 15 installed Workshop packs matched the accepted baseline, 28 of 28 items. No manual packs were installed, so those are covered by test fixtures only.
- **DT-0335** `machine_inspector_test.exe --compare` checks a saved profile against F8 dumps. See [Machine Inspector](TESTING.md#machine-inspector). For the K11, B027 dumps taken after the sweep confirm the upper lift stop and both tilt stops. The lower lift stop has no independent reading.

Offline only: plugin and Standalone builds, Standalone smoke, 81 native tests, both integration suites and 236 Python tests passed. The interruption tests simulate the game and start after the control hook is installed. Real motion, stopping distance and F8 timing need a live run.

**Owner route, about 5 minutes, K11 on a clear disposable solo site.** Remap one blade lever first.
1. Start **Move to all extents + record**. Press Ctrl+F5 while the blade moves. It stops, says why, and the saved ranges are unchanged.
2. Repeat with Esc, then by touching the lever.
3. Let a sweep finish and save. Leave the seat and return. Lower the blade fully by hand and press F8. Stop on unexpected motion.

## Vehicle list and map markers awaiting live checks

Include DT-0330 and DT-0331 from `hotfix/1.3.0.1` in the next owner beta, planned as B033.11. Rebuild and run the combined checks from a consistent checkout before packaging. The installed B033.10 does not include these changes.

- **DT-0330** reads the latest local set of enabled mods for Layers > Vehicles. It ignores the host's temporary set and refreshes a previously scanned list when mod folders change between sites. This filter applies to the selector only.
- **DT-0331** keeps nearby stock markers visible and uses the seated machine's transform for heading, with a red vehicle symbol when heading is unknown. A nearby modded or unnamed machine can still be suppressed while seated because it may be an attachment. The original cause of the reported missing spawn remains unconfirmed.

Offline tests used simulated mod logs, files, machines and positions. Before the unit wrap merge at `2285d89`, 81 native tests, integration, plugin and Standalone builds and Standalone smoke passed. The [live checks](FEATURES.md#vehicle-list-and-map-markers) remain open, including the new heading read in the game.

## B033.10 Complete installed for local owner testing

`B033.10-d1776307-3c83a03fbbb7` targets Steam public 27535554. The private archive includes the working shortcut changes on top of d177630. All 468 source inputs matched at installation. Use the archive for this number. Live verification and sharing approval are pending.

DT-0326 moves Add point here to Alt+Insert so Operations can keep Alt+P. DT-0325 moves Cycle limiter to Alt+F7 to avoid the excavator coupler. Alt+T still toggles the limiter. On first launch, exact old defaults move once. If a replacement has an S&D binding, the affected action is cleared. Check Keys F1 > Controls & bindings.

Offline checks passed for all three packages, including 233 Python tests, 81 native tests, integration, migration, smoke and disposable install checks. The Standalone test host changed only the two expected keys in a copied profile with the retired guest bake option omitted. The installed settings remain untouched until launch.

DT-0329 is the short owner retest. On a copied solo save verify Ctrl+End shows B033.10 and check both keys. With Operations loaded, add road and pad points and undo without starting a route. In a stock excavator, cycle three times with the bucket grounded and verify the coupler remains locked. Check Alt+T twice. See DT-0322 for remaining owner checks. The route map preference in DT-0324 is separate.

## Hotfix and tweaks batch · B033.9

`B033.9-1c210956-410f6aa648ed` on branch `hotfix/1.3.0.1` for Steam public 27535554. It replaces B033.8 and adds three finished pieces.

- **DT-0318** Stock dozer, solo: Ctrl+T and game Hold Grade can both stay on, with a handover limit (15 cm by default). Merged from `feature/dozer-hold-handover` at `652c28d`.
- **DT-0306** The cut and fill tint stays on high ground and while the camera turns. Merged from `fix/grade-overlay` at `6ca377d`.
- **DT-0320** Guide, website and Nexus drafts lead with a first solo road. Update the 1.3.0.0 Hold Grade wording in them at release.

Carried over from B033.8:

- **DT-0235** Ctrl+Num6, the More menu and a new **Bake road** wheel wedge open the Pads preview. Only **Confirm bake** plants. The shared preview in one sidebar is still open.
- **Bake help (DT-0312)** Four steps in Pads, English and Chinese. Guest bake notices are translated.
- **DT-0275** Coverage wait, 5 to 60 seconds, default 5.
- **DT-0307** Alt+P adds a point underfoot to the road or pad edited last.
- **DT-0281** Layers > Lines hides the straight links. Points, labels, curves and grades stay.
- **DT-0270, DT-0271** Notices clear the legend and toolbar. Alt+End no longer replaces a bake result.
- **DT-0305** Clearer tips for detail modes, cut and fill, and see-through.
- **DT-0276** Larger vehicle markers and minimap zoom to 2 km, merged from `feature/map-vehicle-markers`.
- **From B033.7** DT-0286, DT-0287, DT-0295 and DT-0300 (`b81f7c3`).

Offline only: all three editions built. 81 native tests, both integration suites, the Standalone and Complete smoke and install checks, and 233 Python tests passed. All 12 visual pictures match. Crew Lab last ran on B033.8. At the furthest map zoom contours look blocky.

**Original B033.9 route.** Avoid the conflicting Alt+P and Alt+Y shortcuts on this build. Use the new shortcuts above for the retest. Use a copied solo save. Check that Ctrl+End shows B033.9 and record results against that beta.

*Walk, about 10 minutes*
1. Select a banked road point and press Ctrl+Num6. Nothing plants. Read Pads > How baking works, then confirm, check the grid and undo. Repeat from Bake road on the second wheel page.
2. Try a bake that is refused and tap Alt+End. Both messages stay readable and clear of the legend, with Pads open and closed.
3. Raise a point on one road, walk past its end and add points at three spots. Repeat on a pad. Undo.
4. Choose Road only with depth on. Ground 5 to 10 cm high shows red. The colours stay while you turn the camera.
5. Turn Layers > Lines off and on. Read the three detail and depth tips. Zoom the map and minimap out and check the vehicle markers.

*Cab, about 15 minutes*

6. Use Alt+V to a machine 20 to 40 m away, then one over 100 m away. Tap Alt+Home twice.
7. Stock excavator with the delivered digging bucket: hold boom and arm along a steep road near grade in Hard, then Soft. Use the limiter settings on this build.
8. Set Coverage wait to 20, drive the blade off the road and return.
9. Stock dozer on a clear site: follow [machine.holdshare](CHECKLIST.md) for Ctrl+T with Hold Grade. Take F8 after each handover. Stop on unexpected motion.

Guest changes need a second PC and stay open. The B033.9 baseline is pushed. B033.10 supersedes B033.9 on the owner machine. The owner ran the solo route. See DT-0322 for results and open checks. Sharing remains pending. The version number is still 1.3.0.0 until a release is authorized.

## 1.4.0.0 published on 28 December 2026

[GitHub](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.4.0.0), the [website](https://srp1612.github.io/dirttown-survey-design/) and [Nexus](https://www.nexusmods.com/dirttown/mods/397?tab=files) are live. All eleven GitHub SHA-256 digests matched the [five base archives](signoff/1.4.0.0.md) and [six staging archives](releases/1.4.0.0-staging.md). All eleven current Nexus files cleared scanning. Earlier quarantines on 1.0.0.0 files 1551 and 1552 remain untouched.

Verified the descriptions, changelog, twenty gallery images in order, four inline examples and unchanged header and primary image. The site check matched 146 files, including the English PDF. The Express pass covered packaging and offline smoke tests. The earlier owner runs are separate evidence. Full regression, multiplayer and further localization remain open. The [Discord announcement](https://discord.com/channels/1583524194971426859/1583525717998706821/1587133218727927943) covers all three Steam branches.

## 1.3.0.0 published on 24 December 2026

[GitHub Latest](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.3.0.0) and the [website](https://srp1612.github.io/dirttown-survey-design/) shipped from `59d209f`. Express passed with zero failures or warnings, including offline smoke tests in all three editions on Steam public 27535554. All five GitHub assets match the [reviewed SHA-256 hashes](signoff/1.3.0.0.md). Complete includes Mod Loader 4.1.1. Verified all 124 website files including the English PDF.

[Nexus](https://www.nexusmods.com/dirttown/mods/397?tab=files) cleared Standalone 2099 and Complete 2101 as main files, plus Plugin 2102, Tools 2103 and the Simplified Chinese guide 2104 as optional downloads. Verified the listing, changelog, 20 gallery images, eight inline images and unchanged primary image and header. The turn and coverage examples appear at positions 16 and 20. Discord has the [announcement](https://discord.com/channels/1583524194971426859/1583525717998706821/1585635695005929565), [download guide](https://discord.com/channels/1583524194971426859/1583525728383664169/1585635006196490412) and [changelog](https://discord.com/channels/1583524194971426859/1583525723103166474/1585635089134657670).

Guest Game stakes on an unmodded host and the [turn preview](research/lowboy.md) remain experimental. Interrupted moves can duplicate a stake and interrupted splits can lose one. [Live multiplayer, recovery and driving checks](TESTING.md#13-experimental-checks) remain open.

### B033.6 for staging4

The [GitHub prerelease](https://github.com/SRP1612/dirttown-survey-design/releases/tag/B033.6-staging4) at `eb9f827` targets staging4 build 27634278. Complete uses Mod Loader 4.1.4. Nexus cleared optional downloads 2097, 2098 and 2100. [Discord](https://discord.com/channels/1583524194971426859/1585327829040631870/1585635621001494639) carries the same three archives and two text files as GitHub. The approved public copies change only support instructions. All DLLs match the tested packages byte for byte. The public copies passed repeat scans and all five GitHub digests matched.

Solo checks covered three-point road creation and whole-road Undo with Complete and Standalone. Plugin checks were offline. Keep the game branches and their loaders separate.

## Earlier builds

B033.5 superseded B033.1 in the private beta series. The following installation notes describe earlier sessions.

**B033.1 combined owner beta at installation.** Older Survey and Design settings, projects and folders were removed from the game and saved in the local `before-B033.1-Complete-20261223-104249` backup, with restore steps. `B033.1-7842b8a2-682281d94df2` is the first build under the [beta series numbering](RELEASING.md#owner-beta-series). Built on `beta/vehicle-symbols` with `main` merged, it adds multiplayer sync fixes, host crew measurements, the recorded blade rest fix and the opt-in loader height and follow tests to B033's map and vehicle work. The full gate passed in all three editions, including 81 native tests. Crew Lab stays a separate build. Live verification and sharing approval are pending.

**B030 loader baseline. Superseded by B033.1.** `B030-ae033529-2fe747bc0e02` on `beta/vehicle-symbols` adds [read-only wheel loader input diagnostics](TESTING.md#stock-wheel-loader-input-check) to B029. Check manual lift, lower, curl and release. Loader height remains guidance only. Crew Lab stays separate. Live verification and sharing approval are pending.

**B029 map and fleet baseline.** `B029-ae033529-01efd347e10f` combines directional vehicle previews, matching trailer dropdowns, minimap zoom, existing-ground contour cleanup, live machine markers and the delivered stock digging bucket fix. Use the vehicle checkout for the swept path checklist.

**B024 combined vehicle baseline.** `B024-ae033529-e9e049640fe8` joins B023's vehicle discovery, the camera hotfix below and the truck and trailer swept paths from B022. Built in the `beta/vehicle-symbols` worktree from merge `ae03352` plus main's uncommitted changes. All 405 inputs match. The full gate passed, including 74 native tests, and Defender 1.467.133.0 found no threats. Use the numbered archive to install. Check [machine.camera](CHECKLIST.md#compare-nearby-and-distant-seat-changes), [machine.discovery](CHECKLIST.md#check-automatic-vehicle-profiles) and the swept path against a driven bend. No live result or sharing approval. Swept paths stay outside main until that drive is reviewed.

**Unreleased camera hotfix.** S&D machine switches replace the game's 20 m/s camera glide with a 0.3 s one, or a cut from 45 m. Both editions built on 23 December. Smoke and 73 native tests passed. Check [machine.camera](CHECKLIST.md#compare-nearby-and-distant-seat-changes) in the first beta after 1.2.0.0.

**Unreleased vehicle discovery.** The shared [startup scanner](ROADMAP.md#automatic-machine-and-implement-profiles) generates file-based drafts. Run the [offline checks](TESTING.md#startup-vehicle-profiles) and verify [machine.discovery](CHECKLIST.md#check-automatic-vehicle-profiles) with a numbered owner beta. Confirm K11 and K8 blade recovery, a PC900 bucket swap and WA900 forks. File estimates alone cannot establish neutral position or hydraulic response.

**1.2.0.0 published on 22 December 2026.** The full release gate passed at `3205b62` with zero failures or warnings. [GitHub](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.2.0.0) lists the five [signed-off SHA-256 hashes](signoff/1.2.0.0.md). [Nexus](https://www.nexusmods.com/dirttown/mods/397?tab=files) cleared all five scans. The public download controls and scan links matched the expected files. Nexus verification covered the listings and scans without downloading the ZIPs again.

The [Nexus description](https://www.nexusmods.com/dirttown/mods/397), changelog, header, walking-route thumbnail, [18 gallery captions in order](nexus/gallery-1.2.0.0.toml) and seven inline images were checked live. The [homepage](https://srp1612.github.io/dirttown-survey-design/), [guide](https://srp1612.github.io/dirttown-survey-design/GUIDE.html) and [translation review](https://srp1612.github.io/dirttown-survey-design/zh-CN-review.html) matched the tagged HTML. Linked images, posters and clips responded successfully.

Posted on the S&D Discord without mentions. [Downloads and links](https://discord.com/channels/1583524194971426859/1583525728383664169/1585157135405162526) · [Changelog](https://discord.com/channels/1583524194971426859/1583525723103166474/1585157242154647602) · [Announcement](https://discord.com/channels/1583524194971426859/1583525717998706821/1585157329031266324). The verification and delivery receipts stay in the local release packet.

**B022 vehicle prototype only. Superseded by B024.** `B022-ba238125-e2204bb691f0` on `beta/vehicle-symbols` includes the 1.2.0.0 candidate at `3e5078f` and `prototype/tractor-lowboy` at `6a8751b`. B021 is superseded by the key reference correction. The vehicle code is unchanged between these betas. All 399 archived inputs match. The three packages verified, including 73 native tests and the swept path suite. Use the numbered archive for any requested installation. In Layers > Vehicles choose a rig, then verify pinning, Flip route, rescan and clearance against a driven bend. Some controls are English only. No live result or sharing approval.

**1.2.0.0 Complete installed for release testing.** The owner deferred [ten gameplay checks](TESTING.md#release-1200-check) and the [Chinese detail view unit wrap](releases/1.2.0.0.toml) for this release. Follow up under DT-0005 through DT-0014 and DT-0003. Keep B022 separate. Multiplayer remains experimental. Ask hosts and guests to report what each sees after reconnecting, including MATCH, revision and Original HOST. See the [report](../docs/GUIDE.md#earthwork-report) and [Add to](../docs/GUIDE.md#independent-sd-elements) instructions.

B019 and later include [Ground change beyond tolerance](TESTING.md#private-beta-b019) and the latest Simplified Chinese preview through `0cbf278`. The comparison uses fixed locations even with design layers off. The [guide example](../docs/GUIDE.md#check-what-is-left-after-a-pass) shows unchanged ground. Capture a positive count before refresh, the new baseline afterward and an unavailable sample separately. Follow the [download scan and detection procedure](RELEASING.md#download-scan) for each new candidate.

**New in B020.** The report, selection headings and clear notices now follow the language setting. The [Full slip](../docs/GUIDE.md#volumes-ctrlb) now puts current quantities and warnings ahead of point guidance on short screens. The earlier selected summary clipped the last warning. Headless glyph checks pass in English and zh-CN at 1280 × 800 and 1920 × 1080. The [English summary](../docs/GUIDE.md#volumes-ctrlb) and [Simplified Chinese example](../docs/GUIDE.zh-CN.md#工程量与完成度) show how HERE can read ON GRADE with the project only 0.3% complete. Hide current quantities with Ctrl+B to see lower controls if needed. Keep build-specific results on the private sheet. For ZH-FIELD, select R03.2 and R03.4 on foot, close the map and check both views with the cursor locked during and after a notice. Clear and repeat. Check default, changed and unbound keys in each edition.

**Road sections on joined roads (`153f66c`).** B019 bug, fixed in B020. In B019, every **Road section** fails with "Cannot locate both endpoints" when a road's join curve uses its whole lead-in. Offline tests cover tied starts, ends and game anchors. See [QTY-JOIN](TESTING.md#release-1200-check) for the candidate check. Keep the [B020 checks](TESTING.md#private-beta-b020) specific to that beta.

**Optional Chinese guide.** The [partial translation](../docs/GUIDE.zh-CN.md) is a separate manual download under Nexus Optional Files, slot `8675616`. Both the listing and file description carry the bilingual apology and promise to keep improving the translation. Keep the [five public archives](RELEASING.md#build-and-approve) separate from the three private beta downloads.

## Build and release status

| Scope | Verified state |
| --- | --- |
| Public | [1.4.0.0](#1400-published-on-28-december-2026) for Steam 27535554. Standalone and Complete are the main Nexus downloads. |
| Staging | [Separate 1.4.0.0 downloads](releases/1.4.0.0-staging.md) for staging4 27634278 and staging5 27700264 are optional. |
| Source | Tag `v1.4.0.0` and `site` point to `984c65c`. Staging sources are `32995ab` and `a0c4a3c`. |
| Steam | Public 27535554 now has the published 1.4.0.0 Complete DLL with Mod Loader 4.1.7. The tagged rebuild passed offline Plugin, Standalone and Complete checks. The published DLL passed the offline host test and matched the installed SHA-256. No game launch after installation. Keep the [open cases](TESTING.md#release-1400-check) separate from package checks. |

**Earlier evidence.** B010 (`B010-93eef89c-ade8ddfeabff`) added host save handling and F8 diagnostics. B009 (`B009-d9f80732-b5666b52f952`) combined the B008 fixes in `914fd56` with the Chinese pilot through `9a6bf54`. Clone DLL and key card confirmed B009 on Dirt Town `8bc760ee0dcf`. B008 and B009 archives verified. B009 passed 185 Python tests, 68 native executables (16,544 map checks), integration, migration, smoke and disposable installs. The separate clean `d9f8073` test run passed with AddressSanitizer. The full public gate remains outstanding for any new candidate.

## What the playtests established

- **B008, three loops.** Switch to Edit preserved the preview, orange coverage was advisory and the 10° road preview fit 130 stakes. Reversed endpoints gave the same 256 + 10 subdivision preview. Cancel preserved selection. [#68](https://github.com/SRP1612/dirttown-survey-design/issues/68) selected list, [#69](https://github.com/SRP1612/dirttown-survey-design/issues/69) directional selection, [#70](https://github.com/SRP1612/dirttown-survey-design/issues/70) menu placement and [#73](https://github.com/SRP1612/dirttown-survey-design/issues/73) measurement are closed on development evidence, pending publication. #58 is also closed.
- **B009, one loop.** The capacity notice kept 130 intact. The 20° refusal identified 6–7 and suggested 1–5 for 34 stakes. Preview and Cancel worked. Spacing locators showed the offending pairs. Scene attribution matched sampled views. The road label held its position when the coincident pad appeared. Moving labels and the cause of world stutter remain open.
- **Grade retest supersedes the fixture blocker.** Out-of-bounds roads blocked edits in run 2. Run 3 used the corrected project on unchanged B009. The pilot showed Chinese New pad controls. At a fixed position, HERE showed green ON GRADE in both languages. A 1 m change in each direction gave red CUT / 需挖 and blue FILL / 需填 at 3.28 ft. Each Undo restored all 174 points numerically. The older blocked checklist entry concerns the original fixture. Full language behavior remains open.

## In-game checks still pending

Owner checks in priority order. Record edition, beta, steps, expected and observed results privately. Use the corrected project for these example counts.

1. **[#67](https://github.com/SRP1612/dirttown-survey-design/issues/67) and bake safety.** With one free colour, subdivision must refuse without changing stakes. With two, reverse the long-road endpoints, preview 256 + 10, then confirm separately. Check both native grids, spacing and Hold Grade on each side for a continuous join without duplicate stakes. One Undo must restore both colours, unrelated stakes and source. Also double-click Switch to Edit on a notched pad without planting, cancel, compare trim and orange coverage, then plant the 10° road separately and check both banked edges and Undo.
2. **[#66](https://github.com/SRP1612/dirttown-survey-design/issues/66) and performance.** Approach crowded IDs, stop, reveal and select the shared point. Check stable IDs, grades, curve labels and crosshair priority. Compare identical quiet world views with recording off and on, away from dumps. The offline probe fell from 59 jumps to zero in 60 frames.
3. **[#51](https://github.com/SRP1612/dirttown-survey-design/issues/51).** Walk across grade, cancel a Chinese one-corner draft, test narrow tooltips, missing glyph fallback and English restoration with units intact. Check another game language and runtime. Get fluent review of terminology.
4. **[#72](https://github.com/SRP1612/dirttown-survey-design/issues/72).** Register a modded setup without movement, reload and check guidance, centre and tips, override, coverage loss and recovery. Check calibration cancellation, saved response and disarm on attachment changes. [Workshop replay](TESTING.md#offline-workshop-vehicle-suite) covers definitions only. Manual Nexus installs and new presets are separate follow-ups.
5. **Regression and guide evidence.** Check loader notifications, metric and narrow warnings, disabled junction/loop actions, ground versus snap measurement, loop closure with curves off/on, selection move/cancel/Undo/reload and both lower menu corners at scale. Guide editor should review owner captures for the join and selected labels before updating [shots](SCREENSHOTS.md) and changelog.

## Parallel work and release dependencies

- **Multiplayer review, merged from `fix/multiplayer-sync` at `e94751e`.** Fixes host moves and heights never reaching guests, one leftover connection blocking later guests, lost sync after a reconnect into another slot, and false wrong-site refusals on custom maps. Both editions built. 72 native programs, integration, migration and smoke passed. A guest log from 22 December resolves its host and slot. Nothing has been checked with two PCs. Run MP-MOVE, then MP-REJOIN, in [Testing](TESTING.md) on matching builds when authorized. B013 and B014 have these faults, so do not judge auto sync on them.
- **Automatic sync.** Run [design.auto](CHECKLIST.md#follow-the-steam-host-automatically) and MP-AUTO in [Testing](TESTING.md) with the same beta on host and guest. Check a bank and colour rule change during survey transfer, matching Original HOST codes, reconnect, manual fallback and restoration on leave. Repeat with seven guests and mixed versions. Keep paired F8 reports private.
- **Multiplayer follow-up.** Routine autosaves reproduced the host refusal offline. The fix consumes writes to the current save and still guards real save changes. For the first hosted session after owner approval, use [road.coop](CHECKLIST.md#edit-a-hosted-road-after-autosaves) on a named Game stakes copy. Test 6 m to 4 m after an autosave, Unlink after another, then Undo each. Check guest restrictions and compare after reconnect. On refusal, keep paired F8 reports private and inspect the host's Game stake save check.
- **Simplified Chinese preview** shipped in 1.2.0.0. Use the [live review sheet](https://srp1612.github.io/dirttown-survey-design/zh-CN-review.html) for corrections. Retain the [catalog and live checks](LOCALIZATION.md) and the outstanding unit-wrap retest.
- **Vehicle design** is pushed to `prototype/tractor-lowboy`, outside B020 and the 1.2.0.0 release. The scanner and swept paths in `6a8751b` passed offline checks. Test rescan and compare predictions with driving later. Manual design only. No automatic road fixes, widening, steering or machine control. Separate from #72.
- **Integrator and owner** reconcile feedback and intended changes before packaging. Follow [private beta rules](RELEASING.md#private-volunteer-betas). Install archived Complete only on request after backup. A package change needs a new number and owner test. Sharing requires approval for that exact set.
- **Release owner** confirms scope and date, refreshes [tests](TESTING.md) and sign-off, and checks fresh installs, upgrades, designs, bindings, imports, rollback and [remaining live cases](FEATURES.md). For [#71](https://github.com/SRP1612/dirttown-survey-design/issues/71), public binaries passed marker inspection. Upgrade from beta, verify the loaded DLL and plain Ctrl+End headings in both sources. Co-op stays experimental pending host/guest revision, permissions and reconnect checks. Repeat the [full gate](RELEASING.md) on final inputs.

[Quick start](../README.md) · [Roadmap](ROADMAP.md) · [Earlier handoffs and release hashes](archive/HANDOFF_HISTORY.md)
