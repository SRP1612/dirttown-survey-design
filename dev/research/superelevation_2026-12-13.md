# Superelevation (banked curves) for Survey and Design

Researched 2026-12-13. Desk research plus a review of `mod/src/bank.h`, `align.h` and the stick research
(`stick_functions.md`, `design_surface.md`, `blade_follow_2026-12-13.md`). Nothing in `mod/` was changed.

Where this stands now: `bank.h` puts one global e (`bank percent`) on every curve. It runs in linearly over
`bank runoff m` of tangent before the PC and out over the same length after the PT, all of it on the tangent, and it
revolves about the centreline. Reverse-curve run-offs are added together and capped at e. Each `align::Bend` has its
own R (default 15 m), so per-curve e is a small step.

---

## 1. Practice (AASHTO Green Book style), and what carries over to a game

### 1.1 The basic relation
Point-mass equation (metric): `e + f = V² / (127 R)`, with V in km/h, R in m, and e and f as fractions.
So `R_min = V² / (127 (e_max + f_max))`.

- **e_max** is a policy choice. AASHTO tabulates 4, 6, 8, 10 and 12 %:
  - 4-6 %: urban streets.
  - 8 %: the common rural value, and areas with snow and ice.
  - 10 %: rural roads without snow.
  - 12 %: gravel and low-volume roads only.
  For a game with no ice, **8 % is the sensible default**. Allow up to 12 %, as gravel haul roads do.
- **f_max** (side friction demand for comfort, not tyre grip), high-speed metric values:

| V km/h | 20 | 30 | 40 | 50 | 60 | 70 | 80 |
|---|---|---|---|---|---|---|---|
| f_max | 0.18 | 0.17 | 0.17 | 0.16 | 0.15 | 0.14 | 0.14 |
| R_min at e_max 8 %, m (computed) | 12 | 28 | 50 | 82 | 123 | 175 | 229 |

  The f_max values are the Green Book metric Exhibit 3-x values as I remember them. Check them against your copy;
  the formula itself is confirmed by the U. Idaho source.
- **Distributing e for R > R_min.** AASHTO Method 5 adds e along a curve (a parabola in 1/R), so that a flatter
  curve gets less than the "f first, then e" amount. Method 2 (f first, e only once f is used up) is the AASHTO
  choice for low-speed urban streets (Iowa DOT: Method 2 at ≤ 45 mph, Method 5 above).
  A good closed-form fit to the Method 5 tables, which is what the mod should use, is:
  `e = e_max · (2x − x²)`, with `x = R_min / R`.
  This gives e = e_max at R_min and falls toward 0 for large R. Round up to 0.5 %.
  Optionally set a floor of 2 % on any curve that you bank at all, matching normal crown practice.

### 1.2 Normal crown, runout and runoff
- **Normal cross-slope.** A real road has a 2 % crown (NC). The game's road has **no crown and no width**: it is
  level across. So **NC = 0 %** here.
  - The Civil 3D stages "remove adverse crown", "level crown" and "reverse crown" all collapse into one point,
    where the road starts tilting.
  - **Tangent runout (NC → 0 %) has length 0.** It does not apply. Say so in the UI instead of showing 0 m rows.
- **Superelevation runoff (0 → e).** Its length comes from the **maximum relative gradient Δ**: the slope of the
  edge-of-travelled-way profile relative to the profile of the axis of rotation.
  `L_r = w · n · e · b / Δ`, where:
  - w · n is the width rotated: distance from the pivot to the edge.
  - b is the multilane adjustment factor: 1.0 for one lane, 0.75 for two lanes rotated.

| V km/h | 20 | 30 | 40 | 50 | 60 | 70 | 80 |
|---|---|---|---|---|---|---|---|
| Δ % (metric Green Book) | 0.80 | 0.75 | 0.70 | 0.65 | 0.60 | 0.55 | 0.50 |

  The US-customary table is confirmed by TxDOT/Iowa: 20 mph 0.80 % … ≥ 50 mph 0.50 %. The metric column is from
  memory and has the same shape.
- **Pivot.** On a two-lane road the usual pivot is the centreline, so the distance to the edge is W/2. Pivoting
  about the inside edge doubles that distance, so **runoff = W · e / Δ**, and it also lifts the centreline. Keep
  the centreline pivot: the game's road profile **is** the centreline, so the sticks keep their meaning.
