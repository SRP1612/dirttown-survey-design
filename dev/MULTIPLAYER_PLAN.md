# S&D points in multiplayer release plan

Agreed in outline on 2026-12-21. Record decisions, supported configurations and stage results
here. The [roadmap](ROADMAP.md) summarizes the release scope.

## Major feature · Multiplayer crew coordination

**High priority · 23 December 2026 · Cross-project plan.** Start with an offline rehearsal. The host changes a road while one guest reviews it, another joins late and a third reconnects. Can each operator tell which design and original survey they have? Can the crew identify a difference before grading? S&D owns the design, geometry, original ground, bake history and measurement. Operations owns assignments, inspection workflow and route review. Both tools must remain usable independently.

| Stage | Deliverable | Evidence required |
| --- | --- | --- |
| 1. Simulated crew | Run independent guests against one host. Vary latency, disconnection, slot reuse, app presence and survey size. | Each supported guest reaches the current design and rules. A silent guest receives no unsolicited design. Measure recovery and data volume separately from Steam performance. |
| 2. Surface and quantities | Compare stations, offsets, transitions, widths, grades, banks, loops and pad edges. | Shared ORIGINAL inputs give equal cut, fill and coverage in common units. Exclude survey gaps. Compare live REMAINING only after a synchronized refresh. |
| 3. Permissions and saves | Exercise all eight colours, guest entry points, autosave, Save As, role changes, interrupted bake and Undo. | Reject unauthorized edits and queued writes. Preserve the guest's own settings, drafts and saves. Undo only the host changes actually applied. |
| 4. Diagnosis | Compare paired F8 excerpts offline and review the result in Operations. Later expose connection, revision, transfer and role readouts in game. | Identify the first differing inputs. Missing or stale evidence cannot establish agreement. A saved report cannot grant permissions. |
| 5. Guidance | Compare driver, seat, simulator, machine, site and revision as readouts only. | Lose eligibility on any uncertain input. Test independent operators and explicit restart. Keep the existing multiplayer control gate. |
| 6. Work history | Connect the bake and measurement ledger to Operations assignments after the handoff is tested. | Keep revision, colour reuse, inspection and completion distinct. Preserve history across edits and reloads. |
| 7. Live crew | Start with two PCs, then four. Keep larger crews exploratory. | Record both builds, editions, mixed installs, real delivery, native terrain, Hold Grade, seat handoffs and latency. Treat each untested configuration as unverified. |

**Offline comparison v1.** Select one host and one guest excerpt from the same intended checkpoint. Emit a JSON object with exactly `schema` set to `dirt-town.crew-comparison.v1` and `checks` containing exactly `game_build`, `mod_version`, `revision`, `stakes`, `settings`, `overrides`, `geometry` and `ground`. Each value is `match`, `different` or `unknown`. Missing inputs are unknown. Revision refers to the shared design revision, never the source commit. Require a guest overlay for design agreement and shared host ground for ground agreement. No identities, raw hashes, paths, timestamps or log text leave the comparison. This cannot establish a common session, current authority, individual setting values or live compatibility.

### Crew Lab for solo development

Crew Lab (DT-0206) offers two modes in one S&D development build. **S&D host** runs three independent guests through the [wire protocol](../mod/src/sync_wire.h). The [solo publisher](../mod/src/crew_lab_runtime.h) samples live Game stakes and S&D settings. **Vanilla host** models ordinary stake requests and the copies that players might receive. Both modes leave the game in solo play. The lab has no Steam connection, saved settings, simulated machine control or Operations export.

From the S&D checkout run `python -I dev/crew_lab.py`. The [builder](crew_lab.py) copies the current working sources to a temporary folder, runs the guest and integration tests, and smoke-tests the plugin and standalone editions. After the checks pass it places both development DLLs under `mod/build/crew-lab/<source hash>/`. Ordinary builds omit the panel. The command leaves Steam untouched. These local development artifacts have no beta number.

**Rehearsal on a disposable solo site with the development panel available**

1. Select Game stakes and use an existing road. Press **Ctrl+Shift+F9** to open **S&D Crew Lab**. Wait for a host revision. A blank layout, an import or a clear in progress withholds the design.
2. Join Guest 1 with zero delay and Guest 2 with 500 ms one-way delay. Compare the revisions, default road width and bank. Hover a revision for the stake layout and geometry identifiers. **Match** compares the delivered design with the host publication. It cannot establish that a second game drew the same road.
3. Pause Guest 2, edit the road and join Guest 3 late. Expect Guests 1 and 3 to reach the new revision while Guest 2 retains a stale view. Resume Guest 2 to start a fresh handshake. Leave and rejoin a guest to clear its previous data and byte count.
4. Choose **Override in simulation**, enable **Enforce** and remove Guest 2's access to Red. Compare the outgoing checkbox with each guest's last receipt. **Reset to host** discards overrides. The baseline comes from the named save's rules file at opening, the matching Group owners panel when open, or labelled lab defaults. Changes in the lab never write permissions.
5. Close the panel to clear the simulation. Changing saves, entering multiplayer or losing session support also closes it. A solo F8 capture must still report solo.

