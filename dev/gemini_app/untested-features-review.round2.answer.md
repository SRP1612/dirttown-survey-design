# Survey and Design — Round 2 Playtest Review

**Repo:** `survey_design` · **Commit:** `c0ad4cb` · **Bundle built:** `2026-12-15 10:41`  
**Scope:** Unticked checks in `dev/TESTING.md` across Waves 1–5, focused on Wave 5 loop roads (`LP-1`–`LP-12`) and interactions with Wave 1–4 features (excluding the 9 already-known Round 1 findings).

## 1. Predicted Playtest Failures & Caveats

| # | Check | Code | Prediction | Reason | Conf. |
|---:|---|---|---|---|---|
| 1 | `dev/TESTING.md:786` (W4-04) | `mod/src/survey_design.cpp:2932,4212,4241` | fail | `Update()` reads `ImGui::GetIO().WantTextInput` unconditionally on frame 1 before `ml->ImGui(&g)` / `paper::Begin(g)` binds the ImGui context, risking an immediate null-context crash on site load. | high |
| 2 | `dev/TESTING.md:817` (LP-1) | `mod/src/mapview.h:2739` | fail | Map design-line drawing computes `legs = ft.pad && n > 2 ? n : (n ? n - 1 : 0)`, missing `\|\| ft.closed`; the coloured road line never draws a loop's closing leg on the map (obvious with Curves off). | high |
| 3 | `dev/TESTING.md:723,791` (W2-5, W4-09) | `mod/src/mapview.h:1433,1513,1986-1995` | fail | Moving the mouse to the toolbar sets `pin.cursor = false`, so `PenUpdate` zeroes `pen.place` and returns early; clicking any Lock button always locks to `0.50 m` / `0%` / `0.00` / `0 deg` instead of the preview's value. | high |
| 4 | `dev/TESTING.md:716` (W2-2) | `mod/src/mapview.h:3573-3604` | fail | For freeform pads (`!road && !rect`), the cursor readout shows `pen.place` (ground height, `on grade`) instead of `pen.built.pts`, so live cut/fill never matches Level, Sloped, or Offset pad heights. | high |
| 5 | `dev/TESTING.md:783` (W4-01) | `mod/src/survey_design.cpp:998,2262-2265,2682-2700`; `mod/src/mapview.h:2631,3279` | fail | `g_lockedColours` is never cleared in `ResetDesign()` or `OnFrame(!site)`, so locks survive reloads. Typing a height (`Num5`) on a locked stick still prints the success message after `SetHeights` refuses it, and right-clicking a locked stick is blocked so the menu's `Unlock` item is unreachable. | high |
| 6 | `dev/TESTING.md:159,772` (RR6, W3O-20) | `mod/src/mapview.h:2482-2489` | fail | Once a road has an unedited ramp stretch, `Ctrl+Shift+click` auto-fills `FROM` from `stretches::NextFrom` before `ramp::Click`, turning the first and third clicks into `TO` instead of `FROM`. It also omits `lockedHit`, allowing `Ctrl+Shift+click` to select and mark a locked colour. | high |
| 7 | `dev/TESTING.md:624` (HI2) | `mod/src/mapview.h:2655-2658` | fail | `Ctrl+Z` / `Ctrl+Y` / `Ctrl+Shift+Z` only guard on `!io.WantTextInput`, which is `false` during custom `Num5` height typing (`g_typing`), so undo/redo still fires while typing a height. | high |
| 8 | `dev/TESTING.md:834,772` (LP-8, W3O-20) | `mod/src/profile.h:37`; `mod/src/mapview.h:2116` | fail | A loop's profile appends stick 1 a second time at `chain = total` with the same ID; `mapview.h:2116` overwrites `x0`/`x1` on that second match, shading the opposite half of the loop for any stretch starting or ending at R1. | high |
| 9 | `dev/TESTING.md:146` (RR1) | `mod/src/mapview.h:1831-1856`; `mod/src/test_guide.h:50-53` | fail | Checklist (and guided test) expect a flat `RAMP` toolbar group after `EDIT`, but the toolbar was refactored into a `Ramp v` drop-down menu after `Draw v`. | high |
| 10 | `dev/TESTING.md:830` (LP-6) | `mod/src/survey_design.cpp:1618-1626` | fail | If a legacy per-map `_curve_radii.txt` exists and a save has `<save>_loops.txt` (or `_curve_bank.txt`) without `<save>_curve_radii.txt`, `LoadRadii` redirects `from` to the legacy path and silently drops the save's loop on reload. | high |
| 11 | `dev/TESTING.md:827,842` (LP-5, LP-12) | `mod/src/survey_design.cpp:892-899,1210-1226` | fail | `UndoRedo` never remaps replanted IDs in `g_loops.ids`; undoing `Clear` / `Clear All` on a loop triggers `loop::Stale` on the next frame and destroys the loop, and undoing a single delete on a custom-ordered loop re-inserts by shortest length rather than its prior slot. | high |
| 12 | `dev/TESTING.md:822` (LP-3) | `mod/src/survey_design.cpp:2364,2447,3577` | fail | Check asks for `Ctrl+Num7` to work with Num Lock off, but Windows sends `VK_HOME` instead of `VK_NUMPAD7` when Num Lock is off, contradicting the mod's own Num Lock warning. | high |
| 13 | `dev/TESTING.md:299,817` (G7, LP-1) | `mod/src/survey_design.cpp:1736,1755` | fail | `ExportDesign` appends `pts.front()` for `ft.closed` to close the LandXML line, but line 1755 only strips it when `ft.pad`, writing a duplicate of stick 1 into `.csv`, `.sticks.csv`, and `.dtdesign` (causing 1 skipped stick on import). | high |
| 14 | `dev/TESTING.md:6` (W2G-4) | `mod/src/survey_design.cpp:4120-4124` | doubtful | `movedAim` uses an L1 threshold of `0.002` (~0.11°), so tiny mouse jitter after cycling with Mouse5 immediately snaps `g_fpTarget` back to `candidates.front()` before the player can tap Mouse4. | high |
| 15 | `dev/TESTING.md:3` (W2G-1) | `mod/src/survey_design.cpp:2318-2361,4150` | doubtful | `g_fpCentre = io.MousePos` is captured before `MapMouse()` frees the cursor, risking spawning the radial at a stale screen position; also `Radius` and `Bank` radial actions do not push to `g_undo`. | medium |
| 16 | `dev/TESTING.md:718` (W2-3) | `mod/src/mapview.h:2471-2473`; `mod/src/survey_design.cpp:2220` | doubtful | `NEW ROAD` binds `Backspace` (undo point) and `Esc` (cancel) via ImGui without blocking game keys; the code notes `Backspace` is Dirt Town's respawn key, and `Esc` may open the pause menu. | medium |
| 17 | `dev/TESTING.md:710` (W1-P3) | `mod/src/mapview.h:2365,2668-2669` | doubtful | `interacting` hides `DrawTint` and `st.unfinished` completely during pan/zoom/drag plus 3 settle frames (and while `st.drag.on` on a click in EDIT), flickering the cut/fill tint off to blank paper. | high |
| 18 | `dev/TESTING.md:740-741` (W3C-01, W3C-02) | `mod/src/mapview.h:2189-2196` | doubtful | `MoveStick`/`PlantMany` enforce the 0.5 m gap, so a player cannot create a `< 0.5 m` gap by dragging or snapping as W3C-01 suggests; clicking a finding also ignores `in.locked` and selects locked sticks. | high |
| 19 | `dev/TESTING.md:750` (DD-1) | `mod/src/mapview.h:1651,1680,1684,2509` | pass-with-caveat | Fixed `minW` widths on Undo/Redo plus 10 other toolbar buttons exceed the default 980 px map width, wrapping to two rows. Also `ToolMenuSeen()` compares against the *release* frame's `io.DeltaTime`, so a hitch on click-to-close can drop selection. | high |
| 20 | `dev/TESTING.md:599` (MS2) | `mod/src/mapview.h:2343,2556` | pass-with-caveat | Cancelling a Shift+drag box with `Esc` or right-click clears `st.box` without a `dead` flag, so holding LMB immediately starts panning the map. | high |
| 21 | `dev/TESTING.md:772` (W3O-20) | `mod/src/mapview.h:2904,2952` | pass-with-caveat | Right after applying a marked ramp, both the saved stretch tag and the `st.ramp` `applied` tag draw at the same midpoint with `always = true`, overlapping each other. | high |
| 22 | `dev/TESTING.md:769` (W3O-03) | `mod/src/mapview.h:2150-2160` | pass-with-caveat | Profile `+`/`-` buttons use raw `ImGui::Button` instead of `paper::Button` (dark ink on dark default fill), and vertical marker drag has no `Esc`/right-click cancel. | medium |
| 23 | `dev/TESTING.md:770` (W3O-04) | `mod/src/survey_design.cpp:3980`; `mod/src/mapview.h:683-690` | pass-with-caveat | Profile ground refresh waits for a full `refreshPerFrame` sweep to bump `groundGen` (~7+ s on a 256×256 grid). `DesignSig()` also omits `ft.closed`, leaving a 3-stick loop profile stale if stick order didn't change. | medium |
| 24 | `dev/TESTING.md:838` (LP-10) | `mod/src/survey_design.cpp:2373-2427,2459` | pass-with-caveat | `LoopKey` never checks `CanEdit()`/`Guest()`, so a multiplayer guest pressing `Ctrl+Num7`/`Ctrl+Num1` mutates their local `g_loops` and writes `_loops.txt`, desyncing from the host. | high |
| 25 | `dev/TESTING.md:840` (LP-11) | `mod/src/mapview.h:2847-2852`; `mod/src/survey_design.cpp:609` | pass-with-caveat | 2-stick straight roads (no tie-in) are skipped by `BuildAlignments` and get no cut/fill road edges; on long roads the map runs up to 4,000 `bank::Edges` + 8,000 `SampleGround` calls per road every frame. | medium |
| 26 | `dev/TESTING.md:817` (LP-1) | `mod/src/bank.h:212-239`; `mod/src/align.h:87,149-150` | pass-with-caveat | `bank::Cross` does not wrap runoffs across the loop seam (`0`/`total`), allowing a cross-slope height step on short seam legs; a `Tight` bend next to the seam prints `"move R0 ..."` (`seam.n == 0`). | medium |
| 27 | `dev/TESTING.md:605` (MS4) | `mod/src/mapview.h:3322,3413`; `mod/src/selection.h:75,135` | pass-with-caveat | `Level to first` uses `found.front().y` (Design order) rather than the first stick picked, disagreeing with its tooltip when picking backwards or across colours. | high |
| 28 | `dev/TESTING.md:612` (MS6) | `mod/src/survey_design.cpp:1334,3744` | pass-with-caveat | `DeleteMany` delegates to `DeleteStick`, which passes `road = -1` to `Removed()`; batch-deleting all sticks of a pad and undoing does not restore `kMode = pad`. | medium |
| 29 | `dev/TESTING.md:738` (W1G-03) | `mod/src/survey_design.cpp:4287-4291` | pass-with-caveat | `mapDiscovered` is a permanent static bool; once the map is opened once, the slip footer hint vanishes for the session and cannot show rebound keys. | high |
| 30 | `dev/TESTING.md:733` (Quantities) | `mod/src/mapview.h:1785`; `mod/src/survey_design.cpp:3990-3992` | pass-with-caveat | Quantities menu has `Refresh quantities` but no toggle to start volumes (`Ctrl+B` required first), and changing Tolerance only restarts `g_volCurrent`. | high |

