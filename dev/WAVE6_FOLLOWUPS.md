# Wave 6 follow-ups from the 2026-12-15 Gemini answers

Written 2026-12-15 by Claude (orchestrator) from three Codex checks of the Gemini app answers. Base commit for all
line numbers: `e92dd52` (main). Each task below runs in its **own thread and worktree branch**. Threads do **not**
merge to `main` and do **not** edit `dev/HANDOFF.md`; their final message is the merge note. The orchestrator merges
(`--no-ff`) and updates HANDOFF. Only Claude is available as an agent; Gemini is reachable only through hand-sent
packets in `gemini_app/` (see its README).

Worktrees (siblings of the repo so `mod\build.bat` finds `..\..\DirtTownModLoader-4.0.1`): `DT\sd-auditctl`
(6.6A), `DT\sd-auditdocs` (6.6B/C), `DT\sd-overlayrow` (6.8), `DT\sd-playroute` (6.9). T3's own worktree threads
fail in this project (it can't symlink `DirtTownModLoader-3.0.0`: PermissionDenied), so threads run at the project
root and work in these folders by absolute path.

## 6.6A: controls and guest-edit fixes (code), branch `w6/audit-controls`

Source: [docs-vs-code answer](gemini_app/docs-vs-code.answer.md) rows 5, 13, 15, 17-19 and missing-doc #12; Codex
verified every row at `e92dd52`.

1. **Guest radius/bank edits (most important).** Radius and bank edits reach their mutation functions without
   `CanEdit()` (`survey_design.cpp:1083`): numpad shortcuts (`EditKeys`, ~2735-2776), first-person radial menu,
   map radius/bank controls (~4232). The bend-step functions (~2594-2637) call `SaveRadii()` / `SaveBank()`, which
   have no guest check either, so a guest writes files. Enforce the existing host-only policy **at the shared
   bend-edit functions** (one gate, not per caller). Keep single-player design-file editing working; check import and
   clear paths. No evidence it changes the host's game: say so, and add a multiplayer check to TESTING.
2. Ramp hint text says Ctrl+click; the binding is Ctrl+Shift+click (`survey_design.cpp:2554`, `mapview.h:2635`).
3. Num Lock warning omits both loop bindings (`survey_design.cpp:4679`).
4. Outdated help/messages: bake refusal message, bake pad-stick message, clear confirmation text, manifest bake help
   ("first empty colour": locked colours are skipped) in `mod/mod.toml`.
5. Tests for each where practical (rig or unit), run `run_tests.bat`, build the DLL. Add TESTING rows for in-game
   checks (guest keyboard, radial, map paths).
6. When done, write a Gemini packet `gemini_app/audit-controls-review.md` (from TEMPLATE, `Status: ready`, bundle
   adds `git diff e92dd52..w6/audit-controls`) asking for a review of the guest gate. The user sends it by hand.

## 6.6B + 6.6C: player docs, branch `w6/audit-docs`

Source: same answer, all mismatch rows except the code rows above, plus missing-doc #1-11. Codex qualifications:

- Profile chainage: arc length on a valid curved surface; straight chords without it; loops return to stick 1;
  tie-ins can extend before the first / past the last stick (`profile.h:29`).
- Settings: vehicle override 0 = preset; length >= wheelbase; max grade >= OK grade; side slopes stop at daylight or
  the reach; hitch log = frames > 100 ms, max 600 records per session (`turn.h:78`, `settings_spec.h:255`,
  `session_stats.h:77`).
- Versions: manifest/DLL stay **0.8.3**. GUIDE says it covers upcoming 0.9.0; bug-report example uses a placeholder.
- Turning radius example: default haul truck rounds to 7.0 m; name the truck.
- Extra items Codex found: KEYS still has FILES/IMPORT as direct controls; GUIDE steering formula oversimplifies
  articulated machines; quantities refresh rules; CHECK DESIGN per-code finding cap.
- Colour locks: persist per save (host); say "session only for guests" only if the code shows it.
- **Guest radius/bank wording:** describe the intended host-only rule and mark it "(fixed in 6.6A)"; don't describe
  the current bug as a feature.
- Files: `docs/GUIDE.md`, `docs/KEYS.md`, `CHANGELOG.md` (Unreleased), `tools/README.md`, `README.md`. Not
  `mod/mod.toml` (6.6A owns it).

## 6.6D: release verification (after A, B, C merge; orchestrator)

Build + tests, doc links and section refs, documented defaults vs manifest/settings, shortcuts vs bindings,
persistence for new game / save / Save As, multiplayer guest checks in the playtest route, keep "not yet tried in
game" warnings, close the docs-vs-code packet.

## 6.8: overlay sampling follow-ups (code), branch `w6/overlay-row`

Source: [overlay-performance answer](gemini_app/overlay-performance.answer.md); Codex agreed: keep the `92a6bb9`
merge, no correctness defect.

1. **Differential test** in `mod/tests/volumes_test.cpp`: `At` vs `PrepareRow`+`AtRow` on overlapping pads, a
   trimmed pad, pad over road, equal-distance roads, rounded ends; ground false / NaN / plane; slopes on and off,
   with and without `SetExact`; exact boundary points. Compare bool, `feature`, `slope`, `y`, `out` and ground call
   counts. Write it first; it must pass on current code.
2. **Persist the row** (`vol::Surface::Row`) in `MapState` so its vectors keep capacity and `PrepareRow` is skipped
   when `row.z == z` and the surface hash is unchanged (`mapview.h:780-792`). Invalidate on surface change.
3. Benchmark only (no change): sparse + dense site, slopes on/off, `fffc049` vs new; report numbers. Do **not**
   change per-sample clock polling unless the numbers show it matters.

**Done on `w6/overlay-row`** (not merged): (1) `volumes_test.cpp` differential test, committed first, passes on the old code and
fails when `Margin` is shrunk; (2) `MapState::designRow` + `designRowSurf` (invalidated by `surfHash`, `Reset`), checked by
`map_draw_perf_test.cpp` section 4 (a fill cut off mid-row, then a road added along that row; fails without the invalidation);
(3) `mod/tests/overlay_row_bench.bat` (cold open, design layer only; `OVERLAY_BENCH_RUNS`), before = `147c495`, after = this
branch, interleaved x3, 15 runs each, median total design ms over the cold open (p95 frame is the 3 ms `designMs` cap in
every case, so the total is the figure that moves):

| scene | slopes | before | after |
|---|---|---|---|
| sparse (perf scene, 3399 pts, 68k cells) | off | 23.6 / 23.6 / 22.0 | 24.0 / 23.6 / 21.9 |
| sparse | 2:1 r15 | 117 / 116 / 107 | 117 / 117 / 107 |
| dense E-W road + 3 pads (883 pts, 5-10k cells) | off | 10.0 / 9.8 / 9.1 | 9.9 / 10.0 / 9.1 |
| dense | 2:1 r15 | 53.7 / 53.4 / 49.7 | 53.8 / 53.7 / 49.2 |

No measurable change (within the 1-2 % run-to-run noise): the per-frame `Row` allocation was never significant, and a row
cut off mid-way is rare. `steady_clock::now()` costs 16 ns against 324 ns (sparse, slopes off) to 4.8 us (dense, slopes on)
per cell, so the per-sample poll is at most about 5 % of the cheapest case: **not worth changing**.

## 6.9: playtest route, branch `w6/playtest-route`

Source: [playtest-route answer](gemini_app/playtest-route.answer.md) (not yet checked).

1. Check Gemini's six contradictions against the docs; fix the confirmed ones in `dev/TESTING.md` and
   `dev/SCREENSHOTS.md`. **Don't edit `docs/KEYS.md`** (6.6B owns it; list any KEYS fix in the final message).
2. Turn the 7-stop route into `dev/signoff/0.8.3-route.md` with corrected IDs/keys, the Stop 4 ramp shortcut
   Ctrl+Shift+click, and a separate multiplayer stop (guest radius/bank, from 6.6A) marked "needs two players".
3. Set the packet to `applied` with a one-line summary.
