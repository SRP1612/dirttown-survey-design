# Packet: w7-shapepad-review

Status: answered (triaged in ../REVIEW_GEMINI_W7.md)
Model: Gemini Pro (Thinking). Deep Research: no
Attach: `w7-shapepad-review.bundle.txt` (build with `python -I dev/gemini_app/pack.py w7-shapepad-review`; one file, well under 300 KB)
Answer goes in: `w7-shapepad-review.answer.md`
Feeds: Wave 7 task `w7/shapepad-delaunay` (merge `stake::ShapePad` with `bake::Delaunay`). Written 2026-12-15 on branch
`w7/shapepad-delaunay`, based on `main` `6b45c6b`; the diff below is `6b45c6b..HEAD`.

## What the branch did (for the main thread; Gemini gets the same text in the prompt)

- New `mod/src/delaunay.h` (`tin::Delaunay`): the former `bake::Delaunay` body plus a directed-edge map for the cavity growth.
- `bake::Delaunay` forwards to it; `bake::PadTin` and `ShapePad` share hull gap fill and 5 degree peel.
- `stake::ShapePad` keeps the convex-hull ordering (hull ring first, inside sticks after) and replaces its own
  circumcentre-and-radius Bowyer-Watson with `tin::Delaunay`.
- `mod/tests/shapepad_test.cpp` pins the old ShapePad results (written first, commit `5daade4`), then one case flipped.
- Measured: identical triangle sets on 2000 half-grid sets and 4 x 3000 random sets (blob, thin strip, offset 3000 m, road
  pairs); differences found: the 1e-6 m duplicate rule and the triangle list order. Time: 256 sticks 2.2 ms (was 1.7), 2000 sticks 90 ms (was 28).

## Files

```files
mod/src/delaunay.h
mod/src/bake.h
mod/src/stakeout.h
mod/src/padtrim.h
mod/src/volumes.h
mod/src/mapview.h
dev/research/stick_functions.md
mod/tests/shapepad_test.cpp
mod/tests/padtrim_test.cpp
mod/tests/bake_test.cpp
```

```diff
6b45c6b
mod/src
mod/tests
```

## Prompt (pack.py puts everything below this line at the top of the bundle)

You are reviewing a small refactor in "Survey and Design", a C++ mod for the game Dirt Town (terrain survey and
road/pad design). The attached bundle has a `git diff` first (the branch against `main`), then the touched source files
and tests with line numbers. Cite locations as `path:line` using the numbers in the FILE sections (not the diff's @@
numbers). Do not guess at code that is not in the bundle.

Background. The game builds a "pad" from placed sticks: the convex hull of the sticks is the outline and a Delaunay
triangulation of all of them (Bowyer-Watson in a super-triangle 10000 x the bounding box, triangles that touch it dropped,
a point within 1e-6 of an earlier point skipped), followed by hull-gap fill and five-degree sliver peeling, defines the top. See stick_functions.md for the game research. The mod had two copies of this: `stake::ShapePad`
(`stakeout.h`, used for the map, volumes and cut/fill of every pad) and `bake::Delaunay` (`bake.h`, used by the offline
check of a baked banked road). `ShapePad` tested "inside circle" with a circumcentre and radius (`dx*dx+dz*dz < r2*(1-1e-12)`)
and removed every edge of the "bad" triangles not shared by two of them; `bake::Delaunay` tests the in-circle determinant
about the new point, grows the hole only across edges from the triangle holding the point, and skips duplicates. The branch
moves the second into `delaunay.h` as `tin::Delaunay` and makes `ShapePad` triangulate in original order and remap indices after hull ordering. Coordinates are
metres in game space (x, z up to a few thousand), pads hold at most 256 sticks (an imported design file can hold more).

Your job: find any way the unified path can give a different or worse pad than the old `ShapePad`, or a wrong or slow one on
its own. Check, with the code in front of you (not from memory):

1. **Behaviour changes vs the old `ShapePad`** (the old code is in the diff's minus lines): duplicates (exact, within 1e-6,
   within 1e-5, a repeat of a hull corner, a repeat of an inside stick); collinear sticks (on a hull edge, all in a line, 3
   or 4 in a line plus one stick near it); concave outlines (the hull is always convex; check `TrimPad` / `Legs` /
   `PadPlace` still see the same triangles, and that a stick left in no triangle is handled as before); degenerate pads
   (fewer than 3 sticks, a sliver, area under 1e-9); winding (triangles and ring counter-clockwise in x, z); output order
   (is anything in `mod/src` that reads `ft.tri` order, `ft.tri.front()`, or relies on triangle indices being stable?
   grep the diff and the source files you have; say what you could not see).
2. **Numerical robustness of `tin::Delaunay`**: the 1e4 x super-triangle, the in-circle determinant in a frame about the
   box middle, cocircular points (squares, rectangles, grids, bake's cyclic quads), points very close to a hull edge, large
   coordinates (3000 m offset, the frame subtracts the middle), thin strips (500 x 2 m), whether the "hole is one piece"
   argument holds when the inserted point lies outside every triangle but the super-triangle's, and whether `start` (the
   least-outside triangle) can ever be wrong or leave a stale `at` map entry (the new directed-edge map: check it is
   updated when triangles are killed and created, that a stale entry can never be followed, and that a boundary edge shared
   by two triangles in the same direction cannot occur).
3. **Performance**: the edge map replaced a scan of every triangle for each edge; the start-triangle search and the duplicate
   check are still linear / quadratic. Is anything quadratic that matters at 256 or 2000 sticks, or an allocation per point?
4. **Tests**: `shapepad_test.cpp` compares triangle sets by stick label, because ShapePad reorders sticks (hull first). Is any
   pinned case wrong, is a claimed property not actually checked, and which edge case in the list above is missing a test?

Check the hull-gap fill, sliver peeling and boundary validation against the game research and both consumers. Check
that duplicate sticks retain the first input elevation and that triangle indices survive hull reordering. Compare the
circumcentre/radius game algorithm with the determinant-based path on cyclic and near-cyclic inputs, including bake quads.

### Answer format

A markdown table, at most 15 rows, most serious first. Columns: `#`, `path:line`, `finding` (one or two sentences, with a
concrete input and what the old and the new code each do), `severity` (bug / behaviour change / risk / nit), `confidence`
(high / medium / low). Then a section "Not verified" listing what you could not decide from the bundle, and a final line:
"Verdict: safe to merge / merge with changes / do not merge". If you find nothing in a category, say so in one line.
