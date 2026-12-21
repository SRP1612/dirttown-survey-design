# Offline waves 5-7 plan (2026-12-15, revised)

Inputs: `NEXT_WAVE.md` (backlog + lessons), `HANDOFF.md` (state), `ORCHESTRATION.md`, `QUOTA.md`, `gemini_app/README.md`.
Baseline: `main` = `33e39fb`, installed build = `6d02498`. **No game access for a while** (user, 2026-12-15): we keep
going as far as we can offline. Nothing since Waves 1-4 has been tried in game (115 TESTING items open).

User decisions (2026-12-15): keep the drop-down toolbar (task tabs dropped from the plan); hitch logging goes in before
any play-test; housekeeping deletes done; split work into feature branches so it can be tested piece by piece later.

## Offline workflow (applies to every wave until game access returns)

1. **One branch per feature or fix:** `w<wave>/<slug>` off current `main`, one task each. Delegates commit WIP early.
2. **Merge to `main` with `--no-ff`** once the automated checks pass, so each feature is **one merge commit** that can
   be reverted alone (`git revert -m 1 <merge>`). Keep the branch until it passes in game. Don't let branches sit
   unmerged: every wave touches `mapview.h`, and long-lived branches would conflict.
3. **Ledger:** every merge adds a row to [`FEATURES.md`](FEATURES.md): branch, merge commit, TESTING.md section, risk,
   game status. That's the piecemeal test list for later.
4. **TESTING.md:** each feature adds its own section with checks a player can tick, written at merge time.
5. **Risky behaviour changes go behind a setting** where it's cheap (default = old behaviour), so one install can test
   them on and off. First use: moving save I/O off the game thread.
6. **Offline stand-ins for the play-test:**
   - every UI change extends `playtest_integration` (the rig) or `mapview_test` with a scenario, not only unit tests;
   - **Gemini app packets** (user sends by hand, see `gemini_app/README.md`) do static "play-test by reading" and
     audits; the main thread checks every claim against the code before it becomes a task;
   - one cross-provider review per wave for large diffs (Claude Sonnet if Codex wrote it).
7. **Checks before each merge:** build, `run_tests.bat` 0 failed, `mapview_test`, `playtest_integration` RR4/RR5,
   Python tool tests. No installs into the game folder while offline. `dist` zips only if a wave asks for one.
8. **Providers:** Claude orchestrates and does small tasks inline; Codex (`gpt-6.1-terra`, medium) implements bounded
   tasks with `isolation: "shared"`, one at a time; Gemini Antigravity is locked until ~2026-12-17 23:30 (QUOTA.md):
   after that, probe twice before giving it work. Check `/usage` and Codex `/status` at the start of each wave.
9. **Order within a wave:** inline tasks that touch `mapview.h` / `survey_design.cpp` first, then delegate tasks that
   share no files. The main thread owns `survey_design.cpp`, `mapview.h`, `mod.toml` and all merges.

## Wave 5 (now)

