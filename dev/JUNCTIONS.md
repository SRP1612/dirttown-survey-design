# Independent road forks

An open road can receive several branches and connect at both ends. Choose a junction in **Properties** or **Edit > More**. The road code and endpoint number identify each branch. A segment join inserts an interior point at the interpolated height, splits the leg width and preserves neighbouring Via directions. Undo reverses the whole edit.

## Recheck a chain of three roads

1. Finish a branch on a through-road segment. Select any point on the branch and choose **T fork** in Properties. Check that the through road gains one point and the branch keeps its own endpoint ID.
2. End another branch halfway along the first branch. Join it, reopen the project and select the middle road. Check both junctions. Switch one approach to **Via**, detach it, undo and redo. Check the other junction after each edit.
3. Check height, profile, quantities and tracking along all three roads. Opposite-end fits need room to finish. Check a rejected change leaves the project intact. Overpasses and pad connections on a forked road remain outside this workflow.

## Try Flower Hill

1. Use a named solo test save with empty game stake groups. Enable S&D points with **Ctrl+F6**, open the map with **Ctrl+M**, and enable road curves.
2. Draw the through road first. Choose a new S&D road with Snap on. Shift+click the through-road point to start a separate branch at its exact position and elevation. Check that the first click leaves the trunk count unchanged. Shift+click on a segment away from a point inserts into the trunk. You can also snap the last point of an existing branch. Snapping alone keeps the roads independent.
3. Select either coincident point, open **Edit > More** and check the indicated branch and main road. Choose **Via** followed by the neighbouring through-road point you want to approach from. For the captured Flower Hill example, join R3 at R2.4 via R2.3. Choose **T fork** for a branch that enters directly without a tangent.
4. Select any point of either road and return to **Properties** to see the fitted length. **+5 m** and **-5 m** change it. **Auto** finds the first feasible sampled rejoin within 100 m of the centreline exit. A rejected change leaves the previous design in place. The editor uses a 20% limit for the fitted extension. Steep portions of the original roads may still exceed it.
5. Moving or changing the elevation of either linked point updates both. **Detach fork** keeps the points and lets them move independently. Detach before deleting an anchor, changing its approach leg or extending the attached end. Clearing a whole road removes its links. Undo and redo include these changes.
6. On build 25c710534b58 in solo play, select either S&D road, leave game Hold Grade off and stop with the entire blade inside the design before pressing **Ctrl+T**. Keep the centre and both tips inside. Capture **F8** on approach, at the join and on exit in both directions. Check lift and tilt travel against the target and try manual release.

## Storage and geometry

The writer uses the oldest compatible version from 3 to 7. Multiple forks sharing a road require SDPROJECT 7, with a backup on upgrade. V7 uses the V6 record layout and allows an empty widths section. Versions 1 through 6 remain readable. Each fork records the through-road point ID, branch tip ID, approach, length and grade limit.

The project editor validates the candidate and fits the fork before saving. Geometry changes rebuild the fitted surface. Both features share it in the proposed height queries, quantity calculations and dozer tracking. The through road takes priority over its full width. A setting change that prevents a fit blocks capture on the affected pair. Inspect the proposed surface and the reported length before driving.

## Offline verification

The junction test loads both roads and the saved approach through the project codec. With 10 m roads, the branch centre clears the through road 11.29 m from its attached end. The transition runs another 29 m. Over the last 5.13 m of the captured pass, the recorded target rose 1.400 m and the fitted target rises 0.161 m. The largest sampled gradient magnitude across the branch transition was 19.97%.

The replay checks eight captured poses and interpolates the moving pass in both directions. A straight blade following both tip heights can still differ from the design by 9 cm at the centre. A separate simulated dozer test checks capture, 201 refreshes and release on target loss. These tests cannot verify physical blade movement in game.

## Road-to-pad transition preview

With road curves enabled, put an open road endpoint anywhere on a visible ordinary pad. Select the endpoint, then use **Edit > More > Join pad**. A pad can receive multiple separate approaches. A road with a pad transition cannot also have a road junction. No join is inferred by snapping. Both elevations remain editable.

The pad surface wins throughout its triangles. Outside the pad, the fit uses the boundary edges and adjacent face slopes to ease the road into its original cross section. Distance starts at the centreline exit from the pad. Auto searches for enough clearance across the full width up to 100 m beyond that exit. Manual lengths fit the grade within the stored limit, initially 20%. This limits the generated transition, not existing road grades. The fit rejects steep pad faces, insufficient road length and a later return across the pad. A failed fit leaves the previous edit intact. A settings change that prevents fitting blocks tracking on the affected road.

**Ctrl+T** captures the selected road with its linked pad. A second approach requires its own capture. The centre must stay on the design. A blade tip follows the fitted cross slope beyond the shoulder. Allow 30% of blade width or 1.25 m, whichever is greater, plus half the excess blade width over the local road width. Cap the total at 2.25 m per side. TIP OUT suspends S&D commands for up to 50 machine steps before releasing. The profile and world ribbon show the fitted design while the point controls retain authored elevations. **Detach pad** removes only the link. The first write of a linked project upgrades to SDPROJECT 5 with a backup of the previous format.

### Coexistence evidence

On a disposable solo site, compare the same crossing with empty groups and with a game road at a different elevation. Try a fixed game colour and nonzero offset. Start stopped with game Hold Grade off. Press **Ctrl+T**. Save F8 before engagement, during the transition, on the pad and after stopping.

* Look for `enabled=1 following=1 nativeHold=0`, `driver=stock` or `driver=script`, rising `updates` and the expected road and pad codes. Compare the actual and target blade differences and centre error. Check the blade itself and the grade it leaves.
* Drive off the S&D surface above a native design. S&D must stop. Also check manual input, float and leaving the seat.
* Start a native hold first. Ctrl+T must leave it alone. Start game hold during S&D tracking. Game hold should take over and releasing it should leave S&D off. Compare the original game selector, offset, grid and stakes after switching sources.
