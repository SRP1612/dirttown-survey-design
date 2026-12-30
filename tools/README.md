# Survey and Design: Civil 3D tools (optional)

Press **Ctrl+E** in Dirt Town to export the active layout. Open **File > Files** on the map for the output folder. CAD files go in `civil3d\`. Choose the file in `share\` that matches the layout you want to send.

- **Game stakes** exports a `.dtdesign`. Send custom road widths separately. The recipient can preview the design under **Edit > File > Import** before planting wooden stakes.
- **S&D points** exports a solo `.sdpoints` project including widths and joins. On the same map in S&D points, **Edit > File > Import > Add** appends elements to the current project. Use the mod for this format. The Python tools work with the formats listed below.

**Which file should I send?** Use the same mod version for an editable project. Uneven widths, crowns, crossfall overrides, Rough grading, drawn outlines, interior points and custom colours can require a newer project format. Keep a copy before upgrading. For an experimental read-only co-op view, the host uses **File > Export design**. Guests open the `.sdsync` with **File > Open snapshot** on the same site and compare the revision. Send a new snapshot after edits. The CAD scripts do not read snapshots.

**Experimental Steam co-op in 1.5.0.0.** With the same build on both PCs, use Game stakes and check **Ctrl+M > File > Auto sync**. Compare **MATCH** and the revision. For original cut and fill, wait for the same **Original HOST** code in Quantities. Opening or exporting a manual snapshot pauses automatic sync on that PC.

**Ctrl+F6** switches layouts in solo play without copying points. **Ctrl+Insert** previews the newest compatible file in `import\`. Check the source and any replacements before pressing again within 10 seconds to confirm.

## Choose a tool

- **Check a design before planting** with `dt_preflight.py`. It reads LandXML, PNEZD, CSV and `.dtdesign` without editing the design or save. Start here if a file came from someone else.
- **Survey current ground** with `dt_survey.py` while the game is running. It requires a loader with the kit command interface, unavailable in Standalone. It uses the loader's `mods\kit_cmd.txt` to sample the map, a rectangle, your surroundings or points in a CSV. Outputs include LandXML, Esri ASCII DEM, PNEZD CSV and a preview PNG.
- **Read or edit a save directly** with `dt_sticks.py`. Close the game and work on a copy. It lists, exports and imports sticks and backs up the save to `backups\` before writing. Direct writes still need retesting on build `8bc760ee0dcf`. For live placement, see [Bringing a Civil 3D design back into Dirt Town](https://srp1612.github.io/dirttown-survey-design/GUIDE.html#bringing-a-civil-3d-design-back-into-dirt-town).

## Get started

Download the optional `survey_design-tools-<version>.zip` from the Nexus Files tab or use the `tools` folder from https://github.com/SRP1612/dirttown-survey-design. Extract it anywhere convenient. Use Python 3.8 or newer with the standard library. Run commands from the folder containing `tools\`. For help, try `python tools\dt_survey.py -h`.

## Preflight a design

Run `python -I tools\dt_preflight.py design.xml --origin 500000 4000000` before importing.
It reads LandXML, PNEZD, the CSV forms accepted by `dt_sticks.py`, and in-game `.dtdesign`
share files. It writes nothing unless `--report report.json` or `--report report.md` is supplied.
Exit codes: 0 clean, 1 warnings, 2 errors. Bounds use game x/z/elevation in metres; pass the
same origin used for import. `--extent xmin zmin xmax zmax` checks a known site extent.
`--save copy.save` reads existing sticks without changing the save; add `--keep` to assess
Python's keep option. The save's map extent is not decoded, so supply `--extent` separately.
Long spans over 100 m are advisory. Curves are approximated; check the resulting geometry.
In-game planting may skip sticks under 0.5 m apart or past 256 per colour; Python warns on
spacing and normally refuses excess capacity. Game stakes lists `.dtdesign` and
`.sticks.csv` in the import folder. LandXML/PNEZD use the in-game design-file workflow. A headered easting/northing
CSV is interpreted differently in game. The sample designs in `tools/samples` have expected
exit codes: good 0, too_many 2, too_close 1, curve 1.
