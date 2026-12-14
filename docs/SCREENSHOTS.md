# Screenshot Shot List — `USER_GUIDE.md`

Save all captures in `docs\images\` using the exact filenames below. Capture at `1920x1080` (or `16:9` high resolution) in daylight so text, contour lines, and overlay labels stay crisp when scaled down on GitHub or Nexus.

**Before capturing:**
- Set `stakeout from = sticks` in `<game folder>\mod_configs\survey_design.ini`.
- Ensure original ground is captured on the site so `ORIGINAL` / `CAPTURED` and `vs now / vs original` appear.
- Keep `hud corner = top left` (default) so the screenshots match the guide text.

## Status (2026-12-14)

Taken from F8 dumps (`shot_ui.jpg` inside each dump zip, debug-dump banner cropped off). An F8 dump is the easiest
way to take the rest: set the scene, press F8, and note which shot it is.

| # | File | Status | Source dump | Note |
|---|------|--------|-------------|------|
| 1 | hero_overview.png | done | 220426 | Flower Hill, bike, every colour; **Nexus main image** |
| 2 | quick_start_pad.png | done | 222354 | on foot inside 4-stick flat Red pad (R4 8.00), slip showing DESIGN 8.000 / CUT 0.28 |
| 3 | survey_slip.png | done | 220802 | slip with CUT 0.15 and GAME / MOD row |
| 4 | map_overview.png | done | 223356 | EDIT off, 7 colours in legend with Cyan pad `(hidden)` hollow swatch, contours, curves, cut/fill tint, C1 card |
| 5 | map_edit.png | done | 221021 | EDIT row, card, curve rings, footer hint |
| 6 | map_stick_card.png | done | 221021 | R3 card with CUT on ground and original |
| 7 | world_overlay.png | done | 223225 | bright daylight on-foot view; multiple colours, posts, stick heights, leg lengths/slopes, circled K5, curve rings |
| 8 | world_overlay_machine.png | done | 220652 | in the loader, red pyramid pad, slip CUT 0.67 (mode everything, not focus) |
| 9 | volumes_slip.png | done | 222535 | slip with ORIGINAL / CAPTURED and CUT 231 m³ / FILL 187 m³ / NET +44 m³ spare |
| 10 | map_cutfill_tint.png | done | 222535 | dug pit with CUT / FILL tint, VS NOW tooltip, ORIG 7.50 in footer (EDIT row on) |
| 11 | road_curves_world.png | done | 223649 | bend stick K2 (Black road 2/5) selected; slip shows BEND 41.3° R 15.0 and T/L T 5.7 L 10.8, yellow curve arc and numbered rings visible |
| 12 | road_curves_map.png | done | 221021 | rings 1-20 on a curve; no junction |
| 13 | map_import_list.png | done | 222605 | IMPORT panel with 4 files (same terrain + older files) and PLANT buttons |
| 14 | key_card.png | done | 223232 | Num. key card with default bindings |

Do not use dump 221012: the ADD TO list there shows a Dear ImGui "Missing PopFont()" error (bug being fixed).
Hide the game's job note (top right) if you can; the Balance and control hints are fine.

**Remaining: none** (all 14 shots done).

---

## 1. `images/hero_overview.png`
- **Guide section:** Intro (*What it does*)
- **What must be on screen:** Survey slip open (`Ctrl+U`, top left), world overlay on (`Ctrl+O`) in **Focus** or **Everything** mode (`Ctrl+I`), map closed (`Ctrl+M` off), key card closed.
- **Suggested in-game situation:** Stand on high ground (or slightly elevated slope) overlooking a site with a green pad and a curved road (guide road + planted real road), with a nearby machine parked in the background for Dirt Town flavour.
- **Crop guidance:** Full `16:9` frame (no crop, or a light trim to keep the slip cleanly in the top-left corner and the full pad/road in the middle).

## 2. `images/quick_start_pad.png`
- **Guide section:** *Quick start: your first pad in 5 minutes*
- **What must be on screen:** Survey slip open showing `STAKEOUT` with `DESIGN` and `HERE` (`CUT`, `FILL`, or `ON GRADE`), world overlay on (`Ctrl+O`). One corner stick of a 4-stick flat pad selected.
- **Suggested in-game situation:** Stand just inside or beside a simple 4-corner flat pad on gently sloping ground so one side shows `CUT` and the other shows `FILL`, clearly showing how a flat pad cuts into a hill.
- **Crop guidance:** Full `16:9` frame, or slightly cropped to `~1400x800` keeping the survey slip on the left and all 4 pad posts visible.

## 3. `images/survey_slip.png`
- **Guide section:** *The survey slip*
- **What must be on screen:** Survey slip open (`Ctrl+U`) with `E`, `N`, `ELEV`, `HEADING` + compass, `ORIGINAL` + `CAPTURED` date, and the `STAKEOUT` block (`arrow`, distance, `DESIGN`, and `HERE: CUT/FILL`). Volumes (`Ctrl+B`) turned **off** so the slip stays focused on basic readout.
- **Suggested in-game situation:** Stand on a pad or road facing roughly 45° away from the selected stick so the directional arrow is clearly angled and `HERE` shows a clean `CUT` or `FILL` number (not `off design`).
- **Crop guidance:** Tight crop around the **SURVEY** slip with ~20–30 px of uncluttered terrain/sky behind it so it sits neatly as a small inline image.

## 4. `images/map_overview.png`
- **Guide section:** *The map*
- **What must be on screen:** Site map open (`Ctrl+M`), **EDIT** mode **off**. Toolbar, contours, pads, roads, player arrow, and top-left **legend** all visible. Click one colour's **swatch** in the legend so that row displays a hollow swatch and `(hidden)` as a visual example.
- **Suggested in-game situation:** Use a site with at least 2–3 colours (for example, a pad, a guide road, and a real road), zoomed via **Fit design** so everything fills the map cleanly and contours have finished loading.
- **Crop guidance:** Crop tightly to the map window border (plus ~10 px margin). Exclude the rest of the game HUD unless needed.

## 5. `images/map_edit.png`
- **Guide section:** *The map > Editing sticks on the map*
- **What must be on screen:** Site map open (`Ctrl+M`) with **EDIT** clicked so the second toolbar row is visible (`ADD TO`, `IS: PAD`/`IS: ROAD` or `STARTS: PAD`/`STARTS: ROAD`, `DELETE`, `CLEAR <colour>`), plus the footer hint mentioning middle-click. Optionally click `ADD TO` to show the colour dropdown, or hover a button to show a tooltip.
- **Suggested in-game situation:** Have a pad with an interior peak stick (showing faint triangle lines) or a road being edited, with one stick selected so `CLEAR <colour>` shows a colour name.
- **Crop guidance:** Crop tightly to the map window (or top two-thirds of the map window if focusing on the edit toolbar + sticks).

## 6. `images/map_stick_card.png`
- **Guide section:** *The map > The selected-stick card*
- **What must be on screen:** Site map open (`Ctrl+M`) with a **road stick** selected (ideally one on an already-dug or sloped section, or a bend) so the top-right selected-stick card displays `E`/`N`, mark height, ground now + cut/fill, original ground + cut/fill, and distance/grade to neighbouring sticks.
- **Suggested in-game situation:** Select a middle stick on a sloped road (3+ sticks) on a site with original ground captured.
- **Crop guidance:** Tight crop around the top-right selected-stick card plus a small slice of the map/selected stick beside it (~500–650 px wide) so every number is effortless to read.

## 7. `images/world_overlay.png`
- **Guide section:** *The world overlay*
- **What must be on screen:** World overlay on (`Ctrl+O`), detail mode set to **Everything** or **Focus** (`Ctrl+I`), map closed. Visible elements: design-height lines, vertical posts from ground to sticks, stick names and heights, `CUT`/`FILL`/`ON GRADE` labels, leg length and slope (`+` / `-`), and the circled selected stick.
- **Suggested in-game situation:** On foot, standing ~10–15 m from a pad corner or road segment so nearby labels are readable and non-overlapping against clean terrain.
- **Crop guidance:** Full `16:9` frame, or gently cropped to centre on the 3–4 nearest sticks and their labels.

## 8. `images/world_overlay_machine.png`
- **Guide section:** *The world overlay > Reducing clutter*
- **What must be on screen:** World overlay on (`Ctrl+O`) in **Focus** mode (`Ctrl+I`), survey slip open in top left. Player seated in a machine (excavator, dozer, or grader — cab view or chase view) parked on or near a pad/road so the posts align cleanly with the 3D sticks.
- **Suggested in-game situation:** Working in cab view (or close chase view) on a mild slope with two colours visible: the focused colour showing full labels and the background colour showing cleaner lines/names.
- **Crop guidance:** Full `16:9` frame to give the sense of driving with the overlay active.

## 9. `images/volumes_slip.png`
- **Guide section:** *Original ground and cut/fill volumes*
- **What must be on screen:** Survey slip open (`Ctrl+U`) after pressing `Ctrl+B` (finished measuring, not mid-progress). Must show `ORIGINAL` + `CAPTURED`, total `CUT`, `FILL`, `NET` (`spare` or `short`), and the selected colour's own volume row.
- **Suggested in-game situation:** Any site with original ground captured and at least one pad or road that has both cut and fill (so neither number is `0`).
- **Crop guidance:** Tight crop around the **SURVEY** slip (same style and ~20–30 px margin as `images/survey_slip.png`).

## 10. `images/map_cutfill_tint.png`
- **Guide section:** *Original ground and cut/fill volumes*
- **What must be on screen:** Site map open (`Ctrl+M`), **EDIT** off, **Cut / fill** tint enabled, and the **vs now / vs original** toggle clearly visible on the toolbar. Hover the cursor over a dug spot if possible so the cursor readout shows `ORIG`.
- **Suggested in-game situation:** A pad or road where you have already excavated one corner, so the cut/fill colour tint clearly shows high (cut) and low (fill) zones.
- **Crop guidance:** Crop tightly to the map window.

## 11. `images/road_curves_world.png`
- **Guide section:** *Roads and curves*
- **What must be on screen:** World overlay on (`Ctrl+O`), survey slip open (`Ctrl+U`) with a **bend (corner) stick** of a 3+ stick guide road selected so the slip shows **BEND** (angle and radius) and **T / L** (tangent and arc length). Yellow curve arc (or white on yellow road) and numbered rings with heights clearly visible in the world.
- **Suggested in-game situation:** Stand slightly uphill looking down at a 90°–120° green bend on a guide road with 5–8 numbered rings spaced cleanly along the arc.
- **Crop guidance:** Full `16:9` frame keeping both the survey slip (`BEND` / `T / L`) on the left and the curved arc + rings in the centre/right.

## 12. `images/road_curves_map.png`
- **Guide section:** *Roads and curves > Forks and junctions*
- **What must be on screen:** Site map open (`Ctrl+M`), **EDIT** off, zoomed onto a curved road and/or a second road branching off it at a tangent (`PC tie` / `PT tie`), ideally after pressing `Ctrl+Num5` so both the guide road's rings and the planted real road sticks are visible from above.
- **Suggested in-game situation:** A gentle S-curve or a main road with a smooth side-road branch tied in, framed cleanly over contour lines.
- **Crop guidance:** Crop to the map window (or a neat square/landscape crop of the map area showing the curve, rings, and junction).

## 13. `images/map_import_list.png`
- **Guide section:** *Sharing designs > Import a design someone sent you*
- **What must be on screen:** Site map open (`Ctrl+M`) with **IMPORT** clicked, showing the list of `.dtdesign` files from `<game folder>\mods\survey_design\import\`, the map each was made on, whether its terrain matches the current map, and the **PLANT** button.
- **Suggested in-game situation:** Put 2–3 `.dtdesign` files in `<game folder>\mods\survey_design\import\` — ideally at least one made on the current site (matching terrain) and one made on a different site (non-matching terrain) so players can see both states.
- **Crop guidance:** Crop tightly to the map window, or to the import panel plus the top toolbar so the list text and **PLANT** button are sharp and easy to read.

## 14. `images/key_card.png`
- **Guide section:** *Key reference*
- **What must be on screen:** In-game key card opened with **Numpad .** (`Num.`), showing the default keybindings cleanly. Close the map so the card stands out against simple terrain or sky.
- **Suggested in-game situation:** Stand looking at a plain area of grass or sky with default bindings loaded.
- **Crop guidance:** Tight crop around the key card with ~20–30 px margin.

## Gallery extras (Nexus only, not in the guide)

| File | Source dump | What it shows |
|------|-------------|---------------|
| gallery_pad_slope_cut.png | 231200 | Dozer cutting a hillside inside a sloped blue pad (legs -12% / +7%), so the cut follows the slope instead of one deep level bench; red cut / blue fill contours, the road's curve behind |
| gallery_layered_cut_slip.png | 232426 | Same cut a layer later, slip showing HERE FILL 0.08 against the red road, world detail "focus" |
| gallery_road_and_pad_above.png | 231303 | From above: the sloped pad on the hill and the red road running down past it with its curve and grade labels |

Suggested Nexus caption: "Use a sloped pad as a temporary target to take a hillside down in layers instead of digging one deep cut."
