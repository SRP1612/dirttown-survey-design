---
name: survey-design-release
description: "Plan, test, prepare and publish releases of the Survey and Design mod for Dirt Town. Use for owner playtests, numbered private betas, volunteer distribution, release status, quick or simple releases, Nexus promotional images, feature freeze, Skydive or fallback test prompts, bug hunts, retests, launch materials, GitHub and Nexus releases, or Discord updates for this mod."
---

# Survey and Design releases

Work in the user's Survey and Design checkout containing `release.bat`, `mod/mod.toml`
and [the release handbook](../../../dev/RELEASING.md). Use the handbook section for
the requested phase. Inspect `git status -sb` and `.\release.bat plan`. Read the current
candidate from the manifest and use its full number wherever `V` appears below.
Keep an existing candidate through repeated preparations. Check for a published tag
before starting a new candidate or resuming an interrupted release.

For public release work use the [local dashboard](../../../dev/RELEASING.md#local-release-dashboard).
Record the exact scanned ZIPs in the private [scan receipt](../../../dev/RELEASING.md#download-scan).
Refresh with `release.bat organize` after a scan, a staging selection or new verification
receipts. Link `dist/Releases/V/index.html` in the handoff. Follow the
[game branch rules](../../../dev/RELEASING.md#game-branches) for all new work.
Maintain public plus only the newest Steam staging build. Check which build is
newest before porting. Stop updating its predecessor and preserve existing files.
Staging publication remains opt-in. Leave read-only requests unchanged.

## Choose the requested phase

**Owner playtests and private betas.** Follow [Private volunteer betas](../../../dev/RELEASING.md#private-volunteer-betas).
The member-facing [#beta-downloads](https://discord.com/channels/1583524194971426859/1585327829040631870) is separate from private tester history. Require owner approval for that exact number and member-wide audience, and review packages for private links and group-only language. If unsuitable, prepare a new numbered beta and repeat owner testing. Direct feedback to public support channels and keep raw evidence private.
For a new snapshot, reconcile the intended threads and working files, then run
`release.bat beta` with current notes. For a named beta, use `release.bat beta --verify B001`
with the actual number and keep the archives unchanged. Use the test-build skill
for authorized installs of the archived edition, normally Complete.
The owner tests first. Keep the build local until the owner approves distributing
that number. Before sharing, follow the [download scan](../../../dev/RELEASING.md#download-scan)
for the exact ZIPs and extracted files. Keep the results private and stop
distribution on a blocked candidate. For an authorized Discord post, attach only the three verified ZIPs,
`START-HERE.txt` and `WHATS-NEW.txt` in the approved beta channel. Keep `SHA256SUMS`
local, including for older betas that store it under `Downloads`. A changed
package gets a new number and another owner test. Volunteers play freely.
Use `beta --inbox` for private upload hints. Keep Discord posts, membership
and public publication separate.

**Release status.** Keep this read-only. Compare the working version and latest local
tag with `dev/nexus.toml`, the release section in `dev/TESTING.md`, `dev/releases/V.toml`
and `dev/signoff/V.md`. Inspect any report, checksums and receipts under
`dist/release-V/`. Distinguish a preflight from a full gate. Flag stale or absent
evidence and identify the remaining blockers. Both `prepare` and `check` rewrite
the packet and sign-off. Run them only for a requested refresh or release work.

**“It's time for a release” or “prepare a release”.** Start local preparation.
Reconcile tags, commits, working changes and player-visible behavior with the changelog
and acceptance cases. Follow the handbook's version rules if a new number is needed.
Intermediate releases normally stay on GitHub. Major and minor releases also target
Nexus, with cumulative notes since its last verified main file. [Refresh the website](#refresh-the-website)
before running `.\release.bat prepare`.
Read the report even on a nonzero exit. Resolve in-scope gaps and return the release
plan, outstanding decisions and testing links. Leave external publication pending.

**“Quick release” or “simple release”.** Prepare locally. Keep normal version and
destination rules. For a new hotfix, patch or minor candidate, follow the
[quick review](../../../dev/RELEASING.md#quick-review), [refresh the website](#refresh-the-website)
and run `.\release.bat quick` instead of `prepare`. The choice persists for that candidate. Major launches retain
full review. Start with the owner's playtest notes, private loop handoffs, run sheets
and retests. Compare the tested build, edition, settings and subsequent diff with
the release scope. Cite the applicable results and list only gaps needing fresh
work. A failed case needs its own disposition. Do not repeat a full tour by default
or infer a waiver. Use the same package, scan, sign-off and automated gate as usual.
Return a short checklist with covered changes, remaining blockers and local previews.
A request to prepare or simplify does not authorize publication.

**Express release.** Follow the [Express workflow](../../../dev/RELEASING.md#express-release)
for an owner-selected minor, patch or hotfix. Use `.\release.bat express` on a
new candidate. Refresh the website and everything visible on Nexus, including
files, gallery and captions. Keep the live Nexus header and main image unchanged,
including any thumbnail or gallery entry used as the primary image. Check both
before and after. The Express rules take precedence over general media, guide
and testing instructions below. Keep required version and compatibility edits,
five ZIPs, smoke tests, scans, public page review and verification. Skip the full
guide update, gameplay cycle and extended regression suite. Leave untested cases open.

“Prepare an Express release” stays local. “Ship an Express release” approves
the candidate for GitHub, Pages and Nexus including the gallery, in one request.
When the Express gate is READY, publish and verify without another approval round.
Keep Discord separate. A request to configure the workflow is never a release.

**Feature freeze.** Record the agreed scope and release date when known. Focus on
stabilization, tests, documentation and media. For a major release, follow all eight
launch checks in the handbook. Review migration from the actual Nexus baseline,
including native game controls and existing designs. Use `.\release.bat build` for the
candidate when ready for packaged tests. Preserve reviewed ZIPs across retries.
Any changed package needs renewed evidence for affected cases and archive review.

For every public release, review all five ZIPs. Include the versioned Simplified Chinese guide
as a separate GitHub asset and, on Nexus releases, a manual download under Optional Files.
Open the extracted PDF, illustrated HTML and bilingual reference. Check the guide version,
screenshots and partial translation notice. Keep the three private beta downloads unchanged.

## Refresh the website

Edit [docs/index.html](../../../docs/index.html) locally during **every public release
preparation**, including GitHub-only patches and hotfixes. Recheck the page if the
scope changes. Preserve independent site edits and corrections made on `site`.

- Update the page title and version labels. Rewrite **What’s new** (`#highlights`)
  from the candidate changelog and verified behavior. Explain what players can do
  or which problem was fixed. A single fix can stand alone. Keep older examples
  only where they still teach the current workflow.
- Check the introduction, walkthroughs, controls, testing status, compatibility,
  upgrade and install advice against the candidate. Update affected text and
  guide links. Label downloads accurately when Nexus still serves an older build.
- Follow the [documentation skill](../survey-design-documentation/SKILL.md#reconcile-screenshots-with-each-update)
  for screenshots, clips and captions. Use reviewed media that shows the change.
  Leave missing views text-only and track them in the shot list.
- Review the rendered local page, links and media. Report the local page link,
  changes and open gaps with the preparation results. Keep publication separate.

## Nexus description

Keep the existing public links at the top of the [Nexus description](../../../dev/nexus/description.bbcode).
Do not include or promote Dropbox links anywhere on Nexus.
Keep the crash course and **What S&D Does** near the top. Show one demo and
collapse the other GIFs. Refresh **What’s New** with a few benefits and a
relevant image each release. Follow with the sections below, then the guides
and bug reporting. Keep file descriptions focused on choosing and installing
one edition. Check the public version names separately from the API file names.
Use the [short Nexus changelog](../../../dev/RELEASING.md#decide-the-channel)
for release highlights and keep full details in CHANGELOG.md.

1. **Installation** — Give short, step-by-step instructions for each edition.
2. **Multiplayer is experimental** — Lead the sync instructions with a prominent
   warning and a personal invitation for feedback. Suggested wording follows.

   > **Multiplayer is still experimental.** I’m still tweaking how sync works,
   > and I’d love any and all feedback. Tell me what worked, what went wrong,
   > or what was confusing. If you played together, what did the host and
   > guests each see?

3. **Manual sync (WIP)** — Explain how to try sharing a design with other players.
   Show how one player exports and sends a `.sdsync` snapshot and how the others
   open it and check what they see.
4. **Auto sync (very WIP)** — Make clear that automatic sync is still highly
   experimental and may fail. Point players back to the manual steps.

Check the steps and control names against the release build. In the Nexus
preview, verify the order, multiplayer warning, feedback invitation and both
WIP labels. Check all Nexus copy and link targets for Dropbox links.

## Promotional images for every Nexus release

Start during preparation, including quick releases and Nexus hotfixes. Skip GitHub-only
and private builds. Follow the [documentation skill](../survey-design-documentation/SKILL.md#nexus-release-story)
and [gallery procedure](../../../dev/RELEASING.md#nexus-promotional-images). Select current
playtest frames for the cumulative highlights before requesting more captures.
Create the versioned gallery file, refresh inline pictures, check the main image
and wide header, and run `.\release.bat preview`. Show the owner the combined local
preview and numbered upload folder, including retained images and missing views.
Review the actual visuals before recording media evidence. Publish gallery changes
only when authorized. Reuse unchanged live entries and verify the result.

## Start release testing

For an approved owner or release run, use the [numbered sheets](../../../dev/checklist/README.md#choose-cases-for-a-recording)
for applicable cases. On return, reconcile the tested edition and build with
the relevant manual, regression, capture and findings lists or private owner
notes. Preserve open checks and keep release sign-off separate. The coordinator
or solo operator refreshes private progress and the local workspace dashboard
after recording the handoff, including partial runs and retests. Verify the
updated links and totals. Prompt generation alone supplies no test results.

Run `.\release.bat playtest` for a fresh packet. Add `--feature road-width` or another
matching ID or phrase to narrow scope. Use one mode per run.

| Request | Mode |
| --- | --- |
| Full regression | No mode flag |
| Find bugs or explore edge cases | `--bughunt` |
| Collect screenshots, feature GIF footage or guide evidence | `--documentation` |
| Verify fixes against recorded failures | `--retest` |

Open the generated assignments and confirm they cover the request. If a feature is
missing, add concrete cases to the candidate's testing section before regenerating.
Each run replaces the current testing files. Preserve distinct copies when asked for
multiple packets. Link the actual files in `dist/release-V/testing/` in the reply.

- For **every Skydive pass**, lead with `short/copy-prompt.html` and link `short/START.md`
  as the plain-text alternative. Start at 01 in a new chat. Copy one message, wait for
  the result, then advance in the same chat. Captures are included. Keep the long
  `skydive-prompt.md` and capture list for reference.
- For custom routes and follow-ups use `dev/release_skydive.py`'s `write` with a
  short output folder and ordered (title, body) pairs. Include setup, capture cues in
  each task, and a final report. Keep every numbered paste under 800 characters.
  Check the generated messages against the requested scope, controls and build.
  Preserve the same format when the user changes assignments mid-pass.
- `agent-prompt.md` is the regular-agent fallback. For an authorized live session follow
  [PLAYTEST.md](../../../dev/PLAYTEST.md) and [SKYDIVE.md](../../../dev/SKYDIVE.md).
- Include `manual-tests.md` and `capture-list.md`. Use one controller on a disposable solo
  site. Leave vehicles, save management, imports, installation and multiplayer to players.

Generating prompts does not run the game. For returned evidence, match build, session
and case IDs. Preserve failures, log findings, and compare new evidence after fixes.
Keep unobserved cases open. Only record an owner waiver when explicitly granted.
Scope waivers to the named version and cases. When multiplayer is waived, describe
it as experimental and ask players what the host and guests see after reconnecting.
Keep deferred findings and their target version separate from verified fixes.
Major launch approvals require an evidence reference on the checked line.

## Live page corrections between releases

For a requested website or Nexus description correction, follow
[Branches between releases](../../../dev/RELEASING.md#branches-between-releases).
Confirm the requested destinations and compare against the live page and
published build. Keep drafts local until publication is authorized.

For Pages, start from the current remote `site` tip, preserve earlier live fixes
and review the exact docs diff for unreleased changes. For Nexus, edit only the
approved fields and preserve existing downloads and media. Verify the rendered
pages and links after publication. Reconcile the source on main so the next
release retains the correction. Leave tags, packages and release status alone.
A page correction does not require `release.bat publish`.

## Ship, verify and announce

For “ship it”, check the intended candidate and destinations. Review the drafts with
`.\release.bat preview` and run `.\release.bat check`.
Confirm the [download scan](../../../dev/RELEASING.md#download-scan) covers the
final archives and extracted files. Repeat it if downloads change. Report blockers and stop
publication unless the full gate is READY. Publish only within explicit authorization
using `.\release.bat publish`. It also moves the `site` branch, which GitHub Pages serves,
to the release commit. Between releases docs stay on main except for authorized live corrections. Bare `--github-only` and `--yes` also invoke publication.
Never use them for a preview or bypass owner decisions.

The tag push repeats the release gate. Check the running command and remote refs
before assuming a quiet push failed. For Nexus releases, follow the
[gallery and download checks](references/nexus.md) before attesting to verification.

Use `.\release.bat verify` on the clean tag. Compare GitHub digests and check Nexus
[uploads, listings and scans](references/nexus.md#verify-the-live-release). No routine ZIP
downloads. Reconcile partial uploads with live state before retrying.
Preview Discord with `.\release.bat discord`. After verification and explicit posting
authorization, choose one delivery method. For approved channel drafts in
`publishing/discord-channels.md`, use the Discord skill and record each message
link in `dist/release-V/discord-receipt.txt`. Skip the single webhook message.
Check the receipt and actual channels before sending or resuming a partial delivery.

Preserve the packet evidence privately. Follow the handbook's closeout steps on
main after verification and announcement. Advance `last_release` only for a
verified Nexus publication. Leave the tag and `site` at the release commit.
Use the recorded baseline without downloading an older Nexus version.

**“Tidy up” and the last closeout step.** Run `.\release.bat tidy`, which only lists. Show the
list and run `tidy --delete` when the owner asked for cleanup or a release closeout. It keeps
the newest five install backups and any older one with the only copy of player data. Leave
other backups, evidence and build folders for the owner to decide.
