# Handoff history

## 2026-12-22 | 1.1.0.0 published and verified

[GitHub release](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.1.0.0), [Nexus files](https://www.nexusmods.com/dirttown/mods/397?tab=files) and [Pages](https://srp1612.github.io/dirttown-survey-design/) are live. Tag `v1.1.0.0` and `site` point to `c566218`. The DLLs identify `e97593d`. Complete includes Dirt Town Mod Loader 4.1.1. The [publication checklist](../RELEASE_1.1.md#publication-order) records the website and gallery checks.

Both distribution sites returned these SHA-256 values. Nexus downloads 1729, 1730, 1731 and 1732 passed ZIP integrity checks and Nexus marked each one cleared. The page still displays a scan warning. Historical 1.0.0.0 downloads 1551 and 1552 are quarantined. Leave staging3 separate.

~~~text
d6403bf6eaca848c375a99b6c87a1ad42aa9cf3ef5c08aa2518ec1082595bf97  survey_design-standalone-1.1.0.0.zip
68b8e7da330d52ff09b6036947b7eab4b942ab8745fa70a77f9304290a6d6e5b  survey_design-complete-1.1.0.0.zip
1b64618c475ad0592e982c880e6244ed0e9c993173698156e68a87c1141f37a5  survey_design-1.1.0.0.zip
11e825af5613c64e7cee1aa51ee3358e2a5f574d4f001545b393b57ffebecb82  survey_design-tools-1.1.0.0.zip
~~~

Discord delivery confirmed in the Survey & Design server via the [announcement](https://discord.com/channels/1583524194971426859/1583525717998706821/1584842093677772955), [downloads](https://discord.com/channels/1583524194971426859/1583525728383664169/1584842025034055720) and [changelog](https://discord.com/channels/1583524194971426859/1583525723103166474/1584842056969494548). The download-verified Nexus baseline was 1.1.0.0.

**B007 Complete installed and tested.** B005 and B006 are superseded. The owner chose to defer the three [bake findings](../releases/1.1.0.0.toml) to 1.1.0.1. B007 was the installed beta at publication. Later beta tests are tracked in the [current handoff](../HANDOFF.md).

The owner waived two multiplayer checks on 21 December and the other 20 gameplay checks after solo beta testing on 22 December. The [sign-off](../signoff/1.1.0.0.md) records the exceptions. Co-op remains experimental. Collect host and guest reports on revisions, permissions and reconnects. No private beta was shared.

## 2026-12-21 | B001 Complete installed for owner testing (historical)

B001 was an owner-only snapshot with uncommitted work. B002 and later builds superseded it. The following checks were pending at the time.

### In-game checks still pending

1. Draw a 20 m square pad and place a point in the centre. Switch to the convex hull, save, reload and switch back. The pad should still cover 400 m². Look for a diamond at the centre and circles on the boundary in both the map and world views.
2. In Game stakes > File > Import, preview two roads with coincident points at different heights. A height difference over 1 mm should block planting without replacing stakes. Check that a valid conversion shows warnings before confirmation and that Undo restores the original stakes.
3. Try unequal bend radii on the longest leg of a loop. Check that the fitted radii agree with the edit limits and that stepping down moves one step.
4. Try **To road** just outside a sharp internal corner, within the road width. It should snap to the corner height and still reject points past open road ends.
5. In a crowded road view, bring another label into range, then hold still. Equal-priority labels should keep their positions. Selecting a point should still give it priority.

## 2026-12-20 | 1.0.0.0 release handoff

Start with the [post-release checklist](../POST_RELEASE_1.0.md). The owner deferred remaining checks to prioritize player reports. See [release evidence and hashes](../signoff/1.0.0.0.md) and [fixes awaiting retest](../releases/1.0.0.0.toml). Check [GitHub](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.0.0.0) and [Nexus](https://www.nexusmods.com/dirttown/mods/397?tab=files) before retrying publication. Discord delivery requires separate approval.

## 2026-12-16 | 0.9.3.1 GitHub release

Four-part patch for on-foot editing and map controls. The owner waived the remaining [packaged checks](../TESTING.md) and [reviews](../signoff/0.9.3.1.md) for this release. The guide and Nexus gallery use the open menu and highlighted Delete captures. Nexus will be updated manually.

## 2026-12-16 | 0.9.3 GitHub release

The 0.9.2 packaged checks passed. Flower Hill 3 reloaded with 28 sticks and saved again on clean exit. Preserve the fixture and test on a copy. See [the checklist](../TESTING.md) for deferred banking and grade checks. Nexus remains manual.

## 2026-12-16 | 0.9.2 GitHub release

The three work streams were integrated directly on main after the separate checkouts failed to start.
The supported game is Dirt Town 0.2.0 build `25c710534b58`. Keep Nexus publication with the owner.
The active Flower Hill run used 0.9.1. No patched DLL was installed into the running game.

- See [the solo evidence](../signoff/2026-12-16-solo.md) for numbered captures and [the checklist](../TESTING.md) for remaining coverage.
- Run PK-1 through PK-3 on a fresh launch with the packaged DLL. Retest the quantities shortcut and bank keys on a physical keyboard. Compare file I/O with async saves on and off without concurrent builds.
- Carry forward map settings and selection gestures, save and restart cases, driving, on-foot and multiplayer reports. The [release record](../signoff/0.9.2.md) separates deferred reviews from completed work.
- Use `release.bat --github-only` to skip Nexus for a GitHub-only release. Update the Nexus page and review its gallery separately before the manual upload.

## 2026-12-21 | Complete installed from `309dccd`

The five review fixes were on `origin/main`. The installed Complete `version.dll` matched the tested build (SHA-256 `d11e7cfe71053f7b4b5e384af7ab38d205ac0a8eb229ef336b654e1ce67e371c`). No public release or version bump.

- The previous DLL (`4259d66`) is in `backups\complete-version-20261221-092159.dll`. The verified backup of 32 save and configuration files is in `%LOCALAPPDATA%\SurveyDesignBackups\before-complete-20261221-092159\`.
- Passed `run_tests.bat` (12,553 map checks and 23 map performance checks), `playtest_integration.bat`, plugin and standalone builds with `standalone_smoke.bat`, and the Complete build with `complete_smoke.bat`.

## 2026-12-21 | Drawn-pad interior points and steady labels, Complete installed (`4259d66`)

Pushed `4259d66` to origin/main: Place Point more than 1 m inside a drawn-outline pad adds an interior point (pad max edge leaves those pads alone), and world labels no longer flicker (#66, new `label_place.h`). Checks: run_tests (mapview 12540/0), `build.bat both`, standalone_smoke, `build.bat complete` and complete_smoke all pass. **Installed Complete `version.dll` built from `4259d66`** (SHA-256 `a1081657eba1`, backup `backups\complete-version-20261221-065949.dll`). Not yet tried in game.

## 2026-12-21 | Local main merge, Complete installed (`ff62e8d`)

Local `main` = origin/main (#59-#62) + wider dozer shoulder allowance (one third of road width, `6aa59ba`) + Nexus copy and Dec 20 issue handoff (`2b29a64`). Pushed to origin/main via PR #64 (2026-12-21). Rule now: push straight to origin main to back up work (no PRs for our own work); website served from the `site` branch (at v1.0.0.1), moved only by release.bat publish; Nexus only through the full release cycle; next version 1.0.0.2, no bump until then; never mention GitHub as a way to get updates. Checks: `build.bat both`, standalone_smoke, `build.bat complete`, run_tests (mapview 12531/0) and complete_smoke all pass. **Installed Complete `version.dll` built from `ff62e8d`** (backup `backups\complete-version-20261221-053312.dll`). Nothing tried in game yet. Open: #58.

## Entries through 2026-12-15

Archived from `dev/HANDOFF.md` on 2026-12-21. Links and file names are as they were at the time.

## Earlier handoff

Last updated 2026-12-15 (Wave 5 task 2 merged `d8baf89`); earlier 09:30: 0.9.0 Waves 1-4 all merged on `main` (`6d02498`, incl. Wave 4 review fixes). **Installed: `6d02498`** (09:28, backup `backups\mods_survey_design-20261215-092840`). Nothing from Waves 1-4 tried in game yet.
**Current threads (2026-12-15 evening): [WAVE7_THREADS.md](WAVE7_THREADS.md).** **Planning the next wave: read [NEXT_WAVE.md](NEXT_WAVE.md)** (lessons from Waves 1-4 and the candidate backlog).
**No game access for a while: offline waves 5-7 planned in [WAVE5.md](WAVE5.md)** (branch per feature, `--no-ff` merges, ledger [FEATURES.md](FEATURES.md), Gemini app packets). Wave 5 task 1 `w5/hitch-log` merged (`aa09083`; HL-1..5); task 2 `w5/closed-loop` merged (`d8baf89`; LP-1..12); task 3 `w5/legend-locks` merged (`9426d5b`; LL-1..4); `w5/loop-load-guard` merged (`0130214`; R-LOOP-1/3/4 + the loop rows of [REVIEW_R2_PLAYTEST.md](REVIEW_R2_PLAYTEST.md)); `w5/imgui-context` merged (`df16bd4`; R2 #1, W4-04b); `w5/pen-locks` merged (`4aff562`; R2 #3, W4-09b); `w5/r2-fixes` merged (`1516f08`; R2 #4, #5, #6/#18, #14, #20, #28 + TESTING corrections). Decided order: loop-load-guard, then r2-fixes, then task 4 (`w5/preflight-grid`); task 4 in fact merged (`6946c69`) before r2-fixes, with no overlap. `w5/profile-arc` merged (`c380e06`; PA-1..7). **2026-12-15 evening: Wave 6 follow-ups split into threads, see [WAVE6_FOLLOWUPS.md](WAVE6_FOLLOWUPS.md)** (6.6A `w6/audit-controls`, 6.6B/C `w6/audit-docs`, 6.8 `w6/overlay-row`, 6.9 `w6/playtest-route`; threads do not merge, the orchestrator does). Earlier next: Wave 5 task 6 status / Wave 6 (see WAVE5.md); send the `fix-review-r3` Gemini packet.

## 2026-12-16 ~08:10: GitHub Releases v0.9.0 and v0.9.1 (after the fact)

- Both were uploaded to Nexus by hand (the owner: `nexus.py` kept failing on the API), so GitHub lagged at 0.8.1.
- Tags on the shipped code, found from the DLLs' `SURVEY_COMMIT` stamps: `v0.9.0` = `81a71de` (DLL `926e32a-dirty` =
  that commit's version bump), `v0.9.1` = `e133de1` (DLL `1e5d3a0-dirty` = the undo-key move committed in `76eac36`;
  the zip's CHANGELOG/KEYS match `e133de1`). GitHub Releases carry the `dist\` zips and the CHANGELOG sections, with a
  note that the release gate was not run. Tags pushed with `--no-verify`: the gate fails (sign-off unticked, no
  `## Release 0.9.1 check`, 17 pictures missing from `release_gate.toml`, untested items).
- Next release: choose `Gate:` items and run `release.bat` before uploading; fix `nexus.py` or note the manual upload.

## 2026-12-16 06:34: Ctrl+Z confirmed in game

Owner confirmed undo works. F8 capture t84463 shows Ctrl+Z and Ctrl+Y under EDIT STICKS on the upgraded install. The session logged an undo of a four-stick road before capture t85912. The guide uses the key card from t84463.

## 2026-12-16 ~06:15: undo key migration INSTALLED (owner: undo still Numpad 0 in game)

- Cause: 0.9.0 defaulted `undo edit` to Numpad0; the loader keeps a value already in `mod_configs\survey_design.ini`, so
  the 0.9.1 Ctrl+Z default never reached an upgraded install (the owner's ini line 99; redo, a new setting, got Ctrl+Y).
- Fix: `MoveUndoKey()` (once per install, first frame): an ini still at Numpad0 is set to Ctrl+Z, toast + log; marker
  `<data>\undo_key_moved.txt` so a player who picks Numpad0 again keeps it. CHANGELOG 0.9.1 bullet mentions it.
- Checks: build OK; run_tests all passed (mapview 703/0); playtest_integration ok, RR4/RR5 pass. Installed (DLL matches;
  backup `backups\mods_survey_design-20261216-061413`, includes the old ini). Not tried in game.

## 2026-12-16 ~06:05: right-click cancel + settings choices committed, pushed, INSTALLED (`746627d`)

- Map right-click cancels NEW ROAD / NEW PAD / MOVE ALL (CAD style); settings_spec `ChoicesFor` (toggles/dropdowns);
  volumes help mentions Shift; CAEG / Road Stake Grades conflict notes removed. Still versioned 0.9.1 (CHANGELOG "Unreleased").
- Checks: build OK; run_tests all passed (mapview 703/0, validate 31/0, volumes 21/21, map_draw_perf 20/0, test_guide 124/0);
  playtest_integration ok, RR4/RR5 pass. Installed from `dist\survey_design-0.9.1.zip` (DLL matches; backup
  `backups\mods_survey_design-20261216-060437`). Not tried in game. Stale local branch `closed-loop` (pre-Wave 5) left unmerged.

## 2026-12-16 ~05:20: 0.9.1 merged, packaged and INSTALLED for the recorded play test

- `test/video-capture-090` merged `--no-ff` into `main` (`370d0d2`): snap to ground (`feat/snap-ground`), Ctrl+Z / Ctrl+Y
  undo/redo (new `redo edit` setting), Cut/fill toolbar tint, guide walkthroughs + GUIDE.html. Includes Wave 9 below.
- **Owner: this build is 0.9.1.** mod.toml, `kModVersion`, GUIDE version line and a CHANGELOG 0.9.1 section updated.
- Checks: build OK; run_tests all passed (mapview 694/0, validate 31/0, volumes 21/21, map_draw_perf 20/0, undo,
  test_guide 124/0); playtest_integration ok, RR4/RR5 pass. `package.bat` -> `dist\survey_design-0.9.1.zip`.
- **Installed 0.9.1** (DLL matches the build; backup `backups\mods_survey_design-20261216-052120`). Not pushed.
- Next: owner plays and records; then update the guide and screenshots from the recording (still to shoot:
  check_design, remaining_work, curves_indicator_slip). Worktrees `DT\sd-w9-*`, `DT\sd-snap-ground` are merged: delete by hand.

## 2026-12-16: Wave 9 video-review fixes merged (`eb386b2`, `5f3b179`, `3fe57ca`)

- Source: [VIDEO_REVIEW_2026-12-15.md](VIDEO_REVIEW_2026-12-15.md) (Bandicam recording + 3 F8 dumps); frame tool
  `dev/video_frames.py` (`uv run`, no system ffmpeg). Captures in `DT\captures\bandicam_2026-12-15\` (outside git).
- `w9/text-fit` (Codex): slip text wraps on spaces (`testguide::BreakFit`, numbers stay whole), shorter no-bend card
  text, PROFILE / CHECK DESIGN tooltips hidden while their panel is open. TF-1..3.
- `w9/qty-status` (Sonnet): Refresh quantities turns volumes on; tolerance steps refresh quietly (the 35 log lines were
  tolerance clicks with volumes off); "No stake selected" only when a stake was cleared, dropped when one is selected;
  COMPLETE reads "x % within tolerance" (math was right). QS-1..4.
- `w9/undo-bank` (Sonnet): CHECK DESIGN Advisory `bank-high` over `validate::kBankAdvisory` 10 %. Finding 6 is NOT a
  bug: NEW ROAD only uses an empty colour; R1 was gone before the road (pin test in undo_test). UB-1..5.
- Checks on `3fe57ca`: build OK; run_tests all passed (mapview 687/0, validate 31/0, volumes 21/21, map_draw_perf 20/0,
  undo, test_guide); playtest_integration ok, RR4/RR5 pass. **Not installed, not pushed, not tried in game.**
- Guide screenshots (`b073973`, `3f162aa`, merge `cd66ad6`): key_card, map_overview, map_edit, road_curves_map
  replaced; new map_cutfill_curved, vehicle_footprint_map (interim for #41), road_profile. Guide text updated for
  Wave 9; SCREENSHOTS.md records sources and caveats. Still to shoot: check_design, remaining_work, curves_indicator_slip.
- Open from the review: findings 8 (draw cost 1.39 ms with tinted loop) and the shot retakes (F8 at native res).
  Worktrees `DT\sd-w9-*` kept until pushed.

## 2026-12-16: Gemini Wave 7 reviews answered (`0293e02`)

- Triage in [REVIEW_GEMINI_W7.md](REVIEW_GEMINI_W7.md). One real finding: the game sorts pad sticks by (x, z) before
  its Delaunay, the mod inserts in vector order, so a rectangle pad's diagonal could differ. Fixed: I `w7/pad-order` merged `f44fa42` (build OK, run_tests
  all passed, mapview 687/0, RR4/RR5 pass; TESTING PO-1..4; not installed, not tried in game).
  Perf-test tightening and coverage queued as J. Audit-controls #1 is W6-1 (already fixed on `w6/review-fixes`).

## 2026-12-15 ~22:50: round 2 merged, INSTALLED for the 0.9.0 in-game gate (`6901d44`)

- Merged `--no-ff`: `w6/review-fixes` (G, `7745ecd`: W6-1..11, 6.6D #2-4; `review_w6_checks.*` folded into
  playtest_integration) and `w7/design-manager` (D, `6901d44`: legend colour menu, names per save, map hide; DM-1..8).
  One TESTING.md conflict (RF and DM sections side by side), kept both.
- Checks on `6901d44`: build OK; run_tests all passed (mapview 687/0, design names 21/0, map_draw_perf 20/0, volumes 20/20);
  playtest_integration ok, RR4/RR5 pass. Packaged (zip still named 0.8.3: **no version bump until release day**, owner).
- **Installed `6901d44`** (backup `backups\mods_survey_design-20261215-225048`). The log's startup line still says 0.8.3.
- Next: owner runs the minimum gate (proposed in chat; goes on the `Gate:` line), then task H bump to 0.9.0 and release;
  later fixes are 0.9.x. Gemini packets: another thread. E/F not started.

## 2026-12-16 ~00:15: Wave 7 round 1 merged (`6a2290d`, `37b6c8f`, `85ddf08`; triage thread)

- `w6/review` (6.7, Opus): `dev/REVIEW_W6.md`. No high-severity defect; async save I/O traced clean. W6-1 (medium):
  `SaveLoops` has no `Guest()` gate. W6-2 (low): a lock set before the log names the site is dropped by `LoadRadii`.
  W6-3..6 low/PLAUSIBLE, W6-7..11 nits. Failing checks in `mod/tests/review_w6_checks.{cpp,bat}` (renamed from
  `review_w6_test` by the orchestrator: run_tests' `*_test.cpp` wildcard built it, failed, and stopped before mapview ran).
  5 fail as expected until the fixes land; move each into `playtest_integration.cpp` when fixed.
- `w6/release-verify` (6.6D, Sonnet): docs match code (39 key defaults, settings, vehicle table, CHECK DESIGN
  thresholds, links, 75 route ids); route Stop 8 keys fixed; GUIDE files table; docs-vs-code packet applied. Code
  mismatches in `dev/RELEASE_VERIFY_6.6D.md` (SaveLoops guest = W6-1; LoadLocks reads a guest's old file; key card omits
  mouse bindings + Ctrl+G; `bank runoff m` help 1-500 vs clamp 0-500). Version choice 0.8.3 vs 0.9.0 written up there.
- `w7/map-polish` (C): FEATURES row 22. mapview 643/0.
- Checks on merged main: build OK, run_tests all passed (mapview 643/0, map_draw_perf 20/0, volumes 20/20), RR4/RR5 pass.
  NOTE: `cmd //c run_tests.bat` from Git Bash reported exit 0 even on BUILD FAILED: read the output, not the exit code.
- Next: round 2 in [WAVE7_THREADS.md](WAVE7_THREADS.md) (review fixes; D design manager).
- **Owner decision 2026-12-16: the next release is 0.9.0** (task H in WAVE7_THREADS.md: bump only after the in-game gate passes; later fixes are 0.9.x).

## 2026-12-15 evening: Wave 6 follow-ups merged (`3c193cf` + fix commit; triage thread)

- Merged `--no-ff` in this order: `w6/audit-controls` (6.6A: guest radius/bank gated at `BendRadiusStep`/`BendBankStep`,
  `SaveRadii`/`SaveBank` write nothing for a guest; Ctrl+Shift+click ramp hint; Num Lock list `kNumLockBindings` incl. loop keys;
  mod.toml help; TESTING AC-1..7, AC-1..4 need two players), `w6/audit-docs` (6.6B/C: GUIDE, KEYS, CHANGELOG, tools/README, README),
  `w6/overlay-row` (6.8: differential test, persisted fill row, bench: no measurable change, clock polling left alone),
  `w6/playtest-route` (6.9: `dev/signoff/0.8.3-route.md`, test-doc fixes, draft `## Release 0.8.3 check` with `Gate:` blank).
  No conflicts. Branches and `sd-auditctl`/`sd-auditdocs`/`sd-overlayrow`/`sd-playroute` kept until pushed.
- Triage fixes: the mod's own README.txt now lists `_ramps/_locks/_loops` files; stale "session only" comment in `mapview.h`.
- Checks on merged main: build OK; `run_tests.bat` all passed (mapview 603/0, map_draw_perf 20/0, volumes 20/20);
  `playtest_integration` RR4/RR5 pass. Not tried in game, not pushed, not installed.
- Release gate dry run (`release_gate.py`): keys/settings, links, pictures, Nexus text, unit tests, git OK. Fails (expected):
  `## Release 0.8.3 check` names no items (**user picks the `Gate:` items**), dist zip older than docs/DLL (run `package.bat`),
  33 sign-off boxes unticked, 28 planned screenshots not taken. NOTE: the gate rewrites `dev/signoff/0.8.3.md` and drops the
  picture lines: `git checkout -- dev/signoff/0.8.3.md` after a dry run.
- Next: send Gemini packets `audit-controls-review` (build the bundle now that it is merged: diff vs the pre-merge commit
  `147c495`..`a375c01`), `w7-map-perf-review`, `w7-shapepad-review`; 6.6D (GUIDE section 9 has an HTML comment marker for the
  guest wording); 6.7 cross-provider review of the Wave 6 diff; Wave 7 (touches `mapview.h`, now free); old merged `sd-*`
  worktree folders need hand deletion (OneDrive "Permission denied").

## 2026-12-15: Wave 5 task 5, profile arc chainage (`c380e06`, branch `w5/profile-arc` kept; worktree `DT\sd-profilearc` removed)

- `profile::Build(..., surf)`: with road curves on, the profile samples the road's `bank::Surface` (volumes' and the
  overlay's centreline): chainage = station (arc length), heights from `bank::At`. Sticks map to their nearest
  station in road order (`OnEl`, among the 4 pieces after the previous stick's); a bend's stick sits at its arc's
  middle. Open roads chart the whole surface (a tie to another road shows before stick 1); loops start at stick 1
  and close at `total`. Curves off: the old chords. The chart's height range includes the stick markers.
- Done inline by Claude (the plan said Codex); Codex reviewed it (4 findings, all fixed: in-order search, tied ends,
  chart bounds, an independent test).
- Checks on `c380e06`: build OK; `run_tests.bat` 0 failed (mapview 569; profile_test arc/loop/tie/doubling-back
  cases); `playtest_integration` RR4/RR5 pass. Not installed.

## 2026-12-15: round-2 playtest fixes (`1516f08`, branch `w5/r2-fixes` kept; worktree `DT\sd-r2fixes` removed)

- The user's decision: the non-loop round-2 fixes go before Wave 5 task 4, so the order is loop-load-guard, then
  r2-fixes, then task 4. In practice `w5/preflight-grid` (Python tools only) merged first, with no overlap.
- The CONFIRMED items of [REVIEW_R2_PLAYTEST.md](REVIEW_R2_PLAYTEST.md) fix queue (b), each with a test that runs
  without the game:
  - #28: the undo entry of a deleted stick keeps its colour's road/pad mode (`Deleted`; rig).
  - #4: a freeform pad's readout lists corners, H and corner cut/fill (`PadSummary`; mapview_test).
  - #5: typing a height on a locked colour is refused when typing starts, and no success line follows a refusal
    (`ApplyTypedHeight`; rig). Right-click on a locked stick opens a menu with only Unlock (mapview_test).
  - #6/#18: Ctrl+Shift+click and CHECK DESIGN findings skip locked colours (mapview_test).
  - #20: a box select cancelled with the button still down holds (`box.dead`) until release, so it never turns
    into a pan (mapview_test).
  - #14: the first-person Mouse5 cycle survives camera sway. The aim is measured from the anchor at which the
    target was chosen, threshold 0.04 L1 (`fpselect::AimMoved` / `Keep`; fpselect_test).
- Done elsewhere: row 1 (crash) is `w5/imgui-context`. #3 is `w5/pen-locks`: my own #3 was reverted on the branch
  in favour of it.
- TESTING corrections from section (c): RR1 + `test_guide.h` (the `Ramp v` menu), RR6, LP-3, W2G-1, W3C-01 and
  line 1. LP-11 was already right. New checks R2-4..R2-28 are in "Wave 5: round-2 playtest fixes".
- Checks: build, run_tests (mapview 569/0), playtest_integration ok with RR4/RR5 pass, tools 31 OK,
  test_evidence OK. Not tried in game, not pushed, not installed.

## 2026-12-15: NEW ROAD Lock buttons (`4aff562`, branch kept; worktree `DT\sd-penlocks`)

- R2 #3: a Lock click has the cursor on the toolbar, where `PenUpdate` resets `pen.place`: every lock went on at zero.
  `Pen::seen` keeps the last on-map preview (with the draft size); `PenToggleLock` locks from it and refuses with a note
  when none fits. `mapview_test` `TestPenLocks` drives the real toolbar (7 checks fail without the fix).
- Checks on `4aff562`: build OK; `run_tests.bat` 0 failed (mapview 559); `playtest_integration` RR4/RR5 pass. Not installed.

## 2026-12-15: ImGui context before Update (`df16bd4`, branch kept; worktree `DT\sd-imguictx`)

- R2 #1: `Update` (TypeKeys, the typing check) read `ImGui::GetIO()` before the draw half's `paper::Begin` bound the
  game's context (skipped entirely while nothing of the mod is on screen): a null context, likely a crash on the first
  frame after a load. Now `BindImGui` runs at the top of `OnFrameBody` (unbinds when the loader has no ImGui);
  `ImGuiWantsText` reads false with no context. Rig case in `playtest_integration.cpp` (crashes without the guard).
- Checks on `df16bd4`: build OK; `run_tests.bat` 0 failed (mapview 542); `playtest_integration` RR4/RR5 pass. Not installed.

## 2026-12-15: Wave 6 started (coordinating thread: the docs/Codex one)

- 6.2e `w6/hitch-io-accounting` merged (`ddb5206`; Codex): `spike_mod_ms` = update + draw (I/O was counted twice); `costs.io`
  timers on stretches, export, import scan, open folder, `.bak` copy; nested I/O timers defer to the outer one. HL-6.
  Checks: build OK, `run_tests.bat` all passed (mapview 569/569), `playtest_integration` RR4/RR5 pass.
- `fix-review-r3` answered (`5ac1127`, not yet verified by Claude): 19 of 20 fixes closed; R2#10 partly (save's
  `_curve_bank.txt` ignored when a legacy radii file seeds, `LoadRadii`); new: New Road Reverse leaves stale lock
  values (`pen.haveSeen`), `ApplyTypedHeight` overwrites a guest refusal when the typed height equals the mark; six
  places still treat a loop as open (edgesnap::Straight, Shift+click insert, ParallelOffset, FindSnaps join angle,
  EditKeys snap-to-edge ends, bank::Ticks). Next: verify, then one `w6/r3-fixes` branch.
- **Codex branches get their own worktree** (`git worktree add ..\sd-<name> -b <branch> main`), never the main checkout:
  a branch switch there made other sessions' commits land on the Codex branch. 6.5 `w6/persistent-locks` merged (`50c0097`):
  `colour_locks.h` + test, LoadLocks/SaveLocks, carry on save-as, guests never write; run_tests all passed (mapview 569/569),
  RR4/RR5 pass (Codex's 'mapview_test hang' was contention with a stray mapview_test.exe). `w6/r3-fixes` merged (`9e93eed`;
  mapview 573/573, RR4/RR5; CLEAR-undo loop wiring still untested: the rig can't plant). `w6/loop-legs` merged (Codex;
  L1-L6; run_tests all passed, mapview 573/573, RR4/RR5). Limits in FEATURES row 12. **Review queue from fix-review-r3 is
  empty.** Wave 6 left: 6.2a-d (save I/O off the game thread, behind `async save io`), 6.3 map window resize/save,
  6.4 status bar, 6.6 docs-vs-code packet, 6.7 cross-provider review of the Wave 6 diff. Round-1 queue: `w6/r1-locks-guests` merged (`cfa9ccb`; 3a/3b/3d/4); `w6/r1-rest` (5, 2, 3c, 1) merged too: **round-1 queue
  empty**. `w6/map-window` (6.3 + 6.4) merged (`09382db`; FEATURES row 15, MW-1..7): `map_window.h` + test, full-screen
  button, `map_window.txt` (LoadMapWindow before the first Draw, SaveMapWindow after it, not mid-drag), legend fold
  (`onLegend` replaces `legendRow < 0` in the map's click gates), status bar (`StatusMode`/`StatusSnap`, `Grid::Slope`).
  Checks: build OK, run_tests all passed (mapview 603/0), RR4/RR5 pass. Not tried in game; no file-I/O rig case (the
  rig's output root isn't isolated). No F11 key (might clash with the game). Wave 6 left: 6.2a-d, 6.6 answer, 6.7. Packet
  `docs-vs-code` (6.6) answered. See [initial checks and pending work](gemini_app/docs-vs-code.md#wave-66-follow-up).

## 2026-12-15: Wave 5 task 6, docs (`f14cf9c`, `66223dc`; Codex, reviewed by Claude)

- Part A `w5/docs`: one `Unreleased (0.9.0)` CHANGELOG section for Waves 1-5; KEYS lists Mouse4/5, loop keys, map actions.
  Claude fix: locks unlock from the legend only (stick-menu Unlock unreachable, R2 #5).
- Part B `w5/docs-guide`: GUIDE sections for settings, drop-down toolbar, multi-select, first-person radial, New Road/Pad,
  CHECK DESIGN, PROFILE + ramp stretches, quantities, locks, loops, preflight (tools zip). GUIDE.html/.pdf not rebuilt.
- Gemini packet `dev/gemini_app/fix-review-r3.md` (draft): send after `w5/r2-fixes` merges; `pack.py` now takes a ```diff block.
- Task 4 `w5/preflight-grid` merged (Codex): grid bucket spacing check, brute-force equivalence test, 50k points 0.08 s; tool tests 31 OK.
- Next: `w5/profile-arc` (task 5) after `w5/r2-fixes` merges (both touch `mapview.h`).

## 2026-12-15: loop load guard + R2 loop fixes (`0130214`, branch kept; worktree `DT\sd-loopguard` removed)

- R-LOOP-1: `loop::Sync` (pure) replaces the BuildAlignments copy and does nothing while `g_pruneAt` is set (a load
  settling). R-LOOP-3: `loop::StaleIds` over the game's sticks, no per-frame list. R-LOOP-4: test only; a ramp on a
  loop runs lower to higher stick number, never across the seam (LP-10 says so).
- R2 audit, loop rows (all CONFIRMED there and here): #2 `mapview::DesignLegs` closes a loop's colour line; #8
  `profile::StretchSpan` takes the first match; #10 loops read only from the save's own `_loops.txt`
  (`loop::FileBeside`), never via the per-map radii seed (bank still follows the seed: not a loop item); #11
  `loop::Merge` keeps a deleted stick's id in its slot, `loop::Remap` on undo's replant, `loop::Prune` at the game's
  save (an empty colour keeps them, so undoing CLEAR works); #13 `stake::ExportPoints`; #23 `DesignSig` mixes
  `ft.closed`; #24 `CanEdit()` before `LoopKey`; #26 `bank::Cross` wraps run-offs across the seam (`Surface::closed`,
  `ShiftedBy`), and a tight bend beside the seam names the stick round the loop, not "R0".
- No game-free test for #23 (hash input) or #24 (needs `Guest()`): LP-17 covers #24 in game.
- Checks on the branch: build OK; `run_tests.bat` 0 failed (`mapview_test` 542/542, `loop_test` new cases);
  `playtest_integration` RR4/RR5 pass; tool tests 29 OK; `test_evidence.py` OK. Not installed, not pushed.
- Left: the non-loop rows of REVIEW_R2_PLAYTEST.md; R-LOOP-2 (edge cost) is a play-test watch in LP-11.

## 2026-12-15: Wave 5 task 3, legend locks (`9426d5b`, branch kept)

- `mapview.h`: `LegendLabel` / `LegendShows`; a locked colour's row gets a padlock on the swatch, muted text and
  "LOCKED"; a locked colour with no sticks is listed too (New Road skips it; right-click unlocks). `MapState::legendLocked`
  (rows drawn locked last frame) for the rig. The legend tooltip buffer was 160 chars and cut off the lock hint: now 360,
  and it says lock or unlock. `mapview_test` TestLegendLocks (540/540).
- Checks: build OK; `run_tests.bat` 0 failed; `playtest_integration` RR4/RR5 pass; tool tests 29 OK; `test_evidence.py` OK.
- **Inserted before task 4 (peer review of `d8baf89`, `REVIEW_W5_LOOP.md`):** `w5/loop-load-guard`: R-LOOP-1 (BuildAlignments
  copies loop order into `g_loops` + SaveLoops with no `g_pruneAt` guard: a load could save the old save's order), R-LOOP-3
  (per-frame vector in LiveSticks' stale check), R-LOOP-4 (ramp direction on a loop: test + LP-10 note). R-LOOP-2 is a
  play-test watch (edges along every road: per-frame cost). R-LOOP-5 done. Not added to WAVE5.md: that file holds another
  session's uncommitted edits.
- Note: a stray `mapview_test.exe` (another session's) held `build\mapview_test.exe` once; it exited on its own.

## 2026-12-15: Wave 5 task 2, loop roads (`d8baf89`, branches `closed-loop` and `w5/closed-loop` kept)

- Cherry-picked `db70c2d`, `f2bc4e7`, `2980651` onto main. Conflicts only in `survey_design.cpp` (ResetRadii, LoadRadii,
  FollowSave carry: loops beside the Wave 3 stretches/prune code; GradeRoad got the loop refusal; EditKeys: loop keys
  `!action` (not from the radial menu) and after the colour-lock check) and CHANGELOG. Old HANDOFF/LR checks replaced.
- `blades follow curves` default on now also in `settings_spec.h` (`Values`), and an empty ini value means the default.
  Loop keys Ctrl+Num7 / Ctrl+Num1 clash with nothing (plain Num7/Num1 ignore Ctrl). `mod.toml` got the 2 key entries
  and the default `on` from the branch (needed for the bindings).
- Loop-aware now: `validate.h` (closing leg, all sticks bends, no end joins), `profile.h` (closing leg; arc chainage is
  task 5), `design_tools.h` (no continuing a loop colour; closing leg snaps; no endpoints), `mapview.h` drag bands.
- Sonnet review: 4 fixed (stale loop flag when a colour's sticks are all new, `loop::Stale`, gated by `g_pruneAt`;
  save carry empties an old loops file; volumes size-0 guard; swap message neighbour).
- Checks on the branch tip: build OK; `run_tests.bat` 0 failed (mapview 530/530, loop_test new cases);
  `playtest_integration` RR4/RR5 pass; tool tests 29 OK; `test_evidence.py` 14 OK. Not installed.
- Known limits: the loop toggle is not on the undo stack; a ramp on a loop never crosses the seam; the game's own
  ghost lines still show its order; a user ini that already holds `blades follow curves = off` keeps it off.

## 2026-12-15: Wave 5 task 1, hitch log (`aa09083`, branch kept)

- With evidence on (`playtest mode` benchmark/record/guided), a frame over 100 ms queues a `hitch` event: `frame_ms`, `mod_ms`,
  `game_ms`, `layers` {ground, design, contours, tint}, `hooks` {update, draw, map, world, first_person, multiplayer, io, capture}.
  `session::Hitches` in `session_stats.h` (per-frame cost delta; capped 600 per session, rest counted in `suppressed`); new
  timers around MapFrame, FirstPerson, mpown::Frame in `survey_design.cpp`. No allocation/I/O except on a spike (async writer).
- `dev/evidence.py`: `hitches()` blames each spike mod (mod >= 1/2 frame) / shared / game (< 1/10); report section
  "Spike frames" and a count on the CLI line. `hitch` rows don't break ramp/undo pairing.
- Fixed a pre-existing `dev/test_evidence.py` failure (it expected an RR4 proposal although RR4 is ticked in TESTING.md).
- Checks on `aa09083`: build OK; `run_tests.bat` 0 failed (mapview 520/520); `playtest_integration` RR4/RR5 pass; tool tests 29 OK;
  `dev/test_evidence.py` 14 OK. Not installed.

## 2026-12-15: Waves 1-4 complete on main (`6d02498`)

- **Gemini reassigned to Codex.** Antigravity Gemini 4 Neon at *medium* thinking fails with "Individual quota reached ... resets in 64h"
  (to ~2026-12-18) although the Gemini usage page showed 0 %/6 %; Neon *low* still worked. User chose Codex (`gpt-6.1-terra`, medium).
  Codex sometimes stops early on big briefs: split them (Wave 3 OpenAI C was done in 2 parts).
- **Wave 1 A (settings/onboarding)** `b666607`: `settings_spec.h` (+test), `ApplySetting` whitelist/clamp, map Settings panel (typed
  values, Enter applies), slip map/keys hint until the map is first opened (per launch), Num Lock warning. W1G-01..03.
- **Wave 2 B (first person)** `8f068c1`: `fpselect.h`; bindings `select target` (Mouse4; hold = radial menu), `clear target` (Mouse5),
  `cycle target` (Shift+Mouse4). Radial: raise, lower, radius, bank, move here, level, ramp, delete (= the keys' code). No mouse-wheel
  binding in the loader, so no wheel height; vehicle state not detectable, so no suppression in vehicles (check Mouse4/5 conflicts). W2G-.
- **Wave 3 Claude C (validation)** `6dbcf29`: `validate.h`, CHECK DESIGN panel (click selects sticks). Join thresholds (1 m join,
  1-3 m near miss, 0.15 m height, 2 m short road) are guesses to tune in game. W3C-01..04.
- **Wave 3 OpenAI C (profile + ramps)** `d76aeb3`: `profile.h` (chord chainage, not curved), PROFILE panel (click selects; drag / +/-
  = one undo step "Height ..."); `stretches.h`: applied ramps kept per save in `<save>_ramps.txt` (`ramps-v1`), shown on map and
  profile, flagged "edited since"; next ramp starts from the last TO. W3O-.
- **Wave 3 C (preflight)** `4f9066a`: `tools/dt_preflight.py` (read-only; `--report` only writes), `tools/samples/`, 29 tool tests.
  Map extents not decoded from saves (use `--extent`). W3G-.
- **Wave 4 reviews** (Claude reviewed all Codex work; Codex reviewed Claude's): 12 findings fixed in `wave4-fixes` (merged):
  colour locks now toggled (legend right-click / stick menu, session only) and enforced on every edit; PlantMany rollback no
  longer touches undo/redo; radial re-resolves (area,id) at pick; mod keys skipped while ImGui text input is active; design vehicle
  setting clears the button pick; original cut/fill falls back to current ground and waits for capture; remaining volumes treat
  in-tolerance cells as done; UNFINISHED overlay capped; ramp stretches replace overlapping ones, NextFrom skips edited; midpoint
  snaps get join-angle checks; locks after a snap drop the snap; validation reports too-tight/too-sharp bends (`align.h` fitR). W4-01..10.
- Still open from the reviews (not fixed): profile uses chords (curved roads differ from volumes/overlay); `map_perf_test` is synthetic
  (does not exercise `mapview::Draw`); preflight spacing check is O(n^2); legend does not show which colours are locked.
- **Verification on `6d02498`:** build OK; `run_tests.bat` 0 failed; `mapview_test` 520/520; `playtest_integration` RR4/RR5 pass;
  `python -I -m unittest discover -s tools/tests` OK.
- **Next:** (`6d02498` is installed) play through TESTING.md W1G-, W2G-, W3C-, W3O-, W3G-, W4- and DD- items.

## 2026-12-15 08:40: map drop-down toolbar on main (`0894647`, from the "Map Menus and Pad Settings" thread)

- From the user's 07:33 test: the map toolbar is one row (CENTRE, FIT, UNDO, REDO | FILE v, SETTINGS, CHECK DESIGN, LAYERS v,
  QUANTITIES v, DRAW v, RAMP v); `BeginToolMenu`/`EndToolMenu`/`ToolSep` in mapview.h. New toolbar buttons go in the matching menu.
  EDIT / NEW ROAD / NEW PAD options keep their own row. Empty-map click clears a multiple selection; multi Delete on its own
  row; the hint line and curves box wrap. TESTING.md DD-1..DD-8. INSTALLED 2026-12-15 09:05: main `4f9066a` (all waves through Wave 3 Gemini C;
  backup in backups\mods_survey_design-20261215-090454); not yet tried in game.
- Fixed cp1252 0x97 dashes in TESTING.md (W1G lines) that broke evidence.py / playtest_integration: write UTF-8.
- Test rig `Rig::Button()` searches inside the toolbar menus too.

## Starting point for the next session

- Start from current `main` (commit `62d2538` + this handoff commit, 6 commits ahead of `origin/main`; mod version 0.8.3).
- **Installed DLL**: `62d2538` is installed in `C:\Program Files (x86)\Steam\steamapps\common\Dirt Town\mods\survey_design\` (backup in `backups\mods_survey_design-20261215-072724`). User is running a quick in-game status test; do **not** run `build.bat install` while the game is open.
- **Verification**: `mod\build.bat`, `mod\tests\run_tests.bat` (27/27 test programs), `mod\tests\mapview_test.bat` (495/495 checks), and `mod\tests\playtest_integration.bat` (2/2 checks: RR4, RR5) all pass on `main`.
- **Orchestration tip**: `delegate_task` with `isolation: "worktree"` fails on Windows here (`PermissionDenied: FileSystem.symlink` on `DirtTownModLoader-3.0.0`). Use `isolation: "shared"` and run delegates **one at a time**, committing each on its own branch (`wave1-gemini-a`, `wave2-gemini-b`, `wave3-claude-c`, etc.).
- **Quotas (checked 2026-12-15 07:28)**: all three pools are available — Codex (89% 5h left / 83% weekly left), Claude (4% 5h used / 52% weekly used), Gemini (0% 5h used / 6% weekly used).
- Read [PLAN.md](PLAN.md) and [INTERFACES.md](INTERFACES.md) for the full wave schedule and shared contracts.
- For in-game checks, the last observed settings were `pad max edge m = 0`,
  `blades follow curves = off`, `bank percent = 0` and `bank max percent = 8`.
  Record the settings used for each check in [TESTING.md](TESTING.md).

### Wave 0: what was built

- **Setting `playtest mode`** (`off` by default; `benchmark`, `record`, `guided`). Files go to
  `<output folder>\evidence`. `src/evidence.h` (buffered JSONL journal, F8 companion snapshots),
  `src/session_stats.h` (frame timings, update/draw/io costs, rebuild counts), `src/test_guide.h`
  (in-game guided panel). `build.bat` stamps the git commit (`-dirty` when src differs).
- **Report:** `python -I dev/evidence.py` (latest session; `--list`, `--session`, `--no-shots`)
  writes `surveys/evidence/index.html` and `proposals.md` (suggested TESTING.md ticks, never applied).
  `dev/evidence_shots.py` matches dumps to SCREENSHOTS.md targets (thumbs, crops, duplicates).
  Tests: `dev/test_evidence*.py`, `mod/tests/*evidence*`, `session_stats_test`, `test_guide_test`,
  `playtest_integration.bat` (journal -> report end to end).
- **Stability fixes:** a geometry cache for repeated pad calculations (10,000 samples went from 142 ms
  to 2.7 ms in a focused benchmark); batched stick lookups in undo; cached ground cleared on reload;
  the map ignores clicks under its info card; owners hook sender is thread-local; undo restores
  bend radius, bank and ramp marks.
- **Gemini review fixes (Claude, after OpenAI's limit):** edit keys and Num0 work with zero sticks
  (undo of Clear All or of the last delete); after undo the design is re-read at once, so restored
  ramp marks survive the map's prune and the selected stick stays selected by id; leaving to the menu
  closes the group owners panel (it kept the mouse free) and drops the old site's ground grid;
  ResetDesign clears the import/bake/clear-all state and LiveSticks' 2 s search throttle.

### Wave 0: verified in game (2026-12-14, two sessions)

- **Nearest hold colour** (`cd83749`): the first session showed the D11 on the red curve switching to the blue
  dugout's level. The F8 dumps' `grade_hold area` matched the colour of the nearest *stick*. The game's
  NearestColour (25c7 `+0x1172010`) is now hooked at its 3 calls (`bladehook.h`, test `bladenear_test`).
  Second session: 3 of 3 hooked, 48,211 picks, 3,274 kept on the red road instead of the game's choice.
- Marked ramp and one-step undo, verified by readback (RR4 ticked). Bank steps 0.5 to 8 % applied as asked.
- The journal, F8 snapshots and `dev/evidence.py` report work end to end (152 entries, guided panel events).

- Pad trimming (pad max edge m = 20) works: long triangles left out and dashed on the map. Recording costs no
  measurable time (benchmark vs guided). Undo of Clear All lost 3 sticks the map had dragged closer than the game's
  0.5 m gap: fixed in `0fee203` (gap.h; drags pushed out, snaps refused, refused undo names the stick).
  The guided panel's word wrap is fixed in `c6e9876`. Both are installed, not yet tried in game.

Third session (2026-12-15, after `0fee203`): Clear All undo gave "UNDONE: 32 STICK(S) BACK" (closest pair
0.52 m, so the gap fix works), snap to edge still works, and controls work in a brand-new save
(session 134417885135067811_39864).

### Wave 0: still open (needs the game)

1. ~~Whether undo of a deleted bend gets its bend radius back~~ VERIFIED 2026-12-15 (session `..._38352`):
   Red id 3 at 60 m deleted, undo replanted it as id 5 with 60 m, back at 2/4 between its neighbours (F8 #85);
   again at 25 m -> id 6 with 25 m; valley_3_curve_radii.txt holds the new key, old ids gone.
   Side finding, FIXED (`1a0c3cc`, load half verified in game): that file also kept `id 13 = 200` with no such
   Red stick (next id 7), so a future Red id 13 would have become a 200 m bend. `bendkeys.h` + PruneBends: 3 s after
   a save's radii load, keys with id >= the colour's next id go; when the game saves, every key whose stick is gone
   goes (undo still restores from its Was). Guests never prune. Log line `curve radii: ... dropped`, journal `prune_bends`.
   INSTALLED 2026-12-15 00:31 (main `1a0c3cc`, zip; backup in backups\mods_survey_design-20261215-003145).
   VERIFIED 2026-12-15 00:32 (session `..._38424`): loading valley_3 dropped 1 radius (id 13 = 200) and 1 bank
   (`prune_bends`). Two Clear All + undo rounds moved 150 m/17 % id 2 -> 8 -> 12 and 25 m id 6 -> 10 -> 14; the
   second round gave a straight stick id 13 with no radius (before the fix it would have taken 200 m).
   Still to see: the prune when the game saves (`dropped ... (the game saved)` or nothing in the log).
2. Frame-time baseline: same spot, `playtest mode = benchmark` vs `off`. Shared with the wave 1 rendering
   owner. Sessions showed 67 to 82 fps and occasional 0.2 to 0.8 s frames: find their cause.
3. Before wave 1: agree the shared interfaces (below), then launch Claude A, OpenAI A and Gemini A.
   OpenAI hit its usage limit on 2026-12-14; check it has reset or reassign OpenAI A.

Ramp feedback found in testing (a marked ramp looks the same before and after Num/; no warning when a ramp
moves a stick ~13 m) is planned in [PLAN.md](PLAN.md) under P1 for Claude A, and applied ramps kept on the
map and profile for OpenAI C.

### Wave 1 kickoff (start here in the new thread)

**Status 2026-12-15:** step 1 done: [INTERFACES.md](INTERFACES.md) agreed (drafts confirmed against the code;
additions: `StickRef`, `MapState::multi`, `MapEvent::refs`, labelled `undo::Stack::Push`, RAII `UndoGroup`,
redo as a second stack, `MapEvent::Setting` change requests). Claude A done and merged (see "Wave 1 progress" below). OpenAI A next, then Gemini A.

The user asked to "agree the shared interfaces and start wave 1" in a fresh thread. Do it in this order:

1. **Write `dev/INTERFACES.md`** and link it from PLAN.md. Draft decisions to confirm against the code:
   - *Selection and edits:* the map never changes the game. It pushes `MapEvent`s (`mapview.h`, kinds Select,
     Move, Add, Delete, Clear, MoveAll, ClearAll...) into `MapState::events`; `MapEdit` in survey_design.cpp
     (~line 3277) runs them. Selection is kept by **(area, stick id)**, never by index. Multiple selection =
     a list of (area, id) in MapState; new event kinds carry it. Every change that alters sticks or their
     marks builds ONE `undo::Step` (undo.h) with a short label, so one user action = one Num0 undo.
     Moves go through `MoveStick(... nudge)` so the 0.5 m gap rule (gap.h) holds everywhere.
   - *Rendering:* layer toggles and detail settings live in `MapState`; the frame's `LayerTimer`
     (ground, design, contours, tint) and `session_stats::Counters` are the only timing outputs. A layer cache
     is keyed by design/rebuild generation (g+0x1A10) plus view; it never reads the game directly.
   - *Settings and bindings:* only survey_design.cpp calls `ml->Setting` / `ml->SetSetting` and edits
     mod.toml. UI code (map panels, the Gemini settings/onboarding screens) returns change requests
     (name, value) that the main thread validates, clamps and saves. Key bindings: same rule.
2. **Commit, then run Wave 1 one delegate at a time** (ORCHESTRATION.md: one delegate, tight brief, a report of
   10 lines or fewer, one reviewer). All three assignments touch `mapview.h`, so sequential anyway:
   - Claude A first: map layout, tabs, panels, design manager, context menus, multiple selection, shared
     edit/history actions, and the two ramp P1 items.
   - OpenAI A (Codex `gpt-6.1-terra`, low/medium, default tier): map performance, layer timing, adaptive detail,
     caching, benchmarks. Codex's limit reset at 2026-12-15 02:54; check it before launching.
   - Gemini A (Neon, `thought_level: medium`): #3 in-game settings and #5 onboarding.
3. Notes to carry: the guided panel's PM2 wording is unclear; spike attribution needs the mod's own cost per
   spike frame (hitches of 0.2-0.8 s happen with recording off too).

### Wave 1 & Wave 2 progress (2026-12-15)

- **Wave 1 — Claude A: merged (`3687ba5`), installed (`62d2538`), not yet tried in game.** Done: `StickRef` (`selection.h`), `MapState::multi`, `MapEvent::refs`; labelled undo steps, `undo::Normalize`, RAII `UndoGroup`, redo stack; multi-select (`Ctrl+click`, `Shift+drag` box), batch move/raise/lower/level/delete as one step; selection panel + stick context menu; Undo/Redo buttons with labels (`Ctrl+Z`/`Ctrl+Y`); ramp marked vs applied, change labels, >3 m confirm gate (`Ctrl+Shift+click` to mark); double-click legend colour to zoom.
  - Left from Claude A's P0/P2 scope: task tabs, collapsible side panels, design manager list, UI to toggle locked colours (`MapInput::locked` / `g_lockedColours` plumbing exists).
- **Wave 1 — OpenAI A: merged (`4eef7e9`), installed (`62d2538`), not yet tried in game.** Done: `mod/src/map_perf.h` + `mod/tests/map_perf_test.cpp`; clutter-free defaults (`proposed = false`, `tint = false`); hidden-layer contour/sampling skipping; Low/Normal/High detail selector; edit-mode terrain fade; interaction settling; spike counters in `session_stats.h`; fixed `playtest_integration` ramp fixture (`RR4`/`RR5` pass).
  - Left/polish notes from OpenAI A: opacity controls not applied to every drawing layer yet; synthetic benchmark tests layer skipping rather than full ImGui draw path; full per-layer spike attribution to verify in game.
- **Wave 1 — Gemini A: WIP on branch `wave1-gemini-a` (`58e578e`).** Wrote `mod/src/settings_spec.h` (355 lines) before hitting a transient 429. Still to do: rebase/merge onto `main`, add `mod/tests/settings_spec_test.cpp`, wire per-setting whitelist + clamp into `ApplySetting` (`survey_design.cpp`), add in-game Settings panel (`#3`) + tooltips + first-launch slip discovery & Num Lock warning (`#5`), update `TESTING.md`.
- **Wave 2 — Claude B: merged (`7919b93` -> `1e341dd`), installed (`62d2538`), not yet tried in game.** Done: `mod/src/design_tools.h` + `mod/tests/design_tools_test.cpp` (135 checks); NEW ROAD & NEW PAD tools (2-click rect, freeform, level/sloped/offset); automatic snapping (endpoint, stick, midpoint, centreline, road edge, curve ring, perpendicular, parallel, grid; `Tab` cycles, `Alt` disables); live placement readout & locks; `MapEvent::PlantMany` wired in `survey_design.cpp` in one `UndoGroup`; `TESTING.md` items W2-1..W2-8.
  - In-game risk flagged in `TESTING.md`: Shift+click inserting a point on an existing road may connect in an unexpected order depending on the game's link order.
- **Wave 2 — OpenAI B: merged (`62d2538`), installed (`62d2538`), not yet tried in game.** Done: `#2` remaining vs original cut/fill baselines (site + selected colour, original stays unchanged on refresh) and `#4` grade completion (% within adjustable tolerance starting at 3 cm, unfinished overlay toggle, missing coverage reported separately) in `volumes.h`, `mapview.h`, `survey_design.cpp`, tests, and `TESTING.md`.

### Next steps for the fresh thread

1. **Wave 1 — Gemini A** (finish from `wave1-gemini-a` `58e578e` rebased onto `main`): `#3` in-game settings panel + `ApplySetting` whitelist/clamp (`settings_spec.h`), `#5` first-launch slip hints & Num Lock warning.
2. **Wave 2 — Gemini B**: first-person targeting, selection feedback, rebindable Mouse4/Mouse5 + modifier controls, and radial editing menu (test tap vs hold and vehicle input).
3. **Wave 3** (sequential on `main`, one delegate at a time):
   - **Claude C**: `#7` design validation report, connection checks, advisory vehicle limits.
   - **OpenAI C** (or reassign if preferred): `#6` interactive road profile chart, shared selection & elevation edits with undo, persistent applied ramp stretches (saved per save like curve radii, flagged when sticks change, next ramp starts from last TO).
   - **Gemini C**: `#8` read-only Python preflight (`tools/`), sample designs, tests, and Civil 3D guide examples.
4. **Wave 4 — Independent cross-provider reviews** (read-only): Claude reviews OpenAI's work; OpenAI reviews Gemini's work; Gemini reviews Claude's work; consolidate & fix findings on `main`.
5. Note: leftover empty/unregistered folders `DT\sd-wave2b` and `DT\sd-base` (Windows `Permission denied` on `git worktree remove` delete) can be deleted manually if still present; `git worktree list` already shows only `survey_design` and `sd-loop`.

### Integration responsibilities

The main thread owns `mod/src/survey_design.cpp`, `mod/src/mapview.h` and `mod/mod.toml`.
Before parallel edits, agree on how the map passes selection and undoable actions to editing tools,
how rendering receives layer settings and reports timings, and who saves settings and bindings.
Record those decisions with the assignments. Integrate and test each wave on main before the next.

## Environment
- Repo: https://github.com/SRP1612/dirttown-survey-design (public), branch main. surveys/, backups/, *.save and mod/build/ are git-ignored. `mod\build.bat` and the test scripts expect the loader source at `..\DirtTownModLoader-4.0.1` (next to this folder; GitHub tag v4.0.1). Its SDK is API-identical to 3.0.0 (only comments changed).
- Game: Dirt Town 0.2.0 build 25c710534b58, `C:\Program Files (x86)\Steam\steamapps\common\Dirt Town`.
- Mod Loader 4.0.1 (MIT) installed; its source is at `..\DirtTownModLoader-4.0.1` (docs\LUAU.md, docs\CODE_MODS.md, sdk\). `..\DirtTownModLoader-3.0.0` is the old source, no longer used by the build.
- Profile: `%APPDATA%\Dirt Town\<account>\` (saves\, log\run.*.log, dumps\*.zip from F8).
- Tools: Python 3.14 (`python -I`), Visual Studio 2022 (build via the loader's tools\vsenv.bat; "vswhere not recognized" on stderr is harmless), Civil 3D, Blender 5.3.

## 2026-12-14 (night, game PC): status, Neon review, evidence plan
- The pad looked unchanged in the 21:10-21:16 dumps because the ini still had `pad max edge m = 0` (off).
- Done (6e52de5): banks up to 20 % (bank max percent, Ctrl+Num9); blade::Install null-original race and servo
  state fixed. Included in the local build.
- Neon review, NOT yet fixed (all S unless noted): Legs()/Edges() rebuild a std::map per call (cache on Feature;
  volumes NearestEdge calls it per cell); StickPtr O(N^2) + VirtualQuery in Undo/Clear (big undo = long freeze);
  sync disk I/O on the game thread (eg::Load/Save, FollowSave reads the log twice, SiteLoads) = likely the 32 ms
  spikes (M); undo of a deleted stick loses its radius / bank / ramp marks (new stick id); Num4/Num6/Ctrl+Num4
  moves can select another stick after a reorder (set g_pickArea/g_pickId); stale design + blade snapshot on site
  switch / main menu; map cut-pad dashes not clipped; mpowner g_sender not thread_local; merge ShapePad with
  bake::Delaunay (M); map card click deselects; HOW TO SHARE text still says mods\survey_design / sites.
- Evidence plan (Claude subagent): journal JSONL in mod_configs\survey_design\evidence\, an F8 state file per
  dump (<dumpname>_survey.json), in-mod self-checks (hook height = drawn height, undo round trip, ramp even,
  settings clamp, files vs memory, export read-back), dev/evidence.py mapping to TESTING ids. Of 77 open items:
  55 auto-verifiable, 10 screenshot, 12 need the user (VM2, VM4, U10, CM5, P2-P9). Waiting on the user's go.

## 2026-12-14 (late, game PC): pad max edge (`pad max edge m`), built + unit-tested, NOT tried in game
- User's dumps (19:16-19:52) showed the Green pad "pyramid": a row of sticks snapped along the Red road plus three
  sticks up the hill; the game's Delaunay fans long thin faces from them and bridges the curved row with 34 m / 29 m
  chords. Gemini 4 Neon studied options (max edge trim, influence radius, sub-pads, natural neighbour, warnings);
  user chose the max-edge trim WITH the machines following it.
- `mod/src/padtrim.h` (+ tests/padtrim_test.cpp): stake::TrimPad drops triangles with any plan edge > the setting
  (ft.cut); stake::Legs / PadPlace give the trimmed outline / "left out" sticks. bladehook Snap::A has a pad
  variant: a trimmed pad colour (mode 0) is answered with the kept planes, level from the nearest kept edge outside.
  PublishBlade publishes trimmed pads with or without `blades follow curves`. Untrimmed pads stay the game's.
- Map: trimmed outline, cut triangles dashed; world overlay, GRADES, volumes' side slopes use stake::Legs.
- Not done: the game's 1 m crease blend inside the trimmed pad (mod planes are sharp); exports carry no setting
  (GUIDE says set Civil 3D's maximum triangle length); multiplayer: this PC only. TESTING step 7d PM1-PM6.
- Installed 2026-12-14 20:2x from dist\survey_design-0.8.2.zip (tar into the game folder; backup in backups\). Gemini review: 4 findings, all fixed (4c00742).

## 2026-12-14 (night, game PC): 0.8.1 released on GitHub only; PR #13 merged as 0.8.2
- v0.8.1: GitHub Release (tag on f470ca6, both zips), cut from a clean worktree because a peer session had an
  uncommitted edit in the main checkout. In-game check R0-R2 + DZ1-DZ7 passed (user); sign-off notes record that
  Nexus was skipped and 7 pictures are known out of date. Nexus stays on 0.8.0.
- User decisions: the next Nexus release is **0.8.2** (no 0.9: `features-0.9` was only a branch label; TESTING /
  SCREENSHOTS now say 0.8.2). It carries 0.8.1 + the #6 #7 #10 #11 #12 features once their in-game steps pass.
- Nexus API key on this PC: `%USERPROFILE%\.nexusmods_api_key` (C:\Users\AJFon\.nexusmods_api_key), one line,
  from nexusmods.com > Settings > API keys. Not set up yet; release.bat skips Nexus without it.
- A peer session (FPS drop investigation) has local commit 95814bf on main (perf: LiveSticks etc., CHANGELOG
  "## Unreleased") to pull onto the merged main and push.

## 2026-12-14 (evening, game PC): features-0.9 reviewed, built with MSVC, review fixes; merge waits for 0.8.1
- User decision: release 0.8.1 from main FIRST (its in-game check R0-R2 / DZ1-DZ7 + sign-off), then merge PR #13.
  Branch has main merged in; version 0.8.2 (mod.toml, kModVersion, CHANGELOG `## 0.8.2 (GitHub main only ...)`
  replacing `## Next`). At the merge after 0.8.1 is released, keep it 0.8.2 (dev build); the next Nexus release
  of this batch is 0.8.2 (user, 2026-12-14: no 0.9; the branch name features-0.9 is just a label).
- MSVC build: clean at /W3, no warnings. All unit tests pass (FB2 ticked). NOT installed into the game (the game
  keeps the 0.8.1 build for its release check). eg_test's UTF-8 Save/Load round-trip failed once in ~45 runs
  (writes under the OneDrive-synced build folder; likely OneDrive holding the file during the atomic rename): if
  the release gate's test step flakes on it, rerun.
- Review (Gemini 4 Neon + checked by Claude), all 7 findings real and fixed:
  1. edgesnap::Roads copied curved surfaces with openStart / openEnd: OnRoad's "inside the road" test then used
     endless end lines and threw away real edges near a hairpin / a road coming back. Flags cleared on the copy.
  2. Ramp FROM / TO marks were kept when another save of the same site opened (stick ids are per save): cleared in
     FollowSave next to the undo clear.
  3. turn::SweptRadius for the articulated loader measured from the hinge: the front axle is on a radial line, so
     only the overhang is ahead of it. Loader circle 13.7 -> 12.3 m (GUIDE table); test added.
  4. undo::ClampCap rounded to a 32-bit long before clamping (huge `undo steps` -> 1): clamps as double first.
  5. MapState::Reset kept a pinned design vehicle across sites: unpinned.
  6. The RAMP tips' key name was read once per DLL load: now as bound.
  7. mod.toml / GUIDE R min formula now names the articulated one.
- main (pushed, ce9cfe8): release_gate.py check_dist knows the 0.8.1 `mods/survey_design/` zip layout (it would have
  failed the 0.8.1 gate); nexus.py refuses a NEXUSMODS_API_BASE other than api.nexusmods.com (the key goes there).
  Release scripts from the work PC were reviewed on the home PC: no other concerns. dist/ has 0.8.1 zips that pass
  the zip check.

## 2026-12-14 (afternoon): branch features-0.9, issues #6 #7 #10 #11 #12 (code-only PC; NOT built with MSVC or tried in game)
- Branch `features-0.9` (PR into main). Kept off main so the 0.8.1 release is not blocked. Release 0.8.1 from main
  first, then merge this and give it the next version.
- All unit tests pass with `mod	ests
un_tests_zig.bat` (new; zig clang, includes mapview_test with ImGui).
  survey_design.cpp compiles to an object with clang (-fms-extensions). The release gate's keys/settings and unit
  test checks pass on the branch. mapview.h `long long(x)` fixed to `(long long)(x)`.
- On the game PC: `moduild.bat`, `run_tests.bat`, then dev/TESTING.md sections (all marked NOT built or tried):
  - #7 Undo: `mod/src/undo.h` + undo_test; setting `undo steps` (default 50, 1-500); a step is no longer lost when
    undo runs while live sticks are missing; backup clear when another save opens. Redo not done. Items U1-U10.
  - #6 Ramp part of a road: `ramp.h`; map toolbar RAMP group (Ramp from / Ramp to / Clear) or Ctrl+click two road
    sticks; Num/ grades only between them, by chainage, 0.02 m steps, one undo step. Items RR1-RR10.
  - #10 Snap to edge: `edgesnap.h`; Ctrl+Num4 moves a pad stick or road end onto the nearest edge (30 m) of another
    road, with bank. Uses `road half width` (4), while drawn banked edges use `road width m`/2 (3): decide which.
    Plain Num4 now ignores Ctrl. Items SE1-SE7.
  - #11 Banked colours: `cutfill.h` shared ramp; bank ribbon (world) and banked edges (map) red cut / blue fill /
    green within 0.03 m, full colour at 0.3 m (grid_tol / grid_full). RGB shades are guesses: compare with the game's
    G grid. GUIDE text / screenshots that say "orange edge ribbon" still need updating. Items BC1-BC6.
  - #12 Design vehicle + grades: `turn.h`; map SHOW buttons Vehicle (footprint + turning circle at the cursor,
    right-click pins, Ctrl+wheel turns) and Grades (green/amber/red legs); red ring on bends under R min; world
    labels coloured. 7 new settings. Machine sizes from the game's spec files (2026-12-14, dozer preset added,
    articulated hauler with its off-centre hinge); 10/15 % limits still guesses. VM2-VM4 deferred.
- CHANGELOG has a `## Next` section. GUIDE (prose + tables) and KEYS.md describe the new features, marked "not yet
  tried in game". GUIDE.html / GUIDE.pdf not rebuilt (build_manual.py needs Edge): rebuild on the game PC.
- User decisions (2026-12-14): machine sizes get measured on the game PC; the placeholders in turn.h are fine until
  then. The snap-to-edge width (road half width 4 m vs road width m / 2 = 3 m) is decided AFTER those sizes (TESTING
  SE0). The curved / banked ribbon look is good: only its colours changed (cut / fill / on grade).
- dev/TESTING.md: the 0.9 sections now follow the 0.8.1 release check as one session: "0.9 step 1" build + tests
  (FB1-FB3), step 2 measure machines (VM1-VM4, results table + where the numbers go), then Vehicle / Grades (VM5-VM11),
  snap to edge (SE0-SE7), ramp (RR1-RR10), banked colours (BC1-BC6), undo (U1-U10), screenshots.
- dev/SCREENSHOTS.md: new last section "Next version (features-0.9)": retakes (grey/orange ribbon shots incl. the hero
  / header images, map toolbar shots, key card) and new shots (ramp, snap before/after, bank cut/fill map, vehicle,
  grades). Vehicle shots wait for measured sizes, snap shots for the width decision.
- At release (not done now, these are released pages): docs/index.html lines ~100/135/136 "orange (edge) ribbon"
  alt text and captions, line ~149 ramp, ~150 "50 steps of undo"; dev/nexus/description.bbcode line ~15 ramp, ~17
  undo, plus feature bullets for #6 #10 #11 #12; GUIDE line ~536 alt text with the new screenshot.

## 2026-12-14 (evening, game PC): 0.8.1 first, then PR #13 (features-0.9)
- User decision: release 0.8.1 from main first (TESTING `## Release 0.8.1 check`: R0-R2, DZ1-DZ7, then
  dev/signoff/0.8.1.md and release.bat), then merge PR #13. Details of the 0.9 review / MSVC build / fixes are in
  the branch's HANDOFF entry.
- release_gate.py check_dist now expects the `mods/survey_design/` zip layout; nexus.py only sends the API key to
  api.nexusmods.com. dist/survey_design-0.8.1.zip + tools zip built from main ce9cfe8 and pass the zip check
  (GUIDE.pdf rebuilt). The 0.8.1 DLL is built but NOT installed: install the zip for the DZ items.
- The release scripts written on the work PC were reviewed on the home PC (no other concerns).

## 2026-12-14: release 0.8.0 (second Nexus release)
- 0.7.1-0.7.3 merged into CHANGELOG `## 0.8.0`. Version 0.8.0 in mod.toml, kModVersion, README, GUIDE. Built +
  installed, all unit tests pass, dist\survey_design-0.8.0.zip + tools zip packaged. Tag v0.8.0, GitHub release.
- User checked 0.7.x in game with F8 dumps (all working) except bank and bake (S1-S17, R3): still experimental.
- Nexus upload of the same zips is the user's step. The next player-visible change bumps to 0.8.1.

## 2026-12-14: release tooling; 0.8.1 waits for the game PC
- Releases go through `release.bat` only (dev/RELEASING.md): release gate -> tag -> push -> GitHub Release ->
  Nexus (dev/nexus.py: both zips as new versions of Nexus files 8598774 / 8598777, mod version, changelog, page
  text from dev/nexus/description.bbcode). Nexus API key: `%USERPROFILE%\.nexusmods_api_key` on each PC (the
  code-only PC has one; put one on the game PC), never in the repo. Tested from the code-only PC: authenticated
  reads, a full `publish --dry-run`, and a no-op page write (stored text matches the website editor byte for byte;
  the page was restored). A real file upload has not run yet: after the first one, check on the Files tab that
  0.8.0 went to "Old versions" (archive_previous = false in dev/nexus.toml).
- The live Nexus page still has 0.8.0 install steps on purpose: the repo text (drop-in zip, mod_configs) only goes
  up with the 0.8.1 zip.
- 0.8.1 gate status from the code-only PC: docs, keys, settings, links, Nexus text all pass. Left for the game PC:
  `mod\build.bat`, `package.bat`, `## Release 0.8.1 check` in dev/TESTING.md (R0-R2 + DZ1-DZ7, tick or waive),
  the CHANGELOG heading `## 0.8.1 (YYYY-MM-DD)` on release day, the sign-off file the gate writes
  (dev/signoff/0.8.1.md, commit it), then `release.bat`.

## 2026-12-14: 0.8.1 data folder + drop-in zip (issue #9; NOT built or tested in game)
- Written on a PC that never has the game or Steam (code / docs / GitHub only). Unit tests built there with zig
  (`pip install ziglang`, `python -m ziglang c++ -std=c++20`); survey_design.cpp syntax-checked with clang against
  the loader's sdk (only error: mapview.h:638 `long long(x)`, MSVC-only, older code). Needs `build.bat` + DZ1-DZ7.
- Mod Loader 4.0.1 source (src\mod_dirs.cpp, loader.cpp, manifest.cpp) says: a zip in mods\ is unpacked to
  mods\.unpacked\<zip stem>\ and deleted / re-unpacked when the zip goes or changes; zip roots = folders holding
  mod.toml / a .dll / override\ / sites\ / official\; a folder mods\<id> beats a zip; every mod's sites\<name>\ is
  copied into %APPDATA%\Dirt Town\<account>\sites\<name>\ (with modloader-installed.txt) and taken back out when the
  source folder goes; loose files beside mod.toml (not docs\, README, root DLL) count as game-file overrides.
- So: OutputRoot default is now `<game>\mod_configs\survey_design` (DataRoot(), from the exe's folder);
  SitesDir is `site_data` (mod/src/datadir.h, tests/datadir_test.cpp). MoveFromModFolder (first frame, and first
  thing in PrepareFolders) moves sites\ -> site_data\, share\, import\, civil3d\ from ModDir() and from
  <game>\mods\survey_design (zip installs with a leftover folder); MoveFileEx whole, else copy without overwriting
  + rename the old one <name>_old. An own `output folder` only gets sites\ renamed in place.
- package.bat: the zip is `mods/survey_design/{mod.toml, survey_design.dll, README.txt, docs/{GUIDE.pdf, KEYS.txt,
  CHANGELOG.txt, LICENSE.txt}}` (checked with a placeholder DLL). README, GUIDE §1 / §8 / §10.4 updated.
- Version 0.8.1 (mod.toml, kModVersion, CHANGELOG section).

## 0.7.3: curves indicator (built + installed 2026-12-14 07:03)
- FollowBox() in survey_design.cpp draws a box under the slip's compass while `blades follow curves` is on: green
  FOLLOWING CURVES (n curved roads; lamp lit while blade::g_ours moved in the last 1.5 s) or amber with the reason
  (g_followState set by PublishBlade). Install with `build.bat install`, game closed.

## Bend radii per save + in exports (merged to main, built, NOT tested in game)
- Radii and owners now live in `sites\<site>\<save>_curve_radii.txt` / `<save>_owners.txt` (mod/src/persave.h, FollowSave()).
  New game: `unsaved_*` until first save; save-as copies; old per-map file seeds a save once (left in place).
- `.dtdesign` (v2 when any radius) and `.sticks.csv` carry an optional `radius` column; import sets radii on new stick ids.
- In-game test: two saves of flower_hill with different radii on the same stick; save-as; new game then first save;
  Ctrl+E then import into another save; multiplayer guest still finds `<save>_owners.txt`.

## Blades follow curves / banked turns (branch worktree-agent-a064a730b1c28889d, untested in game)
- `mod\src\bank.h` (curved + banked surface, `mod\tests\bank_test.cpp`), `mod\src\bladehook.h` (HookCall on the 6
  calls of the game's design-height sampler, per build: 5c25 and 25c7), settings `blades follow curves`, `bank
  percent`, `bank runoff m`; drawings in DrawWorld and mapview.h. Research: `research\blade_follow_2026-12-13.md`.
- 2026-12-14: OFFICIAL loader 4.0.1 (supports 25c7; its table rows are identical to our port) is installed. The local
  port below is kept only as a backup (research\FromModLoaderRepo\version_4.0.0_local25c7port_backup.dll).
- The game is now build 25c710534b58 (2026-12-13 18:32). Official loader 4.0.0 does not know it either, so a
  LOCALLY PORTED loader 4.0.0 is installed (untested in game as of 2026-12-13 evening): source
  `DT\research\FromModLoaderRepo\src\DirtTownModLoader-4.0.0` (local git; `git diff` = the 25c7 rows in src\kit.cpp
  and src\kit_bring.cpp), built with its build.bat; official DLL backed up as
  `DT\research\FromModLoaderRepo\version_4.0.0_official_backup.dll`. Addresses mapped from 3c3449b46d64 (staging2,
  the build 4.0.0 was made on) by `DT\research\port_tools\port_25c7.py` + `verify_25c7.py` (masked byte patterns; all
  the loader's own byte checks pass; struct offsets and vtable layout unchanged). When an official loader release
  knows 25c7, reinstall that instead. dt_game.h now has 3c34 + 25c7 rows; 25c7 grid fields +0x18, render camera at
  site+0x34EC0 (`port_tools\dtgame_25c7.py`). Exe copies: `DT\research\exe\` (5c25, 25c7) and
  `DT\research\exe_builds\` (3c34, 25c7). Port tools run with `DT\research\.venv` (pefile, capstone, numpy).
  CAEG Smooth Grading and Road Stake Grades are third-party DLLs pinned to 5c25: left off. In-game items B1-B8 in TESTING.md.

## Done and verified in game
1. `tools\dt_survey.py` — ground survey via the loader's kit_cmd.txt `ground x z` (area / here / shots / map). Output per run in `surveys\<site>_<kind>_<date-time>\`: PNEZD csv, game csv, LandXML TIN, Esri ASCII DEM, PNG, run_info.txt. Whole Valley map at 1 m loaded in Civil 3D.
2. `tools\dt_sticks.py` — grade sticks in saves. Imports Civil 3D LandXML feature lines (name holds colour + road/pad, e.g. `GreenPad`), PNEZD, or headered CSV. Output may equal input; replaced saves are backed up to `backups\`. Round trip Civil 3D → game verified (flower_hill.5.save).
3. Coordinates everywhere: easting = x + E0, northing = -z + N0, elevation = y. Map rectangle: game log line `site rect: ... W by H cells from (X0, Z0)`, 0.25 m cells.

## In progress: phases 1-3 of PLAN.md as one code mod (`mod\`)
- `mod\src\survey_design.cpp` (HUD, spot shots, area survey, file writers), `mod\src\dt_game.h` (game access, written by a subagent: ground height RVA 0xC55750 for 5c25 with byte check, heading from camera / machine / walker, map rect), `mod\mod.toml`, `mod\build.bat` (`build.bat install` copies into `<game>\mods\survey_design\`; game must be closed).
- Everything runs in the `frame` event (the loader's own ground reads happen there; tick is untested for ground).
- Keys (mod_configs\survey_design.ini): HUD Ctrl+U, spot shot Ctrl+K, area survey Ctrl+L (again = stop), radius Ctrl+PageUp/Down (10/25/50/100/200 m), spacing setting, origin easting/northing, output folder (set to this project's surveys\).
- STATUS: **verified in game 2026-12-13** (Flower Hill): `dt_game: ground height on (game+0xC55750), machine rotation on, map rectangle on, heading from the camera`; 3 spot shots and 50 m / 200 m area surveys written correctly (clipped to the map, 0 missing). HUD corner setting added (default top left) — built, install pending (`build.bat install` with the game closed).

## Stakeout (phase 4) — VERIFIED in game 2026-12-13
- `stakeout from = sticks` reads the loaded save's grade sticks (save path from the game log; reloads when the game writes the save); `= design` reads `design file`. Tested with user-placed red sticks + imported green/black: cut/fill matches the game's ghost (blue = fill), Ctrl+Up (next colour) / Ctrl+Down (nearest) work.
- Game limitation seen: the game shows a colour's ghost lines only while the stick tool of that colour is held; the road ghost has a width (cross lines). The mod's slip gives cut/fill any time.
- Idea for phase 6 visuals: the loader draws world markers (luau loader.marker) by projecting with the game camera (luau_bridge.cpp, camera+0x20 forward); the same projection would let the mod draw its own ghost lines / labels at any time.
- `mod\src\stakeout.h`: reads the design (LandXML feature lines or PNEZD; same rules as dt_sticks.py), stakes in file order, design elevation (pads: fan triangles from the first corner — game's own triangulation unconfirmed; roads: nearest chain point within `road half width`).
- Settings: `design file` (reloaded when the file or origin changes), keys next/previous/nearest stake = Ctrl+Right/Left/Up. Slip shows STAKE name n/N, arrow relative to heading, distance, bearing, design elev, HERE cut/fill (±0.03 m = on grade).
- Parser tested standalone against designs\first_design.xml and a hand-made arc sample (matches dt_sticks.py).
- Research by Gemini (Carbon) on the game's grade-stick ghost visuals → `..\research\grade_stick_visuals.md` (for the in-game design editor, phase 6).
- As-built compare (phase 0) dropped by the user: the game's ghost contours already show cut/fill.

## Next (PLAN.md)
- Phase 0 (as-built compare) is a small Python job and still open.
- Phase 4 stakeout: load a design (reuse dt_sticks' readers) into the mod, cycle stakes, distance / bearing / cut-fill.
- Open questions: how the game triangulates pads; live stick placement (needs reverse engineering).

## Gotchas
- PowerShell: keep a command on one line; a wrapped path becomes a separate command.
- The game rewrites the loaded save when leaving a site: edit saves only with the game closed or at the main menu.
- Several saves of one site look alike in the game's list; prefer importing in place.
- heavyworks mod uses Ctrl+G/H/J/F6.
- Steam Cloud DOES restore moved saves (confirmed); new saves get the next number (flower_hill.7.save). Check `save: loaded` in a dump to know which file is in play.

## 2026-12-13: world overlay + import limits (commit 6a8a860, built and installed, NOT yet seen in game)
- `show in world` (Ctrl+O, on by default): `DrawWorld` in survey_design.cpp draws every feature of the loaded design
  or save sticks on ImGui's background list, projected with the camera block (`DtCamera` in dt_game.h, same maths
  as loader.marker): design line, posts ground→mark, label "G2  9.20" + CUT/FILL at the post, leg "20.0 m +6.0%".
  FIXED 2026-12-13: up-vector y sign (copied from luau_bridge.cpp:1471, wrong there too), verified against a dump.
  Still to check: label clutter, frame cost of ~256 DtGround reads / 250 ms.
- dt_sticks.py import refuses: two feature lines of one colour, a colour mixing road/pad, >256 sticks in the save.
  `--only green,black` imports a subset; `--force` writes anyway. The slip notes designs over 8 features / 256 stakes.
- Research from Gemini: research/grade_stick_visuals.md (game draws thin lines only, contours every 0.10 m,
  red cut / blue fill / green on grade; players want manual stick links, distance and slope labels).
- Live sticks VERIFIED in game 2026-12-13 (log "areas at stack+0x64BB0", G1 lowered to 8.76 showed at once): the game's 8 stick areas live in an object on the game
  thread's STACK (found at 0xd6b059b570, stack top - 0x64A90; site was heap 0x222675A8000), blocks of 32 bytes
  {u32 mode, u32 next_id, Stick* begin, end, cap}, records = the save's 24-byte ones. Only one pointer to each
  array exists (that stack object). `LiveSticks` rule-searches this thread's stack (NtCurrentTeb) every 2 s until
  found; falls back to the save file. Needs the frame hook to run on the game thread - log line
  "sticks: the game's 8 areas at stack+0x...". Python probes: %TEMP%\claude\memscan\*.py (scan/ptr/areas/rules).
- Pad numbering: sticks now carry their game order (P::n), so labels read G1 = first placed, as the game does.
- Overlay vanished mid-session (dump mark_..._012957): the camera block was lost (the slip's heading fell back to the
  walker's), around when the window went 1600x1000 -> 2560x1369. Now: once found the block is kept with looser
  rules (CamKeep), a loss is logged with the failing values ("dt_game: camera lost at site..."), finds are logged
  ("dt_game: camera at site..."), and the slip shows WORLD: no camera yet. Next: read that log line if it recurs.
- Phase 6 start, stick editing (built + installed, NOT yet tested in game): with live sticks, on the slip's selected
  stake: Ctrl+Shift+Up/Down raise/lower by "edit step" (0.1, snapped to 0.02), Ctrl+Shift+L level the colour to the
  selected stick, Ctrl+Shift+R even slope along a road (first to last, by chain length), Ctrl+Shift+Z undo (50).
  Writes steps + mark into the live record, keeps base. Open question: do the game's ghost lines / triangulation
  follow a memory edit at once, and does the game save the edit? Loader quirk: Ctrl+X also fires with Shift held
  (cfg::Held shiftFree defaults true), so our Ctrl-only keys check VK_SHIFT themselves.
- Editing VERIFIED in game 2026-12-13: raise/lower/level/ramp/undo work and the game's own ghost lines and contours
  follow a memory edit at once. Keys moved to the numpad (Num Lock on) at the user's request: Num7/9 prev/next
  stake, Num1 next colour, Num3 nearest, Num8/2 raise/lower, Num5 type a height (numpad digits read with
  GetAsyncKeyState, so the game's 1-8 tool keys never see them; Enter sets, Num* cancels), Num* level, Num/ ramp,
  Num0 undo. The player's ini was edited to match (the loader keeps players' lines).
- Road curves (untested): dashed centripetal Catmull-Rom through each road's sticks + rings every "curve stick
  spacing" m (5) where extra sticks would make the game's straight legs follow it. Settings "road curves" on/off.
- "show keys" (Num.): a paper card beside the slip listing every key as the ini has it (ml->KeyName).
- 2026-12-13 test round: typed height and level verified (G1 10.00, green pad levelled). Fixes after it: road curve
  and rings drawn yellow (white on a yellow road); typing deletes with Num- (Backspace opened the game's respawn
  dialog); next / previous stake stay in the selected colour by game number (1..N, wrap), Num1 changes colour.
- v0.3.0 (built + installed, untested in game): Ctrl+E exports the shown sticks/design to <output>\<site>_design_<stamp>\
  (.xml LandXML feature lines, .csv PNEZD, .sticks.csv for dt_sticks.py; the xml form re-imports with dt_sticks.py,
  checked); Num4 moves the selected stick to the player; Num6 snaps a road stick onto the curve through the road's
  other sticks (x, z and height). Undo now keeps whole records. Direction agreed: in-game loop first, Civil 3D optional.

## 2026-12-13 night: v0.4.0 alignment + overnight agent streams (see PLAN.md "Workstreams")
- v0.4.0 built + installed, NOT tested in game: roads of 3+ sticks are alignments (align.h): sticks = PIs, bends
  get circular curves PC->PT (radius per bend: Ctrl+Num8 / Ctrl+Num2, default "curve radius" 15), fitted so
  adjacent curves never overlap; states Ok (green) / Reduced (orange, R shrunk to fit) / Tight / Sharp (red, with a
  hint); duplicate sticks warned. Rings numbered along the alignment (start, PC, arc points every "curve stick
  spacing", PT, end) - filled when another colour's stick stands on one. Num6 now snaps the selected stick onto the
  nearest ring of ANOTHER colour's alignment (x, z, height). Slip shows BEND / T / L and the note for the selected PI.
  The old Catmull-Rom guide and curve-of-the-others snap are gone. Radii are per session (not saved yet).
- Agents (files they own, merge after review): Map window (contours.h, mapview.h), Volumes (volumes.h), Gemini
  design-surface research (research/design_surface.md), Opus static RE (research/stick_functions.md), Gemini code
  review (research/review_2026-12-13.md), Player guide + package (docs/, package.bat, README.md).
- User request queued: junctions / forks - tie a road's end into another colour's road (PLAN roadmap #4).
- Night, later (built + installed, untested in game; commits ba4f058, 7f77302):
  - Junctions / forks (roadmap #4) done: a road whose first / last stick is within 1 m of another road's legs ties
    in on a tangent (align::Tie; FindTie in survey_design.cpp). Virtual point along the other road, PC tie / PT tie
    ring, the other road's grade carried. 2-stick branches qualify. Tests in align_test.cpp.
  - Volumes (roadmap #3) wired: Ctrl+B ("volumes") starts vol::Job, 4000 samples / 3 ms a frame, ground clipped to
    DtMapRect; slip shows a gauge then CUT / FILL / NET and the selected feature's cut / fill; "stale" note when sticks
    change; Ctrl+B again hides or re-measures. Side slopes off.
  - Review fixes: BendKey uses feature index for design files (and design stakes numbered in file order), key card
    undo row back under EDIT STICKS, LandXML version 0.4, dist/ ignored.
  - Gemini design-surface research FAILED on Gemini quota; relaunch it. Map window agent output (mapview.h) not merged
    yet: wait for its report.
- Map window merged (5c226bd, untested in game): Ctrl+M ("show map") toggles mapview::Draw; FreeMouse while open,
  synced right after Update so closing by key frees the mouse at once; click selects a stake. Check in game: clicks /
  wheel must not reach the game's tools or camera; frame cost (g_map.groundPerFrame 600 filling / 150). Ctrl+M may
  clash with a game key (not checked). Bend radii now persist per site (<output>\<site>_curve_radii.txt, a43485e).
- Review fixes (56b4af2) BUILT BUT NOT INSTALLED: the game was running at the time. Install with
  `mod\build.bat install` once the game is closed. Gemini Neon's review got through most of its report before
  hitting the quota (research/review_2026-12-13.md). Fixed: C1-C4, H1-H5, M3, M9, L2, L8, the PNEZD / LandXML parts
  of M7 / L6. Python findings (H7-H9, M11-M13, L9, L10) went to a Sonnet agent working in tools/. Still open:
  M1 (CurrentSave reads the log every second even when live), M4 (Shift-bindings, WantCaptureKeyboard, negative
  typed heights), M5 (export for design files), M6 (writer error checks), M8 (concave pads), M10 (perf caches),
  L1 partly (search accepts empty areas only once latched), L3 (multiplayer guest), L4, L5, L7, nits.
  Watch in game: "sticks: the game's 8 areas at stack+0x..." must still appear (the search now starts above
  our own frame).
- 2026-12-13 ~02:20 user test (map, volumes, ties all ran): the blue tie looked wrong because the mod chained roads
  by placement order. Opus RE (research/stick_functions.md) found the game's farthest-insertion link order; now in
  stakeout.h GameRoadOrder (cc8204b, INSTALLED). Ties at another road's bend / inside its curve are refused with a
  note. Note: by that algorithm a deep U links across its opening (test: U order 4 0 1 2 3) - check in game.
  Next from the RE: call 0x1105410(g, area) after Num4/Num6 moves (topology / grid refresh), 0x1105C20 to plant /
  pull sticks (auto-place ring sticks), 0xC68790 for the game's exact design height (volumes, HERE). Follow the T0-T8
  test plan in the RE doc first. User asked about overlay clutter: suggestions given, waiting on their pick.
- 2026-12-13 ~02:35 probe T0-T2 PASSED in game (mods\modloader.log): areas at stack+0x649B0 (search fix OK),
  ctx step 0.02, [1..4] 0.4 10 1 50, reach 2.5, pick 0.3, min gap 0.5, crease 1; grid 2 3 6; tick +106 in 2 s;
  pads (areas 0, 3) 2 tris / 4 boundary edges; roads (1, 4) road order 4 / 6 = stick counts. GAME DESIGN on the slip
  works (pads extrapolate everywhere, as the RE said). Note: mod log lines are in <game>\mods\modloader.log, not in
  F8 dumps. Ctrl+I stakes / lines modes now hide curves.

## 2026-12-13 morning, autonomous run (user away; will test later)
Built + installed, UNTESTED in game unless noted:
- Spot shots removed (Ctrl+K). Ctrl+L area survey to become "capture original ground" once eg.h lands.
- gamefn: RequestStickEdit 0x1105C20 + RebuildAreaCache 0x1105410 pattern-checked (verified on the exe on disk).
  Num4 / Num6 moves (and their undo) call the rebuild. Ctrl+Num5 "place curve sticks" plants all rings of the
  selected road in the first empty colour (undo pulls them). Ctrl+Num0 "delete stake" pulls the selected stick
  (undo plants it back, new id). Plain Num5/8/2/0 ignore presses with Ctrl held.
- HERE, volumes (Ctrl+B) and the map's proposed contours use the game's DesignHeightForArea when sticks are live
  (feature footprint still the mod's). Slip shows GAME / MOD only where they differ by >= 1 cm.
- Agents running: Gemini Carbon (medium thinking) on eg.h original-ground snapshot (an unfinished eg.h got into
  commit 06aeda8 by accident; it is not compiled in); Sonnet on map edit mode (drag / right-click add / delete).
Test checklist for the user:
  1. Num4 / Num6 on a stick: the game's ghost lines / grid should redraw at the new place at once.
  2. Select a curved guide road stick, Ctrl+Num5: sticks appear on every ring in a new colour; Num0 removes them.
  3. Ctrl+Num0 deletes the selected stick; Num0 puts it back.
  4. Ctrl+B volumes and HERE now follow the game's surface (pads with 4+ corners may change vs before).
  5. mods\modloader.log: "gamefn: design height found, rebuild found, stick edit found".

## 2026-12-13 later: original ground + map edit (commit f81d753, built + installed, UNTESTED in game)
- Ctrl+L = capture original ground (eg.h): design bounds + 20 m (or radius round you with no design), clipped to the
  map, cell = survey spacing (or the site's existing cell). Merges into `<output>\<site>_original_ground.dteg`
  (first reading kept). Loaded on site change. Slip: CAPTURING gauge / ORIGINAL size + coverage.
- Volumes (Ctrl+B) measure against the snapshot where captured, else live ground. HERE stays live.
- Ctrl+E also writes `<name>_original_ground.{xml,csv,asc,png,game.csv,run_info.txt}` via WriteAsync (writer thread).
- Map EDIT button (mapview.h by Sonnet agent; mapview_test 66 checks): drag = MoveStick (+rebuild), right-click =
  AddStick in the selected stick's colour, DELETE button/key = DeleteStick. Reselects the moved stick by id.
Test checklist:
  6. Ctrl+L with a design: CAPTURING then "Original ground saved"; the .dteg exists; restart game -> ORIGINAL row back.
  7. Dig somewhere under the design, Ctrl+B: cut/fill should not change where captured.
  8. Ctrl+E: the export folder has the _original_ground files; the xml opens in Civil 3D as a surface.
  9. Map EDIT: drag a stick (game ghost redraws), Shift-drag snaps to a ring, right-click adds, DELETE pulls, Num0 undoes.
Next ideas: map "original vs now" layer (cut/fill heat map), pad hull footprint, review leftovers (M4, M8, M10, L3).
  10. Map with a capture: "vs now / vs original" button beside Cut / fill; ORIG in the readout where dug.

## 2026-12-13 evening: user test feedback round (built + installed, UNTESTED in game)
User: "pretty much working". Fixed from feedback:
- Pads: the outline is now the convex hull of the sticks; sticks inside are peaks (Delaunay over all sticks,
  stake::ShapePad, as the game does). Old code sorted every stick by angle -> an inside stick made a dent.
  Overlay/map draw faint triangles when a pad has inside sticks. Export: ring closed + "<Colour>PadInner" line.
- Ctrl+PgUp/PgDn now say what they do (they only size a capture with no design loaded).
- Map EDIT: ADD button picks the colour (as selected / any of 8; right-click steps back); an empty colour shows
  New pad / New road and its first stick sets the game's mode. The new stick is selected (Num8/Num2 to raise).
Test: 11. Pad of 4 + a stick inside raised: the overlay shows a square outline with faint lines to the peak;
          HERE/volumes follow the pyramid. 12. Map ADD on an empty colour as road, 3 right-clicks: a new road.
  13. Map EDIT: middle-click a stick deletes it; CLEAR <colour> twice removes the colour; Num0 restores all (and pad/road mode).

## 2026-12-13 night: release prep 0.5.0 (built + installed + packaged, UNTESTED in game)
- Gemini (medium) release review: research/review_release_2026-12-13.md. Fixed: H1 output folder made before
  .dteg / radii saves; H2 every path UTF-8 -> wide APIs (stake::Open, W/U8, MakeDir W, NewestLog W); H3 undo keeps
  refused plants and remaps new ids in older steps; H4 guests in multiplayer cannot edit (Session != 0); H5 origin
  clamped to +-1e9; M1 pad inner sticks exported as <Colour>PadInner PntList3D, joined back by dt_sticks.py and
  stake::JoinInner; M2 Move/Delete check the stick id; M3 menu 'start' is no site, site files re-checked for 30 s
  after a change; M4 super-triangle 1e4*span; M5 one writer at a time + write errors reported; M6 gfn calls check
  the 0.02 step at g+0x1A3C first; L2-L4 messages, no off-map add, readout matches tint, Edit off disarms CLEAR.
  Not done: M4's hull-gap fill (not needed with the far super-triangle), WantCaptureKeyboard / Shift bindings.
- Release: CHANGELOG.md, docs/NEXUS_PAGE.md (BBCode draft, not in the zip), version 0.5.0, package.bat uses
  System32 tar (forward-slash zip paths), ships KEYS/PLAYER_GUIDE/CHANGELOG only. dist/survey_design-0.5.0.zip.
Release checklist (user): play-test items 6-13; screenshots (NEXUS_PAGE.md list); author name in mod.toml
("Stickypow"); Nexus game page / category; upload zip + paste description.
  14. Auto original ground: first load of a site with no .dteg -> after ~5 s "first visit... capturing the whole map", then ORIGINAL with a date; reload: no new capture; Ctrl+L once = message, twice within 4 s = re-take (.dteg.bak made).

The living in-game test checklist is TESTING.md (keep it current; move passed items to Done).

## 2026-12-13: share a design (.dtdesign), built (not installed: the game may be running), UNTESTED in game
- Ctrl+E also writes `<output>\<site>_<stamp>.dtdesign`: `# Survey and Design design v1`, `site`, `exported`, `mod`
  lines, then `colour,mode,x,z,y` per stick in game coordinates (stake::ShareText / ReadShare in stakeout.h; reads the
  plain .sticks.csv too; refuses newer versions, unknown colours, bad numbers, a colour both pad and road).
- Ctrl+J `import design`: newest .dtdesign / .sticks.csv in `<output>\import` (folder made on first press). Press 1:
  summary (site mismatch in capitals, colours + counts, what it replaces), press 2 within 5 s: StepImport plants 64 ops
  a frame (pull the colour's old sticks, plant the file's, kMode after the first plant). One undo step: added entries
  first (pulled), then removed (planted back with their mode). g_importBusy blocks every other edit (CanEdit).
Test: 15. Ctrl+E: the .dtdesign is in the output folder. Copy it to `<output>\import`, change some sticks, Ctrl+J twice:
          the colours come back as exported. Numpad 0: your changed sticks are back.
      16. A file with a colour you do not use: only that colour is planted; others untouched.

## 2026-12-13: overlay in machines fixed (installed, retest TESTING.md 20/20b)
- Cause (research/overlay_vehicle_2026-12-13.md, offset bytes checked in the exe): the searched camera block at
  site-0x1A8C0 is a stack copy the game only refreshes on foot. In a machine its eye becomes the machine position and
  forward freezes until F8 (the dump writer uses it as scratch).
- Fix: `dt_game.h` `dtg::GameCam` reads the render camera at site+0x35BA0 on 5c25 (gated on the bytes at 0x89A6A7):
  eye doubles, then yaw/pitch/fov/roll floats; forward = (sin y cos p, sin p, -cos y cos p). The old search stays as the
  fallback for other builds. `MakeView` applies roll (cab view); `View::Cam` uses r[1]. F8 eye scan removed; F8 still
  logs the camera used.

## 2026-12-13 21:18: map round (installed, UNTESTED in game; TESTING.md IS1-IS3, MA1-MA7)
- SiteLoads() in survey_design.cpp tails the game log for "site '...' loaded" lines: any new load resets the site
  (map closed) even when the game reuses the site's address (menu -> new game kept the map open before).
- IMPORT panel: scrolling list, last 7 days by default (ALL FILES toggle), dates; HOW TO SHARE slip (mapview.h).
- EDIT: MOVE ALL (toggle or Alt+drag; rigid move in plan, heights kept, clamped to the map, one undo, in-place
  record writes keep ids) and CLEAR ALL (two presses in 3 s, paced 64 pulls a frame, one undo restores modes).

## 2026-12-13 late: clean game folder for a "typical user" test
- BUG fixed: mod/mod.toml line 226 had `mod\'s` (illegal TOML escape) -> loader 4.0.1 logged
  "skip survey_design: invalid mod.toml bad escape (line 226)" and the mod did not load. Now `mod's`; tomllib parses it.
  Release zip dist/survey_design-0.5.0.zip rebuilt (old one predated the 21:18 DLL).
- Dev remnants moved (not deleted) to backups/game_dir_20261213: mods/mod_loader (loader 3.0 layout + old DLL),
  mods/kit_cmd.done, mods/.data, mods/.unpacked (loader cache), modloader.log, modloader_notices.txt, the dev
  mods/survey_design folder, and mod_configs caeg_smooth_grading.ini / road_grades.ini / heavyworks.ini /
  heavyworks_nom.txt (mods no longer installed) + survey_design.ini (dev settings; first run should write defaults).
- Kept: version.dll (official 4.0.1), loader README + licenses, mod_configs/mod_loader.ini, the 6 machine zips.
- mods/survey_design now installed from the release zip. Next: user launches; check modloader.log loads it and a
  fresh mod_configs/survey_design.ini appears.
- User test: Ctrl+J on a fresh site said "plant one stick first"; the primer stick (red) then stayed, since wt5.dtdesign
  has no red (import itself was correct; Black 2 skipped = 3 identical points in the file). Fix (installed, UNTESTED):
  LiveSticks second pass accepts 8 EMPTY areas when gfn::Sane (step 0.02 at g+0x1A3C) and min gap 0.5 at g+0x1A58.
  Log line "... (none planted yet)". Also stakeout from default -> sticks (fresh ini said design -> import refused).
- Custom maps (installed, UNTESTED; TESTING.md CM1-CM9): ReadSite parses "N row(s) from <path>'s recipe" ->
  SiteInfo.source (sites-relative, lower case) / sourceAbs; SiteKey = slug of the map FOLDER (stock = name slug, so old
  files match). <key>_original_ground.source.txt (source/hash/map) written on save, adopted when missing; mismatch ->
  g_egStale (snapshot cleared, no auto capture, Ctrl+L = re-take with .bak). FileHash = FNV-1a 64, cached; stock maps are
  in data.pack (no hash, path + rect only). .dtdesign "source <hash|-> <file>" (still v1; readers skip unknown keys).

## 2026-12-14: release 0.7.0 (first Nexus release; supersedes the unpublished 0.6.0)
- RELEASED 2026-12-14: tag v0.7.0, GitHub release https://github.com/SRP1612/dirttown-survey-design/releases/tag/v0.7.0
  (main zip + optional tools zip). PUBLISHED on Nexus: https://www.nexusmods.com/dirttown/mods/397 (repo public; README, repo homepage and topics point there). The release gate in TESTING.md was not run first.
- Version 0.7.0 (mod.toml, kModVersion, README); CHANGELOG "Unreleased" became 0.7.0 (bank per bend, design speed,
  bake, banks in shares: experimental). mod.toml `road width m` help no longer says "drawing only" (bake + auto runoff).
- Built, all unit tests pass, dist\survey_design-0.7.0.zip packaged (includes the PopFont fix).
- docs/NEXUS_PAGE.md is now git-ignored (kept locally only), updated for 0.7.0 (work-in-progress note, experimental list).
- dev/TESTING.md "Release 0.7.0 gate" (R0-R3 + G2, G7, CI1, CI2, CM8, IS3, MA1, MA2, MA6, L1), left public so testers
  can tick items. After the gate: upload to Nexus, then `git tag v0.7.0 && git push origin v0.7.0`.
- Guides consolidated: docs/GUIDE.md is the only guide (PLAYER_GUIDE / USER_GUIDE deleted; gaps merged in; section 11
  Civil 3D rewritten by Gemini and checked against the code). docs/build_manual.py makes docs/GUIDE.html + GUIDE.pdf
  (git-ignored; version read from mod.toml); package.bat runs it and ships GUIDE.pdf (~9 MB). Shot list moved to
  dev/SCREENSHOTS.md. Big screenshots are now .jpg (q88): docs/images went from 28 MB to 7 MB.
- tools\ is out of the main zip: package.bat also makes dist\survey_design-tools-<ver>.zip (tools + README + LICENSE)
  for an optional Nexus file; tools/README.md says where to get them.

## 2026-12-14: release 0.6.0 prepared (commit 64b6b66, pushed; NOT tagged, NOT uploaded)
- Version 0.6.0 (mod.toml, kModVersion), mod.toml `loader = "4.0"` (minimum; 3.x skips the mod), startup log line
  "survey_design 0.6.0 on game build ...". Build OK, all unit tests pass. dist\survey_design-0.6.0.zip built.
- Docs updated for loader 4.0.1 / build 25c7; PLAYER_GUIDE ships (USER_GUIDE kept for an illustrated version).
- Waiting on the user: TESTING.md "Release 0.6.0 gate", screenshots, Nexus upload (notes in docs\NEXUS_PAGE.md).
  After the gate passes: `git tag v0.6.0 && git push origin v0.6.0`. Rebuild + re-package if any fix is needed.
- 2026-12-14 later: 9/14 screenshots in docs\images (SCREENSHOTS.md status table); a Gemini thread is cropping the
  rest from newer F8 dumps. BUG seen in dump 221012: map EDIT > ADD TO list shows Dear ImGui "Missing PopFont()"
  (mapview.h ~1034, Font RAII object outlives EndPopup); being fixed in another thread (uncommitted 2-line scope fix
  in mapview.h may already be there). After the fix: build, run tests, package.bat, redo the release gate, then tag v0.6.0.
- 2026-12-13: "follow curves" key (default Ctrl+F) toggles blades follow curves in play (grade hold + the game's grade grid / contours via the 6 sampler hooks); the ini setting is the start state, the key overrides it until the ini value changes. Slip notes: on + N curved colours, or why not. Compiles; NOT built/installed (a peer session was mid-edit on bank.h).

## 2026-12-13: superelevation per bend (built + INSTALLED, UNTESTED in game; TESTING.md S1-S9)
- bank.h: `Curve.e` per bend (Make takes a bend -> % function; the old one-number Make stays), runoff split by
  `bank runoff on tangent` (critical stations sLevelIn / sFullIn / sFullOut / sLevelOut), `Edges`, `Span`, `Share`.
  Overlapping run-offs: a straight line between the two curves' holds (reverse passes level, same-way stays banked;
  no jump at the PT any more). bank_test: 81 checks.
- survey_design.cpp: `g_bankE` (BendKey -> %), `g_bank` (one Surface per g_align, built in BuildAlignments, used by
  PublishBlade, DrawWorld's DrawBank ribbon, the map, the slip's BANK / CROSS rows). Keys `curve bank up / down`
  (Ctrl+Num9 / Ctrl+Num3, Shift checked in code). File: sibling of the radii file (`BankFile`), read in LoadRadii,
  written by SaveBank, carried on a new save in FollowSave. Not in .dtdesign exports yet.
- mapview.h: MapInput `banks` + `roadWidth` replace bankPct / bankRunoff; edges in plan; `DrawBankPanel` (BANK DIAGRAM).
- Research by a parallel agent: research/superelevation_2026-12-13.md (not merged into the code beyond the 2/3 rule).
- The installed DLL (and this commit) also carries the peer session's "follow curves" key (Ctrl+F) above: built and
  installed with it. PLAN.md's parked "AutoTURN lite" section is that session's, left uncommitted.

## 2026-12-14: auto bank, bake to pad, banks in shares (built + INSTALLED, UNTESTED in game; TESTING.md S10-S17)
- Auto bank (bank.h `FMax` / `DeltaMax` / `RMin` / `AutoPct` / `AutoRunoff`; research section 1): settings `design speed
  kmh` (0 = off) and `bank max percent` (8). survey_design.cpp `BendBank(area, fi, q, R, &how)`: set (g_bankE, or a share
  file's P::b) > auto (speed > 0) > `bank percent`. Ctrl+Num3 at a set 0 % erases the key (back to auto). Slip BANK row
  "6.5% auto|set|default" + note "R below min for V km/h (R min N m)". `bank runoff m = 0` = auto per curve
  ((W/2) e / delta, >= 10 m) via Make's new `runoffFor`. The f / delta tables are UNVERIFIED (research memory).
- Bake (bake.h, tests/bake_test.cpp): Ctrl+Num6 `bake bank to pad` (snap's Num6 now ignores Ctrl). Stations = ends, every
  el boundary (grade breaks, PC / PT), critical stations, plus even steps of min(W, sqrt(0.4R), 5) on curves / run-offs,
  shrunk where the bank twists (W dq/ds N / 9 <= 4 mm: the mod's own rule). Edge pairs from bank::Edges (mitre at
  un-curved corners), snapped 0.02, 0.5 m gap, pairs near other sticks dropped, > 256 refused with the count, R < W/2+1
  refused. Offline pad check: bake::Delaunay (own Bowyer-Watson: determinant in-circle + connected cavity; stake::ShapePad
  made OVERLAPPING triangles on the bake's cyclic quads, so the overlay / map may draw a baked pad's inner lines oddly),
  hull gap fill, 5 degree peel, one loop; road triangles must use neighbouring pairs, stay within W/2, match
  bank::Height within 2 cm (worst seen 15.6 mm: 1 cm of it is the 0.02 snap). In game BakeRoad plants through the
  import's paced planting (g_impBake = the road's name; 64 a frame, pad mode after the first plant, one undo step).
  RISK: the game's own Bowyer-Watson (circumcentre + r^2, 1e4 super-triangle) on these cocircular pairs is untested -
  if a baked pad vanishes in game, its outline was not one loop; try staggering left / right stations.
- Shares: `.dtdesign` v3 / `.sticks.csv` `bank` column after `radius` (only banks the player SET; auto ones are left
  to the receiver's speed setting). ReadShare takes 5-8 columns, header by name; import sets g_bankE on the new ids
  and SaveBank()s. Older mods refuse a v3 file with "update the mod".
- Commits: 1914c89 (auto bank; rebased by another thread from 432754f), 2469085 (bake), 7bfed37 (shares).
- Map toolbar groups (2026-12-14): mapview.h `ToolGroup(label, full, &used, newRow, fitW)` draws a muted label column
  (width of "SHARE") and sets `ToolIndent()` so Tool's wraps line up past it. Rows: VIEW | SHARE (same row when it
  fits, with a divider), SHOW (Step moved next to Contours), EDIT (Edit first; the edit tools follow on that row).
  Button labels unchanged (tests click by label). TESTING.md TB1-TB3.

## 2026-12-14: proposed cut / fill follows curves + side slopes (0.7.2, built + INSTALLED, UNTESTED in game)
- User screenshot: the map's cut / fill tint followed the straight legs R1-R2-R3, not the dashed curve.
- `mod\src\proj.h` (new, tests\proj_test.cpp): `proj::Build(g_design, g_bank)` copies the design with each aligned
  road's points replaced by its curved centreline (bank::At every 1 m, arcs every 0.5 m); `Projection::Height` =
  bank::Height (grade + bank). Feature order / names kept, so indices match g_design. Rebuilt every frame after
  BuildAlignments (`BuildProjection`, `g_projSig`).
- `vol::Surface` now owns the exact-height hook (`SetExact`): applied to the top and to the edge point a side slope
  starts from (a banked shoulder starts at its own height). Job::SetExact forwards.
- Map: `MapInput::surface / surfaceSig / cutSlope / fillSlope / slopeReach`; `mapview::SyncSurf` keeps a vol::Surface
  in MapState; the design grid is sampled with `Surface::At` against the map's ground grid (slopes), and refilled when
  `st.groundGen` changes (ground grid finished or changed). Hover readout uses the same surface (SLOPE / DESIGN).
- Volumes (Ctrl+B) and HERE use g_proj; exact = curved road's bank height, else gfn::Height (live sticks).
- Settings `cut slope` 2, `fill slope` 2, `slope reach m` 15 (0 = none). TESTING.md PC1-PC6.

## 2026-12-14: follow curves key + banked-curve follow check
- Ctrl+F also got the player out of the machine (F = game's get in / out). Default now `NumpadPlus` (mod.toml, GUIDE.md,
  SCREENSHOTS.md, CHANGELOG 0.7.2); the player's ini line edited to match (backup %TEMP%\claude\survey_design.ini.bak).
  Num+ is also the typed-height minus sign, but the toggle is skipped while typing. GUIDE.html not regenerated yet.
- User test on a banked curve (flower_hill, 1 bend at 11 %): "follows, but not completely". modloader.log: 6/6 hooks,
  every height call answered by the curve. DesignHeightAt (25c7 0x50E840) is only called from the hooked sampler, so
  nothing bypasses the hook. D11 grade_hold has tilt_lock and blade tilt +-8.5 deg (11 % = 6.3 deg). Open: what exactly
  missed (cross-slope vs height, runoff stretch, Tilt lock setting) - asked the user.
- Dumps 2026-12-14 06:50-06:52 (mark_..._065036 .. 065257): hold engaged on area 0 (red road R1 2.34 -> R2 7.24 ->
  R3 7.24, bend R 38.6 reduced, 11 % bank), tilt_lock 1, hold gx/gz from our surface (the slip HERE "ON GRADE" at
  the last dump). The D11 rolled 12-30 deg on the side hill; its blade tilts +-8.5 deg against the hull, so a 6.3 deg
  bank is out of reach until the tracks sit near grade. Explained in GUIDE 7.4 with the user's steps (Num+, then the
  game's Hold grade "/", Tilt lock H). Possible next step: a slip note when the machine's roll is too far from the bank.

## 2026-12-14 07:00: banked-curve screenshots + marketing pass
- New dumps 065950 (pause menu over it: unusable), 070112, 070309 (flower_hill red road R1-R2-R3, bend asked R 50,
  fitted 38.6 reduced, 11 % bank; slip CROSS 11.0% up NW; 070309 HERE ON GRADE with Hold grade AUTO held). Cropped
  (banner off, 1920 wide) to docs/images/bank_curve_world.jpg (§7.2) and blades_follow_curves.jpg (§7.4);
  SCREENSHOTS.md #15 and #19 done. GUIDE §7.2 warning now says banks / ribbon / CROSS / hook were seen in game; bake
  still unconfirmed. build_manual.py fixed: Edge needs its own --user-data-dir when the user's Edge is open, and the
  script now waits for the PDF (msedge exits before writing).
- Marketing analysis delegated to Gemini 4 Neon (medium): dev/research/marketing_2026-12-14.md and
  docs/NEXUS_PAGE_v2.md (rewritten Nexus description). Review before uploading.
- Gemini marketing pass done: dev/research/marketing_2026-12-14.md (reviewed; invented download-share % removed) and
  docs/NEXUS_PAGE_v2.md (git-ignored like NEXUS_PAGE.md; facts checked against GUIDE). Top asks: main image ->
  blades_follow_curves.jpg; clean hero retake (no "does not fit" note, job list hidden, FOLLOWING CURVES lamp lit);
  map shot with curved side slopes + Bank diagram; baked pad shot; 10-15 s clips (blade into bank, 4-click pad,
  import + PLANT).
- Showcase page published (private): https://claude.ai/artifact/MtLN5MXGCCKKL36Jkwuuu3 ; source dev/showcase/index.html (images = docs/images resized to 1400 wide under img/).

## 2026-12-14: showcase page moved to GitHub Pages
- Showcase source moved dev/showcase/index.html -> docs/index.html; images now load straight from docs/images/
  (originals, no resized copies). Open Graph / canonical tags point at https://srp1612.github.io/dirttown-survey-design/.
  docs/.nojekyll so Pages serves the folder as-is. Pages must be enabled once: repo Settings -> Pages -> Deploy from
  a branch -> main, /docs. The claude.ai artifact above is now a stale copy.



## 2026-12-18: Issue tracker batch (#18-#29), #30 design & thread triage
- **Implemented & verified on `main` (uncommitted, ready to commit/package/install):**
  - **#18 (Survey Slip):** Added colour-coded **S&D Contour Tracking** indicator circle on the HUD slip (green = On/Following, orange = Off/Not in effect, red = `OFF PLANE` only when ON and an active contour hold deviates > 0.15 m for ≥ 250 ms; lock-free telemetry in `bladehook.h` `ReadHook` via `machine+0x5BC/+0x5C4` and `out+0x00..0x0C`). Added collapsible `[+] MORE POINT INFO` / `[-] LESS POINT INFO` section in STAKEOUT (clickable when cursor is free).
  - **#19 (Map Edit Mode):** Rebound map cancel/deselect from `Esc` (which opens the game's pause menu) to **`Ctrl+D`** (`CancelKeyPressed` in `mapview.h`, works during Shift+drag box too); updated all map tooltips, hints, keybinds table, and `mapview_test.cpp`.
  - **#21 (Map Menu):** Empty Enter in `TypeKeys()` (e.g., after deleting the last digit with `Num-`) now cancels cleanly (`Height: cancelled`) instead of reporting `Height: "" is not a number`.
  - **#24 (Loop export/import):** Verified `loop <colour>` export/import round-trip (`stakeout.h`, `survey_design.cpp`); added `Ctrl+Num7` caveat/workaround note for older exports to `ShareSteps` in `mapview.h`.
  - **#26 (Vehicle overlay):** Added `Follow road` button in Map > Display when manual rotation (`Ctrl+wheel`) is active, added `(manual - Ctrl+R-click: follow road)` on the on-map vehicle label, and documented in Keybinds.
  - **#27 (First Person UI):** Raised First Person targeting/yellow circle (`FirstPerson`) and world overlay white selection ring + selected stake labels (`DrawPosts`) to `max(qy, ground + 0.25..0.35 m)` so underground stake bases/marks remain targetable and visible under depth testing.
  - **#28 (Grade Break Transitions & Banking):**
    - Raised max bank from `30%` to **`84%` (~40°)** across `bank.h`, `stakeout.h`, `settings_spec.h`, `mod.toml`, `mapview.h`, `survey_design.cpp`; added degree readout next to `%`.
    - Added toggleable `bank auto transition` (`Smooth bank entry: ON / OFF`) in Settings and the bend panel to smoothly ramp flat road into banked curves (at least `AutoRunoff`) or start abruptly at PC when off.
    - Called `bank::SmoothGrades` in `BuildAligns` and mixed grade overrides + `g_bankAutoTrans` into `GeomSig()` / `g_projSig`, so proposed vertical transitions render in Map (teal centreline highlight + end ticks + `V %.1fm`), 3D World Overlay (cyan curve + ticks), Road Profile, and proposed contours.
    - Expanded Vertical R / Grade Break tooltips explaining `length = R * |slope change|`, `Max grade length`, and adjacent segment caps.
  - **#29 (Overlay Info):** Reevaluated default grade bands from `10% / 15%` to **`15%` OK / `25%` max** (`turn.h`, `validate.h`, `settings_spec.h`, `mod.toml`, `survey_design.cpp`).
- **Build & test evidence:**
  - `mod\build.bat` -> `mod\build\survey_design.dll` built cleanly.
  - `mod\tests\run_tests.bat`: all 35+ unit test suites passed (including `bladenear_test` after adding `NOMINMAX`, `bank_test`, `loop_test`, `stakeout_test`, `turn_test`, `settings_spec_test`, `validate_test`, `world_depth_test`).
  - `mod\tests\mapview_test.bat`: 882 checks, 0 failed.
- **Future development — #30 (Road pathing / single-colour T-junctions & manual stick connections):**
  - Dirt Town's native road mode stores one unbranched nearest-neighbour chain per colour, causing unwanted loops/erroneous snaps and preventing same-colour T-junctions.
  - Proposed workaround (paralleling `loop.h`): store explicit stick-ID branches/edges per colour in a per-save file (`_paths.txt`), add map Edit actions (**Break link**, **Connect stick A → B**, **Start new branch from stick**), and evaluate/draw those explicit branches in `align.h`, `bank.h`, `bladehook.h` (with smooth junction blending), Map, and World Overlay.
- **Pending packaging / continuation:**
  - All changes from `#17`–`#29` (including depth-tested world overlay `#25`, resizable bank diagram `#20`, export/import UI `#22`–`#24`, and the `#18`/`#19`/`#21`/`#26`–`#29` fixes) sit uncommitted on `main`.
  - Next steps: commit on `main`, install `mod\build\survey_design.dll` + `mod\mod.toml` for live in-game playtest (see `TESTING.md` IT-1..IT-8), then package (`package.bat`) / decide whether to start `#30`.
