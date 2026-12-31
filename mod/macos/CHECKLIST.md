# Apple Silicon survey checks

Use a disposable solo site. If time is short, try the [small pad walkthrough](README.md#survey-a-small-pad) and save it to an empty slot. A screenshot and any error text are useful even if you stop early. Stop on a crash, unexpected edits, a build mismatch or blocked verification. Record package SHA-256, macOS version, processor, game ID, loader version and screen size. Keep a private copy of this sheet. Mark behavior and UI separately. A simulated frame cannot verify live input or the game display.

## M001 · Survey card

- [ ] **Start.** Verify the native arm64 library with the commands in [Try the survey](README.md#try-the-survey). Look for one survey_mac initialization, the expected game ID and available Fleet Surface in the loader log. Check the menu and paused screen for stray readings.
- [ ] **Ground.** Stand on known flat ground. At X 64, Z 70 on a 30 m plane with zero offsets, expect E 64.000, N -70.000 and Elev 30.000. Compare with the raw coordinate log after setting a reference. Confirm the avatar's height does not change Elev.
- [ ] **Controls.** Hide and restore with Ctrl+Shift+S. Check Ctrl+Home on a keyboard with Home. Hold a key briefly to check for repeat toggles. Rebind a shortcut and check the chip and the original key. Confirm the normal game controls remain usable.
- [ ] **Units.** Switch to feet and back with Ctrl+Shift+U. Expect 98.425 ft for 30 m. With nonzero origin offsets, verify E = X + east origin and N = north origin - Z before conversion. Restore the original INI.
- [ ] **Capture.** Save the metric and feet pair at the same position. Include the entire card and any overlapping HUD. Check narrow windows and Retina scaling. Destination is [Try the survey](README.md#try-the-survey).

## M002 · Measurement and grade

- [ ] **Reference.** Press Ctrl+Shift+R and Ctrl+Shift+G at the same point with target set to here. Expect zero run and rise, an undefined grade and ON GRADE. With a 3 m by 4 m horizontal offset and 0.5 m rise, expect 5.00 m run, +10% and CUT 0.500 m. Reverse the height difference and expect -10% and FILL 0.500 m.
- [ ] **Target.** Set the INI target to 29.5 and press Ctrl+Shift+G at ground 30.000. Expect CUT 0.500 m. Check the 3 cm tolerance, a replacement reference and feet conversion. Try an invalid value and verify the previous target survives. Restore here.
- [ ] **Clear.** Press Ctrl+Shift+X while hidden, then show the card. Expect neither measurement. Set both again and check after leaving the site and starting another. Report stale or unexpectedly cleared values, including pause duration.
- [ ] **Unavailable data.** In the simulated host deny the surface query, omit the height flag and supply a non-finite value. Expect no elevation, grade or cut/fill until valid terrain returns. A missing player hides the card.
- [ ] **Capture.** Save corresponding cut and fill views, including run, rise, grade, target, units and shortcuts. Check wrapping and legibility. Destination is [Try the survey](README.md#try-the-survey).

## M003 through M007 · Field survey

- [ ] **M003.** Record four corners with Ctrl+Shift+P. Try recording twice without moving. Open the map with Ctrl+Shift+M. Verify the point count, list, selection, Remove and Undo.
- [ ] **M004.** Pan, zoom and fit. Check the north arrow, white player ring and selected point. Capture the full layout. Close the map and check that the camera works again.
- [ ] **M006.** Close the boundary, verify length and area, then walk towards a selected point and a line. Check signed offsets, nearest leg and diminishing distance. No stakes should appear in the game.
- [ ] **M007.** Set a level below flat ground and estimate. Expect cut. Raise it above ground and expect fill. Compare to area times height difference. Capture the results. Check metres and feet.
- [ ] **M005.** Choose an empty slot. Save, choose New, cancel once, then confirm. Load the same slot on the same site. Check the point order, closure and design. Repeat after restarting if convenient. The estimate must be recalculated.

## M008 through M012 · Design and exchange

- [ ] **M008.** Name a point Outlet, edit its elevation, apply, undo and try again. Verify the label and values after saving and reloading a fresh slot. Try a duplicate position. Expect no change.
- [ ] **M009.** Select Outlet beyond P1. Set a 2% fall on Pad. Check the slope signs, cut and fill and the HUD inside the boundary with no temporary target. Capture the design and estimate.
- [ ] **M010.** Scan terrain with varying heights. Change interval, toggle shading and pan. Capture the labelled contours and elevation range. Note any stalls.
- [ ] **M011.** Save your pad first. Create a new open road or try the included example. Capture the edges and station readings. Verify the offset changes sign when crossing the centreline.
- [ ] **M012.** Follow [the example import](README.md#exchange-one-feature-with-windows). Check 35 m length, 6 m width and 5% first leg. Export to a free slot and try the same export twice. The second should leave the original intact. If Windows is available, check the file in S&D points mode on the same map.
- [ ] **Finish.** Quit normally and restore previous launch options, bindings and settings. Note any mouse, camera, pause or shortcut problems. If the card or map never appeared, share only relevant survey_mac entries from mods/modloader.log after removing personal paths.