**Limits.** The S&D host verifies receipt of an original survey separately from the design. To bound work on the game frame, it omits grids above 262,144 samples and attachments over 2 MiB. Simulated delay applies independently in each direction. Test real delivery, shared terrain, authority and handoffs with actual players.

### Vanilla host rehearsal

Select **Stake requests** to open the [eight-colour host](../mod/src/crew_lab_edits.h). Choose a colour, plant a stake, change its height, switch between road and pad, then pull it. Compare the host, designer and two observers. Sliders set one-way delays in milliseconds. **Refuse next** discards one request. **Miss copies** skips new deliveries to that peer. Clear it and reconnect to read all colours again. **Reset edits** starts an empty site. This panel uses synthetic stakes and stays separate from the sample bake below.

#### Run the guest editor offline

The [test runner](crew_guest_edits.py) uses the guest editor in the current checkout by default. To test the historical guest editor, create a separate checkout at `archive/vehicle-symbols-B033.5` and pass its path with `--guest`. It needs the Windows native test dependencies, generated shader headers and ImGui objects from the integration tests. It compiles temporary test executables and leaves the original policy unchanged.

```powershell
python -I dev/crew_guest_edits.py
python -I dev/crew_guest_edits.py --disabled --ui
```

The [driver](../mod/tests/crew_guest_edits.cpp) feeds the guest editor simulated game buffers, a clock and a request callback. It checks the returned stakes, IDs, modes, heights, empty-colour imports, local geometry, history and interrupted work. Compare each peer after delivery settles. A refusal or late copy may leave part of a batch on the host. Check an interrupted move for duplicates and an interrupted split for a missing stake. The host cannot commit those operations as one transaction in this model.

Use `--ui` to include the guest map and radial tests. Use `--disabled` to check the developer switch in the temporary copy. These offline checks cannot establish actual game acceptance, replication, persistence or Hold Grade.

#### Rehearse a single pad

On a disposable solo site with the development build, open **Ctrl+Shift+F9 → Vanilla host**. Keep **Sample bend** for a reproducible 38-stake road, or use **Copy first road** to freeze the first available Game stakes road with curves. The copy uses the current widths, banking and unavailable colours. The [model](../mod/src/crew_lab_vanilla.h) computes a single pad with the normal bake and geometry checks. It uses synthetic IDs, a 0.5 m gap and an otherwise empty test area. It never calls the game’s stake tool. Copy again after changing a road.

1. Set one-way delays for the designer and two observers. Choose **Normal delivery** and **Simulate bake**. Watch the first stake return to the designer before another request leaves. The designer checks the whole colour after each placement and requests pad mode last. **All copies match** requires every connected copy to agree with the design, all three peers online and all deliveries complete.
2. Choose **Observer 2 misses the bake** and repeat. Compare the host with the stale observer before touching the height. Try **Raise 2 cm** and **Restore height**. Repeat using **Disconnect** and **Reconnect** instead. Rejoining discards old deliveries and reads the current host colour.
3. Try **Refuse last stake**, **Refuse pad mode** and **Stop after first request**. A height change cannot supply the missing work. Restore the height and choose **Retry missing** after delivery settles. The model injects each refusal once. Disconnecting the designer stops new requests. Reconnect and check the returned copy before retrying. **Private design only** keeps the target local and sends nothing.
4. Try **All eight colours occupied**. Expect zero requests. For **Foreign stake during bake** and **Two guests claim one colour**, expect a partial road and a conflict. In the second case Observer 1 models the rival guest. Both claimants should see the merge. Retry and height changes stay disabled. The lab never clears a colour or removes another player's stakes.
5. **Reset trial** clears the simulated copies, requests and replies. Changing scenario or replacing the road also resets the trial. Switching back to **S&D host** discards the vanilla trial. Closing the panel or leaving the solo save clears both modes.

