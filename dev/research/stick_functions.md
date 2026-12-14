# Dirt Town grade-stick functions (static RE, build 5c25db8fe242)

Static analysis of a copy of `DirtTown.exe` (0.2.0, build 5c25db8fe242, image base 0x140000000; all
addresses below are **RVAs**). Nothing ran and nothing was patched. Tools: capstone + pefile. The scripts and
full listings are in the scratch folder (`%TEMP%\claude\...\scratchpad\re\`). Copy anything you want to keep,
because that folder can be cleared.

Confidence: **high** means the disassembly was read and two independent paths agree (log strings, callers,
offsets). **medium** means the structure is clear but some details were inferred. **low** means a guess.

---

## 0. The object that owns the sticks ("g")

The 8 areas the mod finds on the stack are a member of a large game/session object, called **g** below. Every
stick function takes `g` in `rcx` and uses fixed offsets from it:

| offset from g | what | evidence |
|---|---|---|
| `+0x1610` | the 8 area blocks, 32 bytes each: `{u32 mode(1 road/0 pad; only the low byte is written), u32 next_id, Stick* begin, end, cap}` | `0x11056E0: lea rdi,[rcx+0x1610]` is passed to the validator, which uses `[area*32+8]` as `begin` |
| `+0x1710 + area*0x60` | **derived cache** per area: 4 `std::vector`s (see §2/§3) | `0x1105410` |
| `+0x1A10` | u32 **generation counter**, +1 on every cache rebuild | `0x11055A9: add dword [rbx+0x1A10],1` |
| `+0x1A14` | tick of the last rebuild | `0x11055B6` |
| `+0x1A18` | colour/area the stick tool currently has selected | `0x1105175` (plant op takes its area from here) |
| `+0x1A38` / `+0x1A39` | net "dirty" bit masks (bit = area): `+0x1A38` for plant/pull/mode/clear, `+0x1A39` for steps. Set only in a net session as host | `0x1105AF4`, `0x1105BA8` |
| `+0x1A3C` | **StickRules ctx**, passed as `rdx` to validate/apply. `+0x00` f32 height step (0.02 expected), `+0x14` (=g+0x1A50) f32 plant reach from the player, `+0x18` (=g+0x1A54) f32 pick radius (likely), `+0x1C` (=g+0x1A58) f32 **minimum spacing** between any two sticks (all colours), `+0x20` (=g+0x1A5C) f32 pad **crease blend width** | validator, `0x1105140`, `0x4C4C40` |
| `+0x1AE4 / +0x1AE8` | stick in "height mode": area (-1 = none) / id | `0x1106820`, `0x1106A70` |
| `+0x1AEC` | last steps value sent while a net client | `0x11068E1` |
| `+0x15B59`, `+0x16290`, `+0x16308`, `+0x1A1C` | net-session flags (host / client / session) | `0x1105C4E..0x1105CA8` |
| `+0x1630A` | **playing a take** (replay). Every edit is refused with a log line | `0x1105C41` |
| `+0x173A4` | i32 current tick (every stick log line prints it) | |
| `+0x16D00..0x16D5C` | grade-grid line mesh cache and its key (§5) | `0x110A8C0` |

**`g = areas - 0x1610`.** The mod's `g_areas` is `g + 0x1610`.

The constant ctx values were not found statically. They are not literal immediates, so they are probably copied
from data. **Read them at runtime** (test T0).

Area limits (from the save validator at `0x454ED8`, which uses `0x4CADB0`, and from apply): at most **256** sticks
per area, `|x|,|z|,|mark| <= 100000 m`, `|steps| <= 100000`. Ids must be non-zero, unique and `< next_id`.
**A save area that breaks any of these is dropped whole on load.** Keep pokes inside these limits.

---

## 1. Adding and removing sticks (GOAL 1). Confidence: high

All edits go through one 28-byte operation record, **StickOp** (the net client queue copies exactly 0x1C bytes;
see `0x1105F07`):

```
+0x00 u8  area      0..7 (Red..Cyan)
+0x01 u8  kind      0 plant, 1 pull (remove one), 2 steps, 3 road/pad mode, 4 remove_area (clear colour)
+0x02 u16 0
+0x04 u32 id        pull / steps: the stick's id (record +0x14)
+0x08 u8  road      kind 3: 1 = road, 0 = pad. The game's own tools put 1 here for every kind
+0x09..0x0B 0
+0x0C i32 steps     kind 2: the NEW absolute steps value (the tool clamps it to +-100000)
+0x10 f32 x         kind 0
+0x14 f32 z         kind 0
+0x18 f32 y         kind 0: becomes both mark and base (steps = 0). The game's tool passes the ground height snapped to the step
```

The game names the kinds in `0x11056E0`'s log: `plant`, `pull`, `steps`, `road`/`pad`, `remove_area`.

### Call chain

| RVA | proto (MS x64) | does |
|---|---|---|
| **`0x1105C20`** | `bool RequestStickEdit(G* g, const StickOp* op)` | **The public entry point** used by every player action. A take is playing: log "edit refused: playing a take", return 0. Net client: the op is checked against `areas + pending queue` (`g+0x1A20..0x1A30`), queued for the host, logged "tick %d sticks area %d %s asked of the host". Otherwise: tail-jump to `0x11056E0`. |
| `0x11056E0` | `bool ApplyStickEditLogged(G* g, const StickOp* op)` | Validate (`0x4CA460`), refusal logged "tick %d sticks area %d edit refused: %s, %s". Then apply (`0x4CA7B0`), **rebuild the area cache (`0x1105410`)**, set the net dirty bits (host), and log one of: "tick %d stick %u planted at (%.2f, %.2f), mark %.3f m, area %d", "... pulled at ...", "... at (...), mark %.3f m, %+d steps, area %d", "tick %d sticks read as %s, area %d", "tick %d %d stick(s) cleared, area %d". Shows the UI notice "{0} sticks removed" when an area with more than 1 stick becomes empty. Kind 3 with an unchanged mode returns 1 without doing anything. |
| `0x4CA460` | `const char* ValidateStickOp(Area* areas, const Rules* ctx, const StickOp* op)` | Returns NULL if OK, else one of: "no such area", "no such edit", "that stick is gone", "too close to another stick", "the area has no sticks", "off the map" (abs(x/z/y) > 100000), "too many steps", "the area is full" (≥256, or next_id == -1). The spacing check runs `hypot` against **every stick of all 8 areas**, compared with `ctx+0x1C`. |
| `0x4CA7B0` | `bool ApplyStickOp(Area* areas, const Rules* ctx, const StickOp* op)` | Re-validates, then mutates the vector (details below). **Does not rebuild the cache.** |
| `0x4CA410` | `int FindStickIndex(Area* a, u32 id)` | Linear search on record `+0x14`, returns -1 if not found. |
| `0x1105410` | `void RebuildAreaCache(G* g, int area)` | `BuildAreaGeometry(&tmp, &areas[a].begin, mode_byte)` (`0x4C7390`), move-assigns the 4 vectors into `g+0x1710+a*0x60` (frees the old ones with the game's `operator delete`), `g+0x1A10++`, `g+0x1A14 = tick`. |

What apply does to the vector (`0x4CA7B0`):

```
plant (0x4CA990): rec = {x, z, mark=y, base=y, steps=0, id=next_id}; next_id++; push_back (libstdc++ growth x2)
    4CA9AC: lea eax,[r9+1]                 ; next_id+1
    4CA9B7: mov [rsi+4],eax                ; area.next_id = next_id+1
    4CA9C7: mov dword [rdi+0x10],0         ; steps = 0
    4CA9D2: vmovups [rdi-0x18],xmm0        ; x, z, y, y
    4CA9D7: mov [rdi-4],r9d                ; id = old next_id
pull  (0x4CA8D0): memmove the tail down by one record; end -= 24         (keeps order, so ids keep their places)
steps (0x4CA958): rec.steps = op.steps; rec.mark = rec.base + steps * ctx[0]
    4CA970: vcvtsi2ss xmm2,xmm2,edx
    4CA97A: vfmadd132ss xmm2,xmm3,[r10]    ; base + steps*step
mode  (0x4CA940): byte areas[a].mode = op.road
clear (0x4CA930): end = begin  (next_id is NOT reset; capacity is kept)
```

### Player-side wrappers (for reference, and to copy how ops are built)

| RVA | what |
|---|---|
| `0x1106C80` | stick tool "use" (click). If a stick is in height mode, call `0x1106A70` (leave height mode). Otherwise `0x1105140` builds a plant op, `0x11061D0` pre-checks it (returns the message for the HUD), then `0x1105C20`. |
| `0x1105140` | builds the plant op: area = `g+0x1A18`, x/z = aim point (doubles at `g+0xA80/0xA90`), reach check `hypot <= g+0x1A50`, y = `SnapToStep(GroundHeight(g,x,z) /*0xC55680*/, step)` (`0x4CA770`). |
| `0x1106720` | `PullStick(g, u64 area \| id<<32)` → op kind 1. On success clears the height-mode selection (`g+0x1AD4..0x1AEC = -1`). |
| `0x1106820` | `AdjustSelectedSteps(g, int delta)`: kind 2 with `steps = clamp(rec.steps + delta, -100000, 100000)` for the stick in height mode. Each scroll notch is one full op, which means a full cache rebuild. |
| `0x1106920` | toggle road/pad on the selected stick's area (kind 3, `road = !mode`). |
| `0x8ABBDC` (in `0x899EF0`, the Esc/UI frame) | "remove_sticks" menu item: `{area, kind 4, road 1}` → `0x1105C20`. |
| `0xEE8C7D` (in `0xEE84C0`) | replays scripted `[[stick_edit]]` rows of a take/mission at their tick → `0x1105C20`. |
| `0x1106A70` | leave height mode: logs "tick %d stick %u leaves height mode at ...", sets `g+0x1AE4` (area,id) to -1, and shows the hint "Place another stick to set a slope" if the area has one stick. |
| `0x1106450` | net: replace an area from the host's copy ("tick %d sticks area %d from the host: ..."), then `0x1105410`. |
| `0x1028E10` (at `0x102B2E6`) | save load: `0x1105410` for each area after reading the sticks. |

### Risk of calling these from the mod (frame hook on the game thread)

- **`0x1105C20(g, &op)` (recommended):** low risk. It is the same call the stick tool makes every click, and it
  handles takes, net client and host, logging, validation and the cache rebuild. The only side effects are a log
  line, possibly a HUD notice, net dirty bits when hosting, and in a client session the op goes to the host
  (desirable). It returns `al` = 1 when applied or queued. Pass the op in a zeroed 28-byte struct.
  It must run on the game thread, between game updates (the frame event qualifies if it is the thread whose
  stack holds the areas, as the mod already checks).
- **`0x1105410(g, area)` (rebuild only):** low–medium risk. It only reallocates the area's cache vectors with the
  game's own allocator and bumps the generation. Use it after poking x/z directly (§5).
- `0x4CA7B0` / `0x4CA460` alone: avoid. No rebuild, no log, no net sync.
- Not covered by any op: **moving** a stick. "pull + plant" gives it a new id, appends it at the end of the
  vector (pad numbering changes), sets base = mark (steps 0), and is refused if it lands within `ctx+0x1C` of
  any stick. Pull first, then plant. For moves, poking x/z and then calling `0x1105410` is simpler and keeps
  the id, base and steps.

---

## 2. How road sticks are linked (GOAL 2). Confidence: high

Neither vector order nor nearest-neighbour. `BuildAreaGeometry` (`0x4C7390`, builds the cache) does this:

1. `perm` = stick indices sorted lexicographically by **(x, then z)** (introsort `0x4C4630` + insertion sort).
   The sticks are copied in that order.
2. **Road:** `order = FarthestInsertionPath(sorted)` (`0x4C3D80`), mapped back through `perm` to indices in the
   area's vector, and stored in **cache +0x48 (`vector<int>`)**.

`0x4C3D80`, the farthest-insertion open path:

```
a) start = the two sticks farthest apart (max hypot over all pairs)   -> path [i, j]   (i < j in sorted order)
b) repeat n-2 times:
     p = the unvisited stick whose distance to its NEAREST path stick is LARGEST      (farthest insertion)
     cost(prepend)      = d(p, path[0])
     cost(between k-1,k)= d(p,a) + d(p,b) - d(a,b)      for every leg
     cost(append)       = d(p, path[last])
     insert p where the cost is smallest (ties: the earliest position, prepend first)
