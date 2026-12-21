# Survey and Design roadmap (updated 2026-12-20)

## Direction

The **whole loop in game**: survey, design, stake, grade, check, with no outside program. Civil 3D stays an option
(export Ctrl+E, import `dt_sticks.py`) for those who have it, but nothing new depends on it.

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

## 0.9.0 priorities

All eight items are in scope for 0.9.0, in the order below. Planning only. Hold implementation and
agent launches until usage has reset, the other threads have finished and the user gives the go-ahead.

| Priority | Feature | What players should be able to do |
|---|---|---|
| 1 | Mouse-based map editing | Place a pad, adjust height, level it and undo from the map without a numpad. On roads, apply a marked ramp and adjust bend radius and bank. Keep keyboard shortcuts available. |
| 2 | Remaining cut and fill | Refresh a current-ground estimate alongside the original estimate for the site and selected colour. Label the baseline and flag areas without ground data. |
| 3 | In-game settings | Adjust units, HUD position, edit step, road and banking settings, slopes, pad trimming and grade limits from the map. Label grading half-width and banked road width separately and preserve existing values. |
| 4 | Grade completion | See the percentage of sampled design area within tolerance and highlight unfinished areas. Start at 3 cm, allow adjustment and show missing coverage separately. |
| 5 | First-launch assistance | Discover map and help controls from the slip, see current bindings and get a Num Lock warning when relevant. Show contextual shortcuts and experimental status in tooltips. |
| 6 | Interactive road profiles | Compare original, current and proposed elevations by distance along a road. Show grades and cut/fill, select a stick in either view and edit its elevation with undo. |
| 7 | Design validation report | Check stick spacing, capacity, grades, bend radii and connections. Identify affected sticks and label unverified vehicle limits as advisory. |
| 8 | Civil 3D import preflight | Check a design without writing a save. Report bounds, colours, stick counts, spacing and unsupported geometry. Distinguish in-game and Python import rules and identify checks that need a save. |

### 0.9.0 map and first-person design

These additions expand #1, #3 and #5. P0, P1 and P2 set the order within this work. All three are
in scope for 0.9.0. Keep the paper survey style and preserve keyboard shortcuts alongside mouse controls.

#### P0 — Responsive map and faster design creation

- **Group tools by task.** Use Survey (ground, elevations, measurements, contours), Design (roads,
  pads, sticks, snapping), Earthworks (cut/fill, quantities, completion), Inspect (grades, vehicles,
  validation, profiles) and Files (import, export, sharing, saved designs). Keep Settings, Undo, Redo,
  Fit Design and Centre on Player accessible across tabs.
- **Give the map more space.** Support full-screen and resizable views, remember window position and
  size, and collapse either side panel. Put designs and layers on the left. Show properties on the
  right only for a selection. Fit the selected design or all designs. Show snap mode, coordinates,
  elevation and grade along the bottom.
- **Reduce clutter.** Start with existing ground contours, design outlines and sticks visible. Default
  purple Proposed contours, cut/fill shading and lines, bank diagram, vehicles and grade analysis to
  off. Offer relevant layers in Earthworks and Inspect. Keep the proposed surface available for
  calculations. Fade terrain during editing, adapt contour intervals and labels to zoom, highlight the
  active design and offer separate terrain, design and annotation opacity controls.
- **Keep interaction responsive.** Measure each layer before attributing the observed stalls to Proposed.
  Skip hidden contour generation, reuse shared surface data, simplify during pan, zoom and drag, then
  refine affected areas after input settles. Offer Low, Normal and High detail. Compare the same site
  and camera with Proposed alone, shading alone, both enabled and both disabled.
- **New Road.** Choose the next free colour automatically, allow an override, then click successive
  points with a preview of the next segment. Double-click or Enter finishes, Escape cancels. Explain
  when no colour is free. Support branching, continuing, inserting points, matching elevation, parallel
  offsets and reversing direction where the game's link order permits.
- **New Pad.** Create a rectangle with two opposite corners or draw a freeform boundary. Offer level
  from the first point, slope by grade and direction, and offset from an existing design.
