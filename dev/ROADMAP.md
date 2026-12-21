# Survey and Design roadmap

One list of what comes next. Updated 2026-12-21 from the old `PLAN.md` and far-off wish list, both now in
[the archive](archive/README.md) with the 0.9.0 wave plans. Track what is waiting for an in-game test in
[FEATURES.md](FEATURES.md) and current state in [HANDOFF.md](HANDOFF.md). Bugs and requests live in
[GitHub issues](https://github.com/SRP1612/dirttown-survey-design/issues).

## Direction

The **whole loop in game**: survey, design, stake, grade, check, with no outside program. Civil 3D stays an option
(export Ctrl+E, import `dt_sticks.py`) for those who have it, but nothing new depends on it.

## S&D points in multiplayer, host first

Added 2026-12-21. S&D points should become the main way to design, in solo and multiplayer. Every player
should be able to see the design and grade their own road or pad. S&D elements stay separate from the
game's 8 stake colours, so a project can hold more than 8 roads and pads. Baking to game stakes stays an
as-needed export, not the place a design lives.

**Why S&D is solo only today.** `SoloSession()` (`survey_design.cpp`) refuses any multiplayer session,
including the host. This was a scoping decision from the first S&D commit (`c18d9ac`), not a known
technical limit. Three things were never built or tested:

- **Sharing.** The project is a local file on one PC. Nothing sends it to other players.
- **Save identity.** The mod links a project to its save slot by reading Dirt Town's log for save writes,
  with drafts in `pending/` until a save is confirmed. This is tested in solo play only. A guest has no
  local save.
- **Blade authority.** It is unknown who simulates a guest's machine, so it is unknown where S&D
  tracking commands would land.

### Implementation order

1. **Host can design.** Split `SoloSession()` into "can design" (solo or host) and "solo only"
   (tracking, until per-driver tracking below is done). Check save linking on a host: first save,
   autosave, Save As and a reload. Guests see no change. A guest still uses game stakes and Hold Grade.
2. **Bake picker for more than 8 elements.** Replace the two current paths (Properties > Bake to game
   stakes, which takes the first empty unlocked colour, and File > Import > S&D points to game stakes,
   which picks up to 8) with one dialog:
   - List every S&D element, with search and a road/pad filter. The player ticks the ones to bake.
   - Show the 8 game colours and what each holds now: empty, N stakes, locked, or a bake of element X.
   - The player assigns each ticked element a colour before **Confirm**. The dialog refuses more than 8,
     and asks before replacing a colour that has stakes, naming the colour and count.
   - Name every spacing conflict (0.5 m) and every element over 256 stakes before planting anything.
   - Remember which element went to which colour. Re-baking that element offers the same colour, and the
     map marks a bake whose element has changed since.
   - One Ctrl+Z in Game stakes undoes the whole bake. Works for the host in multiplayer, so guests can
     grade the baked colours with Hold Grade.
3. **Everyone sees the design.** Share a read-only revision of the host's project (see step 2 of
   per-driver tracking below). Each player browses and selects on their own, and all of them see the same
   elements beyond the 8 game colours. Support the game's official 4 players, and test up to 8 for
   groups using player-count mods. The group owner rules already handle player numbers 0 to 7.
4. **Everyone grades their own road or pad.** The per-driver tracking plan below.
5. **Decide on Game stakes editing.** Only after steps 1 to 3 have been played. Options are to keep both
   modes, or to hide mod editing of game stakes behind a legacy setting, add an automatic one-time copy of
   old saves' stake layouts into S&D, and later remove the stake editing code. Game stakes stay visible
   and readable either way, since Dirt Town's own Grade Sticks tool keeps planting them.

### Host-first playtest checklist

- [ ] Host designs in S&D points with more than 8 elements, saves, quits and reloads. The project
  links to the right save and the guest's files are untouched.
- [ ] Host bakes 3 elements into a mix of empty and occupied colours. Check the dialog's warnings, the
  guest's view of the stakes, guest Hold Grade and one-step undo.
- [ ] Edit a baked element and confirm the map marks the bake as out of date. Re-bake into the same colour.

## Multiplayer S&D tracking per driver

Planned for a future version. Independent S&D tracking currently requires solo play.
The first milestone is two people grading different parts of the same project at once.
For example, one driver follows R10 into P05 while a second follows R11 into the same
yard. Either can change targets or release tracking without affecting the other.

### Implementation order

1. **Check multiplayer support.** Verify how the game and loader identify the local
   driver, occupied vehicle and authority over blade controls for hosts and guests.
   Test with position and height readouts only. Keep automatic control off when
   authority or session state is uncertain.
2. **Share a read-only design.** Let the host choose a project revision for the site.
   Include stable element IDs, widths, banks, joins and the settings needed to fit
   the same surface. Confirm both players see matching heights at the same stations.
   A guest joining late must get the current revision without overwriting a solo project.
3. **Separate each driver's selection.** Let each driver choose a road, a pad or a
   specific approach from a linked pad. Show their own target code, vehicle and
   tracking status. Keep browsing and selecting independent of other players.
   Verify standalone pads as a separate target before enabling them.
4. **Enable tracking by vehicle.** Require an explicit start from the current driver.
   Release on manual override, game Hold Grade, seat change, lost authority,
   disconnect or stale design. Never resume automatically. If the host changes the
   shared design, require affected drivers to review it and start again.
5. **Keep mixed groups working.** Players without S&D can use game Hold Grade on
   previously planted game stakes. Keep shared editing and conflict resolution for
   a later phase. No driver selection should edit stakes or publish a design.

### Multiplayer playtest checklist

