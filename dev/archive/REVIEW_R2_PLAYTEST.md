# Round 2 play-test-by-reading review: verdicts

Source: Gemini's answer to the `untested-features-review` packet, round 2
([gemini_app/untested-features-review.round2.answer.md](gemini_app/untested-features-review.round2.answer.md)), made from
`c0ad4cb`. Every row checked by Claude on `main` `640f12d` (after legend-locks); line numbers below are `640f12d`'s.
Verdicts: **CONFIRMED** (a real bug), **FALSE**, **ALREADY-KNOWN** (round 1 or R-LOOP-1..5 in
[REVIEW_W5_LOOP.md](REVIEW_W5_LOOP.md)), **CHECKLIST-ONLY** (the TESTING.md text is wrong, not the code), **NIT**
(true but harmless or by design).

## Verdicts

| # | Check | Verdict | Where (`640f12d`) | Notes |
|---:|---|---|---|---|
| 1 | W4-04 | CONFIRMED (high) | `survey_design.cpp:2932` (also `:2235`) | `Update` calls `ImGui::GetIO()` every frame, but the mod binds the game's context only in `paper::Begin` (`:4241`, SDK `paper.h:35`), which runs after `Update` and is skipped while nothing is on screen (`:4238`). Until the first bind, `GImGui` is null: a crash on the first frame after load. Nothing guards it. |
| 2 | LP-1 | CONFIRMED | `mapview.h:2751` | `legs = ft.pad && n > 2 ? n : n - 1`: a loop's closing leg is never drawn in the colour line (the hit-test chain at `:1361` and the leg count at `survey_design.cpp:3462` do close it). |
| 3 | W2-5, W4-09 | CONFIRMED (high) | `mapview.h:1443`, `:1523`, `:1997-2004` | `PenUpdate` resets `pen.place` every frame and returns when the cursor is off the map, so with the mouse on the toolbar the Lock buttons lock 0.5 m / 0 % / H 0 / 0 deg instead of the preview's value. |
| 4 | W2-2 | CONFIRMED | `mapview.h:3595-3604` | A freeform pad (`!road && !rect`) gets the road readout (cursor H only); `pen.built` (`:1561-1565`) is computed but no cut/fill is shown, so "the live cut/fill readout matches the result" can't pass. |
| 5 | W4-01 | partly CONFIRMED (low) | `survey_design.cpp:2262-2265`; `mapview.h:2643`, `:3301` | Typing a height (Num5) on a locked stick: `SetHeights` refuses, then the success message overwrites the refusal. The stick menu's Unlock item is unreachable (right-click on a locked stick opens no menu); the legend still unlocks. Locks surviving a reload: by design (session only; persistent locks are Wave 6 item 5). |
| 6 | RR6, W3O-20 | partly CONFIRMED (low) + CHECKLIST-ONLY | `mapview.h:2494-2501` | Ctrl+Shift+click doesn't check `lockedHit`: it selects a locked stick and marks it (applying is still refused, `survey_design.cpp` `RefuseLocked(.., "Ramp")`). The `NextFrom` pre-fill is the intended "next ramp starts from the last TO" (W3O-20), so RR6's "first click FROM, second TO" text is out of date once a stretch exists. |
| 7 | HI2 | NIT | `mapview.h:2667-2669` | Ctrl+Z on the map while a Num5 height is being typed does undo; the typed height then goes to the stick by id (or "the stick is gone"). Harmless; unrelated to HI2. |
| 8 | LP-8, W3O-20 | CONFIRMED | `profile.h:31-37`; `mapview.h:2126` | A loop's profile appends stick 1 again at `chain = total`; the stretch lookup keeps the last match, so a stretch from or to stick 1 shades the wrong span. |
| 9 | RR1 | CHECKLIST-ONLY | `mapview.h:1841`; `test_guide.h:50-53` | RAMP is now a `Ramp v` drop-down after `Draw v`, not a flat group after EDIT; the greyed-out behaviour still holds. Fix RR1 and the guided step text. |
| 10 | LP-6 | CONFIRMED (narrow) | `survey_design.cpp:1617-1626` | When the save has no `_curve_radii.txt` but a legacy per-map one exists, `from` becomes the legacy file and `ReadLoops(from)` / `ReadBank(from)` read the legacy siblings, ignoring the save's own `_loops.txt` / `_curve_bank.txt`. Needs a legacy radii file and a loop with no radius set. |
| 11 | LP-5, LP-12 | CONFIRMED | `survey_design.cpp:893-896`, `loop.h:132-136`; `UndoRedo` `:1188` on | Undo of Clear / Clear all replants every stick with new ids; none is in `g_loops.ids`, so `loop::Stale` drops the loop next frame. `UndoRedo` has the old->new id remap but never applies it to `g_loops`. Single-delete undo of a custom-ordered loop: plausible, same cause. |
| 12 | LP-3 | CHECKLIST-ONLY | `survey_design.cpp:2364`, `:4295`; TESTING.md:822 | With Num Lock off Windows sends Home/End, and the mod already warns that numpad keys need Num Lock on; LP-3 should say "Num Lock on". |
| 13 | G7, LP-1 | CONFIRMED | `survey_design.cpp:1736`, `:1755` | Export closes a loop's point list (`pts.front()` appended for `ft.pad || ft.closed`) but the CSV trim only checks `ft.pad`: `.csv`, `.sticks.csv` and `.dtdesign` get stick 1 twice. |
| 14 | W2G-4 | CONFIRMED (low; game decides) | `survey_design.cpp:4120-4124` | `movedAim` (L1 > 0.002 on the forward vector) snaps the target back to the nearest candidate, undoing a Mouse5 cycle on any camera sway. |
| 15 | W2G-1 | CHECKLIST-ONLY | `survey_design.cpp:2318-2345` | Radial Radius/Bank aren't undoable, but neither are the Num8/Num2 radius and bank keys (pre-existing: radii/banks are settings, not stick edits). W2G-1's "one undo per edit" should exclude them, unless undo for bends is wanted (a feature). Stale radial centre: unsure, game only. |
| 16 | W2-3 | NIT | `mapview.h:2484-2485` | Backspace/Esc are read only while a pen is active and the map has focus; whether the game also respawns/pauses is a game-only question (already a W2-3 point). |
| 17 | W1-P3 | NIT | `mapview.h:2375`, `:2680-2681` | Tint hidden while interacting is the deliberate perf blank (W1-P3 says "after input settles"). |
| 18 | W3C-01, W3C-02 | CONFIRMED (low) + CHECKLIST-ONLY | `mapview.h:2199-2206` | Clicking a CHECK DESIGN finding selects sticks in a locked colour (no `in.locked` check). W3C-01's "make a < 0.5 m gap by dragging or snapping" can't be done (both keep 0.5 m): reword it to use an imported design. |
| 19 | DD-1 | NIT | `mapview.h:1238-1239`, `:2521` | Toolbar wraps by design; the `ToolMenuSeen` hitch race is unverified. |
| 20 | MS2 | CONFIRMED (low) | `mapview.h:2568`, `:2353` | Esc / right-click resets `st.box` with no dead flag, so a still-held left button starts panning next frame. |
| 21 | W3O-20 | NIT | `mapview.h:2916`, `:2964` | Two tags can overlap right after an apply; cosmetic. |
| 22 | W3O-03 | NIT | `mapview.h:2168-2169` | Raw `ImGui::Button` styling; no Esc cancel on the marker drag. |
| 23 | W3O-04 | CONFIRMED (narrow, low) | `survey_design.cpp:756-762`, `:3978-3980` | The profile cache key (`DesignSig` + ids) lacks `ft.closed`; with curves on, `g_projSig` changes anyway, so it's stale only with curves off and the stick order unchanged. The ground lag is by design. |
| 24 | LP-10 | CONFIRMED | `survey_design.cpp:2458-2459`, `:2373` | `EditKeys` calls `LoopKey` before any `CanEdit()`; `LoopKey` doesn't check `Guest()`, so a guest's Ctrl+Num7 / Ctrl+Num1 edits their local `g_loops` and writes `_loops.txt`. |
| 25 | LP-11 | ALREADY-KNOWN (R-LOOP-2) + CHECKLIST-ONLY | `survey_design.cpp:609` | Per-frame edge cost is R-LOOP-2. Lone 2-stick straights get no alignment by design: LP-11 should say 3+ sticks. |
| 26 | LP-1 | CONFIRMED (low) | `bank.h:212-239`; `align.h:63-92`, `:149` | `bank::Cross` doesn't wrap across the seam (station 0 / total): a cross-slope step only where the run-offs reach past the seam leg (the longest leg, so small tight loops). A too-tight bend next to the seam names "R0" (the seam point has `n = 0`). |
| 27 | MS4 | NIT | `mapview.h:3435`; `selection.h:72-75` | "Level to first" uses design order, per `Resolve`'s contract; no tooltip says "first picked". |
| 28 | MS6 | CONFIRMED (medium) | `survey_design.cpp:1334`, `:947`, `:1214` | `DeleteStick` calls `Removed(area, idx, cur)` with the default `road = -1`, so undo of a batch delete that empties a colour doesn't restore pad/road mode. |
| 29 | W1G-03 | NIT | `survey_design.cpp:4287-4291` | The hint hides after the first map open by design; rebound keys are read every frame (the "can't show rebound keys" part is false). |
| 30 | Quantities | NIT | `mapview.h:1791-1792` | Refresh with volumes off tells you to press the volumes key; by design. |