## 2. Top 5 Fixes (Smallest Change + Game-Free Test)

### 1. Guard `ImGui::GetIO()` before context bind (`mod/src/survey_design.cpp:2235,2932`)
- **Fix:** Replace `ImGui::GetIO().WantTextInput` with `(ImGui::GetCurrentContext() && ImGui::GetIO().WantTextInput)`.
- **Game-free test:** In an integration-rig test, call `Update()` (or a thin wrapper around `TypeKeys`/`typingNow`) with `ImGui::SetCurrentContext(nullptr)` and assert no crash and `typingNow == false`.

### 2. Draw loop closing leg on the map (`mod/src/mapview.h:2739`)
- **Fix:** Change `legs = ft.pad && n > 2 ? n : (n ? n - 1 : 0)` to `legs = (ft.pad || ft.closed) && n > 2 ? n : (n ? n - 1 : 0)`.
- **Game-free test:** In `mapview_test.cpp`, render a 4-stick `closed = true` road with `curves = false` and assert the draw list contains a segment between `pts[3]` and `pts[0]` (or verify via a shared leg-count helper).

### 3. Preserve last on-map `Placement` for New Road locks (`mod/src/mapview.h:269,1433,1987`)
- **Fix:** Add `dtools::Placement lastPlace;` to `Pen`, assign `pen.lastPlace = pen.place;` after `Place()` when `pi.cursor` is true, and read `pen.lastPlace` in the toolbar Lock buttons (`mapview.h:1987`).
- **Game-free test:** In `mapview_test.cpp`, run `PenUpdate` with `cursor = true` at `(10, 0)` from `(0, 0)`, then run a frame with `cursor = false`, trigger `Lock Length`, and assert `pen.locks.lengthM == 10.0`.

