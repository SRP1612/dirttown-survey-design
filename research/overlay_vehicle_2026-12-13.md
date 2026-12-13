# World overlay (`Ctrl+O`) drift in vehicles — root-cause investigation (2026-12-13)

Read-only investigation of `survey_design` (`mod\src\dt_game.h`, `mod\src\survey_design.cpp`), `DirtTownModLoader-3.0.0`
(`src\luau_bridge.cpp`, `src\kit.cpp`, `src\kit_spawner.cpp`, `src\kit_thunks.asm`), static disassembly of
`<game>\dirttown.exe` (0.2.0 build `5c25db8fe242`, image base `0x140000000`; addresses below are **RVAs**),
`<game>\mods\modloader.log`, and five in-vehicle F8 dumps (`%APPDATA%\Dirt Town\<account>\dumps\mark_*-20261213-*.zip`).

---

## Ranked causes

### 1. CONFIRMED ROOT CAUSE — `CamFind` locks onto an on-foot scratch stack slot (`site - 108736`), not the render camera (`site + 0x35BA0`)

* **Where the real camera lives (`dirttown.exe`, build `5c25`):**
  In the main loop `0x899EF0`, `site` (`r12`) is allocated on the thread's 323 KB stack frame at
  `(rsp + 0x1B23F) & ~31 = rsp + 0x1B220` (`0x899F73..0x899F92`). The game's true render camera is the 56-byte struct at
  **`site + 0x35BA0`** (`0x89A686..0x89A6E2`, pointer kept in `[rsp + 0x688]`):
  ```c
  struct GameCam {          // site + 0x35BA0 on build 5c25db8fe242
      double eye[3];        // +0x00..+0x17: world eye (x, y, z)
      double eye_w;         // +0x18: 4th lane of 256-bit ymm writes (not kept equal to eye[2] in chase/free cam!)
      float  yaw, pitch;    // +0x20, +0x24: radians (0 = -Z north, +pi/2 = +X east; +pitch = up)
      float  fov_deg, roll; // +0x28 (init 55.0f), +0x2C (radians, init 0.0f)
      float  z_near, z_far; // +0x30 (init 0.3f, 0.05f zoomed), +0x34 (2000.0f = 0x44FA0000, constant)
  };
  ```
  The F8 dump's `[camera]` writer (`0x8A8AC2..0x8A8BEE`) reads **`site + 0x35BA0`** and converts `(yaw, pitch)` into
  `forward[3]` on the fly via `0x87F500` — which is why projecting `sticks.toml` offline with `state.txt`'s `[camera]`
  matches `shot.jpg` pixel-for-pixel.
* **Why `CamFind` misses `site + 0x35BA0` and hits `site - 108736` (`rsp + 0x960`):**
  `dtg::CamOk` (`mod\src\dt_game.h:90-97`, copied from `<loader>\src\luau_bridge.cpp:827-834`) expects unit `forward[3]`
  floats at `+0x20` and `near, fov` at `-0x68, -0x64`. `site + 0x35BA0` has Euler angles + `fov` at `+0x20..+0x2B`
  (`yaw² + pitch² + fov² ≈ 3025 ≠ 1`), so `CamOk` rejects it. Instead, `CamFind`'s `-0x40000..+0x40000` scan
  (`dt_game.h:129`) matches **`site - 108736` (`-0x1A8C0` = `rsp + 0x960`)** (logged in `mods\modloader.log`:
  `survey_design: dt_game: camera at site-108736`), a temporary stack buffer that happens to sit `+0x68` bytes above two
  unrelated stack locals (`[rsp + 0x8F8]` saved `z_near`, `[rsp + 0x8FC]` saved `fov_deg`).
