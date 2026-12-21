# Handoff: Survey and Design (Dirt Town ↔ Civil 3D)

Read this first if you are a new agent picking the project up. Also read [ROADMAP.md](ROADMAP.md) and the top-level `README.md` (tool usage). Follow [the release process](RELEASING.md) for candidate tests, distribution and Discord. Keep this file to the current state: move superseded entries to [the handoff history](archive/HANDOFF_HISTORY.md).

## 2026-12-21 | Drawn-pad interior points and steady labels, Complete installed (`4259d66`)

Pushed `4259d66` to origin/main: Place Point more than 1 m inside a drawn-outline pad adds an interior point (pad max edge leaves those pads alone), and world labels no longer flicker (#66, new `label_place.h`). Checks: run_tests (mapview 12540/0), `build.bat both`, standalone_smoke, `build.bat complete` and complete_smoke all pass. **Installed Complete `version.dll` built from `4259d66`** (SHA-256 `a1081657eba1`, backup `backups\complete-version-20261221-065949.dll`). Not yet tried in game.

## 2026-12-21 | Local main merge, Complete installed (`ff62e8d`)

Local `main` = origin/main (#59-#62) + wider dozer shoulder allowance (one third of road width, `6aa59ba`) + Nexus copy and Dec 20 issue handoff (`2b29a64`). Pushed to origin/main via PR #64 (2026-12-21). Rule now: push straight to origin main to back up work (no PRs for our own work); website served from the `site` branch (at v1.0.0.1), moved only by release.bat publish; Nexus only through the full release cycle; next version 1.0.0.2, no bump until then; never mention GitHub as a way to get updates. Checks: `build.bat both`, standalone_smoke, `build.bat complete`, run_tests (mapview 12531/0) and complete_smoke all pass. **Installed Complete `version.dll` built from `ff62e8d`** (backup `backups\complete-version-20261221-053312.dll`). Nothing tried in game yet. Open: #58.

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
