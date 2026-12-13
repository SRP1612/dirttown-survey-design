# Nexus Mods page (draft)

Not shipped in the zip. Paste the parts into the Nexus upload form.

## Name

Survey and Design

## Summary (one line, max 255 characters)

Survey, design and check earthworks in game: a survey slip, the original ground, an editable site map with
contours, road curves, stakeout to the grade sticks, cut and fill volumes, and optional Civil 3D LandXML round trip.

## Category

Gameplay (or Utilities)

## Requirements

- Dirt Town Mod Loader 3.0.0 (https://github.com/veilednet/DirtTownModLoader)
- Optional: Python 3.8+ for the two tools in `tools\`

## Description (BBCode)

```
[size=5][b]Survey and Design[/b][/size]
Surveying and grade-control tools for Dirt Town. Plan a pad or a road with the game's grade sticks, see it in the world and on a map, and check your cut and fill as you dig.

[size=4][b]Features[/b][/size]
[list]
[*][b]Survey slip[/b]: easting, northing, elevation and a compass, with cut / fill to the design where you stand.
[*][b]Original ground[/b]: the whole map is captured on your first visit to a site, before you dig; volumes measure against it.
[*][b]Site map[/b] (Ctrl+M): contours of the ground and of your design, cut / fill tint, road curves and every stick.
[*][b]Edit on the map[/b]: drag sticks to move them, right-click to add, middle-click to delete, start new pads and roads in any colour. Everything goes through the game's own stick tool, and every edit can be undone.
[*][b]Pads like the game builds them[/b]: a stick inside a pad makes a peak or a dip.
[*][b]Road curves[/b]: bends with PC / PT curves and a radius per bend; numbered rings show where to put sticks, and Ctrl+Num5 plants them all.
[*][b]Design in the world[/b]: posts, leg lengths and slopes, with detail modes so it never gets cluttered.
[*][b]Live stick editing[/b]: raise, lower, type a height, level a colour, ramp a road.
[*][b]Cut and fill volumes[/b] (Ctrl+B) in m³ or yd³.
[*][b]Civil 3D (optional)[/b]: export the design and the original ground as LandXML; import feature lines back as grade sticks with dt_sticks.py.
[/list]

[size=4][b]Install[/b][/size]
[list=1]
[*]Install [url=https://github.com/veilednet/DirtTownModLoader]Dirt Town Mod Loader 3.0.0[/url].
[*]Close the game. Copy the [b]survey_design[/b] folder from the zip into [b]<game folder>\mods\[/b].
[*]Turn [b]Num Lock[/b] on and load a site. Press [b]Num .[/b] in game for the list of keys.
[/list]
Settings are in [b]<game folder>\mod_configs\survey_design.ini[/b]. The full player guide is in [b]docs\PLAYER_GUIDE.md[/b] in the zip.

[size=4][b]Compatibility[/b][/size]
Tested on Dirt Town 0.2.0 (build 5c25db8fe242). The mod finds what it needs in the game by checking it first, and turns a feature off (with a note in mods\modloader.log) rather than guessing when a game update changes something. The live stick features may stop working after a game update until the mod is updated.
Single player. Not tested in multiplayer.

[size=4][b]Uninstall[/b][/size]
Delete [b]<game folder>\mods\survey_design[/b]. Your saves keep any sticks you placed; they are ordinary game sticks.

[size=4][b]Credits[/b][/size]
Built on the Dirt Town Mod Loader by veilednet (MIT). MIT licence.
```

## Files

- Main file: `survey_design-0.5.0.zip` (from `package.bat`)

## Images to take (in game)

1. The map with contours, a pad and a curved road (Ctrl+M).
2. The world overlay on a road with its curve rings.
3. The slip with cut / fill and the volumes rows.
4. A pad with a raised middle stick (pyramid).

## Permissions (suggested)

Open source under MIT: others may use and modify with credit. Fill in the Nexus permission toggles to match.
