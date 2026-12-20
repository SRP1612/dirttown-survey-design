# Survey and Design

## Rebuilds and feature parity

A request to rebuild S&D covers both the Mod Loader plugin and the standalone
edition unless the user names a narrower scope. Run `.\mod\build.bat both` from
the checkout root, then `.\mod\tests\standalone_smoke.bat` to check both DLLs.
If shared inputs change during compilation, rebuild both from the same source.
Report each result and flag any checks that could not run. Complete is a separate
integrated loader target. A rebuild leaves installation and publication unchanged.

Keep S&D features, fixes, defaults and controls consistent across both editions.
Prefer shared code in `mod/src` and setting definitions in `mod/mod.toml`. When a
change touches host integration, check both runtime paths and test the affected
behavior in each. Document any unavoidable host-specific differences.

## Release work

Use **`$survey-design-release`** for this mod's release planning, status, feature freeze,
Skydive and fallback playtests, evidence review, release media, publication and announcements.
Read the [skill](.agents/skills/survey-design-release/SKILL.md) directly if it isn't listed.
Use the current [release handbook](dev/RELEASING.md) over historical handoff instructions.

- “Release status” is a read-only request. “It's time for a release” starts preparation.
- “Start release testing” generates the Skydive copier, numbered prompts under 800
  characters with captures included, the regular-agent fallback and player checklist.
- “Feature freeze” starts stabilization. “Ship it” runs the final gate and follows the
  user's authorization for the named release and destinations. Discord delivery is separate.

Run `.\release.bat` from this repository root. Preserve ongoing feature work and the chosen
candidate version. Ordinary development and documentation edits do not trigger a release.
