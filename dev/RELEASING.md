# Releasing: GitHub `main` vs. Nexus

Nexus (mod 397) is updated only after a decent batch of changes has built up. In between, GitHub `main` is the
work in progress. Every Nexus update is a numbered release, and GitHub ships that same zip at the same time.

## Between Nexus updates

- Push to `main` freely. Players download from Nexus and from GitHub **Releases**, never from `main`.
- **Patch numbers for development builds.** The first player-visible change after a push bumps the patch number
  (0.7.0 -> 0.7.1 -> 0.7.2), in both `mod/mod.toml` and `kModVersion` in `mod/src/survey_design.cpp`. Every pushed build
  then has its own number for bug reports and exported files. Don't tag these builds: tags mean releases.
- `CHANGELOG.md` gets a section per patch, headed `## 0.7.1 (GitHub main only, not on Nexus yet)`. Add a line for
  each player-visible change as it lands.
- The README download link points to Nexus / GitHub Releases, and says `main` may hold untested changes.
- Optional, for testers: a GitHub **pre-release** of a patch build (tag e.g. `v0.7.3-beta`). GitHub doesn't mark it
  "Latest", so most visitors still get the stable version. Don't upload it to Nexus.

## Cutting a release (when Nexus gets an update)

1. Run the release gate in `dev/TESTING.md` in game, and note which features are still unconfirmed.
2. Pick the release number: the next minor (0.8.0) when the batch adds features, or keep the current patch
   number when it is only fixes. Set it in `mod.toml` and `kModVersion`. In `CHANGELOG.md`, put the patch sections
   since the last Nexus release under one `## X.Y.Z (date)` heading, which is also the Nexus changelog text.
3. Build and package (`mod\build.bat`, tests, `package.bat`), then commit and add the tag `vX.Y.Z`. Push the
   commit and the tag.
4. Make a GitHub Release from the tag with the zip(s) and the changelog section.
5. Upload the **same** zip(s) to Nexus, and paste the same changelog section into its changelog.
6. Update `dev/HANDOFF.md`. The next player-visible change bumps the patch number again (X.Y.Z+1).