**Counts (30 rows):** CONFIRMED 17 (1, 2, 3, 4, 5 part, 6 part, 8, 10, 11, 13, 14, 18 part, 20, 23, 24, 26, 28),
CHECKLIST-ONLY 3 (9, 12, 15; also parts of 6, 18, 25), ALREADY-KNOWN 1 (25), NIT 9 (7, 16, 17, 19, 21, 22, 27, 29, 30),
FALSE 0 outright (parts of 23 and 29 were wrong). The high-impact ones: 1 (crash), 3 (New Road locks), 11 (undo drops a
loop), 13 (export duplicate), 4 (freeform pad readout).

## Fix queue

### (a) Fold into `w5/loop-load-guard` (with R-LOOP-1/3/4)

| Row | Smallest fix | Game-free test |
|---|---|---|
| 2 | `mapview.h:2751`: `legs = (ft.pad || ft.closed) && n > 2 ? n : ...` | `mapview_test`: 4-stick closed road, curves off: a line between pts[3] and pts[0] in the draw list (or a shared leg-count helper with a unit test) |
| 8 | `mapview.h:2126`: take the first match only (`if (x0 < 0 && q.id == fromId)`, same for `x1`); or tag the closing duplicate in `profile.h` and skip it | `profile_test`: 6-stick loop, stretch R1->R3 resolves to `[0, chain(R3)]` |
| 10 | `LoadRadii`: read loops/bank from the save's own siblings when they exist, legacy only as the fallback | `persave`/loop test, or a rig case: legacy `_curve_radii.txt` + save `_loops.txt`, no save radii: the save's loop loads |
| 11 | In `UndoRedo`, apply the old->new id remap to `g_loops.ids` (and keep `on`) before `loop::Stale` runs | rig: loop, Clear, Undo: loop still on, same order |
| 13 | `survey_design.cpp:1755`: `(ft.pad || ft.closed) && pts.size() > 3` | export test: 4-stick closed road gives 4 rows in `.csv` / `.sticks.csv` / `.dtdesign`, 5 vertices in LandXML |
| 23 | Mix `ft.closed` into `DesignSig()` (`:759`) | none needed (one-line hash input) |
| 24 | `if (!CanEdit()) return;` before the `LoopKey` call (`:2459`) | rig with `Guest()` true: Ctrl+Num7 leaves `g_loops` and `_loops.txt` unchanged |
| 26 | Low: wrap `bank::Cross` run-offs across station 0/total for closed surfaces; name the seam's neighbours, not "R0" | `bank` unit test: small loop, cross-slope continuous at 0 and total |