- **Where the runoff sits.**
  - AASHTO: **60-80 % on the tangent** and the rest on the curve. 2/3 is the textbook value. Iowa DOT uses 70 %,
    so e at the PC is 0.7 e, and accepts 50-80 % with a detail sheet.
  - `bank.h` puts **100 % on the tangent**. That gives full e at the PC, which over-banks the approach.
  - Recommended: a `tangent share` p = 0.67. Ramp from (PC − p·L_r) to (PC + (1−p)·L_r), and mirror it at the PT.
  - If the arc is shorter than 2(1−p)·L_r, full e is never reached. Cap the ramp at the arc midpoint.
- **Minimum runoff length (my rule for the game, not AASHTO's).** Use at least about 2 s of travel, or 10 m,
  whichever is greater. That keeps a 6 m road with a small e from flipping inside a few metres.
- **Spirals.** With a spiral (clothoid), the whole runoff is placed on the spiral, TS→SC, with L_s ≈ L_r. Tangent
  runout goes before the TS. `align.h` has no spirals, so the "p on tangent" rule is how practice handles that
  case. Spirals are a possible later feature, not something needed for this.
- **Reverse curves.**
  - Needed: a tangent at least the sum of the two tangent shares, `p·L_r1 + p·L_r2`. Then the road passes through
    level, at 0 %, between them.
  - If the tangent is shorter, rotate continuously from +e1 to −e2 across it. The level point sits where the
    proportions put it, with relative gradient ≤ Δ.
  - `bank.h`'s "sum, capped at e" is close to this for equal e. With per-curve e, cap at max(|e1|, |e2|) and keep
    the sum's sign.
  - **Broken-back** (same-direction curves with a short tangent): keep the road banked across the tangent, at
    min(e1, e2). Do not dip to 0. Summing the two run-offs of the same sign and capping does this naturally.

### 1.3 How Civil 3D presents it
- **Superelevation wizard / curve manager.** Set the design standard (for example AASHTO 2011 metric, e_max 8 %),
  the design speed, the attainment method, the pivot and the % of runoff on the tangent. It then computes the
  critical stations per curve.
- **Critical stations.** Begin / End Normal Crown, Level Crown, Reverse Crown, Begin / End Full Super, plus the
  shoulder stations. Overlaps between curves are flagged in an Overlap column. BC/EC (PC/PT) are shown for
  reference.
- **Tabular editor (Panorama).** One row per critical station, with the cross-slope of each lane and shoulder
  (left outside, left inside, right inside, right outside). Edits update the corridor live.
- **Superelevation view.** A graph of each edge's cross-slope % against station (one coloured line per lane or
  shoulder), with grips to drag the critical stations. A level road shows all lines at 0. A curve shows the lines
  fanning out to ±e and back in. It is the same data as the tabular editor.
- For this mod, **one line, "cross-slope % of the left edge, + = left high", against station, with ticks at the
  critical stations**, is the whole superelevation view. With NC = 0 the right edge is its mirror image.

### 1.4 Default table for the mod (e_max 8 %, centreline pivot, NC 0 %, p = 0.67)
Each cell is **e % / L_r for a 6 m road / L_r for an 8 m road** (m), with e from the Method 5 fit and rounded up to 0.5 %.
"--" means the radius is below R_min for that speed: post a lower speed, or allow e_max 10-12 %.
`L_r = (W/2)·e/Δ`. Put 2/3 of it on the tangent.

| R m \ V km/h | 20 | 30 | 40 | 50 | 60 |
|---|---|---|---|---|---|
| 10 | -- (8.0 at 15 km/h) | -- | -- | -- | -- |
| 15 (mod default R) | 7.5 / 28 / 38 | -- | -- | -- | -- |
| 20 | 7.0 / 26 / 35 | -- | -- | -- | -- |
| 30 | 5.0 / 19 / 25 | 8.0 / 32 / 43 | -- | -- | -- |
| 50 | 3.5 / 13 / 18 | 6.5 / 26 / 35 | -- | -- | -- |
| 75 | 2.5 / 9 / 12 | 5.0 / 20 / 27 | 7.0 / 30 / 40 | -- | -- |
| 100 | 2.0 / 8 / 10 | 4.0 / 16 / 21 | 6.0 / 26 / 34 | 7.5 / 35 / 46 | -- |
| 150 | 1.0 (or 2 floor) / 4 / 5 | 2.5 / 10 / 13 | 4.5 / 19 / 26 | 6.5 / 30 / 40 | 7.5 / 37 / 50 |
| 200 | 1.0 / 4 / 5 | 2.0 / 8 / 11 | 3.5 / 15 / 20 | 5.0 / 23 / 31 | 7.0 / 35 / 47 |

