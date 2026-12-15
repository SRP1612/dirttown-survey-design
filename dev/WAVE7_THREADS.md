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