- **Automatic snapping.** When starting a different-colour road, preview a connection to an existing
  point, endpoint, centreline, road edge or curve with the target height. Also support midpoint,
  perpendicular, parallel and adjustable grid snaps. Show the target, intersection angle, grade and
  elevation before placement. Tab cycles candidates and a held modifier temporarily disables snapping.
  Respect stick spacing and tangent requirements. Explain invalid joins before planting.

#### P1 — Direct editing and feedback

- **Selection panel and context menu.** Edit height, radius and bank inline. Offer level, ramp,
  split and delete where applicable. Right-click a stick or segment for relevant actions including
  starting a ramp, branching, inserting a point and zooming to selection. Preserve existing empty-map
  gestures outside drawing mode and show the active mode's controls.
- **Live placement preview.** Show length, elevation, grade, bearing and cut/fill. Allow a lock on
  length, grade, elevation or bearing while placing the next point.
- **Ramp: marked versus applied** (playtest 2026-12-14: a marked ramp looked the same before and after Num/).
  Draw a marked range dashed with "press Num/ to ramp" and an **Apply ramp** button in the selection panel.
  After applying, draw it solid with a check mark and its grade, and say the heights were verified by readback.
- **Ramp: preview the change.** Label each stick the ramp will move with its change (for example +12.92 m).
  When any stick would move more than about 3 m, the first Num/ or Apply only shows the plan and a second one
  applies it. (The same session's ramp raised one stick almost 13 m.)
- **First-person selection.** Highlight the stick closest to the crosshair, using player distance to
  break ties. Show selected properties on the slip. Offer rebindable Mouse4 to select, Mouse5 to clear,
  modifier + Mouse4 to cycle overlapping targets and modifier + wheel to adjust height. Check conflicts
  with walking and vehicle controls. Preserve nearest-stick selection as a separate action.

#### P2 — Design management and repeated edits

- **Named designs.** Show names, colours and point counts. Allow rename, hide, lock, zoom and edit
  while retaining the game's colour assignments.
- **Multiple selection.** Box-select sticks to move, raise, lower, level, apply a common grade or delete
  with confirmation. Respect locked designs.
- **First-person radial menu.** Hold the selection binding for raise, lower, radius, bank, move here,
  level, ramp and delete. Distinguish a hold from a selection tap.
- **History.** Label undo and redo with the affected action and design. Treat a generated road, pad or
  batch edit as one reversible operation.

### Wave 0 — Stabilization and testing

Planning only. Wait for the user's go-ahead before implementation or agent launches.
Alongside [stabilization](HANDOFF.md#wave-0), plan four testing assignments. Keep instrumentation
optional and detailed recording off by default in public builds.

**Session workflow.** Play normally and press F8 when something is worth capturing. On
“review my testing session”, process the session locally, search older dumps for useful shots,
and report failures, regressions, screenshot candidates and remaining manual checks.
Use common session, build, capture and checklist identifiers across all four assignments.

1. **Journal and F8 snapshots.** Buffer JSONL events and write asynchronously. Record stick moves,
   ramp grades and deviations, undo restoration, requested and applied banks, save changes,
   original/current/proposed elevations and map activity. Pair each F8 dump with game and mod versions,
   commit, site and save, settings, bindings, selection, geometry, slopes, banking, cut/fill,
   recent actions, self-checks and timings. Flag uncertain pairings. Support older dumps without snapshots.
2. **Dashboard and guided testing.** Map evidence to [test IDs](TESTING.md). Produce a local HTML
   report with pass, fail, blocked, untested and needs-review results and regression flags. Link to
   screenshots, calculations, settings and log excerpts. Propose checklist edits with evidence.
   An optional in-game panel shows progress, the next action, prerequisites and warnings, with
   F8, Skip and Next controls. Advance automatically only when the required evidence is present.
3. **Screenshot search and preparation.** Follow the [matching guide](SCREENSHOTS.md#dump-matching)
   for existing and future dumps. Extract both views, group near-duplicates, categorize scenes,
   generate thumbnails and contact sheets, and flag outdated UI. Prepare banner-free crops and
   GitHub and Nexus sizes as candidates. Preserve originals and require visual review for publication.
4. **Performance monitoring.** Compare equivalent scenes across builds using average FPS, 1% lows,
   frame spikes, update and draw times, per-layer cost, geometry rebuild counts and disk timings.
   Measure recording overhead with capture on and off. Give wave 1 a repeatable baseline and
   identify the first build showing each regression when the evidence permits.

**Verification.** Review an older session and a newly instrumented one. Confirm that missing
prerequisites block tests, incomplete evidence stays unverified and before/after pairs link to the
right actions. Repeating a review should create no duplicates or changes to source dumps,
published images or checklist ticks.

### Staffing and sequence for waves 1–4

Twelve subagent calls across four waves, with at most three running at once. Claude, OpenAI and Gemini
each handle three implementation assignments and one independent review of another provider's work.
Waves follow dependencies. The main thread coordinates integration and verification.

| Wave | Agent | Scope and handoff |
|---|---|---|
| 1 | Claude A | #1 map layout, task tabs, panels, design manager, context menus, multiple selection and shared edit/history actions, including the two ramp items under P1 (marked versus applied, change preview). Test input handling. |
| 1 | OpenAI A | Map performance, layer timing, adaptive detail, contour visibility, caching and interaction benchmarks. |
| 1 | Gemini A | #3 and #5 settings, layer preferences, binding hints and onboarding. Coordinate layout with Claude A. |
| 2 | Claude B | Road and pad generation, snapping, junctions, live previews and constraints. Use shared actions for grouped undo and redo. |
| 2 | OpenAI B | #2 and #4 ground sampling, quantities and completion. Test partial coverage and unchanged original estimates. |
| 2 | Gemini B | First-person targeting, selection feedback, rebindable controls and radial editing. Test tap versus hold and vehicle input. |
| 3 | Claude C | #7 validation report, connection checks and tests using agreed settings and vehicle limits. |
| 3 | OpenAI C | #6 interactive profile sampling, chart, shared selection and elevation edits with undo. Keep applied ramps as labelled stretches (saved per save like curve radii, flagged when their sticks are edited later) on the profile and the map, and let the next ramp start from the last TO. |
| 3 | Gemini C | #8 read-only Python preflight, sample designs, tests and Civil 3D guide examples. |
| 4 | Claude reviewer | Review OpenAI's rendering benchmarks, coverage, volume baselines, grade tolerance and profile accuracy. |
| 4 | OpenAI reviewer | Review Gemini's settings, onboarding, input conflicts, first-person selection and preflight file safety. |
| 4 | Gemini reviewer | Review Claude's map workflows, snapping, generated geometry, batch history and validation messages. |

Before wave 1, review the other threads' changes and agree on shared interfaces (agreed 2026-12-15:
[INTERFACES.md](INTERFACES.md)). The main thread owns
integration in `survey_design.cpp`, `mapview.h` and `mod.toml`. Agents deliver separate components and
tests. Integrate and check each wave before the next. Keep unrelated bug fixes in their existing thread.

After integrating wave 3, launch three fresh reviewers against the same build. Reviews are read-only.
Each reviewer reports findings by severity, supporting evidence and gaps in test coverage. The main
thread consolidates findings and verifies any resulting changes before release.

Before release, run the C++ and Python suites. Check a two-click pad, a different-colour road branch,
blocked snaps, grouped undo/redo, locked selections, first-person targeting and remapped controls.
Compare layer timings while navigating and editing. Verify quantities before and after grading, profile
edits and undo, and confirm preflight leaves input files unchanged.
Record in-game checks in [TESTING.md](TESTING.md) and follow [RELEASING.md](RELEASING.md).

## Historical notes from 2026-12-13

The following status, assignments and priorities describe the earlier development run. The 0.9.0
list above supersedes them.

### Done and verified in game

- Survey: slip (E / N / elevation / compass), spot shots, area surveys, full-map survey (`dt_survey.py`).
- Civil 3D round trip: LandXML feature lines -> sticks (8 colours / 256 sticks enforced), export back (Ctrl+E).
- Stakeout to any stake; world overlay of every colour (posts, game numbering, cut / fill, leg length / slope).
- Live sticks read from the game's memory; live editing: raise / lower, typed height, level, ramp, move here, undo.
  The game's own ghost lines and contours follow every edit at once.

### Workstreams (overnight, 2026-12-13)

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

### Earlier roadmap, easiest first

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

See the [far-off wish list](FAR_OFF_WISH_LIST.md) for longer-term ideas, including Structures and water simulation.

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
