# Blades and buckets following the mod's curves (and banked turns)

Researched 2026-12-13. Static analysis only (capstone + pefile on `dirttown.exe`, nothing run or patched).
Implemented as `mod/src/bladehook.h` (hooks), `mod/src/bank.h` (the surface, unit-tested), settings
`blades follow curves`, `bank percent`, `bank runoff m`.

## Two game builds: read this first

The game was updated on disk at 18:32 on 2026-12-13. The exe now in the Steam folder is a **new build**:

- Build id **`25c710534b58`**, version string still `0.2.0`. Confirmed from the exe: the strings
  `--version\0 25c710534b58\0 0.2.0` (RVA 0x1D09959), `0.2.0\0 (\0 25c710534b58` (save writer) and the crash
  reporter's `%s in %s %s (%s)\n\0 25c710534b58\0 0.2.0`. The string `5c25db8fe242` no longer occurs in the exe.
  File size 33,303,552 bytes.
- Copies of both exes are kept in `DT\research\exe\` (`dirttown_5c25db8fe242.exe`, 32,745,472 bytes, and
  `dirttown_25c710534b58.exe`). **Every pattern and site below was checked on both copies** (`chk.py` / `chk5.py`
  in the scratch folder): on 5c25 the sampler has exactly the same 6 callers, and the wrapper
  `DesignHeightForArea` differs from 25c7's in 157 of 2816 bytes (rel32 / RIP displacements only).
- The CAEG Smooth Grading DLL embeds the 5c25 sites `0xC687F1, 0xC689C9, 0xC68E47` and `0x4CA250` as constants
  and has `game = ["5c25db8fe242"]` in its `mod.toml`, so it will not load on 25c7.
- **Dirt Town Mod Loader 3.0.0 does not know 25c7** (its builds: d688fe6ae923, 6567e33bb70c, 48a77946f76f,
  5c25db8fe242, 4b79ec0bbdee). On 25c7 its events (frame, tick) do not fire until the loader is updated;
  `HookCall` still works. This mod builds its alignments in the frame event, so on 25c7 **nothing happens until
  a loader that knows 25c7 is installed**. Nothing in this document could be tested in game.
- Every address is in a per-build table keyed by `ml->game_id` (`bladehook.h kHookBuilds`, and now `gamefn.h
  kFnBuilds` for the stick functions). An unknown build turns the feature off with one log line.

## 1. What the grade hold reads

All design-height queries go through one sampler (confirmed again in 25c7):

| | 5c25 RVA | 25c7 RVA |
|---|---|---|
| `DesignHeightGrad(sticks, cache, ctx, float x, float z, float* h, float* gx, float* gz)` | `0x4CA250` | `0x513E50` |

It calls `DesignHeightAt` once for h and, only when `gx` / `gz` are non-null, twice more each (central
differences, +-0.125 m, x4.0). Null gradient pointers are safe (25c7 `0x513E96`, `0x513ED4`: `cmp [rsp+0xC0], 0`).

It has exactly **6 call sites** in both builds, each at the same offset inside the same function (the functions
are byte-identical apart from rel32s), so the table maps one to one:

| # | What calls it (name is mine) | function 5c25 / 25c7 | call site 5c25 | call site 25c7 | off in fn |
|---|---|---|---|---|---|
| 0 | `DesignHeightForArea(g, area, x, z, &h, &gx, &gz)`: the grade grid (`0x110A8C0` mesh, heights live), other callers, and this mod's `gfn::Height` | `0xC68790` / `0xCD0910` | `0xC687F1` | `0xCD0971` | 0x61 |
| 1 | `EdgeTarget(g, machine, area, x, z, &h)`: level hold (`machine+0x5BC && +0x5C4` gives the fixed `+0x5C0`) or the design height, no gradient. Called by the cab's target-line drawing (25c7 `0x1234AE2/BC7/C32`) and `0xEADE0A` | `0xC68950` / `0xCD0AD0` | `0xC689C9` | `0xCD0B49` | 0x79 |
| 2 | `GradeReadout(&out, g, machine)`: **the readout the hold's servo reads**. Blade centre | `0xC68A70` / `0xCD0BF0` | `0xC68E47` | `0xCD0FC7` | 0x3D7 |
| 3 | same, blade end (centre + half-width vector) | | `0xC68F0C` | `0xCD108C` | 0x49C |
| 4 | same, other blade end | | `0xC68FB6` | `0xCD1136` | 0x546 |
| 5 | `HoldOnSticks(g, machine)`: engaging the hold logs "hold: on the sticks, the edge held at %.3f m at tick %d, ..." and stores the design height at the edge in `machine+0x5C0` | `0xC690B0` / `0xCD1230` | `0xC691DE` | `0xCD135E` | 0x12E |

How the readout drives the blades (confidence: **medium-high**):
- 25c7 `0x11639EE` (the per-machine update) calls `GradeReadout` for every machine whose vtable `+0x288`
  returns a grade item, then copies the 32-byte result to **`machine+0x5E0`**. The struct: `+0` valid byte,
  `+0x4` / `+0x8` cut-fill at the two blade ends, `+0xC` at the centre (design height minus `machine+0x5D8`,
  the hold offset), `+0x10..0x18` slopes.
- The data strings say the hold's servo works from this readout: "the hold's servo is the step script's
  (machine.grade)", "the servo levels no cross grade, so there is no tilt for Tilt lock to lock", "the servo reads
  the edge's rise per radian about the driven ram's hinge". The cross grade comes from the two end values, so a
  banked surface makes a tilting blade tilt (machines without tilt hold height only).
- Hold modes: `machine+0x5BC` hold on, `+0x5C4` level (fixed height `+0x5C0`), `+0x5DC` the chosen area
  (`machines.hold_area`: "Choose which grade sticks the grade hold follows"; negative = Nearest, resolved by
  `0xCD09C0` -> `0x1172010` nearest colour). In level mode the readout uses `+0x5C0` and never calls the
  sampler; with a colour or Nearest it calls the sampler for that colour.

So hooking the 3 readout calls (2-4) is what makes blades and buckets follow; 0 makes the grade grid and this
mod's own cut / fill agree; 1 and 5 keep the cab line and the logged hold height consistent. CAEG Smooth Grading
hooks the same 6 calls on 5c25 for the same reason.

Not checked: whether every machine type (excavator bucket with `excavator.hold_grade_held`, dozer, grader) uses
`GradeReadout`; the data strings suggest one grade-hold row per machine, read through `Machine::hold`.

## 2. Byte patterns (all verified on 25c7 by `chk.py`; 5c25 by the earlier research where noted)

| What | pattern | where |
|---|---|---|
| DesignHeightGrad | `55 57 56 53 48 83 EC 68 C5 F8 11 74 24 50 48 8B 84 24 B8 00 00 00` | fn+0 (5c25: stick_functions.md section 7; 25c7: unique, 0x513E50) |
| DesignHeightForArea | `48 83 EC 48 31 C0 83 FA 07 77` + `89 D2 C5 FA 11 5C 24 20 4C 8D 81 3C 1A 00 00` at fn+11 | 5c25 0xC68790 (gamefn.h), 25c7 0xCD0910 |
| EdgeTarget | `48 83 EC 48 80 BA BC 05 00 00 00` | fn+0 |
| GradeReadout | `41 55 41 54 55 57 56 53 48 81 EC 08 01 00 00` | fn+0 |
| HoldOnSticks | `57 56 53 48 81 EC D0 00 00 00 48 8B 02` | fn+0 |
| each site | `E8 rel32` to DesignHeightGrad | checked again by the loader's HookCall |

All patterns match on both builds (checked on the two exe copies). A mismatch at run time (another build under
a known id) turns the feature off with a log line naming the site.

Struct offsets used at run time, the same in both builds (seen in the 25c7 code above): sticks
`g+0x1618+area*0x20`, cache `g+0x1710+area*0x60`, ctx `g+0x1A3C` (height step 0.02), area mode byte
`g+0x1610+area*0x20`, rebuild generation `g+0x1A10` (25c7 `0x11703A9: add dword [rbx+0x1A10], 1`).

Other 25c7 addresses found while doing this (for gamefn.h):

| What | 5c25 | 25c7 | evidence |
|---|---|---|---|
| RebuildAreaCache | `0x1105410` | `0x1170210` | prologue pattern unique; `add [rbx+0x1A10],1` at fn+0x199 |
| RequestStickEdit | `0x1105C20` | `0x1170A20` | prologue matches 3 places; fn+0x18 is `0F B6 3A 48 89 CB 48 89 D6 80 B9 AA 5C 01 00 00`: the take flag moved from `g+0x1630A` to `g+0x15CAA` |
| GradeReadout copy to the machine | | `0x11639EE` call, `0x11639FC` store to `+0x5E0` | |

The game object's later offsets (tick `g+0x173A4`, take flag, net flags) **moved** in 25c7 (take flag
`g+0x15CAA`, in session `g+0x15CA8`; the same as research/multiplayer_ownership_2026-12-13.md on the multiplayer
branch, which also has ApplyStickEditLogged `0x11704E0` and ValidateStickOp `0x514060`). `gamefn.h`'s probe logs them for 5c25's offsets only; treat its tick / flag values on 25c7 as unknown.
`dt_game.h` (ground height, camera, map grid) has no 25c7 row at all; that is a separate job.

## 3. The hook (bladehook.h)

- One function per site (`Hook<I>`), each with its own `*orig` from `HookCall` (the chain may differ per site).
- Hooked **lazily**, on the first frame with `blades follow curves = on`: the loader calls the last-hooked mod
  first, so hooking after CAEG (which hooks at load) puts this mod first in the chain.
- For a call: `g = ctx - 0x1A3C`; area = `(sticks - (g+0x1618)) / 0x20` (must divide, 0..7); cache must be
  `g+0x1710+area*0x60`; the step at ctx must read 0.02; the area's mode byte must be 1 (road); `g` must be the
  stick object the frame read the sticks from; the rebuild generation and stick count must equal those the
  surface was built from. Any miss: the call goes on to `*orig` unchanged (the game, or CAEG on 5c25).
- Otherwise the height (and gradient by central differences over 0.125 m, as the game takes it, only when asked)
  comes from `bank::HeightGrad`. The frame publishes the surfaces as a `shared_ptr` under an SRW lock; the hook
  reads it with a shared lock (hooks may run on the simulation thread).
- Coexistence with CAEG Smooth Grading (5c25 only): on a colour with a fitted curve this mod answers (straight
  grades along the alignment, its own heights); on every other colour CAEG's curve still applies.

## 4. The surface (bank.h)

The road's alignment from `align.h` (sticks as PIs, circular arcs PC to PT). A point takes the nearest part of
the centreline: station s, offset o to the left of travel.

- Height along: straight between sticks on tangents, even from the PC's height to the PT's along an arc (the same
  heights the numbered rings show), the end tangents' grades carried on past the end sticks.
- Cross-slope: `h = base(s) + q(s) * o`. On a curve `q = -turn * e` (outside high, e = bank % / 100). Before a PC
  and after a PT it runs in linearly over `bank runoff m`. Two run-offs on one tangent add (reverse curves pass
  through level), capped at e.
- Within 5 m of the road the surface is continuous (test: no step over 1 cm per 5 cm). Inside a curve, nearer
  its centre, the along-grade steepens by R / r (stations bunch up), as on any curved road.
- Differences from the game's surface on the same sticks: no 1 m kink rounding at stick corners (corners are
  arcs instead), and no blending between legs that come close (switchbacks): the nearest leg wins.

## 5. Confidence summary

| Claim | Confidence |
|---|---|
| 25c7 build id and the sampler / 6 sites / wrappers | high (read, patterns unique) |
| 5c25 sites (from earlier research and CAEG's constants) | high |
| 5c25 wrapper prologues equal 25c7's | high (checked on the 5c25 exe copy) |
| The readout at `machine+0x5E0` is what the servo holds to | medium-high (data strings, call graph) |
| Banked surface makes tilting blades tilt | medium (servo levels a cross grade per the strings; not traced) |
| Works on 25c7 today | **no**: the loader's frame event does not fire on 25c7 until the loader is updated |
