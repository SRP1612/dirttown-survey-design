# Changelog

Public releases from 0.6.0 through 0.9.3.3 need Dirt Town Mod Loader 4.0.1 or later (4.0.5 recommended) on Dirt Town 0.2.0 build `25c710534b58` (2026-12-13).
The separate optional Nexus file `survey_design-0.9.3.3-staging3.zip` targets only staging3 `6b14b4017d86` (2026-12-17, Steam `27489676`) with Dirt Town Mod Loader 4.0.6.
0.5.0 and earlier used Mod Loader 3.0.0 on build `5c25db8fe242`.

## Next update (unreleased)

- **Change dig passes from the seat.** With tracking off, press **Alt+.** for the next pass or **Alt+,** to go back one. Existing installs get these defaults unless you assigned your own or something else uses them. The slip and **Passes** show only the keys you can use. Selecting an unrelated road prevents changing passes.
- **Check the next cut.** **Passes** shows the active and next targets, including a shorter last step. Open **Plan settings** to adjust depth or rescan. Jump straight to Rough or Finished grade without clearing the plan.
- **Find the pass grid.** **Passes** stays highlighted while you have a plan and explains how to restore a hidden cyan grid. On the bottom toolbar, **Depth** is now **Terrain depth**. Click it for **See-thru**.
- **Plan passes across a fork.** A tight bend beside a narrower leg no longer fails the scan. Select any road in the joined network to track it or change passes. If a fork still can't be planned, **Passes** names the road and gives the reason. Grade warnings don't block a plan.

## Windows beta · public 27535554 and staging5 27700264 (unreleased)

- **Keep one edition when switching branches.** From B034.20, the same Complete, Standalone or Plugin download works on either of these two game builds. Back up before switching. The stock blade full-down warning is public-only.
- **Grade a bend with the correct colour.** In Game stakes, select the corner, scroll down in Point and open More tools. Place Curve Stakes plants immediately. Read the count and skipped rings, keep [Guide] and check [Grading] in Dirt Town before driving. Undo once to remove the new stakes.
- **Brake a modded shovel on a slope.** With a Liebherr R 9800 or Komatsu PC7000 leaning to one side, S&D could mistake a bucket side wall or an outer tooth for the middle of the bucket. The limiter then stayed off while the slip said Excavator armed, and the Raise and Lower distances were wrong. S&D now works from the middle of the bucket. If it cannot confirm the middle, it says the limiter is off. Live testing is pending.
- **Read the updated guide.** Compare the before and after maps, hide straight links with Layers > Lines and read both edges of a road in Profile > Cross-section.

