# Wave 6 review (6.7): `git diff c380e06 a375c01`

Reviewer: Claude (thread A of [WAVE7_THREADS.md](WAVE7_THREADS.md)), 2026-12-15, branch `w6/review` from `0ead717`.
Range: the Wave 6 merges on `main`'s first-parent line, `ddb5206` to `a375c01`, **without** the w7 merges `ba61cb8`
(shapepad) and `22bc4dc` (map perf), which the Gemini packets cover. Line numbers are `main` at `0ead717`.

Order of reading, as the brief asked: async save I/O `1f78c7c` (in full: `save_io.h`, every call site in
`survey_design.cpp`, the log pump, the rig cases), persistent locks `50c0097`, the guest gate `a375c01`, map window
file I/O `09382db`, loop legs `27f66fc`; then a lighter pass over `cfa9ccb`, `ce06b83`, `9e93eed`, `92a6bb9`, `ddb5206`.

**Verdict: no high-severity defect found.** The async queue's ordering holds up: one FIFO per queue, coalescing
stops at copies and tasks, `Exists()` reads through the queue, `FollowSave` defers a load while the save queue is busy,
the snapshot load / save / `.bak` copy share one FIFO, and the setting only turns off when both queues are idle. Two
real defects (W6-1, W6-2) have failing tests; the rest are low or nits.

CONFIRMED = traced in the code or shown by a failing test. PLAUSIBLE = the code allows it, the trigger is not proven.

## Findings