Apply the 10 m / 2 s minimum on top of these runoff lengths. Compute the values; do not hard-code the table:

```
Rmin = V*V / (127*(emax + fmax(V)));  if R < Rmin -> e = emax, warn "R < Rmin for V"
x = Rmin/R; e = ceil05(emax*(2x - x*x)); Lr = max(10, V/3.6*2, (W/2)*e/delta(V))
```

**Game scale.**
- The game's road ghost is drawn about 6 m wide (`look.toml string_half = 3.0`, ribs every 2 m), and its curves are
  tight (align default R = 15 m). That fits 20-30 km/h haul roads.
- Width matters only through W/2 in L_r. A 4 m one-lane track needs 2/3 of the 6 m runoff, and an 8 m road needs 4/3.
- The relative-gradient comfort limit (Δ) is about looks and the driver. With a 6 m road at 20 km/h, 8 % needs 30 m,
  which is longer than many in-game curves. In practice, let the player shorten L_r to the curve's own length and
  show a warning ("edge gradient 1.6 % > 0.80 %") instead of refusing.
- The cross-fall itself is small at this scale. 8 % on a 6 m road is **±0.24 m** at the edges, only 12 game height
  steps (0.02 m), so the visuals must exaggerate it or label it in cm (section 2).

---

## 2. Visualising bank (ranked, for an ImGui background draw list)

Everything below is lines, text and convex filled polygons. They are projected with the game camera, as the
existing overlays do. Clip each segment at the near plane, and thin the station spacing with distance (for example
every 2 m near, 10 m far).

| # | Visual | Why | Draw-list recipe |
|---|---|---|---|
| 1 | **Banked ribbon in 3D**: left and right edge lines at design height for width W, plus translucent quads between them | Shows true geometry. Twisting through the runoff is obvious. Edges also show where to cut. | Every Δs: L = c + n·W/2, y = base + q·(W/2); R = c − n·W/2, y = base − q·(W/2). `AddLine` the edges (2 px). `AddConvexPolyFilled` each quad (L_i, L_i+1, R_i+1, R_i) at alpha about 0.25, coloured by q (row 3). |
| 2 | **Cross-section "T" bars** at critical stations (start of runoff, PC, full super, PT, end of runoff) and every 10 m on the curve | Reads like a section sheet, and the tilt is unambiguous. | A line L→R at design height, a short vertical post at the centreline down to the ground, and text `6.0% ▲L` at the high end. Exaggerate the tilt visually ×3 (toggle) and say so in the label. |
| 3 | **Colour by e** on the ribbon and the map | You can see the whole road's bank at a glance. | Diverging colours: 0 grey, left-high blue, right-high orange, saturation = abs(q)/e_max. On the map, fill the ribbon polygon and give a legend "e %". |
| 4 | **Slip readout** at the player's or blade's station | Gives the numbers when grading. | `STA 0+142.3  e 6.0% L high (full super)`, `edges L +18 cm / R −18 cm vs CL`, `CL design 104.32`, `next: end full super in 12.4 m`, and with the blade hook on: `blade ends L 104.50 / R 104.14`. |
| 5 | **Superelevation view panel** on the map (Civil 3D style) | Planning and checking many curves. Familiar to a C3D user. | A child window strip about 120 px high. x = station, y = cross-slope % of the left edge (±e_max grid at 2 % lines), a polyline of q(s)·100, vertical dashed ticks with labels PC/PT/BFS/EFS/LV, a cursor at the player's station, and a red segment where the edge gradient > Δ. Click to jump the map. |
| 6 | **Map critical-station ticks** | Lets you stake the transition. | Small perpendicular ticks across the ribbon at LV / BFS / EFS with 3-letter labels, and the "bank 6%" label at mid-curve, as now. |
| 7 | Existing high-side ticks (`bank::Ticks`) | Cheap, but they only say "this side up". | Keep them as the low-zoom LOD for row 1. |

Recommended default set: **1 + 2 at critical stations + 4**, with 3 and 6 on the map, and 5 as an optional panel.
The ribbon width is a new setting, `road width m` (default 6).

---

## 3. Building a banked curve with grade sticks

What the facts allow:
- A road colour is a centreline chain, level across, with no width.
- A pad colour is a Delaunay TIN:
  - Bowyer-Watson, then the convex hull is filled.
  - Then 5° slivers are peeled: a triangle goes when it has exactly one boundary edge, its opposite vertex is not
    on the boundary, and both base angles are < 5°.
  - A 1 m soft crease blend is applied at interior edges.
  - The surface is extrapolated, not clipped, outside the hull.