### 4. Reset colour locks on reload & fix locked `TypeKeys` (`mod/src/survey_design.cpp:2240,2262,2697`)
- **Fix:** Clear `g_lockedColours = 0;` in `ResetDesign()`. In `TypeKeys()`, check `if (RefuseLocked(g_design.f[fi].area, "Type height")) return;` on open, and `if (!SetHeights(...)) return;` before the success `Say()`.
- **Game-free test:** Integration-rig test: lock colour 0, call `ResetDesign()`, assert `!Locked(0)`; lock colour 0, invoke `TypeKeys` / `SetHeights`, assert 0 sticks changed and no success toast emitted.

### 5. Fix loop reload, export duplicate, and profile stretch shading (`mod/src/survey_design.cpp:1626,1755`, `mod/src/mapview.h:2116`)
- **Fix:**
  1. In `LoadRadii`, read `g_radiiFile`'s sibling `_loops.txt` / `_curve_bank.txt` first and fall back to `from` only if absent.
  2. In `ExportDesign` line 1755, change `ft.pad && pts.size() > 3` to `(ft.pad || ft.closed) && pts.size() > 3`.
  3. In `mapview.h:2116`, match only the first occurrence (`if (x0 < 0 && q.id == stretch.fromId)` and same for `x1`).
- **Game-free test:** Unit tests:
  1. `persave_test` with legacy `_curve_radii.txt` + save `_loops.txt` asserting the save's loops load.
  2. Export-format test on a 4-stick closed road asserting 4 rows in `.dtdesign`/`.csv` and 5 vertices in LandXML.
  3. `profile_test` asserting a stretch from `R1` to `R3` on a 6-stick loop resolves to `[0, chain(R3)]`.

