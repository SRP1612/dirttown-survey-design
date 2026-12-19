# Zero-stake dozer test

This experimental branch tests one question. Can a dozer capture and follow a banked S&D surface with all eight Dirt Town stake groups empty?

## Test drive

1. Use public build `25c710534b58` in solo play with a disposable save. Keep the regular mod outside the mods folder while testing this build. Load one copy only. The temporary road is never saved, but grading still moves soil.
2. Pick a flat area with room for a 90-degree right turn. Enter a dozer, select **Nearest**, leave Hold grade off, set grade offset to zero and use automatic blade tilt. Face forward with the camera. Tracking should read **OFF**.
3. With the map closed, press **Ctrl+F7**. The HUD should show **TEST ROAD**. Check the road in the world (**Ctrl+O**) or on the map (**Ctrl+M**). No machine movement should result from creating it.
4. Press **Ctrl+T** while stopped. This requests Hold grade once and can move the blade. Confirm **ON**. Drive slowly and steer through the bend. The road starts 10 m behind the blade, begins banking 3 m ahead, reaches 6% at 15 m, turns through a 20 m radius and returns to level. Its centreline stays at the original ground height under the blade. Width is 8 m.
5. Press **F8** on the approach, mid-bend and after the exit. In the loader log, look for `Zero stakes F8` with `empty=1 points=3 captures=1`, increasing `refreshes` and `readouts` counts and `STD F8` with `owned=1 following=1`. Compare the signed actual and target tip height differences. A level 4 m blade square to the road should see about 0.24 m of target difference at full bank. Check that the actual difference follows it, then settles back toward zero. The lamp alone cannot verify physical motion.
6. Release with the game's Hold grade control. Check that it stays released. Re-engage with **Ctrl+T**, then drive one tip off the road. Tracking should release. Press **Ctrl+F7** to remove the road. Leaving the seat, changing saves or placing a native stake also ends the experiment. Confirm the normal design returns and vanilla controls still work.

## Scope

The three read-only points belong to an in-memory feature with no game area. Its alignment and banked surface feed the existing map, world overlay and projection. The game still owns the machine and servo. The native cab line, ghost grid, multiplayer, general point editing, pad baking and persistence are outside this experiment.

On public 25c7 the native readout skips the height sampler for an empty group. The experiment preserves the original tool telemetry and supplies all three errors in the controlled machine's returned readout. Each error is blade height minus design height minus grade offset. The synchronous STD capture alone returns selector 0 to Dirt Town's Nearest query and supplies the initial target. Every simulation tick the machine also asks for its held height and both slopes. If that query fails, Dirt Town drops the hold with `released, no sticks`. S&D supplies the banked road height and gradient only for the captured machine's three output fields. Ordinary grid queries still go to Dirt Town. No colour is reserved and no stick or area cache is written.

Run `mod\build.bat` to compile and `mod\tests\run_tests.bat` for the offline suite. The simulated machine test exercises the same capture, per-tick refresh and readout hooks. Live blade motion needs the test drive above.
