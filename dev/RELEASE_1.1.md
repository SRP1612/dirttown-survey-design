# Survey and Design 1.1.0.0 release checklist

**Feature freeze · 21 December 2026** · Minor release for GitHub and Nexus.
Dirt Town 0.2.0 public build `8bc760ee0dcf`, Steam 27535554.
The changelog date records the freeze. Published 22 December 2026 at `c566218`.

## Preparation

- [x] Fetch tags, check the live Nexus listings and compare the working tree with v1.0.0.1. Both main files and both optional files list 1.0.0.1. Leave staging3 alone.
- [x] Freeze the feature set at c1e5fec. The stabilization changes through B007 are in bcfd39e. Scope includes pad boundaries, road and radial tools, stake conversion, baking, experimental snapshot sharing, View mode, selection, solo machine tools, tracking, recording and Complete on Mod Loader 4.1.1.
- [x] Update the [changelog](../CHANGELOG.md), guide, key card reference, website and Nexus drafts. Check the default bindings, guide links and the live page diff.
- [x] Define [22 release checks](TESTING.md#release-1100-check) and verify the [regression list](../dist/release-1.1.0.0/testing/regression-checklist.md) and [player list](../dist/release-1.1.0.0/testing/manual-tests.md). There are 8 solo cases and 14 player cases. The owner waived the 2 multiplayer cases on 21 December and the other 20 cases on 22 December. Keep the seven earlier [1.0 follow-ups](POST_RELEASE_1.0.md) open until retested. Seated right-click support (#58) is outside this freeze.
- [x] Run 109 development and 31 tools tests, plus the [tool inventory](CHECKLIST.md). The inventory lists scenarios, not pass results.
- [x] Compare all four Nexus 1.0.0.1 archive manifests with the reviewed ZIPs. SHA-256, sizes, categories and cleared scans match. See the local [comparison](../dist/release-1.1.0.0/nexus-baseline.md).
- [x] Verify the four Nexus 1.0.0.1 downloads on 22 December. All SHA-256 values match [sign-off](signoff/1.0.0.1.md) and all ZIP members passed integrity checks. Set `last_release` to 1.0.0.1 and pin Standalone 8653281 and Complete 8653284. Regenerated Nexus and Discord highlights match the reviewed changes since 1.0.0.1.

## Owner beta and live testing

- [x] Verify local **B005** (`B005-a5d7fa59-e07b37aeacb9`) with `release.bat beta --verify B005`. The archived source, downloads and all three DLLs passed. The isolated run passed integration, smoke, disposable install, 16,074 map checks and 23 performance checks. B005 matched the initial freeze. Its guide, media and supporting text predate the latest documentation edits. Keep this archive unchanged.
- [x] Install verified B005 Complete over B004 on 2026-12-21. Back up and verify 259 files. See the [install record](HANDOFF.md#2026-12-21--1100-feature-freeze).
- [x] Review solo Complete B005, B006 and B007 owner sessions. The B007 journal and nine paired captures identified revision B007-9062d728-ffc8fd074f48. All 145 project writes succeeded. The game planted 44 Red stakes and one Undo returned the live count to zero. The post-Undo native file was absent. Keep the full restoration check open.
- [x] Record [three owner-approved deferrals](releases/1.1.0.0.toml) for 1.1.0.1. Clarify the View button, soften the coverage warning and improve fitting through tight bank transitions. Retain the spacing check and the intended bank. No multiplayer evidence was added.
- [-] Check View and Edit, radial placement, labels, notched pads, loop limits, conflict previews, bake and Undo. Include the [earlier live checks](HANDOFF.md#in-game-checks-still-pending). waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] Check native controls, F10 settings, tracking release and rearm, machine switching, Inspector, controller conflicts and the private F8 excerpt. Use the [loader checklist](LOADER_UPDATES.md). waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [-] Multiplayer verification for 1.1.0.0 waived by the owner on 2026-12-21. MAN-SYNC-11 and MAN-COOP-11 remain unverified. Keep sharing experimental. Collect player reports on snapshot revisions, permissions and reconnects. Volunteer access requires separate approval.
- [-] Compare the same large-site route against 1.0.0.1. Record frame times and memory. Log defects and retests against the exact build. waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.

## Release packages and approval

- [x] Build and check four provisional ZIPs separately from the beta. Verify archive structure, hashes, DLL identity, the 100-page guide in all three editions and the tools files. Standalone and Complete passed disposable copy and removal checks. See [SHA256SUMS](../dist/release-1.1.0.0/SHA256SUMS).
- [x] Run the [initial gate](../dist/release-1.1.0.0/initial-69b1be61b7aa/full-gate.md). Unit and ZIP checks passed. The initial report predates six image entries and the repackaged guide. Use the [current report](../dist/release-1.1.0.0/release-report.md) for preparation status. Repeat the full gate on the final set.
- [x] Rebuild all three release DLLs at e97593d with B007 runtime sources, then package the updated guide without changing the DLLs. All four ZIPs match the new checksums. The three editions share the same 106-page guide and key sheet. Standalone and Complete passed disposable install and removal checks.
- [x] Check the [local Nexus preview](../dist/release-1.1.0.0/publishing/nexus-preview.html), the 14 staged gallery images, hero and header. The site copies match the staged images. The two old toolbar shots were removed from the guide and added to the [shot list](SCREENSHOTS.md). Check live assets after publication.
- [x] Finish the guide, keys, testing status, Nexus media and all 16 flagged illustration reviews. Recheck the [new archives](signoff/1.1.0.0.md#reviewed-archives-sha-256). The packaged guide and key sheet changed. The DLLs and Tools ZIP are unchanged.
- [-] Test the exact packages individually on disposable copies, including upgrade, save and reload, rollback and removal. Run the full solo and exploratory tour, player cases and performance comparison. Record evidence in [sign-off](signoff/1.1.0.0.md). waived: Owner waived remaining gameplay checks for 1.1.0.0 on 2026-12-22 after B007 solo testing. No packaged gameplay pass claimed.
- [x] Review [publication drafts](../dist/release-1.1.0.0/publishing/), reconcile open work, commit sign-off and run the [full gate](../dist/release-1.1.0.0/release-report.md) on clean main. Only the recorded 1.1.0.0 exceptions apply.

## Publication order

- [x] Confirm the remote destinations. GitHub lists v1.0.0.1 as latest. Pages serves `site:/docs` at f38c725. Nexus mod 397 has two main files, two optional files and separate staging3. No 1.1.0.0 tag was found.
- [x] Prepare [GitHub notes](../dist/release-1.1.0.0/publishing/github-release.md), [Nexus file descriptions](../dist/release-1.1.0.0/publishing/nexus-files.txt), [page](../dist/release-1.1.0.0/publishing/nexus-description.bbcode), [cumulative notes](../dist/release-1.1.0.0/publishing/nexus-changelog.txt) and [Discord channel drafts](../dist/release-1.1.0.0/publishing/discord-channels.md).
- [x] Check the [Nexus dry run](../dist/release-1.1.0.0/nexus-dry-run.txt) on 22 December. It targets two main and two optional files, the 1.1.0.0 changelog, description and summary. No creates or changes to staging3. Reviewed live assets against the [staged replacements](nexus/B004-highlights-draft.md#media-changeover).
- [x] Owner approved 1.1.0.0 for GitHub, Pages and Nexus. Both gates passed. Verified the tag and four GitHub downloads, 87 Pages files including 12 clips, and the Nexus description, changelog and file listings. Confirmed the new header, dozer thumbnail and 14 captioned gallery images. Nexus puts the thumbnail first. The previous 17 images are hidden and backed up.
- [x] All four 1.1.0.0 scans cleared. The four signed-in website downloads passed ZIP integrity checks and matched the [reviewed SHA-256 values](signoff/1.1.0.0.md#reviewed-archives-sha-256). Ran `release.bat verify` on the clean tag. The two quarantined 1.0.0.0 files remain unchanged.
- [x] Owner approved Discord. Checked for earlier messages and receipts, posted the [announcement](https://discord.com/channels/1583524194971426859/1583525717998706821/1584842093677772955), [downloads](https://discord.com/channels/1583524194971426859/1583525728383664169/1584842025034055720) and [changelog](https://discord.com/channels/1583524194971426859/1583525723103166474/1584842056969494548) once each and saved the receipt. Updated the handoff, feature ledger and verified Nexus baseline.
