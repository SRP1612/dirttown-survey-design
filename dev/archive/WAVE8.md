# Wave 8 — Comprehensive documentation update

Planning only · 2026-12-15 · Baseline 0.9.0 at `81a71de`

Help a first-time player install Survey and Design and grade a site, give experienced players a reliable reference, and make the next release easier to document. Preserve accurate material from earlier audits. Treat the 0.9.0 preparation commit as a documentation baseline. Check publication and playtest status separately before making claims about either.

## Scope and working agreements

This plan schedules future work. No threads have started. Gameplay changes, unrelated refactoring, version bumps, installation, publication and release are outside this wave. Record discovered bugs for a separate fix wave.

Follow the [Wave 7 workflow](WAVE7_THREADS.md) and [orchestration guidance](ORCHESTRATION.md). Each implementation thread gets its own branch and fresh sibling worktree, for example `w8/controls` in `DT\sd-w8-controls`. Use its absolute path, start from the agreed round baseline, write UTF-8 and commit locally. Only the coordinator merges, updates [HANDOFF](HANDOFF.md) and [FEATURES](FEATURES.md), or records final sign-off. No pushes. Return a merge note of up to 15 lines covering commits, checks and results, open questions, untested behavior and dependencies.

**Shared manual rule.** Only the coordinator edits [GUIDE.md](../docs/GUIDE.md). Chapter authors submit self-contained Markdown drafts under `dev/w8/drafts/` in the files assigned below, including a mapping from old headings to new ones. The coordinator integrates them in chapter order, preserves useful anchors, updates the contents and removes integrated drafts from the final tree. Keep the existing manual build process. Drafts are temporary working files.

## Round 1 — Establish the baseline (8.1 and 8.7)

Run A and B in parallel. The coordinator resolves discrepancies before launching Round 2.

| Thread | Owned output | Assignment |
| --- | --- | --- |
| A · `w8/coverage` | `dev/w8/coverage.md` | Inventory player-visible features against source, defaults, [changelog](../CHANGELOG.md), feature ledger, [testing](TESTING.md), Wave 5–7 changes and prior audits. Flag missing, duplicate, contradictory and superseded material. |
| B · `w8/media-audit` | `dev/w8/media.md` | Inventory images, captions, reuse across channels and [sign-off flags](signoff/0.9.0.md). Identify what can stay, what needs inspection and what needs a new capture. Record exact scene, UI state, framing and intended placement. |

Use one coverage row per feature or workflow. Include evidence location, implementation status, in-game verification status, guide chapter, controls, tutorial, public surfaces, screenshot, gap, owner and acceptance check. Mark irrelevant cells explicitly. Keep planned and deprecated items distinct from available features. A source check alone cannot establish in-game success.

**Round exit.** Freeze chapter numbers, terminology, draft boundaries, link targets and the experimental feature list. Assign every gap. The coordinator owns both inventories after merge and updates them from thread reports.

## Round 2 — Author the reference in parallel (8.2, 8.3, 8.5, 8.6, 8.9)

All rows can run independently from the Round 1 baseline. Draft paths below are relative to `dev/w8/drafts/`.

| Thread | Owned files | Chapters and responsibilities |
| --- | --- | --- |
| C · `w8/start` | `01-04.md` | 1 Introduction and capabilities. 2 Installation, updating and first launch. 3 First level pad in five minutes. 4 Surveying and grading fundamentals. Cover loader requirements, ZIP and folder installs, migration, backups, keyboard setup, load checks, uninstall and file preservation. |
| D · `w8/field` | `05-06.md`, `14-16.md` | 5 Survey slip and HUD. 6 World overlay and machine guidance. 14 Original ground and volumes. 15 Design validation. 16 Stakeout and field verification. Explain units, signs, prerequisites, thresholds and how to interpret results. |
| E · `w8/map` | `07-10.md` | 7 Map navigation and display. 8 Stick editing and selection. 9 Design manager, groups, legend and layers. 10 Pads, boundaries and closed loops. Cover snapping, locks, visibility, persistence and recovery. |
| F · `w8/roads` | `11-13.md` | 11 Roads, alignments and profiles. 12 Curves, banking and superelevation. 13 Ramps, transitions and baking. Explain geometry limits, edit order and how to check the result. |
| G · `w8/files` | `17-18.md`, `21-22.md` | 17 Saving, sharing and importing. 18 Multiplayer and ownership. 21 Troubleshooting and recovery. 22 Glossary and limitations. Distinguish per-save data, shared files and actions requiring another player. |
| H · `w8/controls` | `20.md`, [KEYS.md](../docs/KEYS.md) | 20 Settings and controls. Verify every default, range, effect, modifier, mouse action, context, rebinding step and known conflict. Provide a printable quick reference and check the guide's embedded key card. |
| I · `w8/civil` | `19.md`, [tools README](../tools/README.md) | 19 Civil 3D integration. Cover dependencies, coordinates, units, LandXML export, feature line import, preflight, supported geometry, sample commands, expected output and alignment failures. Check examples against available samples. |
| J · `w8/dev-index` | `dev/README.md`, [INTERFACES](INTERFACES.md), [TESTING](TESTING.md), [RELEASING](RELEASING.md) | Index current guidance, historical plans, research, reviews and future ideas. Reconcile architecture, testing and release instructions. Report roadmap, ledger and handoff corrections to the coordinator. Preserve historical decisions and test results. |

