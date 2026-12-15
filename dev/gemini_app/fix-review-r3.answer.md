# Survey and Design — Fix Review (Round 3)

**Commit reviewed:** `6c08839` (diff from `c0ad4cb`)  
**Scope:** Verification of claimed fixes from Round 2 (`dev/REVIEW_R2_PLAYTEST.md`) and Loop Roads (`dev/REVIEW_W5_LOOP.md`), regression check, and unit-test strength audit.

---

## 1. Fix Table

| ID | Verdict | Fix (`path:line`) | Reason | Test catches revert? | Confidence |
|---|---|---|---|---|---|
| `R2#1` | closed | `survey_design.cpp:2247-2253`, `:2266`, `:2956`, `:4240`, `:4268` | `BindImGui` binds the context (or clears it) before `Update`, and `ImGuiWantsText` guards `GetCurrentContext()`. | yes (`playtest_integration.cpp:15-32`) | high |
| `R2#2` | closed | `mapview.h:1224-1227`, `:2806` | `DesignLegs` includes the closing leg for `ft.closed && n > 2`. | yes (`mapview_test.cpp:1644-1646`) | high |
| `R2#3` | closed | `mapview.h:277`, `:1444-1460`, `:1599`, `:2053` | `PenToggleLock` reads `pen.seen` (last on-map preview) and refuses when stale or missing. | yes (`mapview_test.cpp:1299-1327`) | high |
| `R2#4` | closed | `mapview.h:1474-1494`, `:3662-3664` | `PadSummary` now renders corner count, heights, and cut/fill for freeform pads as well as rectangles. | yes (`mapview_test.cpp:1359-1364`) | high |
| `R2#5` | closed | `survey_design.cpp:2230-2243`, `:2270`, `:2288`; `mapview.h:2698-2700`, `:3358-3389` | `TypeKeys` refuses locked colours up front, `ApplyTypedHeight` verifies the stick changed before printing success, and right-clicking a locked stick opens a menu with Unlock only. | yes (`playtest_integration.cpp:79-83`, `mapview_test.cpp:1188-1197`) | high |
| `R2#6` | closed | `mapview.h:2543-2552` | `Ctrl+Shift+click` now skips selection and ramp marking when `lockedHit` is true. | yes (`mapview_test.cpp:1610-1617`) | high |
| `R2#8` | closed | `profile.h:43-47`; `mapview.h:2174` | `StretchSpan` keeps the first match for each stick ID, so stick 1 resolves to chainage 0 instead of the closing duplicate. | yes (`loop_test.cpp:281-284`) | high |
| `R2#10` | **partly closed** | `survey_design.cpp:1631-1632` | `ReadLoops(g_radiiFile)` now reads the save's own `_loops.txt`, but `ReadBank(from)` on `:1631` still reads the legacy per-map `_curve_bank.txt` when seeded from legacy radii, ignoring the save's own `_curve_bank.txt`. | **no** (`loop_test.cpp:265` only tests `FileBeside` string formatting, not `LoadRadii`) | high |
| `R2#11` | closed | `loop.h:164-198`; `survey_design.cpp:583`, `:1220`, `:1253`, `:1605-1608`, `:2409`, `:2431` | `loop::Merge` keeps deleted IDs in-slot for undo, `UndoRedo` remaps replanted IDs via `loop::Remap` before `LiveSticks` runs `StaleIds`, and `PruneBends(kAbsent)` cleans them on save. | yes (`loop_test.cpp:244-263`; unit-level, `UndoRedo` wiring untested) | high |
| `R2#13` | closed | `stakeout.h:402-407`; `survey_design.cpp:1742`, `:1761` | `ExportPoints` closes `line` for LandXML while keeping `every` deduplicated for `.csv`, `.sticks.csv`, and `.dtdesign`. | yes (`loop_test.cpp:271-279`) | high |
| `R2#14` | closed | `fpselect.h:43-52`; `survey_design.cpp:4145-4151` | `g_fpLastForward` is now anchored on target change/reset and compared with `AimMoved` (0.04 threshold). | yes (`fpselect_test.cpp:12-24`) | high |
| `R2#18` | closed | `mapview.h:2246-2248` | Locked-colour sticks are filtered out of `found` before selecting or panning on a CHECK DESIGN finding click. | yes (`mapview_test.cpp:1604-1607`) | high |
| `R2#20` | closed | `mapview.h:238`, `:2619-2623`, `:3586` | `BoxDrag::dead` keeps `st.box.on` until LMB is released, blocking pan on Esc/right-click cancel. | yes (`mapview_test.cpp:1060-1066`) | high |
| `R2#23` | closed | `survey_design.cpp:759` | `DesignSig()` now mixes `ft.closed`. | no test | high |
| `R2#24` | closed | `survey_design.cpp:2483` | `EditKeys` gates `LoopKey` behind `CanEdit()`, blocking multiplayer guests and busy import/clear states. | no test | high |
| `R2#26` | closed | `bank.h:45`, `:104`, `:215-229`; `align.h:150-153` | `bank::Cross` wraps the first/last curves across the seam for closed surfaces, and `align::Build` names the real stick across the seam instead of `R0`. | yes (`loop_test.cpp:286-313`) | high |
| `R2#28` | closed | `survey_design.cpp:1329`, `:1338` | `Deleted` passes `ModeOf(area)` to `Removed`, preserving pad/road mode when a delete empties a colour. | yes (`playtest_integration.cpp:70-77`) | high |
| `R-LOOP-1` | closed | `loop.h:178-184`; `survey_design.cpp:578-586` | `BuildAlignments` skips `loop::Sync` while `g_pruneAt` is set. | yes (`loop_test.cpp:203-225`) | high |
| `R-LOOP-3` | closed | `loop.h:138-142`; `survey_design.cpp:894` | `StaleIds` scans the stick array in place with no per-frame allocation. | yes (`loop_test.cpp:212,218,224`) | high |
| `R-LOOP-4` | closed | `loop_test.cpp:227-238` | Unit test verifies loop ramps run in stick order (`lo..hi`) and never across the seam. | yes (`loop_test.cpp:227-238`) | high |
| `R2#9` (extra) | closed | `test_guide.h:50-53` | Updated `RR1` guided-test text to `Ramp v` menu after `Draw v`. | no test | high |
| Legend locks (extra) | closed | `mapview.h:1230-1236`, `:2488-2492`, `:3219-3256` | Legend shows padlock and `LOCKED` (including empty locked colours) and right-click unlocks. | yes (`mapview_test.cpp:1220-1238`) | high |

