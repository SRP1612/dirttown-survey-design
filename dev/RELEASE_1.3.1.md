# Survey and Design 1.3.1.0 feature freeze

Frozen 25 December 2026 at `f637e0499431adb65bb5e3c04e29054749b23b57` on the public game line following v1.3.0.0. The [changelog](../CHANGELOG.md) date records the freeze. Publication timing remains open.

## Scope

The source at the freeze commit defines the feature set. It includes one-sided road widths, radius labels, bake previews, on-foot edits, vehicle markers, map layers, stock dozer handover, limiter controls, calibration and equipment updates, guest edit safeguards, road rendering, controller recovery, project and map performance work, and diagnostic capture changes.

Keep drainage, crowned road sections, implement markers, the separate grader start button, later road editor changes and staging-only work out of this patch. Operations remains a separate product.

Limit subsequent changes to fixes for this scope, compatibility, tests, documentation, media and packaging. Record each fix and repeat the affected checks. Preserve older project copies before saving uneven widths.

## Stabilization

- [ ] Review [acceptance checks](TESTING.md#release-1310-check) against the final changes and reconcile open findings. Keep multiplayer experimental and distinguish simulations from host and guest observations.
- [ ] Review the upgrade instructions, guides, controls, website, download listings and media. Recheck live versions before release preparation.
- [ ] Confirm the release workflow and destinations. A standard patch targets GitHub. Express also covers Pages and Nexus if selected.
- [ ] Build, inspect and scan all five final archives and extracted files. Verify hashes, edition smoke tests and the applicable full gate before publication approval.
