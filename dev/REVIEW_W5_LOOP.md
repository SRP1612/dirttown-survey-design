# Review: Wave 5 task 2, loop roads (`d8baf89`)

Reviewed 2026-12-15 by the hitch-log session (Claude), after the merge. Diff `33361c1..d8baf89`, 19 files, +784/-73.
Checks then: build OK; `run_tests.bat` 0 failed (`loop_test` passes, `mapview_test` 530/530); `playtest_integration`
RR4/RR5 pass; tool tests and `dev/test_evidence.py` OK. (The working tree held the next task's uncommitted
`mapview.h` edits at the time, so this was not a strict check of `d8baf89` alone.)

## To fix (suggested for Wave 5, own branch e.g. `w5/loop-load-guard`)

- [x] **R-LOOP-1: a save's loop order can be overwritten right after loading.** `BuildAlignments`
      (`survey_design.cpp`, the first block) copies each loop road's current stick order into `g_loops` and calls
      `SaveLoops()` when they differ. Review fix `9baa4b2` skips the stale check in `LiveSticks` while a load settles
      (`g_pruneAt`), because the sticks read then may still be the previous save's; this copy has no such guard.
      If old sticks are read then, the new save's `_loops.txt` gets the old order, and the hand-fixed order (tidy,
      Ctrl+Num1 swaps) is lost, or the stale check drops the loop once loading finishes.
      Fix: skip that block while `g_pruneAt` is set. Test: a unit or rig case that loads loops, feeds the other
      save's sticks during the settle window, then this save's: the order survives. In game: LP-6 with two saves
      that both have a loop in the same colour, loading one from the other.
      Not proven that old sticks really linger after a load; the code's own comment assumes it.

*R-LOOP-1/3/4 done in `w5/loop-load-guard` (merge `0130214`): `loop::Sync` skips while `g_pruneAt` is set; `loop::StaleIds`
builds no list; `loop_test` covers the settle window and the ramp direction (lower to higher stick number, never across the seam).*

## To watch / later

- [ ] **R-LOOP-2 (performance): road edges are now drawn along every road**, not just banked bends: up to 4000
      sample points per road on the map (was at most 200 per banked bend) and in the world (was at most 400 per
      bend). The world view only reads ground on screen (cached), but it is new per-frame cost. Intended (LP-11).
      At the play-test, compare the hitch log (`hitch` events, `layers`/`world_ms`) with many long roads on screen.
      If costly: cache the edge samples per alignment, keyed like `map_perf::Key`.
- [x] **R-LOOP-3 (nit): `LiveSticks` builds a small list per loop colour every frame** for `loop::Stale`.
      Cheap, but the hitch log aims for no per-frame allocation; reuse a static buffer or check only when the
      stick signature changes.
- [x] **R-LOOP-4 (no check covers it): ramps on a loop** run from RAMP FROM to TO in stick order (R1, R2, ...)
      and never across the seam (last stick to first). Probably fine; add a TESTING.md line (or a note on LP-10)
      saying which way a ramp runs round a loop, and a test that FROM after TO is refused or reversed as intended.
- [x] **R-LOOP-5 (housekeeping):** *Done: the worktree was removed at the end of task 2 (folder and `.git/worktrees/sd-loop`, after `c0ad4cb`); `git worktree list` shows only main.* WAVE5 task 2 said to remove the `DT\sd-loop` worktree; it is still there
      (`closed-loop` at `2980651`). HANDOFF says the branches are kept, which is fine; the worktree can go.

## Looked right

Closing leg handled in validation, profile, volumes, snapping, export and map legs; New Road refuses to extend a
loop; Grade Road refused without FROM/TO; Ctrl+Num7 / Ctrl+Num1 kept from also firing previous stake / next
colour; the `blades follow curves` default comes from `settings_spec.h`, with an empty ini value falling back to it;
FEATURES row 2, HANDOFF and TESTING LP-1..12 present.
