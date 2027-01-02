# Playtest runs

The separate [Apple Silicon M001 through M012 checks](https://github.com/SRP1612/dirttown-survey-design/blob/4348625e4acf3cbe872efafb3830cdba6a86c2ff/mod/macos/CHECKLIST.md) use the Mac loader, a disposable solo site and the Mac survey package. Record them separately from the Windows edition totals below.

Start with **map**. Each row groups cases for one recording by screen or setup. The first 13 rows form the solo queue. Choose the other rows explicitly when the right player, equipment or files are available. Loader and offline checks are shorter because they use separate tools. Split a row across sessions if the fixture, build or permissions change.

| Batch | Setup | Focus | Case IDs in run order |
|---|---|---|---|
| `map` | Solo | Map, layers and display | `map.navigate map.focus map.layers map.satellite map.legend map.measure display.units display.slip display.world display.labels` |
| `keys` | Solo | Keys, language and the on-foot wheel | `keys.rebind keys.commands display.language keys.radial keys.controller radial.target radial.actions radial.road radial.edit` |
| `select` | Solo | Select and inspect points | `edit.navigate edit.view edit.overlap edit.multiselect edit.pointmenu edit.identity edit.lock edit.rows` |
| `move` | Solo | Placement, movement and Undo | `edit.place edit.drag edit.movehere edit.addhere edit.moveall edit.deletegroup edit.clear edit.history` |
| `height` | Solo | Elevations and snapping to roads | `edit.height edit.offset edit.level edit.ground snap.surface snap.corner` |
| `draw` | Solo | Draw roads and pads | `draw.add draw.road draw.snap draw.offset draw.rectangle draw.freeform road.crossfall road.taper` |
| `pads` | Solo | Pad boundary, trim and copy | `pad.outline pad.trim pad.trim_equal display.pad_slopes bake.selected bake.whole pad.reload` |
| `profile` | Solo | Road profile and clearance | `road.grade road.ramp road.profile road.check road.vertical road.width road.sides road.crown road.vehicle road.lowboy` |
| `links` | Solo | Links, loops and junctions | `path.manual path.branch path.cap road.split road.continue road.loop junction.fork junction.pad junction.tangent` |
| `curves` | Solo | Bends, rings and banking | `curve.radius display.roads map.lines curve.loop curve.rings snap.ring snap.edge bank.angle bank.runoff road.section` |
| `bake` | Solo | Bake menu and road baking | `bank.strip bake.span bake.section bake.divide bake.switchback road.stage bank.bake bake.restore points.rehearsal` |
| `survey` | Solo | Survey and quantities | `survey.radius survey.original survey.retake survey.quantities survey.report survey.window survey.section survey.remaining survey.shading survey.daylight` |
| `files` | Solo | File picker and conversion | `share.files share.export share.project share.stakes share.copy share.selection share.conflict share.plant` |
| `projects` | Fixture | Save copies, reloads and source profiles | `source.switch project.draft project.conflict project.persistence source.file road.shelf` |
| `record` | Debug | Bookmark, dumps and timeline | `keys.card evidence.bookmark evidence.dump evidence.attachment evidence.timeline evidence.external` |
| `cab` | Player | Machine list, camera and calibration | `machine.choose machine.camera machine.inspect machine.calibrate machine.sweep machine.response` |
| `buckets` | Player | Loader and excavator buckets, dig passes | `machine.hold_bucket machine.lever_brake machine.bucket machine.limiter machine.coupler machine.passes` |
| `profiles` | Player | Vehicle profiles, loader trials and the temporary road | `machine.discovery machine.register machine.loader machine.loader_height machine.loader_follow machine.temporary` |
| `tracking` | Player | Tracking, Hold Grade and recovery | `road.tracking machine.tracking machine.track_target machine.pad_tracking machine.pad_passes machine.holdshare machine.coverage machine.interrupt machine.switchback` |
| `paired` | Two PCs | Sharing and paired checkpoints on fresh sites | `points.privacy points.copy points.edit points.history points.drivers points.paired points.coop tracking.coop bake.guest evidence.coop` |
| `coop` | Two PCs | Permissions, shared copies, road edits, baking and snapshots | `owners.permissions points.adopt road.coop bake.toolbox bank.coop bank.rebake design.auto design.sync design.sync.quantities points.undo` |
| `loader` | Loader | Complete menu and live survey | `complete.spawner data.coordinates data.terrain` |
| `offline` | Offline | CAD files and native fixtures | `share.preflight data.return pad.legacy` |

Use [the run sheet workflow](README.md#choose-cases-for-a-recording) to record results and update the private checklist. Read each [case](../CHECKLIST.md) before assigning it. A row sets the scope of a run, never authorizes an action.

- **Solo** uses disposable fixtures. Start with viewing and inspection. Restrict edits, settings changes, planting and Undo to the approved cases. Leave missing equipment or fixtures blocked.
- **Fixture** needs separate save copies and restarts. **Debug** combines a recording with its offline review. Reuse the map and world captures for the ZIP checks. The recording-off comparison needs its own session. Leave `evidence.external` open until a multiplayer host and guest can test the local helper.
- **Player** covers seats, machines and driving. Keep the temporary road on a separate empty fixture. `tracking.coop` and `points.coop` need a second player. Leave them open in a solo run. Stop on unexpected movement.
- **Two PCs** needs a host and guest. Keep the solo parts of the toolbox and rebake cases open until checked separately. Compare both perspectives before closing a case.
- **Loader** needs Complete for the spawner and a compatible loader for terrain sampling. **Offline** uses disposable inputs with the game closed. Record command output or fixture results in place of gameplay footage.
