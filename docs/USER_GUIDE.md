# Survey and Design — User Guide (v0.6.0)

**Survey and Design** adds practical site-planning and grade-control tools to Dirt Town. You can see where you are on the map, plan flat or sloped pads and smooth curved roads right on a top-down site map, view your design as 3D lines and stakes while you walk or drive, track how much dirt you need to cut or fill against the original ground, and share your designs with other players.

![Site overview with world overlay and survey slip](images/hero_overview.png)

> **Quick tip:** Press **Numpad .** (`Num.`) at any time in game to show or hide a handy key card with your current controls.

---

## Install

You need:

- **Dirt Town** `0.2.0`, build `25c710534b58` (the update of 2026-12-13; future game updates may pause some live features until the mod is updated).
- **Dirt Town Mod Loader 4.0.1** from [github.com/veilednet/DirtTownModLoader](https://github.com/veilednet/DirtTownModLoader).
- **Python 3.8+** *(optional — only needed if you use the Civil 3D helper scripts in `tools\`)*.

### Steps

1. **Install the Mod Loader:** Download Dirt Town Mod Loader 4.0.1 and copy its `version.dll` next to `dirttown.exe`.
   - To find your game folder in Steam, right-click **Dirt Town** > **Manage** > **Browse local files**. This folder is called `<game folder>` below.
2. **Close the game.**
3. **Install the mod:** Open the release zip and copy the `survey_design` folder into `<game folder>\mods\`. Check that these two files are directly inside it:
   ```text
   <game folder>\mods\survey_design\mod.toml
   <game folder>\mods\survey_design\survey_design.dll
   ```
   *(If you want the optional Civil 3D `tools\` folder, put it anywhere you like outside the game folder.)*
4. **Turn Num Lock ON.** Most shortcuts use the numpad. With Num Lock off, the numpad turns the camera instead.
5. **Start the game and load a site.** The **SURVEY** slip appears in the top-left corner.
6. **Live stick editing is on by default** (`stakeout from = sticks` in `<game folder>\mod_configs\survey_design.ini`, written on the first run). Only change it to `design` to view a CAD file without touching your sticks.

---

## Quick start: your first pad in 5 minutes

Follow these steps to lay out a level pad, check how much dirt it needs, and start digging.

1. **Make sure `stakeout from = sticks`** is set in `<game folder>\mod_configs\survey_design.ini` (see step 6 above), and **Num Lock is on**.
2. **Open the site map** with **Ctrl+M**. Your mouse cursor is free while the map is open.
3. **Turn on editing:** Click **EDIT** on the map's top toolbar. A site with no sticks yet is fine.
4. **Pick a colour:** Click **ADD TO** and choose an empty colour; make sure it says **STARTS: PAD**.
5. **Add your pad's corners:** Right-click four spots on the map to place four sticks of that colour. Drag any stick to tidy up the shape.
6. **Set the pad height:** Click one of your sticks on the map to select it.
   - Use **Numpad 8** / **Numpad 2** to raise or lower it by `0.1 m` at a time, **or**
   - Press **Numpad 5**, type a height on the numpad (for example `12.5`), and press **Enter**.
7. **Level the whole pad:** Press **Numpad \*** (`Num*`). Every stick of that colour snaps to the exact same height as your selected stick.
8. **Close the map** with **Ctrl+M**. You will see your pad outlined in the world (**Ctrl+O** toggles this overlay).
9. **Check your earthworks:** Press **Ctrl+B** to see total **CUT** (dirt to dig out) and **FILL** (dirt to bring in) on the survey slip. Walk or drive onto the pad and watch the **HERE** line on the slip tell you when you reach **ON GRADE**.

![A freshly levelled pad in the world with overlay and survey slip](images/quick_start_pad.png)

> Made a mistake? Press **Numpad 0** (`Num0`) to undo. You can undo up to 50 edits in a row.

---

## The survey slip

Press **Ctrl+U** to show or hide the **SURVEY** slip (top left by default). It updates live whether you are on foot or in a machine.

![Close-up of the survey slip](images/survey_slip.png)

- **E, N:** Your east–west (easting) and north–south (northing) position on the site.
- **ELEV:** The ground height right under your feet or your machine.
- **HEADING & compass:** Which way your camera is looking. A `~` after the number means it is using your direction of travel instead.
- **ORIGINAL / CAPTURED:** Shows the saved "before you dug" snapshot for this site — its map size, how much is captured, and the date it was taken.
- **STAKEOUT** *(appears once you have sticks or a design loaded)*:
  - **Selected stick:** Named by colour letter and placement order — for example `G1` is the first green stick. Colour letters are **R** red, **B** blue, **Y** yellow, **G** green, **K** black, **P** purple, **p** pink, **C** cyan.
  - **Arrow, distance & bearing:** Points toward the selected stick relative to where you are facing.
  - **DESIGN:** The target height of the selected stick.
  - **HERE:** Compares the ground under you to your design:
    - **CUT 0.25** — ground is `0.25 m` too high (dig down).
    - **FILL 0.25** — ground is `0.25 m` too low (add dirt).
    - **ON GRADE** — you are within `0.03 m` of target height.
    - **off design** — you are outside a pad, or further than `road half width` (default `4 m`) from a road.

### Picking a stick without opening the map

- **Numpad 3:** Select the stick nearest to you.
- **Numpad 9** / **Numpad 7:** Next / previous stick of the same colour.
- **Numpad 1:** Jump to the first stick of the next colour.

---

## The map

Press **Ctrl+M** to open a top-down view of your site. It shows terrain contour lines, all of your pads and roads, road curve guides, every stick, and an arrow showing where you are. Your mouse is free while the map is open; press **Ctrl+M** again to close it.

![The site map showing contours, pads, roads, toolbar and legend](images/map_overview.png)

- **Pan:** Click and drag the map.
- **Zoom:** Scroll the mouse wheel (zooms toward your cursor).
- **Select a stick:** Click any stick.
- **Contours:** Fill in smoothly over a second or so as the mod reads the terrain (and use your saved original ground to appear almost right away on big maps).

### The toolbar

Hover over any button on the map for a short tooltip.

- **Fit design:** Zooms to show all of your pads and roads.
- **Centre on me:** Locks the view onto your player arrow until you drag the map.
- **Layer toggles & Cut / fill:** Show or hide map layers, including a **Cut / fill** colour tint. Once original ground is captured, a **vs now / vs original** button lets you switch the tint between what is left to dig (*vs now*) and the whole job from the start (*vs original*).
- **Step:** Changes the height gap between contour lines (`auto`, `0.5`, `1`, `2`, or `5 m`).
- **EDIT:** Opens the second toolbar row for adding, moving, and deleting sticks.
- **EXPORT / IMPORT / FILES:** Export your design, import a shared design, or open the mod's folder (`<game folder>\mods\survey_design`) in Windows Explorer.

### The legend (top left)

The legend lists every colour currently on the site, whether it is a **pad** or a **road**, and how many sticks it has.

- **Click a colour's name** to make it the active colour (used when adding sticks in **EDIT** mode and by **CLEAR**).
- **Click a colour's swatch** (the coloured box) to hide or show that colour in the 3D world overlay (**Ctrl+O**). Hidden colours show a hollow swatch and `(hidden)`.

### Editing sticks on the map

Click **EDIT** on the toolbar (requires `stakeout from = sticks`, the default). Every change goes straight through the game's own stick tool and updates the 3D guide lines immediately.

![The site map in EDIT mode](images/map_edit.png)

- **Move a stick:** Drag it to a new spot. Hold **Shift** while dragging to snap it onto a curve ring of another road. Right-click while dragging (or release outside the map) to cancel.
- **Add a stick:** Right-click an empty spot on the map to plant a stick there at ground height. It is selected right away so you can adjust its height with **Numpad 8** / **Numpad 2** or **Numpad 5**.
- **Choose which colour to add to:** Click **ADD TO** to pick from all eight colours (or **as selected** to match the selected stick), or click a colour's name in the legend.
  - A colour already in use shows **IS: PAD** or **IS: ROAD** (existing colours keep their type).
  - An empty colour shows **STARTS: PAD** or **STARTS: ROAD** — click it to choose, then right-click on the map to start a brand-new pad or road.
- **Delete one stick:** Click **DELETE**, press the **Delete** key, or **middle-click** any stick on the map.
- **Clear a whole colour:** Click **CLEAR \<colour\>** twice within 3 seconds (it asks `Sure?`). One **Numpad 0** brings the entire colour back.

> **Pad peaks and dips:** Dirt Town builds a pad's outer edge from its outermost sticks. If you place a stick *inside* a pad and raise or lower it, you create a peak or a dip (like a pyramid). The map and overlay draw faint triangle lines to show the shape.

> **Game limits:** Sticks must be at least `0.5 m` apart, and each colour holds up to `256` sticks.

### The selected-stick card (top right)

Whenever you select a stick, a detail card appears in the top-right corner of the map.

![Close-up of the selected-stick card on a road stick](images/map_stick_card.png)

It shows:

- The stick's **E / N** position and **mark height**.
- The **ground height now** and **original ground height**, with cut or fill for each.
- For road sticks: the **distance and slope (grade)** to the neighbouring sticks on each side, plus curve details if it is a bend.

### Live stick editing shortcuts (while walking or driving)

You do not need the map open to tweak heights or positions. Select a stick (**Num3**, **Num7**, **Num9**, **Num1**), then:

- **Numpad 8 / Numpad 2:** Raise or lower the stick by `edit step` (default `0.1 m`).
- **Numpad 5:** Type an exact height on the numpad (`Num.` for decimal, `Num+` to toggle negative, `Num-` to backspace, **Enter** to apply, `Num*` to cancel). **Never press Backspace** — it is the game's respawn key.
- **Numpad \*:** Set every stick of this colour to the selected stick's height (instant flat pad).
- **Numpad /:** Give a road (3+ sticks) an even slope from its first stick to its last stick (instant ramp).
- **Numpad 4:** Move the selected stick to where you are standing (keeps its height).
- **Numpad 6:** Snap the selected stick onto the nearest curve ring of another road.
- **Ctrl+Numpad 0:** Delete the selected stick.
- **Numpad 0:** Undo the last edit (up to 50 edits; history clears when you switch sites).

> **Keep a backup** of your save before doing heavy live edits.

---

## The world overlay

Press **Ctrl+O** to turn the 3D world overlay on or off (on by default). It draws right through the ground so you can see your design even when it is buried or up in the air, both on foot and inside machines (chase view and cab view, including on side slopes).

![The 3D world overlay showing lines, posts, heights and cut/fill labels](images/world_overlay.png)

What you see:

- **Lines at design height:** Closed outlines for pads, and connected segments for roads.
- **Vertical posts:** From the ground to each stick, labelled with the stick's name and target height.
- **CUT / FILL / ON GRADE** at each post.
- **Leg lengths and slopes:** `+` means climbing in stick order.
- **Selected stick:** Circled and stays readable from much further away. Labels automatically avoid overlapping each other.

### Reducing clutter (Ctrl+I)

Press **Ctrl+I** to cycle through four detail levels:

1. **Focus** *(default)*: Full labels near you for the selected colour; other colours show lines, curves, nearby rings, and stick names. Press **Numpad 1** to switch which colour is in focus.
2. **Everything:** All labels for every colour out to longer distances.
3. **Stakes only:** Stick labels and lines; hides road curves and rings.
4. **Lines only:** Only lines and posts, plus the label on your selected stick.

You can also hide individual colours from the overlay by clicking their colour swatch in the map's top-left legend.

![World overlay viewed from a machine in Focus detail mode](images/world_overlay_machine.png)

---

## Original ground and cut/fill volumes

Digging changes the terrain. To know how much dirt a job really moves, the mod saves a snapshot of the untouched ground for each site (`sites\<site>_original_ground.dteg` inside `<game folder>\mods\survey_design`).

### How original ground works

- **Automatic on first visit:** A few seconds after you load a site for the first time with the mod, it quietly scans the whole map. The slip shows **CAPTURING** and a progress bar — you can keep playing while it runs.
- **Kept safely across saves:** Reloading the site never overwrites your original ground. If you installed the mod on a site you already dug, "original" means the ground as it was when the mod first saw it.
- **Manual capture or re-take (`Ctrl+L`):**
  - If a site has no snapshot yet, press **Ctrl+L** to capture it.
  - If a site is already captured (for example, after you reset a map), press **Ctrl+L twice within 4 seconds** to re-take it from the current ground. Your old snapshot is kept as a `.dteg.bak` backup.
  - Press **Ctrl+L** while a capture or re-take is running to stop it. Nothing is lost: a stopped re-take keeps your earlier snapshot. A press within 0.8 s of starting or stopping is ignored, so a hurried double-tap can't start and then stop by accident.

### Measuring cut and fill volumes (Ctrl+B)

Press **Ctrl+B** to calculate how much earth your pads and roads move. The mod samples the ground every `0.5 m` under every pad and road (using `road half width`, default `4 m` each side of a road's centreline).

![Survey slip showing cut, fill and net earthworks volumes](images/volumes_slip.png)

- **CUT:** Ground above your design that needs to be dug out.
- **FILL:** Ground below your design that needs dirt brought in.
- **NET:** Cut minus fill. **spare** means you will have leftover dirt; **short** means you need to bring in extra dirt.
- **Selected colour row:** Shows the cut and fill for just the colour you have selected.

Where original ground is captured, volumes measure against the original ground so the totals do not jump around while you dig. Press **Ctrl+B** again after editing sticks to re-measure, or to hide the numbers.

> **Note:** Volumes are shown in cubic metres (`m³`) by default, or cubic yards (`yd³`) if you set `volume units = yd3` in `survey_design.ini`. Side slopes outside pads and roads are not counted.

On the map (**Ctrl+M**), turn on **Cut / fill** to see a colour-coded heatmap of high and low areas, and toggle **vs now / vs original** to compare remaining work against the whole job.

![Site map with cut/fill tint and vs now / vs original toggle](images/map_cutfill_tint.png)

---

## Roads and curves

Dirt Town joins road sticks with straight lines. To make a smooth curve without guessing where to put every stick, use the mod's road curve guide.

You use **two colours**:

- A **guide road** (just a few sticks placed at the start, each corner of a bend, and the end — 3 or more sticks total).
- The **real road** (another colour, planted on the guide's curved rings).

### Step-by-step: build a curved road

1. **Lay the guide road:** Place sticks in one colour for the start, each bend corner, and the end (either on foot or on the map in **EDIT** mode).
2. **See the curve:** With the world overlay on (**Ctrl+O**), the mod draws yellow straights and circular arcs (white if your guide road is yellow) with **numbered rings** showing where the real road's sticks should go and each ring's height.
3. **Adjust each bend's radius:** Select a corner stick (**Numpad 7 / 9**, or click it on the map). The slip shows **BEND** (turn angle and radius) and **T / L** (tangent and arc length).
   - Press **Ctrl+Numpad 8** for a wider, gentler curve.
   - Press **Ctrl+Numpad 2** for a tighter curve (from `3 m` to `200 m`; new bends start at `15 m`).
4. **Check the bend colour:**

   | Colour | Meaning | What to do |
   |---|---|---|
   | **Green** | Your chosen radius fits cleanly | Nothing — you're good to go |
   | **Orange** | Radius was shrunk slightly to fit between neighbouring sticks | Keep it, or move neighbouring sticks further apart |
   | **Red (too tight)** | Less than `2 m` fits | Move a neighbouring stick further away |
   | **Red (too sharp)** | Turn is sharper than `150°` | Add another stick to split the turn into two bends |

5. **Plant the real road:**
   - **Fast way:** Select any stick on your guide road and press **Ctrl+Numpad 5**. The mod automatically plants a stick on every numbered ring in the first unused colour, at each ring's exact height. Press **Numpad 0** if you want to undo them all.
   - **Manual way:** Place sticks in another colour near the rings, select each one, and press **Numpad 6** to snap it onto the nearest ring (within `30 m`), or hold **Shift** and drag it onto a ring on the map. Rings fill in once a stick stands on them.

![In-world view of a guide road with curved yellow arc and numbered rings](images/road_curves_world.png)

Your chosen curve radii are saved per save in `<game folder>\mods\survey_design\sites\<site>\<save>_curve_radii.txt` so they stay set after a restart, and each save of a map keeps its own (a new game uses `unsaved_curve_radii.txt` until you first save it). They also travel with an exported design: **Ctrl+E** writes each bend's radius into the `.dtdesign` (and the `.sticks.csv`), and importing it sets the same radii on the newly planted sticks.

### Forks and junctions

You can smoothly branch one road off another (or merge a road into another):

1. Place the branch's **first stick** (or **last stick**) within `1 m` of the other road's line (not at a bend or at the very end of the other road).
2. The mod creates a smooth tangent curve that ties into the main road (**PC tie** or **PT tie**) and matches its height and slope automatically.
3. Adjust the junction's curve radius with **Ctrl+Numpad 8** / **Ctrl+Numpad 2** just like any other bend. Two sticks are enough for a branch.

![Site map showing a curved road and junction from above](images/road_curves_map.png)

---

## Sharing designs

You can export your pads and roads as a single small file to share with friends, or plant a design someone else made on your own map.

### Which folder is which?

Everything the mod writes lives in its own folder, `<game folder>\mods\survey_design` (unless you set a custom `output folder`), next to the mod's DLL. Click **FILES** on the map toolbar to open it in Windows Explorer. Game updates leave it alone, but uninstalling or wiping the mod folder (for example with a mod manager) deletes it: copy `sites\` somewhere safe first. Versions up to 0.5.0 used `Documents\Dirt Town Surveys`; the first run of this version copies those files across and leaves the old folder untouched.

| Folder | What goes here |
|---|---|
| `<game folder>\mods\survey_design\share\` | Your exported `.dtdesign` files — send these to other players |
| `<game folder>\mods\survey_design\import\` | `.dtdesign` files other players sent you |
| `<game folder>\mods\survey_design\civil3d\` | Optional CAD / Civil 3D exports (LandXML, CSV, original ground) |
| `<game folder>\mods\survey_design\sites\` | Saved original-ground snapshots (`.dteg`), and, in a folder per map, each save's curve radii (`<save>_curve_radii.txt`) and multiplayer group owners (`<save>_owners.txt`). Back this folder up before uninstalling or wiping the mod |

### Export a design to share

1. Make sure your game sticks are showing (`stakeout from = sticks`).
2. Press **Ctrl+E** (or click **EXPORT** on the map).
3. Click **FILES** on the map, open `share\`, and send the newest `<site>_<date-time>.dtdesign` file to your friend (via Discord, Nexus, etc.).

### Import a design someone sent you

1. Copy their `.dtdesign` file into `<game folder>\mods\survey_design\import\`.
2. Load the site in Dirt Town. Make sure `stakeout from = sticks` is set (the default). The site does not need any sticks yet.
3. **From the map (recommended):**
   - Open the map (**Ctrl+M**) and click **IMPORT**.
   - A list of the files in `import\` appears, showing which map each design was made on and whether its terrain matches the map you are on.
   - Pick a design from the list and press **PLANT** twice to plant it.
4. **Quick keyboard shortcut (`Ctrl+J`):**
   - Press **Ctrl+J** once to preview the newest file in `import\` (how many sticks it has and which colours it will replace).
   - Press **Ctrl+J** again within 10 seconds to plant it.
   - *(If `import\` is empty, pressing **Ctrl+J** opens the folder for you.)*

![The map import list showing available .dtdesign files and terrain match status](images/map_import_list.png)

- **What gets replaced:** Only the colours included in the file are cleared and replanted. Any other colours on your site are left untouched.
- **Undo:** Press **Numpad 0** once to undo the entire import and put your old sticks back.
- **Multiplayer:** Only the host can import designs.

> **Want to test it yourself?** Copy a `.dtdesign` file from `share\` into `import\`, clear a colour on the map, and import it back.

**File format.** A `.dtdesign` is plain text: a few header lines (`site`, `exported`, `map`, ...) and then one line per stick, `colour,mode,x,z,y[,ground[,radius]]` in the game's coordinates. `radius` is the road bend's chosen radius in metres, left out (or empty) when the bend uses the default `curve radius`, e.g. `black,road,40.0000,-20.0000,6.1000,5.950,25`. The `.sticks.csv` in `civil3d\` has the header `colour,mode,x,z,elev,radius` with the radius empty for most sticks. Files without the radius column still import. A design with radii is marked `design v2`, which mod versions before 0.6.0 refuse with "update the mod". A `.dtdesign` or `.sticks.csv` also works as the `design file` setting, its radii included.

---

## Civil 3D (optional)

If you use Autodesk Civil 3D or another CAD program, the mod supports a full round trip:

- **Export from Dirt Town:** Pressing **Ctrl+E** (or **EXPORT** on the map) also saves LandXML feature lines, a PNEZD CSV, a `dt_sticks.py` CSV, and your original ground as a LandXML surface inside `<game folder>\mods\survey_design\civil3d\`.
- **Stake out a CAD file directly:** Set `stakeout from = design` and `design file = <full path to .xml or .csv>` in `survey_design.ini` to view and stake out a design without changing your save.
- **Python helper tools (Python 3.8+):**
  - `tools\dt_survey.py` surveys the whole map (or a chosen area) while the game is loaded and unpaused.
  - `tools\dt_sticks.py` writes LandXML feature lines (named like `GreenPad` or `BlackRoad`), PNEZD CSVs, or stick CSVs straight into a save file while the game is closed or at the main menu (automatic backup saved to `backups\`).

See [PLAYER_GUIDE.md](PLAYER_GUIDE.md) for the full Civil 3D command list and coordinate-origin setup.

---

## Settings

Settings live in `<game folder>\mod_configs\survey_design.ini` (created the first time you run the game with the mod). Edit it in Notepad and save — changes apply within a second. Your settings are kept when you update the mod.

| Setting | Default | What it does |
|---|---|---|
| `hud corner` | `top left` | Corner for the survey slip (`top left`, `top right`, `bottom left`, `bottom right`) |
| `stakeout from` | `sticks` | Set to `sticks` to edit and follow your in-game sticks, or `design` to follow a CAD file |
| `design file` | *(empty)* | Full path to a LandXML or PNEZD file (only used when `stakeout from = design`) |
| `output folder` | *(empty)* | Custom folder for surveys and exports; leave empty for the mod's own folder (`<game folder>\mods\survey_design`) |
| `volume units` | `m3` | Units for cut/fill volumes: `m3` (cubic metres) or `yd3` (cubic yards) |
| `survey spacing` | `0.5` | Metres between original-ground points (`0.25` to `10`) |
| `edit step` | `0.1` | Metres each **Numpad 8 / 2** press raises or lowers a stick |
| `road half width` | `4` | Distance each side of a road's centreline counted for cut/fill |
| `road curves` | `on` | Show (`on`) or hide (`off`) the road curve guide |
| `curve radius` | `15` | Starting radius in metres for new road bends |
| `curve stick spacing` | `5` | Metres between numbered rings along a road curve (`1` to `100`) |
| `blades follow curves` | `off` | Experimental: the game's grade hold follows the mod's road curves (and bank) |
| `bank percent` | `0` | Experimental: cross-slope on road curves, outside high (`0` to `20` %) |
| `bank runoff m` | `20` | Metres of straight over which the bank runs in before and after a curve |
| `origin easting`, `origin northing` | `0` | Optional false origin added to coordinates (for Civil 3D users) |

Any keybinding can also be changed in `survey_design.ini` using the setting names in the [Key reference](#key-reference) below. Set a key to `none` to disable it.

---

## Troubleshooting & FAQ

**Numpad keys do nothing, or they spin the camera.**
Turn **Num Lock** on. When Num Lock is off, Windows sends arrow keys instead of numpad numbers.

**Nothing happens when I try to edit sticks, or the mod says editing works on the game's sticks.**
Open `<game folder>\mod_configs\survey_design.ini` and check that `stakeout from = sticks` (the default). If it still fails after a game update, the mod may not know the new game build yet: `<game folder>\mods\modloader.log` says so.

**The mod doesn't appear when I load a site.**
- Check that Dirt Town Mod Loader 4.0.1 shows its banner at the top when the game starts.
- Confirm `mod.toml` and `survey_design.dll` are directly inside `<game folder>\mods\survey_design\`.
- Check `<game folder>\mods\modloader.log` for `survey_design` messages.

**I can't see the world overlay, or a colour is missing.**
- Press **Ctrl+O** to make sure the overlay is turned on.
- Open the map (**Ctrl+M**) and check the top-left legend: if a colour has a hollow swatch and says `(hidden)`, click its swatch to show it again.
- If the slip says `WORLD: no camera yet`, look around and wait a few seconds while the mod finds the camera. If it stays stuck, include the `dt_game: camera` lines from `<game folder>\mods\modloader.log` in a bug report.

**My character respawned while I was typing a height.**
**Backspace** is Dirt Town's respawn key. When typing a height after pressing **Numpad 5**, use **Numpad -** (`Num-`) to delete a digit instead.

**Does this work in multiplayer?**
The mod is tested in single player. In multiplayer, **only the host** can edit or import sticks with the mod. The host can also choose who may edit each stick colour with **Ctrl+G** (group owners); only the host needs the mod for that. Group owners is experimental and untested in a real session, so feedback is welcome.

**How do I uninstall the mod?**
Delete `<game folder>\mods\survey_design\`. Any sticks you placed stay in your save — they are ordinary Dirt Town grade sticks. Deleting the folder also deletes `sites\` (your original-ground snapshots) and `share\`: copy them somewhere first if you want to keep them.

---

## Key reference

Press **Numpad .** (`Num.`) in game to view your active keybindings at any time.

![The in-game key card opened with Numpad dot](images/key_card.png)

### General & views

| Default key | Setting name | What it does |
|---|---|---|
| **Ctrl+U** | `show hud` | Show or hide the survey slip |
| **Numpad .** | `show keys` | Show or hide the in-game key card |
| **Ctrl+M** | `show map` | Open or close the site map |
| **Ctrl+O** | `show in world` | Show or hide the 3D world overlay |
| **Ctrl+I** | `world detail` | Cycle overlay detail: Focus, Everything, Stakes only, Lines only |
| **Ctrl+B** | `volumes` | Measure cut/fill volumes (press again to re-measure or hide) |
| **Ctrl+L** | `area survey` | Capture original ground; press twice within 4 s to re-take; press while capturing to cancel |
| **Ctrl+PageUp / PageDown** | `radius up` / `radius down` | Bigger / smaller capture area when the game reports no map size |

### Stakeout & live stick editing (`stakeout from = sticks`)

| Default key | Setting name | What it does |
|---|---|---|
| **Numpad 3** | `nearest stake` | Select the stick nearest to you |
| **Numpad 9 / 7** | `next stake` / `previous stake` | Next / previous stick of the selected colour |
| **Numpad 1** | `next colour` | First stick of the next colour |
| **Numpad 8 / 2** | `raise stake` / `lower stake` | Raise / lower the selected stick by `edit step` |
| **Numpad 5** | `type height` | Type an exact height for the selected stick |
| **Numpad \*** | `level colour` | Set every stick of this colour to the selected stick's height |
| **Numpad /** | `grade road` | Give a road (3+ sticks) an even slope from first to last stick |
| **Numpad 4** | `move stake here` | Move the selected stick to where you stand (keeps height) |
| **Numpad 6** | `snap to curve` | Snap the selected stick onto the nearest curve ring of another road |
| **Ctrl+Numpad 0** | `delete stake` | Delete the selected stick |
| **Numpad 0** | `undo edit` | Undo the last edit, clear, curve placement, or import (up to 50) |

### Road curves & sharing

| Default key | Setting name | What it does |
|---|---|---|
| **Ctrl+Numpad 8 / 2** | `curve radius up` / `curve radius down` | Make the selected bend's curve radius bigger / smaller |
| **Ctrl+Numpad 5** | `place curve sticks` | Plant sticks on every ring of the selected guide road in a free colour |
| **Ctrl+E** | `export design` | Export your design (`.dtdesign` to `share\` and CAD files to `civil3d\`) |
| **Ctrl+G** | `group owners` | Multiplayer (experimental): choose who may edit each stick colour (host) |
| **Ctrl+J** | `import design` | Import the newest `.dtdesign` from `import\` (press twice within 10 s; opens `import\` if empty) |

### While typing a height (after pressing Numpad 5)

| Key | What it does |
|---|---|
| **Numpad 0–9**, **Numpad .** | Type digits and decimal point |
| **Numpad +** | Toggle negative / positive height |
| **Numpad -** | Delete last character (cancels if empty) |
| **Enter** | Apply the height |
| **Numpad \*** | Cancel (also cancels after 30 s of inactivity) |