## 3. Untestable Outside the Game

- `dev/TESTING.md:824-826` (**LP-4**): Whether Dirt Town's blade servo and grade grid follow a hooked loop road cleanly across the seam.
- `dev/TESTING.md:822` (**LP-3**): Actual Windows/loader key delivery for `Ctrl+Num7`/`Ctrl+Num1` with Num Lock on vs. off and game key conflicts.
- `dev/TESTING.md:720` (**W2-4**): Whether Dirt Town's internal road-linking order connects a Shift+click inserted stick in sequence.
- `dev/TESTING.md:3-5` (**W2G-1..W2G-3**): `Mouse4`/`Mouse5` and `FreeMouse` cursor-capture interplay with on-foot and vehicle camera/controls.
- `dev/TESTING.md:718` (**W2-3**): Whether `Backspace` and `Esc` in the map window still trigger Dirt Town's respawn and pause menu.
- `dev/TESTING.md:801-809,840` (**HL-1..HL-5, LP-11**): Real GPU/CPU frame times and attributing live 0.2–0.8 s hitches between game and mod.
- `dev/TESTING.md:535-551` (**P2–P9**): Live multiplayer host/guest `0x22` packet dispatch, peer numbering on rejoin, and desync absence.
- `dev/TESTING.md:70-79` (**VM2–VM4**): Real turning-circle diameters with tyre slip and driven climbable/brakeable machine grades.
- `dev/TESTING.md:257,478` (**PM3, S14**): Whether the game's pad triangulator accepts baked cyclic-quad edge pairs without clearing the pad and honours trimmed-pad blade hooks.
- `dev/TESTING.md:777-779` (**W3G-01..W3G-03**): Real Civil 3D LandXML output compared against in-game planted sticks.