- **Keep a copy of a guest’s road or pad.** As host, open Elements, right-click a shared road or pad and choose **Copy to my project**. The owner must allow you to edit and agree to the copy. S&D cannot see their locks, so ask first. One Undo removes the copy and the original never changes. Joined elements cannot be copied. A live two-PC check is pending.
- **Sharing after a rejoin.** Leaving or reconnecting still turns your project sharing off. S&D now says so, keeps your guest project for that lobby and shows how to share it again. Everyone else sees you listed as Not sharing until you do. Live testing is pending.
- **Clearer Multiplayer menu.** Allow all to edit and Revoke all replace the all-players checkbox. Both act on the players listed at that moment. A new site says Save the game first under the disabled sharing box. An unlinked draft has its own message with Export.
- **Capture from a minimized test host.** A local helper's bookmark request can now make an F8 ZIP while Dirt Town is unfocused or minimized. Minimized screenshots leave out menus and overlays. **Alt+End** still needs the game focused. Live testing is pending.
- **Side slopes around pads.** World now shows where a pad’s cut and fill slopes meet the original ground, as it does beside roads. They appear in Everything and on the selected pad in Focus. Where a road joins a pad, the side slopes now follow the same seam. A road that ends just inside a pad no longer hides the slope on that edge. **Side slopes** beside Detail hides both. Quantities and tracking are unchanged.
- **Undo follows your shared edits.** In S&D points, Undo and Redo now include the edits you make to other players’ projects, in the order you made them. The owner’s PC reverses one only while it is still that project’s newest step. If it can’t, nothing changes and S&D says why before offering to skip it. A declined shared edit leaves your other steps alone, even at a limit of one. If the owner’s PC doesn’t answer within 10 seconds, S&D stops waiting, sends nothing again and lets you skip that step. Both players need this build. Live testing is pending.
- **Dig passes for pads.** Select a point on an S&D pad and choose **Passes > Plan passes** to cut it down in steps. No road or Road curves needed. The plan covers that pad only. To include an approach, select its joined road. If the button is greyed out, the panel now says why.
- **Optional driver labels.** On both PCs open the map, press Ctrl+Shift+F9 and tick Share driver labels this session. Zoom in to see player numbers beside matching machines. No test run or bake is needed. These labels never control a machine.
- **Before joining**, back up and use a disposable site without personal designs. S&D projects start private. In S&D points, press Ctrl+Shift+F9 on the map to share roads, pads and edits with connected beta players for this session. Driver labels and Game stakes Auto sync are separate.
- **Slow connections.** Shared Points eases off large transfers to a player who falls behind. Other players keep receiving updates. A new Steam connection requires a fresh exchange even if the player number stays the same. Adapted with permission from [smallloopworks](https://github.com/RaresKeY/dirt-town-mods/tree/af492dea406ed40c526b6dff4f880315b0585434/mods/multiplayer-optimizations).
- **Track together.** Use Ctrl+F6 to see who owns each road or pad. Track yours or a teammate’s with Hold Grade off. Only the owner edits it. Check the target again after edits or a disconnect. S&D removes shared designs when it detects a disconnect. A replacement in the same slot cannot inherit the selection or preview.
- **Bake your own road as a guest.** The road wheel and Ctrl+Num6 now open the S&D preview even when the matching game colour is locked. Check the permitted destination. You stay in Game stakes while the requests finish. If the host changes or the shared source disappears, remaining requests stop.
- **Guest baking is experimental.** With host permission, bake to an empty, unlocked Game stakes colour. Compare every PC before grading. Direct Steam connections may be needed between guests. Live testing is pending.
- **Shared roads show their owner’s width.** Map edges, cross-sections and vehicle clearance now match the road in the world when your default road width differs. Tracking and dig plans on a joined road stay on when someone edits a different road. Another player’s road no longer offers Lock, Unlock or Save road to shelf.

## 1.5.0.0 (2026-12-30)

- **Fit a bake beside existing stakes.** Start on a solo site. S&D can adjust the proposed edge stakes or extend the pad to leave the required 0.5 m (1.64 ft) between stakes. At a shared road point, the new row can move into the next section if there is no room to overlap. Your design stays put. Compare **Longer overlap** and **Shorter overlap** when both fit. Check the orange area and both colours’ grade grids before using Hold Grade.
- **Rebake a road in solo play.** If there’s no room beside its previous bake, the preview can offer to replace that pad. Check the colour and removal count before confirming. Leave a spare colour empty. Lock any colour you want to keep. One Undo in Game stakes restores the previous pad. Multiplayer baking cannot replace planted stakes.
- **Find a gravel track.** Turn on **Layers > Satellite** to see the ground materials beneath the contour lines. Adjust Ground opacity to bring the road edges forward. Open Profile and Bank diagram together and drag either chart to check both edges at the same station.
- **Ease into a wider leg.** Enter a **Taper** distance in Properties > Segment. Use a negative distance to start from the far end. On foot, use Road tools on the wheel to change each lane, width, grade and crossfall. The snap actions remain on the map and keys.
- **Edit the right point.** Cycle stacked points with Num3 or the wheel’s Select action. Right-click a road to inspect it, preview a bake or change a section. The Elements list keeps your search. Ramp confirmation follows the previewed endpoints. Offset and width edits respect your units.
- **See the pad through a cut.** Follow its outline above high ground, check the cut and fill colours and distinguish the selected pad from the one being tracked.
- **Check TARGET before pressing Ctrl+T.** Experimental tracking keeps your selection when it covers the blade. Otherwise it can pick the single road or pad under the whole blade and continue across one matching road end. Choose **Selected only** to restrict it. The blade can move immediately. Driving and multiplayer checks remain open. S&D points stay private. Use Game stakes for a common layout.
- **See the radius step in English.** The bend's radius buttons now show the amount, such as **+16.4 ft**. Version 1.4 still said Smaller and Bigger unless the game ran in Chinese.
- **Switch between View and Edit with one key.** Assign **Toggle View / Edit** in Controls & bindings. It has no default key. An existing Map edit shortcut now works both ways.
- **Find Cut / fill in Layers.** The toolbar has one fewer button, and the estimated autosave countdown is gone. The Unlinked draft warning still appears if a project cannot be linked to its save. Simplified Chinese hints now point to the Bake menu (烘焙).
- **Find duplicate shortcuts.** Controls & bindings names conflicting actions in red. Clear a single controller button without losing the others. Two identical controllers keep separate assignments when Windows reorders them.
- **Back up before upgrading.** Keep your save and S&D data together. A custom taper uses project format 16, which older versions cannot open. Targeting Dirt Town 0.2.0 on Steam public 27535554 with Mod Loader 4.1.7 in Complete. No new staging package is included.

## 1.4.0.1 (2026-12-28)

- **Dozer tracking.** Fixed two reasons a supported dozer could stay in guidance mode or refuse to start. S&D could lose track of loaded vehicle mods, and on blades made of several plates it could mistake the lowest plate for the centre. This addresses the “Cannot verify the cutting edge centre” error on the Komatsu D575A and similar blades.
- **More dozers can lift and tilt.** Try the Komatsu D475A and D575A, John Deere 850 P-Tier, Titan SD-575, Cat D11 Mining Dozer and itsfor’s D11 Carrydozer. Start on a flat test pad and check that manual input and float release tracking. The blade fix still needs a driving check.
- **Check your tracking key.** If **Ctrl+T** also moves a vehicle control, S&D names it. Rebind either control before tracking. S&D also tells you when a vehicle’s own script has stopped. Cat 24M v41 cannot track on the public game. Support for v42 still needs a drive.
- **Multiplayer tracking (experimental).** As host or guest, press **Ctrl+F6** to open your own S&D points. Select a road or pad, turn off Hold Grade and press **Ctrl+T** in your machine. You can also track Game stakes. The blade can move immediately. Tracking stops when you leave the seat or session.
- **Your designs stay on your PC.** Guests keep a separate project for each host and map, even when the host plays without S&D. Other players can’t see or track your S&D points. Use Game stakes for a common layout. Live multiplayer testing is still open.
- **Match your Steam build.** Use the base files for public 27535554. Under Optional Files choose staging4 for 27634278 or staging5 for 27700264. For staging4, choose Complete or Plugin. Standalone stays at 1.4.0.0 on that branch. Staging5 has all three editions. The staging plugin needs Mod Loader 4.1.7. On staging, watch the stock blade directly. Back up your save and S&D data together and try a copy first.

## 1.4.0.0 (2026-12-28)

- **Match your Steam build.** Use the base files for public Dirt Town 27535554. For staging4 (27634278) or staging5 (27700264), choose the matching branch and build number in the ZIP name. Each has Standalone, Complete and Plugin. The staging plugin requires Mod Loader 4.1.7. Test a copy of your save before switching branches.
- **Crowned roads.** Set **CROWN** in **Properties** on an S&D road so each lane falls from the survey line to its edge. Bends roll smoothly from the crown to their bank and back. A bend set to 0° keeps the crown, and **Check design** flags tight ones. Cut and fill, tracking and dig passes follow both lanes. Baking plants a third row of stakes along the crown, in up to 85 rows per colour. Projects that use it need this version or later. Check the preview before planting. A complete crowned bake and Undo still need a live check.
- **Widen one side of a road.** Set **LEFT** and **RIGHT** widths for a leg in **Properties** to add a passing bay or cut farther into a hillside. The points and the other edge stay where they are. Cut and fill for S&D points, tracking, junctions and bakes follow the new edge. Undo restores the previous widths.
- **Grade in two stages.** Use **Rough** for a wide first pass. It removes the crown from the working surface and keeps banks and one-way crossfall. Look for **ROUGH** on the map and in World. Switch to **Finished** and grade each lane separately. A straight blade centred over the crown can be on grade while its ends sit above the lanes.
- **Saved roads.** Save a finished road for later passes on this site, find a live copy or recover a recently cleared road without replacing other work.
- **Back up before upgrading.** Keep an untouched copy of the save and S&D data together. Older releases cannot open projects saved with uneven widths, crowns, custom crossfall or Rough grading. Use the same version when sharing a project.
- **Start fresh after deleting a solo save.** When Dirt Town reuses a slot and the game log confirms the deletion, S&D archives the old project and links your new design. In S&D points, use **File > Import > Recovery** to preview a draft or archive and add a copy.
- **What tracking supports.** Stock machines with their own tools, and modded dozers that use a standard Hold Grade blade script. All eight Cat D6XE versions and the JK K11 Giant qualify. Graders, scrapers, modded excavators and modded attachments are work in progress, and the slip and **Ctrl+F5** panel now say so.
- **Graders and scrapers (work in progress).** In solo S&D points, **Ctrl+T** controls lift and tilt on the DRM 140H, both Cat 24M v39 variants and the GH MG140 v88 without the front blade. On the 627F-style v63 and Caterpillar 657 v17 it controls bowl height only. The tool can move immediately. Steer and watch the cutting edge. Manual height or tilt input releases tracking. Check the slip for guidance-only setups. Grader easing and the scraper far-side warning still need live checks.
- **Mod Loader 4.1.7 in Complete.** The F10 menu includes veilednet's fixes through 4.1.7. If an older loader left F10 off by default, it turns on once. Turn it off again and it stays off. The plugin also works with a separate Mod Loader 4.1.7.
- **Bake a Rough pass.** The preview adds closer stakes where needed on climbing bends, sags and rolling banks. A pad that would cut the finished surface is refused.
- Assign the same action to multiple controllers. Each device has its own button and Clear control. Long device labels wrap in the bindings table.
- Right-click a road between points to inspect the segment, whole road or profile. In Edit, **Select entire road** picks every point on it. Properties groups linked point settings under Point, Segment, Road and Transitions.
- **Recently cleared** shows the source save, how many roads the last clear kept and what returns as Finished.
- **Set the crossfall of a straight leg.** Choose a one-way fall, level, a separate crown or the automatic road profile. Projects with a leg override require format 14.
- **Safer crowned roads.** **Plant in game** warns first when a road's crown or crossfall would be lost and points to the bake that keeps it. **Connect** refuses two roads with different crowns. **Curve points** keeps the crown. Tracking lifts a blade that straddles the crown so it does not cut it, and that height no longer sets off **BLADE HIGH** or keeps Hold Grade from handing back. Crowns stay visible with **Road curves** off, and **Check design** lists a crossfall the bends leave no room for. Check the preview before committing your changes.
- **Choose degrees or percent.** In **Settings > Units & HUD**, choose **Crown & bank units**. Enter a 2% crown or a 6% bank directly. Switching units keeps the road unchanged.
- **Calibration and Inspector.** Scroll long calibration instructions while keeping Skip axis, Review, Guidance and Close in reach. Automatic calibration displays binding lists as readable entries. Inspector keeps Close in place as samples arrive.
- **A second copy of a modded machine tracks like the first.** The game adds a number to repeat copies, which left them on guidance. This also covers a second delivered stock digging bucket.
- **Check controls before tracking.** Entering a vehicle no longer opens the calibration window. Press **Ctrl+F5** when you want it. Only debug mode still offers it on entry. The calibration panel flags a shared travel and blade input. Use separate inputs so driving does not release the blade.
- **See when the dozer blade is all the way down.** On a cut deeper than the blade can reach, the slip says so and suggests driving ahead with tracking on. On staging5 this message is limited to modded dozers whose lift S&D can read. Watch the stock blade yourself.
- **Native servo buckets.** With the game's digging bucket mounted on a supported carrier, S&D can show clearance while both tips are over the design. The operator controls the bucket.
- **Tracking says how far off the road you are.** If the blade is outside the selected road, Ctrl+T now gives the distance instead of only refusing.
- **Bucket limiter for the Komatsu PC7000 (work in progress).** After you calibrate its boom, stick and bucket, S&D can brake them near grade. Keep the bucket door closed. Tracking only brakes and never holds height. Not yet checked in the game.
- **Calibration ignores stops against the ground.** When a tool has no known limits, a sweep saves its travel only if both ends stopped clear of the ground and stayed clear until they were read. Ground probes can miss soil between rows. Otherwise the range is not saved and tracking stays off. Not yet checked in the game.
- **Cat D6XE calibration.** For Workshop 3855290306 revision 12-7268123333846727397, automatic travel is limited to blade lift and tilt. Angle, pitch and ripper stay manual. A steady verified selector can survive a brief wait before the first command. Changed controls or stale active input stop the sweep and log the first reason. Powered movement and stopping still need live verification.
- **Bake tight switchbacks.** Where one stake colour would join legs that run side by side, bakes and copied road points now split across as few empty colours as possible, up to five. The preview shows each colour in road order. If there are not enough, it tells you how many you need and plants nothing. S&D also catches some of these roads that it used to bake wrongly in one colour. Not yet checked in the game.
- **See a road from edge to edge.** **Cross-section** in **Profile** shows the left edge, survey line and right edge at any distance along a road, with each width, fall and height. Click or drag along the chart, or type a distance. It includes one-sided widths, crowns, banks and the rolls into bends, and it edits nothing. Not yet checked in the game.
- **Track a pad directly.** In solo S&D points, select a pad point and press **Ctrl+T**. Keep the whole blade inside the pad. Select a joined road to track its approach and the pad together.
- **Road drawing.** Open **Precision** for locks, Level, Reverse and offsets. Active locks stay visible when you close it. In **Properties**, open **Banking** or **Grade transition** to adjust a bend or smooth a grade change.
- **Check before replacing stakes.** If a destination changes after a preview, review it again before planting from a file or S&D points. This includes a height change or Undo that leaves the stake count unchanged.
- **Road widths.** Quantities, the earthwork report and Game stakes bake previews show the measured and drawn widths together when they differ. Existing settings stay the same.
- **Guest help.** The controls and Group owners panel explain which bend edits stay on your PC and which changes need a request to the host.
- **Check bends with your own vehicles.** The button beside **Layers > Vehicle** now lists the stock machines and every vehicle mod your game has loaded. Your choice sets the outline, turning circle, **R min**, bend warnings and swept path together, and it is remembered. If that mod is missing, S&D says so and uses the haul truck. Sizes come from the mod's files and still need checking against real driving.
- **Bind any S&D action.** Open **Map > Settings > Controls & bindings** to search every map, panel and radial action and assign a key, mouse button or joystick button. Changing one device keeps the others. **Ctrl+End** lists your active shortcuts. Page through it with **Ctrl+Alt+PageDown** and **Ctrl+Alt+PageUp**. Physical joystick buttons still need checking in the game.
- **Large projects.** The map does less work when drawing road edges and selecting many points. S&D also reuses terrain readings and project data while drawing and saving edits. The effect on frame rate in game still needs checking.
- **Hold Grade and S&D tracking together (experimental).** In the stock dozer, solo, S&D can move the blade on its road or pad and Dirt Town's Hold Grade everywhere else. The slip shows which one has the blade. **Hold Grade handover** in **Settings > Tracking & Bucket Limiter** sets how close the surfaces must be, from 5 to 50 cm or Off. It also applies when you turn tracking off, so Hold Grade is released if its surface is out of reach. The default is 15. Try it on a copy first.
- **Preview every bake.** **Ctrl+Num6** and **Bake bank** now open the Pads preview instead of planting straight away. Check the area, colour and stake count, then choose **Confirm bake**. **Bake road** is also on the wheel's second page.
- **How baking works.** The Pads menu explains preview, planting and checking in four steps, in English and Simplified Chinese.
- **Add a point where you stand.** Press **Alt+Insert** on foot to add to the road or pad you edited last.
- **More time to turn.** Set how long tracking waits for the blade to return, from 5 to 60 seconds, with **Coverage wait** in **Settings > Tracking & Bucket Limiter**. The default is still 5.
- **Hide the straight lines.** Turn off **Layers > Lines** to see curves and grades without the links between points.
- **Clearer machine markers.** Large machines are drawn closer to their real size on the map and the minimap zooms out to 2 km.
- **Road overlay fix.** Turning the camera close to an S&D road on rough ground could close the game while the cut and fill colours were on. Not yet checked in the game.
- **Returning to the game.** With a controller shortcut saved, S&D searched for controllers each time you switched back to the game, which could freeze it for a moment. Controllers now stay connected and S&D searches in the background. Not yet checked in the game.
- **Tidier messages.** Map notices keep clear of the legend and lower toolbar. An **Alt+End** bookmark no longer replaces the last bake result.
- **Steadier cut and fill colours.** Red no longer disappears under ground that still needs cutting, and nearby colours stay on when you turn the camera. Where ground is high, the colours lie on it. Not yet checked in the game.
- **Your own vehicles in the list.** **Layers > Vehicles** shows stock vehicles and the mods in your own game. A host's session mods stay out of it, and a mod you removed or moved no longer lingers after the game reads its mods again. Not yet checked in multiplayer.
- **Vehicles beside you stay on the map.** A stock machine parked next to you no longer disappears from the map and minimap when you zoom out. The machine you sit in now points the way it faces, or shows a red vehicle symbol if that is unknown. Not yet checked in the game.
- **Calibrate the K11 Giant v21.** Automatic calibration checks lift and tilt. Record angle and pitch manually. Earlier vehicle revisions keep their own measurements.
- **Read blade heights at a glance.** Calibration keeps each tip reading together and makes manual instructions and sweep results easier to read.
- **Know why a calibration stopped.** If automatic calibration is interrupted, a message now says why. Your saved ranges stay as they were and tracking stays off. Ctrl+F5 was checked on the stock dozer. Other interruptions were tested in simulation.
- **Group owners stay on.** If the rules file is busy, your last rules keep applying and S&D reads the file again by itself. If a save fails, the panel says so and keeps your changes until you leave the site. A mistake in a rules file edited by hand no longer opens a colour to everyone. Unclear rules allow only the host. The same now holds for a guest's imported copy, which used to be ignored if it had a mistake or could not be read. Tested in simulation only.
- **See each radius step.** The bend's radius buttons now show how much a press changes, such as **+3 m** or **-2 m**, instead of Bigger and Smaller. They follow your units and the bend's limit.
- **Clearer tips** for detail modes, cut and fill colours and see-through.
- **Safer guest edits (experimental).** Guests can no longer split a road, because an interrupted split could lose a stake. Ask the host to split it. If any guest edit stops partway, guest editing now stays off until you check with the host and reload. A stopped move names the stake that may be duplicated. A long freeze no longer stops an edit or bake whose stakes did arrive. Tested in simulation only.
- **Chinese preview.** The Undo step for a road baked in sections is now translated.
- **Smoother bucket limiter on slopes.** Moving the boom and arm together near grade could catch repeatedly and cut a staircase. Hard and Soft now ease arm and bucket movement back in instead of releasing it all at once. Tested in simulation only. Feedback from the cab is welcome.
- **AutoDump shortcuts.** Ctrl+F1 now toggles the experimental test road and Alt+F5 cycles the limiter. S&D moves the old Ctrl+F7 and Alt+F7 defaults once. If a replacement is taken, choose a free key under **Map > Keys F1 > Controls & bindings**.
- **Turn the bucket limiter off.** Choose **Off** to keep the grade readings without any braking. **Alt+T** switches between Off and your last braking mode. **Alt+F5** cycles Off, Soft and Hard. Neither starts or stops tracking. Rebind them under **Map > Keys F1 > Controls & bindings**. Hard is still the default.
- **Updated K8 and PC900 packs.** S&D recognizes K8 v32 and the PC900 v114 quick coupler with its dig and grade buckets. Automatic calibration on the K8 now covers lift and tilt only. Record angle and pitch manually. Not yet checked in the game.
- **Blade height on modded graders.** F8 recordings in calibration now read parts that slide, such as the blade height and sideshift on the Cat 24M. There is no automatic calibration for it. Checked against recorded game data only.

## 1.3.0.0 (2026-12-24)

- **Place stakes as a guest again (experimental).** The host can run plain Dirt Town. Ask for a backup and a colour. Choose Game stakes, turn off File > Auto sync, close any shared view and use Edit. Try one stake and check it together. Simulated placement passed. Live multiplayer confirmation is pending.
- **Check before retrying.** Interrupted moves can leave duplicate stakes. Interrupted road splits can leave a stake missing. Stop and check both PCs before retrying. Esc stops remaining requests. Accepted changes may stay. Width and banking stay local. Guest imports require empty permitted colours. Keep the map open during a guest bake.
- **Preview a trailer turn (experimental).** Choose Layers > Vehicles, pick a compatible trailer and flip the route. Watch the inside wheels and road edge. Leave extra room. The estimate still needs a driving comparison.
- **Find your bearings.** Zoom the minimap with Ctrl+= and Ctrl+-. Check machine locations on the map. Vehicle profiles are detected at startup. Wheel loader height and follow trials are experimental and solo only.
- **Smaller downloads.** Get the English PDF separately from the website. Getting Started includes seven short clips. Back up the save, settings and projects together before upgrading.

## 1.2.0.0 (2026-12-22)

- **Earthwork report.** Open **Quantities > Earthwork report** on the map for cut, fill, estimated metric tonnes and how much to bring in if you can reuse the cut. Choose **Whole project** to see **On grade %** for each road and pad. To plan a delivery, click one point, Ctrl+click a second on the same open road and choose **Road section**. Drag the report aside and keep using the map while it is open. Double-click its title to collapse it.
- **Quantity checks.** Refreshing the same design keeps the original survey fixed, and missing original readings stay missing. **Quantities** shows survey coverage, measurement age and how many sampled spots have changed beyond your tolerance since the last Remaining measurement. Unavailable readings are reported separately.
- **Clearer road views.** After Lines only, press **Ctrl+F2** once for the yellow centreline and again for the centreline with the cut/fill ribbon. Both hide the straight lines between stakes. The next press returns to Focus.
- **Follow the host’s design on Steam (experimental).** Use Game stakes and the same S&D version on each PC. **Ctrl+M > File > Auto sync** starts on and picks the design up again after a guest reconnects. Downloaded custom maps work when the guest's folder name differs from the host's. Check **Design view MATCH** and the revision, then **Ctrl+G** for your colour permissions. Wait for matching **Original HOST** codes before comparing original quantities. Opening or exporting a manual snapshot pauses sync. Manual snapshots can still report a site mismatch.
- **Host moves and heights reach guests.** While hosting, moving stakes, changing heights, Move All, ramps and Undo in S&D now send the changed colour to everyone, with or without the mod. Before, guests kept the old stakes until that colour was next edited with the game's own stick tool.
- **Host road edits after autosaves.** A routine autosave should no longer block changes to road width or Unlink. Changing saves can still pause edits.
- **Bake long roads across colours.** Select one road point or the ends of a section and choose **Auto subdivide** under **Pads**. Review the colours and stake counts before planting. Adjacent pads overlap slightly at the joins. One Undo removes the batch.
- **Bake through tight bank changes.** A road that rolls into its bank over a few metres can now fit where 1.1.0.0 refused it. Stakes stay at least 0.5 m apart and your road is unchanged. If the bank is still too steep to fit, the message names the leg and the point where Bank needs lowering.
- **Switch to Edit from a bake preview.** In View, the preview offers **Switch to Edit** instead of a disabled Confirm bake. The preview stays open. Choose Confirm bake separately to plant.
- **Clearer orange shading.** The preview explains that orange is extra ground the game may grade inside bends and that you can still confirm. Red text is kept for bakes that were refused.
- **Start roads and pads from Add to.** In S&D points, **Add to > New road** and **New pad** open the same draft tools as **Draw**. Choose an existing element to add individual points.
- **Measure before cutting.** Use **Measure** in View or Edit to check rise and grade between two points or follow the length of an entire road, including a loop.
- **Check a group before moving it.** Shift-drag left from empty ground to add points or right to replace the selection. Review numbers and heights under **Properties > Selected points**.
- **Find your road from the cab.** **Ctrl+Shift+Home** cycles the survey slip through Full, Lite and Minimap only. The earlier **Ctrl+Shift+End** default moves if the new shortcut is free. **Ctrl+Home** hides or restores the slip. Check **Ctrl+End** for your bindings.
- **Small screens.** On foot, the Full slip now shows current quantities and warnings above the selected point so you can read the last slope warning without scrolling. When space runs short, the hint shows how to hide quantities or return to summary. If the shortcut is unavailable, it points to the map.
- **Check a modded tool in solo play.** Use **Ctrl+F5** while parked to register a setup or review its tracking support. Automatic calibration and boom tests move the tool. Keep clear and use a disposable site. **Ctrl+F5** stops a sweep. **Esc** stops a boom test.
- **Simplified Chinese preview (简体中文试行版).** Open **Settings > Units & HUD > Language (pilot)** and choose **zh-CN** for the map, survey slip, Earthwork report and notices. English remains the default and appears for untranslated text or missing characters. Feedback is welcome on [#51](https://github.com/SRP1612/dirttown-survey-design/issues/51).
  在地图中打开 **Settings > Units & HUD > Language (pilot)**，选择 **zh-CN**。如需切回英语，请选择 **设置 > 单位与 HUD > 语言（试行） > en**。欢迎反馈翻译问题。

For Dirt Town 0.2.0 public build `8bc760ee0dcf` (Steam 27535554). Complete includes Mod Loader 4.1.1. Close the game, back up saves, survey data and settings together and try one edition on a copy. Keep the old DLL for rollback. Check **Ctrl+End** after upgrading. Auto sync and solo machine tools are experimental. A zero ground-change count can miss narrow strips, so refresh after each pass. The optional Simplified Chinese guide is a partial translation.

## 1.1.0.0 (2026-12-21)

- **Shape a pad around a road.** Draw a notched outline in S&D points. Add a point more than 1 m inside to raise or lower the middle without changing the edge. Diamonds mark interior points. Switching to the hull and back preserves the outline. Older pads keep their hull until you choose Outline. Game stakes fill notches, so check the bake preview.
- **Edit roads on foot.** Open Road tools on the radial menu to adjust width and bends. Choose where new points go or split a leg. To ground sets one point to terrain height. Level is on the Road tools page and changes the whole element. To road picks up the design height, including outside sharp corners. Bend limits now account for the closing leg of a loop.
- **Copy between Game stakes and S&D points.** Use File > Import in Game stakes to copy colours into a project or plant up to eight designs. Preview warnings before replacing stakes. Conflicting heights at the same location block planting. Undo reverses a confirmed plant.
- **Grade a road with friends.** Preview a whole road or just a section and bake it to a free game colour for Hold Grade. Orange shows extra ground the game may grade inside a bend. Choose Edit to confirm. The preview reports how much of the pad S&D displays. Pad max edge only affects S&D. Hold Grade uses the full game pad. The bake is a copy. Watch for a warning when changing the source road in the same session.
- **Check tight bends before planting.** If generated stakes are too close, choose Show on map to locate the pair. Try a shorter section or ease the bank. Radius and Bank are unavailable at road ends without a bend.
- **Share a design snapshot (experimental).** Send a .sdsync file to guests on the same site so they can see your curves and banking on existing stakes. The view is read-only. Check MATCH and the revision, then send a new file after edits.
- **Inspect without editing.** Switch from View to Edit before making changes, importing, confirming a bake or undoing on the map. Right-click empty ground to cancel an active tool, then clear the selection. Right-drag still pans.
- **Find selected points.** A yellow crosshair and ID stay visible through scenery. Crowded world labels hold their positions and give the selected point priority. Right-clicking a row keeps Elements open. Use Display colour to distinguish roads and check the code when colours repeat. Choose a radial mouse preset in Change keys.
- **Switch machines in solo play (experimental).** Park and stow Grade Sticks. Alt+V opens the list, Alt+PageUp and Alt+PageDown cycle machines, and Alt+Home returns to the previous machine. Switching ends S&D tracking. Alt+I opens Machine Inspector to review controls and F8 measurements.
- **Follow the edge of a road.** The blade tip allowance now uses the larger of the machine allowance and one third of the local road width. Experimental solo tracking handles brief gaps better. Turn off game Hold Grade before arming S&D tracking.
- **Troubleshooting.** F8 includes extra details for comparing host and guest reports. With optional debug recording enabled, release Alt+End to bookmark a problem and request a dump. Review screenshots and logs before sharing privately.

Requires Dirt Town 0.2.0 public build `8bc760ee0dcf` (Steam 27535554). Complete includes Dirt Town Mod Loader 4.1.1 with F10 enabled on fresh installs. Existing menu settings still apply. Close the game and back up saves, mod settings and survey data together. Test on a copy. Install one edition and keep your previous DLL for rollback.

## 1.0.0.1 (2026-12-20)

- **Joystick and controller shortcuts.** Open Ctrl+M > Keys F1 > Change keys to add a spare button or D-pad direction alongside a keyboard shortcut. Try **nearest stake** and **follow curves**. Hardware support is experimental. Dirt Town can still use the same button.
- **Simpler installation.** Standalone and Complete now ship without installer scripts. Close Dirt Town, extract the ZIP and copy only `version.dll` beside `dirttown.exe`. S&D creates its folders. If the DLL already exists, stop and follow `README.txt` before updating.

Requires Dirt Town 0.2.0 public build `8bc760ee0dcf`. Back up saves and mod data before updating. Existing keyboard shortcuts still work. [Controller setup](https://srp1612.github.io/dirttown-survey-design/GUIDE.html#joysticks-and-controllers).

## 1.0.0.0 (2026-12-20)

- **Install one edition.** Pick Standalone for S&D alone or with Steam Workshop mods. Pick Complete if another mod needs Dirt Town Mod Loader. Both include every S&D tool. [Install or switch editions](https://srp1612.github.io/dirttown-survey-design/GUIDE.html#install-steps).
- **Try a second layout.** In solo play, use the map buttons or press Ctrl+F6 to switch between Game stakes and experimental S&D points. Your wooden stakes stay in place. [Watch the switch on Flower Hill](https://srp1612.github.io/dirttown-survey-design/#project).
- **Fit a haul road to a yard.** Draw a separate S&D road, end it inside a pad and use Join pad. Check the approach in Profile. Shift+click a trunk point with Snap on to start a branch.
- **Upgrading from 0.9.3.3?** Back up the save, mod, INI and output folder together. Check Map > Keys F1 > Change keys before driving. Numpad . and Numpad + can remain active for the key card and tracking. The new defaults are Ctrl+End and Ctrl+T.
- **Excavator shortcuts.** On first run, S&D moves the old Ctrl shortcuts for the slip, key card, detail, world overlay, original ground and import when the old key matches and the new binding is free. [Check the six changes](https://srp1612.github.io/dirttown-survey-design/GUIDE.html#upgrade-from-0933).
- **Dig passes** let you work down to finished grade on an S&D road and its joined surfaces. Plan from current ground or set a starting offset. The cyan grid shows the active pass. Quantities use finished grade.
- **Experimental bucket limiter.** Choose Hard or Soft for the stock digging bucket or a supported fixed bucket. Swing outside to dig out a rock and you can return below the surface. When the stock bucket shows BELOW GRADE, raise the boom manually. Supported fixed buckets can also follow grade.
- **Experimental dozer tracking** uses Ctrl+T on a selected S&D road in solo play. Stop with the blade over the road and game Hold Grade off. The blade can move immediately. Switch tracking off before pausing and check OFF on return.
- **Game stakes** can follow a manual path in the map and overlay. Connect two branches of one colour. Set a whole road to 8 m, then narrow just the last leg to 5 m. Game Hold Grade follows the game's order.
- **On foot**, stow Grade Sticks. Tap R to select. Hold right mouse or R for the radial menu and scroll over a setting to adjust it. Hover Move to preview the new position.
- **Road overlay** shows the worked lane separately from its shoulders as dirt moves.
- **Tool calibration** opens with Ctrl+F5 in a solo seat. Fixed buckets need no attachment check. For optional F8 measurements, record rest before moving the tool. Each F8 capture exports a game dump.
- **Compatibility.** Requires Dirt Town public build 8bc760ee0dcf (Steam 27535554). Complete includes a port of Mod Loader 4.0.6. Use the station for deliveries. The F10 spawner is unavailable. The separate plugin needs an updated loader.

- **Find your roads and pads.** Name and search more than eight elements in one solo project. Click a shared position with placement off to cycle through its points. Each source has its own undo history.
- **Connect explicitly.** Use T fork or Via to blend a branch into a trunk, or adjust a pad approach in 5 m steps. Baking a project road creates a read-only strip. Share solo projects as `.sdpoints` or Game stakes as `.dtdesign`.
- **Edit S&D roads.** Connect ends, close loops, unlink points and split a leg. Set whole-road and individual leg widths, snap to curves and edges, and grade a stretch. An unlinked project shows a save reminder on the map.
- **Use a fresh Save As name.** The project and colour names follow a fresh slot. Existing destination projects and source choices are protected. Check for Saved project before leaving. If the linked file changes outside the game, an edit can be cancelled to protect it. [Upgrade and recovery](https://srp1612.github.io/dirttown-survey-design/GUIDE.html#upgrade-from-0933).
- **Startup folders** are ready at the main menu. You can put designs in the import folder before loading a site.

- **New road** previews the links Dirt Town will plant and warns when automatic ordering differs from your drawing. Grade previews account for game stake height steps. Widths taper around loops and bank transitions blend even where curves meet.
- **Place stick** uses left-click on open ground after choosing a colour under Add to. Right-click or press Ctrl+D to stop. Select a stick and press Delete to remove it.
- **Map tools** include a bottom toolbar, exact height entry in the movable Properties panel, stake counts by colour and rotation for two-corner pads. The key card shows controls for the active source. Older preview settings may keep V for the radial, which can also trigger Look behind.
- **Undo and redo** report missing stakes and partial changes. Undoing a deleted branch restores its road connections and widths.
- **Bank** takes an angle from 0° to 45°. Old files store cross-slope percentages. Values above 30% now survive reloading Game stakes. Step down from manual zero to restore automatic or default banking. Radial grade break edits stop at the usable length.
- **Earthwork** shows remaining cut, fill and completion with Ctrl+B. Use Ctrl+Shift+B to compare the original quantities and net balance. Check for gaps in the footprint and side slopes before relying on totals.
- **Playtest recording** checks queued F8 taps and records the active source, selection, radial target, Move destination and controller state.

Independent projects, blade tracking, banking, smoothing, baking, loop roads and multiplayer permissions are still in testing.

## 0.9.3.3-staging3 (2026-12-18, optional staging3 build)

- **Dirt Town `staging3` (`6b14b4017d86`, Steam `27489676`) support** (requires Dirt Town Mod Loader 4.0.6): ported ground height, terrain grid rectangle (`site + 0x39F0`), render camera (`site + 0x356A0`), stick object (`areas` `+0x40`), machine grade-hold/offset fields (`+0x30`), `gamefn`, `bladehook` (6/6 sampler + 3/3 Nearest + GradeReadout handoff), `mpowner`, and `world_depth` (18 SDL3 GPU thunks, 5 render hooks, pipeline `renderer + 0xCF8`).

## 0.9.3.3 (2026-12-18)

- **World overlay depth testing (#25)** hides world overlay lines and posts behind terrain and vehicles by default (`world depth = on`, `Ctrl+Shift+O` toggles depth-tested vs. see-through).
- **Survey slip redesign & S&D Contour Tracking (#18)** keeps the HUD slip compact (moving secondary status into Map > Survey), adds a collapsible **`[+] MORE POINT INFO`** section, and adds an **S&D Contour Tracking** indicator circle (green = On/Following, orange = Off, red = `OFF PLANE` only when On and an active blade contour hold deviates > 15 cm).
- **Map Edit & Keybinds (#17, #19, #20, #21, #22, #23, #24, #26):**
  - Added in-map Keybinds panel (`Keys`, `F1`, `?`), `Add to: None` toggle, and rebound map cancel/deselect from `Esc` to **`Ctrl+D`** so it never opens the game's pause menu.
  - Made the superelevation Bank diagram resizable (size saved) and kept it clear of the selection card.
  - Shown live `Num5` manual height entry inside map mode, and made empty Enter after `Num-` cancel cleanly instead of showing `"" is not a number`.
  - Fixed File menu bounds, added Share/Import folder switcher + Refresh/Open/Close on Import, showed export confirmation toast inside full-screen map, and added `loop <colour>` round-trip to `.dtdesign` export/import (with `Ctrl+Num7` workaround note for older exports).
  - Added `Follow road` button in Map > Display and `(manual - Ctrl+R-click: follow road)` tag on the vehicle overlay after manual `Ctrl+wheel` rotation.
- **First Person UI (#27)** keeps First Person stick targeting/yellow circle and the world overlay selection circle + label above ground when a stake's base/mark is underground.
- **Grade break transitions & banking (#28):** raised max bank to **84% (~40°)** with degree readout, added toggleable **`bank auto transition` (`Smooth bank entry: ON / OFF`)** for smooth flat-to-bank ramp-in, rendered proposed vertical transitions on the Map (teal), 3D World Overlay (cyan), and Road Profile, and expanded Vertical R / Grade Break tooltips.
- **Overlay steepness thresholds (#29)** updated default grade bands to **15% OK / 25% max**.
- **Road precision** lets you type a bend radius or signed New Road grade and choose Auto, transition length or vertical radius at each grade break.
- **Road editing** lets you grade consecutive sticks from the lowest stick number, split a road into two colours or start a branch from a segment.
- **Undo and redo** now cover bend radius, bank, grade overrides and loop edits.
- **Design sharing** carries grade overrides and pad trim settings. Import keeps local trim settings unless you choose to apply the shared settings to all pads.
- **Nearest grade hold** blends overlapping road heights and eases onto pads at shoulders and open road ends. Select a fixed colour to follow one design through a crossing.
- **Trimmed pads** soften the slope within 1 m of a shared triangle edge. Removed triangles no longer contribute to the surface.

## 0.9.3.1 (2026-12-16)

- **On-foot radial menu** now lets you adjust Height, Radius or Bank repeatedly. Hold Mouse3 (middle button) or Mouse4 over a stick, point to a setting and left-click to increase or right-click to decrease. Releasing after a click adds no extra step. For a single step, release over the setting without clicking. Hold Shift to decrease it. Radius and Bank changes cannot be undone.
- **Stick selection** now works with a tap of Mouse3 or Mouse4. Ctrl+Mouse3 or Mouse5 clears the selection. Shift+Mouse4 no longer cycles through nearby sticks.
- **Map controls** now group tools under VIEW and EDIT. In EDIT, use DRAW to start a road or pad and MORE to clear sticks. FOCUS hides the toolbar, legend and panels while keeping your tool active. Tab toggles FOCUS when the map has keyboard focus and still cycles snaps while drawing.
- **Illustrated guide** adds examples of the radial menu, bend banking and grade transitions.

## 0.9.3 (2026-12-16)

- **Bend banking** now accepts 0 to 30%. Select a bend on the map, type a value in BANK % and press Enter. The buttons and shortcuts adjust it by 0.5 percentage points.
- **Experimental grade smoothing** rounds crests and dips on straight and curved roads for grade hold and the grid. With live sticks, road curves and blades follow curves enabled, the defaults are a 30 m vertical radius and a 6 m maximum transition. Set either to zero to switch smoothing off. Stick heights and pads stay unchanged.
- F8 logs more detail about how Nearest chooses a road. In-game checks and picture review for this patch are deferred.

## 0.9.2 (2026-12-16)

- **Pad previews** compare the ground at the cursor with the proposed corner height. A level pad now shows where you need cut or fill before you plant the corner.
- **Ramp grades** follow the direction from the first marked stick to the second. Reversing the marks reverses the sign and keeps the same finished heights.
- **Quantities** now switches between the summary and detailed slip with **Ctrl+Shift+B** while quantities are on. Bank edge heights show tenths of a centimetre.
- **Map controls** make disabled buttons easier to spot, keep words together in tooltips and show a clear Unlock command for locked colours.
- **Illustrated guide** adds Flower Hill examples for selecting a colour, checking a pad corner, tracing grade warnings and reading a side slope.

**Testing:** The live examples were recorded on 0.9.1. The packaged 0.9.2 in-game checks and human review are deferred. Closed loops, banked curves, blade following and multiplayer permissions remain experimental. A single long file I/O stall during recording is still under investigation.

## 0.9.1 (2026-12-16)

- **Ctrl+Z** now undoes stick edits and **Ctrl+Y** redoes them with the map open or closed. Ctrl+Shift+Z also redoes when the map has focus. Updating from 0.9.0 moves an undo key still on the old Numpad 0 to Ctrl+Z once (a toast says so). Press Numpad . to check your bindings.
- **Snap to ground** sets each selected stick to the current ground beneath it. Choose **To ground** in the selection panel or **Snap to the ground** in a stick's menu. One undo restores the whole group. Locked colours are protected and missing ground readings are reported.
- **Right-click on the map** cancels an unfinished NEW ROAD or NEW PAD drawing or exits MOVE ALL. Backspace removes just the last point. In EDIT, right-clicking empty space still adds a stick.
- The map toolbar's **Cut/fill** button colours the design red for cut and blue for fill.
- Right-click a cycling control to step backwards through options such as grid spacing, pen colour and tolerance. DRAW closes after you choose Edit, New road or New pad.
- Quantities now turns on volumes when you press Refresh. COMPLETE shows the percentage within grade tolerance. Changing tolerance refreshes the results without repeated log entries.
- CHECK DESIGN now flags banks over 10% for review.
- Settings now use toggles for road curves and blade following, plus dropdowns for volume units, HUD corner and design vehicle.
- Fixed numbers splitting across lines on the slip, stray "No stake selected" messages and tooltips covering the PROFILE and CHECK DESIGN panels.
- Expanded the illustrated guide with survey and map walkthroughs, updated screenshots and an HTML edition.

## 0.9.0 (2026-12-15)

The new features still need in-game testing. Try them on a copy of your save.

**Upgrading from Nexus 0.8.1?** This update includes the 0.8.2 and 0.8.3 changes listed below. On the map, **Ctrl+click** now selects sticks. Use **Ctrl+Shift+click** to mark a ramp. Blades follow curves by default unless you already saved that setting as off.

The detailed guide and tutorial videos are still in progress. See the [key reference](docs/KEYS.md) for controls.

### Map and editing

- The toolbar has FILE v, LAYERS v, QUANTITIES v, DRAW v and RAMP v drop-downs.
- NEW ROAD and NEW PAD draw roads and level, sloped or offset pads. Snaps include ends, sticks, midpoints, centrelines, edges, curve rings, perpendicular, parallel and grid. Tab cycles candidates; Alt temporarily disables snapping. Placement shows a live readout and locks. Each completed drawing is one undo step. NEW ROAD also has Ctrl+click (a point on the drawing), Shift+click (a stick on an existing road), Level, Reverse and Offset left / right (a parallel copy, 3 to 20 m); NEW PAD has Turn - / + (5 degree steps) for a two-corner rectangle.
- Map detail has Low, Normal and High levels, less clutter by default, terrain fade while editing and less work for hidden layers.
- Remaining cut and fill compares current ground with the design alongside the original baseline, for the site or selected colour. It needs Ctrl+B first; the slip's volume rows are now ORIGINAL CUT / FILL / NET, REMAINING and COMPLETE. Grade completion reports the share within a configurable tolerance (3 cm by default), with an unfinished overlay and missing coverage reported separately.

### Selection and undo

- Right-click a colour in the map legend to rename it, select all its sticks, zoom, lock it or hide it on the map or in the world. Names are saved per site (for guests, only for the session). Hiding a colour on the map also prevents picking and snapping to it there. Design checks and volumes still include it. Double-click a name to zoom without changing the active colour.
- The map window has a full-screen button beside the X, and remembers its size, place, full screen and folded legend between sessions (`map_window.txt` in the output folder). A place saved on a bigger screen is fitted onto the current one. Click the legend's COLOURS header to fold it away.
- A status bar at the right end of the line under the map shows the grade at the cursor (design, or ground off the design, coloured by the grade settings), what snapping will do, and the tool in use (VIEW, EDIT, MOVE ALL, NEW ROAD, NEW PAD).

- **Select several sticks on the map:** **Ctrl+click** adds a stick to the selection or takes it out; **Shift+drag** on the
  empty map draws a box (with Ctrl: added to the selection); Esc drops it. Sticks are named by colour and id, so an
  edit or a rebuild never loses them. *Ctrl+click used to mark the ramp: that is now **Ctrl+Shift+click**, or the
  RAMP buttons, or the right-click menu.*
- **Selection panel** (right side of the map, only with something selected): a single stick's height (+-1 m and the
  edit step), bend radius and bank, level colour, ramp from / to, delete, zoom; several sticks: raise / lower,
  nudge 0.5 m, level to the first or the mean, delete (click twice within 3 s), zoom. In EDIT, dragging one stick of
  a selection moves them all. A batch move keeps the game's 0.5 m gap to the sticks outside the batch and is refused
  as a whole (naming the stick) when it would break it.
- **Right-click a stick** for its menu: start / end a ramp, raise, lower, level, delete, zoom to, select none.
  (With VEHICLE on and EDIT off right-click still pins the vehicle: Alt+right-click for the menu.)
- **Undo and redo with names:** every step is labelled ("Move 5 sticks (Red)", "Clear All", "Ramp G3-G9") and the map's
  UNDO / REDO buttons show the next one (Ctrl+Z, Ctrl+Y, Ctrl+Shift+Z with the map focused). Redo puts back what undo
  took, including deleted and planted sticks, and is cleared by any new edit or another save. A batch edit is one
  undo step.
- **Ramps, marked versus applied:** a marked range is drawn dashed with "press Num/ to ramp" and an APPLY RAMP button;
  once the sticks between its ends are on the line (read back from the game) it is solid with a check mark and its
  grade. Every stick the ramp would move is labelled with its change. When any would move more than 3 m the first
  Num/ or APPLY only shows the plan; the second one (within 20 s) applies it.
- Radius and bank changes are not on the undo stack.

### First-person target and radial menu

- Mouse4 selects the stick in view; Shift+Mouse4 cycles candidates and Mouse5 selects no stake (like Numpad -). Hold Mouse4 for a radial menu with raise, lower, radius, bank, move here, level, ramp and delete actions; Shift on Radius or Bank lowers it.

### Settings panel and onboarding

- The map settings panel edits supported settings with typed values and Enter to apply. The slip shows map and keys hints until the map is first opened each launch, and warns when Num Lock is off.

### Check design

- CHECK DESIGN reports design problems and advisory vehicle limits, including road connections and bends too tight to fit. Click a finding to select its stick. Vehicle limits are advisory. It keeps 40 findings of each type and counts the rest.

### Profile and ramp stretches

- PROFILE shows original ground, current ground and proposed heights along a road. Select a stick from the chart and edit heights with undo. With road curves on, chainage is the arc length along the curved road (a loop returns to stick 1; a tie to another road can add a stretch before the first stick or past the last); with curves off it follows the straight chords.
- Applied ramp stretches are kept per save in `<save>_ramps.txt`, shown on the profile and marked when edited since application. The next ramp starts from the last TO. A loop ramp does not cross the seam.

### Import preflight tool

- `tools/dt_preflight.py` checks a design before import without changing it. It writes a report only when `--report` is requested. Sample designs are included.

### Loop roads

- **Loop roads** *(experimental)*: **Ctrl+Num7** makes the selected stick's road a closed loop. The game links a
  road's sticks from the two farthest apart, so a ring of sticks in one colour used to cut across the middle or
  veer off. A loop is linked by the mod instead, in placement order, last stick back to the first (a crossing order is tidied first),
  with a curve at every stick. With blades follow curves on, the machines grade to the loop. **Ctrl+Num7** on a
  loop tidies the order to the shortest way round (twice within 4 s: an ordinary road again); **Ctrl+Num1** swaps
  a stick with the next one. Moving sticks never re-sorts a loop. A stick added later goes
  between its nearest neighbours on the loop. Kept per save (`<save>_loops.txt` beside the curve radii).
- Loops and the Wave 1-4 tools: CHECK DESIGN checks a loop's closing leg and every stick as a bend, and looks for no
  road ends on it; PROFILE runs round to the first stick again; New Road won't continue a loop's colour (it has no
  end) and snaps to its closing leg; a ramp on a loop needs RAMP FROM / TO. A locked colour refuses the loop keys.
- **Blades follow curves is on by default:** the game's grade-hold button alone now follows the mod's curves,
  banks and loops; **Numpad +** switches back to the game's straight lines between sticks. A saved `off` in
  `mod_configs\survey_design.ini` still wins: set it to `on` there (or press Numpad +).
- **Road edges along the whole road:** the edge lines (each in its cut / fill colour) now run along straights on roads of three or more sticks too,
  not only over banked curves, on the map and in the world.

### Fixes from reviews

- Lock or unlock a colour by right-clicking its name in the legend, or from a stick's right-click menu. Locks prevent edits and are kept per save in `<save>_locks.txt`. The legend shows a padlock and LOCKED, including for empty locked colours.
- Guests (not the host) can no longer change a bend's radius or bank: those keys and the radial menu items are host-only, like the other edit tools.
- Failed multi-stick planting rolls back without disturbing undo or redo. Radial picks resolve the stick again, and mod keys do not fire while ImGui text input is active. Changing the design vehicle setting clears the button selection.
- Original cut and fill waits for capture; when no original snapshot is available it falls back to current ground; remaining volumes account for missing coverage. Snaps check join angles and are dropped if placement locks move the point away.
- Loop order is kept while a load settles and through undo and CLEAR. The closing leg is drawn, profile stretches start at R1, loop data comes only from the save, exports contain each stick once and cross-slope wraps the seam. Loop keys respect edit permissions. Loop toggles are not undoable.
- The game's ImGui context is bound before each frame's update, addressing a possible first-frame crash after loading.

### Play-test evidence and hitch log

- With `playtest mode` set to benchmark, record or guided, frames over 100 ms record the mod's per-layer and per-hook costs as hitch events under `evidence\` (the first 600 of a session). The evidence review lists spike frames. Play-test mode is off by default.

### Under the hood

- `async save io` (default **off**, experimental): the mod's save-related file writes (radii, banks, loops, ramps, colour locks, the map window, the original ground) and the game-log polling can run on background threads, with writes through a temporary file and flushed soon after the game saves, when the site changes or you return to the menu. Not tried in game: leave it off until you have.
- The mod now sorts pad sticks by position before triangulating, as the game does. Placing the same four corners in a different order no longer changes which diagonal the mod uses. The map samples the proposed surface one row at a time within a time budget. In-game comparisons of pad heights, cut / fill and volumes are still pending.

### Included changes from 0.8.3

- **The grade hold stays on a curved road (Nearest):** with the hold set to Nearest, the game picks the colour of
  the nearest *stick*, so on a road with sticks far apart the hold jumped to a pad beside it (a dugout's level)
  even with the blade on the road. With blades follow curves on, the blade on a curved road (within road half
  width + 1 m of its centreline) now keeps that road; off the road (in the dugout) the game's choice stands.
- **Playtest mode** (`playtest mode`, default off): `benchmark`, `record` or `guided` keep a local testing
  journal, details with each F8 capture and frame timings; `guided` adds an in-game test panel. For testing only.
- **Sticks keep the game's 0.5 m gap when moved:** a map drag or move here (Num4) that lands closer than 0.5 m
  to another stick (any colour) is pushed out to 0.5 m; the snaps (Num6, Ctrl+Num4) are refused there instead.
  The game checks the gap only when planting, so a layout with sticks closer than that could not be planted back:
  undoing a Clear All lost them. When an undo is refused, the message now says which stick and what is in the way.
- Fixes: Num0 undoes a Clear All or the last stick deleted; undo keeps a road's bend radius, bank, ramp marks and
  the selected stick; leaving to the menu closes the group owners panel (it kept the mouse free).

### Included changes from 0.8.2

- **Steeper banks:** `bank max percent` and a bend's own bank (Ctrl+Num9) now go up to 20 % (was 12 %), for steep
  haul-road or track-style banking. The defaults are unchanged (8 %).
- **Pad max edge (`pad max edge m`, default 0 = off):** pads leave out triangles with an edge longer than this,
  like Civil 3D's maximum triangle length, so far sticks no longer fan long thin faces over a pad (the "pyramid")
  and a curved row of sticks keeps its curve. The machines' grade hold and the G grid follow the trimmed pad
  (through the same hook as blades follow curves; your PC only). The map shows the left-out triangles dashed.

- **Ramp part of a road (#6):** on the map, mark a start and an end stick on a road with RAMP FROM / RAMP TO, or
  Ctrl+click two sticks. Num/ then ramps only the sticks between them, evenly along the road. The marked sticks
  and the rest of the road stay as they are. CLEAR forgets the marks and Num/ ramps the whole road again.
- **Snap to a road edge (#10, Ctrl+Num4):** moves the selected pad stick, or a road's first or last stick, onto
  the nearest edge of another road, at the edge's height. It follows road curves and banks. Num0 undoes it.
- **Banked curves in cut / fill colours (#11):** the bank ribbon in the world and the banked edges on the map are
  red for cut, blue for fill (darker = deeper, full colour at 30 cm) and green on grade (within 3 cm).
- **Design vehicle and grades on the map (#12):** **Vehicle** draws a machine to scale at the cursor with the
  circle it needs to turn round in (right-click pins it, Ctrl+wheel turns it). Bends tighter than it can drive
  get a red ring. **Grades** colours road and pad legs green / amber (at your own risk) / red (too steep). The
  machine sizes are the game's own (hauler, hook truck, wheel loader, excavator, pickup and a new **dozer**
  preset), read from its machine files; the haul truck is articulated, as in the game. Grade limits are still first
  guesses.
- **Vehicle fixes (#12, from the first try):** **Ctrl+right-click** lines a hand-turned vehicle up with the road
  again (a pin stays put); pinning no longer freezes its heading. In EDIT, **Shift+right-click** pins it or lets it
  go, so it no longer needs EDIT off and never adds a stick; a plain right-click still adds one. A new button beside
  **Vehicle** picks the design vehicle (click: next, right-click: back) and saves it as the `design vehicle` setting;
  the four `vehicle ... m/deg` sizes still apply to whichever you pick.
- **No stake selected:** a click on empty map (EDIT off) or **Num-** (`clear selection`) selects nothing. The
  slip then shows no stakeout target (STAKE `none`; position, heading and HERE stay), the world overlay rings no
  stick and the map highlights none. Next / nearest stake pick one again. Keys that change a stick say
  `Select a stake first`; Num0 (undo) still works. A new site or load now starts with nothing selected (it was the
  first stake), and a selected stick that is gone leaves nothing selected rather than jumping to the first.
- **Fix: labels.** A slip row too long for one line (e.g. "Green pad  cut 147  fill 5978 m3") puts its value on
  a second line instead of writing over the name. Map contour numbers no longer hide a stick's name (they gave way
  to each other only).
- **Fix: road stick numbers run along the road.** A stick added at a road's start or in its middle kept its placing
  number, so the map card could say "stick 5 of 5" with a TO NEXT row while R3 was the road's end. A road's sticks
  are now numbered 1..M in the order the game links them, so the tag, "N of M", start / end, TO PREV / TO NEXT and
  next / previous stake agree. Edits (raise / lower, typed height, level, grade, ramp, move, snap, delete) find the
  game's stick by its own index and id, never by the shown number. Pads keep their placing order.
- **Undo (#7):** the number of steps is the setting `undo steps` (default 50, up to 500). Undo no longer loses a
  step when pressed while the game's sticks are briefly not found. The history clears when another save opens.
- **Frame rate:** the mod no longer rebuilds the live sticks' design, the road curves, banks and the proposed
  surface every frame, only when a stick, a setting or a chosen radius / bank changes (up to a few ms a frame on a
  big site). The game's log is read once and then only what it appends (it was read whole several times every 2 s),
  and the ground snapshot's coverage is worked out once, not every frame.
- **perf line in the log:** once a minute `mods\modloader.log` gets a `perf:` line with what the mod's update and
  drawing cost per frame against the game's frame time, for reports of low FPS.
- **Focus detail (Ctrl+I) is quieter:** the colours other than the selected one show only as faint lines, with no
  stick names, curve rings, curves or bank ribbons (before, they kept most of their labels). With nothing selected,
  every colour is a faint line.

## 0.8.1 (2026-12-14)

- **Drop-in zip:** the release zip now holds `mods\survey_design\`, the layout the Mod Loader reads straight from a
  zip. Put the zip into `<game folder>\mods\` as it is, or unzip it into `<game folder>\` (not into `mods\`).
  The guide, keys, changelog and licence are in `mods\survey_design\docs\`. (#9)
- **Your files have a new home:** `<game folder>\mod_configs\survey_design\`, next to `survey_design.ini`. Updating,
  re-installing or removing the mod no longer touches them. The first start moves them from the mod's folder.
  Per-map files are now in `site_data\`, not `sites\`.
- **Fix:** the Mod Loader treated the mod's `sites\<map>\` folders as maps to install, so it copied the per-save
  radii, bank and owners files into the game's `%APPDATA%\Dirt Town\<account>\sites\<map>\` folders. Once the old
  `sites\` folder has moved, the loader removes those copies on the next start.

## 0.8.0 (2026-12-14)

- **Cut / fill follows road curves and banks:** map tint, proposed contours, volumes (Ctrl+B) and the slip's HERE row.
- **Side slopes to daylight:** 2:1 cut and fill slopes past road shoulders and pad edges, shown in the tint and
  volumes. New settings `cut slope`, `fill slope`, `slope reach m`.
- **Blades follow curves is now Num+** (Ctrl+F also got you out of the machine). Old inis: set `follow curves = NumpadPlus`.
- **Curves indicator on the slip** while blades follow curves is on: green when in effect, amber with the reason when not.
- **Map toolbar in labelled groups:** VIEW, SHARE, SHOW, EDIT.

Bank, design speed and bake (from 0.7.0) are still experimental.

## 0.7.0 (2026-12-14)

The first release on Nexus Mods; it includes everything in 0.6.0 (not published on its own). The bank, design
speed and bake features below are new and experimental: built and unit-tested, not yet confirmed in a real game.
More updates to come.

- **One illustrated guide.** `docs/GUIDE.pdf` in the zip (`docs/GUIDE.md` on GitHub) replaces the player guide and
  user guide. `docs/KEYS.txt` still lists every key.
- **Civil 3D tools are a separate download.** `dt_survey.py` and `dt_sticks.py` are no longer in the main zip: get
  `survey_design-tools-0.7.0.zip` from the Nexus Files tab or the `tools` folder on GitHub. Most players do not
  need them (Ctrl+E exports; `stakeout from = design` + Ctrl+E + Ctrl+J plants a Civil 3D design in game).
- **Superelevation: a bank per bend.** Each road bend gets its own bank (cross-slope, outside of the curve high):
  select the bend's stick and press Ctrl+Num9 / Ctrl+Num3 (`curve bank up` / `curve bank down`, 0.5 % steps, 0 to
  12 %); `bank percent` is now the starting value. Kept per save in `<save>_curve_bank.txt` beside the radii. New
  settings `bank runoff on tangent` (1 = all of the runoff on the straight, 0.67 = two thirds as on highways) and
  `road width m` (6: the drawn edges, auto runoff and the bake width). In the world a banked curve shows its two edges at the design height with bars
  across, coloured grey (level) to orange (full bank), "level" / "full bank" at the critical stations and
  "bank 6%  R 25  high side ->" mid-curve; the map draws the edges in plan and a BANK DIAGRAM panel (the left and
  right edges' cross-slope along the road, PC / PT, level / full stations, where you stand). The slip shows the
  selected bend's BANK (and the outside edge's rise) and CROSS, the design cross-slope where you stand. Reverse
  curves on a short straight go straight from one bank to the other (passing level); curves turning the same way
  stay banked between. The blade hook follows each bend's own bank.
- **Bank from a design speed.** New settings `design speed kmh` (0 = off) and `bank max percent` (8): every bend you
  have not banked yourself gets the bank highway practice gives its radius at that speed (R min = V² / (127 (e max
  + f)), flatter curves less, rounded up to 0.5 %). The slip's BANK row says `auto` or `set` and warns
  "R below min for 40 km/h (R min 51 m)". Your own banks win; Ctrl+Num3 once more at a set 0 % puts a bend back to
  auto. `bank runoff m = 0` now means auto: each curve's runoff from its bank and `road width m` ((W/2) x e / the
  speed's edge gradient, at least 10 m). The friction and gradient tables are the Green Book's metric values as
  remembered by the research, not yet checked against the book.
- **Bake a banked road into a pad.** Ctrl+Num6 (`bake bank to pad`) on a road stick plants pairs of grade sticks
  along both edges of the road (at `road width m`, on the 0.02 m steps) into the first free colour as a pad: at the
  ends and grade breaks, and every few metres on curves and run-offs. The game's own grade grid, contours and hold
  (and players without the mod) then see the banked road. Refused past 256 sticks (it says how many it needed), on
  a curve tighter than R = W/2 + 1, or where two legs of the road come so close the game's pad triangles would reach
  across (checked first against the game's triangulation). One undo removes the whole bake. Num6 (snap) no longer
  fires with Ctrl held.
- **Banks travel with a shared design.** `.dtdesign` and `.sticks.csv` carry a `bank` column after `radius` (the bank
  you set, empty when auto / default); Ctrl+J import restores it. A file with banks is `design v3`.

## 0.6.0 (2026-12-14)

- **Bend radii travel with a shared design.** Ctrl+E writes each road bend's chosen radius as an optional last
  column of the `.dtdesign` (`colour,mode,x,z,y[,ground[,radius]]`) and the `.sticks.csv` (`colour,mode,x,z,elev,radius`),
  empty for the default. Importing sets those radii on the newly planted sticks. A `.dtdesign` / `.sticks.csv` used as
  the `design file` now loads too, with its radii. Files without the column read as before; a file with radii is
  `design v2` (0.5.0 and earlier ask to be updated). `dt_sticks.py` reads the column and ignores it (a save holds no radii).
- **Game build `25c710534b58` and Mod Loader 4.0.1.** The game's stick functions (`gamefn.h`) are picked per game
  build: `25c710534b58` and the older `5c25db8fe242`. On an unknown build the address-based features (live sticks,
  design height, camera) turn themselves off with a note in `modloader.log`. The log's first line from the mod reads
  `survey_design 0.6.0 on game build ...`.
- **Closing the map leaves EDIT mode.** The red X, the map key or a new site turn EDIT (and MOVE ALL) off, drop a
  held stick and disarm CLEAR / CLEAR ALL, so the map always reopens in view mode.
- **Bend radii and group owners are kept per save.** Stick ids are only unique within one save, so two saves of the
  same map used to share (and overwrite) one `<site>_curve_radii.txt` and `<site>_owners.txt`. They now live in
  `sites\<site>\<save>_curve_radii.txt` and `<save>_owners.txt`, following the save the game's log names: opening
  another save switches to its files, saving to a new file (save-as, or a new game's first save) takes the radii and
  owners along. A new game keeps them in `unsaved_*` until its first save. A save without its own file starts once
  from the old per-map file, which is left in place. Nothing is written while on the menu or before the log names
  the map. The guests' copy in `share\` is now `<save>_owners.txt`.
- **Fixed:** the map's ADD TO list showed a Dear ImGui "Missing PopFont()" error box.
- **`stakeout from` now defaults to `sticks`.** With the old default (`design`, no design file) a fresh install could
  not import, edit on the map or use the edit keys ("Import works on the game's sticks: set stakeout from = sticks").
- **No need to plant a stick first.** On a site with no grade sticks, import, map editing and the edit keys used to ask
  for one stick planted by hand (which then stayed behind in its colour). The mod now finds the game's empty stick
  table too, checked against the game's stick settings (height step 0.02 m, min gap 0.5 m).
- **Files live in the mod's own folder.** Everything now goes to `<game folder>\mods\survey_design` (`share\`, `import\`,
  `civil3d\`, and per-map files in `sites\`) instead of `Documents\Dirt Town Surveys`, which is inside OneDrive on
  many PCs. The first run copies the old folder's snapshots, radii, owners and designs across (never overwriting) and
  leaves the old folder untouched. `output folder` still overrides it.
- **Custom maps.** Per-map files (original ground, bend radii, owners) are kept by the map's folder, so two maps
  with the same name no longer share them. The original ground remembers which map file (and version) it was captured
  on; if the map has changed since, it is not used for cut / fill and Ctrl+L captures it again (the old one kept as
  .bak). Shared designs (.dtdesign) name their map file; import says when a design was made on another map version.
- **Blades follow curves (experimental)** (`blades follow curves = on`, default off). The game's grade hold, the cab's
  target line and the grade grid follow the mod's road curves instead of the straight lines between sticks, for road
  colours with a fitted curve (live sticks). Pads and straight roads stay the game's. Hooks the game's 6
  design-height calls through the loader's `HookCall`, chained with other mods. Builds `5c25db8fe242` and
  `25c710534b58`; other builds: off. Not yet confirmed in game.
- **Banked turns (experimental)** (`bank percent`, default 0; `bank runoff m`, default 20). A cross-slope on every
  curve, outside high, run in from level over the runoff before the PC and after the PT. Drawn in the world (ticks
  up to the high side, "bank 4% high side") and on the map (ticks, an arrow and "bank 4%"); the hold follows it when
  blades follow curves is on. Not yet confirmed in game.
- **Multiplayer: group owners (Ctrl+G) (experimental).** The host picks which players may edit each grade stick group
  (colour): everyone, the host only, or chosen player numbers. The host's game then drops guests' stick edits on
  groups that are not theirs (a note and a log line on the host; the guest's stick just does not appear). Saved per
  map, with a copy in `share\` for guests, whose panel shows their player number and whose map legend shows the
  owners. Only the host needs the mod. Nothing is hooked in single player, or until the host turns checking on;
  addresses are checked per game build (`5c25db8fe242`, `25c710534b58`), anything else leaves it off. Untested in a
  real multiplayer session.
- **Fixed: the mod did not load** (`invalid mod.toml bad escape (line 226)`), from a `\'` in the output folder help.

## 0.5.0

- **Ctrl+L stop is safer.** Ctrl+L stops a running capture or re-take and says the earlier snapshot is still in use; a press within 0.8 s of starting or stopping is ignored, so a quick double/triple tap can't re-take then stop, or stop then arm a re-take.
- **Original ground.** The whole map is captured by itself on a site's first load, and kept per site (Ctrl+L
  captures by hand or re-takes it). Volumes measure against it, so cut and fill stay right while you work. Replaces the old area survey.
- **Edit on the map.** EDIT mode: drag a stick to move it (Shift snaps to a curve ring), right-click to add one,
  Delete / middle-click to pull one, CLEAR to remove a whole colour. The ADD button picks the colour, and an empty
  colour starts a new pad or road. Every edit goes through the game's own stick tool and can be undone.
- **Pads as the game builds them.** The outline is the outermost sticks; a stick inside makes a peak or a dip.
- **The game's own design height.** The slip, volumes and the map's proposed contours use the game's surface for
  live sticks. Moving a stick redraws the game's guide lines at once.
- **Curve sticks (Ctrl+Num5)** plants a stick on every ring of a road's curves; **Ctrl+Num0** deletes the selected
  stick.
- Map: a legend of the colours in use (pad / road, stick count); a card for the selected stick (position, mark,
  ground and original with cut / fill, road grades); ADD TO is a list showing what each colour is; tooltips; a FILES
  button that opens the output folder.
- Files: `Documents\Dirt Town Surveys` with `share\` (to send), `import\` (received) and `civil3d\` (CAD), made when a map
  loads, with a README; EXPORT / IMPORT / FILES buttons on the map; the legend hides or shows a colour in the world
  overlay; Ctrl+J with nothing to
  import opens that folder; export messages give the full path.
- Import: the map's IMPORT lists every file in `import\` with a terrain check (map grid and the ground under the
  sticks, so renamed or custom maps are judged by their terrain, not their name); PLANT twice plants the one you pick.
  Share files now record the map grid and the ground under each stick.
- Map legend: click a name to make it the active colour (ADD TO, CLEAR), click its box to hide / show it in the world.
- Map: denser contours before falling back to a coarser interval; the Step button shows the interval drawn.
- Map: contours fill faster on big maps (time-budgeted reads, samples kept across zoom, the original-ground
  snapshot drawn while live reads catch up).
- Map: cut / fill tint against the original ground or the ground now; the original height in the readout.
- Map: optional cut / fill detail (**Shade: classic / smooth / bands**), finer design raster with smooth per-vertex red / blue shading or discrete **0.1 / 0.25 / 0.5 m** bands, a colour scale legend, and optional cut / fill contour lines (**C/F lines**) with the zero (daylight) line bolded. Defaults to classic.
- **Share a design.** Ctrl+E also writes `share\<site>_<date>.dtdesign`; another player drops it in
  `<output folder>\import` and presses **Ctrl+J** (twice) to plant the same pads and roads. One undo step takes it back.
- Ctrl+E also writes the original ground as a LandXML surface.
- Volumes in m³ or yd³ (`volume units`).
- World overlay: right in machines (reads the game's render camera, including cab-view roll); Ctrl+I detail modes (focus / everything / stakes / lines); labels never overlap.
- Roads follow the game's own link order; junctions refuse a tie at another road's bend.
- Removed: spot shots (the map shows the ground anywhere).

## 0.4.0

- Road alignments in game: PI bends with PC / PT curves, a radius per bend, numbered rings where the curve's sticks
  go, snap a stick onto a ring (Num6).
- Junction tie-ins between roads.
- Cut and fill volumes (Ctrl+B).
- Map window (Ctrl+M): contours, the design, curves and sticks.

## 0.3.0

- Export the design for Civil 3D (Ctrl+E). Move a stick to where you stand (Num4).

## 0.2.0

- Live editing of the game's grade sticks: raise / lower, typed heights, level a colour, ramp a road, undo.
- The design drawn in the world, with leg lengths, slopes and cut / fill.
- Key card (Num.).

## 0.1.0

- The survey slip (E, N, elevation, heading), area surveys, stakeout to a design file or the game's sticks.
- `dt_survey.py` (whole-map survey) and `dt_sticks.py` (Civil 3D design → grade sticks).