### (b) Other fixes (one branch each or a few small groups; `mapview.h` ones in sequence)

| Row | Smallest fix | Game-free test |
|---|---|---|
| 1 (**first**) | Bind before use: in `OnFrameBody`, call `ml->ImGui(&g)` and `paper::Begin(g)` before `Update`, or guard `:2235`/`:2932` with `ImGui::GetCurrentContext() &&` | rig: run `Update` with no context set: no crash, `typingNow` false |
| 3 | Keep the last on-map `Placement` (`pen.lastPlace`, set when `pi.cursor`), and read it in the Lock buttons (`mapview.h:1997`) | `mapview_test`: cursor at 10 m, then a frame off-map, Lock Length: `lengthM == 10` |
| 4 | Freeform pad readout: use the built-pad branch when `pen.haveBuilt && pen.built.ok` (check its rect-only `pts[2]` use) | `mapview_test`: freeform pad draft with Level/Offset: readout lines show the built heights and cut/fill |
| 28 | Pass the colour's mode to `Removed` in `DeleteStick` (`:1334`) | rig: delete every stick of a pad, undo: colour is a pad again |
| 5 | `TypeKeys`: refuse a locked colour when typing starts; only print success when `SetHeights` changed it. Stick menu: allow right-click on a locked stick (menu shows Unlock only) | rig: lock, type a height: refusal, no success line |
| 6, 18 | Check `lockedHit` on Ctrl+Shift+click; skip locked sticks when a finding is clicked | `mapview_test`: locked colour, Ctrl+Shift+click / finding click selects nothing |
| 20 | Give `BoxDrag` a `dead` flag on cancel and check it in the pan gate (as `st.drag` does) | `mapview_test`: Shift-drag, Esc, keep LMB down and move: view doesn't pan |
| 14 | Raise the `movedAim` threshold (for example 0.02) or reset only after the aim leaves the cycled target's cone | `fpselect` unit test with a small jitter: the cycled target stays |

Plus the round-1 queue in `gemini_app/untested-features-review.md` (import vs locked colours first).

### (c) TESTING.md text corrections

- RR1 (and `test_guide.h:50-53`): RAMP is the `Ramp v` menu after `Draw v`.
- RR6: once a ramp stretch exists, the first Ctrl+Shift+click pre-fills FROM with the last TO, so the click is TO.
- LP-3: "with Num Lock on" (off sends Home/End; the mod warns).
- W2G-1: radius/bank edits are not on the undo stack (keys and radial alike).
- W3C-01: a < 0.5 m gap can't be made by drag or snap; use an imported design.
- LP-11: road edges need 3+ sticks (a lone 2-stick straight has no alignment).
- Line 1: drop "integration pending" (round 1).

