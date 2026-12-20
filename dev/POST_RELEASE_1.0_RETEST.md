# Seven 1.0 retests

## Offline results on 20 December 2026

Target runtime source from `v1.0.0.0` (`bbd8310`, same mod source as `e599acc`). The tests use synthetic inputs except for the calibration replay below. Dirt Town was closed. All seven [live checks](POST_RELEASE_1.0.md#fixes-awaiting-live-verification) remain open.

| Finding | What passed offline | Remaining live evidence |
| --- | --- | --- |
| MAN-PAUSE-1 | Stock and scripted controls released on pause. A quick resume before the next frame left stock output at zero. One long frame alone kept tracking armed. | Paused and resumed blade, then deliberate rearm |
| CAL-FIXED-1 | The current PC900 digging definition identified a fixed bucket. Two earlier seated captures had no separate attachment. The pinned definition stayed distinct. | First wizard screen before any F8 |
| EXC-RETURN-1 | Hard and Soft stayed idle on high return, reported the low tip at −0.222 m and requested gradual upward correction after settling. A deeper return stayed manual. | Slip text, actual movement and update counts |
| WORKSHOP-ID-1 | A matching hash filled the public recipe ID without changing the grid. A different item with matching bytes, missing recipe or conflicting hash left the grid protected. | Live source, key and unchanged native marks |
| LOOP-SEAM-1 | The Flower Hill reversal in both directions produced finite bend fits, paths, profile and sampled edges. | Rendered edges and restoration after undo |
| MAN-PARTIAL-1 | After a moved interior stake was pulled, undo skipped the missing stake. Road undo applied three of four changes. Redo reported a partial operation and restored the three original positions and heights. | Native pull and on-screen messages |
| KEYS-LAYER-1 | The card drew above the map after refocus. Middle-drag through it panned the map in full screen and a smaller window. | Physical shortcut, one toggle per press |

The focused runs used `contour_control_test`, `calibration_test`, `grade_profile_test`, `loop_test`, `undo_test`, `mapview_test.bat` and `playtest_integration.bat` under [mod/tests](../mod/tests/). All 12,164 map checks passed. Synthetic session `134422766021768117_65752` passed the integration assertions including RR4 and RR5. Its snapshot #9 has no paired game archive because the fixture produces no F8 dumps. The separate `migration_integration.bat` check passed the 0.9.3.3 write, 1.0 upgrade and legacy readback.

For the optional replay, run `calibration_test.exe --fixed delivered_pc900lc11_default_dig <dig.toml> <dump1.zip> <dump2.zip>` with private copies. Inputs were 09:31:20 tick 15265 and 09:31:34 tick 16044 on 20 December, with local definition SHA-256 `c2b02e7cf02d44f55b72991cfa8208fa6679bd704b06f7790b74b2acf1b484f3`. This checks classification against old seat data. Keep the [original failures](releases/1.0.0.0.toml) for comparison.

## Live route

Use a disposable solo site and project. Record the exact package, game build, edition, loader, session and site alias. Check displayed bindings. Start video before the first action. Space F8 captures more than five seconds apart. Use clip times for quick transitions. Keep dumps private. Pause the test if a machine moves unexpectedly.

1. **MAN-PAUSE-1 · player.** Stop on a clear S&D road with the full blade inside and game Hold Grade off. Arm with Ctrl+T. Record tracking, Esc menu, resume without touching controls, then a fresh Ctrl+T. Repeat with a quick pause. The blade must stay idle after resume until rearmed. Compare an F8 hitch while tracking. Repeat with the scripted dozer if available.
2. **CAL-FIXED-1 · player.** In the fixed digging PC900LC-11, both holds off, open Ctrl+F5. Record the first screen on video before using F8. Expect “Fixed bucket” and “No attachment check needed.” Check a detachable tool separately.
3. **EXC-RETURN-1 · player.** Close calibration. On Flower Hill R01, arm Ctrl+T. Compare Hard and Soft over the same bank. Swing outside for five seconds and return high. Expect OUTSIDE then READY without powered descent. Lower slowly to LIMIT and release near grade. Check TRACKING, LOW TIP, distance, and gentle recovery for the recorded 22 cm low tip. Beyond 30 cm below, expect manual recovery. Capture lift input, output and updates. Disarm before leaving.
4. **WORKSHOP-ID-1 · player.** On a fresh disposable Workshop site, let automatic ground capture finish. Compare the site key, public item ID, recipe, hash and native marks before and after switching source. Look for private paths. Check conflicting terrain on a separate copy only. Leave the original grid untouched.
5. **LOOP-SEAM-1 · map.** Use a disposable four-corner Game stakes loop with 15 m automatic radius. Move corner 3 so the final E/N pairs are approximately (88.53, −142.25), (99.64, −142.25), (82.54, −152.88), (88.53, −132.79). Inspect the closing edge and fits, undo and repeat with reverse traversal. A sharp warning is acceptable. Record displaced edges or invalid radii. Mark an approximate setup partial if the reversal cannot be reproduced.
6. **MAN-PARTIAL-1 · player.** Draw a separate four-stake Game stakes road in one operation. Move an interior stake with S&D, pull it with the game tool and stow the tool. Capture each step. Ctrl+Z should skip the missing move, then Ctrl+Z should remove the other three. Ctrl+Y should report a partial redo and restore only those three. Compare positions and heights.
7. **KEYS-LAYER-1 · player.** In full-screen map VIEW, press Ctrl+End on a physical keyboard. Middle-drag through the card, refocus the map, hide and show the card. Repeat in a smaller window overlapping it. Record the card above the map, visible pan and one toggle per press.

For each attempt record finding, package, session, input, expected and observed result, verdict, and F8 sequence or clip time. A focused retest covers only the stated failure. Track the rest of each [broader case](TESTING.md#release-1000-check) separately.