- [ ] Host and guest follow different approaches into P05. Compare blade targets on
  both sides of each transition. Swap targets, stop one driver and verify the other continues.
- [ ] Repeat with two drivers on the same road, then a stock dozer and a modded dozer.
  Switch seats and confirm that tracking stays off for the incoming driver.
- [ ] Test late join, disconnect, a missing or mismatched project and a host revision
  change. Verify that no stale target can move a blade.
- [ ] Include a player without S&D using a baked colour. Verify game Hold Grade,
  native stakes and both players' local projects remain independent.

## Parked features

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
Mostly superseded: S&D points has no fixed element limit, and the plan is to keep it separate from the game's
colours and bake as needed (see [S&D points in multiplayer](#sd-points-in-multiplayer-host-first)). The notes
below cover making the game itself hold more. The game's 8 colours are hard-coded in the exe: the stick lists (`g+0x1610`, 8 × 0x20)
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

## Far-off wish list

These ideas can wait while we playtest and refine the current tools with other players. Nothing here is scheduled or required for a release.

### A project worth building together

Build a haul road across a wet valley. Survey the creek, compare a raised road with culverts against a short bridge, then stake the chosen crossing. One player cuts the approaches while another builds the crossing. After the first high water, go back and check where water backed up, whether the road stayed dry and what needs regrading.

Keep that save as a test site. Try both designs from the same starting terrain and compare earth moved, construction time and upstream water levels.

### Structures

The planned [Dirt Town Structures companion mod](https://github.com/SRP1612/dirttown-structures) is still at the idea stage. Survey and Design could supply the alignment, elevations and stakeout points. Structures could handle placement and construction.

- **Bridges.** Pick the start and end stations on a road. Preview the deck following the curve, grade and bank. Stake abutments and piers, check clearance over water and tie the approaches into the deck.
- **Retaining walls.** Draw a line along a tight hillside cut. Preview stepped footings and wall heights, then compare the excavation against an open slope.
- **Culverts.** Set inlet and outlet elevations in a ditch profile. Preview cover beneath the road, place sections and headwalls, then watch water pass through the finished crossing.
- **Construction stages.** Start with ghost forms and cast-in-place work. Eventually try concrete delivery, curing, crane placement of precast sections and backfilling. Let crews stake and inspect each stage.
- **Design changes.** If someone moves the road after a pour, flag the mismatch and keep the built structure in place until the crew decides what to do.

### Water and drainage

Dirt Town already simulates water. Start by finding out what players can observe and what the mod can read or change. Keep terrain predictions visibly distinct from measured water behavior.

1. **See what happens.** Place upstream and downstream gauges, mark high water and replay water levels over time. Overlay terrain-derived flow arrows, catchments and low spots. Compare the predictions with where water actually collects.
2. **Give crews ways to manage water.** Design continuous ditch grades, detention ponds, spillways and temporary diversions. Try pumps for dewatering excavations and temporary crossings that can be removed after construction.
3. **Make crossings functional.** Test how the game handles water under a fill. If needed and supported, experiment with transferring water through a culvert according to the levels at both ends. Limit flow by capacity, allow backflow and account for every unit of water moved. Watch for double counting where the game already carries flow.
4. **Explore tougher conditions.** Try repeatable storms, partially blocked inlets, overtopping, scour and washouts. Make destructive effects optional so a crew can experiment on a copy of a site.

An early experiment could use two shallow basins separated by a berm. Compare an intact berm, an open cut and a culvert. Record levels on both sides, reverse the flow, save and reload, then compare what the host and guests see. Check performance before scaling up to a whole valley.

### Other ideas to revisit after playtesting

| Area | What a player could do |
|---|---|
| Machine guidance | See cut and fill at both blade ends, target cross slope and optional audible cues in a compact cab display. |
| Survey tools | Measure between points, set offset stakes, fit a plane or lay out a pad by dimensions and bearing. |
| Road sections | Save a crowned road with shoulders and ditches, vary its width and extend side slopes until they meet existing ground. Inspect cross-sections by station. |
| Earthwork | Adjust a pad elevation to balance cut and fill, measure stockpiles and estimate truckloads and haul distances. |
| Construction phases | Switch between rough grade, subgrade, base and finish offsets while preserving the final design. |
| Crew coordination | Mark work limits, assign areas, leave map notes and request inspection. Let operators follow an approved revision while someone drafts the next one. |
| As-built inspection | Compare named terrain snapshots, report the area within tolerance and jump straight to failed spots on the map. |
| Design recovery | Preview bulk edits, name revisions and restore one design group without rolling back the whole site. |
| Shared templates | Place, rotate and adjust a reusable yard, pond, switchback or crossing on a new site. |
| Ease of use | Offer a guided first job and organize tools around surveying, designing, building, inspecting and managing files. Keep shortcuts available. |

### What to watch for during playtests

Note where players stop a machine to check grade, switch to a spreadsheet, ask a teammate which design is current or dig a trial ditch just to understand the water. Save a screenshot or a copy of the site when possible. Repeated examples can help decide which ideas deserve a prototype.

## Open questions

Static reverse-engineering answers most of these on paper (see [stick_functions.md](research/stick_functions.md) and
[design_surface.md](research/design_surface.md)). They stay open until checked in game.

- The game's design surface: road width / cross-section / side slopes, pad triangulation (D, E).
- Road link order: array order or nearest neighbour (D, E, then a 2-minute in-game test).
- Adding sticks safely from a mod (E).

## Inspiration (algorithms, not code to copy)

Marching squares (GDAL / QGIS), Delaunay (delaunator, MIT), grid volumes (Civil 3D volume surfaces), alignments by
PI with circular curves (Civil 3D, FreeCAD Trails), centripetal Catmull-Rom.
