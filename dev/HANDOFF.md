# Handoff: Survey and Design (Dirt Town ↔ Civil 3D)

Read this first if you are a new agent picking the project up. Also read [ROADMAP.md](ROADMAP.md) and the top-level `README.md` (tool usage). Follow [the release process](RELEASING.md) for candidate tests, distribution and Discord. Keep this file to the current state: move superseded entries to [the handoff history](archive/HANDOFF_HISTORY.md).

## 2026-12-22 | 1.1.0.0 published and verified

[GitHub release](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.1.0.0), [Nexus files](https://www.nexusmods.com/dirttown/mods/397?tab=files) and [Pages](https://srp1612.github.io/dirttown-survey-design/) are live. Tag `v1.1.0.0` and `site` point to `c566218`. The DLLs identify `e97593d`. Complete includes Dirt Town Mod Loader 4.1.1. The [publication checklist](RELEASE_1.1.md#publication-order) records the website and gallery checks.

Both distribution sites returned these SHA-256 values. Nexus downloads 1729, 1730, 1731 and 1732 passed ZIP integrity checks and Nexus marked each one cleared. The page still displays a scan warning. Historical 1.0.0.0 downloads 1551 and 1552 are quarantined. Leave staging3 separate.

~~~text
d6403bf6eaca848c375a99b6c87a1ad42aa9cf3ef5c08aa2518ec1082595bf97  survey_design-standalone-1.1.0.0.zip
68b8e7da330d52ff09b6036947b7eab4b942ab8745fa70a77f9304290a6d6e5b  survey_design-complete-1.1.0.0.zip
1b64618c475ad0592e982c880e6244ed0e9c993173698156e68a87c1141f37a5  survey_design-1.1.0.0.zip
11e825af5613c64e7cee1aa51ee3358e2a5f574d4f001545b393b57ffebecb82  survey_design-tools-1.1.0.0.zip
~~~

Discord delivery confirmed in the Survey & Design server via the [announcement](https://discord.com/channels/1583524194971426859/1583525717998706821/1584842093677772955), [downloads](https://discord.com/channels/1583524194971426859/1583525728383664169/1584842025034055720) and [changelog](https://discord.com/channels/1583524194971426859/1583525723103166474/1584842056969494548). Keep the evidence under `%LOCALAPPDATA%\SurveyDesign\Release\1.1.0.0\published-c566218`. Use 1.1.0.0 as the verified Nexus baseline.

**B007 Complete installed and tested.** B005 and B006 are superseded. The owner chose to defer the three [bake findings](releases/1.1.0.0.toml) to 1.1.0.1. All three are now fixed in the working tree and await a numbered beta and an owner test. Complete B007-9062d728-ffc8fd074f48 stays installed with local debug recording. Use the verified B006 rollback and 273 backed-up files under `%LOCALAPPDATA%\SurveyDesign\Backups\before-B007-Complete-20261222-002835-023`. The folder contains install.json and backup-hashes.csv.

The owner waived two multiplayer checks on 21 December and the other 20 gameplay checks after solo beta testing on 22 December. The [sign-off](signoff/1.1.0.0.md) records the exceptions. Co-op remains experimental. Collect host and guest reports on revisions, permissions and reconnects. No private beta was shared.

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
