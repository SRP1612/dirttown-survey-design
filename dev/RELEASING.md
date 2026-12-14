# Releasing: GitHub `main` vs. Nexus

Nexus (mod 397) is updated only after a decent batch of changes has built up. In between, GitHub `main` is the
work in progress. Every Nexus update is a numbered release, and GitHub ships that same zip at the same time.

## Between Nexus updates

- Push to `main` freely. Players download from Nexus and from GitHub **Releases**, never from `main`.
- `CHANGELOG.md` keeps an `## Unreleased` section at the top. Add a line for each player-visible change as it
  lands, so the release notes are already written at release time.
- `mod/mod.toml` carries a dev version (e.g. `0.8.0-dev`), so a bug report from a build of `main` doesn't look
  like a release. Only clean numbers ship.
- The README download link points to Nexus / GitHub Releases. It also says `main` may hold untested changes.
- Optional, for testers: a GitHub **pre-release** (e.g. `v0.8.0-beta.1`). GitHub doesn't mark it "Latest", so
  most visitors still get the stable version. Don't upload it to Nexus.

## Cutting a release (when Nexus gets an update)

1. Run the release gate in `dev/TESTING.md` in game, and note which features are still unconfirmed.
2. In `CHANGELOG.md`, rename `## Unreleased` to `## X.Y.Z (date)`. Set `version = "X.Y.Z"` in `mod/mod.toml`.
3. Build and package (`mod\build.bat`, tests, `package.bat`), then commit and add the tag `vX.Y.Z`. Push the
   commit and the tag.
4. Make a GitHub Release from the tag with the zip(s) and the changelog section.
5. Upload the **same** zip(s) to Nexus, and paste the same changelog section into its changelog.
6. Afterwards, add a new empty `## Unreleased` section, bump `mod.toml` to the next `-dev` version, and update
   `dev/HANDOFF.md`.