---

## 2. New Problems

| Location | What goes wrong and when | Severity | Confidence |
|---|---|---|---|
| `survey_design.cpp:1631` | **Save's `_curve_bank.txt` ignored when legacy `_curve_radii.txt` exists:** A player on a map with a legacy per-map `_curve_radii.txt` banks a curve on a save without changing any radius (so no save `_curve_radii.txt` is written). On reload, `from` is `old` (legacy), so `ReadBank(from)` reads the legacy bank file and ignores the save's own `_curve_bank.txt`. **Smallest fix:** `if (!save.empty() && Exists(BankFile(g_radiiFile))) ReadBank(g_radiiFile); else if (!from.empty()) ReadBank(from);` | medium | high |
| `mapview.h:1448`, `:1547` | **Stale New Road Lock values after `Reverse`:** In New Road, place 2 points, hover on the map (`seenDraft == 2`), then click `Reverse` (draft size stays 2, but `draft.back()` is now the first point) and immediately click `Lock Length` / `Grade` / `Bearing`. Because `seenDraft == pen.draft.size()` is still true, it locks the stale values from the old last point. **Smallest fix:** set `pen.haveSeen = false;` inside `if (pen.reqReverse)` (`mapview.h:1547`). | low | high |
| `survey_design.cpp:2231-2238` | **`ApplyTypedHeight` overwrites Guest/busy refusal if typed height equals current mark:** A multiplayer guest (or player during import/clear) presses `Num5` and types the stick's current elevation. `SetHeights` refuses and prints the refusal, then `now.mark == got` passes on `:2238` and overwrites the refusal with `R3: <height>`. **Smallest fix:** check `if (!CanEdit() || RefuseLocked(area, "Height edit")) return false;` at the top of `ApplyTypedHeight`. | low | high |

*Regression check:* No regressions were found for ordinary (non-loop) roads/pads, undo/redo, older saves, multiplayer guests, or colour locks outside the items above.

---

## 3. Same Pattern Elsewhere

- `edgesnap.h:24-37` (`edgesnap::Straight`): iterates `ft.pts` without closing `pts.back() -> pts.front()` for `ft.closed`, so snapping to a loop road's edge with curves off misses the closing leg.
- `mapview.h:1636-1644` (`PenUpdate` Shift+click insert): builds `line` from `d.f[fi].pts` without appending `pts.front()` when `d.f[fi].closed`, so Shift+click cannot insert a stick on a loop's closing leg.
- `design_tools.h:260-288` (`ParallelOffset`, called at `mapview.h:1564`): treats a loop road as an open polyline (`n - 1` normals), leaving the closing leg un-mitered on `Offset left`/`right`.
- `design_tools.h:479-483` (`FindSnaps` stick join angle): at the last stick of a loop (`i == n - 1`), uses segment `n - 2 -> n - 1` instead of the closing leg `n - 1 -> 0`.
- `survey_design.cpp:2512` (`EditKeys` Snap to edge): `if (!ft.pad && pi != 0 && pi + 1 != ft.pts.size())` ignores `ft.closed`, treating a loop's first and last sticks as road ends.
- `bank.h:298-299` (`bank::Ticks`): clamps `[lo, hi]` to `[0, s.total]` without wrapping a banked curve's runoff across the seam for `s.closed`.