c) if path[0].x > path[last].x: reverse the path      (roads always run from smaller x to larger x)
```

Excerpt:

```
4C3E50..4C3E74: hypot(dx,dz); vmaxsd; cmova ebp,r13d; cmova r14d,edi      ; farthest pair
4C3FE0..4C4005: hypot; vminsd xmm7                                         ; nearest path stick
4C4020: vcomisd xmm7,xmm11 / vmaxsd / cmova r9d,r14d                       ; keep the farthest one
4C40D0..4C4135: d(a,p)+d(p,b)-d(a,b); vminsd xmm15; cmova rbp,r15          ; cheapest leg
4C414C..4C4176: d(p,last) compared with the best -> append                ; end case
4C4214..4C4225: path[0].x > path[last].x -> reverse
```

So for a road, **the game decides the stick order from geometry**. The order sticks were placed in, and their
ids, do not matter, apart from tie-breaks. A stick placed off to the side gets inserted wherever it adds the least
length, which can produce surprising chains for zig-zags or loops. A U-shaped road is fine. A closed loop cannot
be made: it is always an open path between the two farthest sticks.

Height along a road (`DesignHeightAt` `0x4C4C40`, road branch `0x4C61D3`):
- 1 stick: that stick's mark everywhere.
- 2 sticks (one leg): its own branch at `0x4C6D97`, linear along the projection onto the leg (confidence
  medium; how it behaves past the end sticks was not traced).
- 3 or more: every leg is projected, and the heights of nearby legs are blended with smoothstep weights
  (`3t²-2t³`, constants 2.0/3.0/1.0 at `0x1C1F738..0x1C1F740`). Corners are rounded slightly by blending,
  not by moving sticks (confidence medium, see the 32-byte candidate list at `0x4C6554..0x4C69A0`). A point
  exactly on a stick (within 1e-4 m) returns that stick's mark (`0x4C4D0D`).

**Mod impact:** `stakeout.h` chains road stakes in file/vector order and the overlay draws legs in that order.
To match the game, order road sticks with the farthest-insertion algorithm above, or simply **read the game's
order from cache +0x48** (`int` indices into the area vector) when live.

---

## 3. Pad triangulation (GOAL 3). Confidence: high (algorithm); medium (extrapolation outside)

Same `0x4C7390`, pad branch (`mode == 0`):

1. Fewer than 3 sticks, or all collinear (`|cross| < 0.001·d²` against the diameter pair), gives no triangles.
   The pad then falls back to the road order (cache +0x48) and is evaluated like a road.
2. **Bowyer–Watson Delaunay** in double precision: points centred on the bbox, a **super-triangle 10000× the bbox**
   (constant 10000.0 at `0x1C1F7E8`; a bbox under 1 m is treated as 1 m), 40-byte triangle records
   `{int a,b,c; pad; double cx, cz, r²}`, duplicate points within 1e-6 skipped. Triangles touching the
   super-triangle are dropped (`0x4C85BF`: kept only if all 3 indices `< n`).
3. **Hull gap fill** (`0x4C8619..0x4C8819`): walks boundary edges (`next[a]=b`). Wherever the boundary turns
   concave (`cross < -1e-6·|va|·|ab|`) it adds the triangle `(v, b, a)` and repeats. The result covers the
   full **convex hull**.
4. **Sliver peeling** (`0x4C8930..0x4C8D92`): repeatedly removes the triangle that has exactly one boundary edge,
   whose opposite vertex is not on the boundary, and whose two base angles are both **< 5°**
   (`tan 5° = 0.0874887` at `0x1C1F828`), taking the flattest one first. This trims long thin hull triangles.
5. Outputs: **cache +0x00** `vector<int[3]>` triangles (indices into the area vector), **+0x18** `vector<int[3]>`
   neighbour triangle per edge (-1 = boundary; `0x4C3B20`), **+0x30** `vector<{int tri,int edge}>` the
   boundary loop. If the boundary is not one closed loop, all outputs are cleared (`0x4C9843`). **+0x48** is
   left empty on success. That is how `0x4C4C40` tells a triangulated pad from a road.

Height inside a pad (`0x4C4C40` → `0x4C539D`): find the triangle with the largest minimum barycentric
coordinate (tolerance -1e-6) and take its **planar** height (`0x4C39C0`). Within `w = ctx+0x20` of an
interior edge, blend toward the neighbour triangle's plane:
`h += 0.5·(h_nb − h_tri)·(1 − smoothstep(d/w))`. This is a soft crease, not a sharp fold.
Outside the hull it uses the boundary loop: nearest boundary edges, weighted (`0x4C4F15..0x4C61BE`). Pads are
therefore *extrapolated*, not clipped. The query only returns false for an empty area. The grid simply draws
nothing there (confidence medium).

**Mod impact:** the stakeout's "fan from the first corner" is wrong for anything but a convex quad whose first
corner happens to give Delaunay's diagonal. To match: Delaunay of all the pad's sticks, the convex hull filled,
5° slivers peeled. Simplest: **read cache +0x00 (triangles) live**. Interior sticks are allowed: they become
triangulation vertices, so a pad is a TIN, not a polygon.

---

## 4. Road width / cross-section (GOAL 4). Confidence: medium

- The design-surface query (`0x4C4C40`) has **no lateral limit and no cross-slope**. A road's height depends
  only on the position along the chain, so it is level across, with no crown, ditch or side slopes. It answers
  for any (x,z), however far off the road.
- The road "width" you see belongs to the **grade-grid renderer**, not the surface: `0x110A8C0` builds the line
  mesh with `0x4CB530(out, &sticks, &cache, spacing=max(0.25, g+0x11A08), g+0x11A0C, g+0x11A10)`. The last two
  floats are almost certainly the rib half-width and rib spacing (they key the mesh cache, `0x110AA45..0x110AAAF`).
  They are runtime values with no literal in code, so **read them in game** (T0). Other constants in
  `0x4CB530`: 0.25 (minimum spacing), 0.005, 1e-4, 0.001 (epsilons).
- The grade hold (machine) uses the same query at the cutting edge, so it is also level across.
- Pads have no side slopes either (extrapolated surface, §3).
- `ctx+0x20` (`g+0x1A5C`) is the smoothing width shared by the pad crease and road corner blends, and it is part
  of the grid cache key.

Cross-check: the installed **CAEG Smooth Grading** mod hooks exactly the 6 `call 0x4CA250` sites
(`0xC687F1, 0xC689C9, 0xC68E47, 0xC68F0C, 0xC68FB6, 0xC691DE`, the area-height wrappers used by the grid and
the grade hold). That independently confirms `0x4CA250`/`0x4C4C40` is the one design-surface query.

| RVA | proto |
|---|---|
| `0xC68790` | `bool DesignHeightForArea(G* g, int area, float x /*xmm2*/, float z /*xmm3*/, float* out /*[rsp+0x28]*/, float* dhdx, float* dhdz)` (the last two may be NULL) |
| `0x4CA250` | `bool DesignHeightGrad(const vector<Stick>*, const AreaCache*, const Rules*, float x, float z, float* h, float* gx, float* gz)` (central differences, h = 0.125 m, ×4.0) |
| `0x4C4C40` | `bool DesignHeightAt(const vector<Stick>*, const AreaCache*, const Rules*, float x /*xmm3*/, float z /*stack*/, float* out)` |

**Mod use:** for an exact cut/fill that matches the game, call `0xC68790(g, area, x, z, &h, 0, 0)` instead of
re-implementing it. It is read-only, cheap, and safe on the game thread.

---

## 5. Dirty / rebuild flag (GOAL 5). Confidence: high (cache), medium (grid details)

There are three layers:

1. **Stick records** (`areas[a].begin`): read live by everything.
2. **Area cache** `g+0x1710+a*0x60` (triangles, neighbours, boundary loop, road order). These are **indices
   only**. They are rebuilt **only** by `0x1105410`: after every game edit op, on save load, and on a host area
   sync. There is no per-frame rebuild and no dirty flag. The generation counter `g+0x1A10` is the change signal.
3. **Grade-grid line mesh** `g+0x16D00..` (`0x110A8C0`): rebuilt only when `g+0x1A10`, `g+0x1A5C`, the
   spacing/rib settings or the shown area change. The vertex **x/z positions are cached**, while vertex
   **heights are re-evaluated from the live sticks** through `0xC68790` (`0x110B817/885/A24`).

What this means for the mod's direct pokes:
- **mark/steps pokes**: show at once (verified in game). The heights are read live, and triangle/road topology
  doesn't depend on height. Nothing else is needed, except that **net clients/host won't see them**
  (no dirty bit). Use op kind 2 through `0x1105C20` for multiplayer-safe height edits.
- **x/z pokes** (Num4 move-to-player, Num6 snap-to-curve): the height query uses the new x/z with the **old
  topology**. The road order and pad triangles stay as before, which may become wrong after a big move (a
  stick crossing another, a pad going non-Delaunay, the hull changing). The **grid lines stay at their old
  positions** until something bumps the generation. Fix: call **`0x1105410(g, area)`** after a move. Smooth
  Grading's README ("If the grid ever looks half old after a change, tap F7 twice") shows the same cached-mesh
  behaviour.
- The save writer was not traced. The loader reads the same 24-byte records, so poked values are very likely
  saved as they are. Mind the limits in §0, otherwise the area is dropped on load.

---

## 6. SAFE in-game test plan (for tomorrow)

Back up the save first (`backups\`). Use a scratch colour (say Cyan = area 7) on a test site. Do everything in
the frame event, after `LiveSticks` has found `g_areas`. Let `g = g_areas - 0x1610`. Before calling anything,
**verify the byte patterns in §7 at the RVAs** (the way `dt_game.h` checks ground height) and refuse on a mismatch.

- **T0, read only.** Log once: tick `*(i32*)(g+0x173A4)` (must rise frame to frame), generation `g+0x1A10`,
  `g+0x1A14`, the ctx floats `g+0x1A3C..0x1A5C` (expect `[0]=0.02`), `g+0x1A18`, `g+0x1AE4/8`, `g+0x11A08/0C/10`,
  and the flags `g+0x1630A`, `g+0x16308`. Expected: the tick increments and the step is 0.02. If not, g is wrong.
  Stop.
- **T1, read the cache.** For each area log the 4 vector sizes at `g+0x1710+a*0x60 + {0,0x18,0x30,0x48}`
  (begin/end pairs). Road: `+0x48` count = stick count and `+0x00` empty. Pad (≥3, not collinear): `+0x00` has
  triangles and `+0x48` is empty. Draw the cached pad triangles and road order in the overlay and compare with
  the game's ghost lines.
- **T2, design height.** Every 0.5 s call `0xC68790(g, a, x, z, &h, nullptr, nullptr)` at the player's position
  for the shown colour, and compare with the mod's own cut/fill. Prediction: they agree on roads in a straight
  line, and differ for pads with ≥4 corners (fan vs Delaunay) and near road corners (blend).
- **T3, steps via the game.** On a Cyan stick: `StickOp op{}; op.area=7; op.kind=2; op.id=<id>; op.road=1;
  op.steps=cur+5; bool ok=((bool(*)(void*,const void*))(base+0x1105C20))(g,&op);`
  Expected: `ok=1`, the game log shows "tick N stick ID at (...), mark M m, +5 steps, area 7", mark is
  base+0.10, and generation +1. Undo with `steps=cur`.
- **T4, rebuild after a move.** Poke a Cyan pad stick's x by +2 m. The grid lines stay put while the heights
  shift. Then call `((void(*)(void*,int))(base+0x1105410))(g,7)`. The grid redraws at the new place and
  generation +1.
- **T5, plant + pull.** `op{area=7, kind=0, road=1, x=px+3, z=pz, y=ground snapped to 0.02}` → log
  "planted", a new record with id = old next_id, and next_id+1. Then `op{area=7, kind=1, id=that id, road=1}`
  → log "pulled". Try planting 0.1 m from another stick: expect a refusal logged "too close to another stick".
- **T6, mode.** `op{area=7, kind=3, road=0}` then `road=1`: log "sticks read as pad/road", ghost switches.
- **T7, clear.** Only on the scratch colour: `op{area=7, kind=4, road=1}` → "N stick(s) cleared" plus the
  HUD notice. next_id is unchanged.
- **T8, road order.** Plant 5 Cyan road sticks in a zig-zag placement order (1 west, 2 east, 3 middle,
  4 north-middle, 5 far west). Predict the chain with §2 and check the ghost and cache +0x48 match the
  prediction, not the placement order.

Watch for these: the game log refusal lines, the HUD message, the generation counter, and that the frame
hook really is on the game thread (the areas are on its stack). In a net session, T3/T5 as a client log
"asked of the host" and apply when the host confirms.

---

## 7. Byte patterns (all verified unique in .text of 5c25)

`??` = wildcard (rel32 / RIP displacement). The offset shows where the pattern sits inside the function.

| function | RVA | pattern | hit |
|---|---|---|---|
| RequestStickEdit | `0x1105C20` | `0F B6 3A 48 89 CB 48 89 D6 80 B9 0A 63 01 00 00 0F 85 ?? ?? ?? ?? 80 B9 08 63 01 00 00 0F 85` | `0x1105C38` (fn+0x18) |
| ApplyStickEditLogged | `0x11056E0` | `48 8D A9 3C 1A 00 00 48 8D B9 10 16 00 00 49 89 D0 48 89 F9 48 89 EA E8` | `0x110572A` (fn+0x4A) |
| RebuildAreaCache | `0x1105410` | `83 83 10 1A 00 00 01 8B 83 A4 73 01 00 89 83 14 1A 00 00` | `0x11055A9` (fn+0x199) |
| RebuildAreaCache prologue | `0x1105410` | `56 53 48 81 EC 88 00 00 00 48 63 F2 48 89 CB 48 8D 4C 24 20` | fn+0 |
| ValidateStickOp | `0x4CA460` | `3C 07 77 ?? 45 0F B6 50 01 48 8D 15 ?? ?? ?? ?? 41 80 FA 04` | `0x4CA492` (fn+0x32) |
| ApplyStickOp (steps) | `0x4CA7B0` | `C5 EA 2A D2 C5 FA 10 5C C8 0C C4 C2 61 99 12 89 54 C8 10 C5 FA 11 54 C8 08` | `0x4CA970` |
| ApplyStickOp (plant) | `0x4CA7B0` | `41 8D 41 01 C4 C3 79 21 40 14 10 89 46 04` | `0x4CA9AC` |
| FindStickIndex | `0x4CA410` | `48 89 C8 48 8B 49 08 4C 8B 40 10 49 29 C8 74 ??` | fn+0 |
| AdjustSelectedSteps | `0x1106820` | `57 56 53 48 83 EC 40 8B 81 E4 1A 00 00 48 89 CB 89 D7` | fn+0 |
| ToggleAreaMode | `0x1106920` | `56 53 48 83 EC 48 8B 81 E4 1A 00 00 48 89 CB 83 F8 07` | fn+0 |
| PullStick | `0x1106720` | `41 56 57 56 53 48 83 EC 58 48 89 D7 48 89 CB 48 89 D6` | fn+0 |
| DesignHeightForArea | `0xC68790` | `48 83 EC 48 31 C0 83 FA 07 77 ?? 89 D2 C5 FA 11 5C 24 20 4C 8D 81 3C 1A 00 00` | fn+0 |
| DesignHeightGrad | `0x4CA250` | `55 57 56 53 48 83 EC 68 C5 F8 11 74 24 50 48 8B 84 24 B8 00 00 00` | fn+0 |
| FarthestInsertionPath | `0x4C3D80` | `48 8B 1A 4C 8B 62 08 49 29 DC 48 89 8C 24 60 01 00 00 49 83 FC 18` | `0x4C3DEA` (fn+0x6A) |
| GradeGrid gen check | `0x110A8C0` | `8B 83 10 1A 00 00 39 83 48 6D 01 00` | `0x110AA69` |

String anchors (more robust across builds: find the string, its `lea` xref, then the function containing it):
"tick %d stick %u planted at (%.2f, %.2f), mark %.3f m, area %d" (`0x11056E0`), "tick %d sticks area %d %s asked
of the host" (`0x1105C20`), "that stick is gone" / "too close to another stick" (`0x4CA460`), "tick %d sticks
area %d from the host: %zu stick(s), %s" (`0x1106450`, calls RebuildAreaCache), "Place another stick to set a
slope" (`0x1106A70`), "remove_sticks" (Esc menu, `0x8ABBDC` call site).

Struct offsets to re-check on a new build: areas `g+0x1610`, cache `g+0x1710` stride 0x60, generation `g+0x1A10`,
ctx `g+0x1A3C`, selection `g+0x1AE4`, tick `g+0x173A4`, take flag `g+0x1630A`. All of them appear as
displacements inside the patterns above.
