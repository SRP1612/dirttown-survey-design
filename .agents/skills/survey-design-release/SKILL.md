---
name: survey-design-release
description: "Plan, test, prepare and publish releases of the Survey and Design mod for Dirt Town. Use for owner playtests, numbered private betas, volunteer distribution, release status, feature freeze, Skydive or fallback test prompts, bug hunts, retests, launch materials, GitHub and Nexus releases, or Discord updates for this mod."
---

# Survey and Design releases

Work in the user's Survey and Design checkout containing `release.bat`, `mod/mod.toml`
and [the release handbook](../../../dev/RELEASING.md). Use the handbook section for
the requested phase. Inspect `git status -sb` and `.\release.bat plan`. Read the current
candidate from the manifest and use its full number wherever `V` appears below.
Keep an existing candidate through repeated preparations. Check for a published tag
before starting a new candidate or resuming an interrupted release.

## Choose the requested phase

**Owner playtests and private betas.** Follow [Private volunteer betas](../../../dev/RELEASING.md#private-volunteer-betas).
For a new snapshot, reconcile the intended threads and working files, then run
`release.bat beta` with current notes. For a named beta, use `release.bat beta --verify B001`
with the actual number and keep the archives unchanged. Use the test-build skill
for authorized installs of the archived edition, normally Complete.
The owner tests first. Keep the build local until the owner approves distributing
that number. Before sharing, follow the [download scan](../../../dev/RELEASING.md#download-scan)
for the exact ZIPs and extracted files. Keep the results private and stop
distribution on a blocked candidate. For an authorized Discord post, attach only the three verified ZIPs,
`START-HERE.txt` and `WHATS-NEW.txt` in private `#beta-builds`. Keep `SHA256SUMS`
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
Nexus, with cumulative notes since its last verified main file. Run `.\release.bat prepare`.
Read the report even on a nonzero exit. Resolve in-scope gaps and return the release
plan, outstanding decisions and testing links. Leave external publication pending.

**Feature freeze.** Record the agreed scope and release date when known. Focus on
stabilization, tests, documentation and media. For a major release, follow all eight
launch checks in the handbook. Review migration from the actual Nexus baseline,
including native game controls and existing designs. Use `.\release.bat build` for the
candidate when ready for packaged tests. Preserve reviewed ZIPs across retries.
Any changed package needs renewed evidence for affected cases and archive review.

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

Use `.\release.bat verify` on the clean tag. Confirm actual downloaded hashes before
attesting to Nexus verification. Reconcile partial uploads with live state before retrying.
Preview Discord with `.\release.bat discord`. After verification and explicit posting
authorization, choose one delivery method. For approved channel drafts in
`publishing/discord-channels.md`, use the Discord skill and record each message
link in `dist/release-V/discord-receipt.txt`. Skip the single webhook message.
Check the receipt and actual channels before sending or resuming a partial delivery.

Preserve the packet evidence privately. Follow the handbook's closeout steps on
main after verification and announcement. Advance `last_release` only for a
download-verified Nexus release. Leave the tag and `site` at the release commit.
Never download the previous Nexus version again once `last_release` records it.

**“Tidy up” and the last closeout step.** Run `.\release.bat tidy`, which only lists. Show the
list and run `tidy --delete` when the owner asked for cleanup or a release closeout. It keeps
the newest five install backups and any older one with the only copy of player data. Leave
other backups, evidence and build folders for the owner to decide.
