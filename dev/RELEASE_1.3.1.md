# Survey and Design 1.3.1.0 feature freeze

Frozen 25 December 2026 at `f637e0499431adb65bb5e3c04e29054749b23b57` on the public game line following v1.3.0.0. The [changelog](../CHANGELOG.md) date records the freeze. Publication timing remains open.

## Scope

The freeze commit is the baseline. It includes one-sided road widths, radius labels, bake previews, on-foot edits, vehicle markers, map layers, stock dozer handover, limiter controls, calibration and equipment updates, guest edit safeguards, road rendering, controller recovery, project and map performance work, and diagnostic capture changes.

### Required additions agreed on 25 December

Hold 1.3.1.0 until both features are integrated. The baseline lacks both, so its test results cover neither addition. This scope applies to every release workflow, including Express.

Both are now on `release/1.3.1.0` (DT-0419). Focused offline tests passed with simulated input. The boxes stay open until the full suites, both edition builds, smoke tests and a numbered beta with physical joysticks are checked.

- [ ] **Pad contour tracking.** Allow tracking directly on a selected S&D pad without creating a road. Follow the pad surface inside its boundary, handle coverage loss safely and preserve road and joined-surface tracking.
- [ ] **Bindings for every S&D action.** Include map, panel and radial actions in the searchable controls list. Support joystick buttons alongside keyboard and mouse input. Keep map help and Ctrl+End consistent with saved bindings, including minimap zoom.
- [ ] Verify the two changes together. Bind tracking to a joystick button, use it with a standalone pad and confirm that context restrictions, manual override and road tracking still work. Update the changelog, controls reference and guides against the integrated code.

## Remaining boundaries

Keep drainage, crowned road sections, implement markers, the separate grader start button, later road editor changes and staging-only work out of this patch. Operations remains a separate product.

Limit subsequent changes to fixes for this scope, compatibility, tests, documentation, media and packaging. Record each fix and repeat the affected checks. Preserve older project copies before saving uneven widths.

## Stabilization

- [ ] Review [acceptance checks](TESTING.md#release-1310-check) against the final changes and reconcile open findings. Keep multiplayer experimental and distinguish simulations from host and guest observations.
- [ ] Review the upgrade instructions, guides, controls, website, download listings and media. Recheck live versions before release preparation.
- [ ] Confirm the release workflow and destinations. A standard patch targets GitHub. Express also covers Pages and Nexus if selected.
- [ ] Build, inspect and scan all five final archives and extracted files. Verify hashes, edition smoke tests and the applicable full gate before publication approval.
