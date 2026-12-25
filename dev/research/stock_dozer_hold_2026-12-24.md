# Stock dozer: how the game applies Hold Grade

Read 2026-12-24 for DT-0316 and DT-0317. Static analysis only (capstone and pefile) of the installed `dirttown.exe`,
34,397,464 bytes, which contains the build id `8bc760ee0dcf`. Nothing was run, patched or tested in a cab.
Addresses are RVAs. Machine fields include the `+0x30` shift this build has over 25c7.

## Result

The game works out its hold command **before** the call S&D hooks. With Hold Grade on, `contour::Drive` receives the
hold's lift and tilt, not the player's levers. Its manual check (`abs(lift) <= .1`) would then read a normal hold
correction as a hand on the lever and stop S&D. Lifting today's "Hold Grade must be off" rule alone is not enough.

The player's own lever values are stored on the machine first, at `+0x1CE8` (lift) and `+0x1CEC` (tilt). S&D can read
those instead. The existing hook is still the right place to choose between the two controllers.

## Order inside one step (function `0x2D1150`)

1. Clamp the levers to -1..1 and store them at `machine+0x1CE8` and `+0x1CEC` (`0x2D1531`).
2. Clear the hold (`machine+0x5EC = 0`, `0x2D1570`) if the lift lever is past the machine's threshold (settings
   `+0x4CC`), if tilt lock is on and the tilt lever is past it, or if float is on.
3. If the hold is still on and the driver state `+0xCD4` is 2, replace lift (`0x2D1842`):
   `lift = clamp((heldY + offset - edgeY) * gain, -1, 1)`. `heldY` is `+0x5F0`, `offset` is `+0x608`, `gain` is
   settings `+0x4C8`. `edgeY` is the lowest point of the blade shapes (`0x2CFFB0`).
4. With tilt lock (`+0x5FC`) also replace tilt from the design slopes `+0x600` and `+0x604` (`0x2D2131`).
5. Call the hydraulics: `0x2D15E0` calls `0x2D06E0`. **This is the call S&D hooks.**

The hydraulics read the hold flag too. With the hold on, lift speed is no longer scaled by the drive input in the sixth
argument (`0x2D079B`). Tilt speed also skips that scaling when tilt lock is on. S&D may therefore respond
faster with both on than it does alone.

## What keeps or drops the hold

- Each simulation tick refreshes `heldY` and both slopes from the held colour `+0x5F8` (`0x11BE86F` calls `0xD2B4C0`).
  If that query fails, the game clears the hold and logs `hold: released, no sticks`. With an empty group on the S&D
  road, Hold Grade can switch itself off while S&D is still tracking.
- A level hold (`+0x5F4`) skips the refresh and keeps a fixed height.
- Engaging a level hold because no stakes were found sets the offset to zero (`0xD2C0AA`).

## Grade offset (DT-0315)

- `0xD30160` sets `machine+0x608`. It needs the player seated in their own machine with a grade tool. It rounds to the
  tool's step and limits the range. **It does not check whether Hold Grade is on.**
- `0xD302F0` adds steps to the current offset and then calls it. It has no hold check either.
- No reference to the hold flag appears in the menu function that calls the setter (`0x968790`) or in the input function
  that calls the step version (`0x9669F0`). A gate through another variable or earlier in the menu flow is still possible.
- Positive raises the target, matching S&D's `workingOffset`.

So the offset probably changes with Hold Grade off. An F8 in the cab settles it.

## Recommended takeover

Keep `contour_control.h` as the S&D controller. In `Drive`, for the stock dozer:

1. Judge manual input from `+0x1CE8` and `+0x1CEC`. With the hold off these equal the arguments, so Ctrl+T alone should
   behave as it does now.
2. With S&D coverage, send S&D's lift and tilt. Leave the game's hold flag alone.
3. Without coverage and with the hold on, compare `heldY + offset` with the edge height. Pass the game's arguments
   through only inside the **Hold Grade handover** distance. Otherwise send no lift or tilt that step, then release
   the hold through the verified toggle at `0xD2C1C0` and warn.
4. During the coverage wait after a blade tip leaves the road, neither controller should take over early. Decide whether
   the handover waits for the countdown.
5. Treat a hold that dropped itself as "S&D only", not as manual input.

Four places enforce the current either/or rule: `ToggleFollow`, `ValidateSeat`, `contour::Available` and the `GAME HOLD`
wording on the slip. The vehicle wizard and probes should keep requiring the hold off.

## Open

- Slopes for the handover test. Comparing the centre alone could miss a tip that would dig on a banked surface.
- `edgeY` is the lowest blade point, while S&D measures the centre and both tips. On a tilted blade they differ.
- Scripted machines such as the D11 take a different path (`0x1E2200`). Not covered here beyond its use of the same
  `heldY + offset`.
- Real blade movement at a handover, the faster lift response, and the offset control with the hold off need a cab test.

## Built on this branch (2026-12-24, offline only)

`mod/src/hold_share.h` holds the takeover. A second static read of the installed executable settled the first two open items:

- Each simulation tick zeroes both hold slopes first (`0x11BB554`), so a level hold is a flat plane. Height and slopes are
  read at the grading edge that S&D already uses. The plane `heldY + offset` with both slopes gives the game surface
  under the centre and both tips.
- The raw levers are stored at `0x2D1526` before the hold replaces them. `HoldLayout()` checks the bytes at every address used.
- Neither side takes over during the first 8 steps off the road. The handover does not wait for the coverage countdown,
  and S&D stays armed while the hold has the blade.
- Turning tracking off by hand uses the same limit (owner decision, 2026-12-24). The hold is blocked before tracking clears,
  so its command cannot move the blade before the release. If it already has the blade it carries on unchecked.
- The limit is checked only at a handover. Afterwards the game's Nearest choice can still switch to another colour's height.
- `ToggleHold` engages when the hold is off, so the release reads the flag on the main thread immediately before calling it.

Real blade movement, the faster lift and the offset control with the hold off still need the cab test.
