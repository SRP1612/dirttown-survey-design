# Independent S&D design plan

## Goal and evidence

Dirt Town keeps its original stake tool and grade groups. S&D owns its geometry, identity, editing history, rendering and project files. Installing, switching modes, loading an old save and uninstalling must never convert, move or delete game stakes.

The baseline is poc/stakeless-dozer at deb4997. On Flower Hill the dozer recorded one capture and 1,031 refreshes with zero game stakes. Two F8 samples showed the blade following the target bank. That proves the single-road data path on 25c7. It does not establish multiplayer support, machine coverage, or behavior on overlapping surfaces. The earlier prototype lost hold because the game checks height and gradients every tick in addition to sampling blade errors.

## Boundaries

* A project is the source of truth. Stable IDs identify points across edits, reloads and display reordering. Coincident points may belong to separate groups. Snap copies coordinates exactly. A persistent shared point or dependency is a separate, explicit future command.
* The project produces a display design and surfaces. Map, world, cut/fill, volumes and machines should consume the same geometry. Changes invalidate derived data. The renderer can hide markers without affecting grades.
* Commands validate a candidate, persist it, then publish it and update undo history. Failure keeps the previous project. Undo belongs to one project. The game adapter alone may call native editing functions in legacy mode.
* Grade control consumes immutable surfaces. Capture, per-tick target refresh and the three blade errors must agree. No automatic engagement on seat entry, project load or target loss. Respect manual release. Disable unsupported builds. F8 must distinguish target loss, disengagement and a blade outside tolerance.
* Native import and export are explicit copies. Report all lossy conversions before publishing, including gap, vertical rounding, capacity, topology and duplicates. Never synchronize silently.

## Delivery sequence and acceptance gates

1. **Isolated authoring preview.** Add a reversible, solo opt-in mode with a versioned project, exact editing, map drawing, undo and redo. Initially retain eight colour slots for compatibility with selection and visibility. Preserve full coordinates and point order in the file. Verify exact overlap after reload, failed saves, stale selection, switch back to vanilla, and no native edit calls.
2. **Geometry and machine pilot.** Feed a selected independent road to the proven hold adapter on an empty test site. Bake a separate strip by connecting adjacent station pairs only. Keep its perimeter and faces through reload. Check a reverse bend, blade tilt, full tip coverage, manual release and a nonempty vanilla site. Collect F8 data before broadening support.
3. **Finish command parity.** Move all shortcuts, first-person tools, profiles, split, loop and junction tools, per-leg widths, ramps, selection cycling at overlaps, labels, locks and grade overrides into the project. Replace colour-as-identity with feature IDs, explicit edges and optional shared nodes. Audit every read and write of live stick state. Remove native caps from independent validation and import.
4. **General surfaces.** Store concave pad boundaries, holes and breaklines. Use constrained triangulation for authored pads. Preserve the ordered strip when rebaking. Keep interior lines optional, including on world overlays. Test surfaces, boundary queries and cut/fill for the same footprint. Add clear boundary diagnostics and configurable shoulder behavior.
5. **Coexistence.** Route only the local controlled vehicle to an explicitly selected S&D target. Remove the empty-site guard only after testing with occupied native groups, overlapping roads and pads, unsupported builds, other machines, user release, and exit/re-entry. Never borrow or reserve a game colour. Verify all unrelated queries still pass through.
6. **Migration and distribution.** Provide opt-in copy from live designs and older share files with previews, backup, conflict handling and rollback. Support portable project sharing. Keep native stake export optional for unmodded peers. Treat multiplayer replication, authority and save identity as a separate tested capability. Document and playtest upgrades before changing any defaults.

## Rollout

Keep the original test road and legacy path available until the preview passes in-game. Use disposable saves and keep a backup of the installed DLL and manifest. Compare native stake records before and after editing, saving, undoing and reopening an independent project. Test empty, unsaved, Save As and corrupted projects. A successful build alone is insufficient for release.

## Consolidated preview

The radial menu, [explicit road forks](JUNCTIONS.md), contour pilot, road widths and S&D editor are on feature/independent-designs. A fork needs an explicit join. The first implementation supports one isolated fork per road.

**Element identity** is stored in SDPROJECT 3 through 5. Each road or pad gets an increasing project-local ID. R01, P02 and R03 share one sequence. Point IDs and fork references are unchanged. The map and radial use a separate S&D palette. Editing a label, clearing a feature and reusing its slot cannot redirect an old rename command. The reader assigns IDs to v1 and v2 projects in file order and preserves the original file before the first format upgrade. Old builds require the backup to roll back.

