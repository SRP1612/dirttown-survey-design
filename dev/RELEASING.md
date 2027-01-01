# Survey and Design release gate

## Start in chat

Use the [Survey and Design release skill](../.agents/skills/survey-design-release/SKILL.md)
by asking in plain language or naming `$survey-design-release`.

| Say | What happens |
| --- | --- |
| “Release status” | Read the current candidate, evidence and last gate report without regenerating files. |
| “Prepare a private beta” | Build and check the next numbered local preview for the owner to test first. |
| “Install B001 so I can test” | Verify the named archive, back up the current installation and data, then install Complete locally unless another edition is specified. |
| “It's time for a release” | Prepare the candidate, refresh the website locally, review scope and return the plan, prompts and blockers. |
| “Quick release” or “simple release” | Prepare a focused candidate using applicable player and loop evidence. Refresh the website locally. Keep publication pending. |
| “Prepare an Express release” | Prepare the five downloads, website and Nexus drafts locally. Skip the gameplay cycle and full guide review. |
| “Ship an Express release” | The owner approves the release scope and public destinations together. Build, check, publish and verify on GitHub, Pages and Nexus. Keep the live header and main image. |
| “Start release testing” | Generate numbered Skydive messages, an offline copier, regular-agent fallback, manual tests and capture list. |
| “Feature freeze” | Focus the agreed scope on stabilization, migration, documentation and launch checks. |
| “Ship it” | Run the final gate and publish only to authorized destinations when ready. Discord posting is separate. |

The prompts can also target one feature, a bug hunt, documentation captures or retests.
Send one message at a time in the same Skydive chat and bring the evidence back for review.

## Plan A

Start every build with one player outcome and a baseline. Compare the actual
checkout and local edits against that baseline. List changed behavior, shared
paths, adjacent regressions, exclusions and the decision this build should
enable. Keep experiments isolated from maintenance candidates.

1. **Development builds.** Agents run relevant unit, fixture and integration
   tests, both edition builds and smoke checks per AGENTS.md. Include Complete
   when targeted. Turn reproducible bugs into regression tests where possible.
   Use simulation for timing and conflicts. Report the limits of each check.
   A routine rebuild needs no owner session.
