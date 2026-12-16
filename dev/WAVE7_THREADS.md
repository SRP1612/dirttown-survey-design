# Wave 6 close-out and Wave 7 threads (2026-12-15 evening)

Base: `main` = `490f5ee` (Wave 6 follow-ups 6.6A/B/C, 6.8, 6.9 merged; HANDOFF has the entry). Rules as in
[WAVE6_FOLLOWUPS.md](WAVE6_FOLLOWUPS.md) and [WAVE5.md](WAVE5.md) "Offline workflow": each thread works **only** in its
own sibling worktree by absolute path, commits on its branch (WIP commits early), never merges to `main`, never edits
`dev/HANDOFF.md` or `dev/FEATURES.md`, never installs into the game folder or pushes. The last message is a merge note of
15 lines or fewer: commits, checks run with results, what is not tried in game, anything for other threads.
Checks before calling a code branch done: `mod\build.bat`, `mod\tests\run_tests.bat` 0 failed,
`mod\tests\playtest_integration.bat` RR4/RR5 pass, `python -I -m unittest discover -s tools/tests` if tools changed.
Write docs as UTF-8. The release gate (`dev/release_gate.py`) rewrites `dev/signoff/0.8.3.md`: restore it with
`git checkout -- dev/signoff/0.8.3.md` after any run.

Old worktree folders `DT\sd-auditctl`, `sd-auditdocs`, `sd-overlayrow`, `sd-playroute`, `sd-mapperf`, `sd-saveio`,
`sd-shapepad`, ... are stale (OneDrive blocks deleting them). Don't use them.

## A. 6.7 cross-provider review of the Wave 6 diff: `w6/review`, `DT\sd-w6review` (read-only on code)

Range: the Wave 6 merges on `main`'s first-parent line from `ddb5206` to `a375c01` (list with
`git log --merges --first-parent c380e06..a375c01`), i.e. `git diff c380e06 a375c01`. **Skip** the two w7 merges
`ba61cb8` (shapepad) and `22bc4dc` (map perf): Gemini packets cover them. **Focus first** on `1f78c7c` async save I/O
(rated high risk in FEATURES row 18: save ordering, threading, shutdown, site switch mid-write, guest paths), then
persistent locks (`50c0097`), the guest gate (`a375c01`), map window file I/O (`09382db`), loop legs (`27f66fc`).
Look for real defects only: a concrete failing scenario per finding, file:line, severity, CONFIRMED (you traced it or
wrote a failing test) or PLAUSIBLE. Write `dev/REVIEW_W6.md` (findings table + a fix queue grouped by file) and commit
it. You may add failing tests to prove a finding, on the branch, but do not fix code: the orchestrator turns the queue
into fix branches.

## B. 6.6D release verification: `w6/release-verify`, `DT\sd-relverify` (docs/tests only)

From WAVE6_FOLLOWUPS 6.6D: build + tests on the base; doc links and section refs; every default in GUIDE/KEYS vs
`mod/mod.toml` and `settings_spec.h`; every shortcut in GUIDE/KEYS/TESTING/`dev/signoff/0.8.3-route.md` vs the bindings;
persistence wording (new game / save / Save As / guest) for radii, bank, ramps, locks, loops, owners, map window vs the
code; multiplayer guest checks present in the route (AC-1..4); "not yet tried in game" warnings kept on every untested
feature; GUIDE section 9's HTML-comment marker for 6.6D resolved (6.6A merged: the host-only rule is now true). Fix doc
mismatches on the branch; list code mismatches (don't change code). Close the docs-vs-code packet (`Status: applied`,
one line). **Do not bump versions**: whether the next release is 0.8.3 or 0.9.0 is the owner's decision; report what
each choice would need to change. Report the release-gate result.

## C. Wave 7 map polish: `w7/map-polish`, `DT\sd-mappolish` (code; owns `mapview.h` while it runs)

Three small items, one commit each, each with a `mapview_test` or rig check that fails first where practical:
1. **Clip the map's cut-pad dashes** (trimmed pad triangles drawn dashed) to the map's draw rectangle / visible area,
   as other layers are (2026-12-14 Neon review).
2. **HOW TO SHARE slip names the current folders** (`mapview.h` ~2347): check every folder/file name in it against
   `datadir.h` / `OutputRoot` (`mod_configs\survey_design\share`, `import`, `civil3d`, `site_data`) and the README.txt the
   mod writes; fix the text.
3. **Opacity on every drawing layer:** list every layer `mapview::Draw` draws and which of `terrainOpacity`,
   `designOpacity`, `annotationOpacity` applies (`map_perf::Opacity`); apply the right one where missing (labels,
   legs, rings, bank edges, ramp stretches, findings, unfinished overlay, ...). Add a TESTING section "Wave 7: map
   polish" (MP2-1..) with player checks.
Then a FEATURES-ready one-line summary in the merge note.

