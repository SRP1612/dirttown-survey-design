# Release Code Review: Survey and Design v0.5.0 (2026-12-13)

**Scope:** Read-only review for public Nexus Mods release, focusing on `16a7e47..HEAD` (plus pending working-tree packaging edits): `mod/src/eg.h`, `mod/src/stakeout.h`, `mod/src/mapview.h`, `mod/src/gamefn.h`, `mod/src/volumes.h`, `mod/src/survey_design.cpp`, `tools/*.py`, `package.bat`, and docs/repo hygiene.

| Severity | Count | Summary |
|---|---:|---|
| **High** | 5 | Missing default output folder on `Ctrl+L` / radii save; UTF-8 vs ANSI path mismatch; `Undo` stick loss; multiplayer guest undo/poke hazards; map freeze on large false origin |
| **Medium** | 6 | Pad inner/edge stick LandXML & PNEZD round-trip breaks; index-based stick edits without `id` check; stale cross-site `.dteg`/radii state; `ShapePad` super-triangle hull drops; concurrent `Ctrl+E` race; `gfn` missing `T0` gate |
| **Low** | 4 | Committed personal path in `designs/first_design.xml` & `author = "Stickypow"`; misleading 0-stick map-edit toast & off-map add; map readout vs tint mismatch; `DrawTint` `NaN` calls & `WantCaptureKeyboard` |

---

## High

### H1. `Ctrl+L` (`eg::Save`) and bend-radius persistence (`SaveRadii`) fail on fresh installs because `OutputRoot()` is never created
- **File:** `mod/src/survey_design.cpp:86-98, 710-719, 957-993` and `mod/src/eg.h:591`
- **Failure scenario:** With `output folder = ""` (the default in `mod/mod.toml:205`), `OutputRoot()` resolves to `Documents\Dirt Town Surveys`, which does not exist on a new user's PC. Only `ExportDesign()` (`:728`) and `WriteAsync()` (`:937`) call `MakeDir()`. When a new player follows `docs/PLAYER_GUIDE.md:70-74` and presses `Ctrl+L` first, `StepEg` finishes capturing 100% of the grid and calls `eg::Save(gr, g_egFile, &err)`, where `CreateFileW` fails with `ERROR_PATH_NOT_FOUND` (`"Original ground: saving failed: cannot open temporary file for writing"`). Pressing `Ctrl+Num8` / `Ctrl+Num2` (`SaveRadii`, `:714`) also silently fails `fopen` until `Ctrl+E` has been used at least once.
- **Suggested fix:** Call `MakeDir(OutputRoot())` before writing in `StepEg` (`:991`) and `SaveRadii` (`:713`) (or create parent directories inside `eg::Save`).

### H2. UTF-8 vs ANSI (`CP_ACP`) path mismatch between `OutputRoot()` / `eg.h` and `*A` / `fopen` calls breaks file I/O on non-ASCII Windows usernames
- **File:** `mod/src/survey_design.cpp:92, 105-124, 158, 192-195, 228, 246-276, 703, 714-718, 728-731, 1044` and `mod/src/stakeout.h:265, 338` (vs `mod/src/eg.h:178-188, 587, 681`)
- **Failure scenario:** `OutputRoot()` converts `FOLDERID_Documents` to **UTF-8** (`WideCharToMultiByte(CP_UTF8, ...)` into a `MAX_PATH` buffer that can also truncate long paths), and `ml->Setting` returns UTF-8. `eg::Save`/`eg::Load` interpret paths as UTF-8 (`CreateFileW`), whereas `MakeDir` (`SHCreateDirectoryExA`), `ExportDesign`/`WriteGrid`/`SaveRadii`/`stake::Load`/`LoadSticks` (`fopen`, `MoveFileExA`, `GetFileAttributesExA`), and `NewestLog` (`GetEnvironmentVariableA`/`FindFirstFileA`) interpret bytes as `CP_ACP`. On a Windows account with non-ASCII characters (e.g. `C:\Users\José\Documents` or `OneDrive\Dokumente`), `MakeDir` creates a mojibake folder (`JosÃ©`) while `eg::Save` tries to write into `José` and still fails even after `Ctrl+E`, and `stake::Load` fails to open non-ASCII `design file` paths.
- **Suggested fix:** Move `eg::detail::Utf8ToWide` to a shared helper and use wide Win32/CRT APIs (`SHCreateDirectoryExW`, `_wfopen`, `MoveFileExW`, `GetFileAttributesExW`, `GetEnvironmentVariableW` + `FindFirstFileW`) everywhere, sizing `OutputRoot`'s UTF-8 conversion dynamically instead of `char buf[MAX_PATH]`.

