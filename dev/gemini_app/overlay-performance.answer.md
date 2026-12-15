# Static Review: Dirt Town Design Overlay Optimization (`92a6bb9`)

## Verdict

**Approve with minor follow-ups.** Static analysis supports **no correctness defect** in `Surface::PrepareRow` + `Surface::AtRow` relative to `Surface::At` for valid designs and identical ground: both observable outputs (`bool`, `Hit`) and `ground` callback invocations are equivalent. The optimization introduces one minor regression (per-frame heap allocations for `Surface::Row` in `UpdateDesign`) and leaves notable test/benchmark blind spots, while `Fill(1, ...)` deadline polling is pre-existing.

---

## Findings (Ranked by Impact)

### 1. Per-frame `Surface::Row` allocations and mid-row re-prepare across frame breaks *(Demonstrated Regression)*
- **Location:** `mod/src/mapview.h:780-792`
- **Trigger:** Any multi-frame `designNext` fill (cold open, pan/zoom, or design edit) where `budget` or `designMs` (3 ms) breaks mid-grid.
- **Consequence:** `vol::Surface::Row row` is stack-local to `UpdateDesign`, so `row.ids` and `row.nearby` heap-allocate and free every frame. When a frame breaks mid-row, `first = true` forces `PrepareRow(z, row)` to re-scan `all_` on the next frame for the same `z`. Under short frame budgets, this overhead amortizes over fewer cells.
- **Confidence:** High.
- **Smallest fix:** Move `vol::Surface::Row designRow` (and a `uint64_t designRowSurfHash` or reset on `surfHash` change) into `MapState` so vector capacities persist across frames and `PrepareRow` is skipped when `row.z == z` and `surf` is unchanged.

### 2. Per-sample `Fill(1, ...)` and `steady_clock::now()` polling *(Pre-existing Behavior)*
- **Location:** `mod/src/mapview.h:782-792`, `mod/src/mapview.h:334-339`
- **Trigger:** Every evaluated sample in `UpdateDesign`.
- **Consequence:** Calling `Fill(1, ...)` in a `do...while` loop invokes `std::chrono::steady_clock::now()` after every single sample (up to 4,000–8,000 times/frame). Because `AtRow` makes sparse-row samples much cheaper than `At`, the relative cost of per-sample clock reads increases. Also pre-existing: `do...while` always evaluates at least one sample even if `designMs <= 0`, and `CopyFrom`-populated cells are skipped inside `Fill` without consuming `budget`.
- **Confidence:** High.
- **Smallest fix:** Poll `steady_clock::now()` every 32 or 64 samples (as `vol::Job::Step` does at `mod/src/volumes.h:322`) and pass a chunk budget to `Fill`.

### 3. Equivalence test blind spots in `map_draw_perf_test.cpp` *(Demonstrated Test Gap)*
- **Location:** `mod/tests/map_draw_perf_test.cpp:218-227`, `mod/tests/map_draw_perf_test.cpp:334-346`
- **Trigger:** Running `map_draw_perf_test` as the sole regression gate for `PrepareRow`/`AtRow`.
- **Consequence:** The tightened check verifies every cell's `float(hit.y)` on the real `ImGui::NewFrame -> mapview::Draw -> ImGui::Render` path, but only on one cold-open scene (`slopes = 2:1`, `slopeReach = 15`, `fineDesign = true`). It does **not** verify:
  - `Slopes() == false` (where `Margin` drops `maxReach`),
  - `Hit::feature`, `Hit::slope`, `Hit::out`, or `ground` call counts,
  - Boundary/tie cases (pad `0.01` AABB tolerance, exact `roadHalf` / `maxReach` cutoffs, equal-distance road ties, overlapping pads, trimmed pads, missing/NaN ground),
  - Post-pan/zoom `CopyFrom` partial refills.
  Tightening `kSettleFrames` to `300` (`mod/tests/map_draw_perf_test.cpp:336`) improves settle-time coverage, but `kWorst` (2000 ms) and `kCold` (20000 ms) remain too loose to detect moderate regressions.
- **Confidence:** High.
- **Smallest test:** Add a focused differential unit test in `volumes_test.cpp` (detailed below).

### 4. Dense horizontal rows still incur `O(K)` per-cell filtering and `row.nearby` writes *(Hypothesis)*
- **Location:** `mod/src/volumes.h:126-143`
- **Trigger:** A row `z` intersecting many primitives `K` (e.g., a long east–west road or dense overlapping features), especially when primitives also span wide `x` ranges.
- **Consequence:** Sparse rows (`K << N`) gain substantially by skipping `N - K` primitives per cell. On dense rows (`K ≈ N`), `AtRow` still scans all `K` entries in `row.ids` per cell and writes to `row.nearby` before `Sample` scans `row.nearby` in `Top` and `NearestEdge`. Whether this is noticeable depends on real site layouts and frame budgets.
- **Confidence:** Medium (static hypothesis; unmeasured).
- **Smallest test:** Include a dense horizontal-road workload in the benchmark below.

