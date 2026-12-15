# 6.6D release verification (2026-12-15, base `0ead717`, branch `w6/release-verify`)

Docs against code, no game. Nothing here was tried in game. Versions were **not** bumped.

## Checks run

| Check | Result |
|---|---|
| `mod\build.bat` | built `build\survey_design.dll` |
| `mod\tests\run_tests.bat` | all passed, 0 failed (mapview 603/0, map_draw_perf 20/0, volumes 20/20) |
| `mod\tests\playtest_integration.bat` | ok, RR4 pass, RR5 pass |
| Keys: every `[[setting]]` key in `mod/mod.toml` (39) against the KEYS.md and GUIDE section 10.2 tables (name and default) | all 39 match, none missing |
| Defaults and ranges in GUIDE 10.1 against `mod.toml`, `settings_spec.h`, the clamps in `survey_design.cpp` (~3126-3152) and `turn.h` (`Make`, `MakeGrades`) | all match |
| Vehicle table (sizes) against `turn.h` presets | match |
| CHECK DESIGN thresholds (1 m, 3 m, 0.15 m, 2 m, 3 sticks, 40 per code) against `validate.h` | match |
| Map shortcuts (Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z, Esc, Delete, Tab, Backspace, Enter, Ctrl+wheel, Ctrl+Shift+click) | present in `mapview.h` |
| `python -I -m unittest discover -s tools/tests` | OK |
| Doc links, anchors, images (`python -I dev\release_gate.py --no-tests`) | ok |
| Route and TESTING ids | all 75 ids in `0.8.3-route.md` exist in `TESTING.md` |
| Guest gate | `CanEdit()` is the first line of `BendRadiusStep` / `BendBankStep` (`survey_design.cpp:2598`, `2617`); keys, radial and map buttons all reach them (`2781`, `4243`); `SaveRadii` / `SaveBank` / `SaveLocks` / `SaveStretches` return for a guest. GUIDE section 9's 6.6D marker is resolved |

## Doc fixes on this branch

- GUIDE section 9: marker removed; the guest list now names loops, the radial and the map's Radius / Bank buttons, and says a guest's radius, bank, ramp and lock settings are not written.
- GUIDE "Where your files live": `site_data\` row lists all six per-save files; added `map_window.txt` and `evidence\`.
- GUIDE and CHANGELOG: "40 findings of each kind" now says each type (the cap is per finding code, `validate.h:36`).
- GUIDE settings table: `async save io` and the hitch log marked *(not yet tried in game)*. KEYS: loop keys marked not yet tried.
- CHANGELOG Unreleased: new "Under the hood" section (async save io, shared pad triangulation, map sampling budget), both untested.
- `0.8.3-route.md` Stop 8: guest radius / bank used `Num8` / `Num2` (those raise / lower); now `Ctrl+Num8` / `Ctrl+Num2`, and it points at AC-1..AC-4 instead of "no TESTING id yet / gate not merged".
- `TESTING.md`: draft release list Stop 8 names AC-1..AC-4; the AC header path `sites\` is `site_data\`; the per-save list names every file.
- Packet `gemini_app/docs-vs-code.md`: `Status: applied`, boxes ticked, README row updated.

## Code mismatches found (not changed)

1. `SaveLoops()` (`survey_design.cpp:1798`) has no `Guest()` check, unlike its siblings. A guest cannot toggle loops (`2742`), but `FollowSave`'s Save-as / first-save branch (`1927`) calls it, so a guest whose own `_loops.txt` exists (an earlier solo or host session on that PC) has it rewritten (emptied) on the guest's own save. Low. Fix: `if (Guest()) return;` as in `SaveRadii`.
2. `LoadLocks()` (`1733`) reads a guest's own `_locks.txt` if one is there (an earlier solo or host session on this PC), so "a guest's locks last only for the session" is true of writing, not of reading. Cosmetic; the docs say "not written", which is exact.
3. The key card (`KeysCard`, `survey_design.cpp:3917`) omits `select target`, `clear target`, `cycle target` and `group owners`. GUIDE 10.2 says so; no doc change needed, but a card line for the three mouse bindings would help.
4. `mod.toml` `bank runoff m` help says "1 to 500"; the code clamps 0..500 (0 = auto). Harmless.
5. CHANGELOG 0.8.2 still says "Ctrl+click two sticks" for the ramp marks (true then; Wave 1 made it Ctrl+Shift+click). Left as history.

## Release gate (`python -I dev\release_gate.py --no-tests`, 0.8.3)

6 failures (7 while the tree was dirty), 30 warnings, as expected before a release: README "Latest release" is 0.8.1; CHANGELOG heading is "GitHub main only"; `## Release 0.8.3 check` has no `Gate:` items (owner's choice); `dist\` zips missing (run `build.bat`, `package.bat`); sign-off file has 33 unticked boxes. Git only warns that the branch is not `main`. Warnings: 28 planned screenshots not taken; GUIDE also names build `5c25db8fe242` (correct: the hooks support both builds). `dev/signoff/0.8.3.md` restored with `git checkout -- dev/signoff/0.8.3.md`. The gate's own test step was skipped (the build and test results above stand in for it).

## What each release number needs

Both: the owner picks `Gate:` ids (the 0.8.3-route.md stops are candidates), ticks them in game, then `build.bat`, `package.bat`, `release.bat`. The game has not seen Waves 1-7: GUIDE and KEYS carry "not yet tried" warnings that stay until it does.

- **0.8.3** (keep the manifest): README "Latest release 0.8.1" -> 0.8.3 and the CHANGELOG heading to `## 0.8.3 (date)`. The big `## Unreleased (0.9.0 ...)` section would have to be folded under that heading, and GUIDE line 3 ("covering the upcoming 0.9.0") and the 0.9.0 wording in CHANGELOG reworded. This ships Waves 1-7 as a patch, which RELEASING.md step 1 advises against (new features: next minor).
- **0.9.0**: set `version` in `mod/mod.toml` and `kModVersion` (`survey_design.cpp:59`); README "Latest release"; GUIDE line 3; CHANGELOG: one `## 0.9.0 (date)` section from Unreleased + 0.8.3 + 0.8.2 (it becomes the Nexus text); `## Release 0.8.3 check` -> `## Release 0.9.0 check` in TESTING.md (the gate looks it up by version); the gate writes `dev/signoff/0.9.0.md` (the 0.8.3 one and `0.8.3-route.md` can stay or be renamed, then fix the links in TESTING, SCREENSHOTS and the route); `package.bat` names the zips from `mod.toml`. Nothing else in `mod\tests` or `dev\nexus*` hard-codes it (`evidence_test.cpp` passes a sample "0.8.2" string, harmless).
