# Survey and Design: plan (2026-12-13)

Done: survey the game's ground (`dt_survey.py`: area / here / shots / whole map) → Civil 3D (LandXML, DEM, PNEZD);
Civil 3D feature lines → LandXML → grade sticks in a save (`dt_sticks.py`). Verified in game.

## The key decision: one code mod (C++ DLL) instead of a vehicle

A loader code mod draws its own paper-style panels with the game's ImGui every frame (`ML_FRAME`, `sdk/paper.h`),
reads keys from `mod_configs\survey_design.ini`, knows the player's position on foot **or in any machine**
(`PlayerPos`), can free the mouse for a window, and can read and write files. The loader is MIT licensed, so its
ground-height lookup (found per game build in `src/kit_bring.cpp`) can be reused. This is easier than a format-2
crawler (model, tracks, drive, Luau sandbox, no file IO) and works everywhere. The crawler becomes optional flavour.

## Phases, easiest first

| # | What | How | Size |
|---|---|---|---|
| 0 | ~~As-built compare~~ (dropped 2026-12-13: the game's ghost contours cover it): re-survey, diff against the earlier survey or the design, cut/fill volumes and a cut/fill picture | Python, extends dt_survey | small |
| 1 | HUD: E / N / Elev (with `--origin`), heading compass, site name | code mod: PlayerPos + ground lookup; heading from the direction of travel first, the camera's yaw later | small-medium |
| 2 | Spot survey: a key shoots the ground under you into a run folder (PNEZD + desc), point count on the HUD | same DLL, writes files directly | small |
| 3 | Area survey in game: a key surveys a square of chosen radius around you, progress on the HUD | same DLL calls the ground lookup in-process, no kit_cmd or Python | small |
| 4 | Stakeout: load a design (the same LandXML / CSV), cycle stakes with keys, distance / bearing / cut-fill to the selected one, pins in the world | same DLL; design TIN from pads and roads like the game's | medium |
| 5 | Map window: plan view with EG contours from a survey; draw a polygon to survey or export | ImGui window, marching-squares contours | medium |
| 6 | In-game design: place pad corners and road points on the map, set elevations / grades, proposed contours, cut/fill volumes, then make the sticks | ImGui editor; sticks via save write + reload first, live placement later (needs reverse engineering) | large |
| 7 | Wishlist: excavator-style grade screen; in-game terrain edit tool (terrain.dig / fill / flatten); survey crawler vehicle with a rover pole | | large |

## Inspiration (algorithms, not code to copy)

- Contours: marching squares (GDAL `gdal_contour`, QGIS).
- TIN: Delaunay (`delaunator` / `delaunator-cpp`, MIT); pads triangulated like the game.
- Volumes: grid method (cell area x depth difference), as Civil 3D's volume surfaces.
- Design objects: feature lines, alignments and profiles (Civil 3D, FreeCAD Trails/Civil workbench), daylighting at a slope.

## Open questions

- How the game triangulates a pad (a ring of corners vs inner and outer rings): test before phase 6.
- Live grade-stick placement (no save reload): needs the game's stick functions found.
- Per-map false origin: store it per site so every tool agrees.
- Packaging: one zip (DLL + tools), Python tools as an .exe for players without Python; game updates move offsets.
