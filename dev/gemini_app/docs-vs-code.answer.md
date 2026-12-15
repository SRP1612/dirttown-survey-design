# Survey and Design — Docs vs Code Audit (`e92dd52`)

*All 5 parts of the bundle (`docs-vs-code.bundle-1-of-5.txt` through `5-of-5.txt`) were read in full. Note: the manifest (`mod/mod.toml:5`) and `survey_design.cpp:59` still report version `0.8.3`, while the compiled source already includes the unreleased `0.9.0` features listed in `CHANGELOG.md:6–92`.*

---

## 1. Mismatch Table (Most Misleading First)

| Doc `path:line` | Code `path:line` | What the doc says | What the code does | Smallest doc fix (or code bug) | Confidence |
|---|---|---|---|---|---|
| `docs/GUIDE.md:950` | `mod/mod.toml:275`, `settings_spec.h:29`, `survey_design.cpp:748` | `blades follow curves` is "Off by default." | On by default (`bladesFollowCurves = true`). | Change "Off by default" to "On by default" in §7.4 warning box. | High |
| `docs/GUIDE.md:585` | `survey_design.cpp:711,860`, `volumes.h:381-388`, `mod/mod.toml:234-241` | "Side slopes outside pads and roads are **not** counted." | Side slopes (`cut slope = 2`, `fill slope = 2`, `slope reach m = 15`) **are** counted in volumes by default. | Replace with: "Side slopes are counted out to `slope reach m` (set `cut slope` / `fill slope` to `0` to exclude them)." | High |
| `docs/GUIDE.md:372`, `CHANGELOG.md:56` | `survey_design.cpp:4358-4360`, `profile.h:35-85,93` | Profile "Chainage follows straight chords on curves, so it can differ from the curved overlay and volumes." | Passes `bank::Surface` to `profile::BuildOn`, so chainage follows **arc length along the curved centreline** when `road curves` is on (straight chords only when curves are off). | Update to say chainage follows curved arc length when `road curves` is on, and straight chords when off. | High |
| `docs/GUIDE.md:591` | `mapview.h:1938`, `survey_design.cpp:4299,4371-4373` | Open **QUANTITIES v** to compare original vs remaining cut/fill; **Refresh quantities** remeasures them. | Shows no numbers and **Refresh quantities** refuses (`"volumes are off: press the volumes key"`) unless volumes were first started with **Ctrl+B**. | Add: "Press **Ctrl+B** first to start volume measurement; **Refresh quantities** updates it." | High |
| `docs/GUIDE.md:464-465` | `survey_design.cpp:2554` | One-end-marked ramp message says `(RAMP TO, or Ctrl+Shift+click)`. | Code prints `(RAMP %s, or Ctrl+click)` — stale key hint after `Ctrl+click` became multi-select. | **Code bug** (`survey_design.cpp:2554`: change `Ctrl+click` to `Ctrl+Shift+click`). | High |
| `docs/KEYS.md:58` | `survey_design.cpp:1726-1737,4185-4187` | "Right-click a legend colour name to lock or unlock it for this session." | Colour locks are saved **per save** in `<save>_locks.txt` (session-only for multiplayer guests). | Change "for this session" to "per save (session only for guests)". | High |
| `docs/GUIDE.md:201,1200`, `docs/KEYS.md:24` | `survey_design.cpp:4520`, `mod/mod.toml:71` | **Mouse5** (`clear target`) "clears the target" / "Clear the first-person target". | Clears the **selected stake** (`g_stake = kNoStake`, same as `Num-`), not just a crosshair target. | Change to "Clears the selected stake (same as Num-)". | High |
| `docs/GUIDE.md:836,852` | `survey_design.cpp:3724-3758`, `mapview.h:3009-3030` | World ribbon and map road edges are drawn "over each banked curve and its runoff" / "each banked span". | Drawn along the **whole road** (straights and curves alike) for any road with an alignment (3+ sticks or tie-in). | Note that road edges/ribbon run along the whole road, not only banked curves. | High |
| `docs/GUIDE.md:1069-1078` | `survey_design.cpp:1729,1762,1795,1917-1928` | §8.2 Per-save files table lists only `_curve_radii.txt`, `_curve_bank.txt`, and `_owners.txt`. | Also stores `<save>_loops.txt`, `<save>_ramps.txt`, and `<save>_locks.txt` per save (and moves/copies them on first save / save-as). | Add `_loops.txt`, `_ramps.txt`, and `_locks.txt` to the §8.2 table and `unsaved_*` / Save-as bullets. | High |
| `docs/GUIDE.md:181,576-581` | `survey_design.cpp:4751-4756` | Slip volume rows are **CUT**, **FILL**, **NET**. | Slip rows are **ORIGINAL CUT**, **ORIGINAL FILL**, **ORIGINAL NET**, plus **REMAINING** and **COMPLETE**. | Update the row names in §3 and §6 to match the 0.9.0 slip. | High |
| `docs/GUIDE.md:83,1001,1411,1615-1618` | `mapview.h:1842-1852` | Refers to **FILES**, **EXPORT**, and **IMPORT** as direct map toolbar buttons. | All three (plus **How to share**) live inside the **FILE v** drop-down menu. | Update references to **FILE > FILES**, **FILE > EXPORT**, **FILE > IMPORT**. | High |
| `docs/GUIDE.md:595,856` | `mapview.h:1860-1931` | Refers to **Cut / fill** and **Bank diagram** without mentioning **LAYERS v**. | Both live inside the **LAYERS v** drop-down menu. | Clarify they are under **LAYERS v**. | Medium |
| `docs/GUIDE.md:1112` | `survey_design.cpp:2594-2637,2736-2776` | "The mod's own edit tools (numpad edits, ...) are off for guests." | `BendRadiusStep` (`Ctrl+Num8`/`Num2`) and `BendBankStep` (`Ctrl+Num9`/`Num3`) do not call `CanEdit()`, so guests can edit radii/banks locally. | Either add `CanEdit()` (**code bug** if unintended) or note radii/banks remain local. | Medium |
| `docs/GUIDE.md:1151-1162,1167-1168` | `settings_spec.h:255-276`, `survey_design.cpp:3120,3129-3131`, `turn.h:80-83` | Omits numeric ranges for `cut slope`, `fill slope`, `slope reach m`, `grade ok/max percent`, `vehicle *`; says `origin easting/northing` is "any". | Clamps: `cut/fill slope` `0–20`; `slope reach m` `0–100`; `grade ok/max` `0.5–100` (`max >= ok`); `wheelbase` `0.5–30`, `width` `0.5–20`, `length` `0.5–40`, `steer` `5–60`; `origin` `±1e9`. | Add the clamped ranges to the §10.1 settings table. | High |
| `docs/GUIDE.md:1242` | `survey_design.cpp:3914-3931` | Only notes `group owners` (`Ctrl+G`) is not on the key card. | `KeysCard` also omits `select target` (`Mouse4`), `clear target` (`Mouse5`), and `cycle target` (`Shift+Mouse4`). | Note that the first-person mouse bindings are also not on the key card (or add them to `KeysCard`). | High |
| `docs/GUIDE.md:1153` | `docs/GUIDE.md:386` | `pad max edge m` row says "(see **Long triangles** in §3)". | **Long triangles** is in **§5**, not §3. | Change `§3` to `§5`. | High |
| `docs/GUIDE.md:899` | `survey_design.cpp:2297` | Bake refusal message quoted as `every colour has sticks; clear one first`. | Code says `Bake: no unlocked empty colour; clear or unlock one first (the bake needs an empty colour for its pad)`. | Update quoted message in §7.3. | High |
| `docs/GUIDE.md:903` | `survey_design.cpp:2741` | Bake pad-stick message quoted as `Bake: select a stick of a road`. | Code says `Bake: select a stick of a road (this is a pad)`. | Update quoted message in §7.3. | High |
| `docs/GUIDE.md:342` | `mapview.h:2086` | Says **CLEAR \<colour\>** button reads **Sure?** after first click. | Button reads **Sure? click again** (and **CLEAR ALL** reads **Sure? clear all**). | Update button text to **Sure? click again**. | High |
| `docs/GUIDE.md:706` | `turn.h:41`, `docs/GUIDE.md:516` | Example world bend label says `< R min 9.0`. | Current haul truck preset `R min` is `7.0` (matches §5 table). | Change `9.0` to `7.0`. | High |
| `docs/GUIDE.md:162` | `survey_design.cpp:3379-3380` | Slip **STAKE** example is `Red pad 3/8`. | Slip appends the stick's game ID: `Red pad 3/8  ID <id>`. | Update example to `Red pad 3/8  ID 4`. | Medium |
| `docs/GUIDE.md:3,1270` | `mod/mod.toml:5`, `survey_design.cpp:59`, `CHANGELOG.md:6` | Guide header says `0.8.1`; bug report section says `0.8.0`. | Manifest/DLL report `0.8.3`, with unreleased `0.9.0` code already present. | Bump version strings in `GUIDE.md` (and `mod.toml` / `survey_design.cpp` on 0.9.0 release). | High |
| `tools/README.md:3` | `tools/dt_preflight.py`, `tools/README.md:19` | "Two command-line helpers for the Civil 3D workflow." | There are now **three** helpers (`dt_survey.py`, `dt_sticks.py`, `dt_preflight.py`). | Change "Two" to "Three" and list `dt_preflight.py` in the top bullet list. | High |

