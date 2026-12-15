# Screenshot shot list — `docs/GUIDE.md`

Save all captures in `docs\images\` (big full-screen shots as .jpg, quality 88) using the exact filenames below. Capture at `1920x1080` (or `16:9` high resolution) in daylight so text, contour lines, and overlay labels stay crisp when scaled down on GitHub or Nexus.

**Before capturing:**
- Set `stakeout from = sticks` in `<game folder>\mod_configs\survey_design.ini`.
- Ensure original ground is captured on the site so `ORIGINAL` / `CAPTURED` and `vs now / vs original` appear.
- Keep `hud corner = top left` (default) so the screenshots match the guide text.

## Status (2026-12-14; what to retake: see *Nexus refresh checklist* below the 14 shot sections)

Taken from F8 dumps (`shot_ui.jpg` inside each dump zip, debug-dump banner cropped off). An F8 dump is the easiest
way to take the rest: set the scene, press F8, and note which shot it is.

| Done | # | File | Status | Source dump | Note |
|:----:|---|------|--------|-------------|------|
| [ ] | 1 | hero_overview.jpg | done, **weak** | 220426 | Flower Hill, bike, every colour. No longer the Nexus main image (cluttered, `R 15 does not fit`, `off design`); guide-only, retake optional (R5) |
| [x] | 2 | quick_start_pad.jpg | done | 222354 | on foot inside 4-stick flat Red pad (R4 8.00), slip showing DESIGN 8.000 / CUT 0.28 |
| [ ] | 3 | survey_slip.png | done, **retake** (R4) | 220802 | slip with CUT 0.15 and GAME / MOD row (purple mismatch row looks like a bug) |
| [ ] | 4 | map_overview.jpg | **retake** (R1) | 223356 | old toolbar. Was: EDIT off, 7 colours in legend with Cyan pad `(hidden)` hollow swatch, contours, curves, cut/fill tint, C1 card |
| [ ] | 5 | map_edit.jpg | **retake** (R1) | 221021 | old toolbar. Was: EDIT row, card, curve rings, footer hint |
| [ ] | 6 | map_stick_card.png | done (check) | 221021 | card crop only, probably still fine; retake with R1 if the card changed. Was: R3 card with CUT on ground and original |
| [ ] | 7 | world_overlay.jpg | done, **weak** | 223225 | marketing: cluttered, has a `does not fit` warning; guide-only, retake optional (R5). Was: bright daylight on-foot view; multiple colours, posts, stick heights, leg lengths/slopes, circled K5, curve rings |
| [x] | 8 | world_overlay_machine.jpg | done | 220652 | in the loader, red pyramid pad, slip CUT 0.67 (mode everything, not focus) |
| [x] | 9 | volumes_slip.png | done | 222535 | slip with ORIGINAL / CAPTURED and CUT 231 m³ / FILL 187 m³ / NET +44 m³ spare |
| [ ] | 10 | map_cutfill_tint.jpg | **retake** (R1, R2) | 222535 | old toolbar, and tint now follows curves + side slopes. Was: dug pit with CUT / FILL tint, VS NOW tooltip, ORIG 7.50 in footer (EDIT row on) |
| [x] | 11 | road_curves_world.jpg | done | 223649 | bend stick K2 (Black road 2/5) selected; slip shows BEND 41.3° R 15.0 and T/L T 5.7 L 10.8, yellow curve arc and numbered rings visible |
| [ ] | 12 | road_curves_map.jpg | **retake** (R1) | 221021 | old toolbar (if it is in frame). Was: rings 1-20 on a curve; no junction |
| [ ] | 13 | map_import_list.jpg | **retake** (R1) | 222605 | old toolbar (IMPORT now under SHARE); 0.8.1 moved `import\` to `mod_configs\survey_design\`. Was: IMPORT panel with 4 files (same terrain + older files) and PLANT buttons |
| [ ] | 14 | key_card.png | **retake** (R3) | 223232 | card is now two columns and has bank / bake / Num+ rows |

Do not use dump 221012: the ADD TO list there shows a Dear ImGui "Missing PopFont()" error (bug being fixed).
Hide the game's job note (top right) if you can; the Balance and control hints are fine.

**Phase 1 status:** 14/14 done (plus 3 gallery shots below). **Phase 2 status:** 10 pending captures listed at the bottom of this file.

---

## 1. `images/hero_overview.jpg`
- **Guide section:** Intro (*What it does*)
- **What must be on screen:** Survey slip open (`Ctrl+U`, top left), world overlay on (`Ctrl+O`) in **Focus** or **Everything** mode (`Ctrl+I`), map closed (`Ctrl+M` off), key card closed.
- **Suggested in-game situation:** Stand on high ground (or slightly elevated slope) overlooking a site with a green pad and a curved road (guide road + planted real road), with a nearby machine parked in the background for Dirt Town flavour.
- **Crop guidance:** Full `16:9` frame (no crop, or a light trim to keep the slip cleanly in the top-left corner and the full pad/road in the middle).

## 2. `images/quick_start_pad.jpg`
- **Guide section:** *Quick start: your first pad in 5 minutes*
- **What must be on screen:** Survey slip open showing `STAKEOUT` with `DESIGN` and `HERE` (`CUT`, `FILL`, or `ON GRADE`), world overlay on (`Ctrl+O`). One corner stick of a 4-stick flat pad selected.
- **Suggested in-game situation:** Stand just inside or beside a simple 4-corner flat pad on gently sloping ground so one side shows `CUT` and the other shows `FILL`, clearly showing how a flat pad cuts into a hill.
- **Crop guidance:** Full `16:9` frame, or slightly cropped to `~1400x800` keeping the survey slip on the left and all 4 pad posts visible.

## 3. `images/survey_slip.png`
- **Guide section:** *The survey slip*
- **What must be on screen:** Survey slip open (`Ctrl+U`) with `E`, `N`, `ELEV`, `HEADING` + compass, `ORIGINAL` + `CAPTURED` date, and the `STAKEOUT` block (`arrow`, distance, `DESIGN`, and `HERE: CUT/FILL`). Volumes (`Ctrl+B`) turned **off** so the slip stays focused on basic readout.
- **Suggested in-game situation:** Stand on a pad or road facing roughly 45° away from the selected stick so the directional arrow is clearly angled and `HERE` shows a clean `CUT` or `FILL` number (not `off design`).
- **Crop guidance:** Tight crop around the **SURVEY** slip with ~20–30 px of uncluttered terrain/sky behind it so it sits neatly as a small inline image.

## 4. `images/map_overview.jpg`
- **Guide section:** *The map*
- **What must be on screen:** Site map open (`Ctrl+M`), **EDIT** mode **off**. Toolbar, contours, pads, roads, player arrow, and top-left **legend** all visible. Click one colour's **swatch** in the legend so that row displays a hollow swatch and `(hidden)` as a visual example.
- **Suggested in-game situation:** Use a site with at least 2–3 colours (for example, a pad, a guide road, and a real road), zoomed via **Fit design** so everything fills the map cleanly and contours have finished loading.
- **Crop guidance:** Crop tightly to the map window border (plus ~10 px margin). Exclude the rest of the game HUD unless needed.

## 5. `images/map_edit.jpg`
- **Guide section:** *The map > Editing sticks on the map*
- **What must be on screen:** Site map open (`Ctrl+M`) with **EDIT** clicked so the second toolbar row is visible (`ADD TO`, `IS: PAD`/`IS: ROAD` or `STARTS: PAD`/`STARTS: ROAD`, `DELETE`, `CLEAR <colour>`), plus the footer hint mentioning middle-click. Optionally click `ADD TO` to show the colour dropdown, or hover a button to show a tooltip.
- **Suggested in-game situation:** Have a pad with an interior peak stick (showing faint triangle lines) or a road being edited, with one stick selected so `CLEAR <colour>` shows a colour name.
- **Crop guidance:** Crop tightly to the map window (or top two-thirds of the map window if focusing on the edit toolbar + sticks).

## 6. `images/map_stick_card.png`
- **Guide section:** *The map > The selected-stick card*
- **What must be on screen:** Site map open (`Ctrl+M`) with a **road stick** selected (ideally one on an already-dug or sloped section, or a bend) so the top-right selected-stick card displays `E`/`N`, mark height, ground now + cut/fill, original ground + cut/fill, and distance/grade to neighbouring sticks.
- **Suggested in-game situation:** Select a middle stick on a sloped road (3+ sticks) on a site with original ground captured.
- **Crop guidance:** Tight crop around the top-right selected-stick card plus a small slice of the map/selected stick beside it (~500–650 px wide) so every number is effortless to read.

## 7. `images/world_overlay.jpg`
- **Guide section:** *The world overlay*
- **What must be on screen:** World overlay on (`Ctrl+O`), detail mode set to **Everything** or **Focus** (`Ctrl+I`), map closed. Visible elements: design-height lines, vertical posts from ground to sticks, stick names and heights, `CUT`/`FILL`/`ON GRADE` labels, leg length and slope (`+` / `-`), and the circled selected stick.
- **Suggested in-game situation:** On foot, standing ~10–15 m from a pad corner or road segment so nearby labels are readable and non-overlapping against clean terrain.
- **Crop guidance:** Full `16:9` frame, or gently cropped to centre on the 3–4 nearest sticks and their labels.

## 8. `images/world_overlay_machine.jpg`
- **Guide section:** *The world overlay > Reducing clutter*
- **What must be on screen:** World overlay on (`Ctrl+O`) in **Focus** mode (`Ctrl+I`), survey slip open in top left. Player seated in a machine (excavator, dozer, or grader — cab view or chase view) parked on or near a pad/road so the posts align cleanly with the 3D sticks.
- **Suggested in-game situation:** Working in cab view (or close chase view) on a mild slope with two colours visible: the focused colour showing full labels and the background colour showing cleaner lines/names.
- **Crop guidance:** Full `16:9` frame to give the sense of driving with the overlay active.

## 9. `images/volumes_slip.png`
- **Guide section:** *Original ground and cut/fill volumes*
- **What must be on screen:** Survey slip open (`Ctrl+U`) after pressing `Ctrl+B` (finished measuring, not mid-progress). Must show `ORIGINAL` + `CAPTURED`, total `CUT`, `FILL`, `NET` (`spare` or `short`), and the selected colour's own volume row.
- **Suggested in-game situation:** Any site with original ground captured and at least one pad or road that has both cut and fill (so neither number is `0`).
- **Crop guidance:** Tight crop around the **SURVEY** slip (same style and ~20–30 px margin as `images/survey_slip.png`).

## 10. `images/map_cutfill_tint.jpg`
- **Guide section:** *Original ground and cut/fill volumes*
- **What must be on screen:** Site map open (`Ctrl+M`), **EDIT** off, **Cut / fill** tint enabled, and the **vs now / vs original** toggle clearly visible on the toolbar. Hover the cursor over a dug spot if possible so the cursor readout shows `ORIG`.
- **Suggested in-game situation:** A pad or road where you have already excavated one corner, so the cut/fill colour tint clearly shows high (cut) and low (fill) zones.
- **Crop guidance:** Crop tightly to the map window.

## 11. `images/road_curves_world.jpg`
- **Guide section:** *Roads and curves*
- **What must be on screen:** World overlay on (`Ctrl+O`), survey slip open (`Ctrl+U`) with a **bend (corner) stick** of a 3+ stick guide road selected so the slip shows **BEND** (angle and radius) and **T / L** (tangent and arc length). Yellow curve arc (or white on yellow road) and numbered rings with heights clearly visible in the world.
- **Suggested in-game situation:** Stand slightly uphill looking down at a 90°–120° green bend on a guide road with 5–8 numbered rings spaced cleanly along the arc.
- **Crop guidance:** Full `16:9` frame keeping both the survey slip (`BEND` / `T / L`) on the left and the curved arc + rings in the centre/right.

## 12. `images/road_curves_map.jpg`
- **Guide section:** *Roads and curves > Forks and junctions*
- **What must be on screen:** Site map open (`Ctrl+M`), **EDIT** off, zoomed onto a curved road and/or a second road branching off it at a tangent (`PC tie` / `PT tie`), ideally after pressing `Ctrl+Num5` so both the guide road's rings and the planted real road sticks are visible from above.
- **Suggested in-game situation:** A gentle S-curve or a main road with a smooth side-road branch tied in, framed cleanly over contour lines.
- **Crop guidance:** Crop to the map window (or a neat square/landscape crop of the map area showing the curve, rings, and junction).

## 13. `images/map_import_list.jpg`
- **Guide section:** *Sharing designs > Import a design someone sent you*
- **What must be on screen:** Site map open (`Ctrl+M`) with **IMPORT** clicked, showing the list of `.dtdesign` files from `<game folder>\mod_configs\survey_design\import\`, the map each was made on, whether its terrain matches the current map, and the **PLANT** button.
- **Suggested in-game situation:** Put 2–3 `.dtdesign` files in `<game folder>\mod_configs\survey_design\import\` — ideally at least one made on the current site (matching terrain) and one made on a different site (non-matching terrain) so players can see both states.
- **Crop guidance:** Crop tightly to the map window, or to the import panel plus the top toolbar so the list text and **PLANT** button are sharp and easy to read.

## 14. `images/key_card.png`
- **Guide section:** *Key reference*
- **What must be on screen:** In-game key card opened with **Numpad .** (`Num.`), showing the default keybindings cleanly. Close the map so the card stands out against simple terrain or sky.
- **Suggested in-game situation:** Stand looking at a plain area of grass or sky with default bindings loaded.
- **Crop guidance:** Tight crop around the key card with ~20–30 px margin.

## Nexus refresh checklist (2026-12-14, game on 0.8.1) — work from this list

What outdated the shots: 0.7.1 key card in two columns; 0.7.3 / 0.8.0 slip box `FOLLOWING CURVES` /
`CURVES: NOT IN EFFECT` while blades follow curves is on; 0.8.0 map toolbar in labelled groups (**VIEW | SHARE, SHOW,
EDIT**), cut / fill tint and proposed contours follow road curves and banks, 2:1 side slopes past road shoulders and
pad edges; 0.8.1 files in `<game folder>\mod_configs\survey_design\`. The release gate (`dev/release_gate.toml`
`[[image]]` entries + the `nexus-images` sign-off) flags pictures older than these changes.

**Timing with `features-0.9`** (branch, not built or tried in game yet): it changes the map toolbar again (SHOW gets
**Vehicle** / **Grades**, a RAMP group after EDIT), the key card (`Ctrl+Num4`), and recolours the bank ribbon
(cut / fill / on grade instead of grey -> orange). Its retakes are rows 25-35 in the *Next version* section at the end
of this file (on that branch until it merges). Anything marked **0.9** below would be outdated again by it: take
those on the 0.9 build, once, unless the Nexus page needs them sooner. The **now** shots are not touched by 0.9.

Every shot: daylight, 1920x1080, `hud corner = top left`, job note hidden, no red `does not fit` / `off design`
text in frame, an F8 dump per shot (note which shot it is). After a retake: keep the file name, update its
`[[image]]` entry (`build`) in `dev/release_gate.toml`; a new file needs a new entry.

**A. Retakes: the UI changed since they were taken**
- [ ] **now — R1a map shots with the grouped toolbar** that 0.9 leaves alone: #10 `map_cutfill_tint.jpg` (see R2),
  #12 `road_curves_map.jpg`, #13 `map_import_list.jpg`. Toolbar must show the VIEW / SHARE / SHOW / EDIT labels.
  (0.9 adds SHOW buttons too, so crop the toolbar off #12 / #13 where the shot does not need it.)
- [ ] **now — R2 `map_cutfill_tint.jpg`** with curved tint + side slopes: Cut / fill on, a curved (unbanked, or
  wait for 0.9 if banked) road on a side hill so the tint bends with the arc and the 2:1 slopes daylight past the
  shoulders; Cut / fill contours on so the bold zero line shows. Best "map" image for the Nexus gallery.
- [ ] **now — R4 `survey_slip.png`:** same framing, no GAME / MOD mismatch row (stand on grade, or blades follow
  curves off).
- [ ] **0.9 — R1b** #4 `map_overview.jpg`, #5 `map_edit.jpg` (= 0.9 rows 31, 32); re-check #6 `map_stick_card.png`
  (row 34).
- [ ] **0.9 — R3 `key_card.png`** (= #20): two columns, `Num+`, `Ctrl+Num9/3`, `Ctrl+Num6`, `Ctrl+Num4`.

**B. Retakes: Nexus gallery quality**
- [ ] **0.9 — H1 clean hero / main image** (= 0.9 rows 26-30: `hero_main`, `hero_thumb`, `header_banner`,
  `header_1300x372`, `blades_follow_curves`): D11 or grader on a 6–8 % bend whose radius fits (no `does not fit`),
  `Num+` on so the slip shows the green **FOLLOWING CURVES** box, `HERE ON GRADE`, `CROSS`; Hold grade engaged;
  job note hidden. Frame it wide enough to re-crop the 1300x372 header and 1200x630 thumb.
- [ ] **0.9 — H2 `bank_curve_world.jpg`** (= 0.9 row 25): also drop the `R 50 does not fit` note over the cab.
- [ ] **now, optional — R5 `hero_overview.jpg` / `world_overlay.jpg`** (guide only): 2–3 colours instead of 7, no
  warnings, no leg over 10 % (0.9 colours those amber). Low priority: the Nexus gallery no longer uses them.

**C. New shots still missing**
- [ ] **now** #17 `bank_slip_readout.png` — slip on a banked bend: BEND, BANK, CROSS (+ an `R below min` variant).
  Slip only, so the ribbon colour does not matter; crop the world off.
- [ ] **now** **N1 `curves_indicator_slip.png`** (new) — slip crop with the amber `CURVES: NOT IN EFFECT` + reason,
  for GUIDE §7.4 (the green one is in H1).
- [ ] **now** #18 `bank_bake_pad.png` — after `Ctrl+Num6`: the baked pad's stick pairs + the game's grade grid on
  the bank. *High for Nexus.* Bake is still unconfirmed in game, so this doubles as the test. Frame it on the game's
  grid, not the mod's ribbon, and it survives 0.9.
- [ ] **0.9** #16 `bank_diagram_map.png` — Bank diagram (SHOW) + SUPERELEVATION panel; its banked edges change colour
  in 0.9 (same dump as 0.9 row 40). *High for Nexus.*
- [ ] **now, optional** **N2 `side_slopes_world.jpg`** (new) — world view of a road cut on a side hill with the
  daylight line, only if the overlay shows something worth it; otherwise R2 covers side slopes.
- [ ] #21 `mp_group_owners.png` — Ctrl+G panel (needs a multiplayer session).
- [ ] #22–24 Civil 3D (`c3d_import_surface.png`, `c3d_feature_lines.png`, `c3d_export_landxml.png`) — taken in
  Civil 3D, not in game. #22 is also a Nexus gallery candidate.
- [ ] **0.9** new-feature shots #36–44 (ramp, snap to edge, bank cut / fill map, vehicle, grades): see the
  *Next version* section.

**D. Short clips (optional, Nexus videos / Reddit):** see `dev/research/marketing_2026-12-14.md` §4.

**Suggested order.** Now, on 0.8.1: one map session (R1a + R2), one banked-bend session (#17 + N1 + #18), R4 on foot.
On the 0.9 build, after its TESTING.md steps: the rest of A and B together with 0.9 rows 25-44.
After capturing: update `docs/GUIDE.md` alt text where the picture changed, rebuild GUIDE.pdf, check
`docs/index.html` captions, and the Nexus images (release gate `nexus-images` sign-off).

## Gallery & Sloped-Pad Cuts (Nexus gallery + `GUIDE.md` §5)

| Done | File | Source dump | What it shows |
|:----:|------|-------------|---------------|
| [x] | gallery_pad_slope_cut.jpg | 231200 | Dozer cutting a hillside inside a sloped blue pad (legs -12% / +7%), so the cut follows the slope instead of one deep level bench; red cut / blue fill contours, the road's curve behind |
| [x] | gallery_layered_cut_slip.jpg | 232426 | Same cut a layer later, slip showing HERE FILL 0.08 against the red road, world detail "focus" |
| [x] | gallery_road_and_pad_above.jpg | 231303 | From above: the sloped pad on the hill and the red road running down past it with its curve and grade labels |

Suggested Nexus caption: "Use a sloped pad as a temporary target to take a hillside down in layers instead of digging one deep cut."

---

## Phase 2 Shot & Debug-Dump List — `GUIDE.md` (Pending Captures)

These shots and F8 debug dumps cover the features added after the initial `v0.6.0` guide (per-bend superelevation, auto-bank / design speed, `BANK DIAGRAM` / `SUPERELEVATION` panel, road-to-pad baking, `blades follow curves`, multiplayer group owners, and the Civil 3D workflow).

**How to capture & attach debug dumps:**
1. Set up the scene in daylight at `1920x1080` with `hud corner = top left` and `stakeout from = sticks`.
2. Press **F8** in game. Dirt Town writes a dump zip to `%APPDATA%\Dirt Town\<account>\dumps\mark_<account>-<YYYYMMDD>-<HHMMSS>_t<tick>.zip` (accessible via **Esc > OPEN DUMPS FOLDER**).
3. Inside the zip, `shot_ui.jpg` has the full UI (crop off the top debug-dump banner) and `shot.jpg` has the clean 3D view.
4. For banked-curve / blade-hook / bake verification, also keep `<game folder>\mods\modloader.log` from that same session — `modloader.log` is **not** inside the F8 zip and holds the `blades follow curves: ... hooked`, `bake ...`, `curve banks: ...`, and `camera at F8` lines.

| Done | # | Target File | Status | Guide Section | What to Capture + F8 Dump Note |
|:----:|---|---|---|---|---|
| [x] | 15 | `images/bank_curve_world.jpg` | **done** (dump 070112) | §7.2 Banked curves (world) | Daylight view of a banked road bend (`Ctrl+Num9` to 4–8 %) in **Focus** mode (`Ctrl+I`). Must show the two elevated/depressed road edges, grey-to-orange cross-bars, `level` / `full bank` station labels, and `bank X% R Y high side ->` mid-curve. Save the F8 dump + `modloader.log`. |
| [ ] | 16 | `images/bank_diagram_map.png` | **todo** | §7.2 Banked curves (map) | Site map (`Ctrl+M`) zoomed to a banked curve (or S-curve) with the **Bank diagram** toolbar button active so the **SUPERELEVATION** panel is visible alongside the banked road edges in plan (showing left/right edge lines, PC/PT yellow band, `lvl`/`full` markers, and `you X%` line). |
| [ ] | 17 | `images/bank_slip_readout.png` | **todo** | §7.2 Banked curves (slip) | Tight crop of the **SURVEY** slip while standing on a banked curve with the bend stick selected: shows `BEND`, `BANK` (e.g. `6.0% set` or `4.5% auto` + `outside +18 cm at 6 m`), and `CROSS` (e.g. `6.0% up NE`). Bonus: capture one with an `R below min for X km/h` warning if testing `design speed kmh`. |
| [ ] | 18 | `images/bank_bake_pad.png` | **todo** | §7.3 Baking to pad sticks | After pressing `Ctrl+Num6` on a banked road: world or map view showing the newly baked pad colour's triangulated stick surface (and the toast/message showing stick count), ready for native grading. Save the F8 dump + `modloader.log` (`bake ...` line). |
| [x] | 19 | `images/blades_follow_curves.jpg` | **done** (dump 070309) | §7.4 Blades follow curves | Grader or dozer on a curved/banked road with `Num+` (`blades follow curves = on`) active and Hold grade engaged, showing the cab target line / grade grid following the curve and the slip's `GAME / MOD` row agreeing. Save the F8 dump + `modloader.log` (6× `blades follow curves: ... hooked` lines). |
| [ ] | 20 | `images/key_card.png` *(refresh)* | **todo** | §10.2 Keys | Re-capture the `Num.` key card with default bindings so the new `bend bank +0.5 %` (`Ctrl+Num9`), `bend bank -0.5 %` (`Ctrl+Num3`), `bake banked road to a pad` (`Ctrl+Num6`), and `blades follow curves` (`Num+`) rows appear. |
| [ ] | 21 | `images/mp_group_owners.png` | **todo** | §9 Multiplayer group owners | `Ctrl+G` **GROUP OWNERS** panel open showing `Checking: on` and a mix of `All`, `Host`, and player-number assignments. |
| [ ] | 22 | `images/c3d_import_surface.png` | **todo** | §11.3 Civil 3D import | Civil 3D screenshot showing a Dirt Town `_original_ground.xml` or `.asc` DEM surface imported in plan/3D view. |
| [ ] | 23 | `images/c3d_feature_lines.png` | **todo** | §11.4 Naming feature lines | Civil 3D Toolspace / Feature Line Properties showing properly named Site Feature Lines (`GreenPad`, `BlackRoad`) ready for `Output > Export to LandXML`. |
| [ ] | 24 | `images/c3d_export_landxml.png` | **todo** | §11.5 Exporting LandXML | Civil 3D **Export to LandXML** dialog with Site Feature Lines ticked and unnecessary surfaces/alignments unticked. |

---

## Hero / header (2026-12-14)

| Done | File | Source dump & shot | Crop box (`x0, y0, x1, y1`) | Output size | What is visible |
|:----:|------|--------------------|-----------------------------|-------------|-----------------|
| [x] | `docs/images/header_banner.jpg` | `mark_74343324-20261214-071643_t66132` (`shot_ui.jpg`) | `(368, 364, 2560, 912)` | `1920x480` | CAT D11 bulldozer centered on the banked red road curve with orange cross-bars, `<- high side bank 11% R 39` and ring labels (`6`–`2`), blue grade contours in the dark lower-left title zone, and all UI panels cropped out. |
| [x] | `docs/images/hero_main.jpg` | `mark_74343324-20261214-071643_t66132` (`shot_ui.jpg`) | `(12, 48, 2172, 1263)` | `1920x1080` | Full 16:9 showcase of the CAT D11 grading the banked curve (`bank 11% R 39`, rings `7`–`1`, `R1 2.34`) alongside the top-left **SURVEY** slip showing `FOLLOWING CURVES`, `HERE FILL 0.18`, and `CROSS 11.0% up NW`, with debug banner, job note, and controls cropped out. |
| [x] | `docs/images/hero_thumb.jpg` | `mark_74343324-20261214-071643_t66132` (`shot_ui.jpg`) | `(372, 176, 2292, 1184)` | `1200x630` | Clean UI-free social preview framing the CAT D11 bulldozer and the full orange banked-curve ribbon from the upper `full bank` bend down to `R1 2.34` / `1 start/PC 2.34`. |



- [x] header_1300x372.jpg: Nexus header at its recommended 1300x372, crop (368,330,2560,957) of dump 071643 shot_ui.jpg (Claude).
