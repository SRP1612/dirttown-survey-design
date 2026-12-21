# Next wave: lessons and candidate work (compiled 2026-12-15)

Input for planning the waves after the 0.9.0 Waves 1-4 run. Read with `HANDOFF.md` (state), `PLAN.md` (0.9.0 scope),
`ORCHESTRATION.md` (usage rules) and `INTERFACES.md` (shared contracts).

## State at compile time

- `main` = `6d02498` + handoff commits; 33+ commits ahead of `origin/main` (not pushed). `mod.toml` still says 0.8.3.
- **Installed 2026-12-15 09:28:** `6d02498` (all of Waves 1-4, incl. the Wave 4 review fixes), from
  `dist\survey_design-0.8.3.zip` via tar into the game folder; backup `backups\mods_survey_design-20261215-092840`.
- Nothing from Waves 1-4 has been tried in game. TESTING.md: 115 open items, 139 ticked.
- Verification on `6d02498`: build OK, `run_tests.bat` 0 failed, `mapview_test` 520/520, `playtest_integration` RR4/RR5,
  Python tool tests OK.

## Lessons from the Waves 1-4 run

### Orchestration
- **`delegate_task` with `isolation: "worktree"` fails on Windows here** (`PermissionDenied: FileSystem.symlink` on the
  loader folder). Use `isolation: "shared"`, one delegate at a time, each on its own branch, main thread merges.
- **Codex (`gpt-6.1-terra`, medium) stops early on big briefs.** Split them; Wave 3 OpenAI C took two parts.
  Briefs that worked: listed files, acceptance tests, "do not touch" list, report of 10 lines or fewer.
- **Gemini Neon has a hidden per-tier quota.** Medium thinking locked for ~64 h (to ~2026-12-18) while the usage page
  showed 0 %/6 %; low still worked. A transient 429 also cut Wave 1 Gemini A mid-task. Treat Gemini as unavailable
  for planning until it has worked again; Codex took all three Gemini assignments.
- **Limits hit mid-task twice** (Gemini A, Claude B at the Claude 5 h limit). The "WIP(...) before limit" commit on the
  task branch made both resumable: require delegates to commit WIP early and say so in the brief.
- **Cross-provider reviews paid off:** Wave 4 found 12 real defects (W4-01..10) in merged, unit-tested code.
  Keep one review per wave for large changes; skip it for small diffs (ORCHESTRATION rule 4).
- **Main thread owns integration** of `survey_design.cpp`, `mapview.h` and `mod.toml`; agreeing `INTERFACES.md` before
  Wave 1 kept the merges clean. Every wave touched `mapview.h`, so these tasks cannot run in parallel anyway.
- Write docs as UTF-8: a cp1252 0x97 dash in TESTING.md broke `evidence.py` and `playtest_integration`.
- The test rig's `Rig::Button()` searches inside toolbar drop-down menus; new map buttons go in a menu
  (`BeginToolMenu`/`EndToolMenu`).

### Game and loader limits found
- The loader has **no mouse-wheel binding**: the planned "modifier + wheel adjusts height" is not possible.
- **Vehicle state is not detectable**: Mouse4/Mouse5 are not suppressed in vehicles (check conflicts in game).
- Map extents are not decoded from saves: preflight needs `--extent`.
- The game shows a colour's ghost lines only while that colour's stick tool is held.
- Hitches of 0.2-0.8 s happen with recording off too; attributing them needs the mod's own cost per spike frame.

### Plan deviations (decided along the way)
- The planned task tabs (Survey / Design / Earthworks / Inspect / Files) became the one-row drop-down toolbar after the
  user's 07:33 test (`0894647`). Decide whether tabs are still wanted.
- Colour locks are session only (not saved).

## Candidate work

### 1. Gate: play-test the installed build (user, before any new implementation wave)
TESTING.md sections: W1 (selection, panel, menu, history, ramp preview), W1G-01..03 (settings, onboarding), W2-1..8
(New Road / New Pad / snapping), W2G (first person, radial), W3C-01..04 (CHECK DESIGN), W3O (profile, ramp
stretches), W3G (preflight), W4-01..10 (review fixes), DD-1..8 (drop-down toolbar). Use `playtest mode = guided` or
`record`, press F8 on anything odd, then "review my testing session" (`python -I dev/evidence.py`).
Specifically tune: validation thresholds (1 m join, 1-3 m near miss, 0.15 m height, 2 m short road, guesses);
Mouse4/5 conflicts on foot and in vehicles; Shift+click insert on an existing road (link order may connect wrongly);
grade-completion tolerance 3 cm; per-layer timing while navigating and editing.
**The fixes found here are the most likely core of the next wave.**