## Queue (after C merges; one at a time, each owns `mapview.h`)

- D. Design manager list (P2 "Named designs"): names, point counts, rename, hide, lock, zoom, edit. Plan first.
- E. Zoom-adaptive contour labels: check what Wave 1 OpenAI A covered first; skip if done.
- F. New Road extras (continue, branch, reverse, parallel offset, match elevation): rig/`mapview_test` scenario per
  PLAN P0 item, fix what fails.
- Fix branches from A's `REVIEW_W6.md` queue (take priority over D-F if anything is high severity).

## Needs the owner

- Gemini app packets to send: `audit-controls-review` (rebuild the bundle on `main`: the diff is `147c495..a375c01`),
  `w7-map-perf-review`, `w7-shapepad-review`.
- `Gate:` line in `dev/TESTING.md` `## Release 0.8.3 check`; release version 0.8.3 vs 0.9.0.

# Round 2 (2026-12-16, base = main after the round-1 merges)

Round 1 merged: A `6a2290d`, B `37b6c8f`, C `85ddf08` (see HANDOFF). Same rules as above.

## G. Review fixes: `w6/review-fixes`, `DT\sd-reviewfix` (code; `survey_design.cpp` save/load paths, `mod.toml`)

The fix queue in [REVIEW_W6.md](REVIEW_W6.md) plus the code mismatches in [RELEASE_VERIFY_6.6D.md](RELEASE_VERIFY_6.6D.md).
W6-1 first (guest gate in `SaveLoops`, matching `SaveRadii`/`SaveBank`/`SaveLocks`/`SaveStretches`), then W6-2 (keep a
lock set before the site is named, and write it once the save file is known), then W6-3..6 where a fix is cheap and
safe (PLAUSIBLE ones: prove first or leave with a note), nits W6-7..11, `LoadLocks` for guests, key card mouse
bindings + Ctrl+G, `bank runoff m` help range. One commit per finding. Move each passing check from
`mod/tests/review_w6_checks.cpp` into `mod/tests/playtest_integration.cpp`; delete `review_w6_checks.*` when empty.
Add TESTING rows for anything a player can see. Stay out of `MapEdit` / `mapview.h` where you can (D owns them now);
if you must touch them, keep hunks small and say so in the merge note.

## D. Design manager list: `w7/design-manager`, `DT\sd-designmgr` (code; owns `mapview.h`)

PLAN P2 "Named designs" / NEXT_WAVE 3: a list of the design's colours (features) with name, road/pad, point count,
locked, hidden; actions rename, hide/show on the map, lock/unlock (existing lock path), zoom to, select for edit. Read
PLAN.md, INTERFACES.md (map never changes the game: it pushes `MapEvent`s), the map window / legend code first, and
**write a short plan into the top of your merge-note draft before coding**: where names are stored (per save via
`persave.h`, guests never write, like locks), whether the legend becomes the list or the list is a panel, how hide
interacts with snapping, CHECK DESIGN and volumes (hide = map drawing only unless there is a strong reason). Keep it
small enough for one branch; leave extras as a list. Rig/`mapview_test` scenario for each action. TESTING section
"Wave 7: design manager" (DM-1..). Commit WIP early.

Queue after D: E (contour labels check), F (New Road extras).

## H. Version bump to 0.9.0 (owner decision 2026-12-16): `w7/version-090`, **only after the owner's in-game gate passes**

Owner (2026-12-16): test the major features first, then bump and release 0.9.0; later fixes ship as 0.9.x patches.

The next release is **0.9.0** (not 0.8.3). Per `dev/RELEASE_VERIFY_6.6D.md`: `mod/mod.toml` version, `kModVersion`
(`survey_design.cpp:59`), CHANGELOG `## Unreleased (0.9.0)` -> `## 0.9.0 (date)` on release day, README "latest release"
line at release, GUIDE `(version `0.9.0`...)` wording, TESTING `## Release 0.8.3 check` -> `## Release 0.9.0 check`, route
file `dev/signoff/0.8.3-route.md` -> `0.9.0-route.md` (and its link); the gate then writes `dev/signoff/0.9.0.md`. Run the
release gate (restore the sign-off file after) and report.

## Gemini Wave 7 reviews answered (2026-12-16): queue from [REVIEW_GEMINI_W7.md](REVIEW_GEMINI_W7.md)

- I. (merged `f44fa42`) `w7/pad-order` (code: `delaunay.h`, `stakeout.h`, `bake.h`; not `mapview.h`): insert pad sticks in the game's (x, z)
  order so a rectangle's diagonal matches the game; tests for rotations, forced hull-gap fill, duplicate-stick height; a
  TESTING row reading the game's pad triangles. Can run beside D.
- J. `w7/perf-test` (tests only): tighter budgets after 5 recorded runs, an edit-then-settle case, a curved-road selection.
- Small: `grade road` help wording (`mod.toml`); guest rig additions after G merges.
