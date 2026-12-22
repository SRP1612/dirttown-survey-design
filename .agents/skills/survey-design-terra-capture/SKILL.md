---
name: survey-design-terra-capture
description: Plan, run or resume a Terra screenshot loop for missing Survey and Design map illustrations. Use the dashboard or running shot list to capture one solo batch privately. For existing footage alone use guide evidence.
---

# Terra map screenshot loop

Work from the selected checkout. Read AGENTS.md, [recording controls](../../../dev/PLAYTEST.md),
[run sheets](../../../dev/checklist/README.md) and the relevant cases in dev/TESTING.md.
Follow `dirt-town-playtest` and its `references/terra.md` under the user's Codex skills
for live operation, launch checks, recording, cleanup and loop limits. Read both
again on a fresh handoff. Keep the game and recorder untouched for a plan or status request.

## Choose one batch

Run this read-only command from the checkout root.

```powershell
$list = '.agents/skills/survey-design-documentation/scripts/shot_list.py'
python -I $list --brief
```

- Default to the first eligible batch in the [shot list](../../../dev/SCREENSHOTS.md#running-shot-list).
  For a named batch append e.g. `--batch bake`. For a dashboard request also append
  the exact IDs, e.g. `--shots spacing-pair shorter-section`. Never broaden a stale
  request. Reconcile changed rows before dispatch. Stop if nothing qualifies.
- Check prior handoffs, private WIP notes and [existing frames](../../../dev/SCREENSHOTS.md#search-existing-captures-before-recording).
  Skip usable candidates and unchanged blockers. Rerun the brief restricted to
  remaining IDs. Use each case's UI target and current guide labels for context.
  A full test case can go well beyond the screenshot. Only pursue the listed proof.
- A live pass requires an authorized run on an identified disposable solo site
  with the intended edition and build. Reuse the user's existing authorization.
  Keep one private `surveys/playtest/<assignment>/handoff.md` with Loop N/3, run number,
  authorization, time budget, fixture, build, sheet, control owner and per-shot progress.
  On resume verify the live session and remaining budget first. Resume the same
  sheet and skip finished shots. Never relaunch a blocked session automatically.
- If coordinating a requested Terra run, use `dirt-town-orchestrator` to resolve
  Terra and dispatch one controller. Pass the absolute checkout, skill, field guide
  and handoff paths, brief, relevant routes, limits and approved setup. A Terra
  worker performs the run itself. Never run concurrent input or substitute a
  different requested model. A single-run assignment ends after handoff.

## Start and verify

1. Verify the expected install, DLL hash, edition and numbered beta or immutable
   revision. Set `$edition` and `$build` accordingly and execute the brief's sheet
   command once. Save the original mode and use temporary `playtest mode = debug`.
   No installation, save management, multiplayer, machines or fixture construction.
2. Start or verify the approved Dirt Town session. Check the actual executable,
   loaded DLL and game window. Verify game-only Bandicam recording and growing
   playable output. Use the approved site only. A redirect or wrong save ends the run.
3. Run `python -I dev/evidence.py --list`. Match the newest journal by PID, build,
   site, save and time. Verify Alt+End in `debug_start`. Set `$session` to its full ID. Run
   `python -I dev/playtest.py $session capture`. Inspect the full frame and
   snapshot for solo, on foot, tracking off, idle tool, correct source and no dialogs.
   Record initial selection, mode, map and settings. Open a closed map with
   `python -I dev/playtest.py $session map --source $seq` using the inspected
   sequence. Verify the map event, map_open and visible sheet. Never toggle blindly.

## Repeat for each selected shot

1. Check remaining time, focus and state. Start in idle View. Match the source,
   element code and selected point in Properties. Fit the map if needed. Use
   only the guarded helper. For example, with button centre and client dimensions
   from the latest full-size image, run
   `python -I dev/playtest.py $session click $x $y $width $height --source $seq`.
   Each action sends Alt+End and waits for the automatic F8 dump. Do not press F8
   again. Space captures over five seconds apart. Inspect the new snapshot and
   frame before the next action. Refresh stale sources after 120 seconds.
2. Use existing geometry and visible controls. Select with `ctrl-click` or `box`
   only in idle View. For an assigned View/Edit comparison use the same point,
   menu and zoom. In Edit only inspect explicitly scoped controls with the guarded
   edit actions. Never click terrain in Edit. Leave design, settings and saved
   source untouched. If the requested view needs a write or unsupported gesture,
   record the exact fixture or player step needed and skip it.
3. For an assigned bake preview, inspect an existing open S&D road with curves
   enabled and a spare colour. Use Pads > Bake roadway to game pad, or select
   the section endpoints in View for Bake roadway section. Check the actual
   labels. Capture area totals and orange coverage or the spacing refusal,
   marked pair and suggested endpoints as applicable. Cancel and verify original
   source and counts. For an assigned conversion preview stop at the warning
   and cancel. Never confirm, plant, import data, overwrite, undo or retry an
   armed action. If cancellation or state is uncertain, stop input.
4. Verify the requested proof at full size. Keep labels legible and the cursor
   clear. For pairs lock camera, selection and zoom except for the requested change.
   If a redraw or toast obscures the result, take one settled recapture or use
   the aligned video frame. Never repeat an action to recover a missed screenshot.
   Stop on lost focus, helper refusal, capture mismatch, unknown dialog, unexpected
   mutation or budget expiry. Preserve partial evidence and report the blocker.
5. Record candidate, partial or blocked per shot in the private handoff immediately.
   Include case, bookmark and capture sequences, F8 archive, clip offset, visible proof, remaining gap
   and safe return state. Continue only to the next requested shot in this batch.

## Finish and hand back

- Follow the playtest cleanup sequence even on interruption. Verify initial state
  where safe, end the run as agreed, stop only your recording, check final clips,
  restore temporary logging and release input. Record anything left open.
- Inspect `surveys/playtest/<session>/<seq>/shot_ui.jpg` with its snapshot and
  journal. Follow [guide evidence](../survey-design-guide-evidence/SKILL.md).
  Preserve originals. Save selected full-resolution copies under
  `surveys/evidence/<session>/picks/` as `<shot-id>-<seq>.jpg` or use a distinct
  video timestamp. Keep a private index.html and sibling ../WIP.md with links,
  build, crop suggestions, alt text and missing views. Exclude personal data,
  debug overlays and contradictory labels from proposed guide frames.
- Report observed cases and shot IDs to the coordinator. The coordinator or solo
  operator follows **Run records and dashboard** in `dirt-town-playtest`, including
  on a blocked stop. Fill the private sheet, keep unverified behavior and UI open,
  refresh `python -I dev/checklist.py --progress --edition $edition --build $build`
  and verify the local dashboard after the gallery and handoff are saved.
  Return the gallery, sheet, handoff, unresolved IDs and cleanup status. A candidate
  stays open until a requested [documentation update](../survey-design-documentation/SKILL.md)
  verifies the image in place. No publishing or code fixes.
- Stop after this batch. For a coordinated loop follow the playtest checkpoint
  before another run. Each new loop needs fresh approval, maximum three per assignment.