### H3. `Undo()` permanently loses deleted/cleared sticks within `0.5 m` of another stick and invalidates older undo steps by changing stick IDs
- **File:** `mod/src/survey_design.cpp:580-611, 552-564, 630-657`
- **Failure scenario:**
  1. `MoveStick` (map drag, `Num4`, `Num6`) pokes `x`/`z` directly without enforcing the `0.5 m` spacing rule, and `dt_sticks.py import` also allows sticks `< 0.5 m` apart (common at road-to-road tie-ins or dense curves). `DeleteStick` / `ClearColour` (`kPull`) always succeeds, but `Undo()` restores sticks via `gfn::Edit(kPlant)` (`:593`), which `ValidateStickOp` refuses (`gone++`) if any stick of any colour sits within `0.5 m`. Line `608` (`g_undo.pop_back()`) unconditionally discards the undo step, **permanently losing the player's sticks**.
  2. Re-planting a deleted or cleared stick via `kPlant` assigns a **new `id`** (`next_id++`) and resets `base = mark, steps = 0`, but `Undo()` does not update older `g_undo` entries that still reference `w.old.id`. Pressing `Num0` again to undo an earlier move, height edit, or add on that stick fails (`"0 stick(s) back, 1 no longer there"`).
- **Suggested fix:** When `kPlant` succeeds in `Undo()`, read the newly planted stick's `id` (`areas[w.area]` tail) and rewrite matching `(w.area, old_id)` across earlier `g_undo` entries. If any `kPlant` in `Undo()` is refused, keep the failed `Was` entries on `g_undo` (or enforce/warn on `< 0.5 m` in `MoveStick`).

### H4. Multiplayer guest (`net client`) edits corrupt `g_undo` (causing `Undo` to delete pre-existing host sticks) and desync local memory
- **File:** `mod/src/survey_design.cpp:615-628, 662-695, 552-579` and `mod/src/gamefn.h:111-116`
- **Failure scenario:** On a multiplayer client, `RequestStickEdit` (`gfn::Edit`) queues the op for the host and returns `true` **before** `areas[area]` is updated (`research/stick_functions.md:69`). `AddStick` (`:621-624`) immediately reads the current tail of `areas[area]` — which is an **existing pre-edit stick** — and records `Was{added=true, old=existing}`; pressing `Num0` then pulls the host's pre-existing stick. In `PlaceCurveSticks` (`:682-688`), `StickPtr(t, 0)` fails on the still-empty target area, skipping `kMode(road=1)`, pushing no undo entry, and toasting `"none placed"` while queuing up to 256 pad sticks to the host. Direct pokes (`MoveStick`, `SetHeights`) also lack an `ml->Session` check and desync guest memory.
- **Suggested fix:** Gate all stick-editing entry points (`EditKeys`, `TypeKeys`, `MapEdit`) on single-player / host status: check `ml->version >= 5 && ml->Session` (`int p = 0; if (ml->Session(&p) && p != 0) return;`), and also refuse edits when `gfn::Probe` shows a net client or active replay (`take != 0`).

### H5. Unclamped `origin easting` / `origin northing` causes an infinite loop on the render thread when opening the map (`Ctrl+M`)
- **File:** `mod/src/mapview.h:673-680, 816-825` and `mod/src/survey_design.cpp:1025`
- **Failure scenario:** Unlike `:1026-1032`, `g_e0` and `g_n0` are not clamped (`SettingNum` accepts any finite `double`). If `|origin easting|` or `|origin northing|` in `survey_design.ini` is `>= 1e16` (where `ulp(E) >= gstep`), `for (double E = ...; E <= view.x1 + in.e0; E += gstep)` evaluates `E + gstep == E` forever, freezing Dirt Town the instant `Ctrl+M` is pressed.
- **Suggested fix:** Clamp `g_e0` and `g_n0` to `[-1e9, 1e9]` in `Update`, and bound the grid loops in `mapview.h` by integer step count (`int n = 0; n < 512`).

