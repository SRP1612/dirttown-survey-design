# Survey and Design 1.0 follow-up

On 20 December 2026 the owner deferred outstanding verification for 1.0.0.0 to reserve time for user reports. Keep the 39 recorded passes separate from the 38 waived checks. Preserve the original release record and log new results against the build tested.

## First steps

- [ ] Confirm each public download against the [release hashes](signoff/1.0.0.0.md#reviewed-archives-sha-256). Check links, edition labels, the guide and the Nexus gallery. Update the Nexus baseline only after verification.
- [ ] Triage player reports first. Ask for edition, mod and game builds, map, vehicle, attachment, point mode, steps and expected result. Request relevant F8 and video timestamps privately. Reproduce on a disposable copy and protect the original save and companion files.
- [ ] Prioritize lost work, launch failures and unintended machine movement. Start with blade pause and rearm if no urgent report arrives. Recheck save collisions, upgrades and reload before cosmetic work.
- [ ] For an urgent regression, reproduce it, add a regression test and verify the fix and adjacent workflows in a new hotfix. Group routine improvements into a patch. Preserve the 1.0.0.0 tag and release files.

## Fixes awaiting live verification

See the [offline results and live test route](POST_RELEASE_1.0_RETEST.md) and the [original findings](releases/1.0.0.0.toml). These seven retests overlap the checklist below. Check a box only after reviewing in-game evidence.

- [ ] MAN-PAUSE-1 (high, 4e9c5a5) via MAN-7. Pause cancels tracking. No blade commands or automatic restart after resume. A fresh Ctrl+T is required. An isolated long frame should not release tracking.
- [ ] CAL-FIXED-1 (medium, 1e97889) via CAL-2. Recognize the built-in bucket from its grade edge. Do not request an attachment or require a game debug export to verify it.
- [ ] EXC-RETURN-1 (medium, 1e97889) via EXC-1. Show the limiting tip and distance to grade. Check gentle upward recovery at 22 cm below grade, manual recovery beyond 30 cm below and tracking after a near-grade, stationary release.
- [ ] WORKSHOP-ID-1 (medium, a1093e4) via MAN-WORKSHOP-1. Keep the site key stable and store a portable public recipe identifier when a matching hash is available.
- [ ] LOOP-SEAM-1 (medium, 58b4cc5) via LOOP-SEAM-1. The seam stays inside the leg. A sharp bend may be flagged but the road keeps finite geometry.
- [ ] MAN-PARTIAL-1 (low, 0e7d8ed) via MAN-PARTIAL-1. The missing stake is skipped. Redo describes a partial operation and restores only the three survivors.
- [ ] KEYS-LAYER-1 (low, 69c411a) via MAN-KEYS-1. The card remains visible above the map, the map keeps input, and each press toggles the card once.

## Remaining in-game checks

Use the full [1.0 cases](TESTING.md#release-1000-check). Record build, session, result and any report link for each follow-up.

### Machine controls and grade tracking

- [ ] EXC-KEYS. Seated in the stock excavator with default controls, toggle the slip (Ctrl+Home), key card (Ctrl+End), detail (Ctrl+F2), world (Ctrl+F3) and depth (Ctrl+Shift+F3). On a disposable site with an existing snapshot and empty import folder, press Ctrl+F4 and Ctrl+Insert once each. Verify no boom, curl or thumb input. Check I/K, J/L and O/U still work. Swing out and return below grade with levers released. Expect OUTSIDE then BELOW GRADE, no automatic lift, LIMIT on a downward command and READY on lifting clear.
- [ ] EXC-STOCK. In solo S&D points mode, mount the standard digging bucket on the stock excavator and select R01. Release Hold Grade, press Ctrl+T and check READY. Capture F8 while lowering slowly from high above and again at LIMIT. Compare Hard and Soft at the same speed. Check stick, curl, reversal, free lift and swing, OUTSIDE and re-entry, one tip outside, a bank, a linked pad and a raised pass. Capture F8 at each change. Verify the limiter never powers the boom from neutral. Check pause, Hold Grade, dismount and bucket removal disarm. Check F8 driver, lowest clearance, boom input and output and per-axis braking counts. Leave open until live verification.
- [ ] EXC-1. In the fixed-bucket PC900, arm Ctrl+T. Lower over a bank, check LIMIT near grade, ease off and check TRACKING. Lift, swing out for five seconds and return high. Expect OUTSIDE then READY with no powered descent. In Hard and Soft, verify LOW TIP, gentle upward recovery at 22 cm below and no powered descent from high return. Check lift, swing and reversals stay free. Compare stick and curl braking, including Hard with a single tip out. Capture F8 in each state. Check Ctrl+T, Hold Grade, seat changes and pause disarm.
- [ ] MAN-SEAT-1. Order two stock dozers of the same model on a disposable solo site. Start tracking in the first, switch to the other and confirm tracking releases without moving the second blade. Return the first and verify tracking stays off. Repeat MAN-6 and MAN-7 for each supported driver.
- [ ] MAN-6. SDE tracking. On a disposable solo site on build 8bc760ee0dcf, try the stock dozer and D11 separately. Select an S&D road joined to a pad. Stop with the whole blade inside and game hold off. Start Ctrl+T. Compare empty groups with an overlapping game road at a different height, fixed game colour and nonzero game offset. Capture F8 before, during the blend, on the pad and after Ctrl+T stops. Check enabled=1 following=1 nativeHold=0, driver=stock or script, rising updates, matching target codes and actual blade tilt and elevation settling toward the S&D target.
- [ ] MAN-7. SDE coexistence. Verify normal game Hold Grade on native stakes. With it active, Ctrl+T must leave it alone. Release game hold, start S&D, then engage game hold. Verify S&D stops, game hold works normally and releasing it never restarts S&D. Repeat S&D with manual lift, tilt, float, Esc site menu and seat change. Capture paused and resumed frames before rearming (MAN-PAUSE-1). Check lateral tip allowance (1.25 m minimum, 30% of blade width plus the excess-width adjustment, 2.25 m maximum), TIP OUT recovery before step 50, sustained tip loss above a valid native surface and immediate release on centre loss. Try game hold during TIP OUT. Check no automatic fallback or restart, no change to game selector, offset, grid, points or elevations. Save F8 before and after each transition.
- [ ] MAN-1. Check S&D stays off on vehicle entry. Follow MAN-6 and MAN-7. Confirm OFF PLANE appears only while tracking outside tolerance for 250 ms. Verify native hold on an unsupported machine.
- [ ] MAN-K11-1. With the K11 Giant on a 6 m straight select the road and arm Ctrl+T. Check sustained lift and tilt at 0.25, 0.70, 1.20 and 1.55 m lateral offset on flat and 10 degree banked passes. Verify sustained tip loss past 1.55 m on level ground, manual release, road ends and a linked pad boundary. On Valley R10 at 9.14 m wide, recheck the #480 approach and the turn toward Log Yard. Capture TIP OUT and recovery within 50 steps.

### Installation, upgrades and project recovery

- [ ] MAN-LOADER-406. On public 27535554 test Complete and standalone separately. Check startup, slip, ground, map, overlay, Game stake edit and undo, Grade Sticks priority, an S&D road, native isolation and reload. Keep logs and F8 evidence for each edition. Use the game station for deliveries.
- [ ] MAN-2. Compare a clean install and upgrade from 0.9.3.3 with customized bindings on copies. Verify site data, per-leg widths and settings survive save, exit and reload. Confirm recovery using the backup.
- [ ] MAN-COPY-1. Back up two disposable named sites and all companion files. Observe the first autosave before opening the map or S&D. Check the project and colour names followed. If Dirt Town reuses a slot with a project, verify the existing project and choice stay protected and the new draft remains in pending. Use the migration fixture for simulated slot changes.
- [ ] MAN-CONFLICT-1. On an isolated copy with backups, open a saved S&D project. While it is open, replace only its project file with a different valid test copy. Try one height step. Confirm the edit is cancelled, the replacement is unchanged and the site reloads that copy. Check the original backup separately.
- [ ] MAN-5. SDE migration. On a disposable copy of a named v3 project, create a ninth element. Inspect the pre-v4 backup and reload. Check IDs, shared coordinates, forks and baked faces. Check the copy again after the next autosave.
- [ ] MAN-8. SDE v5 migration. On a copy of a v3 or v4 project join a road to a pad, verify the backup and reload after autosave. Check automatic and manual fits, names, original point heights and pad links. Detach the last connection and verify compatibility with the oldest applicable v3 or v4 format.
- [ ] MAN-FOLDERS-1. Start with only the candidate ZIP installed for Survey and Design and a fresh output folder. At the main menu, before loading a site, check for site_data, import, share, civil3d and both README.txt files (root and import). Add a test file to import, restart and check it survived. Repeat with a custom output folder.
- [ ] MAN-WORKSHOP-1. Use a new disposable Workshop site. Check the original-ground source records the public Workshop ID and recipe without a player path. Compare the existing site key, matching terrain hash and native marks before and after changing source. Confirm a different terrain cannot silently replace the original.
- [ ] MAN-STAGING-1. Repeat the same checks with the regular plugin when an external loader supports native plugins on 27535554. Record the loader version. Stop if the DLL, ground or stick bindings are missing.

### Calibration, settings and shortcuts

- [ ] EXC-UI. Open Settings > Tracking & Bucket Limiter. Verify Hard and Soft are visible without scrolling. Change the mode, reopen Settings and check persistence. Choose Guidance only this seat and arm the stock excavator on R01. Check GUIDE, manual correction and the inactive limiter message. Switch to PC900 and run EXC-1.
- [ ] CAL-1. On a solo site use Ctrl+F5, confirm no Dirt Town take starts, record rest and both ends, retake a single endpoint, enter zero, reverse an axis and skip a second axis. Save and reload. Check the local profile and JSON. Test a second vehicle version and tool. No automatic control should start.
- [ ] CAL-2. Check Ctrl+F5 recognizes the fixed PC900 bucket without asking for F8. Verify the WA900 mount refreshes without creating a dump. Repeat unmounted and after a tool change. Check that F8 never mixes ranges and that changing seats, multiplayer and game Hold Grade close the panel. Verify guidance-only resets on leaving the seat.
- [ ] MAN-KEYS-1. Retest KEYS-LAYER-1 with a physical keyboard (default Ctrl+End). In full-screen map VIEW toggle the card, middle-drag, refocus the map and toggle twice. Repeat with a window overlapping the card. Record the card staying above the map, pan working and one toggle per press.
- [ ] MAN-KEYS-2. In each edition, stand still with the map open. Choose Change keys and hold W. Check that W appears without moving the player. Release it and cancel without saving. Start again, press Esc and check that listening stops without opening the pause menu. Try switching windows while listening. On return, verify normal movement and Esc work again and the old shortcut is unchanged.

### Roads, pads and native stakes

- [ ] MAN-PASS-R01. Repeat in S&D points. Check the dialog wraps at spaces. Close the map with World on at passes 1, 13 and 12. Verify cyan at +18.84 ft, finished grade and +0.79 ft for the same sampled cut. Toggle each surface separately. Extend an open road near both ends using Place point and Draw, then undo and redo.
- [ ] SDE-BAKE-1. In solo play use Properties > Bake to game stakes on a road beyond the eighth element. Compare code, destination colour and actual count. Cancel and verify the S&D project and game stakes are unchanged. Repeat and confirm. Check both edges, grade grid and one-step undo in Game stakes. Try an ordinary pad, a baked strip, a joined road, eight occupied or locked colours and a spacing conflict. No existing stakes should be replaced.
- [ ] SDE-PAD-1. In S&D, put the start of one road and the end of another inside one pad. Select a pad corner and check both road codes, endpoint numbers and Auto lengths. Join one, then select a non-contact point on the second road to join it. From the pad, select each joined road and compare its length with the preview. Adjust one entrance and detach it. Verify the other stays linked. Repeat with Road curves off and with a short, steep approach. Check that Properties explains each refusal before any edit.
- [ ] MAN-PAD-COPY-1. In solo open S&D points and bake a bend. Switch to Game stakes, File > Import. Check the destination before confirming. Compare a yard and a curved strip with the native grid, including the inside bend. Verify Undo, occupied colours, spacing refusal, and that the source survives. Check the baked colour in an unmodded session after autosave.
- [ ] PATH-UNDO-1. With a connected same-colour branch and mixed widths, delete its end, undo, redo and undo again. Verify the re-planted point keeps the branch, widths and links while the trunk and other colours remain unchanged.
- [ ] LOOP-SEAM-1. On a four-corner Game stakes loop with 15 m automatic radius, move corner 3 so corner 4 nearly doubles back. The Flower Hill example ends at these approximate E/N pairs in order (88.53, -142.25), (99.64, -142.25), (82.54, -152.88), (88.53, -132.79). Inspect the closing edge and bend fits, undo and repeat in reverse order. Check for displaced or crossing edges and invalid fitted radii.
- [ ] MAN-PARTIAL-1. On a disposable four-stake Game stakes road move one stake with the mod, pull that stake with the game tool and stow it. Undo the move, then undo the road and redo once. Verify the missing stake was skipped, only three returned and Redo identifies a partial operation. Compare F8 records at each step.
- [ ] BANK-DEG-1. Enter 12.75 degrees on both sources. Check 0.5 degree nudges, 45 degree limit and manual zero. Reload after autosave. An old 100 percent bank must show 45 degrees.
- [ ] MAP-HEIGHT-1. Open Keys F1. Select two points, raise both, then set both to one height in feet and metres. Undo once per edit. Lower Max undo steps to 2 and check undo and redo in both sources. Restore the previous limit.
- [ ] TAPER-1. Set adjacent Game stakes loop legs to 11 m and 3 m at a straight post. Inspect the taper on each side. On a second road let two banked arcs meet with no straight. Check edge width and smooth bank entry in Profile, Bank Diagram and the overlay. Undo the width edit and compare.

### Editing, multiplayer and performance

- [ ] RAD-1. On foot, tap R to select a gold target and check the turquoise brackets. Hold R or the preset mouse button. Check the eight labels and centre at the current UI scale. Release in Select, return from Delete to Cancel, press Esc during Move and release after scrolling. Check the rebound keyboard shortcut with each preset.
- [ ] RAD-2. On a disposable four-corner loop, target the far corner and walk away. Hover Move. Check the ID, distance, grey old links and gold proposed links. Cancel, then repeat and release. Confirm only the named point moved. Repeat at the same position and check F8 undo depth. Undo once to restore the original. Repeat on an auto-linked road and an S&D road.
- [ ] RAD-3. Equip game Grade Sticks with a target selected. Try R, Mouse3 and Num4/6/8/2/5. Check F8 for grade_sticks_equipped, unchanged coordinates and undo depth. Check Road/Pad while adjusting a native stick. Stow the tool with a key held and check for delayed edits. Pull a moved stake in game and verify a missing-stake undo reports failure.
- [ ] SDE-PANELS-1. Open Layers > Bank diagram on a road with Properties open. Check the default layout in windowed and full screen. Drag, fold, reopen and double-click each header to dock again. Resize the diagram, shrink the map and check that both headers remain reachable and no point moves.
- [ ] MAN-3. Compare host and guest permissions and design state after reconnecting. Keep both perspectives.
- [ ] MAN-4. Compare a large-site map, contours and editing against the previous release on the same machine. Record frame times and any new stalls.

## Deferred release reviews

- [ ] Revisit the [reviews and flagged pictures](signoff/1.0.0.0.md), including the illustrated guide, key changes, migration and rollback, Nexus copy, showcase and GIFs.
- [ ] Run packaged regression and a separate exploratory session. Include the external plugin when a compatible loader is available. Record multiplayer and large-site performance evidence.
- [ ] Review announcement text and links after download verification. Send only with separate authorization.
