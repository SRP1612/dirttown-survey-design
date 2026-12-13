# Survey and Design: plan (updated 2026-12-13)

## Where we are

One code mod (C++ DLL, `mod/`) plus two Python tools (`tools/`). Verified in game:

- **Survey:** `dt_survey.py` (area / here / shots / whole map, any map) -> Civil 3D (LandXML TIN, PNEZD, DEM, PNG);
  in game: spot shot (Ctrl+K) and area survey (Ctrl+L, radius 10-200 m) written straight from the DLL.
- **Design -> game:** Civil 3D feature lines -> LandXML -> grade sticks in a save (`dt_sticks.py import`), refusing
  designs over the game's 8 colours / 256 sticks (`--only`, `--force`).
- **HUD (slip):** E / N / elevation, heading compass, stakeout to any stake (distance, bearing, design, cut / fill).
- **World overlay (Ctrl+O):** every colour's design line, posts, stick numbers in game order, heights, cut / fill at
  each stick, length and slope of every leg. Read **live** from the game's memory (stack object, see HANDOFF.md).
- **Editing the game's sticks live:** raise / lower, typed height, level a colour, ramp a road, undo; the game's own
  ghost lines and contours follow at once. Numpad keys; key card on Num.

Built, waiting for the in-game test: road curve guide (dashed curve + rings every 5 m), typed height (Num5), key card (Num.).

## Direction (2026-12-13)

The goal is the **whole loop in game**: survey, design, stake, grade, check, with no outside program. Civil 3D stays
as an option (export / import both work) for people who have it and for fun, but nothing new depends on it.

## Next, easiest first

| # | What | Why | How | Size |
|---|---|---|---|---|
| 1 | ~~Export the live sticks~~ (built: Ctrl+E, LandXML + PNEZD + dt_sticks csv) | optional Civil 3D round trip | | done |
| 2 | ~~Move a stick~~ (built: Num4 here, Num6 snap to curve) **Move a stick**: "move selected stick to where I stand" and "snap selected stick to the nearest curve ring" (x, z and height) | The game has no drag-move; with snap, rough placement + one key = a stick exactly on the curve | write x, z into the live record (as heights now); check the game's ghost lines follow | small |
| 3 | **Link order test** (experiment first): does the game chain a road by the array order or by nearest neighbour? | Players' top complaint: switchbacks cross-link | swap two records in memory and watch the ghost line; if order rules, add "move stick earlier / later in the chain" | small to test |
| 4 | **Ground under the design**: cut / fill volume per pad and road on the slip | How much dirt; ties to the game's haul jobs | grid sample of ground (DtGround) vs design surface inside each pad / along each road at road half width | medium |
| 5 | **Map window** (phase 5): plan view, existing contours from the in-process ground lookup, design lines and sticks, click to select a stick, draw a polygon to survey | Overview without walking; the base for designing on a map | ImGui window with FreeMouse, marching-squares contours | medium |
| 6 | **Adding / deleting sticks from the mod** | Place a whole curve's sticks in one go; build designs on the map | needs the game's add-stick routine or safe growth of its arrays: reverse engineering, test on copies of saves | large, risky |
| 7 | **Design tools on the map**: draw a road alignment with arcs and a grade, a pad with a level / slope; the mod makes the sticks (needs 6) | The whole loop in game, no Civil 3D | | large |
| 8 | **Release**: zip (DLL + mod.toml + tools as .exe), player README with the key card, Nexus page; version check per game build | Others can use it | | small-medium |

Wishlist (unchanged): excavator-style grade screen, in-game terrain edit, survey crawler with a rover pole,
per-map false origin stored per site.

## Open questions

- How the game builds the design surface: a pad's triangulation, road width and side slopes. Matters for 4 and for
  showing proposed contours ourselves (the game already shows them while you hold a colour's stick).
- Road link order (item 3).
- Game updates: the live-stick and camera searches are rule-based and should survive; the ground lookup is per
  build (dt_game.h table).

## Inspiration (algorithms, not code to copy)

- Contours: marching squares (GDAL `gdal_contour`, QGIS).
- TIN: Delaunay (`delaunator` / `delaunator-cpp`, MIT).
- Volumes: grid method (cell area x depth difference), as Civil 3D's volume surfaces.
- Curves: centripetal Catmull-Rom (now in the overlay); alignments and profiles as in Civil 3D / FreeCAD Trails.