---

## Medium

### M1. Pad export (`Ctrl+E`) breaks Civil 3D / `dt_sticks.py` / `stake::Load` round-trips for interior peak sticks and collinear edge sticks
- **File:** `mod/src/survey_design.cpp:766-789`, `tools/dt_sticks.py:353-356`, and `mod/src/stakeout.h:75-76, 140-149, 253-261`
- **Failure scenario:**
  1. **2+ interior pad sticks:** `ExportDesign` (`:779`) writes `<PlanFeature name="GreenPad">` plus `<PlanFeature name="GreenPadInner">`. Despite `:777` and `docs/PLAYER_GUIDE.md:307`, `dt_sticks.py import` **refuses** the XML (`"green: 2 feature lines (GreenPad, GreenPadInner) but the game has one green area"`), even with `--only green`.
  2. **1 interior pad stick (the pyramid example in `PLAYER_GUIDE.md:260`):** `inner.size() == 1` (`:780`), so `<name>.xml` omits the peak stick completely, flattening the pyramid on XML re-import.
  3. **Collinear grade-break stick along a pad edge:** `ShapePad` (`stakeout.h:75-76`, `cross <= 1e-9`) pops collinear boundary sticks off `ft.ring` into `inner`. A stick raised at the midpoint of a pad edge (`(0,0,10), (10,0,12), (20,0,10)`) is excluded from the drawn perimeter line (which cuts straight from `(0,0,10)` to `(20,0,10)` underground) and dropped from `<name>.xml` if alone.
  4. **Exported PNEZD `<name>.csv` loaded via `stakeout from = design`:** `ReadPnezd` groups all `"GREEN PAD"` points without calling `ShapePad`, drawing interior peaks as perimeter dents and overlapping vertex-0 fan triangles in `PadTop`.
- **Suggested fix:** In `dt_sticks.py:read_landxml`, merge `<Colour>PadInner` into `<Colour>Pad` (or accept `<CgPoints>`/`<Location>` points so 1-stick peaks also round-trip in LandXML); in `ReadPnezd`, run `ShapePad` when a pad has interior points or distinct `<COLOUR> PAD INNER` descriptions.

### M2. `MoveStick`, `DeleteStick`, and `SetHeights` target sticks by raw array index `q.n - 1` without verifying `Stick::id`
- **File:** `mod/src/survey_design.cpp:552-579, 630-639, 874-929, 1603, 1608`
- **Failure scenario:** `g_design` is built once at `:1065`, before `EditKeys` (`:1170`) and `MapFrame` (`:1629`, which loops `for (const MapEvent& e : g_map.events)`) execute in the same frame. If two events run before `g_design` refreshes (e.g. `Ctrl+Num0` + map interaction, or middle-clicking stick A while pressing `Delete` with stick B selected in the same colour where `idx_A < idx_B`), the first `kPull` shifts `areas[area]` via `memmove` and the second call uses stale `q.n - 1`, deleting or moving the wrong stick.
- **Suggested fix:** Pass `q.id` into `MoveStick`, `DeleteStick`, and `SetHeights`, and resolve/verify `cur.id == id` (falling back to an `id` scan in `area`, as `Undo` and `TypeKeys` already do).

