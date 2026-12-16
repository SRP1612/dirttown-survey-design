# Packet: w7-map-perf-review

Status: answered (triaged in ../REVIEW_GEMINI_W7.md)
Model: Gemini Pro (Thinking). Deep Research: no
Attach: all numbered parts: `w7-map-perf-review.bundle-1-of-3.txt`, `w7-map-perf-review.bundle-2-of-3.txt`, and `w7-map-perf-review.bundle-3-of-3.txt` (build with `python -I dev/gemini_app/pack.py w7-map-perf-review`)
Answer goes in: `w7-map-perf-review.answer.md`
Feeds: Wave 7 backlog "map_perf_test is synthetic" (branch `w7/map-perf-real-draw`), and the design-layer stall it found

## Files

```files
mod/tests/map_draw_perf_test.cpp
mod/tests/map_perf_test.cpp
mod/src/map_perf.h
mod/src/mapview.h
mod/src/survey_design.cpp
mod/src/volumes.h
mod/src/contours.h
mod/src/proj.h
mod/src/bank.h
mod/tests/map_draw_perf_test.bat
mod/tests/run_tests.bat
```

```diff
6b45c6b
mod/tests
```

## Prompt (pack.py puts everything below this line at the top of the bundle)

You are reviewing a performance test for the map window of "Survey and Design", a C++ mod for the game Dirt Town. The
attached bundle has the source, with line numbers. Cite locations as `path:line` using those numbers. Do not guess at
code that is not in the bundle; say "not in the bundle" instead.

This branch predates main's map-window merge `09382db`; mapview.h line numbers differ from main.

**Background.** The map window is `mapview::Draw` (`mapview.h`), called once per game frame inside the game's Dear ImGui
frame (the mod's hook runs on the game's render thread, between `ImGui::NewFrame` and the game's own `ImGui::Render` /
DX11 backend submit). Players report hitches of 0.2-0.8 s while the map is open. The old test, `map_perf_test.cpp`,
only times a synthetic 128x128 sine grid and `contour::Trace`; it never calls `Draw`.

**What was added.** `mod/tests/map_draw_perf_test.cpp` (the diff is at the end of the bundle, the file is also listed in
full). It builds a headless ImGui context (no renderer, 1920x1080, `RendererHasVtxOffset` set as the game's backend
does) and a scene of about 300 sticks: a straight road, a serpentine road with real bends, a loop road, a zigzag road, a
short branch and three pads, with banked alignments and the proposed-surface projection (`proj.h`, `bank.h`) built as the
mod does. Each timed frame is `ImGui::NewFrame` -> `mapview::Draw` -> `ImGui::Render`; the per-layer split comes from the
`MapState::timer` hooks. It reports cold open, a matrix of layer sets, pan / zoom / hover / edit mode / design edited
every frame (the edit row times draw only and separately reports the alignment, bank and projection rebuild), and asserts only **gross** budgets (steady frame < 50 ms, worst frame < 2000 ms, cold-open work < 20 s,
settle within 10000 frames, < 600k vertices) plus structural checks that the layers really produced contours.

**Measured before the time-budget fix (author's PC, release /O2, other work running; timings vary about 2x between runs):**
steady frame, every layer on: 2-4 ms (bare map 1-2 ms; detail High 4 ms; zoomed in on the loop 4 ms; 110-225k vertices).
Cold open, pan release, zoom release and a design edit: **one frame of 200-440 ms for about 20 frames**, nearly all of it
in the "design" layer (`UpdateDesign` sampling the proposed surface, `designPerFrame` = 4000 samples a frame with no time
cap; about 40-90 microseconds a sample). Turning side slopes off halves it. Ground sampling is a cheap formula here.

**Questions.**
1. Does this test truly exercise the per-frame cost a player sees? Trace `Draw` and list what it runs per frame that the
   test does not reach or does not time (paths gated by input the test never gives, panels, popups, the profile chart,
   the import list, CHECK panel, stretches, vehicle footprint, GRADES, and so on). Which of them could matter?
2. What does it miss compared with in-game drawing: the ImGui backend (vertex/index upload, 32-bit index buffer, draw-call
   count, clip-rect splits), DX present, the game's real ground lookup (`in.ground` costs far more than a formula), real
   font atlas / glyph rasterisation, `paper.h` styling, DPI scale `k`, the real display size? Rate each: could it explain
   a 0.2-0.8 s hitch, or is it a constant factor?
3. Is the design-layer finding real? Read `UpdateDesign`, `SyncSurf` and `vol::Surface::At` (`volumes.h`): is a per-sample
   cost of tens of microseconds plausible for a scene of this size (how does `At` scale with the number of features and
   with the dense centreline points `proj::Centreline` makes), and is the test scene unrealistically heavy or light
   compared with a real Dirt Town design? What is the smallest safe fix (a time cap like `groundMs`, a smaller budget,
   a spatial index)? Review the current 3 ms incremental sampling fix and its correctness.
4. Are the thresholds sensible? They are meant to fail loudly only on gross regressions and never flake. Say for each
   whether it is too loose to catch a real regression or too tight to survive a slow CI-less home PC, and what you would
   change. Is "median of 90 steady frames" a good statistic here? Is the worst-frame limit useful given the known stall?
5. Anything wrong in the test itself: timer accumulation, `Busy()` settle detection, cases that measure the wrong thing,
   scene setup that differs from how `survey_design.cpp` builds `MapInput` (compare with the fields documented in
   `MapInput`), undefined behaviour, a bias from the warm-up.

### Answer format

A table per question: `item | path:line | finding | confidence (high/medium/low)`. At most 60 lines of table in total,
then at most 10 lines of "what I would change first", ordered by value. Mark every claim you could not verify from the
bundle as such.
