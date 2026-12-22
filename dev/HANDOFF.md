# Survey and Design handoff · 22 December 2026

**Owner — check Ctrl+End before recording results.** Steam still has **B008 Complete**. **B009 Complete** ran only in disposable clones. The owner’s B009 test is pending. Start with the long-road join below on a disposable solo copy. The owner has control. Keep B009 local.

## Build and release status

| Scope | Verified state |
| --- | --- |
| Public | [1.1.0.0](https://github.com/SRP1612/dirttown-survey-design/releases/tag/v1.1.0.0) on GitHub and Nexus ([verified baseline](nexus.toml)). Tag and Pages `site` at `c566218`. [Full gate and publication](RELEASE_1.1.md), four download hashes and announcement receipts belong to this release. Its [22 waived gameplay checks](signoff/1.1.0.0.md) remain evidence gaps. |
| Source | B009 was built from local `main` at `d9f8073`, 20 commits ahead of `origin/main` (`945d7ae`) at review. No open PR. [Three deferred bake fixes](releases/1.1.0.0.toml) landed in `98a8954`. 1.1.0.1 was their target. No new public candidate has been selected. The manifest still says 1.1.0.0. |
| Steam | `B008-8335336e-e333c82cdfa4`. Installed DLL matches the Complete manifest. For rollback, recover B007 and the 302 backed-up files using the `before-B008-Complete-*` install record under `%LOCALAPPDATA%\SurveyDesign\Backups`. |
| Latest private | `B009-d9f80732-b5666b52f952`. All three B008 fix rounds (warnings, timing and labels) in `914fd56` and the Chinese pilot through `9a6bf54` combined in `133ce18`. Clone DLL and key card confirmed B009 on Dirt Town `8bc760ee0dcf`. |

`release.bat beta --verify` passed for B008 and B009 across all three editions. B009 passed 185 Python tests, 68 native executables (16,544 map checks), integration, migration, smoke and disposable installs. All 336 archived inputs match local main. The separate clean `d9f8073` run of `release_gate.check_tests` passed including AddressSanitizer. The earlier concern about edits during testing is resolved. The full public gate remains outstanding for any new candidate.

## What the playtests established

- **B008, three loops.** Switch to Edit preserved the preview, orange coverage was advisory and the 10° road preview fit 130 stakes. Reversed endpoints gave the same 256 + 10 subdivision preview. Cancel preserved selection. [#68](https://github.com/SRP1612/dirttown-survey-design/issues/68) selected list, [#69](https://github.com/SRP1612/dirttown-survey-design/issues/69) directional selection, [#70](https://github.com/SRP1612/dirttown-survey-design/issues/70) menu placement and [#73](https://github.com/SRP1612/dirttown-survey-design/issues/73) measurement are closed on development evidence, pending publication. #58 is also closed.
- **B009, one loop.** The capacity notice kept 130 intact. The 20° refusal identified 6–7 and suggested 1–5 for 34 stakes. Preview and Cancel worked. Spacing locators showed the offending pairs. Scene attribution matched sampled views. The road label held its position when the coincident pad appeared. Moving labels and the cause of world stutter remain open.
- **Grade retest supersedes the fixture blocker.** Out-of-bounds roads blocked edits in run 2. Run 3 used the corrected project on unchanged B009. The pilot showed Chinese New pad controls. At a fixed position, HERE showed green ON GRADE in both languages. A 1 m change in each direction gave red CUT / 需挖 and blue FILL / 需填 at 3.28 ft. Each Undo restored all 174 points numerically. The older blocked checklist entry concerns the original fixture. Full language behavior remains open.

## In-game checks still pending

Owner checks in priority order. Record edition, beta, steps, expected and observed results privately. Use the corrected project for these example counts.

1. **[#67](https://github.com/SRP1612/dirttown-survey-design/issues/67) and bake safety.** With one free colour, subdivision must refuse without changing stakes. With two, reverse the long-road endpoints, preview 256 + 10, then confirm separately. Check both native grids, spacing and Hold Grade on each side for a continuous join without duplicate stakes. One Undo must restore both colours, unrelated stakes and source. Also double-click Switch to Edit on a notched pad without planting, cancel, compare trim and orange coverage, then plant the 10° road separately and check both banked edges and Undo.
2. **[#66](https://github.com/SRP1612/dirttown-survey-design/issues/66) and performance.** Approach crowded IDs, stop, reveal and select the shared point. Check stable IDs, grades, curve labels and crosshair priority. Compare identical quiet world views with recording off and on, away from dumps. The offline probe fell from 59 jumps to zero in 60 frames.
3. **[#51](https://github.com/SRP1612/dirttown-survey-design/issues/51).** Walk across grade, cancel a Chinese one-corner draft, test narrow tooltips, missing glyph fallback and English restoration with units intact. Check another game language and runtime. Get fluent review of terminology.
4. **[#72](https://github.com/SRP1612/dirttown-survey-design/issues/72).** Register a modded setup without movement, reload and check guidance, centre and tips, override, coverage loss and recovery. Check calibration cancellation, saved response and disarm on attachment changes. [Workshop replay](TESTING.md#offline-workshop-vehicle-suite) covers definitions only. Manual Nexus installs and new presets are separate follow-ups.
5. **Regression and guide evidence.** Check loader notifications, metric and narrow warnings, disabled junction/loop actions, ground versus snap measurement, loop closure with curves off/on, selection move/cancel/Undo/reload and both lower menu corners at scale. Guide editor should review owner captures for the join and selected labels before updating [shots](SCREENSHOTS.md) and changelog.

## Parallel work and release dependencies

- **Multiplayer follow-up.** A host reported a road width edit blocked by the save identification check on 1.1.0.0. Compare the same edit on solo and hosted copies of the save before changing the guard. The trigger remains unconfirmed.
- **Localization** continues on `feature/localization-51`. After B009, `df180fb` fixed pad tooltip wrapping and expanded the [catalog](LOCALIZATION.md) to 26 messages. Both builds and offline checks passed. Review before integration and check both tooltips and the new slip readings in game on a later build.
- **Vehicle design** stays on `prototype/tractor-lowboy`, outside the next release. The scanner and swept paths in `6a8751b` passed offline checks. Test rescan and compare predictions with driving later. Manual design only. No automatic road fixes, widening, steering or machine control. Separate from #72.
- **Integrator and owner** reconcile feedback and intended changes before packaging. Follow [private beta rules](RELEASING.md#private-volunteer-betas). Install archived Complete only on request after backup. A package change needs a new number and owner test. Sharing requires approval for that exact set.
- **Release owner** selects scope and version, refreshes [tests](TESTING.md) and sign-off, and checks fresh installs, upgrades, designs, bindings, imports, rollback and [remaining live cases](FEATURES.md). For [#71](https://github.com/SRP1612/dirttown-survey-design/issues/71), public binaries passed marker inspection. Upgrade from beta, verify the loaded DLL and plain Ctrl+End headings in both sources. Co-op stays experimental pending host/guest revision, permissions and reconnect checks. Repeat the [full gate](RELEASING.md) on final inputs.

[Quick start](../README.md) · [Roadmap](ROADMAP.md) · [Earlier handoffs and release hashes](archive/HANDOFF_HISTORY.md)
