# Swept path of scanned vehicles

The 1.3.0.0 local candidate includes this experimental preview. The driving comparison remains open.
It is a drawing. It never widens, corrects or steers anything. Both hosts use
the same code: `vehicle_library.h` (sizes), `swept_path.h` (motion), `DrawRig`
and `DrawVehiclePanel` in `mapview.h`, `ScanVehicles` in `survey_design.cpp`.

## Where sizes come from

- **Design vehicle.** One saved choice drives the footprint, R min, bend checks and swept path: a preset name, or `mod:` and the vehicle ID. `Footprint` turns a measured vehicle into a `turn::Vehicle`. The player's own sizes apply to stock presets only.
- **Stock machines and trailers.** `turn.h` plus hitch positions, trailer axles
  and outlines read from data.pack on 2026-12-22. Recheck them after a game update.
- **Mods.** Literal format 2 definitions of the mods named in this process's log.
  The scan reads `mod.toml` and each item's own `.toml`, under 64 KB. It never
  runs scripts or reads saves, and a file name with a path is refused.

Every scan builds a new list. Repeated folders count once. Two mods with one
vehicle ID give one unavailable row, as the file does not say which the game used.
A mod that reuses a stock ID is listed beside the stock entry. Selections are
kept by ID, so a rescan updates them or drops them with a note.

The live game has a tow link, seen only in a debug export. Its address is
unverified, so the map asks for the trailer instead of guessing.

## Reading a definition

x is left and z is forward. A trailer can be modelled backwards. The tow eye
decides, else its front and rear recovery points. Bodies move as one unless an
upright hinge separates two sets of wheels. A powered frame hinge that is not
steering is held straight.

- **Front steer.** The leading axle steers. The rest act as one group at their mean.
- **Hinge steer.** The front axle leads and the rear half follows the hinge.
- **Tracks.** The body turns about the track centre.
- **Trailers.** The tow eye, or a kingpin found from boxes turned about one point
  on the centreline ahead of the axles. Yaw limits use the file, else 90 degrees
  as a warning only.
- **Outline.** One convex shape per moving body from its boxes, profiles, hoppers
  and tyres. It fills hollows, and arms, conveyors and ramps stay as modelled.

Anything missing or implausible makes the vehicle unavailable with a reason.
Several independently steered axle sets are not supported.

## Motion and clearance

The front axle centre follows the drawn curve. Start straight up to 180 m
upstream, walking across loop seams. Each trailing group has no sideways motion,
integrated at steps of at most 0.20 m. Draw 30 m either side of the pointer.
The band records the furthest outline point left and right in each metre.
Clearance is half the road's design width there minus that distance.

For a settled circle of steer radius R, the group radius squared equals R squared
minus each span squared plus each hitch offset squared. `swept_path_test` compares
rigid, hinged, semi-trailer and three-piece rigs with this in both directions at
25 and 40 m. All agree within 10 mm. That checks the maths, not the game.

Left out: tyre slip, loads, reversing, speed, grade, roll and contact.
Run `swept_path_test <folder of mods>` to print what a scan reads. Keep the
output private.

## Pending owner tests (road.lowboy)

1. Drive an empty tractor and lowboy slowly on a flat 20 m quarter turn with long
   tangents, both ways, steer axle on the line. Compare the rear tyre edges and
   deck corners at entry, midpoint, exit and 15 m past the exit. Repeat on an S bend.
2. Repeat with a stock hinged hauler and a pickup with its trailer.
3. Rescan after adding, updating and removing a mod. Try **Use current** in a stock
   and a modded vehicle.
4. Check the list and **Use current** in the plugin and standalone editions.

Record the largest discrepancy before using the clearance as anything but a guide.