### 5. Equivalence of `PrepareRow` + `AtRow` vs `At` *(No Defect Supported)*
- **Location:** `mod/src/volumes.h:116-160`, `mod/src/volumes.h:194-256`
- **Trace:**
  - **Pad bounds & tolerance:** `Prim` stores the full `pts` AABB (`volumes.h:91-94`). `Top` rejects pads outside `[x0-0.01, x1+0.01] x [z0-0.01, z1+0.01]` (`volumes.h:197`), and `NearestEdge` checks outline segments within `p_.maxReach` (`volumes.h:224-231`). `Margin(true)` is `(Slopes() ? p_.maxReach : 0) + 0.01 + 1e-8` (`volumes.h:148`), strictly containing both.
  - **Road ends & shoulders:** `Prim` stores segment endpoint AABBs (`volumes.h:100-102`). `Top` checks `dist <= p_.roadHalf` (`volumes.h:207`); `NearestEdge` checks `dist - p_.roadHalf <= p_.maxReach` (`volumes.h:234-235`). `Margin(false)` is `(Slopes() ? p_.maxReach : 0) + p_.roadHalf + 1e-8`, strictly containing rounded ends and slope reach.
  - **Ties & overlap:** `PrepareRow` and `AtRow` filter `all_` in ascending index order, preserving exact tie-breaking (first pad wins; last equal-distance road wins in `Top`; first equal-distance edge wins in `NearestEdge`).
  - **Missing ground & call counts:** `Read(ground, ...)` is only called after `Top` and `NearestEdge` produce identical results, so ground call counts, arguments, and missing/NaN handling are identical.
- **Confidence:** High.

---

## Minimal Differential Test & Repeatable Benchmark

### Minimal Differential Test (add to `mod/tests/volumes_test.cpp`)
Construct a `stake::Design` containing:
1. Two overlapping pads + a trimmed pad (`TrimPad`) + a pad overlapping a road.
2. Two parallel/crossing roads with exact equal-distance midpoints and rounded ends.
3. Ground returning `false` in one strip, `NAN` in another, and a sloped plane elsewhere.

Run with both `Slopes() == false` and `Slopes() == true` (`cutSlope = 2, fillSlope = 2, maxReach = 15`, `roadHalf = 4`), with and without `SetExact`. Sweep `z` and `x` across cell centers plus exact boundary points (`pm.x0 - 0.01`, `pm.x1 + 0.01`, `roadHalf`, `roadHalf + maxReach`). Assert for every `(x, z)`:
- `gotAt == gotRow`,
- If `gotAt`: `hitAt.feature == hitRow.feature`, `hitAt.slope == hitRow.slope`, `hitAt.y == hitRow.y`, `hitAt.out == hitRow.out`,
- `groundCallsAt == groundCallsRow`.

### Repeatable Before/After Benchmark
- **Workload:** Two fixed `MapState` grids (e.g., `256x256` cells):
  1. *Sparse*: existing `map_draw_perf_test.cpp` 300-stick site (`Scene`).
  2. *Dense*: 200-segment east–west serpentine road + 3 overlapping pads concentrated in a narrow `z` band.
  Run both with `Slopes() == false` and `Slopes() == true`.
- **Metrics:** Total `UpdateDesign` wall time (ms) to fill from empty, median/p95/max per-frame `UpdateDesign` ms under `designMs = 3`, settle frames, and total `ground` calls.
- **Controls:** Compare commit `fffc049` vs `e92dd52` on the same machine, Release build, fixed CPU affinity, 3 warm-up runs + 15 timed runs, reporting median and IQR.

---

## Three Targeted In-Game Checks

1. **Cold open & rapid pan/zoom with all layers on (Tint Smooth + C/F lines + 2:1 slopes):** Open the map over a 200+ stick site, pan across empty and dense road sections, and verify tint/contours settle cleanly with no missing tiles or visual seams at frame-break boundaries.
2. **Boundary & overlap inspection:** Zoom in (`>= 10 px/m`) on a pad overlapping a road, a trimmed pad edge, and a rounded road end; toggle side slopes on/off and verify the cursor readout (`Surface::At`) matches the tinted grid (`UpdateDesign` / `AtRow`) on both sides of the daylight line.
3. **Live edit invalidation:** In EDIT mode, drag a road stick across several frames while tint and proposed contours are enabled; confirm the overlay invalidates, restarts cleanly without stale rows, and converges to the updated geometry.