### M3. `ReadSite()` ignores `site 'start' loaded`, and late log flushes keep the previous site's `.dteg` and `_curve_radii.txt`
- **File:** `mod/src/survey_design.cpp:141-151, 700-719, 957-966, 1021, 1125`
- **Failure scenario:** Dirt Town's main menu loads a live 3D backdrop site named `'start'` (non-null `site`). Unlike `CurrentSave()` (`:171`), `ReadSite()` (`:143`) ignores `nm == "start"` without clearing `si.name`, returning the previously played site `A`. Moreover, when loading site `B`, `LoadEg()` (`:1125`) and `LoadRadii()` (`:1021`) run on frame 1 — before `"site 'B' loaded in"` may be flushed to `run.*.log` (noted at `:712, :965`). Consequently: (a) pressing `Ctrl+L` at the main menu merges menu terrain into `A_original_ground.dteg`; (b) playing site `B` without pressing `Ctrl+L` leaves `A_original_ground.dteg` loaded (or fails to auto-load `B_original_ground.dteg`) for `Ctrl+B` volumes, `Ctrl+M` `vs original`, and `Ctrl+E`; (c) `SaveRadii()` (`:711`) only re-checks `ReadSite()` when the path ended in `\site_curve_radii.txt`, so editing a radius in `B` overwrites `A_curve_radii.txt`.
- **Suggested fix:** Reset `si = SiteInfo{}` on `nm == "start"` in `ReadSite()` (and refuse `StartEg` on `"start"`/`"site"`). Re-check the resolved site slug on the 1 Hz timer for a few seconds after `site != g_site` (or on log mtime change) and reload `LoadEg()` / `LoadRadii()` whenever the slug changes.

