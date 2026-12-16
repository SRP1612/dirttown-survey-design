# Gemini app reviews, Wave 7 (answered 2026-12-16; triage by Claude)

Answers: [w7-shapepad-review](gemini_app/w7-shapepad-review.answer.md),
[w7-map-perf-review](gemini_app/w7-map-perf-review.answer.md),
[audit-controls-review](gemini_app/audit-controls-review.answer.md). Each finding was checked against `main` (`5df0024`).
Verdicts: **ACT** (queue a fix), **LATER** (worth doing, not now), **NO** (wrong, or already done).

## audit-controls-review (6.6A guest gate). Verdict "sound with gaps"

| # | verdict | note |
|---|---|---|
| 1 `SaveLoops` no `Guest()` | NO (done) | Same as W6-1; fixed on `w6/review-fixes` (`24a20ea`). |
| 2 `Guest()` flips if a guest goes solo mid-session | LATER (low) | Real in principle; leaving a session normally reloads a save (`FollowSave` resets per-save state). Only worth a look if a player reports it. |
| 3 guest rig gaps (`FollowSave`, `SaveLoops`, `g_clearBusy`, bank step mid-import) | ACT (tests) | `SaveLoops` guest check arrives with W6-1; add the rest to `playtest_integration.cpp`. |
| 4-7, 9 | NO | Gemini marks them intended; agreed. |
| 8 `grade road` help "Ctrl+Shift+click two of its sticks" | ACT (doc) | Say "Ctrl+Shift+click marks FROM, a second marks TO". `mod/mod.toml:106`. |

## w7-shapepad-review (unified Delaunay). Verdict "merge with changes" (already merged)

| # | verdict | note |
|---|---|---|
| 1 insertion order: the game sorts sticks by (x, z) before triangulating; `ShapePad` and `bake::PadTin` insert in vector order | **ACT (medium)** | `dev/research/stick_functions.md:130` says `BuildAreaGeometry` copies the sticks sorted by (x, z) before the road/pad branch. Insertion order picks the diagonal of a cyclic quad, i.e. **every rectangle pad**, and which of two duplicate sticks survives. Fix in `tin::Delaunay`'s callers (or in it): insert in (x, z) order, map indices back. Then the `AddLiveArea` comment ("insertion order ... part of the geometry key") is wrong: matching by slot still works but order no longer matters. Test: a rectangle's 4 rotations give the same diagonal. In-game check: the research T-check "read cache +0x00" on a non-coplanar rectangle pad (add to TESTING). |
| 4 sliver peeling leaves the outline (`ring` = hull) wider than `tri` | LATER (low) | Peeling is intended (the game's step 4). The map/legs then draw the hull edge over a peeled wedge where the pad top is the game's extrapolation. Option: outline from the post-peel boundary when `peeled > 0`. |
| 3 doubles vs floats for imported designs | NO | Imported pads become floats only once planted; the live path already reads floats. |
| 5, 6 O(N^2) / map churn at 2000+ sticks | LATER | Live pads are capped at 256 sticks. Add a 2000-stick imported pad timing to `shapepad_test`; act only if over ~5 ms. |
| 7 `guard < 4096` cap hit silently | LATER (nit) | Count it in `PadResult`, log when hit. |
| 2 live-pad cache `break`s on first same-colour pad | NO | A live design has one feature per colour. |
| 8, 9 | NO | Game-equivalent behaviour. |
| 10, 11 test gaps (gap fill never forced, duplicate-stick height, 3 km offset strip) | ACT (tests) | Cheap; do with #1. |

## w7-map-perf-review (real-`Draw` frame test)

| # | verdict | note |
|---|---|---|
| Design-layer 3 ms cap review | NO (confirms) | Gemini agrees `designMs = 3` is correct and tear-free. |
| Budgets too loose (`kSteady 50`, `kBare 25`, `kWorst 2000`, `kCold 20000`, refill 250) | ACT (moderate) | Tighten, but not to Gemini's numbers: other worktrees build in parallel on this PC. Proposed: steady 20, bare 10, worst 500, cold 5000, refill 100 (all `* g_scale`); record 5 runs first. **Reject** `kSettleFrames 300 -> 500`: usual is 40 frames. |
| Edit loop never re-traces contours (12 edits restart `designNext` every frame) | ACT (test) | True; also what a player sees while dragging (design layer waits for release). Add "one edit, then settle" timed. |
| `Rig` leaves `in.bend` / `vehicle` / `grades` / `rect` unset; selected stick on a straight | ACT (test) | Select a stick on a curved road and fill those inputs. |
| Per-frame cost outside `Draw` untimed: `DrawWorld` / `DrawBank` (ground read every 1 m), `LiveSticks`, HUD | LATER | Check the hitch log (HL-1..5) names these sections; if not, add them. In-game data beats a headless guess here. |
| Overlays never enabled in the test (unfinished, grades, vehicle, bank panel, profile, check, import) | LATER | Add one case with the heavy ones on (bank panel samples 601 crosses a frame). `ImportScan` sync I/O on click: check against io-hitch-audit. |
| `bank::Locate` / `AtRow` speedups (cache arc ends, bucket rows by x) | LATER | ~5x faster settle; no behaviour change. Only if settle time is noticed in game. |
| Ground refill runs the base budget before the clock | NO | Intended: the budget is a minimum, `groundMs` the extra. |
| Harness vs game (DX11 upload, GPU, fonts, DPI, 4K) | NO | Gemini itself rates these as constant factors that cannot explain 200-800 ms hitches. |

## Fix queue

1. `w7/pad-order` (code, `delaunay.h` / `stakeout.h` / `bake.h`): shapepad #1 + tests #10/#11 + a TESTING row. Touches no `mapview.h`.
2. `w7/perf-test` (tests only): budgets (after 5 recorded runs), edit-then-settle case, curved selection + inputs.
3. Small doc/test items, any branch: `grade road` help; guest rig additions (after `w6/review-fixes` merges).
