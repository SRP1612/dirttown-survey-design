# Packet: io-hitch-audit

Status: applied (2026-12-15; answer on 5caaabc checked against 5caaabc and 197a4a5)
Model: Gemini Pro (Thinking). Deep Research: no
Attach: `io-hitch-audit.bundle.txt` (build with `python -I dev/gemini_app/pack.py io-hitch-audit`; about 1 MB)
Answer goes in: `io-hitch-audit.answer.md`
Feeds: WAVE5 Wave 6 item 2 (move save I/O off the game thread?). This static audit pairs with WAVE5 task 1 (runtime spike
attribution): the play-test log says *when* hitches happen, this says *what* code could cause them.

## Files

```files
mod/src/*.h
mod/src/survey_design.cpp
```

## Prompt (pack.py puts everything below this line at the top of the bundle)

You are reviewing the source of "Survey and Design", a C++ mod DLL for the game Dirt Town. The attached bundle has
every source file, with line numbers. Cite locations as `path:line` using those numbers. Do not guess at code that is
not in the bundle.

**Background:** the mod's hooks run on the game's main thread. The entry points are in `survey_design.cpp`: the
per-frame update/draw hooks and the ImGui map window in `mapview.h`. Players see hitches of **0.2-0.8 s**, sometimes
with the mod's session recording turned off. Suspects from an earlier review: synchronous disk I/O on the game thread
(`eg::Load`/`eg::Save` in `eg.h`, FollowSave reading the log twice, SiteLoads), plus work redone every frame that could
be cached.

**Task:** find every place where the mod could block the game thread for more than about 10 ms. Look for:
1. Synchronous file I/O (read, write, directory scan, `std::filesystem`, fopen/ifstream/ofstream) reachable from a
   per-frame hook or a UI event handler.
2. Work that scales with terrain or design size (whole-grid loops, contour/volume/cut-fill recomputation,
   triangulation, sorting) and runs every frame or on every edit, not only when its inputs change.
3. Large allocations or copies made every frame (vectors of grid size, strings built in loops).
4. Anything O(n²) over points, segments or triangles.

For each finding, follow the call path back to the hook that triggers it, and say how often it runs (every frame, every
edit, on save, on load, on a timer) and what triggers it.

### Answer format

1. A table of **at most 25 rows**, worst first: `#`, `path:line`, function, category (1-4), trigger and frequency,
   call path (short), estimated cost at a large map (rough ms, with your assumption), confidence (high/medium/low).
2. **The top 3 fixes:** for each, the smallest change that removes the hitch (cache, dirty flag, move to a worker
   thread, incremental update), with the risks. Note anything that must stay on the game thread (game API calls).
3. A list of the earlier suspects you checked and **cleared**, with one line on why each.

Keep it under about 1,200 words. Don't rewrite whole files.

## Verdict (checked by Claude, 2026-12-15)

Answer: `io-hitch-audit.answer.md` (bundle from `5caaabc`). Every item below still holds on `197a4a5` (loop roads).
Summary: confirms the Wave 6 item 2 premise (original-ground save/load/backup, import scan and export are synchronous
on the game thread) and finds two accounting bugs; no hitch source was measured, so sizes and ms are Gemini's estimates.

| # | Claim | Verdict | Wave 6 task |
|---|---|---|---|
| 1 | `eg::Save` in `StepEg`, `LoadEg`, `.bak` `CopyFileW` in `StartEg` run on the frame thread | Confirmed (`eg::Save` is already timed under `costs.io`; load and `.bak` copy are not) | 6.2a: worker thread behind `async save io` |
| 2 | `ScanImports`, `ExportDesign`, legacy folder moves, `OpenFolder` (`ShellExecuteW`) synchronous | Confirmed by reading; all run on a user action, not per frame | 6.2b: time them; `OpenFolder` on a detached thread (cheap) |
| 3 | `SiteLoads` + `FollowSave` + 30 s `ReadSite` retry read the log twice | Plausible, not traced line by line | 6.2c: one incremental log reader, only if HL hitch log blames `io` |
| 4 | `VirtualQuery` per stick area per live read | Plausible, cost unmeasured | skip unless hitch log points at update |
| 5 | Non-live 1 s design reload | Confirmed; only when sticks are not live | none |
| 6 | `evidence.h:156` flushes per event | Confirmed; background writer thread, low | 6.2d: flush once per drained batch |
| 7 | `session_stats.h:43` `spikeMod += u + d + frameIo` counts I/O twice | **Confirmed** (`Hitches::Record` is right) | 6.2e: `spikeMod += u + d` |
| 8 | `SaveStretches` / `LoadStretches` lack `session::Timer{costs.io}` | **Confirmed** | 6.2e: add the timers (also `StartEg` .bak, `ScanImports`, `ExportDesign`, `OpenFolder`) |
