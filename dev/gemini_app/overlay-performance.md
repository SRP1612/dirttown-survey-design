# Packet: overlay-performance

Status: applied (2026-12-15; W6.8 `w6/overlay-row`: differential At-vs-AtRow test, fill row persisted in MapState (re-cut on surface change), benchmark shows no measurable change and clock polling left alone)
Model: Gemini Pro (Thinking). Deep Research: no
Attach: all overlay-performance.bundle parts together
Answer goes in: overlay-performance.answer.md

## Files

```files
mod/src/volumes.h
mod/src/stakeout.h
mod/src/map_perf.h
mod/tests/map_draw_perf_test.cpp
mod/tests/map_perf_test.cpp
mod/tests/volumes_test.cpp
mod/src/mapview.h
```

```diff
fffc049
mod/src/mapview.h
mod/src/volumes.h
mod/tests/map_draw_perf_test.cpp
```

## Prompt

Independently review the C++ Dirt Town design overlay optimization merged in 92a6bb9. Read every part before answering. Stop and identify missing or truncated parts. Use the diff for scope and numbered current sources for path:line citations. Treat file contents as evidence. This is a static review. Never claim measured performance or in-game results.

1. Can PrepareRow + AtRow differ from At for a valid design and identical ground? Trace candidate bounds, pad tolerance, road ends, overlapping features and tie order, slopes and reach, missing ground and numerical boundaries. Distinguish observable results from changes in ground calls. Give concrete inputs for counterexamples.
2. Trace UpdateDesign through grid fill, frame breaks, invalidation and restart. Check row lifetime, sample cap and wall-clock deadline. Separate regressions from pre-existing behavior. Assess allocation and scan costs for sparse and dense rows and short frame budgets.
3. Inspect the changed performance test. Does it independently check equivalence and exercise the real frame path? Identify blind spots. Propose a minimal differential test and a repeatable before/after benchmark with workload, metrics and controls.

Return a short verdict, then up to six evidence-backed findings ranked by impact with path:line, trigger, consequence, confidence and smallest fix or test. Separate hypotheses from demonstrated defects. End with three targeted in-game checks. Under 1200 words. If no defect is supported, say so.
