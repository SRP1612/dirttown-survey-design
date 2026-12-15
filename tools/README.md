# Survey and Design: Civil 3D tools (optional)

Three command-line helpers for the Civil 3D workflow. Most players do not need them: the mod itself exports surveys and
designs (Ctrl+E) and plants a Civil 3D design in game (`stakeout from = design`, Ctrl+E, then Ctrl+J). See section 11
of the guide (`docs/GUIDE.md`).

- `dt_survey.py`: surveys the current ground of a running game (whole map, an area, around you, or spot shots from a
  CSV) through the Mod Loader's `mods\kit_cmd.txt`, and writes LandXML, Esri ASCII DEM, PNEZD CSV and a preview PNG.
- `dt_sticks.py`: lists, exports and imports grade sticks in a `.save` file (LandXML feature lines, PNEZD or CSV).
  It backs up the save to `backups\` first. Writing saves has not been re-tested on game build `25c710534b58` yet:
  keep your own copy of the save too.
- `dt_preflight.py`: checks a design (LandXML, PNEZD, CSV or `.dtdesign`) before you import it, without changing it or
  the save. See "Preflight a design" below.

Needs Python 3.8 or newer (standard library only, no `pip install`). Keep this folder anywhere, not in the game
folder, and run the commands from the folder that holds `tools\`, for example `python tools\dt_survey.py -h`.

Where to get them: the `tools` folder of https://github.com/SRP1612/dirttown-survey-design, or the optional
`survey_design-tools-<version>.zip` on the mod's Nexus Files tab.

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
