# Maintaining the tool checklist

[Browse the generated scenarios](../CHECKLIST.md) or use Python 3.11+ from the checkout root. These commands read the working tree. They never open Dirt Town, install a build or send input.

```powershell
python -I dev/checklist.py
python -I dev/checklist.py --sheet draw.road bake.selected
python -I dev/checklist.py --sheet draw.road bake.selected --save road-plugin-01
```

The first command audits the inventory and generated page. The second prints a blank checklist. The third creates a UTF-8 copy in the ignored `surveys/checklist/` folder and refuses to overwrite an existing run. Omit the IDs after `--sheet` for the whole catalog.

## Plan A brief

From the checkout root, replace the example build and affected IDs with the
verified build and cases selected from the change review.

```powershell
python -I dev/checklist.py --brief display.labels bake.selected machine.camera --edition complete --build B033.3
```

This read-only preview lists related test sources and groups remaining checks
by setup. It skips evidenced behavior and UI passes independently for the same
case revision, edition and build. Guide work stays in progress tracking.
Review the scenario for relevance, add missing acceptance checks from the
issue and investigate failed or blocked checks before assigning a run.
Use the numbered sheet workflow below for approved sessions. A clear brief
only covers the selected cases.

## Add or change a tool

1. Compare player-facing changes with the closest cases in [controls](controls.toml), [editing](editing.toml), [design](design.toml) and [field work](field.toml). Keep IDs stable across renames. Add a case for a distinct workflow or regression. Preserve the accepted expectation until a behavior change has been reviewed.
2. Copy one `[[case]]`. Give it a unique dotted ID, a title, a reproducible example, an observable result including a boundary or cancellation where relevant, and a specific UI check that doubles as a capture target. Use the exact level-three or level-four [guide heading](../../docs/GUIDE.md) without the leading hashes. A broader parent section can be the destination for a missing instruction.
3. List exact map event names, settings and related test source paths from the checkout root. Use empty arrays where appropriate. Include `radial` for wheel labels, with line breaks replaced by spaces. Keep the case useful even when the related tests cover only part of it.
4. Assign each case once in [RUNS.md](RUNS.md). Keep the four table columns and put the space-separated IDs in the last cell. Group 5–10 cases by setup and split longer rows. The loader and offline groups can be shorter.
5. Run `python -I dev/checklist.py --write`, review the generated diff and run `python -I dev/test_checklist.py`. Include the catalog and index with the feature.

The audit compares `MapEvent::Kind`, settings and defaults in `mod/mod.toml`, and both wheel label arrays in `radial.h`. It checks guide headings and test file existence. Review new gestures, fixed shortcuts, panels, shared handlers and changed behavior manually. A new button can reuse an existing event. The checker cannot infer its intent or prove test coverage.

## Choose cases for a recording

Use the [batch list](RUNS.md) for a full pass. Preview the first eight cases with `python -I dev/checklist.py --batch map`. The operator prepares one numbered sheet for each approved run. Use the actual edition (`complete`, `plugin` or `standalone`) and a unique beta number or DLL hash. Replace the example build ID below.

```powershell
python -I dev/checklist.py --next --edition complete --build B123 --save discovery
python -I dev/checklist.py --progress --edition complete --build B123
```

The first command selects the first unfinished **Solo** batch. The second refreshes the checkmarks after review. Both refresh `surveys/checklist/complete-b123/PROGRESS.md` privately from numbered sheets. Open that file to see totals and follow the links back to the decisions. Run `--next` without `--save` to preview the remaining cases. Resume an interrupted session on its original sheet.

- Use `--batch record` instead of `--next` for a named batch, including a special setup. Use `--sheet map.focus map.layers` for specific retests. Keep the edition, build and save arguments for tracking.
- Partial runs leave unreviewed cases for the next pass. A failure or blocker stays visible for targeted follow-up once the fix or fixture is ready. Pending guide work alone does not repeat gameplay.
- The tool reads only numbered sheets for that build and edition. Existing standalone sheets and historical playtest notes stay untouched. When a case's instructions, expected result, UI target or guide destination change, it reopens. Recheck the evidence against the revised case before recording a fresh decision.

### Close a run

After reviewing the actual evidence, the reviewer fills in the **Result** line for each observed case. The fields are behavior, UI, guide and a private evidence reference, in that order. Leave unknown fields as `open`. Keep details in the notes below that line.

```text
- Result | pass | pass | image | F8 #42, clip 01 at 02:15
- Result | fail | pass | blocked | F8 #53, clip 01 at 03:00
- Result | open | open | updated | guide revision and reviewed frame #42
```

Each line above is a separate example. Use **one** per case. Behavior and UI accept `pass`, `fail` or `blocked`. For guide work, `text`, `image` and `blocked` keep work open. Use `covered` when the current guide already agrees or `updated` after verifying the edit. For a later docs-only update use a new targeted sheet with the original build and edition. The latest explicit decision per field wins in sheet number order. An open field leaves prior decisions intact.

Run `--progress` at handoff and after guide edits. A case earns **[x]** only when both checks pass and the guide is covered or updated. A later failure reopens it. The tool requires a reference for each decision and relies on the reviewer to verify the frame, journal or offline result. Keep raw evidence and progress out of the shared [inventory](../CHECKLIST.md).

## Use a run sheet

Pick the affected cases and their dependent workflows. For example, after changing pad boundaries include `pad.outline`, `bake.selected` and `survey.quantities`. Keep a separate sheet per build and edition, including plugin and standalone where applicable. Record unavailable fixtures or unsupported hosts explicitly. The full catalog includes offline, multiplayer, loader-only and experimental cases. It is a menu of checks, not an input sequence.

- The orchestrator selects cases within the approved scope. Use isolated fixtures for edits. A sheet grants no permission for live testing, save changes or confirmation actions.
- Terra records observed behavior and UI separately with evidence pointers. Check selection, clipping, contrast and feedback at the tested window size. A pass in one dimension can accompany a failure in the other.
- Astra checks the decisive evidence. For guide work use [the guide evidence skill](../../.agents/skills/survey-design-guide-evidence/SKILL.md) to identify usable frames, draft steps and request missing views. Keep raw clips, dumps, private paths and run sheets out of the repository.
- Sol adds regression coverage for confirmed defects. Repeat the relevant cases on the new build. Keep prior results attached to their original build.

Follow [the recording instructions](../PLAYTEST.md) for the chosen mode. Space F8s more than five seconds apart. A debug bookmark already requests a dump on key release. Verify the ZIP before trying again. If text entry has focus, finish or cancel it and check focus before the next capture. Isolate repeated slowdowns from startup and F8 stalls.

Keep the failing sequence for the bug report. For guide work, compare the intended route with the visible labels and choose a clean frame or request the missing view. A successful preview can illustrate the instructions while planting, Undo or persistence remains open.

Use [the detailed test plan](../TESTING.md) for deeper probes and [the feature ledger](../FEATURES.md) for pending historical acceptance. This inventory does not replace either record.
