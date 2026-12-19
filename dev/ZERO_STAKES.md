# Zero-stake dozer test

This disposable road exercises independent S&D blade control with all eight Dirt Town stake groups empty. Use a saved S&D project for the [overlap and native hold checks](JUNCTIONS.md#coexistence-evidence).

## Test drive

1. Use public build `25c710534b58` in solo play with a disposable save. Keep the regular mod outside the mods folder while testing this build. Load one copy only. The temporary road is never saved, but grading still moves soil.
2. Pick a flat area with room for a 90-degree right turn. In game stake mode, enter the stock dozer or supported D11, leave game Hold Grade off and face forward. S&D tracking should read **OFF**.
3. With the map closed, press **Ctrl+F7**. The HUD should show **TEST ROAD**. Check the road in the world (**Ctrl+O**) or on the map (**Ctrl+M**). No machine movement should result from creating it.
4. Press **Ctrl+T** while stopped. This can move the blade. Confirm S&D **ON** and **GAME HOLD OFF**. Drive slowly and steer through the bend. The road starts 10 m behind the blade, begins banking 3 m ahead, reaches 6% at 15 m, turns through a 20 m radius and returns to level. Its centreline stays at the original ground height under the blade. Width is 8 m.
5. Press **F8** on the approach, mid-bend and after the exit. Check `enabled=1 following=1 nativeHold=0` and rising `updates`. A level 4 m blade square to the road should see about 0.24 m of target difference at full bank. Check the actual blade follows it, then settles back toward zero.
6. Stop with **Ctrl+T**. Re-engage and try manual lift, float and driving a tip off the road separately. Each should stop tracking. Press **Ctrl+F7** to remove the road. Confirm normal game controls still work.

## Scope

The three read-only points form a temporary road. The same controller drives the temporary road and saved S&D projects. The native grid, cab readout and game Hold Grade remain under game control.
