# S&D points in multiplayer release plan

Agreed in outline on 2026-12-21. Record decisions, supported configurations and stage results
here. The [roadmap](ROADMAP.md) summarizes the release scope.

## Goal and release scope

In 1.1, S&D points is the primary design workflow for multiplayer. The host edits the
project, guests browse a read-only copy and pick their own focus, and the crew compares
quantities from the same design and original ground. The project can hold more than eight
elements. Baking exports selected elements to Dirt Town's eight stake colours for Hold Grade.

| Decision | Plan |
|---|---|
| 1.1.0.0 | Host editing, bake picker, work ledger and read-only guest review with comparable ORIGINAL quantities. Minor release on GitHub and Nexus. S&D contour tracking remains solo in 1.1. |
| Guest review fallback | If the bundle misses its gate, explicitly re-scope 1.1 to host design and baked stakes. Update the release notes and test the crew workflow for that scope. |
| Multiplayer tracking | Separate release decision, with 1.2 as the earliest target. Host and guest control share the same gate. |
| Sharing | Use files for 1.1. Evaluate automatic sharing separately. |
| Players | Support up to four players in verified configurations. Treat up to eight with player-count mods as exploratory. |
| Default design source | Reserve changing the product default and deciding the future of Game stakes editing for 2.0. |

## Starting point

- [Survey and Design](../mod/src/survey_design.cpp) uses solo checks for project editing,
  save attachment, source changes and tracking. Save linking follows the game log and uses
  drafts in `pending/`. The host owns the save.
- The [loader SDK](../mod/vendor/sdk/modloader.h) documents `Session` and `Simulator`.
  A seated driver's PC is documented as the machine simulator. The
  [standalone runtime](../mod/standalone/runtime.cpp) implements `Session` and leaves
  `Simulator` unset. Verify behavior in game for each supported edition.
- The SDK also documents file matching for official-format mods. Mixed installs are a
  compatibility question to test, including whether a guest without S&D can use baked stakes.
  The game distributes its own stake edits. S&D has no project transport today.
- Original ground is captured per PC. A late guest can capture ground after digging starts,
  and the existing ORIGINAL calculation can fall back to live ground in gaps.

## Stage 0 · Baseline release and first multiplayer session