### M4. `ShapePad` Bowyer-Watson `20 * span` super-triangle drops flat convex-hull boundary triangles
- **File:** `mod/src/stakeout.h:91, 105-126`
- **Failure scenario:** Super-triangle vertex `S2 = (0, 20 * span)` sits only `~8.95 * span` from the origin to edges `S0–S2`/`S1–S2`, and `ShapePad` has no post-pass hull fill. If 3 sticks along an east/west pad edge bow slightly outward (e.g. `A=(50,-50), M=(50.02,0), B=(50,50)` on a 100 m pad: `cross = 2.0 >> 1e-9` so `M` is on `ft.ring`; `(A,M,B)` circumcenter `ux = -62450, R^2 = 3.906e9`), `S2 = (0, 2000)` lies inside `(A,M,B)`'s circumcircle (`d^2 = 3.904e9 < R^2`). Bowyer-Watson flips `(A,B)` to `(M,S2)` and `:123` drops `S2`, leaving a hole inside `ft.ring` where `PadTop` returns `false` ("off design").
- **Suggested fix:** Use `10000 * span` for the super-triangle (matching the game's constant at `0x1C1F7E8`, `research/stick_functions.md:186`) and fill any concave boundary gap along `0..ft.ring - 1`.

### M5. Concurrent `Ctrl+E` presses race on identical `_original_ground` output paths and `WriteGrid` ignores write errors
- **File:** `mod/src/survey_design.cpp:240-313, 724-804, 936-951`
- **Failure scenario:** An `eg::Grid` up to `4001 x 4001` (16M points) takes tens of seconds to serialize into multi-GB `.xml`/`.csv`/`.asc`/`.png` files on `WriteAsync`'s background thread. Neither `ExportDesign` nor `WriteAsync` checks `g_hud.writing`, and `Stamp()` has 1-second resolution: pressing `Ctrl+E` twice within a second spawns two `WriteGrid` threads writing concurrently to the exact same 6 files, corrupting output and clearing `g_hud.writing = false` when the first finishes. `WriteGrid` (`:246-296`) also never checks `ferror`/`fclose` before reporting `"Survey written"`.
- **Suggested fix:** Skip or refuse `WriteAsync` while `g_hud.writing` is true (using an atomic flag/counter), disambiguate colliding export directory names (`-2`, `-3`), and check `ferror`/`fclose` across all files in `WriteGrid`.

### M6. `gamefn.h` calls `g_rebuild` and `g_edit` without gating on `T0` object validation (`ctx[0] == 0.02f`)
- **File:** `mod/src/gamefn.h:45, 94-116` and `mod/src/survey_design.cpp:500-514, 1076-1089`
- **Failure scenario:** `Update` runs `gfn::Read` (`T0`) and logs `"reads failed at areas-0x1610"` on failure without disabling `gfn` or verifying `pr.ctx[0] == 0.02f` (contrary to `research/stick_functions.md:280`: *"If not, g is wrong. Stop."*). Because `g_rebuild` calls `operator delete` on 4 `std::vector`s at `g + 0x1710` and `g_edit` mutates heap vectors, SEH `__try` in `gamefn.h:107, 114` cannot prevent heap corruption if `g_areas` ever matched a non-`G` stack block or went stale across an in-place reload reusing the same `site` pointer. (Also `gfn::Init` `:45` resets `g_height` but not `g_rebuild`/`g_edit`.)
- **Suggested fix:** Verify `float step = 0; dtg::Rd(g + 0x1A3C, &step) && std::fabs(step - 0.02f) < 1e-4f` inside `gfn::Height`, `Rebuild`, and `Edit` (and reset `g_rebuild = nullptr; g_edit = nullptr;` in `gfn::Init`).

---

## Low

### L1. Local Windows user path committed in `designs/first_design.xml` and `author = "Stickypow"` in `mod/mod.toml`
- **File:** `designs/first_design.xml:6` and `mod/mod.toml:6`
- **Failure scenario:** `designs/first_design.xml:6` (committed in git, though not packaged by `package.bat`) contains `<Project name="Design">`. Also `mod/mod.toml:6` (shipped in the Nexus zip) has `author = "Stickypow"`, whereas `LICENSE:3` and git commits use `"SRP1612"`. (Note: `CHANGELOG.md` and `docs/NEXUS_PAGE.md` are currently untracked in git; commit them before tagging.)
- **Suggested fix:** Scrub `<Project name="...">` to `"Design"` in `designs/first_design.xml`, and confirm whether `mod/mod.toml` `author` should be `"SRP1612"`.

### L2. Misleading `"set stakeout from = sticks"` toast on a 0-stick site and off-map `MapEvent::Add` height fallback
- **File:** `mod/src/survey_design.cpp:1577, 1586-1588, 825, 871` and `docs/PLAYER_GUIDE.md:265`
- **Failure scenario:**
  1. On a fresh site with 0 sticks, `LiveSticks` requires `sticks > 0` for its initial stack search, so `g_live` is `false` even when `stakeout from = sticks` is already configured. Opening the map, picking `EDIT` -> `ADD: Green` -> `New pad`, and right-clicking toasts `"Map editing works on the game's sticks: set stakeout from = sticks"` instead of explaining that one stick must first be planted with the game's stick tool (`PLAYER_GUIDE.md:265` also omits this under *Editing on the map*).
  2. When a stick is selected and the player right-clicks **outside the terrain map** (`in.ground` returns `false`, `e.y` is `NaN`), `MapEdit` (`:1586`) falls back to the selected stick's height and plants an off-map stick instead of saying `"Map: no ground height there"`.
- **Suggested fix:** When `g_fromSticks && !g_live`, say `"Place at least one stick with the game's stick tool first"` (and mention this in `PLAYER_GUIDE.md:265`); in `MapEdit`, reject `Add` outside `DtMapRect` instead of falling back to `sel`'s height.

### L3. Map bottom readout ignores `in.exact` and `st.tintOrig` (`vs original`), disagreeing with the map tint and contours
- **File:** `mod/src/mapview.h:876, 893-895` (vs `:346-347, 384, 401`)
- **Failure scenario:** Proposed contours (`UpdateDesign`) apply `in.exact` and cut/fill tint (`DrawTint`) uses `in.original` when `vs original` is active, but the bottom cursor readout evaluates `stake::Elevation` without `in.exact` and always computes `CutFill(gy - dy)` against live `gy`. Hovering an excavated pad in `vs original` mode can show dark-red cut tint under the cursor while the text readout says `ON GRADE`.
- **Suggested fix:** Apply `in.exact` to `dy` in the cursor readout, and compare against `oy` when `st.tintOrig && in.original` has a reading.

### L4. `DrawTint` samples ground on `NaN` cells; minor map-edit & `WantCaptureKeyboard` input edges
- **File:** `mod/src/mapview.h:398-403, 506, 659` and `mod/src/survey_design.cpp:1113-1173`
- **Failure scenario:** (a) `DrawTint` calls `in.original` / `st.ground.At` before testing `std::isfinite(want)`, doing up to `1024 x 1024` wasted `std::function`/bilinear calls per frame across empty cells between roads. (b) Middle-click delete (`:659`) omits `released &&` (unlike `:611, :652`), and toggling `Edit` off (`:506`) leaves `st.clearArm` armed for up to 3 s. (c) Hotkeys in `Update`/`OnFrame` do not check `!ImGui::GetIO().WantCaptureKeyboard` (and `:1126, 1141, 1171-1173` still hardcode `!shift`, blocking custom `Shift+` bindings).
- **Suggested fix:** Check `if (std::isfinite(want))` before sampling ground in `DrawTint`; add `released &&` on `:659` and clear `st.clearArm = -1` on `:506`; gate hotkeys on `!ImGui::GetIO().WantCaptureKeyboard` when ImGui exists.

---

## False-Positive Checks Performed

- **Compiled DLL binary PII scan (`mod/build/survey_design.dll`, `mod/build.bat`):** Scanned ASCII and UTF-16LE strings in `survey_design.dll` for `Users`, `<username>`, `OneDrive`, and `.pdb`; completely clean (no `/Zi`/`/DEBUG`, and `imconfig_game.h` disables `IM_ASSERT` `__FILE__` strings).
- **Repo / git history PII scan:** Checked tracked files and commit metadata (`SRP1612 <223901737+SRP1612@users.noreply.github.com>`); no Steam64 IDs, emails, or `<username>`/`OneDrive` paths exist (only `designs/first_design.xml:6` and `mod.toml:6`, noted in L1).
- **Path confinement / directory traversal (`survey_design.cpp`, `eg.h`, `tools/*.py`):** Verified `Slug()` strips all non-alphanumeric bytes, confining every mod write (`.dteg`, `.tmp`, `_curve_radii.txt`, `_design_<stamp>\*`) inside `OutputRoot()`. `dt_sticks.py` writes only `<dst>` (atomically via `.tmp`) plus `<root>\backups\`, and `dt_survey.py` writes only under `--dir` (`<root>\surveys\`) plus `<game>\mods\kit_cmd.txt`.
- **`gamefn.h` ABI, `StickOp` layout, Smooth Grading compatibility, and height-mode pulls:** Verified MS x64 calling conventions (`rcx, edx, xmm2, xmm3, [rsp+0x28..0x38]`) and 28-byte packed `StickOp` offsets against build `5c25db8fe242` disassembly. Confirmed `kHeightPat`/`kHeightPat2` inspect `0xC68790+0..25` while `CAEG Smooth Grading` hooks `call 0x4CA250` at `0xC687F1` (`+0x61`), so both mods coexist. Confirmed pulling a stick currently in the game's height mode via `0x1105C20` is handled safely by `0x1106820`/`0x1106A70`.
- **`eg.h` DTEG parser memory safety & mid-capture reads:** Verified `eg::Load` validates signed `nx, nz` in `[2, 4001]` before `uint64_t` size math (`fileBytes == expectedBytes`), preventing integer overflow or crafted-header OOM, verifies CRC-32 before committing `*out`, and `OriginalGround`/`MapFrame`/`EgToSurvey` all check `!g_egOn` so in-progress `work_` is never exposed early.
- **Pad cocircular corners & interior stick drag (`stakeout.h:111`, `mapview.h:794`):** Verified strict `< t.r2 * (1 - 1e-12)` triangulates axis-aligned rectangles (4 cocircular corners) into 2 non-overlapping triangles, and `inside = i >= n` prevents bogus outline rubber-band lines or `% 0` when dragging an interior pad stick.
- **Prior critical fixes (`review_2026-12-13.md` C1–C4):** Confirmed stack scan bounds + `VirtualQuery` guard-page protection (`C1`/`H1`), `GetModuleHandleExW` + `FreeLibraryAndExitThread` worker pinning (`C2`), COM-free `DllMain` (`C3`), and `ReadLandXml` `<PntList3D>` `npos` guard (`C4`) remain intact.