**Larger projects.** The editor allocates the lowest unused display slot. Slots can be sparse and swatches repeat. The map, picking, visibility, fork lookup and radial menu accept slots above seven. Both menus show eight entries per page. Without a pad join the writer uses v4 when a slot exceeds seven. Older previews need the adjacent pre-upgrade backup. Removing all high slots and pad links makes the next write compatible with v3 again. Point IDs and element IDs survive this change.

**Road-to-pad joins** use v5. The link stores the endpoint point ID, pad element ID, length and slope limit. The projection and vehicle use the same fitted surface. The original point heights survive detach. See [the fitting rules](JUNCTIONS.md) and [focused checks](TESTING.md#release-1000-check).

**Width tapers** use v16, written only when a leg has one. After its crossfalls each feature gains `tapers <count>` and rows of `taper <lower ID> <higher ID> <metres>`. The sign is stored from the lower ID to the higher: positive runs from the leg's start in that direction, negative back from its end. `bank::FitTapers` turns the lengths into the one station profile (`Surface::widths`) read by the map, tracking, quantities, snapping, junctions and bakes. Clearing every taper makes the next write compatible with the earlier version again. Game stakes, `SD-SYNC-2` and guest edits carry no taper.

**Native coexistence** is experimental. The initial Flower Hill result above used game Hold Grade. The independent controller needs a fresh vehicle test. It ignores game stake groups, Nearest, game bank settings and grade offset. A native hold blocks engagement and takes priority during tracking. The Ctrl+F1 demonstration still requires an empty site.

On public build 25c710534b58, `contour_control.h` samples an immutable road and any explicit fork or pad join at the blade centre and both tips. The stock dozer receives lift and tilt inputs at its hydraulic step. The supported D11 receives step-local engagement, lock and error responses for its script. Neither path writes the game hold flag. The live mod leaves the game selector, height refresh, readout and grid alone. Unsupported builds and machines decline engagement.

## First preview on feature/independent-designs

This implements the authoring and road pilot portions of steps 1 and 2. The mode starts off on load. It uses a separate project per site and save, with one slot per element. S&D does not plant anything. Its colour numbers only control grouping, selection and presentation. Its editor bypasses the native write path. Some compatibility types and labels still use the word stake.

### Test drive

1. Use a solo test save. Close the map. Turn off the Ctrl+F1 demonstration if it is active. Press **Ctrl+F6** to enter S&D points. Use **Ctrl+M** to open the map. Verify the status says S&D points. Existing native stakes stay in the game.
2. Draw a new road with three points and a broad turn. Select a free slot for a pad or a second road. Use **Place point** and Shift+click a visible point to copy its X, Z and elevation. Shift+drag also snaps onto a point or curve ring. The two points retain distinct IDs. Turn placement off and click the shared position to cycle through visible points.
3. Try moving, raising and deleting a point, then **Ctrl+Z** and **Ctrl+Y**. Edit a bend radius, bank and grade transition. Check the map, world and proposed surface. **Ctrl+I** cycles world detail. Lines only omits point markers.
4. With road curves enabled and a road point selected, use **Bake bank** or **Ctrl+Numpad6**. A separate read-only pad occupies a free slot. Inspect the inside bend for a shortcut line and check its proposed footprint with the original road hidden. Clear the pad and rebake to update it. Loops, folds and self-intersections are refused. Ordinary hand-drawn pads still use a convex hull.
5. Close the map and toggle **Ctrl+F6** off. Verify native stakes and edits are unchanged. Re-enter and check the project. Save, reopen the game and re-enter to verify coordinates, bank settings and the baked footprint. History is per session.
6. For tracking use a supported dozer in solo play with road curves enabled. Select a point on the S&D road, release game hold and stop with the whole blade on the road. Press **Ctrl+T**. Follow the [coexistence checks](JUNCTIONS.md#coexistence-evidence). Stop tracking before editing.

### Files and remaining constraints

* A named game writes each edit immediately to `site_data/<site>/<save>_points.sdpoints` under the output folder using a temporary file and replace. Changes are independent of rolling a game save back. A new game keeps points in memory until its first named save. A Save As collision or failed carry leaves the in-memory project session-only. Save to a fresh name before leaving. Invalid project files block activation and stay untouched.
* The road width setting controls the pilot footprint, bake and tracking. Global defaults remain mod settings. Coordinates, IDs, explicit bend and grade settings and strip faces belong to the project. The [fork preview](JUNCTIONS.md) adds persistent links for isolated road pairs. Automatic import, network sync, stake export and baked-pad vehicle tracking remain unavailable.
* The controller fixture covers stock and scripted machine inputs. Physical response on each machine, real Save As transitions and coexistence need in-game confirmation.