The [offline checks](../mod/tests/crew_lab_test.cpp) exercise nine scenarios at four delay settings. Modeled refusals are visible in the lab even if a real guest gets no response. A matching returned stake cannot prove authorship or reserve a colour. A competing placement can still arrive between the last check and the mode change. Keep the small native trial (DT-0242), two-PC replication, vanilla Hold Grade and save persistence (DT-0260) separate from these results.

### Rehearse and compare

The following tests use synthetic data and no game session. From the S&D checkout, run each native case with `mod\tests\run_tests.bat` followed by its name.

- [crew_sync_test](../mod/tests/crew_sync_test.cpp) exercises an active guest, a late joiner, a guest reconnecting during a survey and a silent peer. Rotate permissions on all eight colours and check that each guest receives the new rules without restarting the survey.
- [crew_surface_test](../mod/tests/crew_surface_test.cpp) rebuilds the host and guest surfaces separately from differently ordered stakes. It checks bank, runoff, width and vertical transitions, a loop seam, road cut and fill, and a pad with a gap in the host survey. Sixteen surveyed square metres at two metres of fill give 32 m³. The eight missing square metres stay unknown even when a guest has local ground. Both fixtures use synthetic geometry identifiers.
- Run `mod\tests\playtest_integration.bat` for [guest save isolation](../mod/tests/crew_save_isolation.h). Rejoin in another player slot and follow Save As into occupied and empty slots. The guest must preserve local projects, source choices, drafts, banks and owner rules, including any cached owner table. Hosts must still be able to carry their rules into a new save.

