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
