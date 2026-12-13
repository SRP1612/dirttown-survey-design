# Survey and Design (Dirt Town ↔ Civil 3D)

Two command-line tools in `tools\`. Python 3, no extra packages.

## 1. Survey the existing ground → Civil 3D

Start Dirt Town with the Mod Loader, load the site, **stay in the site and unpaused**, then in a terminal:

```
python dt_survey.py area 0 0 200 200 --spacing 2 --out flower_hill_eg      # a rectangle, game x/z
python dt_survey.py here --radius 60 --spacing 1 --out pad_area           # a square around you
python dt_survey.py shots my_points.csv --out spot_shots                   # spot shots (x,z or easting,northing)
python dt_survey.py map --dry                                             # whole-map check: size, corners, time
python dt_survey.py map --spacing 1 --batch 10000                         # the whole loaded map, any site
```

`map` reads the loaded site's rectangle from the game's own log (line `site rect: ... W by H cells from (X0, Z0)`,
0.25 m cells), so stock and custom maps both work. Flower Hill is 128 x 264 m (34k points at 1 m), Valley 680 x 928 m
(158k at 2 m, 631k at 1 m). `--batch` raises the points per half-second (default 2000); bigger is faster but
the game hitches longer each time.

Each run gets its own folder, `survey_design\surveys\<site>_<kind>_<date-time>\` (from wherever you run it;
`--out NAME` picks the folder name, `--dir` the parent), with `run_info.txt` (command, site, grid, origin) and
`NAME.csv` (PNEZD), `NAME.xml` (LandXML TIN surface `EG_NAME`), `NAME.game.csv`, and for grids
`NAME.asc` (Esri ASCII DEM: Civil 3D *Create Surface from DEM*, quicker on big maps) and `NAME.png` (shaded preview, north up).
About 2000 points per 0.5 s game tick. The game may hitch for a moment per batch.

In Civil 3D: **Insert → LandXML** for the surface, or **Points → Point Creation Tools → Import Points** (PNEZD comma delimited) for points.

## 2. Design in Civil 3D → grade sticks in the game

Easiest: draw **feature lines** in a site, name each one with a colour and road/pad (`GREEN PAD`, `BLACK ROAD`),
then **Output → Export to LandXML** with those feature lines ticked, and import the `.xml`:

```
python dt_sticks.py import "$env:APPDATA\Dirt Town\<account>\saves\flower_hill.5.save" ..\designs\pad.xml "$env:APPDATA\Dirt Town\<account>\saves\flower_hill.6.save"
```

Every vertex becomes a stick, in line order; arcs are split into ~5 m chords. Civil 3D's PNEZD point export also
works (description `GREEN PAD`), as does a CSV with a header (below).

Export stake points (feature line vertices, pad corners, centreline stations) to a CSV:

```
colour,mode,easting,northing,elevation
green,pad,1100,875,8.00
black,road,1080,850,7.60
```

Then, **with the game closed or on the main menu**:

```
python dt_sticks.py import "%APPDATA%\Dirt Town\<id>\saves\site.save" design.csv site_design.save
```

Load `site_design` in the game. Elevations snap to the game's 0.02 m grid. Each colour in the CSV replaces that colour's sticks. `--keep` adds to them instead. Rows stay in order: a road is a chain, and a pad goes around its edge with at least 3 sticks. Keep a copy of the original save.

## Coordinates

Game +X = east, −Z = north: `easting = x + E0`, `northing = −z + N0`, `elevation = y`.
To keep Civil 3D numbers positive, pass the same `--origin E0 N0` (e.g. `--origin 10000 10000`) to both tools.

## Status

- Stick import: verified in game 2026-12-12.
- Ground survey: first real run 2026-12-12 (`here`, seated in a machine, 441 points, no gaps). Civil 3D LandXML import confirmed (info event "Not all faces have neighbors" is harmless). `map` verified in game 2026-12-13 on Flower Hill and Valley (Valley 1 m, ~630k points, loaded in Civil 3D).

## In-game mod

`mod\` holds the code mod (HUD, spot shots, area surveys): `mod\build.bat install` builds it with Visual Studio
2022 and copies it into the game's `mods\survey_design\`. See `HANDOFF.md` for its status and `PLAN.md` for the roadmap.

## Credits

Built on the [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) by veilednet (MIT licence).
`mod\src\dt_game.h` reuses its ground-height and camera lookups for the game builds it supports.

## Licence

MIT, see `LICENSE`. `mod\src\dt_game.h` includes work from the Dirt Town Mod Loader, MIT, Copyright (c) 2026 veilednet.