---

## 2. Missing from the Docs

1. **Shift on radial menu Radius/Bank lowers them** (`survey_design.cpp:4538-4539`, `mod/mod.toml:66`): holding Shift while releasing on Radius or Bank steps down instead of up — belongs in `docs/GUIDE.md` §3 ("Picking a stick without the map") and `docs/KEYS.md`.
2. **NEW ROAD: `Ctrl+click` inserts a point on the draft** (`mapview.h:1683-1690`): inserts a vertex on the nearest segment of the current drawing — belongs in `docs/GUIDE.md` §5 ("Drawing roads and pads").
3. **NEW ROAD: `Shift+click` inserts a stick on an existing road** (`mapview.h:1691-1707`): with an empty draft, plants a new stick on the nearest unlocked road segment — belongs in `docs/GUIDE.md` §5 ("Drawing roads and pads").
4. **NEW ROAD: `Offset left` / `Offset right` (3–20 m)** (`mapview.h:1609-1629,2165-2171`): plants a parallel copy of the selected road in a free colour — belongs in `docs/GUIDE.md` §5 ("Drawing roads and pads").
5. **NEW ROAD: `Level` and `Reverse` buttons** (`mapview.h:2157-2162`): `Level` locks the next point's height to the last point; `Reverse` flips draft point order — belongs in `docs/GUIDE.md` §5 ("Drawing roads and pads").
6. **NEW PAD: `Turn -/+` (5° steps)** (`mapview.h:2194`): rotates a 2-corner rectangle pad to any compass bearing — belongs in `docs/GUIDE.md` §5 ("Drawing roads and pads").
7. **Locking a colour from a stick's right-click menu** (`mapview.h:3459-3460`): `Lock / Unlock <colour>` is available on the stick context menu as well as the legend — belongs in `docs/GUIDE.md` §5 ("Selecting and editing several sticks").
8. **CHECK DESIGN concrete thresholds** (`validate.h:30-36,156,189-198`): join tolerance `1.0 m`, near-miss `3.0 m`, join height mismatch `0.15 m`, short road `< 2.0 m`, pad `< 3` sticks, and 40-finding cap per code — belongs in `docs/GUIDE.md` §5 ("Check design").
9. **QUANTITIES v `Tolerance` button range** (`mapview.h:130,1935-1936`): cycles `1 cm` to `50 cm` in `1 cm` steps — belongs in `docs/GUIDE.md` §6 ("Remaining work and grade completion").
10. **Settings excluded from the map SETTINGS panel** (`settings_spec.h:68-94`): `stakeout from`, `design file`, `vehicle *` overrides, `survey spacing`, `origin *`, `output folder`, `playtest mode`, `async save io`, and key bindings must still be edited in `survey_design.ini` — belongs in `docs/GUIDE.md` §10.1.
11. **Playtest hitch logging (`> 100 ms` frames)** (`session_stats.h:77-106`, `survey_design.cpp:4589-4590`): records per-layer/per-hook spike events under `evidence\` when `playtest mode` is active — belongs in `docs/GUIDE.md` §10.1 (`playtest mode`).
12. **Num Lock warning omits loop keys** (`survey_design.cpp:4679`): `loop road` and `loop stick later` are missing from the Num Lock check list (minor code omission, not a doc gap, but affects players who unbind other numpad keys).

---

## 3. Stale Sections

1. `docs/GUIDE.md:3` — Still states version `0.8.1` despite documenting `0.8.2`, `0.8.3`, and unreleased `0.9.0` features throughout.
2. `docs/GUIDE.md:585` — Claims "Side slopes outside pads and roads are **not** counted", which has been untrue since `0.8.0` added 2:1 default side slopes.
3. `docs/GUIDE.md:950` — §7.4 warning still says `blades follow curves` is "Off by default", contradicting §1 (`docs/GUIDE.md:106`), §10.1 (`docs/GUIDE.md:1145`), and `mod.toml:275`.
4. `docs/GUIDE.md:836,852` — Describes road edges/ribbon as appearing only on banked curves and runoffs, rather than along the whole road as in `0.9.0`.
5. `docs/GUIDE.md:1069-1078` — §8.2 Per-save files table predates `_loops.txt`, `_ramps.txt`, and `_locks.txt`.
6. `docs/GUIDE.md:83,1001,1411,1615-1618` — Refers to `FILES`, `EXPORT`, and `IMPORT` as top-level toolbar buttons from before the `0.9.0` `FILE v` drop-down.
7. `docs/GUIDE.md:1270` — Bug-reporting example still cites `survey_design 0.8.0`.
8. `docs/KEYS.md:58` — Still says legend colour locks are "for this session" (they are persisted per save in `<save>_locks.txt`).
9. `tools/README.md:3` — Still introduces the folder as "Two command-line helpers" despite adding `dt_preflight.py` below.