| # | Sev | Status | Where | Defect | Failing scenario |
|---|-----|--------|-------|--------|------------------|
| W6-1 | medium | CONFIRMED (test) | `survey_design.cpp:1798` `SaveLoops`; callers `:670` (`BuildAlignments`, `loop::Sync`), `:991` (`DesignSig`, stale loop dropped), `:1866`, `:1927` | `SaveLoops` has no `Guest()` gate. `SaveRadii`, `SaveBank` (6.6A), `SaveStretches` (R1-4) and `SaveLocks` (6.5) all return for a guest, so "guests never write" is not true for `_loops.txt`. The automatic callers write without any guest edit. | A guest on a site the log ties to a save (e.g. the guest loaded their own save of the same map earlier in this run, then joined a host: `persave::Next` gives `kLoad` with the guest's own save slug and `LoadRadii` reads that save's loops). 3 s later (`g_pruneAt` clears for guests too) the host's sticks hold none of those ids, so `DesignSig` drops the loop and `SaveLoops` empties the guest's own `<save>_loops.txt`; or `loop::Sync` rewrites it with the host's ids. Without a save, the guest still writes `unsaved_loops.txt`. Test: `review_w6_checks` W6-1 sync and async both FAIL. |
| W6-2 | low | CONFIRMED (test) | `survey_design.cpp:1845-1850` `LoadRadii`; `:4188` `MapEdit` LockColour | A colour locked before the log names the site (`g_atSite` empty) is silently unlocked when it is named. `LoadRadii` keeps radii, banks, ramps and loops set in that window ("held") but `LoadLocks()` / `g_lockedColours = 0` (new game) overwrite the lock. `SaveLocks` wrote nothing meanwhile (no file name yet), yet the toast said "kept per save". | Load a save, open the map within the first seconds, lock Blue ("kept per save"). FollowSave then names the site: Blue is unlocked with no message and the map edits it; no `_locks.txt` is written. Same on a new game. Test: `review_w6_checks` W6-2 load / save / new game FAIL. |
| W6-3 | low | CONFIRMED (read) | `survey_design.cpp:3273-3276` (Ctrl+L stop) with `:2937` (`LoadEg` async) | With `async save io` on, `LoadEg` always sets `g_egLoading`, so stopping a capture always says "your earlier snapshot is being read back", also when there is none (a first capture stopped). Off, the same case says "stopped (nothing saved)". | Async on, first visit to a map, the auto capture runs; Ctrl+L stops it: the toast claims an earlier snapshot. The HUD then shows ORIGINAL "reading..." and the player expects a snapshot that never comes. |
| W6-4 | low | PLAUSIBLE | `survey_design.cpp:2909-2916` (load task), `:2919-2926` `EgLoadPoll`; `save_io.h:135` | The async snapshot load posts its result only at the end of the task. If anything in the task throws (`EgIdReadFrom` / `FileHashRaw` string growth on bad_alloc, an SEH fault caught by `catch (...)` under `/EHa`), `Work` records a generic failure but `g_egLoadRes` is never posted, so `g_egLoading` stays true for the rest of the site. | After such a throw: ORIGINAL "reading..." forever, Ctrl+L answers "still reading the saved snapshot" forever, no auto capture, and VOLUMES waits for the original ground forever (until another `LoadEg`, e.g. a site change). |
| W6-5 | low | PLAUSIBLE | `survey_design.cpp:2990-3009` `EgSaveAsync` | The snapshot and its map id (`.source.txt`) are two renames on the worker with a map-file hash (`FileHashRaw` over the whole map source) between them; the async path widens the window from one frame to the hash's duration. | A re-take after "this map has changed" (stale id) completes; the player quits to desktop while the worker hashes the map file. The new `.dteg` is on disk with the old id; next load says "captured on another version of this map, NOT USED" for the snapshot just taken (the previous one is only in `.bak`). |
| W6-6 | low | PLAUSIBLE | `survey_design.cpp:1900-1906` (`kLoad` retry) | `kLoad` is deferred while `g_saveQ.Busy()`, with no limit. If a write never finishes (a hung CreateFile on a stuck OneDrive placeholder or network folder), the newly opened save is never applied: the old save's locks, radii, ramps and loops stay in effect and every edit is written to the **old** save's files. | Async on, the output folder on a OneDrive path that hangs; open another save: the mod keeps the old save's state and writes the new save's edits under the old save's name. Suggest: after N s busy, log it, tell the player, and load anyway (reads are of other paths than the stuck one, or accept the race). |
| W6-7 | nit | CONFIRMED (read) | `survey_design.cpp:1930` (`kCarry`, fresh) | The guest gate in the new game's first-save branch is partial: `locksWas` is skipped for a guest but `rampsWas`, `was`, `BankFile(was)`, `LoopsFile(was)` are queued deletes and `ownWas` is deleted in place. After W6-1 a guest owns none of these files, so the deletes are writes with nothing to gain. | Only matters if a guest's log ever shows "save: wrote" (not known). Gate the whole `if (fresh)` block (except what mpown owns for guests, if anything) with `!Guest()`. |
| W6-8 | nit | CONFIRMED (read) | `survey_design.cpp:93-96` `SayLater` | One pending-note slot shared by the survey writer thread (`WriteGrid`) and the async snapshot save; the second note in a frame replaces the first. | A survey grid write and an original-ground save finishing within one frame: one of "Survey written" / "Original ground saved" is never shown, nor logged (`SayLater` only stores it; `Say` logs what is shown). |
| W6-9 | nit | CONFIRMED (read) | `design_tools.h:296` `ParallelOffset` | For a loop the minimum is 3 sticks but the refusal still says "collapses to under 2 sticks". | Offset a 4-stick loop far inwards so 2 sticks survive: the note says "under 2". Say "too few sticks (a loop needs 3)". |
| W6-10 | nit | CONFIRMED (read) | `save_io.h:105-111` `Queue::Pending`; `survey_design.cpp:1642-1650` (`ExecIo` Copy) | `Pending()` reports `Exists` for a queued/in-flight Copy whose source is missing, but `ExecIo` then creates nothing (returns true, "nothing to keep"). No caller asks `Exists()` about a `.bak` today. | None now; a future `Exists(g_egFile + ".bak")` would be wrong while the copy is queued. |
| W6-11 | nit | CONFIRMED (read) | `mod/mod.toml` `async save io` help | "the queue is flushed when the game saves" is only true once `FollowSave` sees the log's save line (polled every 2 s), not at the save itself. | Doc wording; say "soon after the game saves". |

### Looked at and found sound (no finding)

- `save_io.h`: `Push`/`Next` hand-off (no lost wake-up: `active_` flips under the lock), `Flush` predicate, coalescing
  across copy/task barriers, failure ring, retry; `StartIoWorker` fallback (no lock held by any `Submit` caller, so the
  in-place `Work` with a task taking `g_lk` cannot self-deadlock: the `ExLock` block at `:3366` submits nothing).
- Setting off/on races: off only when both queues are idle; on while a worker drains is safe (`Push` sees `active_`).
- Log pump: chunk commit re-checks the cursor and `PumpUp()` under `g_logLk`; `ReadSite` / `ParseSave` / `SiteLoads`
  keep complete-line cursors keyed on `g_logGen`; pump death in the menu or a >3 s hitch costs at most one stale frame.
- Site switch mid-write: `FlushSaves` on site change and menu, `kLoad` waits for the queue, the snapshot load sits behind
  any queued snapshot save / `.bak` copy in the same FIFO, `EgLoadPoll` drops results of superseded loads by serial.
