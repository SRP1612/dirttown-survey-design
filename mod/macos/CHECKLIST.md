# Apple Silicon survey checks

Run only on an approved disposable solo site. Record package SHA-256, macOS version, processor, game ID, loader version, screen size and active shortcuts. Keep a private copy of this sheet with observations and screenshots. Mark behavior and UI separately. The simulated host cannot verify rendering or live input.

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
- [ ] **Finish.** Quit normally and restore previous launch options, bindings and test settings. Record any missing evidence. No project files or native stakes should be created by the plugin.
