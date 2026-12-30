# Offline visual checks

Draws the survey map and minimap without the game and compares them with reviewed pictures. Run from the checkout root:

```powershell
.\mod\tests\visual.bat
```

Needs Python 3.11+, the C++ tools used for the mod, and the Windows fonts listed below. It never opens Dirt Town or a
window. Add case names to draw fewer, for example `visual.bat map-1080 minimap-1080`.

| Exit | Meaning |
|---|---|
| 0 | Every picture matches its reference |
| 1 | A picture changed, has no reference, or a reference has no case |
| 2 | No verdict: a build, font or scene problem |

Open `mod/tests/build/visual/report.html` for the result. Each changed case has `reference.png`, `current.png` and
`difference.png` under `cases/<case>/`, with differing pixels in red. Git ignores this folder and the next run replaces it.

## What is real and what is simulated

The production `mapview::Draw` and `minimap::Draw` do the drawing. Roads, pads, curves, banks and surfaces come from the
mod's own code. These are substitutes:

- **Terrain** is a formula. **Machines** are bare positions.
- **Fonts** are Arial, Arial Bold, Arial Black, Courier New and Courier New Bold, with Microsoft YaHei for Chinese.
  The game supplies its own faces, so text width and wrapping can differ there.
- **Renderer** is `raster.h`, a software version of the DirectX one. The game world behind the map is flat grey.
- **Input** is absent. No hover, open menus or typing.

A match means the drawing code still gives the reviewed result with this data. Check fonts, live data, input and the
real renderer in the game.

## Cases

| Case | Covers |
|---|---|
| `map` | Roads, pads, banks, contours, machines and the selection panel |
| `map-clustered` | Close sticks, tight bends and parked machines competing for label space |
| `map-wide` | The furthest zoom the map allows |
| `map-contours` | Existing, proposed and cut / fill contours with banded tint, seated vehicle |
| `map-satellite` | Gravel, asphalt, sand and grass under contours and a design |
| `map-zh` | `map` in Simplified Chinese |
| `minimap` | Every zoom in metres or feet, no heading, a hidden colour, lines off, no position |

Each runs as `-1080` (1920 x 1080, UI scale 1) and `-1440` (2560 x 1440, UI scale 4/3). The minimap has no translated
text, so it has no Chinese case.

## Repeatability and tolerance

Every case is drawn twice in separate processes, and any difference between the two is an error. The scenes use a fixed
time step and lift the map's per-frame time limits, so PC speed has no effect.

A pixel differs when a colour channel is off by more than 8 of 255. A case fails above 12 differing pixels. When this was
set, building for AVX2 or without optimization changed at most 4 pixels. Making the 6-unit machine symbol one unit wider
changed at least 24. Other compiler versions and PCs have not been tried.

`references/fonts.json` records the font files used. If a case fails and this PC has different font files, the run gives
no verdict (exit 2).

## Accepting an intended change

1. Run the check and look at all three pictures for each changed case.
2. Copy the command from the report. It names the case and the ID of the picture you looked at:
   `.\mod\tests\visual.bat accept map-1080=0123456789ab`
3. Commit the new picture with the code change and say why it changed. Review it in the Git diff.

There is no way to accept everything unseen. An ID that is not the latest picture is refused. After a font update, every
case must be accepted together.

## Adding a case

Edit [`scenes.cpp`](../mod/tests/visual/scenes.cpp):

1. Write a function that takes `Run`. Set up its data first, then pass `run` whatever draws one frame. `Rig` prepares
   the map: choose a site, call `View(x, z, pixels per metre)`, and set `MapState` or `MapInput` fields.
2. Add it to `kCases`, with `BOTH` for the two resolutions.
3. Use fixed values only: no clock, random numbers, files or key state.
4. Run it, inspect the pictures and accept them.

Other windows work the same way if their drawing code can be included without the game. References are about 5 MB in
all and every refresh stays in Git history, so extend an existing case where one fits.

The comparison and accept rules are tested by `dev/test_visual.py`. The visual check itself is run by hand. It is not
part of `run_tests.bat`, betas or the release gate.