- Limits: 256 sticks per colour, 8 colours, a 0.5 m minimum gap to any stick of any colour, and marks in 0.02 m steps.
- The grade hold reads the colour that is selected.

### (a) The existing blade hook (`bladehook.h` + `bank.h`)
- **Pros:**
  - Exact and smooth.
  - Any width.
  - No stick budget.
  - Per-curve e is easy.
  - Tilting blades follow the cross-fall.
- **Cons:**
  - Only the mod's hold sees it. The game's ghost grid and cut/fill contours still show a level road, so the mod
    must draw everything in section 2.
  - It is not stored in the save.
  - Players without the mod, or multiplayer clients, see a level road.
  - Untested in game.
  - It overrides the selected **road** colour everywhere, which is fine.

### (b) Pad sticks along both edges (bake the banked road to a pad colour)
Pairs of sticks at ±W/2 from the centreline every N m, each at `base(s) ± q(s)·W/2` snapped to 0.02 m.
How the game's triangulation treats such a strip:
- **Straight parts.** Points lie on two lines. Every Delaunay triangle must use both edges, because three points on
  one line are degenerate. So it always triangulates across the road, the correct way.
- **Outside of a curve (convex side).** The circumcircle of three consecutive outer-edge points is about the curve
  circle (radius R + W/2). It contains the inner-edge points, so no outer-only triangles form. Correct.
- **Inside of a curve (concave side).**
  - Three consecutive inner points (radius R − W/2) make valid Delaunay triangles that lie **inside the bend, off
    the road**.
  - The hull fill then adds more triangles that bridge the whole bend.
  - Peeling removes only the thinnest layer: base angle ≈ N/(2(R − W/2)) < 5°, which means N < 0.17(R − W/2).
    Bigger fill triangles stay. For a 90° bend the outer fill triangles have base angles of about 20°.
  - **This is harmless.** Those triangles lie off the travelled way and use the true inner-edge heights. Where the
    hold reads off the road, it gets a plane through the inner edge instead of the extrapolated bank, which is
    fine for a ditch side.
  - It does change the ghost grid, which will draw a filled "lens" inside each bend. That is cosmetic.
- **Triangles on the road.** A crossing triangle (two on one edge, one on the other) is peeled only if both its
  base angles are < 5°, which needs N > about 23 W. Keep **N ≤ W** and that never happens. The triangles stay
  well-shaped, and the twisted runoff quads are split along a diagonal, with an error under (Δq·N·W)/4 (millimetres).
- **The 1 m crease blend** at interior edges smooths the facets. It only helps.
- **Danger, legs too close.** If two parts of the same pad come within about max(N, W) of each other (hairpins,
  switchbacks, or two curves of one road meeting), circumcircles can pick up points from the other leg. Triangles
  then cross between legs. Mitigation:
  - Put each such curve in its own pad colour, or skip it.
  - **Verify before writing:** run the same Bowyer-Watson + hull fill + peel offline (the algorithm is in
    `stick_functions.md` §3), and check that every triangle that touches the road polygon has its vertices on
    consecutive pairs (i, i+1) only.
  - The boundary must stay one loop. If it does not, the game clears the pad.
- **Gaps.** Pair spacing N ≥ 0.5 m is trivial. Edge sticks must stay ≥ 0.5 m from the road colour's own
  centreline sticks, which holds for W ≥ 1 m. Watch the inner edge on tight curves: spacing there is N·(R − W/2)/R.
  It needs R ≥ W/2 + 1, which holds with the default R = 15 and W ≤ 8.
- **Budget, 256 per colour = 128 pairs.** Only bank stations need pairs:
  - On tangents with no bank, the pad is planar between grade breaks, so place pairs only at the road's own stick
    stations and at the start and end of each runoff.
  - On the curve and in the runoffs, N = min(W, sqrt(8·R·0.05), 5 m) (5 cm chord sag). That is about 2.4 m at R = 15, 4.5 m at
    R = 50, and 5 m above that. The chord sag limit is mainly for the ghost outline; the height error from sag is
    only e·sag.
  - Example: a 15 m curve with Δ = 90° (arc 24 m) plus 2 × 25 m runoff ≈ 74 m / 2.4 m ≈ 31 pairs = 62 sticks.
    So about **4 curves per colour**, or one whole road of about 600-1000 m.
- **Height quantisation.** 0.02 m steps give ±0.01 m edge error. On a 6 m road that is ±0.33 % of e at a station,
  which is fine.
