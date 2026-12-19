# Road fork prototype

This is an offline geometry module. The game, map and project editor do not yet call it.

## Flower Hill replay

Run `mod/tests/junction_test.cpp` as a C++20 console program with assertions enabled. It loads the two roads through the independent project codec, supplies the R2.3 to R2.4 approach tangent and connects R3 at its first point. The snapped points retain separate IDs. Project version 1 does not store the connection.

With a 20% slope setting and 10 m roads, the branch centre clears the through road 11.29 m from its attached end. The transition runs another 29 m. Across the last 5.13 m between captured blade positions, the recorded target rose 1.400 m and the fitted target rises 0.161 m. The largest sampled gradient magnitude across the branch transition was 19.97%.

The replay checks eight captured poses plus interpolation along the moving pass in both directions. It uses 0.50 m of optional lateral tip allowance because one tip crosses the edge between captures. This tests targets only. A straight blade can still deviate from the surface at its centre by 9 cm when following both tip heights. Check lift and tilt travel in game before enabling this on machines.

## Connecting the module

- Choose an explicit through road, branch endpoint and approach direction. Do not infer a connection from coincident coordinates. Supply each aligned, banked surface and its fallback full width to `junction::Build`. Set `atEnd` for a branch drawn toward the through road.
- Rebuild when either design or a setting changes. The builder compares pairs of boundary samples, so keep it out of the simulation tick. Publish an immutable fork on success. Report failures to the editor and keep the previous design intact.
- A zero length finds the first feasible sampled rejoin within 100 m of the centreline exit. A positive length fixes that distance in metres and allows a gentler fit. The default slope setting is 25%. It constrains the extension from the main edge. It cannot correct steep grades already present on the source roads.
- Use the same fork for display, quantities and machine queries. `Height` enforces the physical footprint and preserves the through road over its full width. `HeightGrad` differentiates that surface. `SampleBlade` takes a projected half-blade vector. Its optional lateral allowance defaults to zero and only applies to the tips.
- Restrict this version to an isolated side junction. It assumes there are no other crossings between the pair and no shared end cap. Multiple branches, pad transitions and overpasses need separate topology handling. Edge samples and rejoin tests are discrete, so inspect new geometries for seams.
