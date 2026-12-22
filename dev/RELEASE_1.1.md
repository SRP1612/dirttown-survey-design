# Survey and Design 1.1.0.0 release checklist

**Feature freeze · 21 December 2026** · Minor release for GitHub and Nexus.
Dirt Town 0.2.0 public build `8bc760ee0dcf`, Steam 27535554.
The changelog date records the freeze. Confirm the date before publication.

## Preparation

- [x] Fetch tags, check the live Nexus listings and compare the working tree with v1.0.0.1. Both main files and both optional files list 1.0.0.1. Leave staging3 alone.
- [x] Freeze the runtime at c1e5fec. Scope includes pad boundaries, road and radial tools, stake conversion, baking, experimental snapshot sharing, View mode, selection, solo machine tools, tracking, recording and Complete on Mod Loader 4.1.1.
- [x] Update the [changelog](../CHANGELOG.md), guide, key card reference, website and Nexus drafts. Check the default bindings, guide links and the live page diff.
- [x] Define [22 release checks](TESTING.md#release-1100-check) and generate the [operator](../dist/release-1.1.0.0/testing/short/copy-prompt.html) and [player](../dist/release-1.1.0.0/testing/manual-tests.md) packets. Verify 8 solo and 14 player cases, plus 26 short messages under 800 characters. Keep the seven earlier [1.0 follow-ups](POST_RELEASE_1.0.md) open until retested. Seated right-click support (#58) is outside this freeze.
- [x] Run 108 development and 31 tools tests, plus the [tool inventory](CHECKLIST.md). The inventory lists scenarios, not pass results.
- [x] Compare all four Nexus 1.0.0.1 archive manifests with the reviewed ZIPs. SHA-256, sizes, categories and cleared scans match. See the local [comparison](../dist/release-1.1.0.0/nexus-baseline.md).
- [ ] Verify actual 1.0.0.1 Nexus downloads. All four direct requests returned HTTP 403. Keep `last_release` at 0.9.3.3 until the downloaded files match. Then pin Standalone 8653281 and Complete 8653284, advance the baseline and regenerate cumulative notes. Check that the release draft no longer repeats 1.0 highlights.

## Owner beta and live testing

- [x] Verify local **B005** (`B005-a5d7fa59-e07b37aeacb9`) with `release.bat beta --verify B005`. The archived source, downloads and all three DLLs passed. The isolated run passed integration, smoke, disposable install, 16,074 map checks and 23 performance checks. B005 matches the frozen runtime. Its guide, media and supporting text predate the latest documentation edits. Keep this archive unchanged.
- [ ] Owner tests Complete first on a copied save. Install only on request from the verified numbered archive. Record the key card number, edition and session. Keep private. Any package change gets a new number and owner test.
- [ ] Check View and Edit, radial placement, labels, notched pads, loop limits, conflict previews, bake and Undo. Include the [earlier live checks](HANDOFF.md#in-game-checks-still-pending).
- [ ] Check native controls, F10 settings, tracking release and rearm, machine switching, Inspector, controller conflicts and the private F8 excerpt. Use the [loader checklist](LOADER_UPDATES.md).
- [ ] Use two PCs for snapshots and reconnects. Compare MATCH and revision after changing only bank, check read-only permissions and wrong-site handling, then try a baked colour with a guest without S&D. Volunteer access requires separate approval for the exact beta.
- [ ] Compare the same large-site route against 1.0.0.1. Record frame times and memory. Log defects and retests against the exact build.

## Release packages and approval

- [x] Build and check four local release ZIPs separately from the beta. Verify archive structure, hashes, DLL identity, the 100-page guide in all three editions and the tools files. Standalone and Complete passed disposable copy and removal checks. See [SHA256SUMS](../dist/release-1.1.0.0/SHA256SUMS).
- [x] Run the [initial gate](../dist/release-1.1.0.0/initial-69b1be61b7aa/full-gate.md). Unit and ZIP checks passed. The initial report predates six image entries and the repackaged guide. Use the [current preflight](../dist/release-1.1.0.0/release-report.md) for preparation status. Repeat the full gate on the final set.
- [ ] Finish guide and media review. Inspect the packaged PDF, new control labels, website, header, gallery and Nexus captions. Leave private footage out of public drafts until cleared. If packaged content changes, rebuild and review the new hashes.
- [ ] Test the exact packages individually on disposable copies, including upgrade, save and reload, rollback and removal. Run the full solo and exploratory tour, player cases and performance comparison. Record evidence in [sign-off](signoff/1.1.0.0.md).
- [ ] Review [publication drafts](../dist/release-1.1.0.0/publishing/), reconcile open work, commit sign-off and run the [full gate](RELEASING.md#build-and-approve) on clean main. No previous waivers carry forward.
- [ ] Obtain approval to publish the named version and destinations. Verify downloads and site after release. Discord needs separate authorization.