- **Pros:**
  - The game itself shows the bank: ghost grid, cut/fill contours and grade hold.
  - Stored in the save.
  - Works without the mod and in multiplayer.
  - Uses the mod's existing stick writer (`tools/dt_sticks.py`, or a live StickOp plant).
- **Cons:**
  - Uses a colour.
  - Fill lenses inside bends.
  - Edits to the road need a re-bake.
  - Off-road the pad is extrapolated with the edge planes, not the road's.

### (c) Two road colours as the edges
Each colour is a level-across chain, so the hold for colour L gives the left-edge height everywhere, and
the same for R. No surface between them is ever interpolated, and the hold cannot read two colours at once. It
also costs 2 of the 8 colours per road. It is only useful as **string lines**: the operator sets the blade ends
by eye from two readouts, which is what players do now (Steam "Cross Slope" thread). **Rejected** as a
surface, but acceptable as a visual reference.

### Recommendation
- Keep **(a)** as the live, exact surface for mod users, with per-curve e and the p = 0.67 split.
- Add **(b) as a "Bake banked road to pad" command** for the shared, saved, vanilla-visible result. The design
  stays in the mod (the alignment plus per-curve e), and the pad is an output you can regenerate.
- Do not build (c).

Bake algorithm (input: alignment `align::Alignment`, width W, per-bend e_i (or V → e from 1.4), runoff L_i,
tangent share p, target pad colour; output: a stick list):
```
S  = bank::Make(alignment, per-bend e_i, L_i, p)        // q(s) = cross-slope, + = left high
st = {0, total} ∪ {road stick stations} ∪ for each curve: {PC - p*L, PC, PC+(1-p)*L, PT-(1-p)*L, PT, PT+p*L}
     ∪ for s in [PC - p*L, PT + p*L] step N(R)           // N = min(W, sqrt(0.4*R), 5)
sort st, drop stations closer than 0.5 m
for s in st:  (x,z,y,tx,tz) = At(S,s); n = (-tz, tx); q = Cross(S,s)
     emit (x + n.x*W/2, z + n.z*W/2, snap02(y + q*W/2))   // left edge
     emit (x - n.x*W/2, z - n.z*W/2, snap02(y - q*W/2))   // right edge
check: count <= 256 (else split by curve into more colours, or grow N on tangents)
       every stick >= 0.5 m from every other stick of all colours (live areas)
       offline Delaunay+hull+peel: each triangle touching the road polygon uses pairs i,i+1 only; boundary is one loop
write: set colour to pad mode (StickOp kind 3, road 0), clear it (kind 4), plant all (kind 0); or write the save via dt_sticks.py
```

---

## Sources
- AASHTO, *A Policy on Geometric Design of Highways and Streets* (Green Book), Ch. 3: e_max, f_max, Methods 1-5,
  runoff / runout, relative gradient. Values marked "from memory" above should be checked against your copy.
- TxDOT Roadway Design Manual 4.7.6, Superelevation Transition Length (Δ table, L = CS·W·b/G, factor b):
  https://www.txdot.gov/manuals/des/rdw/chapter-4--basic-design-criteria/4-7-horizontal-alignment/4-7-6-superelevation-transition-length.html
- TxDOT 4.7 Horizontal Alignment (reverse-curve tangent): https://www.txdot.gov/manuals/des/rdw/chapter-4--basic-design-criteria/4-7-horizontal-alignment.html
- Iowa DOT Design Manual 2B Superelevation (70 % of runoff on tangent, 50-80 % allowed, Method 2 vs 5, Δ table):
  https://iowadot.gov/design-manual/chapter-2-alignments/2b-superelevation
- U. Idaho NIATT lab manual, minimum radius R = V²/(127(e+f)):
  https://www.webpages.uidaho.edu/niatt_labmanual/Chapters/geometricdesign/theoryandconcepts/MinimumRadiusCalculations.htm
- Autodesk Civil 3D help, Superelevation Tabular Editor (critical station types, overlap column):
  https://help.autodesk.com/cloudhelp/2024/ENG/Civil3D-UserGuide/files/GUID-B2540456-8565-47AC-9DE3-33CB1E0CC9DA.htm
- Autodesk Civil 3D help, Superelevation Views:
  https://help.autodesk.com/cloudhelp/2016/ENU/Civil3D-UserGuide/files/GUID-1D331A7B-E50A-4A91-9BFF-C6AEC1ED7644.htm
- Game facts: `research/stick_functions.md` §2-4, `research/design_surface.md` (Steam "Cross Slope" thread cited there).
