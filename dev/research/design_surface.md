# Dirt Town 0.2.0: the grade-stick design surface

Researched 2026-12-13. Companion to [grade_stick_visuals.md](grade_stick_visuals.md).

## How to read this

Web sources give almost no numbers for this. Most answers below come from **reading the installed game**, which went beyond the web-only brief:

- **[exe]** = static disassembly of `dirttown.exe`, build `5c25db8fe242` (dumpbin). Nothing was run or changed.
- **[data]** = TOML copied out of `data.pack` with the loader's read-only `tools/dt_files.py`.
- **[mod]** = README of a mod already installed in `Dirt Town\mods`.

None of the [exe] findings has been tested in game yet. "High" means the code is unambiguous to me; "medium" means I traced it but not every branch; "guess" is marked. The addresses are listed at the end so they can be re-checked.

**Before any in-game test:** `CAEG Smooth Grading` is installed and changes the road surface. Press **F7** to switch it off, or you are not testing the stock game.

## Short answers

| Question | Answer |
|---|---|
| Road width | The design surface has **no width**. It is defined at any distance from the line. |
| Cross-section | Level. No crown, banking, shoulders or side slopes. |
| Past the end sticks | The end segment's slope **carries on** (linear, no limit). |
| Pad triangulation | **Delaunay** of the stick positions. Convex: a notch gets filled. |
| Outside a pad | The edge triangles' planes carry on. No side slopes. |
| Road link order | **Placement order is ignored.** The game builds a short open path through the sticks. |
| Stick cap | **256 per colour**, not 256 per map. 8 colours. |
| Minimum spacing | 0.5 m, across all colours. No maximum. |

## 1. Road mode geometry

**Design surface** (confidence: high) [exe]
- The centreline is straight segments between sticks. The design height at any (x, z) is the stick-to-stick linear grade at the closest point on that line.
- Level at right angles to the line, at any distance. There is no half-width constant and no cut-off.
- Before the first stick and after the last, the end segment's slope is extrapolated.
- Outside a bend (the wedge where neither segment has a perpendicular foot) the height is the corner stick's mark.
- One stick = a level plane everywhere at its mark. Two sticks = an unbounded sloped plane.

**Kink rounding** (confidence: high) [exe] [data]
- `sticks.toml` has `soft = 1.0`. Within 1 m along the line of an interior stick, the two grades are blended: `y = y_this + 0.5*(y_other - y_this)*(1 - smoothstep(d / 1.0))`, where `d` is the distance to the stick.
- The height at the stick is exact. The largest departure from the straight grades is about `0.128 × (change in slope)`: 1.3 cm for a 10 % break.

**Where legs come close** (confidence: medium) [exe]
- If a point is near more than one part of the line, the results are blended by distance: `x = min(1, 2(d - dmin)/(d + dmin))`, weight `1 - smoothstep(x)`. Parts more than 3× farther than the closest are ignored. A second factor stops one continuous stretch being counted twice.
- So inside a sharp bend, or between switchback legs, the height changes smoothly from one leg to the other. It can look like a cross-slope.

