# Nexus Mods page (draft)

Not shipped in the zip. Paste the parts into the Nexus upload form.

## Name

Survey and Design

## Summary (one line, max 255 characters; this one is 223)

Survey, design and check earthworks in game: a survey slip, the original ground, an editable site map with
contours, road curves, stakeout to the grade sticks, cut and fill volumes, and optional Civil 3D LandXML round trip.

## Category

Gameplay (or Utilities)

## Requirements

- Dirt Town 0.2.0, build 25c710534b58 (the update of 2026-12-13)
- Dirt Town Mod Loader 4.0.1 (https://github.com/veilednet/DirtTownModLoader)
- Optional: Python 3.8+ for the two tools in `tools\`

In the Nexus requirements box, add the Mod Loader as an off-site requirement (the GitHub link above).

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
[*][b]Share designs[/b]: export a small .dtdesign file and another player plants the same pads and roads.
[/list]

[size=4][b]Requirements[/b][/size]
[list]
[*]Dirt Town 0.2.0, build 25c710534b58 (the update of 2026-12-13).
[*][url=https://github.com/veilednet/DirtTownModLoader]Dirt Town Mod Loader 4.0.1[/url].
[*]Optional: Python 3.8+ for the two tools in tools\.
[/list]

[size=4][b]Install[/b][/size]
[list=1]
[*]Install [url=https://github.com/veilednet/DirtTownModLoader]Dirt Town Mod Loader 4.0.1[/url] first, as its page says.
[*]Close the game. Copy the [b]survey_design[/b] folder from the zip into [b]<game folder>\mods\[/b], so that [b]mods\survey_design\mod.toml[/b] and [b]survey_design.dll[/b] sit there.
[*]Turn [b]Num Lock[/b] on (most keys are on the numpad) and load a site. Press [b]Num .[/b] in game for the list of keys.
[/list]
Settings are in [b]<game folder>\mod_configs\survey_design.ini[/b]. Your files (shared designs, original-ground snapshots, CAD exports) go in [b]<game folder>\mods\survey_design[/b]: share\, import\, civil3d\ and sites\. Versions up to 0.5.0 used Documents\Dirt Town Surveys; the first run copies those files across without overwriting anything. The full player guide is in [b]docs\PLAYER_GUIDE.txt[/b] in the zip.

[size=4][b]Compatibility[/b][/size]
For Dirt Town 0.2.0 build 25c710534b58 with Dirt Town Mod Loader 4.0.1. Tested in single player.
The mod checks the game build first. On a build it does not know, the address-based features (live sticks, design height, camera) turn themselves off, with a note in mods\modloader.log, rather than guess. A game update may turn them off until the mod is updated.
Multiplayer group owners (Ctrl+G) is experimental: only the host needs the mod, but it has not been tried in a real multiplayer session yet.

[size=4][b]Known conflicts[/b][/size]
[list]
[*][b]CAEG Smooth Grading[/b] and [b]Road Stake Grades[/b] were made for the old game build. Keep them out of mods\ until they are updated.
[*][b]Blades follow curves[/b] (off by default) hooks the same game code as CAEG Smooth Grading.
[/list]

[size=4][b]Experimental features[/b][/size]
These are off by default and not yet confirmed in game. Feedback is welcome.
[list]
[*][b]Blades follow curves[/b] (blades follow curves = on): the game's grade hold, grade grid and cab target line follow the mod's road curves.
[*][b]Banked turns[/b] (bank percent, bank runoff m): a cross-slope on every road curve, outside high.
[*][b]Multiplayer group owners[/b] (Ctrl+G): the host picks which players may edit each stick colour. Only the host needs the mod, and nothing is hooked until the host turns checking on.
[/list]

[size=4][b]Is it safe?[/b][/size]
This is a code mod: a DLL (survey_design.dll) loaded by the open-source Dirt Town Mod Loader. Antivirus and the Nexus file scan are expected to be clean, but you can check the file yourself before you install it. The source is MIT licensed.

[size=4][b]Reporting bugs[/b][/size]
Post on the [b]Bugs[/b] tab. Please give:
[list=1]
[*]The game build and mod version: the first line starting with survey_design in [b]<game folder>\mods\modloader.log[/b].
[*]The modloader.log file itself.
[*]An F8 dump if you can: press F8 when it goes wrong, then Esc menu > OPEN DUMPS FOLDER, and attach the newest zip.
[*]The steps: what you did, what you expected and what happened.
[/list]

[size=4][b]Uninstall[/b][/size]
Delete [b]<game folder>\mods\survey_design[/b]. This also deletes the mod's own files in it (sites\, share\, import\, civil3d\), including the original-ground snapshots in sites\: copy sites\ somewhere first if you want to keep them. Your saves keep any sticks you placed; they are ordinary game sticks. Settings stay in mod_configs\survey_design.ini until you delete it.

[size=4][b]Credits[/b][/size]
Built on the Dirt Town Mod Loader by veilednet (MIT). MIT licence.
```

## Files

- Main file: `survey_design-0.6.0.zip` (from `package.bat`), version 0.6.0

## Images to take (in game)

1. The map with contours, a pad and a curved road (Ctrl+M).
2. The world overlay on a road with its curve rings.
3. The slip with cut / fill and the volumes rows.
4. A pad with a raised middle stick (pyramid).

## Permissions (suggested)

Open source under MIT: others may use and modify with credit. Fill in the Nexus permission toggles to match.

## Upload form notes (research 2026-12-14)

- Game page exists: https://www.nexusmods.com/games/dirttown (no game request needed).
- Requirement link: the loader is on Nexus at https://www.nexusmods.com/dirttown/mods/87 (uploader "keemm4",
  not veilednet; confirm it is the same project/version 4.0.x before linking) — otherwise link the GitHub releases.
- Tags: Nexus requires an AI tag for mods made with generative AI ("AI Assisted" needs evidence of human-led work,
  e.g. the commit history; new rules from 2 Jan 2027). https://help.nexusmods.com/article/28-file-submission-guidelines
- Files are virus-scanned (internal + VirusTotal); a flagged DLL is quarantined until a moderator reviews it.
- No Vortex support for Dirt Town expected: manual download only.
- Use semantic versions (file version 0.6.0), enable the Bugs tab, set permissions to match MIT.
