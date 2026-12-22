# Handoff: Survey and Design (Dirt Town ↔ Civil 3D)

Read this first if you are a new agent picking the project up. Also read [ROADMAP.md](ROADMAP.md) and the top-level `README.md` (tool usage). Follow [the release process](RELEASING.md) for candidate tests, distribution and Discord. Keep this file to the current state: move superseded entries to [the handoff history](archive/HANDOFF_HISTORY.md).

## 2026-12-21 | 1.1.0.0 feature freeze

The owner chose a minor release for GitHub and Nexus. Stabilization, documentation,
media and testing only. Follow the [release checklist](RELEASE_1.1.md) and
[acceptance cases](TESTING.md#release-1100-check). Publication and volunteer access remain pending.
The dated changelog marks scope freeze. Confirm the publication date before tagging.

**B007 Complete installed and tested.** B005 and B006 are superseded. The owner chose to defer the three [bake findings](releases/1.1.0.0.toml) to 1.1.0.1. Complete B007-9062d728-ffc8fd074f48 stays installed with local debug recording. Use the verified B006 rollback and 273 backed-up files under `%LOCALAPPDATA%\SurveyDesign\Backups\before-B007-Complete-20261222-002835-023`. The folder contains install.json and backup-hashes.csv.

The public candidate is separate. Runtime sources match B007. The DLLs identify e97593d. Use the [current checksums](../dist/release-1.1.0.0/SHA256SUMS) and [gate report](../dist/release-1.1.0.0/release-report.md). On 22 December all four [Nexus 1.0.0.1 downloads](../dist/release-1.1.0.0/nexus-baseline.md) matched the recorded hashes. The verified baseline is now 1.0.0.1. The [dry run](../dist/release-1.1.0.0/nexus-dry-run.txt) targets all four existing files and leaves staging3 separate.

The owner waived live multiplayer verification for 1.1.0.0. Record player feedback separately.
Keep co-op experimental. On 22 December the owner also waived the remaining 20 gameplay cases and corresponding live reviews for 1.1.0.0 after B007. The remaining documentation and media reviews are complete. Use the 106-page guide set recorded in [sign-off](signoff/1.1.0.0.md). Replace the older Nexus gallery, main image and header during the [media changeover](nexus/B004-highlights-draft.md#media-changeover). No volunteer access or publication was authorized.

## 2026-12-21 | B001 Complete installed for owner testing (historical)

At installation, Ctrl+End was expected to show `BETA B001`. Debug recording is enabled with Alt+End for bookmarks. The game was left for the owner to launch. Keep B001 local pending [owner approval for volunteers](RELEASING.md#private-volunteer-betas). No public release or version bump.

- Installed the archived Complete `version.dll` for `B001-a5d7fa59-2d8bf42235e1`. The installed SHA-256 matches the manifest (`cbab78256dad03071de421f841f95ec0f673db4f42ec46b1cff14b23f543cf38`). This snapshot includes uncommitted work. Use the numbered archive to reproduce it.
- The previous DLL (`9888e9efc96f`), saves, settings and survey data are backed up under `%LOCALAPPDATA%\SurveyDesignBackups\before-B001-Complete-20261221-172219-336\`. See `INSTALL.txt` for rollback and `restore.csv` for the 189 verified files.
- B001 passed the offline checks including 12,660 map checks, 23 performance checks, three edition smoke tests and `release.bat beta --verify B001`. In-game verification of the F8 support excerpt and a two-PC Design Sync session remain open.
- F8 dumps are in `%APPDATA%\Dirt Town\<account>\dumps\`. Bandicam recordings are in `E:\S&D\VideoDumps\`. The Dec 21 clips at 06:01 (pad) and 06:35-06:36 (labels) predate these fixes.

### In-game checks still pending

1. Draw a 20 m square pad and place a point in the centre. Switch to the convex hull, save, reload and switch back. The pad should still cover 400 m². Look for a diamond at the centre and circles on the boundary in both the map and world views.
2. In Game stakes > File > Import, preview two roads with coincident points at different heights. A height difference over 1 mm should block planting without replacing stakes. Check that a valid conversion shows warnings before confirmation and that Undo restores the original stakes.
3. Try unequal bend radii on the longest leg of a loop. Check that the fitted radii agree with the edit limits and that stepping down moves one step.
4. Try **To road** just outside a sharp internal corner, within the road width. It should snap to the corner height and still reject points past open road ends.
5. In a crowded road view, bring another label into range, then hold still. Equal-priority labels should keep their positions. Selecting a point should still give it priority.

### Project workflow

Push backups directly to `origin/main` without a PR. Only `release.bat publish` moves the website's `site` branch. Keep Nexus publication in the full release cycle and keep the approved candidate at `1.1.0.0`. Do not direct players to GitHub for updates. Carry forward issue #58.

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
