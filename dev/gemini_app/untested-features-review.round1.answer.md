# `survey_design` Audit Report (`5caaabc`)

- **Repository**: `survey_design`
- **Commit**: `5caaabc`
- **Bundle timestamp**: `2026-12-15 10:08`
- **Packets covered**: `io-hitch-audit`, `untested-features-review`

## Packet 2: `untested-features-review`

### Concrete defects in untested features

| Severity | Issue | Location | Related `TESTING.md` / `INTERFACES.md` |
| :--- | :--- | :--- | :--- |
| High | `ChangeHeights` exits early on `!std::isfinite(value)`, making the `level && std::isnan(value) ? selection::LevelHeight(batch) : value` fallback unreachable. | `mod/src/survey_design.cpp:3524-3526` | `MS4` |
| High | First-person radial menu continues updating `g_fpTarget` while `g_fpOpen` is true and cancels when `io.WantCaptureMouse` flips `enabled` false (e.g., cursor moving over HUD slip after `MapMouse()` frees the mouse). | `mod/src/survey_design.cpp:3971-4024` | `W2G-1`, `W2G-2`, `W4-03` |
| High | Locked-colour enforcement is bypassed by `UndoRedo`, `BakeRoad`, and `ImportFile` / `StartImport`, and `MapEvent::Radius`/`Bank` omits `lockedN` so it prints `"Bend: select one road stick"` instead of refusing as locked. | `mod/src/survey_design.cpp:1157-1220`, `1976-1978`, `2096-2132`, `3720-3726` | `W4-01`, `dev/INTERFACES.md:37-38` |
| Medium | Multiplayer guests mutate and rewrite `_ramps.txt` because `Update` calls `stretches::MarkEdited` + `SaveStretches()` without checking `!Guest()` (unlike `PruneBends` at `1530`). | `mod/src/survey_design.cpp:2694-2698` | `W3O-21` |
| Medium | Starting an original-ground capture after volumes have already finished (`!g_vol.Running()`) never sets `g_volOrigWait = true`, so original cut/fill does not restart when capture completes. | `mod/src/survey_design.cpp:784-788`, `2484-2514` | `W4-06` |
| Low | `dev/TESTING.md` line 1 still marks first-person controls as `integration pending`, while `FirstPerson` is already called in `OnFrameBody` and `W4-03` treats it as live. | `dev/TESTING.md:1`, `dev/TESTING.md:785`, `mod/src/survey_design.cpp:4105` | `W2G-1..4`, `W4-03` |

### Defect details and fixes

1. **`ChangeHeights` unreachable `LevelHeight` fallback (`mod/src/survey_design.cpp:3524-3526`)**: Current `mapview.h:3406-3408` call sites pass finite values from `selection::LevelHeight(...)`, so those buttons still work, but any caller passing `NAN` to level to the batch default silently no-ops. Fix by checking `if (batch.empty() || (!level && !std::isfinite(value)) || (level && std::isinf(value))) return;`, computing `target`, and verifying `std::isfinite(target)`.
2. **First-person radial retargeting and self-cancellation (`mod/src/survey_design.cpp:3971-4024`)**: Freeze `g_fpTarget` while `g_fpOpen` is true (only verify the stick still exists on `Pick`), and do not let `io.WantCaptureMouse` clear `enabled` once `g_fpOpen` is already open.
3. **Locked-colour bypasses (`mod/src/survey_design.cpp:1157-1220`, `1976-1978`, `2096-2132`, `3720-3726`)**:
   - Check `Locked(w.area)` in `UndoRedo` (or refuse steps touching locked colours).
   - Skip `Locked(a)` in `BakeRoad` when picking an empty colour.
   - Refuse `ImportFile` / `StartImport` if any colour in the share file is locked.
   - Pass `&lockedN` to `BatchSticks` in `MapEvent::Radius` / `MapEvent::Bank` and report the lock refusal when `lockedN > 0`.
4. **Guest `_ramps.txt` writes (`mod/src/survey_design.cpp:2694-2698`)**: Guard `MarkEdited` / `SaveStretches()` with `!Guest()`.
5. **Original-ground capture after volumes finish (`mod/src/survey_design.cpp:784-788`, `2484-2514`)**: Set `if (g_volOn) { g_vol.Cancel(); g_volOrigWait = true; }` when `StartEg` starts a capture (or in `StepVolumes` when `g_egOn` begins, regardless of whether `g_vol.Running()` is still true).

### `dev/INTERFACES.md` contract check

- **Header purity (`dev/INTERFACES.md:12-13`)**: All Wave 1-4 pure logic headers (`selection.h`, `design_tools.h`, `profile.h`, `stretches.h`, `validate.h`, `settings_spec.h`, `fpselect.h`, `map_perf.h`, `volumes.h`, `undo.h`, `ramp.h`) obey the rule and do not touch game memory, settings, or files. Pre-existing low-level headers (`bladehook.h`, `dt_game.h`, `gamefn.h`, `mpowner.h`, `eg.h`, `stakeout.h`) continue to own game/file access.
- **Settings and bindings (`dev/INTERFACES.md:76-84`, `W1G-01..03`)**: `ApplySetting` (`mod/src/survey_design.cpp:3638-3649`) validates/clamps via `settings_spec::ValidateSetting`, calls `ml->SetSetting`, sets `g_nextSettings = 0`, clears `g_vehiclePick` on `"design vehicle"` (`W4-05`), and reports changes via `Say`. `mapview.h` has no in-map key-rebind event yet, so `W1G-03` tests loader-side rebinding reflected through `ml->KeyName` and `settings_spec::NeedsNumLockWarning`.

### Prioritized in-game verification order

1. **First-person radial and suppression (`W2G-1..4`, `W4-03`)** after fixing `g_fpOpen` target freeze and `WantCaptureMouse` cancellation.
2. **Locked colours across all edit paths (`W4-01`)** after closing the `UndoRedo`, `BakeRoad`, `ImportFile`, and `Radius`/`Bank` gaps.
3. **Wave 1-2 batch edits, rollback, and undo/redo (`MS1..8`, `HI1..3`, `W2-1..8`, `W4-02`, `W4-09`)**, focusing on `PlantMany` partial refusal rollback (`mod/src/survey_design.cpp:3578-3588`) and `MoveMany` gap ordering (`3498-3513`).
4. **Volumes, original-ground capture, and `UNFINISHED` (`W4-06`, `W4-07`)**, testing capture started both while volumes are running and after volumes finish.
5. **Profile, stretches, validation, and drop-down toolbar (`W3O-01..04`, `W3O-20..21`, `W3C-01..04`, `DD-1..8`, `W4-04`, `W4-05`, `W4-08`, `W4-10`)**.