**The drawn width is only a picture**
- Videos show cross-ribs about every 2–2.5 m reaching about 3–4 m each side, with no crown or ditch ([TeleMenace 1:25](https://www.youtube.com/watch?v=XFVTaLBKyik&t=85s), [SizzlingPopcorn 2:16](https://www.youtube.com/watch?v=dbQe9uOb6NM&t=136s)).
- `look.toml [grade]` has `string_half = 3.0` and `string_tie = 2.0` [data]. **Guess:** 6 m drawn width with ribs every 2 m (medium confidence; it matches the videos).
- A fan wiki mentions a "width indicator" but gives no number ([dirttownwiki.wiki](https://dirttownwiki.wiki/en/construction/dirt-town-road-building)).

**Not stick geometry:** `roads.toml` (`shoulder = 0.5`, `[grade] max = 0.08`, lane widths) appears to belong to the game's map roads. I saw no use of it in the stick code.

**Cross slope:** players confirm there is no setting and work around it with pads or two rows of sticks ([Cross Slope thread](https://steamcommunity.com/app/5275590/discussions/0/568179071588154459/)).

## 2. Pad mode geometry

**Triangulation** (confidence: high) [exe]
- Bowyer–Watson Delaunay on (x, z). Not a fan, and not placement order: sticks are sorted by x then z first.
- Sticks inside the outline are ordinary vertices.
- 5+ sticks and concave outlines: the triangulation covers the convex hull. An L-shaped layout gets its notch filled.
- One exception: a triangle with one outline edge and **both** angles on that edge under **5°** is removed (repeated until none are left).
- You cannot choose a diagonal. For four corners that are not coplanar, the Delaunay test decides the fold; a true rectangle is a tie.

**Fallbacks** (confidence: high) [exe]
- 1–2 sticks, or sticks in a straight line (all within 0.1 % of the longest spacing of one line), behave as road mode.

**Creases** (confidence: high for inside the pad) [exe]
- Within `soft = 1.0` m of the nearest interior edge, the two triangle planes are blended with the same formula as the road. Sticks and the edge line itself stay exact.

**Outside the outline** (confidence: high that it continues; medium on the blend) [exe]
- The plane of the nearest or facing edge triangle is extended with no limit. Where several edges face the point, their planes are weighted by angle and distance.
- A flat pad therefore reads level everywhere, not just inside it.
- The **drawn** contours and wireframe stop at the outline ([SizzlingPopcorn 4:56](https://www.youtube.com/watch?v=dbQe9uOb6NM&t=296s)). That is display only.

**Mode is per colour** (confidence: high): changing one stick changes all sticks of that colour ([thread](https://steamcommunity.com/app/5275590/discussions/0/568179071588093274/); the save and memory layout also store one mode per colour).

## 3. Link order for roads

**Algorithm** (confidence: high) [exe]. It is "farthest insertion" for an open path:
1. Start with the two sticks that are farthest apart.
2. Take the unused stick whose distance to its nearest used stick is largest.
3. Insert it where it adds the least length: before the start, between two neighbours, or after the end.
4. Repeat. Then point the path from the smaller x (west) to the larger; ties go by z.

- Placement order and stick ID play no part. Moving one stick can re-route the whole colour.
- This is not nearest-neighbour chaining, though players describe it that way. It is a heuristic, so it is not guaranteed to be the shortest path.

**Player reports** (confidence: high that the problem is real)
- Switchbacks cross-link and auto-grade builds a ~60° jump; asks for placement order ([grade sticks connecting in wrong order](https://steamcommunity.com/app/5275590/discussions/0/568179071588205716/), Dec 7).
- "It attaches to the nearest of that color" (same thread).
- Requests to choose connections ([Suggested changes](https://steamcommunity.com/app/5275590/discussions/0/571557082000742311/), [Roadmap, ideas](https://steamcommunity.com/app/5275590/discussions/0/571557082000602166/)).

**Workarounds**
- One colour per leg, with a small pad on the hairpin ([same thread](https://steamcommunity.com/app/5275590/discussions/0/568179071588205716/), [dirt-town.net](https://dirt-town.net/grade-sticks), unofficial).
- **Inference:** keep the spacing along a leg clearly smaller than the gap between legs.

## 4. Grade grid (G) and contours

**What they compare against** (confidence: medium-high)
- Terrain against that colour's design surface described above. The machine grade hold uses the same evaluator; the Smooth Grading README also says the grid and hold "follow exactly the same curve" [mod].
- "Nearest" hold mode picks the colour of the nearest **stick** (not the nearest line or triangle), with no distance limit [exe] (high). "Level Ground" is a fixed height.

**Display settings**, `look.toml [grade]` [data]. The values are certain; **the meanings are guesses from the names**.

| Key | Value | Likely meaning |
|---|---|---|
| `grid_step` | 1.0 | grid spacing, m |
| `grid_reach` | 30.0 | how far the grid is drawn from the sticks/line, m |
| `grid_edge` | 5.0 | edge band or fade distance, m |
| `grid_tol` | 0.03 | on-grade (green) tolerance, m |
| `grid_full` | 0.3 | error at full colour strength, m |
| `map_step` | 0.1 | contour interval, m (matches the videos) |

- Videos show 0.10 m contours ([SizzlingPopcorn 4:45](https://www.youtube.com/watch?v=dbQe9uOb6NM&t=285s)). Earlier research estimated a 15–20 m road corridor each side; `grid_reach = 30` suggests it may be wider. Not confirmed: I did not trace the drawing code.
- G cycles Off / Auto / On; the official [Dec 7 patch](https://store.steampowered.com/news/app/5275590/view/689775938650507251) added switching the grid off with the same press.

## 5. Limits

| Limit | Value | Source | Confidence |
|---|---|---|---|
| Sticks per colour | 256 (add is refused: "the area is full"; the save check also uses 256) | [exe] | high |
| Sticks per map | so 8 × 256 = 2048; I found no separate total | [exe] | medium |
| Colours | 8 | [exe] [data] | high |
| Height step | 0.02 m (`step`) | [data] | high |
| Height steps | ±100,000 | [exe] | high |
| Minimum gap | 0.5 m (`min_gap`), checked against **all** colours | [exe] [data] | high |
| Maximum gap | none found | [exe] | medium-high |
| Coordinates | within ±100,000 m | [exe] | high |
| Placement reach / pick radius / pull | 2.5 m / 0.3 m / 0.5 s | [data] | high |

This **corrects** the earlier "256 total map-wide" note. The "Unlimited Grading Sticks" description (256 → 512 or 9,999, [Nexus 146](https://www.nexusmods.com/dirttown/mods/146), seen only as a search snippet) fits a per-colour cap.

## 6. What the other mods show

Nexus pages refuse automated fetches (HTTP 403), so web details are from search snippets.

| Mod | What it shows |
|---|---|
| [Smooth Grading](https://www.nexusmods.com/dirttown/mods/243) (installed: 1.0.0; Nexus lists a newer one) | Stock road = straight lines with a kink per stick. It hooks 6 grade functions, so grid and hold change together. Road only; pads stay stock. |
| [Road Grade Slope / "Road Stake Grades" 0.3.1](https://www.nexusmods.com/dirttown/mods/275) (installed) | Reads live sticks; works out neighbours from geometry, then signs slopes from lower to higher stick ID. Its direction can differ from the game's west-to-east order. |
| [Unlimited Grading Sticks](https://www.nexusmods.com/dirttown/mods/146) | Raises the cap; grading behaviour unchanged. |
| [PAVER 6908](https://www.nexusmods.com/dirttown/mods/231) | Follows grade sticks plus asphalt thickness. Its 2.44–4.58 m width is the paver's own, not the game's. |
| [Useful Functions](https://www.nexusmods.com/dirttown/mods/174) | Can hide sticks. |
| [RaresKeY/dirt-town-mods](https://github.com/RaresKeY/dirt-town-mods/blob/main/mods/vehicle-framework/src/vf_grade_grid.h) | Public source that calls the game's own area sampler. It labels the modes "pad TIN" and "road polyline", which agrees with the above. |

## What this means for Civil 3D import (inference)

- Straight grades and TIN faces will match the game to within a few cm (the 1 m rounding).
- Point order in the import does not matter for roads.
- A road design cannot carry crown or cross slope through road mode. Use pad mode with stick rows along both edges and check that the Delaunay fold lines are the ones you want.
- Split concave pads into convex pieces, one colour each (8 colours at most). Each piece still extends forever, and "Nearest" switches by nearest stick.
- A cut/fill readout in the mod can call the game's sampler instead of re-implementing the rules (below).

## Addresses (build 5c25db8fe242, image base 0x140000000)

| What | RVA / offset |
|---|---|
| Sample one area: height and gradient | `0x4CA250` |
| Evaluator core | `0x4C4C40` |
| Road segment profile / triangle plane | `0x4C35C0` / `0x4C39C0` |
| Surface builder (Delaunay, road path) | `0x4C7390` |
| Road path ordering | `0x4C3D80` |
| Stick add/edit checks | `0x4CA460` |
| Nearest colour | `0x4CAEB0` |
| World: stick areas / built surfaces / `[sticks]` settings | `+0x1610` (0x20 each) / `+0x1710` (0x60 each) / `+0x1A3C` |

Sampler arguments, read from its caller at `0xC68950`: `(rcx = world+0x1618+area*0x20, rdx = world+0x1710+area*0x60, r8 = world+0x1A3C, xmm3 = x, then on the stack z, float* y, float* gx, float* gz)`; returns nonzero if valid. Check the bytes before calling it.

## Experiments to confirm in game (about 5 minutes each)

Switch Smooth Grading off (F7). Read the design height as survey HUD elevation plus or minus the cut/fill on a machine's grade screen.

1. **No width.** Two road sticks 20 m apart, marks differing by 1 m. Read the target 3 m, 10 m and 30 m to the side of the midpoint. Expect the same value (midpoint mark) at all three.
2. **End extrapolation.** Same sticks. Drive 20 m past the higher one. Expect the target to be the higher mark + 1 m.
3. **L bend.** Three road sticks in an L, 15 m legs, three different marks. Outside the corner expect the corner mark. Inside, expect a blend of the two legs.
4. **Kink rounding.** Three road sticks in a line 10 m apart, marks 0 / +2 / 0 m. At the middle stick expect exactly +2. 0.4 m to either side, expect about 1.97, which is 5 cm above the straight grade of 1.92 (the top is rounded flat).
5. **Order.** Place four road sticks in a zig-zag in order, note the wireframe. Remove them and place the same spots in a scrambled order. Expect the same wireframe.
6. **Concave pad.** Six pad sticks in an L, one level, grid On. Expect the drawn wireframe to fill the notch, with a line between the two arm-end sticks. Then raise one outer stick by 1 m and see which triangles tilt.
7. **Beyond a pad.** Tilted rectangle pad (two corners 1 m higher). Read 10 m beyond the high edge: expect the slope to continue upward.
8. **Grid extent.** One road line on open ground, grid On. Walk out sideways until the lines stop and measure with the HUD. Compare with 30 m.
9. **Cap.** In a save copy, give one colour 256 sticks (stick import tool). Try to plant a 257th of that colour (expect "the area is full"), then one of another colour (expect success).
10. **Contour step and tolerance.** On flat ground set a one-stick pad 0.50 m below the surface. Count the contour bands on a slight slope nearby and note where green starts (0.02 or 0.03 m).
