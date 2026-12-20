# Survey and Design: Civil 3D tools (optional)

Use **Ctrl+E** in Dirt Town to export a design or survey. Export and Import are disabled in S&D points. Close the map and press **Ctrl+F6** to return to Game stakes. The share file excludes your independent project. To share a site with another player, send the `.dtdesign` from `share\`. They can preview it under **File > Import**. For manual junctions, use a version that understands road paths. Send any custom road widths separately so the recipient can set them in **Properties**.

## Choose a tool

- **Check a design before planting** with `dt_preflight.py`. It reads LandXML, PNEZD, CSV and `.dtdesign` without editing the design or save. Start here if a file came from someone else.
- **Survey current ground** with `dt_survey.py` while the game is running. It uses the Mod Loader's `mods\kit_cmd.txt` to sample the map, a rectangle, your surroundings or points in a CSV. Outputs include LandXML, Esri ASCII DEM, PNEZD CSV and a preview PNG.
- **Read or edit a save directly** with `dt_sticks.py`. Close the game and work on a copy. It lists, exports and imports sticks and backs up the save to `backups\` before writing. Direct writes still need retesting on build `8bc760ee0dcf`. For live placement from Civil 3D, see section 11 of the player guide in the main ZIP.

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
spacing and normally refuses excess capacity. The import folder lists `.dtdesign` and
`.sticks.csv`; LandXML/PNEZD use the in-game design-file workflow. A headered easting/northing
CSV is interpreted differently in game. The sample designs in `tools/samples` have expected
exit codes: good 0, too_many 2, too_close 1, curve 1.
