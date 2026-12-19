# Independent road forks

This preview joins one open branch to an interior point on a through road. Each road can participate in one fork. Use separate colours and an isolated side junction. Extra crossings, loops, overpasses, pad transitions and baking a joined pair are outside this preview.

## Try Flower Hill

1. Use a named solo test save with empty game stake groups. Enable S&D points with **Ctrl+F6**, open the map with **Ctrl+M**, and enable road curves.
2. Draw the through road first. In a separate colour, Shift+click the through-road point to start the branch at the exact same position and elevation. You can also snap the last point of an existing branch. Snapping alone keeps the roads independent.
3. Select either coincident point, open **Edit > More** and check the indicated branch and main road. Choose **Via** followed by the neighbouring through-road point you want to approach from. For the captured Flower Hill example, join R3 at R2.4 via R2.3. Choose **T fork** for a branch that enters directly without a tangent.
4. Select any point of either road and return to **More** to see the fitted length. **+5 m** and **-5 m** change it. **Auto** finds the first feasible sampled rejoin within 100 m of the centreline exit. A rejected change leaves the previous design in place. The editor uses a 20% limit for the fitted extension. Steep portions of the original roads may still exceed it.
5. Moving or changing the elevation of either linked point updates both. **Detach fork** keeps the points and lets them move independently. Detach before deleting an anchor, changing its approach leg or extending the attached end. Clearing a whole road removes its links. Undo and redo include these changes.
6. For a dozer on build 25c710534b58, select either road and set the game selector to Nearest. Stop with the full blade inside the design before pressing **Ctrl+T**. Tracking stays off on entry. Once engaged, each tip can borrow up to 0.50 m from the nearest lateral edge. The centre must remain on the road. Capture **F8** on approach, at the join and on exit in both directions. Check lift and tilt travel against the target and try manual release.

## Storage and geometry

Unlinked projects still write SDPROJECT 1. Linked projects write SDPROJECT 2 with distinct point IDs, the approach choice, transition length and slope limit. Older preview builds cannot load version 2. Detaching the last fork restores version 1 on the next save.

The project editor validates the candidate and fits the fork before saving. Geometry changes rebuild the fitted surface. Both features share it in the proposed height queries, quantity calculations and dozer tracking. The through road takes priority over its full width. A setting change that prevents a fit blocks capture on the affected pair. Inspect the proposed surface and the reported length before driving.

## Offline verification

The junction test loads both roads and the saved approach through the project codec. With 10 m roads, the branch centre clears the through road 11.29 m from its attached end. The transition runs another 29 m. Over the last 5.13 m of the captured pass, the recorded target rose 1.400 m and the fitted target rises 0.161 m. The largest sampled gradient magnitude across the branch transition was 19.97%.

The replay checks eight captured poses and interpolates the moving pass in both directions. A straight blade following both tip heights can still differ from the design by 9 cm at the centre. A separate simulated dozer test checks capture, 201 refreshes and release on target loss. These tests cannot verify physical blade movement in game.

## Road-to-pad transition preview

With road curves enabled, put an open road endpoint anywhere on a visible ordinary pad. Select the endpoint, then use **Edit > More > Join pad**. A pad can receive multiple separate approaches. A road participates in one connection. No join is inferred by snapping. Both elevations remain editable.

The pad surface wins throughout its triangles. Outside the pad, the fit uses the boundary edges and adjacent face slopes to ease the road into its original cross section. Distance starts at the centreline exit from the pad. Auto searches for enough clearance across the full width up to 100 m beyond that exit. Manual lengths fit the grade within the stored limit, initially 20%. This limits the generated transition, not existing road grades. The fit rejects steep pad faces, insufficient road length and a later return across the pad. A failed fit leaves the previous edit intact. A settings change that prevents fitting blocks tracking on the affected road.

**Ctrl+T** captures the selected road with its linked pad. A second approach requires its own capture. The centre and both tips need coverage. The profile and world ribbon show the fitted design while the point controls retain authored elevations. **Detach pad** removes only the link. The first write of a linked project upgrades to SDPROJECT 5 with a backup of the previous format.

### Coexistence evidence

Use a disposable named solo site on build 25c710534b58. Compare the same crossing with empty groups and with a nearby native design at a different height. Start stopped on the road with Nearest selected and Hold Grade released. Record F8 before capture, on the approach, inside the pad and after release. Space captures more than five seconds apart.

* Confirm the selected road and pad codes, fitted length (finish minus exit), grade, ownership, both blade tips and the refresh counter. A rising nativeReadouts count means S&D replaced a valid native blade result. A populated group alone does not prove an actual overlap.
* Move out of coverage on the disposable test course. Check that hold releases instead of following the native surface. A rejectedRefreshes count records a refused simulation update. Loss may also be detected by the blade readout first.
* With tracking off, verify native manual capture and release, the native grid and the other groups. A manual hold that was already running should prevent S&D capture. Switch sources with Ctrl+F6 and check native point counts, heights and order.

The selector value supplied during synchronous S&D capture is only used for routing. The game still controls the machine and Hold Grade. Coexistence and blade motion need live confirmation.
