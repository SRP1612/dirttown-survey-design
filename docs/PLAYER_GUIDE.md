# Survey and Design: player guide

Survey and Design adds surveying tools to Dirt Town: a survey slip that shows where you are, the original ground
captured before you dig, stakeout to grade sticks or a design, the design drawn in the world, a site map you can edit
the game's grade sticks on, and cut and fill volumes. Two optional Python tools move surveys and designs to and from Civil 3D.

All keys are listed in [KEYS.md](KEYS.md). In game, **Num.** (the numpad dot) shows a card with your own keys.

## Install

You need:

- Dirt Town 0.2.0, build `25c710534b58` (the update of 2026-12-13). A later game update can turn parts of the mod off
  until the mod is updated (see [Known conflicts](#known-conflicts) and [Reporting bugs](#reporting-bugs)).
- [Dirt Town Mod Loader](https://github.com/veilednet/DirtTownModLoader) **4.0.1**. Install it first.
- Python 3.8 or newer, only if you want the two tools in `tools\`.

Steps:

1. Install the Mod Loader 4.0.1 as its own page says (its `version.dll` goes next to `dirttown.exe`). To find that folder in Steam, right-click
   Dirt Town, then **Manage** > **Browse local files**. This is `<game folder>` below.
2. Close the game.
3. From the release zip, copy the `survey_design` folder into `<game folder>\mods\`. You should end up with:

   ```
   <game folder>\mods\survey_design\mod.toml
   <game folder>\mods\survey_design\survey_design.dll
   ```

4. Turn **Num Lock** on. Most keys are on the numpad, and with Num Lock off the numpad turns the camera instead.
5. Start the game and load a site. The **SURVEY** slip appears in the top left.

Keep the `tools` folder anywhere you like; it does not go in the game folder.

### Known conflicts

- **CAEG Smooth Grading** and **Road Stake Grades** (other people's mods) were made for the old game build. Keep them
  out of `<game folder>\mods\` until they are updated for the current build.
- **Blades follow curves** (off by default) hooks the same game code as CAEG Smooth Grading. If you turn it on with an
  updated CAEG installed, the two are chained: this mod handles road colours with a curve, CAEG the rest.

### Settings

Settings are in `<game folder>\mod_configs\survey_design.ini`, written the first time the game runs with the mod.
Edit it in Notepad and save; the game picks up changes within a second. The ones you are most likely to change:

| Setting | Default | What it does |
|---|---|---|
| `hud corner` | `top left` | Which corner the slip sits in |
| `stakeout from` | `sticks` | `sticks` (the game's grade sticks) or `design` (a file) |
| `design file` | empty | Full path of a LandXML or PNEZD design |
| `volume units` | `m3` | Cut / fill volumes in `m3` or `yd3` |
| `output folder` | empty | Where surveys and exports go; empty means the mod's own folder, `<game folder>\mods\survey_design` (the map's **FILES** button opens it) |
| `survey spacing` | `0.5` | Metres between original-ground points (0.25 to 10) |
| `edit step` | `0.1` | Metres one raise or lower moves a stick |
| `road half width` | `4` | How far from a road's centreline counts as on the road, for cut / fill |
| `road curves` | `on` | The curve guide on roads |
| `curve radius` | `15` | Radius in metres a new bend starts with |
| `curve stick spacing` | `5` | Metres between the numbered rings along a curve (1 to 100) |
| `blades follow curves` | `off` | Experimental. `on`: the game's grade hold follows the road curves (and bank) instead of the straight lines between sticks |
| `bank percent` | `0` | Experimental. Cross-slope on road curves, outside high (0 to 20 %) |
| `bank runoff m` | `20` | Metres of straight before and after a curve over which the bank runs in |
| `origin easting`, `origin northing` | `0` | False origin added to your coordinates |

### Where your files are

Everything the mod writes goes to the mod's own folder, `<game folder>\mods\survey_design` (unless you set `output folder`): `share\` (your
designs to send), `import\` (designs you were sent), `civil3d\` (CAD files) and `sites\` (each map's
original-ground snapshot, curve radii and multiplayer group owners). The folders and a README are made the first time
a map loads. The map's **FILES** button opens it in Explorer, and **Ctrl+J** with nothing to import opens the `import`
folder. Game updates leave the folder alone, but uninstalling or wiping the mod deletes it: copy `sites\` somewhere
safe first. Versions up to 0.5.0 used `Documents\Dirt Town Surveys`; the first run of this version copies those files
across and leaves the old folder as it was.

## The survey slip

**Ctrl+U** shows or hides it.

- **E, N**: easting and northing. In the game, east is +X and north is −Z.
- **ELEV**: the ground height where you stand, or under your machine.
- **HEADING** and the compass: the way the camera looks. A `~` after the number means it is taken from your
  direction of travel instead.
- **ORIGINAL**: the original-ground snapshot: its size, how much of it is captured and its date (see below).

The slip gains a **STAKEOUT** block once you have sticks or a design loaded (see below).

## Original ground

Digging changes the ground, so cut and fill must be measured against the ground as it was before you started.
The mod keeps a snapshot of it for each site, `<output folder>\<site>_original_ground.dteg`.

- **It is automatic.** A few seconds after a site loads for the first time with the mod, the mod reads the ground of
  the whole map at 1 m spacing (coarser on a very big map), a little each frame. The slip shows **CAPTURING** and
  a progress bar; it takes a few seconds and you can keep playing. When it is done the slip shows **ORIGINAL** with
  the size, how much is captured and the date.
- **It is never replaced on its own.** Loading the site again, or a later save, keeps the first snapshot. If you
  installed the mod on a site you had already dug, its "original" is the ground as it was then.
- **Ctrl+L** captures by hand: the whole map if there is no snapshot yet (or only part of one), adding to it
  without changing what is there. On a site already captured, press **Ctrl+L twice within 4 seconds** to re-take
  it from the ground as it is now (after resetting the map, say); the old file is kept as `.dteg.bak`. Press
  **Ctrl+L** while capturing to stop (nothing is saved).

The spacing is `survey spacing` (0.5 m), fixed by the site's first capture; **Ctrl+L twice** re-takes it at the current spacing. **Ctrl+PageUp** / **Ctrl+PageDown** only
matter where the game gives no map size: then Ctrl+L captures the design and 20 m round it, or a square round you
(10 to 200 m each way) with no design.

## Survey the whole map (`dt_survey.py`)

1. Start the game, load the site, and leave it loaded and **unpaused**.
2. Open a terminal in the folder you unzipped.
3. Check the map size and the time it will take:

   ```powershell
   python tools\dt_survey.py map --dry
   ```

4. Run the survey:

   ```powershell
   python tools\dt_survey.py map --spacing 1
   ```

   On a big map use `--spacing 2`, or add `--batch 10000` to go faster (the game hitches longer on each batch).
5. The files are in `surveys\<site>_map_<spacing>m_<date-time>\` next to the `tools` folder.

The tool can also do `area x0 z0 x1 z1`, `here --radius 60` and `shots points.csv`. If the game is not in the
default Steam folder, add `--game "<game folder>"`. `python tools\dt_survey.py -h` lists every option.

## Stakeout

Stakeout guides you to a stick or design point and tells you the cut or fill where you stand.

1. In `survey_design.ini`, choose the source:
   - `stakeout from = sticks` to use the grade sticks on the site. They are read live from the game, or from the
     loaded save if they cannot be found yet.
   - `stakeout from = design` and `design file = <full path to your .xml or .csv>` to use a design file.
2. Pick a stake:
   - **Num3**: the nearest one.
   - **Num9** / **Num7**: next / previous in the same colour.
   - **Num1**: the first stake of the next colour.
3. Follow the slip. The arrow points to the stake relative to where you are facing, with distance and bearing.
4. Read **DESIGN** (the stake's height) and **HERE**:
   - **CUT 0.25**: the ground is 0.25 m high.
   - **FILL 0.25**: the ground is 0.25 m low.
   - **ON GRADE**: within 0.03 m.
   - **off design**: you are not inside a pad or within `road half width` of a road.

Stakes are numbered in the order you placed them, so G1 is the first green stick. Colour letters are R red,
B blue, Y yellow, G green, K black, P purple, p pink, C cyan.

The height shown inside a pad is the mod's own estimate from the corner sticks. It matches a flat or evenly sloped
pad; on an irregular pad the game's surface may differ.

## The world overlay

Press **Ctrl+O** to show or hide it (on by default). It shows every colour of your sticks or design at once:

- a line at design height (pads closed, roads in stick order),
- a post from the ground to each stick, with its number and height,
- **CUT**, **FILL** or **ON GRADE** at each post,
- each leg's length and slope (`+` climbs in stick order).

The overlay draws through the terrain. Labels only show when you are reasonably close; the selected stick is
circled and stays labelled from much further away.

### Less clutter: world detail (Ctrl+I)

**Ctrl+I** cycles how much the overlay shows:

- **Focus** (the default): the selected stake's colour shows everything near you. Other colours show their lines,
  curves, rings (number and height within 25 m) and stick names.
- **Everything**: all text for every colour, out to longer distances.
- **Stakes only**: stick labels (name, height, cut / fill) and lines; no curves or rings.
- **Lines only**: lines and posts; only the selected stick is labelled; no curves or rings.

Press Num1 (next colour) to move the focus to another colour.

## Edit the game's sticks live

Editing needs `stakeout from = sticks` (the default). A site with no sticks yet is fine. Changes appear in
the game's own ghost lines at once. **Keep a copy of your save before heavy editing.**

Select a stick first (**Num3**, **Num9**, **Num7**, **Num1**). Then:

| To do this | Press |
|---|---|
| Raise / lower the stick by `edit step` | **Num8** / **Num2** |
| Type an exact height | **Num5**, see below |
| Set every stick of this colour to this height (flat pad) | **Num*** |
| Give a road an even slope from its first to its last stick (3 or more sticks) | **Num/** |
| Move the stick to where you stand, keeping its height | **Num4** |
| Snap the stick onto a ring of another colour's road curve | **Num6** |
| Undo (up to 50 edits) | **Num0** |
| Show the key card | **Num.** |

To type a height:

1. Press **Num5**. The slip shows **SET HEIGHT**.
2. Type the height with the numpad digits and **Num.**
3. **Num-** deletes a character.
4. Press **Enter** to set it, or **Num*** to cancel. It also cancels after 30 seconds without typing.

Heights go in the game's 0.02 m steps. Do not use **Backspace**: it is the game's respawn key.

Moving a stick here (**Num4**), snapping (**Num6**) and export (**Ctrl+E**) are newer and less tested than the
other editing keys. Undo works for moves and snaps too. Undo history is cleared when you change site.

## Road curves and alignment (new in 0.4)

The game joins road sticks with straight lines. The alignment guide shows you where to put sticks so the road
follows a proper curve.

You use two colours:

- a **guide road**: a few sticks that are read as **PIs** (points of intersection), where the straight sections
  would meet;
- the **real road**: another colour, placed stick by stick on the guide's rings.

At each bend the mod draws a circular arc that leaves the incoming straight at the **PC** and joins the outgoing
one at the **PT**. A road needs 3 or more sticks to get a curve.

1. Place the guide road in one colour: the start, one stick at each bend's corner, and the end.
2. Open the overlay (**Ctrl+O**). The straights and arcs are drawn in yellow (white for a yellow road), with
   **numbered rings** at the start, each PC, points along each arc, each PT and the end. Each ring shows its height.
3. Select the stick at a bend (**Num9** / **Num7**). The slip shows **BEND** (turn angle and radius) and **T / L**
   (tangent and arc length).
4. Press **Ctrl+Num8** for a bigger radius or **Ctrl+Num2** for a smaller one. The steps run from 3 m to 200 m.
   New bends start at `curve radius` (15 m).
5. Check the colour of each bend:

   | Colour | Meaning | What to do |
   |---|---|---|
   | **Green** | The radius you asked for fits | Nothing |
   | **Orange** | The radius was reduced to fit the legs | Accept it, or move the neighbouring sticks further away |
   | **Red**: too tight | Under 2 m is all that fits | Move a neighbouring stick further away, as the hint says |
   | **Red**: too sharp | The turn is over 150° | Add a stick to split the turn |

6. The quick way: select a stick of the guide road and press **Ctrl+Num5**. The mod plants a stick on every ring, in
   the first colour that has no sticks, at each ring's height. Rings within 0.5 m of a stick are skipped (the game
   keeps sticks that far apart). **Num0** (undo) removes them all again.

   By hand instead: take the game's stick tool in **another colour** and place a stick near each ring, in number order.
7. Select each new stick and press **Num6**. It moves onto the nearest ring (within 30 m), at the ring's place
   and height. A ring is filled in once a stick of another colour stands on it.

The radius you choose for a bend is kept per save in `<output folder>\sites\<site>\<save>_curve_radii.txt`, so it
survives a restart and two saves of the same map keep their own. A new game keeps them in `unsaved_curve_radii.txt`
until its first save, then they move to that save's file. A save with no file of its own starts from the old per-map
`sites\<site>_curve_radii.txt` once (that file is left as it is).
It also goes with an exported design (**Ctrl+E**): planting that `.dtdesign` gives the new sticks the same radii.
The radius keys are meant for grade sticks (`stakeout from = sticks`), not design files. Both colours count towards
the game's limit of 256 sticks per colour. Set `road curves = off` to hide the guide.

### Blades that follow the curves, and banked turns (new in 0.6, experimental)

The game's grade hold steers a blade or bucket to the game's surface: straight lines between sticks, level
across. Set `blades follow curves = on` and, for every road colour with a curve, the hold follows the mod's
alignment instead: along the arcs (rising evenly from the PC's height to the PT's) and straight on the tangents.
Engage the hold as usual (the machine's **Hold grade** control, with that colour or Nearest); the grade grid and
the cab's target line follow the same surface. Pads and roads without a curve are left to the game.

`bank percent` tilts every curve: the outside of the curve is higher by that percentage of the distance from the
centreline (4 % = 4 cm per metre). It runs in from level over `bank runoff m` metres of straight before the PC and
runs out again after the PT. Orange ticks in the world and on the map point up to the high side, with a
"bank 4%" label mid-curve. A machine whose hold tilts its blade follows the cross-slope; one that only raises and
lowers holds the height at the blade's centre.

Needs `stakeout from = sticks`. Both settings are off by default and not yet confirmed in game: see
[Experimental features](#experimental-features). For CAEG Smooth Grading, see [Known conflicts](#known-conflicts).

### Forks and junctions

A road can branch off another road, or end on one, and the curve takes the corner smoothly.

1. Put the branch's **first stick** (or its **last stick**) on the other road's line, within 1 m.
2. The mod treats that stick as a bend. The arc leaves (or joins) the other road **on a tangent**, at a **PC tie**
   (or **PT tie**) ring on the other road. That ring takes the other road's height and grade there.
3. Pick which way the branch leaves: the mod uses the direction along the other road that turns least into the branch.
4. Set the bend's radius with **Ctrl+Num8** / **Ctrl+Num2**, as for any bend. The slip note says
   "joins <road> on a tangent".

Two sticks are enough for a branch. A tie needs room on the other road behind the tie point (or ahead of it, for an
end), so a stick at the very end of the other road does not tie.

## The map window

Press **Ctrl+M** to open a map of the site from above. It shows the ground's contours, your pads and roads, the
road curves and every stick, with you as an arrow. The mouse is free while the map is open.

- **Click a stick** to select it, as Num7 / Num9 would.
- **Drag** to pan; **mouse wheel** to zoom about the cursor.
- Use the buttons for **Fit design**, **Centre on me** (it follows you until you drag), the layer toggles and the
  contour step (auto, 0.5, 1, 2 or 5 m).

The map reads the ground a little each frame, so contours fill in over about a second. Press **Ctrl+M** again to close it.

With an original ground captured (Ctrl+L), the cursor readout adds **ORIG** where the ground has changed, and a
**vs now / vs original** button next to **Cut / fill** switches the tint between what is left to dig (vs now)
and the whole job (vs original).

### Pads and sticks inside them

The game shapes a pad over all of its sticks: the outermost sticks make its outline (a notch in the outline is
filled in), and a stick inside lifts or drops the middle, like a pyramid. The overlay and the map draw the outline,
and faint lines for the triangles when a pad has sticks inside. To make a peak, add a stick inside the pad and
raise it.

### Editing on the map

Press the **EDIT** button on the map's toolbar. It needs `stakeout from = sticks` (the game's own sticks). Then:

- **Drag a stick** to move it. Hold **Shift** to snap onto a curve ring of another road. Right-click while dragging,
  or let go outside the map, to cancel.
- **Right-click** an empty place to add a stick there, at the ground height. The new stick is selected, so
  **Num8** / **Num2** can raise or lower it next.
- The **ADD TO** button opens a list of the eight colours, each with what it is (pad or road) and how many sticks
  it has; **as selected** adds to the selected stick's colour. Next to it, **IS: PAD / IS: ROAD** shows the kind
  of that colour (a colour keeps the kind it was made as). An empty colour shows **STARTS: PAD / STARTS: ROAD**
  instead: click it to choose, and the first right-click starts a new pad or road of that kind.
- **DELETE** (the button, or the Delete key) pulls the selected stick out. A **middle-click** on any stick pulls
  that one.
- The legend (top left of the map) lists every colour in use with its kind and stick count. Click a colour's
  **name** to make it the active colour (outlined; ADD TO and CLEAR follow it, click again to let go). Click its
  **box** to hide or show it in the world overlay (Ctrl+O); hidden rows have a hollow box and say `(hidden)`. A selected stick gets
  a card (top right): its position, mark height, ground now and original ground with cut / fill, and for a road
  the distance and grade to the sticks either side. Hover a button for a tip.
- **CLEAR <colour>** removes every stick of the active colour (ADD TO's, else the selected stick's). Click it twice within 3 seconds (it asks
  "Sure?"). One **Num0** puts them all back.
- **CLEAR ALL** removes every stick of every colour. Click it twice within 3 seconds; the line under the map says how
  many sticks in how many colours. One **Num0** puts them all back, each colour as the pad or road it was.
- **MOVE ALL** moves the whole design (every stick of every colour) as one: with the button on, drag anywhere on the
  map; or hold **Alt** and drag any stick without the button. A ghost of the design follows the mouse with the
  offset (dE, dN); it stops at the edge of the map. Heights stay as they are (each stick keeps its design height).
  Let go to move; right-click or **Esc** cancels. One **Num0** moves it all back. Curve radii are kept.

The game checks every edit, as it does when you plant by hand: a new stick must be 0.5 m from the others, and a
colour holds 256. Each edit is one step for **Num0** (undo).

## Cut and fill volumes

Press **Ctrl+B** to measure how much earth the design moves. The mod samples the ground every 0.5 m under every
pad and road (roads are `road half width` either side). It does this a little each frame, and the slip shows a
progress bar.

Where the original ground is captured (Ctrl+L) the volumes are measured against it, so they stay right while you
dig; elsewhere they use the ground as it is now.

- **CUT**: ground above the design, to dig out (m³, or yd³ with `volume units = yd3`).
- **FILL**: ground below the design, to bring in (m³).
- **NET**: cut minus fill. **spare** means earth left over; **short** means you need more earth.
- The selected stake's colour gets its own row (its cut and fill).

If the sticks change after measuring, the slip says so. Press **Ctrl+B** again to measure again, or to hide the
numbers. Side slopes are not counted yet (how the game shapes edges is not known).

## Export and share

**Ctrl+E** (or **EXPORT** on the map) saves the sticks you see. It writes two things into the output folder
(`<game folder>\mods\survey_design` unless you changed `output folder`; the map's **FILES** button opens it):

| Folder | What | Who it is for |
|---|---|---|
| `share\` | `<site>_<date-time>.dtdesign`: one small file that is the whole design | Send it to another player |
| `civil3d\<site>_design_<date-time>\` | LandXML feature lines, PNEZD csv, `dt_sticks.py` csv, original ground surface | Civil 3D / CAD |

There is nothing else to export. The `import\` folder is only for files other players send you.

The map's **HOW TO SHARE** button opens a short slip with these steps (sending and planting) and the folder's
path, using your own key settings.

### Send a design to another player

1. Show the game's sticks (`stakeout from = sticks`) and press **Ctrl+E**.
2. Open the output folder (**FILES** on the map), go into `share\`, and send the newest `.dtdesign` file (Nexus,
   Discord, a USB stick). It is plain text: one line per stick (colour, pad / road, position and height in the
   game's own coordinates, so the `origin` settings do not matter), with the site's name at the top.
   Each line is `colour,mode,x,z,y[,ground[,radius]]`: `ground` is the ground under the stick, `radius` a road bend's
   radius in metres (missing or empty: the default `curve radius`). The `.sticks.csv` beside the CAD files has the
   header `colour,mode,x,z,elev,radius`. Older files without a radius still plant; a file with radii says
   `design v2` at the top, and mods before 0.6.0 ask to be updated to read it.

### Plant a design someone sent you

1. Put their `.dtdesign` file in the `import\` folder (**FILES** on the map, then `import`). Several files can sit
   there. A `.sticks.csv` works too.
2. Load the map it was made for, with `stakeout from = sticks` (the default). The site does not need any sticks yet.
3. Open the map (**Ctrl+M**) and press **IMPORT**. A panel lists the files saved in the last 7 days, newest first
   (scroll it when there are many; **ALL FILES** lists the older ones too, and a line says how many are hidden),
   each with the file's date, the map it was made on, its sticks, and a terrain check:
   - **same terrain** (green): the map's grid and the ground under its sticks match the map you are on.
   - **made on another map / other terrain** (red): another map size, sticks off this map, or ground several metres
     different. Its sticks will not sit right here.
   - **can't tell**: an older file without ground heights, or ground that differs a little (dug since?).
   The check uses the terrain, not the name, so a custom map shared under another name still matches, and two
   different custom maps with the same name do not.
4. Press **PLANT** on the file you want: a note says how many sticks it plants and how many of your colours it
   replaces, and the button reads **SURE? PLANT**. Press it again within 10 seconds to plant. The sticks go in
   through the game's own stick tool, a few dozen a frame, with a progress note.

**Ctrl+J** skips the panel: it takes the newest file in `import\` (press twice, as above).

To try it on your own, copy a file from your `share\` folder into your `import\` folder.

**What gets replaced.** Every colour in the file is cleared first, then planted from the file, with its pad or road
mode. Colours not in the file are left alone. The game's own rules still apply: a stick within 0.5 m of another, or
past 256 in a colour, is skipped, and the final note counts them.

**Undo.** **Numpad 0** takes the whole import back in one step: the imported sticks are pulled and your old ones
planted again. Other stick edits wait until an import finishes. In multiplayer only the host can import.

## Multiplayer: who may edit which group (new in 0.6, experimental)

In a session the host's game owns the grade sticks: a guest's stick tool sends each edit to the host, and the
host's game applies it. The host can now say which players may edit which **group** (stick colour), so guests can
work on their own design ideas without touching the rest.

**Only the host needs this mod** for it to work: the check runs on the host's game. Nothing changes in single
player, and nothing is checked until the host turns it on.

1. Host a session, then press **Ctrl+G** (setting `group owners`). The **GROUP OWNERS** panel lists the eight groups.
2. Press **CHECKING: OFF** to turn it on.
3. For each group choose **ALL** (anyone may edit it, the default), **HOST** (only you), or player numbers
   (**1**-**7**: those players, and you). A guest who presses Ctrl+G (with this mod) sees their player number at the top of the panel.
   The host's own edits are never refused.
4. Every change is saved at once for this save in `<output>\sites\<site>\<save>_owners.txt`, with a copy
   (`<save>_owners.txt`) in `share\`. Send that
   copy to your guests if they want to see it: they put it in their `import\` folder, and their panel and map
   legend then show who may edit what.

When the check is on, the map legend shows the owners of each group that is not open to everyone
(`Blue road 5  edit: host + 1, 3`).

**What a guest sees when an edit is refused:** nothing happens: the stick does not appear, the height does not
change. The game has no way for the host to send a message back. The host gets a note ("Group owners: player 2's
stick on Blue refused") and a line in the mod's log.

**Things to know:**
- Player numbers come from the session in the order guests joined (the host is 0). If someone leaves and rejoins
  they may get a new number: check the panel and change the group if needed.
- The mod's own editing keys and map editing stay host-only in multiplayer, as before.
- It works on the game builds the mod knows (`5c25db8fe242` and `25c710534b58`). On any other build the host's log
  says "group owners: ... not one this mod knows" and nothing is checked.
- It has not been tried in a real session yet. Please report how it behaves (see [Reporting bugs](#reporting-bugs)),
  with the host's `mods\modloader.log` lines that start with `survey_design: group owners`.

## Import a Civil 3D design (`dt_sticks.py`)

This writes grade sticks into a save file.

### Draw and export in Civil 3D

1. Draw feature lines in a site.
2. Name each one with a **colour** and **road** or **pad**, for example `GreenPad` or `BlackRoad`.
3. Choose **Output > Export to LandXML** and tick those feature lines.

Every vertex becomes a stick, in line order. Arcs are split into chords of about 5 m. A PNEZD point export
(description `GREEN PAD`) or a CSV with the header `colour,mode,easting,northing,elevation` also works.

### Import

1. **Close the game, or go to the main menu.** The game overwrites the loaded save when you leave a site.
2. Find your save: `%APPDATA%\Dirt Town\<account>\saves\`. Make your own copy of it too.
3. Run (PowerShell, one line). Using the same file as input and output updates the save you already load:

   ```powershell
   python tools\dt_sticks.py import "$env:APPDATA\Dirt Town\<account>\saves\<site>.save" design.xml "$env:APPDATA\Dirt Town\<account>\saves\<site>.save"
   ```

4. Load the save in the game.

**Backups:** when the output file already exists, the tool first copies it to `backups\` next to the `tools`
folder, named `<save>-<date-time>.save`. To undo an import, copy that file back.

**Replacing and keeping:** each colour in the design replaces that colour's sticks. Other colours are left alone.
`--keep` adds to the existing sticks instead.

**Limits:** the game has one road or pad per colour (8 colours) and 256 sticks per colour. A design with two feature
lines of one colour, a colour that mixes road and pad, or more than 256 sticks in one colour is refused, and nothing is
written.

| Option | What it does |
|---|---|
| `--only green,black` | Import just those colours, to bring a big design in by stages |
| `--force` | Write it even though it breaks a limit (the game may not handle it) |
| `--keep` | Add to existing sticks instead of replacing |
| `--origin E0 N0` | The false origin, if you use one |

`python tools\dt_sticks.py list <file.save>` shows the sticks in a save.

### Coordinates

`easting = x + E0`, `northing = -z + N0`, `elevation = y`. If you want positive Civil 3D coordinates, use the same
origin everywhere: `--origin` on both tools, and `origin easting` / `origin northing` in the mod's settings.

## Troubleshooting

**The mod does not appear.** Check that the Mod Loader note shows at the top when the game starts, and that
`mod.toml` and `survey_design.dll` are directly in `<game folder>\mods\survey_design\`. Look for `survey_design`
in `<game folder>\mods\modloader.log`.

**Numpad keys do nothing, or turn the camera.** Turn **Num Lock** on.

**A key does nothing, or does something else.** Another mod or the game may use it. Change the key in
`survey_design.ini`; `none` turns a key off. Press **Num.** to see what is set now. Your own settings are kept when
you update the mod, so an old line can differ from the new default.

**The character respawned or a respawn box appeared.** **Backspace** is the game's respawn key. When typing a
height, delete with **Num-**.

**The slip says WORLD: no camera yet.** The overlay has not found the game's camera. Look around and wait a few
seconds; the mod keeps searching. If it stays, look for `dt_game: camera` lines in `modloader.log` and include them
in a bug report.

**Editing says it works on the game's sticks.** Set `stakeout from = sticks` (the default since 0.6.0).

**Stakeout block is missing.** With `stakeout from = design`, `design file` must be the full path of a file that
exists. With `sticks`, the site needs sticks.

**ELEV shows `--`, or live sticks or the world overlay stopped after a game update.** The mod did not recognise this
game build, or you are off the map. On an unknown build the mod turns its address-based features (live sticks,
design height, camera) off rather than guess, with a note in `modloader.log`. Wait for a mod update, and report it.

**`dt_survey.py` says the game did not take the commands.** Load a site and unpause the game, then run it again.

**Imported sticks vanished.** The game was still in the site and saved over your file. Restore from `backups\` if
needed, go to the main menu, and import again.

## Experimental features

These are new in 0.6.0 and have not been confirmed in a real game yet. Feedback is welcome.

- **Blades follow curves** (`blades follow curves = on`) and **banked turns** (`bank percent`, `bank runoff m`). Both
  are off by default. See [Blades that follow the curves](#blades-that-follow-the-curves-and-banked-turns-new-in-06-experimental).
- **Multiplayer group owners** (**Ctrl+G**). Only the host needs the mod, and nothing is hooked until the host turns
  checking on. It has not been tried in a real multiplayer session. See
  [Multiplayer](#multiplayer-who-may-edit-which-group-new-in-06-experimental).

Single player is tested. If something misbehaves, turn the feature off again and report it.

## Reporting bugs

Post on the mod's **Bugs** tab on Nexus Mods. Please give:

1. The game build and the mod version: the first line starting with `survey_design` in
   `<game folder>\mods\modloader.log` (it reads `survey_design 0.7.0 on game build ...`).
2. The `modloader.log` file itself (`<game folder>\mods\modloader.log`), attached.
3. An F8 dump if you can: press **F8** when it goes wrong, then **Esc** menu > **OPEN DUMPS FOLDER**, and attach
   the newest zip.
4. The steps: what you did, what you expected and what happened.