- Save-as / first save (`kCarry`): writes from memory to the new names, deletes of the old names queued after, then a
  flush; text-mode files keep CRLF (`carryCrLf`); `.tmp` names never collide across the two queues.
- `colour_locks.h` parse/serialize; `ResetRadii` clears locks; `SaveLocks` guest gate; save-as carries locks.
- `a375c01` guest gate: `BendRadiusStep`/`BendBankStep` `CanEdit()` covers keys, radial menu and map buttons (rig test).
- `map_window.h` parse/fit; `SaveMapWindow` never mid-drag; full-screen restore via `winBack`.
- Loop legs: `RoadLine`, closed `ParallelOffset` normals/mitres, `FindSnaps` direction at the last stick, edge-snap
  refusal, `Straight` closing leg, bank ticks over the seam.
- `ce06b83` undo/redo lock refusal, ChangeHeights NaN level; `9e93eed` `BankSource`, `haveSeen` resets, typed-height gate.

Not reviewed in depth: the 6.4 status bar (grade at cursor), `92a6bb9`'s row-filter margin maths (covered by its
differential test), `ddb5206`'s timer accounting.

## Fix queue (grouped by file)

**`mod/src/survey_design.cpp`** (one fix branch; move each passing check from `review_w6_checks.cpp` into
`playtest_integration.cpp`)
1. W6-1: `SaveLoops`: `if (Guest()) return;` at the top, as `SaveStretches`. Consider gating the `loop::Sync` /
   stale-drop mutations for guests too, so the guest's in-memory loops are not rewritten from the host's ids.
2. W6-2: `LoadRadii`: hold `g_lockedColours` when `g_atSite` was empty (OR the held mask over the loaded one, as radii
   "kept on top") and `SaveLocks()` when the held mask is non-zero. Or: refuse the lock toggle until the site is known
   with a toast that says so.
3. W6-3: Ctrl+L stop: only say "being read back" when the snapshot file exists (`Exists(g_egFile)` / `GetFileAttributes`),
   else "stopped (nothing saved)", as the sync path.
4. W6-4: load task: post the result from a scope guard (or a `try`/`catch` inside the lambda) so `done` is always set;
   `EgLoadPoll` then clears `g_egLoading`.
5. W6-6: cap the `kLoad` deferral (e.g. 5 s), log and toast, then load.
6. W6-7: gate the whole fresh-save delete block for guests.
7. W6-8: make `g_pending` a short queue (or append with a separator).
8. W6-5 (optional): write the map id first to `<id>.tmp`, compute the hash before `eg::Save`, then rename both back to
   back; or write the hash into the id before the snapshot rename.

**`mod/src/design_tools.h`**
9. W6-9: the closed-loop refusal text.

**`mod/src/save_io.h`**
10. W6-10 (optional): document that `Pending` is about the destination being written, or have Copy delete the
    destination when the source is missing so `Exists` is true to it.

**`mod/mod.toml`**
11. W6-11: "soon after the game saves".

## Tests added on `w6/review`

- `mod/tests/review_w6_checks.cpp` + `review_w6_checks.bat`: the playtest rig (the mod's real source, isolated output
  folder). Not in `run_tests.bat` on purpose: it fails on `main` until the fixes land. Result on `0ead717`:
  W6-1 sync FAIL, W6-1 async FAIL, W6-2 load / save / new game FAIL (5 failed, 1 ok).
- Baseline on the same tree: `playtest_integration.bat` ok, RR4 pass, RR5 pass.

## Fix status (`w6/review-fixes`, 2026-12-16)

All eleven fixed, one commit each; the `review_w6_checks.*` rig is gone (its checks are in `playtest_integration.cpp`).
W6-1, W6-2, W6-3, W6-6, W6-8 and 6.6D #2 have rig checks; W6-9 a `design_tools_test` check. W6-4 / W6-5 (PLAUSIBLE)
are cheap guards with no fault hook to prove them; W6-7 is log-driven (`FollowSave`), read only; W6-10 is a comment;
W6-11 wording. 6.6D code mismatches: #1 = W6-1, #2 `LoadLocks` returns for a guest, #3 key card PICKING rows + Ctrl+G,
#4 `bank runoff m` help 0..500; #5 left as history. Player checks: TESTING "Wave 6: review fixes" RF-1..RF-4.
In-memory `loop::Sync` / stale-loop drops still run for a guest (only the file write is gated).
