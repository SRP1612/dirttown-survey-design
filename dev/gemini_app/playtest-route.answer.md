# Dirt Town 0.8.3: First 30-Minute Playtest Plan

## Quick Setup (Before Starting)
1. **Back up your save:** Make a working copy and a separate disposable copy (`dev/TESTING.md:15`).
2. **Check `mod_configs\survey_design.ini`:** Set `stakeout from = sticks`, `hud corner = top left`, and `playtest mode = benchmark` (for `HL-1` hitch logging).
3. **Display & keys:** Turn **Num Lock ON**, set `1920x1080`, daylight, and hide the game's job note.
4. **Site prep:** Use a site with original ground already captured, a curved banked road, and 2–3 `.dtdesign` files in `mod_configs\survey_design\import\`.
5. **Logging:** Note commit `e92dd52`, build `25c710534b58`, F8 dump IDs, and keep `mods\modloader.log` before closing.

---

## 30-Minute Timed Route (7 Stops)

### Stop 1 (0–3 min): Boot, Slip & Key Card
- **IDs:** `G2`, `W4-04b`, `W1G-03`
- **Action:** Load an empty/hidden-slip save, then your test save. Check `modloader.log` for `gamefn` hooks. Stand on a pad/road with `Ctrl+U` slip open, then open `Num.` key card (map closed).
- **Pass:** No first-frame crash; log confirms hooks; slip shows clean `HERE` (no `GAME / MOD` mismatch); two-column key card lists current bindings.
- **Capture before opening map:** F8 for `survey_slip.png` (#3) and `key_card.png` (#14/#20).

### Stop 2 (3–7 min): Map Window, Toolbar & Legend
- **IDs:** `DD-1`–`DD-3`, `DD-7`, `MW-4`–`MW-6`, `LL-1`, `LL-3`
- **Action:** Open map (`Ctrl+M`), Fit design, click one legend swatch to hide it. Test one-row drop-downs (`FILE`, `LAYERS`, `DRAW`, `RAMP`), status bar grade/snap, folding `COLOURS`, and right-click lock/unlock on a legend name.
- **Pass:** Drop-downs stay open on toggles; status bar shows `GROUND GRADE`/`GRADE` and `SNAP`; padlock + `LOCKED` toggles; footer text wraps.
- **Capture order:** F8 for `map_overview.jpg` (#4, EDIT off, one hidden colour) -> open `FILE > IMPORT` for `map_import_list.jpg` (#13) -> enable `DRAW > EDIT` with a road stick selected for `map_edit.jpg` (#5) and `map_stick_card.png` (#6).

### Stop 3 (7–11 min): Multi-Select, Locks & Undo/Redo
- **IDs:** `MS1`, `MS2`, `DD-5`, `DD-6`, `HI1`, `R2-5`, `R2-6`, `R2-20`, `R1-7`
- **Action:** `Shift+drag` box-select; press `Esc` mid-drag (confirm no pan); plain-click empty map to deselect. Re-select sticks, check `DELETE N` row, raise `+1`, undo (`Num0`), redo (`Ctrl+Y`). Lock a colour and test refusals on height typing, stick menu, and undo/redo.
- **Pass:** Cancelled box never pans; empty click clears all; undo/redo labels match; locked colour refuses edits and undo/redo without altering stacks.

### Stop 4 (11–16 min): Curved Cut/Fill, Bank, Ramp & Edge Snap
- **IDs:** `PC1`–`PC3`, `DD-4`, `RR1`–`RR3`, `RP1`, `SE6`
- **Action:** Zoom to a half-dug banked bend (6–8%). Enable `LAYERS > Curves`, `Cut / fill`, `Bank diagram`. Mark a ramp with `Ctrl+Shift+click` (FROM/TO), check dashed delta preview, then apply (`Num/`). Test `SE6` (>30 m from any road).
- **Pass:** Tint follows curve + 2:1 slopes; banked edges match tint; dashed ramp turns solid green on `Num/`; `RAMP:` button shows range.
- **Capture BEFORE pressing `Num/`:** F8 for `map_cutfill_tint.jpg` (#10), `road_curves_map.jpg` (#12), `bank_diagram_map.png` (#16), `bank_cutfill_map.png` (#40), and `ramp_range_map.png` (#36). In world view, capture `snap_edge_before.jpg` (#38) *before* `Ctrl+Num4`, then `snap_edge_after.jpg` (#39) without moving the camera.

### Stop 5 (16–20 min): Profile, Check Design & Quantities
- **IDs:** `W3O-01`–`W3O-03`, `PA-1`, `PA-2`, `W3C-01`, `W3C-02`, `QTY-1`, `QTY-2`
- **Action:** Open `PROFILE` on the curved road; click/drag a marker and undo. Open `CHECK DESIGN` and click a finding. Open `QUANTITIES` and toggle `UNFINISHED`.
- **Pass:** Profile shows 3 lines with arc chainage shorter than chord sum; marker syncs with map; findings group by severity and centre map; remaining cut/fill updates.
- **Capture while each panel is open:** F8 for `road_profile.png`, `check_design.png`, and `remaining_work.png`.

### Stop 6 (20–24 min): First-Person Controls & World Bank
- **IDs:** `W2G-1`, `W2G-2`, `W2G-4`, `R2-14`, `R1-6`, `S1`, `S8`
- **Action:** Close map; stand on foot at the banked bend (`Ctrl+O`, Focus). Tap `Mouse4` to select, `Shift+Mouse4` to cycle overlapping targets, hold `Mouse4` for radial menu, test ImGui suppression. Check `CROSS` on slip.
- **Pass:** Radial edits work (radius/bank not undone by `Num0`); cycled target survives camera sway; ribbon shows red/blue/green cut/fill colours.
- **Capture before moving:** F8 for `bank_curve_world.jpg` (#25) and `bank_slip_readout.png` (#17) (plus `blades_follow_curves.jpg` #26 / `hero_main.jpg` #27–30 if in a machine on grade).

### Stop 7 (24–30 min): Disposable Save — Loops, Bake, Clear & Save I/O
- **IDs:** `LP-1`, `LP-3`, `LP-6`, `S13`, `S15`, `PL-1`, `PL-2`, `IO-1`, `U3`
- **Action:** Load your **disposable save**. Close an 8+ stick road into a loop (`Ctrl+Num7`), bake a banked road (`Ctrl+Num6`) then undo (`Num0`), lock a colour, save/reload across two slots (`async save io` off then on), and test `CLEAR ALL` + `Num0`.
- **Pass:** Loop closes and persists (`_loops.txt`); bake plants pad pairs and undoes cleanly; locks persist per save; `CLEAR ALL` restores all colours.
- **Capture BEFORE `Num0`:** F8 for `bank_bake_pad.png` (#18) immediately after `Ctrl+Num6`.

---

## Contradictions, Missing Prerequisites & Gaps

1. **Confirmed conflict — FP cycle key (`Mouse5` vs `Shift+Mouse4`):**
   - `docs/KEYS.md:24-25` binds `Mouse5` to `clear target` and `Shift+Mouse4` to `cycle target`, while `dev/TESTING.md:906` (`R2-14`) says `Mouse5` cycles targets.
   - *Fix:* Change `dev/TESTING.md:906` to `cycle target (Shift+Mouse4)`.
2. **Confirmed conflict — Offset loop result:**
   - `dev/TESTING.md:876` (`LP-20`) expects an offset copy of a loop to be a loop, while `dev/FEATURES.md:22` states it is planted open (`Ctrl+Num7` closes it).
   - *Fix:* Update `dev/TESTING.md:876` to expect an open road closed by `Ctrl+Num7`.
3. **Confirmed conflict — Lock persistence:**
   - `docs/KEYS.md:58` and `dev/TESTING.md:883` call colour locks "session only", while `dev/TESTING.md:928-934` (`PL-1`–`PL-5`) and `dev/FEATURES.md:20` persist locks per save (`<save>_locks.txt`).
   - *Fix:* Remove "for this session" / "(session only)" from `docs/KEYS.md:58` and `dev/TESTING.md:883`.
4. **Confirmed conflict — Ramp shortcut & old toolbar in shot guide:**
   - `dev/TESTING.md:169-170` (`RR6`) and `docs/KEYS.md:53` use `Ctrl+Shift+click` for RAMP, but `dev/SCREENSHOTS.md:290,338` still say `Ctrl+click`, and `dev/SCREENSHOTS.md:311-312,339` reference the old `SHOW`/`RAMP` toolbar instead of `LAYERS v`/`RAMP v` (`dev/SCREENSHOTS.md:12-13`).
   - *Fix:* Update `dev/SCREENSHOTS.md:290,338` to `Ctrl+Shift+click` and align lines `311-312,339` with the 0.8.3 drop-downs.
5. **Confirmed conflict — Bank ribbon colours:**
   - `dev/TESTING.md:451-452` (`S2`) expects a grey-to-orange ribbon, but `dev/TESTING.md:181-184` (`BC1`) replaced it with red/blue/green cut/fill colours.
   - *Fix:* Update `dev/TESTING.md:451-452` (`S2`) to describe red/blue/green edges with orange labels.
6. **Missing prerequisites / uncertainty — 0.8.3 gates & blocked shots:**
   - `dev/TESTING.md:16` notes 0.8.3 release gates are not chosen yet, while `dev/signoff/0.8.3.md:1-43` is active without test-ID gates. Also, `dev/SCREENSHOTS.md:294-296,350,362` block `#38–39` on undecided `SE0` (`dev/TESTING.md:136`) and `#41` on deferred `VM2–VM4` (`dev/TESTING.md:80-89`). *Uncertainty:* Unclear if `#38–39` and `#41` should be shot with current defaults now or held.
   - *Fix:* List 0.8.3 gate IDs in `dev/TESTING.md:16` and clarify in `dev/SCREENSHOTS.md:294-296` whether current defaults suffice for `#38–39` and `#41`.

---

## Important Deferred Checks
- **Multiplayer (`P2`–`P9`, `LP-17`, `PL-4`, `R1-4`, `R3-3`, `U10`, `CM5`, shot `#21`):** Need two players in a live session (`dev/TESTING.md:20,541`).
- **Vehicle turning/grades & FP vehicle suppression (`VM2`–`VM4`, `VM9`–`VM11`, `W2G-2`/`W2G-3`):** Explicitly deferred or blocked by unavailable vehicle detection (`dev/TESTING.md:26-27,80-89`).
- **Dense-site perf & hitch review (`SP-1`–`SP-3`, `MP-1`–`MP-3`, `OS-1`–`OS-2`, `HL-1`–`HL-6`):** Require a dense site and post-session `python -I dev/evidence.py` analysis (`dev/TESTING.md:21,817`).
- **Custom maps & Civil 3D (`CM1`–`CM9`, `W3G-01`–`W3G-03`, shots `#22–24`):** Need packaged custom TOMLs or external Civil 3D software (`dev/TESTING.md:347-350`, `dev/SCREENSHOTS.md:225`).
- **CAEG Smooth Grading (`B7`):** Skipped until CAEG updates for build `25c710534b58` (`dev/TESTING.md:298,441`).