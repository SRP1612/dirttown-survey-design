# Wave 5 plan (drafted 2026-12-15)

Inputs: `NEXT_WAVE.md` (backlog + lessons), `HANDOFF.md` (state), `ORCHESTRATION.md`, `QUOTA.md`.
Baseline: `main` = `fdd31e4`, installed build = `6d02498`. Nothing from Waves 1-4 has been tried in game (115 TESTING items open).

## Shape

The play-test is still the main input, so Wave 5 is split:

- **5a (now, no play-test needed):** work that is either play-test-independent or makes the play-test more useful.
- **Play-test session (user):** on the installed build, with 5a's instrumentation if it lands first.
- **5b (after the play-test):** fixes grouped by file. Size it from the F8 evidence, not from guesses.

**Providers:** Claude + Codex only. Gemini is locked until about 2026-12-17 23:30 CST (QUOTA.md); don't probe before then.
**Gemini app packet:** `dev/gemini_app/io-hitch-audit.md` is ready for the user to send. When the answer comes back,
check it against the code and use it to decide 5b item 3.
Check `/usage` and Codex `/status` before starting. Delegates use `isolation: "shared"`, one at a time, each on its own
branch, and commit WIP early. The main thread merges and owns `survey_design.cpp`, `mapview.h` and `mod.toml`.

## 5a tasks (in this order)

| # | Task | Who | Files | Touches mapview.h? | Review |
|---|---|---|---|---|---|
| 1 | **Spike attribution:** log the mod's own per-layer cost on frames > 100 ms into the session/evidence log, so the 0.2-0.8 s hitches can be blamed or cleared in the play-test | inline (Claude) | `session_stats.h`, `map_perf.h`, small hook in `survey_design.cpp` | no | self |
| 2 | **Legend shows locked colours** (open finding) | inline | `mapview.h` (legend only) | yes, small | self |
| 3 | **Profile uses arc chainage** to match volumes/overlay on curves. Acceptance: new test, curved road, profile chainage == `align.h` arc length to within 1 cm at every sample; `mapview_test` still 520/520 | Codex medium | `profile.h`, `align.h` (read), `mapview.h` ~L2153 axis text, `mod/tests/` new `profile_test.cpp` | yes, small | Claude main thread |
| 4 | **Preflight spacing check: grid bucket** instead of O(n²). Acceptance: `test_dt_preflight.py` passes + a 50k-point case runs in < 2 s | inline (small, Python only) | `tools/dt_preflight.py`, its test | no | self |
| 5 | **Docs catch-up:** CHANGELOG `Unreleased` for Waves 1-4; GUIDE + KEYS sections for settings panel, Mouse4/5 + radial, CHECK DESIGN, PROFILE + ramp stretches, remaining cut/fill, grade completion, New Road/New Pad/snapping, drop-down toolbar. UTF-8 only. **No screenshots yet** (UI may change in 5b) | Codex medium (split in 2: CHANGELOG+KEYS, then GUIDE) | `CHANGELOG.md`, `docs/GUIDE.md`, `docs/KEYS.md`; do not touch code or `docs/images` | no | Claude reads diff |
| 6 | **Housekeeping:** prune merged branches (`wave1-*`..`wave4-fixes`, `features-0.9`, `worktree-agent-*`), delete `DT\sd-base`, `DT\sd-wave2b` (and check `sd-loop`, `sd-mapfix`), old zips in `dist\` | inline, **after user OK** (deletes) | n/a | no | n/a |

Tasks 1-2 go first and get rebuilt and installed so the play-test captures spike attribution. Tasks 3-5 can run while
the user plays (3 only merges, not installed, until the session ends). Code-wise, only 2 and 3 touch `mapview.h`:
run them one after the other.

Verification before each install: build, `run_tests.bat` 0 failed, `mapview_test`, `playtest_integration` RR4/RR5,
Python tool tests.

## Play-test session (user)

`playtest mode = guided` (or `record`), F8 on anything odd, then "review my testing session" (`python -I dev/evidence.py`).
Priority order, if time is short:
1. **DD-1..8** drop-down toolbar and **W1** selection/panel/history: used on every edit.
2. **W2-1..8** New Road / New Pad / snapping, including Shift+click insert on an existing road (link order).
3. **W2G** first person + radial: Mouse4/5 conflicts on foot **and in a vehicle**.
4. **W3C** CHECK DESIGN thresholds (1 m join, 1-3 m near miss, 0.15 m height, 2 m short road): note false alarms/misses.
5. **W3O** profile + ramp stretches; grade completion 3 cm tolerance.
6. **W1G** settings/onboarding, **W3G** preflight, **W4-01..10** review fixes.
7. Hitches: keep recording while navigating and editing (task 1 attributes them).

## 5b (after the play-test)

1. Run `dev/evidence.py`; group failures by file. Anything in `mapview.h` is one sequential stream, owned by the main thread or one Codex task at a time.
2. Fixes outside `mapview.h` (`validate.h` thresholds, `fpselect.h`, `design_tools.h` insert order) can go to Codex in parallel *only* if they share no files.
3. If task 1 blames the mod's disk I/O (`eg::Load/Save`, FollowSave double read, SiteLoads): add "move save I/O off the game thread" as a 5b task (Codex, with Claude review, since it is threading).
4. One cross-provider review if the 5b diff is large (rule 4). Reviewer: Claude Sonnet if Codex wrote it; Gemini only if it is open again after 12-17 23:30 and passes the two-probe check.

## Wave 6 candidates (picked by what the play-test shows)

Resizable/full-screen map window with saved position; bottom status bar (snap, coords, elevation, grade); design manager
list; persistent colour locks; opacity on every layer; zoom-adaptive contour labels (check W1 OpenAI A first); New Road
extras checked against PLAN P0; real-draw-path `map_perf_test`. Then the 0.9.0 release track: screenshots, version bump,
`release_gate.py`, sign-off, push, GitHub release (Nexus still on 0.8.0, API key not set up).

## Decisions needed from the user

- **Tabs:** keep the drop-down toolbar (current) or still build the Survey/Design/Earthworks/Inspect/Files tabs?
- **Install timing:** play-test now on `6d02498`, or wait about 30 min for tasks 1-2 (spike attribution + lock legend)?
- **Housekeeping deletes** (task 6): OK to remove the merged branches and leftover `sd-*` folders?
