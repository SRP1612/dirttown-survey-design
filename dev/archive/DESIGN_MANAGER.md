# Design manager list (Wave 7 round 2, task D, `w7/design-manager`)

PLAN P2 "Named designs" / NEXT_WAVE 3. Plan written before coding (2026-12-16).

## Plan

- **The legend becomes the list** (no new panel). It already shows each colour's kind and point count, LOCKED, the
  world-overlay box, the active colour (click) and zoom (double-click). Each row gains the colour's name
  (`Red "North haul"  road  5`) and the map-hidden state. **Right-click a row's name opens a colour menu** (it used to
  toggle the lock directly): Rename..., Select all (edit), Zoom to, Hide on map / Show on map, Hide in world / Show in
  world, Lock / Unlock. The menu's head names the colour, its kind and point count.
- **Names are per save** in `<output>\site_data\<site>\<save>_names.txt` (`names-v1`, one `<colour> <name>` line each),
  next to `_locks.txt`. New pure header `design_names.h` (parse, serialize, clean a typed name, the sync decision).
  The main thread follows the save the other per-save files follow (`g_atSite` / `g_atSave`) with a new `SyncNames()`
  called each frame, without touching `LoadRadii` / `FollowSave` (thread G edits them): another site or save: read
  its file; a Save As or a new game's first save (the log's last event wrote that save): the names held go to the new
  save's file (the unsaved file is removed). Names set before the site is known are kept and written once it is.
  **A guest never reads or writes the file**: a guest's names last the session (the message says so).
  The game's own colour assignments never change: a name is a label on the colour, nothing else.
- **Rename** is a `MapEvent::NameColour` (area, name); `MapEdit` cleans it (trimmed, no control characters, 32 bytes
  at most on a UTF-8 boundary), stores and saves it. An empty name clears it (the colour's own name again).
- **Hide on the map = map drawing only** (`MapState::mapHide`, UI state the map keeps, per session; dropped on a site
  change). A hidden colour's lines, sticks, labels, grade bands, curves / bends, bank edges and ramp stretches are not
  drawn, its sticks cannot be hovered, clicked or box-selected, and NEW ROAD / NEW PAD do not snap or insert onto it
  (you cannot aim at what you cannot see). Hiding drops its sticks from a multiple selection and selects none when the
  selected stick is in it. **Unchanged:** the 0.5 m gap (the game's rule counts every stick), CHECK DESIGN, volumes,
  the proposed surface / contours / cut-fill tint (one surface of the whole design), the world overlay, exports.
  The legend row stays (muted, `map off`) so it can be shown again.
- **Lock / zoom / edit** reuse what exists: `MapEvent::LockColour` (per save, guest rules as now), `zoomTo`, and
  Select all = the colour's sticks as a multiple selection plus the active colour (locked: refused, greyed).

## Left out (extras for later)

- Names in exports (LandXML / csv feature names), the stick card or the world overlay labels.
- Map-hidden colours kept across sessions (map_window.txt or per save).
- Reordering, colour-to-colour moves, a separate dockable panel, hiding the proposed surface per colour.
