# S&D Survey for Mac

Experimental **0.12.0** (M001 through M012) for **Apple Silicon**, macOS 14 or later, native Steam Dirt Town 0.2.0 public build `8bc760ee0dcf` (Steam 27535554) and [Mac Loader 4.1.7-rc.2](https://github.com/bu5hm4nn/macos-dirt-town-loader/releases/tag/v4.1.7-rc.2). The game and loader must also support your macOS version. Single-player only. The plugin reads terrain and position. Save and Export write separate local files. The plugin never edits terrain, game stakes or vehicles. The loader maintains its own settings and log.

Upgrading from 0.7.0? Quit the game, back up your SurveyMac folder and replace the survey_mac plugin folder. This build can load old slots. Save to a fresh slot if you want to keep using the older plugin, which cannot read the new format.

## Get a verified test build

Sign in to GitHub and open the [Mac workflow runs](https://github.com/SRP1612/dirttown-survey-design/actions?query=branch%3Amac). Choose a successful run for the tested commit and download the `survey_mac-…-arm64.zip` artifact within seven days. Keep the original ZIP. Compare `shasum -a 256` on that ZIP with the SHA-256 in the run summary.

With GitHub CLI installed, use the following command in a folder containing just the downloaded ZIP to verify which workflow built it. Stop if verification fails. The attestation confirms where the package came from. Gameplay still needs testing.

```sh
gh attestation verify survey_mac-*-arm64.zip --repo SRP1612/dirttown-survey-design --source-ref refs/heads/mac --signer-workflow SRP1612/dirttown-survey-design/.github/workflows/build-macos.yml --deny-self-hosted-runners
```

For an older artifact from [run 52981380981](https://github.com/SRP1612/dirttown-survey-design/actions/runs/52981380981)
or another run before the rename, use the original source ref `refs/heads/prototype/mac-survey` for that run only.
Keep the signer workflow and repository checks in place.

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
| Ctrl+Shift+X | Clear temporary measurements and stakeout guidance. Keep project points and the design |
| Ctrl+Shift+P | Record the ground here as the next point while the survey is visible |
| Ctrl+Shift+M | Open or close the map and project tools |

Set a reference and target together on a level spot. Walk uphill. **Run** measures horizontal distance. **Rise** is the elevation change from the reference. **Grade** is rise divided by run, expressed as a percentage. It shows `--` for runs below 1 cm. **CUT** means ground above the target, **FILL** means below, and **ON GRADE** means within 3 cm. If you rise 0.5 m over 5 m, expect +10% and CUT 0.500 m. Replacing the reference leaves the target alone.

**E** is X plus the easting origin. **N** is negative Z plus the northing origin. Elevation is ground under the player or controlled machine. Player height never replaces missing ground. A missing reading suspends comparisons. Loss of position, a detected site change or a tick gap longer than five seconds clears temporary measurements. This can include pausing. Clear before changing sites because the loader has no guaranteed site-change event.

## Survey a small pad

1. **Record.** Walk the corners in order. Press Ctrl+Shift+P once at each corner. Three or four is enough. Keep the last point distinct from the first. The limit is 128. You can also use **Record here** on the map.
2. **Map.** Press Ctrl+Shift+M. The white ring is you. North is up. Select a point on the map or in the list. Drag to pan, scroll to zoom, and choose **Fit** to see everything again. Scroll the tools on the right for more controls. Close the window to return to the game.
3. **Boundary.** Points connect in recording order. Select **Close boundary** for perimeter and area. Avoid crossing edges. Reopen the line to extend it. **Remove** deletes the selected point, renumbers the list and reopens the line. **Undo** reverses one edit.
4. **Stakeout.** Choose **Point** or **Nearest line**. The dashed line leads to the destination. Close the map and walk. The HUD shows remaining horizontal distance and signed east and north offsets. Leg 1 runs from P1 to P2. Choose **Off** to see the usual grade hint again.
5. **Level design.** On **Pad**, choose **Ground here**, **Use target** or enter an elevation in the displayed units and press **Set level**. Recorded heights more than 3 cm above the design show orange for cut, below show blue for fill. A temporary HUD target takes priority. Press Ctrl+Shift+X to see the pad or road height while inside its footprint.
6. **Estimate cut / fill.** On a closed boundary, calculate a snapshot of current terrain against the level plane. On a flat 12 m² pad with the design 0.5 m below grade, expect about 6 m³ cut and zero fill. In feet mode volumes use cubic yards. Recalculate after terrain changes. The estimate uses up to 4,096 area-weighted readings across the boundary, including small differences within the display tolerance. It may miss narrow features. Missing heights suppress the result. No side slopes, compaction, material factors or terrain edits are included.

## Edit points and design a slope

Select a point and choose **Edit**. Change its name, east, north or elevation, or choose **Use my position**. **Apply point** commits the edit. **Reset** discards the draft. Apply before selecting another point. Coordinates use the displayed units and configured origins. **Rename** sets the feature name shared with Windows. **Undo** reverses one applied change.

On **Pad**, enter the design elevation at P1. Enter signed **East rise %** and **North rise %**, then **Apply slopes**. Positive values rise east or north. Alternatively select an outlet other than P1, enter a positive **Fall %** and choose **Drain toward selected**. A 2% fall over 10 m lowers the design at the outlet by 0.2 m. This creates one plane, without simulating water flow. Moving or replacing P1 moves the anchor. Reapply drainage if you change the outlet. Recalculate cut and fill after a change.

## Scan terrain and design a road

- **Terrain** → **Scan terrain** samples a 33 by 33 grid across your points with a margin, or a 32 m square around you with no points. The maximum survey span is 500 m per axis. Blue shows lower ground and gold higher ground. Adjust **Interval** or toggle shading. Steep terrain may increase the actual interval. Missing readings leave gaps. This is a snapshot. Rescan after moving the survey or changing terrain.
- **Road** → **Create road** requires an open chain of at least two points. Remove any plane on **Pad** and reopen the boundary on **Points** first. Enter full width in the displayed units (0.01 to 25 m). Each straight leg interpolates its endpoint elevations and is level across its width. Edit the point elevations to change the grade. Station measures distance along the centreline from P1. Positive offset is to the right facing the next point. Tight turns may show square ends. The road does not include curves, banking or road volumes.

## Exchange one feature with Windows

Use the same map. Save your current project before importing. The selected slot supplies the filename in `~/Library/Application Support/SurveyMac/`. The exchange file and the local slot are separate.

1. **Try the example.** Copy the ZIP's `examples/survey-9.sdpoints` into that folder if the filename is free. Create the folder if needed. Select slot 9 and choose **Import .sdpoints** → **Confirm**. On **Road** look for a 6 m wide, 35 m long alignment with a 5% first leg. The sample coordinates are illustrative. It never modifies the game site.
2. **Windows to Mac.** In Windows S&D points mode, use **File → Export** on a copy containing a single simple feature. Copy the exported file from the share folder to an unused `survey-N.sdpoints` name on the Mac, where N is 1 through 9. Import it as above. Use **Save** to keep a Mac slot.
3. **Mac to Windows.** Choose a slot with no existing exchange file, then **Export** → **Confirm**. Copy the new `survey-N.sdpoints` to the Windows S&D import folder. In S&D points mode choose **Edit → File → Import → Add** on the same map. The exporter never replaces an existing exchange file.

Supported files contain a single simple line, constant-width centred road or perimeter-only pad, up to 128 points and 64 KiB. Feature names travel with the geometry. Point labels stay local. Closed designed pads export evaluated design heights at the vertices. Other features export point elevations. Imported pads retain their heights as boundary points, without editable plane parameters. Windows roads without explicit widths load as lines. Split complex projects first. Curves, banking, tapers, junctions, ramps, locks, interior points and custom styles are outside this prototype.

## Save a Mac project

Choose a slot from 1 to 9 and press **Save**. Confirm before replacing an existing slot. **New**, **Import** and **Load** discard unsaved edits after confirmation. There is no autosave. The project stores ordered points, labels, feature name, boundary, design elevation and grades or road width. Guidance, terrain scans, estimates and temporary measurements are session-only.

Files live in `~/Library/Application Support/SurveyMac/` as `survey-1.txt` through `survey-9.txt`. Finder's Go to Folder opens that path. Each replaced file has one `.bak` backup. With the game closed, copy the folder to a safe place before restoring a backup under the corresponding `.txt` name. Use another slot if a file is damaged or busy. These files are independent of game saves and Windows projects.

The loader cannot identify every site change. After a long pause, position loss or detected site switch the previous project may be held. Choose **Resume on this site** only on the original site. Otherwise save it if needed and choose **New**. Check that a loaded project belongs to the current site before sampling.

## Settings and troubleshooting

The loader creates `mod_configs/survey_mac.ini`. Rebind shortcuts there. For an absolute target change `target elevation m = here` to e.g. `target elevation m = 29.5`, allow the loader to refresh, then press Ctrl+Shift+G. Use metres even with feet displayed. Use a decimal point. Invalid input keeps the old target. The initial `readout units` setting accepts `metric` or `standard`. The two origin offsets default to zero metres. Restart after changing origins or initial units.

Check `mods/modloader.log` for `survey_mac`, the game ID, Fleet Surface availability and terrain status. Reference and target actions log raw X, Z and ground in metres. With no Fleet surface the card shows coordinates only. Never use this preview for multiplayer, native editing or machine guidance.

To remove, quit the game, restore your previous Steam launch options and remove only the prototype folder. Its INI can remain for next time.

## Build and verify

From the S&D repository root on Apple Silicon with Xcode Command Line Tools and Python 3.11+, run `python3 -I mod/macos/build.py`. The build fetches a checksum-pinned SDK, runs simulated host tests, compiles the native library, verifies its signature and loads it into a test process. It writes a ZIP under `dist/macos`.

Maintain the prototype on `mac`. When updating S&D, review changes on `main` to shared headers, units, grade rules and game compatibility. Bring applicable fixes to the Mac branch and extend the simulated host tests for changed behavior. Review platform-specific changes separately. Pushing Mac files, shared headers, the license or this workflow to the Mac branch triggers a native build. A push to `main` alone does not update this branch. Check the run, verify the artifact and repeat the affected [solo checks](CHECKLIST.md) before claiming gameplay support.

On Windows run `python -I mod/macos/build.py --host-only` in an x64 MSVC developer prompt with Python 3.11+. The optional Zig cross-build is experimental. Both platforms accept `--sdk-zip PATH` for the original v4.1.7-rc.2 SDK ZIP. Only the native build runs Apple's signing verification and loads the dylib. Neither test exercises the actual game.