* **Why on foot works, why vehicles break, and how `loader.marker` compares:**
  * At `0x8A08B3`, the loop calls `IsWalkerOnFoot(site)` (`0xC51E00`). **On foot**, it returns `1`, and `0x8A08C0..0x8A0964`
    copies `eye` from `site + 0x35BA0` to `[rsp + 0x960]` and writes unit `forward[3]` into `[rsp + 0x980]` (`c + 0x20`).
  * **In a vehicle**, `0xC51E00` returns `0` and `0x8A08BA` **skips** updating `[rsp + 0x960..0x98B]`. Worse, every frame
    after `ML_FRAME` (`0x8A2E18 -> 0x8A9119..0x8A915A`), `0x1204E80` queries the driven machine's vtable slot 23
    (`+0xB8`, `MachPos`, `[site + 0x15B5C]`) for interaction prompts and **overwrites `[rsp + 0x960]` (`c + 0x00`) with
    the vehicle's world position**. Meanwhile `[rsp + 0x980]` (`c + 0x20`, `forward`) stays **frozen** at the last
    on-foot look vector (or the last F8 dump's `forward`, because `0x8A8ACC` uses `[rsp + 0x980]` as scratch!).
  * `loader.marker` (`<loader>\src\luau_bridge.cpp:836`) re-runs strict `CamOk` (`|e[3] - e[2]| <= 2`) every frame:
    because `MachPos` does not copy `z` into `+0x18`, `loader.marker` loses the camera and **vanishes** in vehicles
    whenever `|veh.z| > 2` (and has the same bug when `|veh.z| <= 2`). Commit `8c383d2` added `CamKeep`
    (`dt_game.h:100-106`), keeping `site - 108736` alive in vehicles, so `MakeView` (`survey_design.cpp:1450-1464`)
    projects sticks from `eye = vehicle_pos` along `fwd = frozen_dir` (and `DtHeading`, `dt_game.h:204-208`, shows the
    frozen compass bearing on the slip).
* **Screenshot + dump proof:** Across four consecutive F8 dumps on a moving dirtbike (`t158017 -> t158888 -> t159045 -> t159383`),
  `state.txt` `[camera] yaw_deg` was `59.8° -> 220.2° -> 271.0° -> 109.8°`, while the survey slip's `HEADING` in
  `shot_ui.jpg` read `068° -> 060° -> 220° -> 271°` — each dump froze `[rsp + 0x980]` at the *previous* F8 dump's view!
  Projecting `t158888`'s green sticks from `dirtbike_pos (69.824, 9.034, -34.139)` with `t158017`'s `forward` reproduces
  every misplaced `G1..G9` label in `t158888`'s `shot_ui.jpg` to within 1 px.

### 2. CONFIRMED SECONDARY (cab camera only) — `MakeView` and `View::Cam` ignore camera `roll` (`site + 0x35BCC`)

* **Evidence:** Chase/foot camera zeroes `roll` (`0x8879A5`), so `roll == 0` in all chase dumps. In **cab view**
  (`mode == 1` at `site + 0x356E0`), `0x88846F..0x888474` writes chassis `roll = atan2f(...)` to `site + 0x35BCC`, and
  the game's view-matrix builder `0x00DFAA0` (`0x00DFAE1..0x00DFBA8`) rotates `right` and `up` around `forward` by `roll`.
  `MakeView` (`survey_design.cpp:1456-1461`) assumes `r[1] = 0` (world up) and `View::Cam` (`1438`) omits `dy * r[1]`,
  so once Cause 1 is fixed, cab view on a side slope or banking bike will tilt the overlay by `-roll`.

### 3. LATENT — `g_camOff` is not tied to `site` across menu/map changes (`dt_game.h:89, 108-118`)

* **Evidence:** In `mods\modloader.log`, the main menu's `'start'` site is on the heap (`0x23C...`) while an active map's
  `site` is on the stack (`0xF1...`). `CamFind` keeps `g_camOff` across `site` pointer changes unless `CamKeep` faults or fails.

### 4. RULED OUT for `site + 0x35BA0` — Simulation tick vs render interpolation / chase-camera smoothing lag

* **Evidence:** `OnFrame` (`survey_design.cpp:1749-1767`, `ML_FRAME` at `1872`) runs on the main thread inside
  `KitHudThunkR12` (`0x8A2D11`) or `KitHudLateThunkR12` (`0x8A2D56`, `<loader>\src\kit_spawner.cpp:860, 953-966`).
  Per-frame order in `0x899EF0`:
  1. `0x8A25AA`: stores render tick fraction `alpha` (`[0x141D9E7A0]`).
  2. `0x8A2628`: `camFn` (`0x88A920 -> 0x8CC5B0`) computes `t = (tick - 1) + alpha` (`0x88AA5B..0x88AA6E`) and writes
     `lerp(cam[T-1], cam[T], alpha)` (`0x8CC670..0x8CC75C`) — including chase smoothing — into **`site + 0x35BA0`**.
  3. `0x8A297C`: `RenderScene` (`0xAEC550`) renders the 3D scene directly from `site + 0x35BA0`.
  4. `0x8A2D11 / 0x8A2D56`: `ML_FRAME` (`OnFrame -> Update -> DrawWorld -> MakeView`) runs with `site + 0x35BA0` untouched.
  (Only the old on-foot copy at `0x8A08B3` had a 1-frame look lag because it ran before `0x8A2628`; `site + 0x35BA0` has **0 lag**.)

---

## Cheap in-game confirmation

1. **Cause 1 (0 code changes needed, or 1 slip line):** Sit in any vehicle, watch `HEADING` on the survey slip while
   orbiting the mouse camera — it stays frozen (and jumps to your look direction only when you press **F8**). Or log/show
   `DtCamera`'s `eye` vs `ml->PlayerPos`: in a vehicle `DtCamera` currently reports `eye == PlayerPos` instead of the chase eye.
2. **Cause 2:** After switching `DtCamera` to `site + 0x35BA0`, park a machine on a side slope and press `C` (cab view):
   without `roll`, overlay posts lean relative to the 3D sticks by `roll_deg`.

---

## Concrete proposed fixes

### Fix 1 + 3 (`mod\src\dt_game.h`) — Match and read the real `GameCam` struct (`o >= 0`), reset on `site` change

Search `o = 0 .. +0x60000` (inside `site`, never negative stack scratch; optional fast-path `0x35BA0` on `5c25` checked
against `Is(0x89A6A7, "498d8424a05b0300")`), and compute `fwd` + expose `roll` and `nearp`:

```cpp
struct DtCam { double eye[3]; float fwd[3], fov, roll, nearp; };
inline uintptr_t g_camSite = 0; inline intptr_t g_camOff = 0;
inline bool CamOk(uintptr_t c) {   // matches GameCam (site+0x35BA0 on 5c25): eye[3], yaw, pitch, fov, roll, near, far=2000
    const double* e = (const double*)c; const float* a = (const float*)(c + 0x20);
    if (!std::isfinite(e[0]) || !std::isfinite(e[1]) || !std::isfinite(e[2])) return false;   // ignore e[3]: diverges in chase/free cam (0x8878AD, 0x8CCC0F)
    if (fabs(e[0]) > 1e5 || fabs(e[2]) > 1e5 || fabs(e[1]) > 1e4 || fabs(e[0]) + fabs(e[2]) < 1) return false;
    return std::isfinite(a[0]) && fabs(a[0]) <= 6.5f && std::isfinite(a[1]) && fabs(a[1]) <= 1.6f &&
           a[2] > 10.f && a[2] < 150.f && std::isfinite(a[3]) && fabs(a[3]) <= 6.5f &&
           a[4] > 0.01f && a[4] < 2.f && fabs(a[5] - 2000.f) < 1.f;   // z_near ~0.3 (0.05 zoomed), z_far == 2000.f (0x89A69F)
}
inline bool CamKeep(uintptr_t c) {
    const double* e = (const double*)c; const float* a = (const float*)(c + 0x20);
    if (!std::isfinite(e[0]) || !std::isfinite(e[1]) || !std::isfinite(e[2]) || fabs(e[0]) > 1e5 || fabs(e[2]) > 1e5 || fabs(e[1]) > 1e4) return false;
    return std::isfinite(a[0]) && fabs(a[0]) <= 6.5f && std::isfinite(a[1]) && fabs(a[1]) <= 1.65f &&
           a[2] > 10.f && a[2] < 150.f && std::isfinite(a[3]) && fabs(a[3]) <= 6.5f && a[4] > 0.01f && a[4] < 5.f;
}
```
* In `CamFind(site)`: if `site != g_camSite`, set `g_camSite = site; g_camOff = 0;`. Scan `for (intptr_t o = 0; o < 0x60000; o += 8)` (adjusting `VirtualQuery` bounds to `[c, c + 0x38)`).
* In `DtCamera(site, &c)`: read `eye[0..2]` at `p`, `{yaw, pitch, fov, roll, nearp}` at `p + 0x20`, and set
  `cp = cosf(pitch)`, `c->fwd = { sinf(yaw) * cp, sinf(pitch), -cosf(yaw) * cp }` (matches `0x87F500`; fixes `DtHeading` too).

### Fix 2 (`mod\src\survey_design.cpp`) — Roll-aware basis in `MakeView` and `View::Cam` (matches `0x00DFAA0`)

* In `View::Cam` (`survey_design.cpp:1438`): include `dy * r[1]` and `v.nearp`:
  `c[0] = dx * r[0] + dy * r[1] + dz * r[2]; ... return c[2] > nearp;`
* In `MakeView` (`survey_design.cpp:1456-1462`): compute unrolled `r0 = (-f[2]/rl, 0, f[0]/rl)` and `u0 = r0 × f`, then
  rotate by `cr = cos(c.roll), sr = sin(c.roll)`: `r = cr * r0 + sr * u0`, `u = cr * u0 - sr * r0`.
