# Updating Dirt Town support

Use the exact executable ID. Two different executables can both say 0.2.0. The current
baseline is Steam 27535554, Windows x64, `8bc760ee0dcf`, 34,397,464 bytes.
All three Windows editions also support staging5 27700264, `d92831bb5c11`, 31,951,640 bytes.
See [both game profiles](../mod/src/game_build.h) and [the offline checksums](../mod/tests/plugin_profiles.py).
Standalone selects its HUD, mouse, player and ImGui layout before attaching events.
Complete enables built-in S&D only for these IDs and requires the loader's game
and engine checks. Plugin uses the external loader. S&D rechecks the game in all three.
Keep saved calibrations tied to their original game build.

## What changed on this build

[Complete](../mod/complete/prepare.py) pins veilednet's [Dirt Town Mod Loader 4.1.7](https://github.com/veilednet/DirtTownModLoader/tree/f60fa7cb5d05145b75dde9f7ba62a5d00a8ec115).
It replaces [Community Loader 4.0.8](https://github.com/Fabinext/DirtTownCommunityLoader/tree/26a1d6b7f5e400e5b7af107b31ede269aa162164)
in development builds after B004. Both use the same tick and HUD calls, mouse
compare, R14 site register and position slot 30 for the public build. Upstream
now handles counted lists, the main menu notice and the F10 delivery rules.
F10 defaults to on and an existing opt-out still applies. The on-foot yaw
fallback remains at +0x1190. The render camera still takes priority.

Loader 4.1.7 supports the public build, staging4 27634278 and staging5 27700264
in one source. Both `main` and `beta` use this pin. On an
`mod_loader.ini` that still has the old default comment with `spawner = false`,
it turns F10 on once. A later opt-out stays.

The [integration patch](../mod/complete/loader.patch) now covers built-in
discovery, settings, startup, identity and linking. Build-specific game support
comes from the pinned snapshot. The SDK still exposes API v5. Complete checks
its three SDK headers against the vendored versions before staging. The plugin
uses the external loader. Standalone supplies its own events and never loads plugins.

## When Steam updates

1. From the S&D checkout run `python -I mod/tests/standalone_smoke.py`. It reports
   size, digest and any embedded build IDs before rejecting an unknown image.
   Record the Steam build and branch separately. Keep the known-good binaries,
   source revision and save backup together. A changed hash alone cannot establish support.
2. Compare the upstream tag and commit with the pinned snapshot. Review `src/kit.cpp`
   (LightBuild and PatchLight), `kit_thunks.asm`, `kit_bring.cpp`, `ml_api.cpp` and
   `luau_bridge.cpp`. Check register choice, event call targets, mouse instruction,
   game UI version, collection layout, position, session and ownership independently.
   For a new base, change URL, tag, cache directory and exact commit in `prepare.py`.
   Preserve the upstream MIT notices for the code shipped. Review differences in SDK declarations and patch context.
3. If upstream has no port, keep the pin. Stage a separate build-specific patch
   against that commit after confirming the same sites in the new game. Keep
   optional features off until verified. Fold out the local port once upstream
   covers it. Generated files in `mod/build` get replaced on the next build.
4. Compare [Standalone events](../mod/standalone/runtime.cpp), [site reads](../mod/standalone/site.h)
   and [shared game facts](../mod/src/dt_game.h) with the new profile. Recheck
   terrain, stakes, projection, camera, tool control, native grade and multiplayer
   separately. Update the built-in game ID, fixtures, version references and smoke
   hash together after verification. Unknown builds must stay inactive.
5. For [machine selection](../mod/src/vehicle_switch.h), confirm the game's own
   cycle action still rejects unusable entries before requesting a seat. Verify
   both calls, function signatures, session flag, current player, walker, pending
   request and all three array lengths. An unavailable feature should leave the
   survey tools running. Never copy tables from third-party vehicle plugins.

## Offline checks

Use the same DLLs on both verified images. Pass paths to saved copies as needed.
No Steam branch change is required. With no argument Standalone uses the installed
game or SD_GAME_EXE. Run the second image with the same compiled test host.

~~~powershell
.\mod\build.bat both
.\mod\tests\standalone_smoke.bat "C:/fixtures/public/dirttown.exe"
python -I mod/tests/standalone_smoke.py "C:/fixtures/staging5/dirttown.exe"
python -I mod/tests/plugin_profiles.py "C:/fixtures/public/dirttown.exe" "C:/fixtures/staging5/dirttown.exe"
.\mod\build.bat complete
.\mod\tests\complete_smoke.bat
.\mod\tests\mapview_test.bat
.\mod\tests\playtest_integration.bat
~~~

The smoke host reads non-executable game data and simulates site, UI and machine events.
The profile checks use the real Plugin DLL and the linked embedded S&D entry point with a
mock loader. Complete's separate host tests check discovery, dependencies, duplicate
suppression, wrong sizes and unsupported IDs with its actual version.dll.
Keep gameplay results separate for each build.

## Live checks on a disposable solo save

Repeat with Standalone, the plugin on a compatible loader and Complete, one
installation at a time. Record the edition, game ID and F8 capture for each.
Leave any other switching plugin disabled for these checks.

- [ ] Confirm the log reports both tick and frame support and verified machine
      routines. Complete starts built-in S&D once. Repeat with F10 on and off using the `complete.spawner` checklist case.
- [ ] Park two machines near different test areas. From foot, stow Grade Sticks,
      open Alt+V and enter one. Check camera, steering, position, heading and map.
- [ ] Cycle both ways with Alt+PageDown and Alt+PageUp. Verify wrap, one switch
      per press, and Alt+Home toggling between the last two machines.
- [ ] Switch from a parked machine with S&D tracking armed. Verify it releases
      and the next machine needs explicit arming. Compare F8 machine names and
      `machine_switch` entries with playtest recording enabled.
- [ ] Try the map, a text field, calibration, pause and an empty site. No unwanted
      switch should occur. Check a rebound controller button and return to menu.
      Reload the same site and confirm Alt+Home has forgotten the previous machine.
- [ ] Verify switching refuses both host and guest sessions before any seat request.
