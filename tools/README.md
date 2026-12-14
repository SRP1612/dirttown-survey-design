# Survey and Design: Civil 3D tools (optional)

Two command-line helpers for the Civil 3D workflow. Most players do not need them: the mod itself exports surveys and
designs (Ctrl+E) and plants a Civil 3D design in game (`stakeout from = design`, Ctrl+E, then Ctrl+J). See section 11
of the guide (`docs/GUIDE.md`).

- `dt_survey.py`: surveys the current ground of a running game (whole map, an area, around you, or spot shots from a
  CSV) through the Mod Loader's `mods\kit_cmd.txt`, and writes LandXML, Esri ASCII DEM, PNEZD CSV and a preview PNG.
- `dt_sticks.py`: lists, exports and imports grade sticks in a `.save` file (LandXML feature lines, PNEZD or CSV).
  It backs up the save to `backups\` first. Writing saves has not been re-tested on game build `25c710534b58` yet:
  keep your own copy of the save too.

Needs Python 3.8 or newer (standard library only, no `pip install`). Keep this folder anywhere, not in the game
folder, and run the commands from the folder that holds `tools\`, for example `python tools\dt_survey.py -h`.

Where to get them: the `tools` folder of https://github.com/SRP1612/dirttown-survey-design, or the optional
`survey_design-tools-<version>.zip` on the mod's Nexus Files tab.