### 2. Open review findings (not fixed in Wave 4)
- Profile uses chord chainage: on curved roads it differs from volumes and the overlay (use the arc/`align.h` geometry).
- `map_perf_test` is synthetic: it does not exercise `mapview::Draw` / the ImGui draw path.
- Preflight spacing check is O(n^2) (grid bucket it).
- Legend does not show which colours are locked.

### 3. 0.9.0 plan items not done or only partly done
- Map window: full-screen / resizable, remember position and size (window uses `NoSavedSettings`), collapsible left
  panel (only the selection panel collapses).
- Bottom status bar: snap mode, coordinates, elevation, grade.
- Design manager list (P2 "Named designs"): names, point counts, rename, hide, lock, zoom, edit.
- Persistent colour locks (saved per save) + legend indicator (see 2).
- Opacity controls applied to every drawing layer (only some use them so far).
- Contour labels/intervals adapting to zoom: check what Wave 1 OpenAI A covered.
- New Road extras: continue, branch, reverse, parallel offset, match elevation exist in some form in `design_tools.h`;
  check each in game against PLAN P0 before calling it done.
- Task tabs: see Plan deviations.

### 4. Older open items (check whether still open before planning)
- From the 2026-12-14 Neon review: sync disk I/O on the game thread (`eg::Load/Save`, FollowSave reads the log twice,
  SiteLoads) as the likely 32 ms spikes; merge `ShapePad` with `bake::Delaunay`; map cut-pad dashes not clipped;
  HOW TO SHARE slip text still names the old folders. (Several other items from that review were fixed in Wave 0.)
- Trimmed pads: the game's 1 m crease blend is not reproduced (mod planes are sharp); exports carry no pad-trim
  setting; multiplayer: this PC only.
- Older TESTING sections never tried: Ctrl+L stop, blades follow curves / banked turns, superelevation (bank per bend,
  auto bank, bake to pad), proposed cut/fill on curves, map speed retest, multiplayer group owners, drop-in zip (#9).
- Unverified constants: superelevation f / delta tables, vehicle 10/15 % limits, cut/fill RGB shades.

### 5. Docs and release (needed before 0.9.0 ships)
- CHANGELOG `## Unreleased` covers only Wave 1 Claude A. Add Waves 1 (OpenAI A, settings/onboarding), 2, 3 and 4.
- GUIDE / KEYS have nothing on the settings panel, Mouse4/5 + radial menu, CHECK DESIGN, PROFILE + ramp stretches,
  remaining cut/fill, grade completion or New Road / New Pad / snapping (preflight is documented).
- Screenshots: 7 known out of date plus all new UI (SCREENSHOTS.md).
- Release: bump to 0.9.0, PLAN's pre-release checks, `release_gate.py`, sign-off, push `main`, GitHub release.
  Nexus is still on 0.8.0; the Nexus API key is not set up (`release.bat` skips Nexus without it).

### 6. Housekeeping (cheap, inline)
- Prune merged branches (`wave1-*`, `wave2-*`, `wave3-*`, `wave4-fixes`, `features-0.9`, six `worktree-agent-*`).
- Delete leftover folders `DT\sd-wave2b`, `DT\sd-base` if still present.
- Old zips in `dist\` (0.4.0-0.8.0).

## Suggested shape (for the planning thread to decide)
- **Wave 5 = playtest fixes**, sized after item 1: group the failures by file, so `mapview.h` work stays sequential.
- **Docs wave** (item 5) can run alongside in-game testing; it is mostly writing, a good fit for Codex or a Sonnet subagent
  with the code as reference, reviewed by the main thread.
- Items 2-3 go in after the fixes, picked by what the playtest shows players need. Check `/usage` and Codex `/status`
  first; plan for Claude + Codex only until Gemini has worked again.
