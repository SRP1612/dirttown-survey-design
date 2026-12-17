# Releasing: GitHub `main` vs. Nexus

Nexus (mod 397) is updated only after a decent batch of changes has built up. In between, GitHub `main` is the
work in progress. Each new Nexus mod build gets a numbered release, and GitHub ships that same zip at the same time.

## Documentation and screenshot updates

When only documentation, screenshots or both change, keep the current version. No new changelog section,
build, packaging, playtest, full release gate, sign-off or release tag is required.

Review the changed content for accuracy, check affected links and preview changed pages or images with
their captions. Keep the image entries in `dev/release_gate.toml` current for `docs/images`.

If the update also changes the mod or tools, follow the normal rules below for those changes.

## Between Nexus updates

- Push to `main` freely. Players download from Nexus and from GitHub **Releases**, never from `main`.
- **Patch numbers for development builds.** The first player-visible mod change after a push bumps the patch number
  (0.7.0 -> 0.7.1 -> 0.7.2), in both `mod/mod.toml` and `kModVersion` in `mod/src/survey_design.cpp`. Every pushed build
  then has its own number for bug reports and exported files. Don't tag these builds: tags mean releases.
- `CHANGELOG.md` gets a section per patch, headed `## 0.7.1 (GitHub main only, not on Nexus yet)`. Add a line for
  each player-visible change as it lands.
- The README download link points to Nexus / GitHub Releases, and says `main` may hold untested changes.
- Optional, for testers: a GitHub **pre-release** of a patch build (tag e.g. `v0.7.3-beta`). GitHub doesn't mark it
  "Latest", so most visitors still get the stable version. Don't upload it to Nexus.

## Cutting a release (when Nexus gets a new build)

1. A small follow-up can use a fourth numeric component, e.g. 0.9.3.1 after 0.9.3. Use the full number in the tag, sign-off and test heading. Pick the release number: the next minor (0.8.0) when the batch adds features, or keep the current patch
   number when it is only fixes. Set it in `mod.toml` and `kModVersion` (and the README / GUIDE version lines). In
   `CHANGELOG.md`, put the patch sections since the last Nexus release under one `## X.Y.Z (date)` heading, which
   is also the Nexus changelog text.
2. Run `python -I dev\release_gate.py --no-dist --no-tests` early: it lists docs, keys, settings and pictures that
   are out of step, and writes `dev/signoff/X.Y.Z.md`, the read-through checklist (docs, Nexus page, pictures that
   may show an old UI). Fix what it finds; re-take pictures or tick them as still right.
3. Build and package (`mod\build.bat`, `package.bat`). Add `## Release X.Y.Z check` to `dev/TESTING.md` and run it
   in game on the packaged zip. **You choose what gates:** only the items in that section, plus any ids on a
   `Gate:` line in it (e.g. `Gate: G2, G7, CI1`), must pass. Each is ticked `[x]`, or waived by you as
   `- [-] R3. ... waived: <why>`; waivers are copied into the sign-off. Everything else in TESTING.md never blocks.
4. **Release only with `release.bat`.** It runs the full gate (unit tests, zips, docs, pictures, sign-off, your
   test items) and stops unless it says READY; then it tags `vX.Y.Z`, pushes main and the tag, and makes the GitHub
   Release with both zips and the CHANGELOG section (`gh` CLI; without it, it prints the website steps). Commit
   `dev/signoff/X.Y.Z.md` before running it. It turns on the repo's hooks (`dev/hooks`): any push of a `v*` tag,
   even one made by hand, runs the gate again and is refused if it fails (`git push --no-verify` overrides; don't).
   Pictures and their features: `dev/release_gate.toml` (every image in `docs/images` needs an entry).
   For a GitHub-only release, use `release.bat --github-only` to skip all Nexus requests.
   When the owner defers a review, change its sign-off box to `[-]` and append `waived: <reason>` on the same line.
   This applies only to that release. Deferred pictures remain eligible for review next time.
5. **Nexus:** at the end, `release.bat` shows what will change on Nexus (dry run) and asks; on yes it uploads the
   **same** zips as new versions of the two Nexus files (the old ones go to Archived), sets the mod version, adds
   the CHANGELOG section as the Nexus changelog, and replaces the page text with `dev/nexus/description.bbcode`.
   That is `python -I dev\nexus.py publish` (run it again if it stops: finished steps are skipped). Edit the page
   text in the repo, not on the website; `nexus.py diff` shows how the live page differs. Main image, header and
   gallery stay manual (the API can't set pictures). Settings: `dev/nexus.toml`.
   **API key, once per PC:** nexusmods.com > Settings > API keys; put it in `%USERPROFILE%\.nexusmods_api_key`
   (or the `NEXUSMODS_API_KEY` variable), never in the repo. Then `python -I dev\nexus.py files` should list the
   two files.
6. Update `dev/HANDOFF.md`. The next player-visible change bumps the patch number again (X.Y.Z+1).