**Writing standard.** Use exact UI labels. Define technical terms on first use. Give purpose, prerequisites, ordered actions, expected results, examples, failure recovery and relevant limitations. Distinguish optional steps and put experimental warnings beside affected actions. Link to the authoritative reference for details.

**Round exit.** Coordinator integrates chapters, reconciles cross-references and terminology, updates the developer handoff, ledger and current roadmap where needed, and checks the new manual against the coverage matrix. Resolve conflicting instructions before tutorial writers start.

## Round 3 — Tutorials, visuals and public pages in parallel (8.4, 8.7, 8.8)

| Thread | Owned output | Assignment |
| --- | --- | --- |
| K · `w8/tutorial-basics` | `docs/tutorials/basics.md` | First pad, existing-site survey, sloped driveway, cut/fill against original ground. Link to chapter 3 for the first pad and add a practice checkpoint. |
| L · `w8/tutorial-design` | `docs/tutorials/design.md` | Irregular closed pad, constant-grade road, ramp between elevations, managing multiple designs. |
| M · `w8/tutorial-advanced` | `docs/tutorials/advanced.md` | Banked curve, correcting a complex design, Civil 3D round trip, multiplayer earthworks. |
| N · `w8/visuals` | [SCREENSHOTS.md](SCREENSHOTS.md), proposed caption and placement list in `dev/w8/captions.md` | Prepare capture instructions and annotations for the slip, map, manager, editing, pads, profiles, banking, ramps, volumes, validation, machine guidance, settings, multiplayer and Civil 3D. Reuse accurate images. Queue missing game captures for Round 5. |
| O · `w8/public` | [README](../README.md), [website](../docs/index.html), [Nexus copy](nexus/description.bbcode), [changelog](../CHANGELOG.md) | Make README the entry point, website the visual showcase and Nexus the installation and requirements page. Check compatibility, experimental warnings, downloads, gallery captions and release history. Preserve historical release facts. |

Each tutorial needs a starting state, steps, visible checkpoints, expected finish and recovery path. Identify useful video shots for later recording. Use agreed image names and tutorial paths. The coordinator connects tutorials to the guide and public pages, checks availability inside the release ZIP and provides working links for any online-only material.

## Round 4 — Integration and independent review (8.10)

After merging Round 3, the coordinator builds HTML and PDF using [build_manual.py](../docs/build_manual.py). Run these read-only reviews in parallel against the same revision.

- **P · Beginner review.** Follow the written path from download through first pad. Report missing context, undefined terms, ambiguous steps and dead ends.
- **Q · Technical review.** Recheck controls, settings, menus, file locations, examples, limitations and experimental claims against implementation and testing evidence. Review chapters written by someone else.
- **R · Distribution review.** Inspect HTML navigation, PDF contents, pagination, tables, images, printable controls, internal links, anchors, version strings, website and Nexus formatting, and packaged documentation. Check whether a fresh reader can reach each linked resource.

Return findings with severity, file, heading, evidence and proposed correction. Coordinator applies fixes, rebuilds and reruns affected checks. Record candidates for repeatable checks. Keep generated outputs out of source control where already ignored. The release gate rewrites the sign-off file, so isolate any dry run and preserve existing ticks.

## Round 5 — Hands-on validation and closeout

Use the [0.9.0 route](signoff/0.9.0-route.md) and [sign-off checklist](signoff/0.9.0.md). Run independent sessions on disposable save copies where available.

- **S · Solo playtest.** Execute beginner and design tutorials from the text, then banking and validation. Record actual results and recovery failures.
- **T · Specialist checks.** Verify Civil 3D round trip and multiplayer ownership with the required software and second player. Report each separately.
- **U · Capture pass.** Reproduce approved scenes, capture missing images, check older images against the current UI and supply filenames and captions. Only this thread changes `docs/images/`.

Coordinator integrates corrected text and media, rebuilds, repeats affected reviews and records evidence. Keep unavailable checks open and experimental warnings visible. Distinguish offline completion from in-game sign-off. Release and publication checks remain with the release process.

## Definition of done

- [ ] Every player-visible feature, default control and configurable setting has verified reference coverage.
- [ ] All 12 workflows are reachable, with practical checkpoints and recovery guidance.
- [ ] Installation through first grading, advanced examples and specialist workflows have recorded validation results.
- [ ] Current images, captions, terminology, compatibility and experimental status agree across channels.
- [ ] HTML, PDF, packaged docs, navigation and links pass review.
- [ ] Developer guidance identifies current state, historical decisions and future work.
- [ ] Coverage matrix records remaining limitations, unverified behavior and follow-up bugs. No unperformed check is marked passed.