Main carries the stakes and S&D copy (#45), radial To ground and the #54–57 fixes. Review
the actual candidate changes against the [release handbook](RELEASING.md) before confirming
the proposed 1.0.0.2 hotfix number. Use the patch channel if the scope calls for changed-workflow
testing.

- [ ] Publish the interim candidate through the normal release process.
- [ ] Record MAN-COPY-1, MAN-CONFLICT-1, MAN-PAUSE-1 and MAN-3 from
  [post-release checks](POST_RELEASE_1.0.md), and MAN-PAD-COPY-1 from [testing](TESTING.md).
  Resolve failures that affect the next stage before using those workflows as a baseline.
- [ ] Run an early two-player check on a disposable site. Record the game build, editions,
  loader version and install combination. Check session role with a host alone and with a
  guest joined. Try the mixed-install configurations we intend to support. Confirm whether
  a guest receives a baked colour and can grade it with native Hold Grade. An existing
  solo bake can supply the test colour before the host bake picker exists.
- [ ] In the same session, use readouts to record local player and simulator before and
  after a seat handoff. Record unsupported or unavailable APIs and their editions.
  Use these results to identify supported install combinations and guide Stage 4.

The interim release and baseline checks are complete when their results are recorded.
Use the two-player findings before committing to the bake picker and tracking scope.

## Stage 1 · Host design, baking and the work ledger

### Permissions and save linking

Audit every solo check, including source restoration and tracking cancellation. Apply
permissions at the operation entry points and recheck them before queued writes or edits.

| Operation | Solo | Host | Guest | Unknown session state |
|---|---|---|---|---|
| Edit or write an S&D project or draft | Confirmed save or draft identity | Confirmed save or draft identity | Read-only | Block |
| Change design source | Local choice | Local choice | Session-local view only | Block source changes |
| Edit native stakes through S&D | Existing edit and lock checks | Existing edit and lock checks | Block | Block |
| Open a Host design bundle | Read-only for preview or testing | Read-only for preview | Read-only | Inspection only, with live session match unverified |
| Control a blade with S&D in 1.1 | Existing solo checks | Off | Off | Off |

Test first save, autosave, Save As into an occupied slot and reload while hosting. Enter
and leave a session with a draft open, then disconnect or change sites during a queued
write. The old write must stay tied to its original save or draft. Verify the guest's own
project, saved source choice and drafts are untouched after joining, importing and leaving.

### Bake picker

Use the same picker from Properties and File > Import. Start with one eligible element
and one explicit colour assignment. List roads and pads with a search and filter. Show
why an unavailable element cannot be baked, including linked transitions the native
format cannot represent. Compare the exported surface with native Hold Grade as part of
the first bake test.

Once the single-element path passes, allow up to eight elements in a batch, with a unique
colour for each. Show locked colours, stake counts and known element and revision assignments.
Confirm replacements by colour and count. Validate the full proposed layout for 0.5 m
spacing conflicts and the 256-stake limit per colour before editing. Recheck the current
layout, locks and edit permissions on confirmation.

Native edits run across frames and can partially succeed. Stop and report the actual
changes if permissions, site identity or the native layout change during the bake, or if
the game refuses an edit. Keep one Ctrl+Z step for the changes actually applied. Undo
must preserve intervening native edits and report anything it cannot safely restore.
Test a stale preview, a partial batch and a native edit before Undo.

### Work ledger

Record colour assignment, bake freshness and completion separately. Record the element
ID, baked revision, colour, date and outcome, including partial bakes. Reflect Undo and
changes made through the native tool so a reused colour does not appear to hold the old
export. A completion record includes the measured revision, COMPLETE percentage,
tolerance, coverage and date. Keep the history when the colour is freed or the design is
revised, and flag completion recorded against an older revision.

The crew workflow is to bake, grade with Hold Grade, measure, mark complete and free the
colour for the next element. Warn when clearing a colour whose baked revision has no
completion record. Keep the ledger with the project and write a readable copy to
`share/` for the crew.

**Stage gate.** The host can design, bake, recover from an interrupted bake, keep the ledger
and reload while hosting. Guest data isolation and solo regression cases pass.

## Stage 2 · Guest review and quantities

### Share bundle

Publish a versioned snapshot to `share/` after a successful project save and after all
bundle inputs are ready. Publish the complete snapshot in one step so readers see a
complete old or new bundle. Include:

- A project or job ID, site key, stable map or recipe identity and version fingerprint.
  Two jobs on the same terrain must remain distinguishable.
- A design revision and its content, including stable element IDs, widths, banks, joins
  and fitting settings.
- The host's original-ground `.dteg` and its identity and coverage information.
- The calculation version and effective settings, including grid spacing, road half
  width, slope reach, cut and fill slopes, tolerance and density where tonnes are shown.
- The work ledger captured with the same snapshot.

A guest copies the snapshot into `import/` and opens **Host design** in read-only mode
for map, overlay, slip, volumes and profile. Each guest picks their own focus. Show the
job and loaded revision. Validate a new copy before replacing the current view. Report
missing, damaged, incompatible and wrong-site bundles. Flag an older revision when a
newer one is known, and show when the host's latest revision is unverified.

### Quantity comparisons

- Shared ORIGINAL uses only the bundled baseline. Show baseline gaps as missing coverage.
  Do not fill gaps with local original ground or current ground.
- Show a short input check code on the slip and Ctrl+B. Derive it from the design
  content, baseline, effective calculation settings and calculation version. Use it to
  compare inputs, then compare the reported totals and coverage separately.
- REMAINING and COMPLETE use current ground. Compare host and guest cut, fill,
  completion percentage and coverage on the same revision after grading stops and both
  clients have settled. Record differences during active grading separately. Set the
  settled-ground comparison thresholds from the evidence and report coverage differences.

First test a copied bundle in a forced guest view in solo. Include wrong jobs on the
same terrain, a changed map recipe, incomplete baseline, interrupted copy and stale
revision. Then repeat the quantity comparison with a real guest, including a late join
after grading starts.

**Stage gate.** Host and guest see the same design and input code, report matching
ORIGINAL totals and coverage, and agree on settled REMAINING and COMPLETE within the
recorded thresholds.

## Stage 3 · Release 1.1

- [ ] Run one end-to-end session on a disposable site. The host saves and publishes the
  design. A real guest opens it and compares ORIGINAL. The crew grades a baked colour
  with Hold Grade. The host measures, marks complete, frees the colour and reloads.
  For a host-and-stakes release, run the same workflow through native stakes and the
  readable ledger, and record the revised scope.
- [ ] Verify the supported packaged editions and install combinations, including the
  four-player configuration. Record game and loader builds, edition, role and evidence.
  List mixed-install support only where the join and Hold Grade checks pass.
- [ ] Complete the minor-release regression, vehicle checks, upgrade from the last Nexus
  version and large-site performance review, including large bundle saves and loads.
- [ ] Update the design-source, multiplayer and quantities guide, README quick start,
  changelog, upgrade notes and known issues. Prepare Nexus media and the Discord draft
  through [the release process](RELEASING.md).

## Stage 4 · Multiplayer tracking release gate

1. **Authority and guidance.** Start with readouts only. Verify the SDK's simulator
   contract for each edition and vehicle path, including handoff, and require a confirmed
   current driver and matching simulator at the point of applying control. Missing
   authority, site or session information keeps control off. Each driver picks their
   own road, pad or approach and sees the target code, loaded revision, vehicle and
   tracking status.
2. **Revision freshness.** A copied file gives a driver a snapshot. With live edits,
   establish the active revision for each armed driver and disarm on a revision change
   or loss of revision confirmation. A frozen crew revision is a separate option that
   needs explicit acceptance criteria for locking, changing revisions and disarming
   drivers before a change. Resolve this before enabling multiplayer control.
3. **Start and release.** The current driver starts explicitly. Manual input, native
   Hold Grade, pause, seat or site change, lost authority, disconnect, and stale or
   unverified revision release control. Resuming, reconnecting or loading a new bundle
   requires a fresh start.
4. **Playtests, two players then four.**
   - [ ] Follow different approaches into one pad, compare targets across transitions,
     swap targets and confirm stopping one driver leaves the other tracking.
   - [ ] Follow the same road, then repeat with a stock and a supported modded dozer.
     Exercise manual release, pause, native Hold Grade and seat handoffs. Capture blade
     command evidence before, during and after release.
   - [ ] Late join, disconnect, lose authority, replace or remove a bundle and change
     the active revision. Confirm neither host nor guest can drive a blade with an old
     target and tracking never resumes automatically.
   - [ ] In a verified mixed-install configuration, a player without S&D grades a baked
     colour with Hold Grade alongside S&D drivers.

**Release gate.** Approve multiplayer blade control once the authority, freshness and
release cases pass with evidence on each supported edition and vehicle path. Record the
supported configurations with the release.

## Later · Automatic sharing and Game stakes editing

Keep automatic sharing outside the 1.1 gate. Evaluate a supported loader or game
transport for bundle updates, late joins and revision confirmation. Record findings in
`dev/research/network_<date>.md`, including compatibility with peers that lack S&D.
Retain the file workflow for groups that use manual sharing.

After crews have used both workflows, decide whether to keep Game stakes editing in the
default UI or move it behind a legacy setting in 2.0. Test migration and recovery of
existing layouts before changing defaults. Game stakes stay visible and readable for
Dirt Town's Grade Sticks and Hold Grade tools.