| # | Branch | Task | Who | Files | Review |
|---|---|---|---|---|---|
| 1 | `w5/hitch-log` | **Spike attribution:** on frames > 100 ms, write the mod's own per-layer and per-hook cost into the session/evidence log, so the hitches can be blamed or cleared at the first play-test. Unit test for the record format | inline | `session_stats.h`, `map_perf.h`, hook in `survey_design.cpp`, `evidence.py` reader | self |
| 2 | `w5/closed-loop` | **Bring `closed-loop` onto main.** 3 unmerged commits from 2026-12-15 00:34-00:45 (loop roads, blades follow curves on by default, loop key without Shift), based on pre-Wave 1 `089a95e`, 14 files / +600. Rebase onto main, resolve against Waves 1-4, add tests. Then remove the `DT\sd-loop` worktree | inline | per the branch (`design_tools.h`, `mapview.h`, ...) | Claude Sonnet subagent (big merge) |
| 3 | `w5/legend-locks` | **Legend shows locked colours** (open finding) | inline | `mapview.h` (legend) | self |
| 3b | `w5/loop-load-guard` | **Loop review fixes** (`REVIEW_W5_LOOP.md`): R-LOOP-1 (no loop-order save before `g_pruneAt` clears after a load), R-LOOP-3 (no per-frame vector in LiveSticks' stale check), R-LOOP-4 (ramp direction on a loop: test + LP-10 note). Also the loop items of `REVIEW_R2_PLAYTEST.md` fix queue (a) | inline | `survey_design.cpp`, `loop.h`, `profile.h`, `mapview.h`, tests | self |
| 4 | `w5/preflight-grid` | **Preflight spacing check: grid bucket** instead of O(n²). Acceptance: `test_dt_preflight.py` passes + a 50k-point case under 2 s | inline | `tools/dt_preflight.py`, its test | self |
| 5 | `w5/profile-arc` | **Profile uses arc chainage** (matches volumes/overlay on curves). Acceptance: `profile_test` case on a curved road, profile chainage == `align.h` arc length within 1 cm at every sample; `mapview_test` all pass | Codex medium | `profile.h`, `align.h` (read), `mapview.h` axis text, `mod/tests/profile_test.cpp` | Claude main thread |
| 6 | `w5/docs` | **Docs catch-up**, two Codex runs: (a) CHANGELOG `Unreleased` for Waves 1-4 + KEYS; (b) GUIDE sections: settings panel, Mouse4/5 + radial, CHECK DESIGN, PROFILE + ramp stretches, remaining cut/fill, grade completion, New Road/New Pad/snapping, drop-down toolbar, loop roads. UTF-8 only. No screenshots (need the game) | Codex medium | `CHANGELOG.md`, `docs/GUIDE.md`, `docs/KEYS.md`; don't touch code or `docs/images` | Claude reads diff |

**Gemini app packets (user sends whenever convenient):**
- `io-hitch-audit`: ready. Static audit of game-thread I/O and per-frame cost. Feeds Wave 6 task "save I/O off the game thread".
- `untested-features-review`: ready. Predicts which open Wave 1-4 TESTING checks would fail. Feeds the Wave 6 fixes.
  Send **after task 2 merges** if possible, so it reads loop roads too (rebuild the bundle then).

## Wave 6 (after the Wave 5 merges and both packet answers)

1. **Confirmed findings from `untested-features-review`**: each fix gets its own branch, a rig/unit test that reproduces
   it first, then the fix. Group by file; `mapview.h` fixes run one after another.
   **Answered 2026-12-15:** the ordered task list is in `gemini_app/untested-features-review.md` ## Verdict
   (import vs locked colours first). Loop roads were not in that bundle.
2. **Save I/O off the game thread** (if `io-hitch-audit` confirms `eg::Load/Save`, the FollowSave double read or
   SiteLoads): Codex, behind a setting `async save io` (default off), Claude review (threading). Also fix the cheap
   per-frame caches the audit confirms.
   **Answered 2026-12-15:** see `gemini_app/io-hitch-audit.md` ## Verdict. Do 6.2e first (one-line `spikeMod`
   double count, missing `costs.io` timers) so the HL hitch log blames I/O correctly before moving anything to a worker.
3. **Map window:** resizable / full-screen, position and size saved (drop `NoSavedSettings` or save our own);
   collapsible left panel. Rig scenario for resize and reopen.
4. **Bottom status bar:** snap mode, coordinates, elevation, grade under the cursor.
5. **Persistent colour locks** (saved per save, via `persave.h`), legend already shows them after Wave 5 task 3.
6. Packet: **docs-vs-code audit** (GUIDE/KEYS against the code after Wave 5 task 6).
7. One cross-provider review of the Wave 6 diff.

## Wave 7 (if still offline)

Design manager list (names, point counts, rename, hide, lock, zoom, edit); opacity on every drawing layer; zoom-adaptive
contour labels (check what Wave 1 OpenAI A already covered); New Road extras (continue, branch, reverse, parallel
offset, match elevation) checked against PLAN P0, with rig scenarios; `map_perf_test` through the real `mapview::Draw`
path; merge `ShapePad` with `bake::Delaunay`; clip map cut-pad dashes; HOW TO SHARE slip names the current folders.
Release prep that needs no game: version bump to 0.9.0 on a branch, `release_gate.py` dry run, CHANGELOG tidy.

## When game access returns

1. Install `main` (back up first, per [[deploy-via-zip]]), `playtest mode = guided`, work down `FEATURES.md` in order,
   F8 on anything odd, then `python -I dev/evidence.py`.
2. A feature that fails and can't be fixed quickly: `git revert -m 1 <its merge>` and carry on.
3. Then screenshots, sign-off, 0.9.0 release (GitHub; Nexus is still on 0.8.0 and needs the API key set up).

**Risk of going far offline:** each wave stacks more untested code on Waves 1-4. The ledger, one merge per feature, the
settings toggles and the review packets keep it testable and reversible. If the `untested-features-review` answer
predicts many failures, spend Wave 6 on fixes and skip the new features in Wave 6 items 3-5.
