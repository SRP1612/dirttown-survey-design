# Survey and Design: plan (updated 2026-12-13, overnight run)

## Direction

The **whole loop in game**: survey, design, stake, grade, check, with no outside program. Civil 3D stays an option
(export Ctrl+E, import `dt_sticks.py`) for those who have it, but nothing new depends on it.

## Done and verified in game

- Survey: slip (E / N / elevation / compass), spot shots, area surveys, full-map survey (`dt_survey.py`).
- Civil 3D round trip: LandXML feature lines -> sticks (8 colours / 256 sticks enforced), export back (Ctrl+E).
- Stakeout to any stake; world overlay of every colour (posts, game numbering, cut / fill, leg length / slope).
- Live sticks read from the game's memory; live editing: raise / lower, typed height, level, ramp, move here, undo.
  The game's own ghost lines and contours follow every edit at once.

## Workstreams (overnight, 2026-12-13)

Each stream owns its files; the main thread (Claude, this session) owns `survey_design.cpp`, `mod.toml`,
`PLAN.md`, `HANDOFF.md`, and merges and commits everything.

| Stream | Agent | Owns | Output |
|---|---|---|---|
| A. Alignment in the mod: PI bends, PC / PT arcs, radius per bend (Ctrl+Num8/2), states and hints, numbered rings, snap to ring (Num6) | main thread | survey_design.cpp | v0.4.0 |
| B. Map window: plan view, EG contours (marching squares), design, alignments, sticks, click to select | Claude Sonnet | contours.h, mapview.h, tests | header + tests |
| C. Cut / fill volumes per feature, optional side slopes, incremental job | Claude Sonnet | volumes.h, tests | header + tests |
| D. How the game builds the design surface (road width, cross-section, side slopes, pad triangulation, link order) | Gemini Carbon | research/design_surface.md | research |
| E. Static RE of the exe: add / remove stick routines, road link order, pad triangulation, constants | Claude Opus | research/stick_functions.md | research + test plan |
| F. Code review of the mod and tools | Gemini Neon | research/review_2026-12-13.md | findings |
| G. Player guide, key table, release zip | Claude Sonnet | docs/, package.bat, README.md | docs + zip |

## Roadmap after tonight, easiest first

| # | What | Depends on | Size |
|---|---|---|---|
| 1 | In-game test of v0.4 alignment; fix from the review (F) | A, F | small |
| 2 | ✅ (Ctrl+M, untested) Map window in the mod (key to open, FreeMouse while open, click selects a stick) | B | small to wire |
| 3 | ✅ (Ctrl+B, untested) Volumes on the slip (key starts a job; per feature cut / fill m3 and tonnes) | C, D for the surface model | small to wire |
| 4 | ✅ (untested) **Junctions and forks**: a road's end stick ties in to another colour's road: snaps onto its line and height, the first bend's curve tangent to it, rings for the branch | A | medium |
| 5 | Link-order fix (reorder a road's records) if E / an in-game test shows the game links by array order | E | small |
| 6 | Add / delete sticks from the mod (auto-place ring sticks, build a curve in one key) | E + careful in-game tests | large |
| 7 | Design tools on the map: draw a road (alignment + grade), a pad (level / slope), the mod places the sticks | 2, 6 | large |
| 8 | Release: zip, player guide, Nexus page; per-build checks | G | small |

Wishlist: excavator-style grade screen, vertical curves (profile) for roads, superelevation (banking) via pad
sticks, terrain edit, survey crawler with a rover pole, per-map false origin stored per site.

## Future features (parked)

### Turning / curve guidance ("AutoTURN lite"), added 2026-12-13
Not a vehicle library: 3-5 design-vehicle presets (e.g. haul truck, dump truck, loader), each just wheelbase L,
track width T and max steer angle, measured once from the game (vehicle data or an in-game turning test) and
rechecked if an update changes a machine. Settings pick the active design vehicle.
Wait until the bend radii and banked turns are verified in game, then do these in order:

1. **Min radius check** (small, quick win): R_min ≈ L / tan(max steer) + T/2. Flag road sticks whose bend radius
   is under R_min on the slip / stakeout / map window.
2. **Curve widening**: offtracking ≈ R − √(R² − L²); report the needed extra width through each bend. Mostly for
   the design editor (roadmap 7), since game roads have no width setting.
3. **Speed check** (optional): R = V² / (127·(e + f)), with e = applied bank and f ≈ 0.15 (haul road); show the
   safe speed per bend, or flag bends too tight for a target speed.
4. **Swept path**: run a bicycle model along the centreline and draw the inner/outer wheel paths in the world
   overlay (Ctrl+O) and the map window. Do with or after the design editor.

### More than 8 colours, added 2026-12-14
Idea only, no use case yet. The game's 8 colours are hard-coded in the exe: the stick lists (`g+0x1610`, 8 × 0x20)
run directly into the built surfaces (`g+0x1710`, 8 × 0x60), which run into the counter at `g+0x1A10`.
`DesignHeightForArea` refuses area > 7, the multiplayer changed-colour flags are one byte (`g+0x1A38/39`), and
saves store exactly 8 colours, Red to Cyan. Patching the game to hold more is not worth it: every offset and loop
bound would need patching, saves and multiplayer would change, and it breaks with each game update.
If it ever matters:

1. **Reserved colour backed by the mod**: pick one colour (e.g. Cyan) and have the existing sampler hook
   (`bladehook.h`) answer for it from any number of the mod's own pads and roads, using the nearest one or the one
   under the machine. The grade grid and the machine hold both use that sampler. Only that colour's sticks show in
   game; the mod draws the rest in its map and world overlay.
2. **Swap features in and out**: keep the full design in a `.dtdesign` or LandXML file and load whichever 8
   features are needed into the game's colours, automatically by job area (import by stages, `--only`, already
   does this by hand).

## Open questions

- The game's design surface: road width / cross-section / side slopes, pad triangulation (D, E).
- Road link order: array order or nearest neighbour (D, E, then a 2-minute in-game test).
- Adding sticks safely from a mod (E).

## Inspiration (algorithms, not code to copy)

Marching squares (GDAL / QGIS), Delaunay (delaunator, MIT), grid volumes (Civil 3D volume surfaces), alignments by
PI with circular curves (Civil 3D, FreeCAD Trails), centripetal Catmull-Rom.
