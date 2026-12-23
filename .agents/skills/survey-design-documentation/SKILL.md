---
name: survey-design-documentation
description: Coordinate Survey and Design documentation updates across player guides, generated manuals, readmes, the website and Nexus drafts. Audit screenshot gaps after UI changes and refresh illustrations from reviewed playtests.
---

# Survey and Design documentation

Use this workflow for documentation refreshes, release marketing and screenshot planning. Work from the selected `survey_design` checkout and read its `AGENTS.md`. For guide-specific behavior, captures, and PDF generation, also follow `dirt-town-guide-sync` and the local `survey-design-guide-evidence` skill when available. For a capture audit alone, stop after reporting the gaps.

## Establish claims and audience

- Identify the edition, version, host build, audience, and release state. Keep unreleased work marked as a draft and do not make private beta behavior sound shipped.
- Check current code, settings, tests, `CHANGELOG.md`, release notes, README, guide, website source, Nexus files, and relevant playtest evidence. Resolve terminology and numeric claims against the current build.
- Use playtest media only when its build, behavior, privacy, and crop have been reviewed for the intended destination. Keep raw dumps, debug journals, recording paths, account details, and private notes out of public copies.
- Give each release a concise player benefit and a small set of major changelog highlights, with a matching reviewed still or clip where available. Do not imply a clip proves steps it does not show.

## Reconcile screenshots with each update

- Compare changed features and checklist cases with the last illustrated behavior. Walk the affected map paths first, including shared menus, disabled states, warnings, previews and results. Check the actual frames, posters and clips across the guide, site and Nexus. A changed label can invalidate one frame while the rest of a sequence still works.
- Maintain the [running shot list](../../../dev/SCREENSHOTS.md#running-shot-list). For each useful new view or potentially stale image, add or reopen its shot ID. Record what changed, the case, setup, visible proof and destination. Reuse a row across surfaces when one frame answers the same question. Skip changes with no useful visual distinction.
- Search existing captures before requesting play. Keep uncertain matches in Review. Replace obsolete examples and leave the affected step text-only until a suitable frame is verified. Keep a matched pair together and distinguish separate runs when counts, selections or geometry differ.
- When only an unrelated toolbar is obsolete and the owner requests a local crop, preserve the original and trim only that strip. Check that the remaining frame still proves the caption. Recheck the crop in the generated guide, website and numbered Nexus copies. A cropped example cannot verify the removed controls.
- After a documentation edit, close only the shots actually illustrated and checked at their destination. Record the asset in the row and provenance privately. Report new, reopened, closed and still-needed views by ID. For a scan alone, return proposed changes in the private WIP note.
- Run `python -I .agents/skills/survey-design-documentation/scripts/shot_list.py` after list edits and rebuild the local dashboard if present. For a [Terra map pass](../survey-design-terra-capture/SKILL.md), use `--brief --batch <batch>`. Keep the brief within the approved scope even when a case also describes confirmation, planting or Undo.

## Select playtest photos

- For a scan alone, keep candidates in `surveys/evidence/<session>/picks/` with a local `index.html` and sibling `../WIP.md` for sources and gaps. Keep beta-labelled controls, debug banners and diagnostic examples out of the promotional set. When asked to update docs, copy only the selected crops into `docs/images/` under descriptive names.
- Choose guide frames that answer a specific question. For a comparison, match the camera, zoom and selection where possible. Check the input log for the action and the screen for its result. Verify the direction of the change and search for contradictory instructions or orphan captions elsewhere in the guide.
- Lead the Nexus gallery with a clear work-site benefit at thumbnail size. Keep stronger earlier examples when they show a different job. Distinguish the gallery order, inline page images, main image and header.

## Update surfaces together

- Update `README.md`, both `mod/{standalone,complete}/README.txt` files, `tools/README.md`, `docs/GUIDE.md`, `docs/KEYS.md`, `CHANGELOG.md`, `docs/index.html` and the Nexus drafts as applicable. Preserve independently maintained site copy and local work already in progress.
- Keep installation advice, requirements, links, version labels, feature status, and terminology consistent. Explain what the mod helps a player do and why it is useful on a work site without unsupported superlatives.
- Treat Nexus files as local publication drafts. Do not upload, publish, announce, or change a release destination unless separately requested.
- Inventory references before removing obsolete media and dependent captions or instructions. Update `dev/release_gate.toml` as pictures enter or leave `docs/images/`.

## Nexus release story

- Open `dev/nexus/description.bbcode` with “Every work site needs STD.” Expand STD as Survey To Design on Nexus. Keep Survey and Design and S&D points for game labels. Keep `dev/nexus/summary.txt` within 255 characters.
- Show a job from planning to checking the next pass. Then replace the previous highlights under **What’s new in {{version}}** with three to five player benefits from the new changelog when available. For a focused fix, illustrate the actual change without padding the list. The full Nexus changelog rolls up stable releases since `last_release` in `dev/nexus.toml`.
- Select recent F8 or recording frames for the visible changes. Use `[img]` with the site’s image URLs, captions and links to individual clips or guide sections. Check that the matching files exist locally. Distinguish separate jobs. End with the edition choice, manual install, first task and bug reporting.
- Pair each web walkthrough with its printed still using `[![caption](images/name.jpg)](media/name.mp4)` in the guide. Update the website highlights and the gallery order linked from `dev/SCREENSHOTS.md`. For every Nexus release, prepare the [versioned gallery](../../../dev/RELEASING.md#nexus-promotional-images) from current reviewed assets. Reuse good existing images, avoid duplicating slots and preserve prior releases.
- Keep the main image and wide header in a separate subfolder. Record which numbered image supplies the thumbnail and map each source to its caption. For an authorized changeover use the [release media checks](../survey-design-release/references/nexus.md#change-the-gallery-when-authorized).
- For a Nexus candidate, run `.\release.bat preview` to stage numbered copies under `../Nexus Upload/<version>/` and render the gallery and BBCode together. The [offline renderer](scripts/nexus_preview.py) checks the packet against the current draft and verifies local images, clips and anchors before writing `dist/release-<version>/publishing/nexus-preview.html`. Review the result. The live site must serve the new assets before Nexus embeds can display them.
- If the workspace dashboard is present, refresh it with `python -I ../_notes/dashboard/build.py` after changing media locations or previews. Verify **Nexus photos** links to the intended version and keeps private picks separate from upload copies.

## Generate and review

- Run `uv run --with pymupdf docs/build_manual.py` from the checkout root to generate HTML and an indexed PDF. Check both files for freshness. Review the generated manual at actual PDF size, including TOC, page breaks, tables, image crops, and internal links.
- Compare printed contents numbers with bookmark destinations. Check three-digit clearance using `dev/guide-format-notes.md`. Inspect adjacent pages for orphaned lines and keep comparisons together when legible. After layout fixes, render again and recheck page numbers.
- For a guide edit based on a playtest, record the guide decision on a new targeted sheet for that build and edition. Follow `dev/checklist/README.md` and refresh `--progress`. Leave unverified gameplay and UI results open.
- After the final guide, shot list and progress changes, refresh the local workspace dashboard if present. Check the affected shot IDs and build totals against the source records. For delegated work, send the changed records to the coordinator for this step.
- Check links and references across all edited surfaces. Review the diff for unrelated generated churn and preserve user changes already in the checkout.
- Report the surfaces updated, generated artifacts checked, removed items, preserved WIP items, and any claims or media that still need build verification or owner review.