2. **Live checks.** Use the [focused brief](checklist/README.md#plan-a-brief)
   on the verified edition and build. Inspect existing evidence first. Agents
   handle approved solo routes, capture review, guide updates and retests.
   Combine checks sharing a setup and reuse footage for different observations.
   Keep unapproved or unavailable runs open. Never infer replication from a
   simulator or reuse another binary's results as passes.
3. **Numbered beta.** Consolidate fixes before cutting a number. Preserve the
   owner's first play on every number before sharing. Aim for one 5–10 minute
   route with up to three observations. Give the starting state, actions,
   expected result, stop condition and one decision. Reserve player controls,
   feel and design judgments for the player. Arrange real host/guest checks
   separately when required. Split longer checks and explain why they remain.
4. **Release.** Review the full unfiltered packet against the published
   baseline, including packaging, scanning and the applicable channel gates.
   Widen testing for shared code, data loss, compatibility or multiplayer
   risk. Fix, exclude or explicitly surface unresolved scope before sign-off.
   The brief never replaces required checks, approval or distribution consent.

At handoff record build identity, outcome, agent evidence, failures, gaps,
owner route (or none), and next decision in the existing private record.
Track owner minutes when known, repeated requests and which repeatable
check to automate next. Leave unknown time unknown. No extra owner log.

## Private volunteer betas

Server members may access an owner-approved beta in [#beta-downloads](https://discord.com/channels/1583524194971426859/1585327829040631870). This member-facing channel is separate from the existing private beta channels and their history. Do not expose old private posts, evidence links, or a prior beta merely by changing channel permissions. The owner still tests each numbered beta first and approves that exact number for this wider audience; approval for a private tester group does not by itself approve member-wide distribution.

For the shared points experiment, run `release.bat beta --discord` to prepare the numbered packages locally with the project sharing instructions and instructions for server members. Use the shared points notes with this option. It leaves the game and Discord untouched. The ordinary private group template remains the default.

Before a member-facing post, verify and scan the exact packages, and review all attachments and instructions for private links and audience-specific language. If the archived package contains private material, do not modify it in place: prepare a new numbered beta and repeat owner testing and approval. Include installation, backup and rollback guidance, known issues and a beta warning. Direct public feedback to #bug-reports and #help-and-install, and raw diagnostic files to the public guide's private upload route. Update the channel's current-build notice when a build is posted.

The owner plays each numbered build locally before volunteers get it. Keep
ordinary development rebuilds separate. Preparing a beta leaves Steam unchanged.
Installing one leaves Dropbox, Discord and public releases unchanged.

Volunteers play at their own pace. They can share what worked in `#beta-chat` and
describe one issue per post in the private `#beta-bugs` forum. No assignments,
required uploads or deadlines. Keep internal test plans and release sign-off separate.

### Owner beta series

One coordinator collects the changes planned for each owner beta. Threads can
build and test independently. Before packaging, the coordinator checks that each
planned change is ready in the selected checkout or explicitly deferred with a
reason. Bundle the ready changes and record what the owner should test.

Start a new series for each minor or major feature release, such as 1.3 or 2.0.
Keep patches and hotfixes in the same series. Within a series, number successive
owner betas `23`, `23.1`, `23.2` and so on. The increment is an integer, so
`23.10` follows `23.9`. Record the target release when known.

The series label is also the archive ID. `release.bat beta` cuts the next increment,
such as `B033.1` after `B033`. Add `--new-series` only for the first beta after a
minor or major feature release. The first series starts at `B033`, cut after
1.2.0.0. Preserve all existing IDs and test records. Owner approval applies only to the exact build tested.

### Prepare and verify a private beta

For a requested **stable and staging5 pair**, prepare staging5 first with
`release.bat beta --paired-staging5` on `beta`. Then prepare the matching public
game build with the ordinary command from the public-compatible beta checkout.
Use the same changes and branch-specific notes. The first command keeps its
separate archive in `Beta/staging5/Bnnn` and leaves the next number available
for stable in `Beta/Bnnn`. Add `--paired-staging5` to `--verify Bnnn` for the
staging5 archive. Check the game build and revision before installation.
Keep the two download folders separate. Test and approve each variant separately.

1. **Prepare a new beta.** Use the [beta branch](#point-sharing-stays-in-betas). Check current thread outcomes, other worktrees and the
   actual working files, including untracked sources. Report anything missing.
   Only work present in the selected checkout enters the snapshot. Compare
   `source.zip` with current inputs before claiming an existing beta is up to date.
   Update [the beta notes](beta-notes.md) for this snapshot, or pass `--notes PATH`.
   From this checkout run `release.bat beta`. This takes a private copy of working
   inputs, including uncommitted and untracked source files. It compiles and tests
   the plugin, Standalone and Complete in an isolated temporary folder, including
   the native, integration, smoke and disposable install checks. Keep the numbered
   folders under `%LOCALAPPDATA%\SurveyDesign\Beta` across releases and checkouts.
   The next increment follows the highest local or synced beta. Use one build machine.
   All three private beta ZIPs omit the PDF and link to the online guide.
   From 1.3, the three public mod ZIPs link to a separate versioned English PDF on Pages. Include the generated website PDF in the release commit and scan. Keep earlier numbered ZIPs intact.
2. **Verify an existing beta.** Start here for a named build. Run
   `release.bat beta --verify B001` with the actual number. Review the exact
   editions, START-HERE, notes and private Discord draft. The normal four-part S&D
   version stays unchanged. Match the Ctrl+End heading to the beta notes. New builds
   show the beta number and the first six characters of the base Git commit, for
   example `B035.1 (abcdef)`. Older builds show only the number. Working files can
   differ from that commit, so keep the full revision for support. Each support excerpt and
   optional journal records the number, base commit and source fingerprint. Keep
   `source.zip`, `manifest.json`, drafts, feedback and inbound evidence private.
   Use the [download scan](#download-scan) on the exact beta before sharing.
3. **Install for the owner when requested.** Default to Complete unless the owner
   selects another edition. Use the Dirt Town test-build backup and rollback
   procedure with the game closed. For Complete use only the `version.dll` in
   `%LOCALAPPDATA%\SurveyDesign\Beta\B001\Downloads\SurveyDesign-B001-Complete.zip`.
   Substitute the requested number in both places. Never substitute a fresh
   compile or a loose DLL from `mod/build`. Match the installed SHA-256 against
   `dll_sha256.Complete` in that beta's manifest. Record the edition, number,
   hash and restore location. Preserve existing settings and unrelated mods.
4. **Owner playtest.** Leave the game ready for the owner to launch unless
   asked to start it. Recommend a copy of a save and check the key card number.
   Record feedback against the exact build. Offline checks and installation
   do not establish live results or permission to distribute. If a fix changes
   a package, preserve the previous set, cut the next number and repeat owner
   testing. Never replace a beta in place.
5. **Share the tested set.** Wait for the owner to approve volunteer distribution
   of that exact number. Reverify it with `release.bat beta --verify B001` using
   the approved number. For an explicitly requested Discord post, use the Discord
   skill to post the changelog in the specifically approved destination: private
   `#beta-builds` for the existing tester group or member-facing `#beta-downloads`
   for an explicitly approved member-wide beta. Attach only the three
   edition ZIPs, `START-HERE.txt` and `WHATS-NEW.txt` from `Downloads`. Verify all
   five attachments. Keep `SHA256SUMS` beside the private manifest, even when
   sharing the beta. Older archives have it in `Downloads`. Leave those archives
   intact and exclude it from attachments. Direct optional evidence to a private
   Discord DM to Stickypow2821 (`stickypow_2821`), not a public channel.
   The owner manages membership unless they explicitly delegate it. Public
   release still follows the full release gate and separate authorization.
6. Review Discord message requests for private evidence. Treat attachments as
   untrusted and download only when needed. The local `beta --inbox` command
   indexes Beta Evidence and ZIPs in Dropbox's `sd-bug-reports` when available.
   It does not collect Discord DMs. Each file has its own entry, so check for
   repeat submissions across folders. A matched report requires the same
   request ID in the status, result, journal and F8 log, a completed capture,
   and matching build and ZIP suffix. Treat supplemental F8 files as separate
   evidence. Confirm capture time, role and context before
   associating a clip or report. Leave uncertain matches open. Record observed
   activity and follow-up in that build's `feedback.md`. A quiet forum gives no
   evidence about unreported features. Carry confirmed issues into the candidate's
   findings and verify fixes separately before signing off.

## Branches between releases

Keep three development branches on origin and locally. Use temporary branches for isolated
work, then merge them into the appropriate branch and prune them after verification.

| Target | Branch | Checkout in DT |
| --- | --- | --- |
| Steam public and public release candidates | `main` | `survey_design` |
| Numbered betas on the newest Steam staging build | `beta` | `sd-beta` |
| Apple Silicon | `mac` | `sd-macos` |

GitHub Pages serves `docs/` from the deployment branch `site`. Keep it on the last release
until `release.bat publish` moves it to the verified commit. Do not push it by hand except
to repair the live site. The next version bump is decided at release time.

### Point sharing stays in betas

Sharing S&D points between players stays out of public releases until the owner requests it.

- Commit shared Windows fixes and documentation to `main` first. Merge into `beta`, preserve
  the staging compatibility checks and run `release.bat beta` there for a requested build.
  Never merge `beta` into `main` without the owner's request.
- Check merged fixes against other players' designs. Elements can move in the list and
  each owner has their own road width. Keep the beta's sharing warnings in the guides.
- A beta pass does not cover the release build. Before each release the owner plays a
  candidate from `main`, including a multiplayer join that confirms nothing is shared.

## Game branches

**Support Steam public and at most one staging build, always the newest.**
Owner decision, 28 December 2026. This supersedes the earlier multi-branch workflow.

For a Windows plugin supporting both branches, keep one plugin ZIP per S&D
revision. Run the [two-image check](LOADER_UPDATES.md#offline-checks) on that
DLL and record gameplay results separately for each game build. Standalone
and Complete still require the matching game build. Keep historical archives intact.

- **Before staging work**, check the current Steam branches and build IDs
  ([SteamDB](https://steamdb.info/app/5275590/depots/)). When a newer staging build
  appears, stop updating the previous one immediately. Keep its downloads, source
  and evidence available as history. No more merges, backports, betas or release
  checks for that build. Never wait for its tests to advance the new port.
- **When the target changes**, record the previous verified source and build ID. Port
  `beta` to the newest staging build, even if Steam reused the same branch name. Keep
  the branch name `beta`. Until the new port passes the
  [compatibility checks](LOADER_UPDATES.md#when-steam-updates), describe staging support
  as pending. Each edition must reject unknown executables.
- **Daily work.** Keep staging-specific changes on `beta`. If a shared fix lands there first,
  bring just that fix to `main` and test it before merging back. Review shared changes for
  `mac` separately and verify them with the Mac tests.
- **Releases and hotfixes.** Nexus files target public. Run the full gate with Steam on the
  public build before tagging. A staging pass never stands in for it. Back up saves before
  switching branches.
- **1.4.0.0 release exception (28 December 2026).** The owner selected separate versioned
  downloads for public, staging4 and staging5. Follow the [three-build packet](releases/1.4.0.0-staging.md).
  Keep the six staging files optional and verify them separately from the five base downloads.
  All eleven downloads were published and verified on 28 December. This exception covers 1.4.0.0 only.
- **1.4.0.1 hotfix exception.** The [ten published files](releases/1.4.0.1-staging.md)
  predate the new policy. Keep the existing tag and files unchanged. The final
  staging4 versions are Complete and Plugin 1.4.0.1 and Standalone 1.4.0.0.
- **Other staging builds for players.** Share them only as numbered betas under the
  [private beta rules](#private-volunteer-betas). Add staging files to Nexus only when
  the owner asks for that exact build, as with B033.6. Keep them optional and labelled.
- **Building more than one beta.** Run the gates one after another. A number is claimed only when
  a run finishes, so overlapping runs pick the same one and stop. For a preview build set
  `SD_GAME_EXE` to its saved executable while Steam stays on public.
- **When staging goes public.** Compare the executable SHA-256 with the port. If it matches,
  bring the port into `main`, run the gate and prepare a compatibility release. Otherwise repeat the
  [port checks](LOADER_UPDATES.md#when-steam-updates) first. Drop the old public build after that
  release unless Steam still offers it to players.
- **No game staging build.** Work on `main` alone.

## Command line

Use `release.bat` from the repository root on Windows with Python 3.11+, Git, the existing
MSVC/Windows SDK and loader checkout, Edge or Chrome for the PDF and authenticated GitHub CLI
for publication. With no arguments the command prints an offline plan. Nothing in planning,
testing, building or previewing installs a mod, sends game input or publishes content.

## Local release dashboard

Open [Release downloads](../dist/Releases/index.html) locally. `release.bat organize`
refreshes the current version offline. Preparation, build, preview, check and verify
refresh it automatically. A standalone refresh exits nonzero if any selected download
is missing or held. It never runs a scan, signs off a gate or publishes files.

Use `dist/Releases/<version>/` to find the reviewed copies for a manual upload.
Public contains Standalone and Complete (main) and Plugin (optional). Extras contains
the tools and Chinese guide. Each selected staging build has its own optional folder.
Pick one edition for the player's Steam build. The page links the original Nexus Media,
Publishing and Verification files. Keep this whole workspace private.

- Keep the original ZIPs, drafts and evidence in their existing locations. The gate,
  automated uploads and verification still use those paths. Refreshing removes stale
  generated copies, reuses unchanged files and stops on unrelated files or edits.
- Public and Extras need the complete five-file set matching `SHA256SUMS` and
  `gate-pass.json`. All copied ZIPs also need matching [scan evidence](#download-scan).
  Status labels reflect saved receipts. A local pass cannot verify a Nexus scan.
- Select only the newest staging build when requested using the [game branch rules](#game-branches).
  Put the reviewed files in `dist/release-V/staging/stagingN/`. List only selected ports
  in `dev/releases/V-staging.md`, one lowercase SHA-256, two spaces and
  `survey_design-EDITION-V-stagingN-STEAMBUILD.zip` per line. Use `standalone`,
  `complete` or `plugin`. Omit blocked or retired files, including from the scan receipt.
  Record any retained edition as in the [1.4.0.1 exception](releases/1.4.0.1-staging.md).
  A staging folder or its checksum file alone never selects downloads.
- Previous releases remain linked in place. Preserve older compatibility downloads
  until a verified replacement supports that build. Changing live listings requires
  separate publication scope.

## Decide the channel

Fetch tags before planning. Compare the candidate with the highest local numeric release tag.
The four numbers are major, minor, patch and hotfix. Reset all lower fields on a bump.
Historical three-part releases count as hotfix zero. Staging and beta suffixes are separate builds.

| Change | Example after 0.9.3.3 | Distribution | Additional checks and communications |
| --- | --- | --- | --- |
| Development or docs only | Keep the candidate | Branch or main | Review changed docs, links, image entries and captions. No tag or public announcement. |
| Hotfix | 0.9.3.4 | GitHub | Reproduce the defect and retest adjacent behavior. Brief fix notice. |
| Patch | 0.9.4.0 | GitHub | Exercise changed workflows, update affected docs and captures. Short development update. |
| Minor | 0.10.0.0 | GitHub and Nexus | Full regression, upgrade, vehicle, multiplayer and performance review. Featured announcement with media. |
| Major | 1.0.0.0 | GitHub and Nexus | All minor checks plus full workflow, legacy data, key migration, recovery and launch media review. |

A critical fix to the current Nexus patch line can opt into Nexus with top-level
`nexus_hotfix = true` in `dev/releases/<version>.toml`. Other intermediate builds stay on GitHub.
If the previous tag is already listed on Nexus but its downloads still await verification,
record that tag's number as `nexus_live_base` in the hotfix file. Check the live mod version
and all existing file histories and categories before uploading. Keep `last_release`
unchanged until release verification. A new hotfix still goes through normal Nexus scanning.
Each public release has its own GitHub notes. The Nexus changelog rolls up all dated stable sections
after `last_release` in [nexus.toml](nexus.toml). Its Discord highlights use that same range.
For shorter Nexus notes, summarize that range in `dev/nexus/changelog-<version>.txt`
with one bullet per change. Preview and upload use the same summary. GitHub and Discord
still use the detailed changelog. After closeout, `release.bat preview` refreshes only
the Nexus drafts and local dashboard. Editing a published changelog requires the Nexus
editor. The upload command skips versions already listed.
Do not advance this baseline for a GitHub-only release. Keep staging support and its actual file
version separate in the [Nexus page](nexus/description.bbcode).

## Express release

Use Express only when the owner chooses it for a new minor, patch or hotfix.
Major launches still use full review. Express targets GitHub, Pages and Nexus
even for a patch. A hotfix must match the current Nexus patch line. Keep the
usual version rules, cumulative Nexus notes and five public downloads.

1. Check the intended changes, current tag, live Nexus version and open findings.
   Set a fresh candidate number and dated changelog. Refresh the website, release
   notes, Nexus summary, description, file listings, install steps and links.
   Update version labels and required compatibility, settings and key references
   for packaging. Keep the existing guide content otherwise. Regenerate the
   bundled guides during packaging. Skip the full documentation and translation pass.
2. Run `release.bat express` for local preflight. It records `express = true`
   in `dev/releases/<version>.toml`. Keep that file through the tag push.
   Quick and Express are mutually exclusive. Remove the flag and rerun
   `prepare` to return to normal review before tagging.
3. Refresh inline images, gallery order, captions and highlights using available
   reviewed media. Record the live header and main image IDs or URLs first.
   **Leave both unchanged.** Preserve any gallery entry or thumbnail serving as
   the main image. Run `release.bat preview` and compare the local website,
   listing and numbered upload folder with the live pages. The Express folder
   excludes both protected images. Move a conflicting older draft aside intact.
4. Run `release.bat build`, [scan the downloads](#download-scan) and run
   `release.bat check`. Review the public drafts, media and exact archive hashes.
   Express uses the edition smoke tests in place of the extended suite. It keeps
   automated version, link, package, findings and Git checks. No gameplay sheet,
   separate install tour, guide read-through or Discord draft is required.
   Leave untested work open. Never record an omitted check as passed.
5. Commit the candidate and sign-off. A request to **ship** Express authorizes
   the three destinations and gallery work for that candidate. Once READY,
   run `release.bat publish --yes`, update the gallery in the editor and
   [verify the release](#publish-verify-and-announce), including the unchanged
   artwork. Stop on failures. Preparation alone stays local. Discord is separate.

## Quick review

Use this for an already exercised bug-fix or small feature release. Choose the
version and destinations as usual. Major releases keep the full launch process.
For a new candidate, set the versions, changelog and release checks below, then
use `release.bat quick` (alias `simple`) in place of `prepare`. It performs a local
preflight and sets top-level `quick = true` in `dev/releases/<version>.toml`.
Keep this file with the candidate so the build, check, publication and tag hook
agree. Remove the flag and rerun `prepare` to restore the normal review.

- Compare changes since the last release with recent owner playtests, loop
  handoffs, retests and known findings. For each changed workflow match the
  tested revision or DLL, edition, setup and observed result. Check intervening
  edits. Reuse applicable evidence, including confirmed fixes, without claiming
  an old build tested a new package. Keep private identifiers and raw material
  out of the public sign-off. Reference a short run label or sanitized record.
- Use the version's checks in [TESTING.md](TESTING.md) for the changes and
  adjacent risks. Retest gaps, regressions and affected upgrades, vehicles,
  multiplayer or performance. Keep the standard review for changes with wide or
  uncertain impact. No automatic passes, waivers or new gameplay sessions.
- The `quick-tests` row replaces the general scope, evidence and regression
  reviews and the blanket minor-release tour. Append `evidence:` on that line.
  `quick-docs` groups changed player instructions, compatibility and any planned
  announcement. Keep flagged images, GitHub notes and Nexus checks.
- Build and smoke-test the editions, check installation, scan the exact ZIPs and
  extracted contents, review archive hashes and run the full automated gate.
  A quick preflight cannot authorize publication. Keep sign-off, confirmed
  findings, all chosen release checks and the clean tag requirements intact.

## Nexus promotional images

For **every** Nexus target, including quick releases and opted-in hotfixes, prepare
a versioned set before sign-off. Start with previously reviewed captures and
the [shot list](SCREENSHOTS.md). Follow the [documentation skill](../.agents/skills/survey-design-documentation/SKILL.md#nexus-release-story)
to refresh the illustrated highlights since the last verified Nexus release. Check
the changed work at thumbnail size. Keep strong existing shots when accurate.
Report missing views and leave raw captures and private notes out of the package.

Create `dev/nexus/gallery-<version>.toml` in gallery order. Use filenames from
`docs/images/`, a caption per image and the one-based thumbnail slot. For example

```toml
thumbnail = 1

[[image]]
file = "walk_grade.jpg"
caption = "Walk the route to see where to dig and where to place the fill."
```

Run `release.bat preview` from the checkout. It renders the gallery, thumbnail
choice, main image, header and listing at
`dist/release-<version>/publishing/nexus-preview.html`. It stages numbered copies
in `../Nexus Upload/<version>/` with `hero_main.jpg` and `header_1300x372.jpg`
in `Main and header/`. [Express](#express-release) omits those two copies and
shows a preservation reminder in the preview. Matching files are reused. Preserve conflicting drafts
outside that version folder and preview again. Do not remove earlier releases.
Show the owner the preview and link the staged folder. Check labels, order,
crops, duplicate scenes and inline images against the draft and live gallery.
Record a preview reference after `evidence:` on the `nexus-media` review row.
The gate checks the selection and reopens review if the listing, selection,
captions or pictured assets change. The preview is local. For authorized changes
use the [Nexus procedure](../.agents/skills/survey-design-release/references/nexus.md).

## Major launch sign-off

For 1.0.0.0 and future major releases, `release.bat prepare` lists eight launch checks in
the release plan and [version sign-off](signoff/1.0.0.0.md). These replace overlapping
routine checks. Minor releases, patches and hotfixes keep their usual requirements.

| Check | Evidence to record |
| --- | --- |
| Illustrated guide | Refreshed screenshots, quick-start walkthrough and review of the HTML and packaged PDF |
| Nexus page | Rendered page and live comparison covering features, compatibility, installation and optional files |
| Showcase gallery | Current website and Nexus captures, captions, hero and header |
| Feature GIFs | Filenames and placements of short, readable demonstrations checked at display size |
| Migration guide | Player-facing upgrade instructions from the last Nexus version, including old bindings, native controls, backups, design compatibility and rollback |
| Discord launch | Approved draft, selected media, upgrade advice, compatibility, known issues, links and reporting instructions |
| Regression | Packaged build ID and test record covering existing workflows, save data and new controls |
| Exploratory playtest | Separate bug-hunt session ID, findings and retest evidence, or an explicit record of no findings |

Append `evidence:` and a reference to the **same line** as each checked launch item.
For example, a GIF review could end with `evidence: junction.gif and road-width.gif in the Nexus gallery set`.
The gate reopens a row if the reference is missing. The reviewer inspects the referenced material.
Keep raw captures private. An owner-approved exception still needs `[-]` and `waived: <reason>`.
Use `release.bat playtest --documentation` to plan media and `release.bat playtest --bughunt`
for the exploratory pass. Approve the Discord draft before tagging and send only after verification.

## Prepare a candidate

1. Run `release.bat plan major` or `release.bat plan` to see options. These commands never edit versions.
   Set the candidate in `mod/mod.toml` and `kModVersion` in `mod/src/survey_design.cpp`.
   Start one `## X.Y.Z.W (Unreleased)` section in [CHANGELOG.md](../CHANGELOG.md).
   Put short, important player-facing bullets first. Include compatibility, migration and known issues.
2. Maintain a `## Release X.Y.Z.W check` section in [TESTING.md](TESTING.md).
   Add one item such as `- [ ] ROAD-WIDTH-1. Set 8 m and verify all legs.` per acceptance check.
   Add `Gate: G2, G7` for existing IDs. Reserve `MAN-` for player-only work. Reference prior checks
   only after confirming their results apply to this build. Other historical checks do not block.
3. [Refresh the website](../.agents/skills/survey-design-release/SKILL.md#refresh-the-website)
   for every public candidate, including quick and GitHub-only releases. Edit the
   [homepage](../docs/index.html) and review it locally before preflight. The commands
   check the files but leave the writing to the release operator.
4. Run `release.bat prepare` or the [quick review](#quick-review). This generates the files below and runs the gate without builds,
   archive validation or tests. A nonzero result is normal during development. Inspect the report.
   Reconcile the commit and file list with the cases, including uncommitted edits. The generator
   extracts declared tests and setting changes. It cannot infer complete acceptance criteria from code.
5. At scope freeze, change the heading to `## X.Y.Z.W (YYYY-MM-DD)`. Update README, guide,
   keys and tools docs. Recheck the website and affected media against the final scope.
   Remove the guide preview notice. Track each image in [release_gate.toml](release_gate.toml).
   For a Nexus release, use the [documentation skill](../.agents/skills/survey-design-documentation/SKILL.md#nexus-release-story)
   to replace the previous highlights with the main changes and matching playtest pictures.
   Review the page, gallery, header and main image. Check each image and video URL against the site files.
   Check every game build and loader claim. Mark untested behavior experimental.
   Update **Match your game build** in README and the guide for each release, loader change,
   new Steam build or staging download. Move **(latest)** to the new version and keep the
   older rows. The gate checks both tables. Refresh the shareable version image too.

Generated materials live in `dist/release-<version>/` and can be regenerated. Keep source edits in
the repo. Archive evidence outside this folder. The gate preserves checked items, waiver reasons
and the Notes section of `dev/signoff/<version>.md`.

| Output | Use |
| --- | --- |
| `release-plan.md` | Compare scope, settings, source changes and review obligations |
| `testing/` | Two operator prompts, manual checks, capture list, regression cases and findings summary |
| `documentation/` | Affected pages and pictures to inspect or replace |
| `publishing/` | GitHub notes, Discord draft and, when targeted, Nexus files, changelog and page copy |
| `SHA256SUMS` | Local checksums once all five packages exist |
| `release-report.md` | Last preflight or full gate results |
| `verified.md`, `discord-receipt.txt` | Local post-release evidence. Keep these across retries. |

## Test and document

```bat
release.bat playtest
release.bat playtest --feature road-width
release.bat playtest --bughunt
release.bat playtest --documentation
release.bat playtest --retest
```

A run refreshes the current testing packet. Use `--feature` with a mode to filter case IDs
or text. Use the unfiltered packet for final scope review. Prepare and check regenerate it.
Open `testing/short/copy-prompt.html` locally. Start with 01 in a new Skydive chat with
window access. Choose **Copy prompt**, paste once, wait for the result, then choose **Next**.
Jump to an unfinished task from the menu when resuming. The number of messages follows
the selected scope. Each stays under 800 characters, including numbering and capture cues.
For a long case, send all its parts in order before acting. Use `testing/short/START.md`
or numbered text files when clipboard access is unavailable. Keep `testing/skydive-prompt.md`
and `testing/capture-list.md` for reference. No additional paste is needed.

Give `testing/agent-prompt.md` to a regular agent with repo access for the fallback.
Run only one operator at a time.
See [Skydive](SKYDIVE.md) and [agent-assisted testing](PLAYTEST.md) for setup and evidence.
Use a disposable solo save. Keep vehicle operation, saving, installation, imports and host/guest
tests with players. Neither operator grants approval.

For every failure keep the original session, build, steps and frame or clip ID. Add a
`[[finding]]` entry following the [example](releases/1.0.0.0.toml) for the candidate.
Add a regression test, fix, record the commit, rebuild and run `--retest`. Include the
original evidence and new proof before setting `status = "verified"`. Retests include all
unverified findings. Open findings block the gate until disposition.

| Severity | Resolution |
| --- | --- |
| critical | Verified fix with retest evidence, no waiver |
| high | Verified fix or `status = "deferred"` with `reason` and `approved_by` |
| medium, low, cosmetic | Verified fix or documented deferral with `reason` and follow-up |

Only tick verified cases. An owner exception uses `- [-] ID. ... waived: reason`.
Use the same convention for review rows. Never substitute a waived picture for a previous
verified capture. Keep private data, raw dumps and unreviewed images out of published assets.

## Download scan

For a beta or public candidate, verify the hashes and put copies of the exact
download ZIPs and their extracted contents in a clean staging folder. Scan that
folder with current Microsoft Defender protection. Record the hashes, signature
version, date and outcome with the private checks. Repeat for changed downloads.
A clean local result applies to those bytes and that scanner at that time.

For public releases, copy the generated `Verification/scan-record-template.json`
to `dist/release-V/download-scan.json` alongside the private scan log. Keep it
pending until the Defender scan of ZIPs and extracted contents passes and the
post-scan digests match. Compare each filename and SHA-256 with the actual scan,
remove unscanned entries, and record the signature version in `signature`, the
scan date in `date` (YYYY-MM-DD) and `pass` in `result`. On a failed or superseded
scan mark the receipt `failed` or `pending` and refresh with `release.bat organize`.
Keep the original evidence. Never edit the generated template in place.

If Windows blocks a DLL, stop the affected build or distribution. Check Protection
History and the Defender Operational log for the file, detection and action.
A failed copy alone does not identify the cause. Keep quarantine in place, review
the source and dependencies, and never ask players to turn off protection or add
an exclusion. With the owner's approval, use [Microsoft's software developer
review](https://www.microsoft.com/en-us/wdsi/filesubmission) for a suspected
incorrect detection. Keep private builds and logs local until authorized.

## Build and approve

1. Commit the candidate sources. Run `release.bat build` to compile the plugin and Standalone
   with `mod\build.bat both`, run `standalone_smoke.bat`, then build and smoke-test Complete.
   `package.bat` regenerates the HTML and PDF guide and stages all five ZIPs without installing.
   Packaging, the release gate and GitHub download verification check all three game DLLs
   for the plain `KEYS` and `KEYS - S&D POINTS` headings. A numbered beta label, private
   revision or `BETA.txt` blocks the public package even if the version matches.
   If a local Keys window still shows a beta number, compare the installed DLL hash
   with the DLL inside the verified ZIP and the private beta manifest.
   Check the generated HTML into Git. Run the [download scan](#download-scan).
   Test the editions separately on disposable copies.

   | Download | File in `dist\` | Nexus |
   |---|---|---|
   | Standalone | `survey_design-standalone-<version>.zip` | Main, manual install |
   | Complete | `survey_design-complete-<version>.zip` | Main, manual install, updates the page version |
   | Plugin only | `survey_design-<version>.zip` | Optional, requires a compatible loader |
   | Civil 3D tools | `survey_design-tools-<version>.zip` | Optional |
   | Simplified Chinese guide | `survey_design-guide-zh-CN-<version>.zip` | Optional, manual download |

   The [partial translation](../docs/GUIDE.zh-CN.md) is a separate download on every GitHub release
   and every targeted Nexus release. Check the language and version notes for the candidate.
   Extract the staged ZIP and open the PDF, illustrated HTML and bilingual reference offline.
   Review its hash and scan results with the other archives. Keep the local preview ZIP separate.
   The private beta attachment list stays unchanged.

   Standalone and Complete each contain a single versioned folder with version.dll,
   README.txt (including the DLL checksum) and documentation. Never put version.dll at
   the ZIP root or include installer scripts. Test each manual install and removal with
   `python -I mod\tests\standalone_install.py` and `python -I mod\tests\complete_install.py`.
   Keep preview archives separate. Review the checksums for the whole set.
2. Run `release.bat preview` to regenerate publication text. Review the exact Discord draft,
   links, game and loader requirements and all five ZIP names. For Nexus, use
   `python -I dev\nexus.py diff` for a read-only comparison. The API cannot upload images.
3. Run `release.bat check`. This executes Python and native tests, package checks, documentation
   checks and release-specific sign-off. BLOCKED needs corrections. REVIEW REQUIRED needs
   recorded evidence, review or owner exceptions. A partial run cannot approve publication.
   A changed ZIP set gets a fresh archive review. Recheck impacted cases after any change.
4. Commit the completed sign-off with all five archive hashes, reviewed test record and all remaining
   release changes on main. Preserve the exact ZIPs privately. Repeat check until READY.

## Publish, verify and announce

- `release.bat publish` reuses a READY `check` if the commit, clean working tree and ZIPs are unchanged.
  Otherwise it runs the full gate. The tag push always runs it once more. It confirms, enables the
  pre-push hook, pushes main, `site` and the annotated tag together, publishes GitHub and compares the
  SHA-256 GitHub lists for all five assets with the reviewed files, without downloading them.
  Use the same command after interruption. Existing tags and releases must match.
  Never replace published bytes. Cut a new version for corrections.
- For targeted Nexus releases it previews the upload and asks separately. Keep the API key in
  `NEXUSMODS_API_KEY` or `%USERPROFILE%\.nexusmods_api_key`. Use `python -I dev\nexus.py files`
  to check the file IDs. The first Nexus release after 1.1.0.0 creates one optional manual
  download named **Survey Design Simplified Chinese Guide** and updates the four existing files.
  The `create_after` value must match the verified `last_release`. GitHub-only releases leave
  both values unchanged. On retry, confirm the exact active name, version and category.
  If creation is unavailable, add the missing optional file manually with the reviewed bytes and
  exact name before resuming. After verification replace `create_after` with the returned `file_id`
  in `dev/nexus.toml` alongside the `last_release` update. Leave staging3 separate.
  If the API is unavailable, use `release.bat publish --github-only`
  and upload the same ZIPs, cumulative notes, descriptions and reviewed images manually.
  This defers Nexus verification. On intermediate builds Nexus is skipped automatically.
  `--yes` approves the targeted publication writes. Legacy bare `--github-only` and `--yes`
  also invoke publication. Neither sends Discord.
- Run `release.bat verify` on the clean tag. It compares GitHub digests with the
  reviewed ZIPs. For Nexus check [live listings and scan results](../.agents/skills/survey-design-release/references/nexus.md#verify-the-live-release),
  including all three optional files, and verify the public page and media. No routine
  repeat downloads. For conflicting evidence or a requested audit compare the
  affected ZIP only. Keep unresolved issues open. The local receipt distinguishes
  checks on live listings from checks on actual bytes.
- `release.bat discord` previews the message. Copy it manually into the intended channel or
  set `SURVEY_DESIGN_DISCORD_WEBHOOK` outside the repo and run `release.bat discord --send`.
  The [Discord webhook](https://docs.discord.com/developers/resources/webhook) path requires
  verification and interactive confirmation. It disables mentions and records a receipt.
  If delivery is uncertain, inspect the channel before clearing an unconfirmed receipt.
  A receipt is local to one checkout. Check for manual posts and other operators first.
- After announcement, record URLs, hashes, evidence and deferred work in [HANDOFF.md](HANDOFF.md)
  and update [FEATURES.md](FEATURES.md). Advance `last_release` only after verified Nexus
  publication, in a follow-up commit. Keep the released tag unchanged. Do this for every Nexus release.
  The next release trusts the recorded baseline without fetching the old ZIPs.
- Last, run `release.bat tidy` and review the list, then `release.bat tidy --delete`. It removes day-old
  guide PDF and test folders from Temp, plus copies of the release ZIPs in Downloads and
  `%LOCALAPPDATA%\SurveyDesign\Release` that match the signed-off, verified set in `dist/`. It keeps the
  newest five `before-*` install backups, plus any older one with the only copy of a save, project, design,
  ground capture or journal. Other backups, evidence, betas, `mod/build` and `dist/` are never touched.
