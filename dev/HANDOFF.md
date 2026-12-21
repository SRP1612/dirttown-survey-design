# Handoff: Survey and Design (Dirt Town ↔ Civil 3D)

Read this first if you are a new agent picking the project up. Also read [ROADMAP.md](ROADMAP.md) and the top-level `README.md` (tool usage). Follow [the release process](RELEASING.md) for candidate tests, distribution and Discord. Keep this file to the current state: move superseded entries to [the handoff history](archive/HANDOFF_HISTORY.md).

## 2026-12-21 | Complete installed from `309dccd`

**Next step is an in-game check on a copy of a save.** The five review fixes are on `origin/main`. The installed Complete `version.dll` matches the tested build (SHA-256 `d11e7cfe71053f7b4b5e384af7ab38d205ac0a8eb229ef336b654e1ce67e371c`). No public release or version bump.

- The previous DLL (`4259d66`) is in `backups\complete-version-20261221-092159.dll`. The verified backup of 32 save and configuration files is in `%LOCALAPPDATA%\SurveyDesignBackups\before-complete-20261221-092159\`.
- Passed `run_tests.bat` (12,553 map checks and 23 map performance checks), `playtest_integration.bat`, plugin and standalone builds with `standalone_smoke.bat`, and the Complete build with `complete_smoke.bat`.
- F8 dumps are in `%APPDATA%\Dirt Town\<account>\dumps\`. Bandicam recordings are in `E:\S&D\VideoDumps\`. The Dec 21 clips at 06:01 (pad) and 06:35-06:36 (labels) predate these fixes.

### In-game checks still pending

1. Draw a 20 m square pad and place a point in the centre. Switch to the convex hull, save, reload and switch back. The pad should still cover 400 m². Look for a diamond at the centre and circles on the boundary in both the map and world views.
2. In Game stakes > File > Import, preview two roads with coincident points at different heights. A height difference over 1 mm should block planting without replacing stakes. Check that a valid conversion shows warnings before confirmation and that Undo restores the original stakes.
3. Try unequal bend radii on the longest leg of a loop. Check that the fitted radii agree with the edit limits and that stepping down moves one step.
4. Try **To road** just outside a sharp internal corner, within the road width. It should snap to the corner height and still reject points past open road ends.
5. In a crowded road view, bring another label into range, then hold still. Equal-priority labels should keep their positions. Selecting a point should still give it priority.

### Project workflow

Push backups directly to `origin/main` without a PR. Only `release.bat publish` moves the website's `site` branch. Keep Nexus publication in the full release cycle and leave the next version (`1.0.0.2`) for that cycle. Do not direct players to GitHub for updates. Carry forward issue #58.

## 2026-12-20 | 1.0.0.0 release handoff

Start with the [post-release checklist](POST_RELEASE_1.0.md). The owner deferred remaining checks to prioritize player reports. See [release evidence and hashes](signoff/1.0.0.0.md) and [fixes awaiting retest](releases/1.0.0.0.toml). Check [GitHub](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.0.0.0) and [Nexus](https://www.nexusmods.com/dirttown/mods/397?tab=files) before retrying publication. Discord delivery requires separate approval.

## 2026-12-16 | 0.9.3.1 GitHub release

Four-part patch for on-foot editing and map controls. The owner waived the remaining [packaged checks](TESTING.md) and [reviews](signoff/0.9.3.1.md) for this release. The guide and Nexus gallery use the open menu and highlighted Delete captures. Nexus will be updated manually.

## 2026-12-16 | 0.9.3 GitHub release

The 0.9.2 packaged checks passed. Flower Hill 3 reloaded with 28 sticks and saved again on clean exit. Preserve the fixture and test on a copy. See [the checklist](TESTING.md) for deferred banking and grade checks. Nexus remains manual.

## 2026-12-16 | 0.9.2 GitHub release

The three work streams were integrated directly on main after the separate checkouts failed to start.
The supported game is Dirt Town 0.2.0 build `25c710534b58`. Keep Nexus publication with the owner.
The active Flower Hill run used 0.9.1. No patched DLL was installed into the running game.

- See [the solo evidence](signoff/2026-12-16-solo.md) for numbered captures and [the checklist](TESTING.md) for remaining coverage.
- Run PK-1 through PK-3 on a fresh launch with the packaged DLL. Retest the quantities shortcut and bank keys on a physical keyboard. Compare file I/O with async saves on and off without concurrent builds.
- Carry forward map settings and selection gestures, save and restart cases, driving, on-foot and multiplayer reports. The [release record](signoff/0.9.2.md) separates deferred reviews from completed work.
- Use `release.bat --github-only` to skip Nexus for a GitHub-only release. Update the Nexus page and review its gallery separately before the manual upload.