Operations can bind a work area to the [host measurement](#host-inspection-interchange-v2) and check it before accepting an inspection. The comparison summary below deliberately omits the area identifiers.

Choose host and guest F8 captures from the same checkpoint. Wait for both S&D log attachments to finish. Use a ZIP or a plain UTF-8 `survey_design.log` excerpt for each side. Keep the originals private. With Python 3.10 or later, run this from the S&D checkout.

```powershell
python -I dev/compare_crew.py host.zip guest.zip
$comparison = python -I dev/compare_crew.py host.zip guest.zip --json
if ($LASTEXITCODE -eq 0) { $comparison | Set-Content -Encoding utf8 crew.json }
```

Use the newly written summary only after a successful comparison. Exit 0 means the pair was readable, including differences and unknowns. Exit 2 indicates invalid, ambiguous or reversed inputs. Review each guest separately. If the overlay is missing or the survey is local, obtain fresh evidence before comparing quantities. The checks identify categories of differences. They cannot reconstruct individual bank angles or prove identical cut and fill totals.

Open the summary in Operations or run its crew review command. Run `python -I dev/test_compare_crew.py` for synthetic comparisons. The numbered stages below retain the earlier release outline and its acceptance cases. The current [player guide](../docs/GUIDE.md#multiplayer) describes available Game stakes sharing. This feature has no assigned release number.

## Host inspection interchange v2

This offline prototype uses the host PC for both Operations and S&D. It requires a build containing the measurement writer. A previous beta's F8 report cannot supply these rows.

1. On the host, use Game stakes. Publish the current design by automatic sharing or a host snapshot. Choose a colour that identifies one whole road or pad. Sections, ambiguous colours and independent S&D points are outside this format.
2. Set the desired tolerance. Wait for the publication to settle, then use **Ctrl+M > Quantities > Refresh quantities**. Wait for Remaining to finish before pressing F8. Let the S&D attachment finish.
3. From the S&D checkout, select the colour and write a new file. The same command accepts a plain UTF-8 `survey_design.log`.

```powershell
python -I dev/export_crew_measurement.py host.zip --colour Red --out initial.json
```

4. In Operations use that file to create the work area, assign the operator and request an inspection. **Refresh quantities again after the request** and take another F8 capture. Export to a fresh name such as `inspection.json`. Hand that file to Operations for import. Each change to the road or pad, and each reassignment, needs a fresh request and measurement. A host restart or an edit to another colour does not.

Exit 0 publishes the selected row. Exit 2 leaves an existing output untouched. If a row is unavailable, confirm that the host is sharing the intended revision, choose an unambiguous colour and remeasure. Capture rechecks up to 512 retained terrain samples for the job. A changed or unreadable sample suppresses the rows. The sample cannot rule out changes elsewhere. Refresh after every grading pass.

Keep the capture and exported JSON private. Unlike the paired comparison, this file includes a site identifier, a road or pad fingerprint, session code and measurement time. It contains no player identity or coordinates. The file cannot authenticate a sender, detect a later edit by itself or grant authority. The offline integration fixture exercises a clipped road, a separately published footprint-only job and the same road after the host restarts sharing.

Use a complete, current host Game stakes publication. One line per unambiguous whole road or pad in the host F8 excerpt begins with the literal `Crew measurement: ` followed by compact JSON on the same line. The extractor emits only the chosen object. Example with synthetic values

```json
{"schema":"dirt-town.crew-measurement.v2","site":"1234567890abcdef","design":"12345678","element":"road:Blue","limits":"whole","fingerprint":"fedcba9876543210","revision":"r2","colour":"Blue","source":"remaining","started_ms":1798000000000,"cells":100,"missing":0,"on_grade":95,"missing_band":0,"clipped":0,"tolerance_m":0.05,"max_error_m":0.1,"cut_m3":0.5,"fill_m3":0.25}
```

All fields required, no extras or duplicate keys. Site is S&D's nonzero 16 lowercase hex site digest. Fingerprint is 16 lowercase hex digits, nonzero, and identifies the road or pad itself. Design and revision only record which publication was measured. Design is the publication session's eight ASCII digits. Revision is r followed by a positive canonical decimal uint64. Element is road or pad, colon, canonical colour Red, Blue, Yellow, Green, Black, Purple, Pink or Cyan. One feature per colour only. Source and limits are fixed. started_ms is a positive Unix millisecond integer at the start of the Remaining job. Counts are nonnegative integers, bounded by 2^53-1. Require cells > missing and on_grade <= cells - missing. Tolerance is in [0.01, 0.50] metres. Maximum absolute error is over measured footprint cells, including cells inside tolerance. Other measurements are finite and nonnegative. All measured cells are on grade if and only if the maximum is within tolerance. Cut and fill are Remaining volumes including slopes. Missing cells, missing slope band or clipped slopes preclude approval. Reports never imply completion or machine authority.

**Follow the road (owner decision, 23 December 2026).** Work records match on site, element, limits and fingerprint. The fingerprint ([ElementId](../mod/src/design_sync.h)) digests the colour's stake identifiers, positions and design heights, whether it is a road or a pad, and the side slopes and reach. A road adds the road settings, its own overrides, leg widths and links. A pad adds the edge trim. It leaves out other colours, the session code and revision, the original survey, tolerance, terrain and the save name. An overlapping pad can take cells from a road without changing the road's fingerprint. Changing a default road setting changes every road, even one that overrides it. Version 1 rows have no fingerprint and the extractor rejects them.

## Goal and release scope

In 1.1, S&D points is the primary design workflow for multiplayer. The host edits the
project, guests browse a read-only copy and pick their own focus, and the crew compares
quantities from the same design and original ground. The project can hold more than eight
elements. Baking exports selected elements to Dirt Town's eight stake colours for Hold Grade.

| Decision | Plan |
|---|---|
| 1.1.0.0 | Host editing, bake picker, work ledger and read-only guest review with comparable ORIGINAL quantities. Minor release on GitHub and Nexus. S&D contour tracking remains solo in 1.1. |
| Guest review fallback | If the bundle misses its gate, explicitly re-scope 1.1 to host design and baked stakes. Update the release notes and test the crew workflow for that scope. |
| Multiplayer tracking | The 1.4.0.1 hotfix covers Game stakes and each player’s own roads and pads. The host and guests each control only their own seat. Live two-player evidence is still open (`tracking.coop`). |
| S&D points in a session | The next numbered beta tests automatic exchange between directly connected Steam players. The host may run plain Dirt Town. No public rollout is approved. Each player edits only their own project. The host keeps it with the save, a guest on their own PC per host and site. Shared elements can be tracked and baked, never edited. Baking is how players without S&D get them. Implemented in simulation ([format and exchange](../mod/src/crew_points.h), [runtime](../mod/src/crew_points_runtime.h)). Live evidence is open (`points.coop`). |
| Shared Undo and Redo (DT-0558) | Each PC orders its own steps and its [sent edits](../mod/src/crew_history.h) together. An owner that answers edits advertises `EditHistory` before its grant and replies with `EditResult`. Undo and Redo name the original request. The [owner](../mod/src/crew_point_edits.h) requires the same connection, grant and revision, and that edit on top of its own history. Everything else is refused before a write. Earlier betas ignore the new messages, so their edits cannot be reversed remotely. Only accepted edits count toward the undo limit or end Redo. Earlier betas only report refusals. The newest 32 unconfirmed steps from older builds or closed connections remain as warnings outside that limit. An unanswered request, or a project that stays behind its accepted revision, stops blocking after 10 seconds. The step stays marked late, is never resent and can be skipped. A reply settles only its own request. Each connection holds at most 32 open steps. Simulated only. Live evidence is open (`points.undo`). |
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
