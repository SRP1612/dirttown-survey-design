# Packet: fix-review-r3

Status: applied (verdicts below, checked by Claude on main `5bde229`; fixes queued as w6/r3-fixes and w6/loop-legs)
Model: Gemini Pro (Thinking). Deep Research: no
Attach: all `fix-review-r3.bundle-<k>-of-<n>.txt` parts in one message (build with `python -I dev/gemini_app/pack.py fix-review-r3`;
about 1.3 MB in parts of at most 300 KB: the app cut a single 1.5 MB file at ~393 KB on the first try)
Answer goes in: `fix-review-r3.answer.md`
Feeds: closes out Wave 5's review loop before Wave 6. Checks that the fixes for the round-1/round-2 findings and the
loop review actually close them, and that they broke nothing nearby. Written 2026-12-15 on `main` `df16bd4`.

Fix list updated 2026-12-15 after `1516f08`. If more fix branches merge before sending, add them below and rebuild.

## Verdict (checked by Claude, 2026-12-15, on `5bde229`)

Answer: `fix-review-r3.answer.md` (bundle from `6c08839`). All claims below hold on `5bde229`.

| # | Claim | Verdict | Queue |
|---|---|---|---|
| R2#10 | `LoadRadii` (`survey_design.cpp:1632`) `ReadBank(from)` reads the legacy per-map bank when the save was seeded from legacy radii, ignoring the save's own `_curve_bank.txt` | **Confirmed** (medium) | w6/r3-fixes + LoadRadii-level test |
| N1 | New Road `Reverse` (`mapview.h:1547`) keeps `pen.haveSeen`, so a Lock right after (cursor off map) locks the old end's values | Confirmed (low) | w6/r3-fixes, mapview_test |
| N2 | `ApplyTypedHeight` (`survey_design.cpp:2235`) has no `CanEdit()`: a guest typing the current height gets a success line over the refusal | Confirmed (low) | w6/r3-fixes, rig test |
| T | No tests for R2#23 (`DesignSig` + closed), R2#24 (LoopKey behind CanEdit), R2#11 UndoRedo wiring | True | w6/r3-fixes: rig tests where the rig can reach them |
| L1 | `edgesnap::Straight` (`edgesnap.h:23`) no closing leg | Confirmed (low: loops with curves off) | w6/loop-legs |
| L2 | Shift+click insert (`mapview.h:1636`) line lacks the closing leg | Confirmed | w6/loop-legs |
| L3 | `ParallelOffset` (`design_tools.h:261`) open polyline for a loop | Confirmed | w6/loop-legs (take `closed`; mitre every corner, close the output) |
| L4 | `FindSnaps` join angle (`design_tools.h:479`) uses the leg before the last stick, not the closing leg | Confirmed (low) | w6/loop-legs |
| L5 | Snap-to-edge end check (`survey_design.cpp:2517`) ignores `ft.closed` (a loop's R1 / last pass as ends) | Confirmed (low) | w6/loop-legs: refuse on loops like a middle stick |
| L6 | `bank::Ticks` (`bank.h:296`) clamps to [0, total]; run-off over the seam not drawn | Confirmed (low, drawing only) | w6/loop-legs |

Order: after 6.5 (`w6/persistent-locks`) merges, w6/r3-fixes, then w6/loop-legs (both touch `survey_design.cpp` / `mapview.h`;
one Codex worktree each, one at a time).

## Files

```files
# review documents first, then the tests the fixes touched, then the source
dev/REVIEW_R2_PLAYTEST.md
dev/REVIEW_W5_LOOP.md
dev/gemini_app/untested-features-review.md
mod/tests/fpselect_test.cpp
mod/tests/loop_test.cpp
mod/tests/mapview_test.cpp
mod/tests/playtest_integration.cpp
mod/src/*.h
mod/src/survey_design.cpp
```

```diff
c0ad4cb
mod/src
mod/tests
```

## Prompt (pack.py puts everything below this line at the top of the bundle)

You are reviewing "Survey and Design", a C++ mod DLL for the game Dirt Town (terrain survey and road/pad design; an
ImGui map window in `mapview.h`, game hooks in `survey_design.cpp`, closed "loop" roads in `loop.h`). The attached
bundle has every source file and the unit tests the fixes touched, with line numbers, three review documents, and (first) a
`git diff` of the source and tests since the commit you last reviewed (`c0ad4cb`). Cite locations as `path:line`
using the numbers in the FILE sections (not the diff's @@ numbers). Do not guess at code that is not in the bundle.

**Situation:** you (in an earlier conversation you can't see) reviewed this code twice and found bugs. Your findings
and our verdicts are in `dev/REVIEW_R2_PLAYTEST.md` (round 2, 30 rows), `dev/gemini_app/untested-features-review.md`
(round 1 verdict table) and `dev/REVIEW_W5_LOOP.md` (R-LOOP-1..5, a separate review of loop roads). Line numbers in
those documents refer to older commits: find the code by function name, not by line. We have since written fixes;
the diff at the end shows them. The game is not available, so this review stands in for a play-test.

**Fix status we claim** (check each one):
- Round 2 rows 2, 8, 10, 11, 13, 23, 24, 26 and R-LOOP-1, R-LOOP-3, R-LOOP-4: fixed (merge `0130214`).
- Round 2 row 1 (ImGui context not bound before `Update` reads it): fixed (merge `df16bd4`).
- Round 2 row 3 (New Road Lock buttons with the cursor off the map): fixed (merge `4aff562`, `w5/pen-locks`).
- Round 2 rows 4, 5, 6, 14, 18, 20 and 28: fixed (merge `1516f08`, `w5/r2-fixes`). Row 5 also makes right-click on a
  locked stick open a menu with Unlock. The TESTING.md text corrections in that merge are not code: skip them.
- Any other row the diff touches: check it too.
- Everything else in the "Fix queue" sections and the round-1 table: not fixed yet. Don't review those, except to
  say if a fix above made one of them worse.

**Task:**
1. For each fix claimed above, say whether it fully closes the finding as described in the review documents. Look
   at the edge cases the finding named, and at every other place the same bug pattern appears (for example, if a
   loop's closing leg was fixed in one leg count, are there other leg counts, `n - 1` loops or `pts.back()` uses
   that still ignore `closed`?).
2. Look for **regressions** in the diff: behaviour that changed for ordinary (non-loop) roads and pads, undo/redo,
   saves loaded from older versions, multiplayer guests (`Guest()`), and colour locks.
3. Say whether the unit tests the diff adds would actually fail if the fix were reverted (a test that passes either
   way is a weak test).

### Answer format

1. **Fix table**, one row per claimed fix: finding id (e.g. `R2#11`, `R-LOOP-1`), verdict (closed / partly closed /
   not closed), `path:line` of the fix, the reason in one or two sentences, and whether its test would catch a
   revert (yes / no / no test). Confidence (high/medium/low) per row.
2. **New problems:** a table of at most 15 rows, most serious first: `path:line`, what goes wrong and when (the steps
   a player would take), severity (high/medium/low), confidence (high/medium/low).
3. **Same pattern elsewhere:** places the fixed bug pattern still exists, one line each, at most 10.

Keep it under about 1,500 words. Skip fixes that are plainly right with one short "closed" row. Don't rewrite whole
files; give the smallest change for anything you report.
