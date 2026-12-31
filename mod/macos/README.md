# S&D Survey for Mac

Experimental M001 and M002 plugin for **Apple Silicon**, macOS 14 or later, native Steam Dirt Town 0.2.0 public build `8bc760ee0dcf` (Steam 27535554) and [Mac Loader 4.1.7-rc.2](https://github.com/bu5hm4nn/macos-dirt-town-loader/releases/tag/v4.1.7-rc.2). The game and loader must also support your macOS version. Single-player only. The plugin reads terrain and position. It never edits the site, game stakes, vehicles or S&D projects. The loader maintains its own settings and log.

## Get a verified test build

Sign in to GitHub and open the [Mac workflow runs](https://github.com/SRP1612/dirttown-survey-design/actions?query=branch%3Aprototype%2Fmac-survey). Choose a successful run for the tested commit and download the `survey_mac-…-arm64.zip` artifact within seven days. Keep the original ZIP. Compare `shasum -a 256` on that ZIP with the SHA-256 in the run summary.

With GitHub CLI installed, use the following command in a folder containing just the downloaded ZIP to verify which workflow built it. Stop if verification fails. The attestation confirms where the package came from. Gameplay still needs testing.

```sh
gh attestation verify survey_mac-*-arm64.zip --repo SRP1612/dirttown-survey-design --source-ref refs/heads/prototype/mac-survey --signer-workflow SRP1612/dirttown-survey-design/.github/workflows/build-macos.yml --deny-self-hosted-runners
```

## Try the survey

1. Quit Dirt Town, back up your saves and keep your existing Steam launch options. Set up the [Mac loader runtime](https://github.com/bu5hm4nn/macos-dirt-town-loader/blob/v4.1.7-rc.2/docs/RELEASE.md) first.
2. Unzip the survey package. Check `BUILD.txt` for the test status. In the extracted folder run `shasum -a 256 -c SHA256SUMS` and `codesign --verify --strict mods/survey_mac/survey_mac.dylib`. The plugin is ad hoc signed and unnotarized. If macOS blocks it, use a local source build. Keep security protections enabled.
3. Copy the entire `mods/survey_mac` folder into the runtime's `mods` directory. The manifest's `.dll` name is intentional. The loader maps it to the native `.dylib`. No Windows files are needed.
4. From the runtime folder run `bash steam-options.sh survey_mac`. Use the resulting launch line in Steam. This selects only the prototype. Include all desired plugin IDs when restoring other mods.
5. Launch a disposable solo site. Look for **S&D Survey** at the bottom of the screen. Use **Control** while playing, with the pause menu closed.

| Shortcut | Action |
|---|---|
| Ctrl+Shift+S or Ctrl+Home | Hide or restore the card |
| Ctrl+Shift+R | Set or replace the measurement start at the current ground point |
| Ctrl+Shift+G | Set the target to ground here, or apply the configured height |
| Ctrl+Shift+U | Switch between metres and feet for this session |
| Ctrl+Shift+X | Forget both measurements, even while hidden |

Set a reference and target together on a level spot. Walk uphill. **Run** measures horizontal distance. **Rise** is the elevation change from the reference. **Grade** is rise divided by run, expressed as a percentage. It shows `--` for runs below 1 cm. **CUT** means ground above the target, **FILL** means below, and **ON GRADE** means within 3 cm. If you rise 0.5 m over 5 m, expect +10% and CUT 0.500 m. Replacing the reference leaves the target alone.

**E** is X plus the easting origin. **N** is negative Z plus the northing origin. Elevation is ground under the player or controlled machine. Player height never replaces missing ground. A missing reading suspends comparisons. Loss of position, a detected site change or a tick gap longer than five seconds clears temporary measurements. This can include pausing. Clear before changing sites because the loader has no guaranteed site-change event.

## Settings and troubleshooting

The loader creates `mod_configs/survey_mac.ini`. Rebind shortcuts there. For an absolute target change `target elevation m = here` to e.g. `target elevation m = 29.5`, allow the loader to refresh, then press Ctrl+Shift+G. Use metres even with feet displayed. Use a decimal point. Invalid input keeps the old target. The initial `readout units` setting accepts `metric` or `standard`. The two origin offsets default to zero metres. Restart after changing origins or initial units.

Check `mods/modloader.log` for `survey_mac`, the game ID, Fleet Surface availability and terrain status. Reference and target actions log raw X, Z and ground in metres. With no Fleet surface the card shows coordinates only. Never use this preview for multiplayer, native editing or machine guidance.

To remove, quit the game, restore your previous Steam launch options and remove only the prototype folder. Its INI can remain for next time.

## Build and verify

From the S&D repository root on Apple Silicon with Xcode Command Line Tools and Python 3.11+, run `python3 -I mod/macos/build.py`. The build fetches a checksum-pinned SDK, runs simulated host tests, compiles the native library, verifies its signature and loads it into a test process. It writes a ZIP under `dist/macos`.

Maintain the prototype on `prototype/mac-survey`. When updating S&D, review changes on `main` to shared headers, units, grade rules and game compatibility. Bring applicable fixes to the Mac branch and extend the simulated host tests for changed behavior. Review platform-specific changes separately. Pushing Mac files, shared headers, the license or this workflow to the Mac branch triggers a native build. A push to `main` alone does not update this branch. Check the run, verify the artifact and repeat the affected [solo checks](CHECKLIST.md) before claiming gameplay support.

On Windows use an x64 MSVC developer prompt, Python 3.11+ and Zig 0.14.1 with `python -I mod/macos/build.py --zig zig`. Both modes accept `--sdk-zip PATH` for the original v4.1.7-rc.2 SDK ZIP. Windows runs the simulated tests and checks the arm64 image, entry point and embedded code page hashes. Only the native build runs Apple's signing verification and loads the dylib. Neither test exercises the actual game.
