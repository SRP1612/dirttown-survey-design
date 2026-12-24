# Survey and Design

## Local workspace coordination

In the DT workspace, follow the parent AGENTS.md and use
`dirt-town-dashboard` at `../.agents/skills/dirt-town-dashboard/SKILL.md` when
present. Check `../dashboard.json` for overlapping work and pending decisions
before substantial changes. Route new requests and checkpoint updates
through the coordinator or solo operator. Keep project records authoritative
and read-only requests unchanged. Standalone checkouts need no dashboard.

## Rebuilds and feature parity

Use [Plan A](dev/RELEASING.md#plan-a) for every build, beta and release.
Include the outcome, evidence, remaining risk and smallest necessary owner
check in the handoff. Ordinary rebuilds default to zero owner tasks.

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

## Owner testing before volunteer access

Use the [numbered beta workflow](dev/RELEASING.md#private-volunteer-betas) for
the owner's playtests. Check work from current threads against the actual
checkout before cutting a beta. When asked to install a named build, verify
and install its archived Complete package by default. Preserve the previous
installation and data. Never rebuild under an existing beta number.

The owner tests first. Keep downloads local until the owner approves that
number for volunteers. Share the same verified packages. A fix starts a new
number and another owner test. Volunteers play freely. Discord posts, tester
membership and public releases each require their own authorization.

## Player documentation

For a full documentation refresh, use the [documentation skill](.agents/skills/survey-design-documentation/SKILL.md).
For each Nexus release, refresh the illustrated highlights from the changelog.
When an update changes what players see, add or reopen affected views in the
[running shot list](dev/SCREENSHOTS.md#running-shot-list). Leave steps with outdated images text-only.
For a Terra map screenshot request, use the [capture loop](.agents/skills/survey-design-terra-capture/SKILL.md).

## Tool checklist and guide captures

For player-facing changes, check the [tool inventory](dev/CHECKLIST.md).
Add or revise the affected [cases](dev/checklist/README.md) with an example,
expected behavior, UI capture and guide destination. Review gestures and
shared actions manually. Run `python -I dev/checklist.py --write` after
catalog changes and `python -I dev/checklist.py` to check for drift.

For an approved playtest, choose one [batch](dev/checklist/RUNS.md) per run
unless the brief specifies cases. Use the [tracked sheet](dev/checklist/README.md#choose-cases-for-a-recording)
for the verified edition and build. Pass its case IDs and UI targets in the
brief. After evidence review or later guide edits, record the decisions and
refresh private progress with `--progress` before handoff. Leave unobserved
checks open. For guide notes from captures use `$survey-design-guide-evidence`
([local skill](.agents/skills/survey-design-guide-evidence/SKILL.md)).
Keep evidence and run results private and specific to the tested build.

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
