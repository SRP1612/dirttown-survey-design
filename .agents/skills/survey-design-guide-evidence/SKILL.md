---
name: survey-design-guide-evidence
description: "Use Survey and Design checklist cases and existing playtest captures to identify missing guide coverage, select screenshots and draft illustrated player instructions. Use for guide documentation from test runs or when planning guide captures."
---

# Guide evidence for Survey and Design

Work from the selected checkout. Read its AGENTS.md, dev/checklist/README.md and the matching cases in dev/checklist/*.toml. Use dev/SCREENSHOTS.md for shot requirements and docs/GUIDE.md and docs/KEYS.md for the existing instructions.

## Before an approved run

Use the case ID and its UI target to request the smallest useful view. For a confusing transition ask for the state before the action and its visible result. Include the active source, mode and relevant label. Keep guide capture within the assigned cases. Planning a shot does not start gameplay or authorize a write.

## Review existing evidence

1. Follow the dirt-town-evidence-review skill for pairing frames, dumps and journals. Match build, edition and case to the private run sheet. Compare the visible route and actual result with the guide, code and current defaults. Flag overrides, missing context and conflicts. A still frame can establish a label or state. Persistence needs evidence after reload.
2. Decide per case whether the guide already covers it, needs text, needs a new image, or is blocked on evidence. A failure can support a troubleshooting note. Keep suspected defects separate from intended behavior. Leave test verdicts and expected results intact.
3. Return a private note for each change. Give the case ID, guide heading, edition and build, observed steps, capture reference and frame time, crop, proposed alt text and any unresolved check. Prefer a legible frame without debug banners. Exclude identities, save names and local paths from player-facing content. If no safe frame exists, describe the missing shot.
4. Draft the smallest useful player instruction. Start with the prerequisite, name the control, say what should appear, then explain how to cancel or recover if needed. Match the observed edition and distinguish defaults from custom bindings. Mention any persistent changes before the action.

For example, for `bake.selected` a clean preview can illustrate which corners are included. A preview alone cannot verify planting or Undo. Request the numbered list and destination in frame, then use the post-cancel view to check the return to S&D points.

## Handoff

Return notes in chat or the assigned private handoff. Match findings to the [running shot list](../../../dev/SCREENSHOTS.md#running-shot-list) by shot ID and case. Group missing views by screen and batch, including any newly suspected gaps. A scan leaves the shared list unchanged. For requested manual edits use dirt-town-guide-sync for the Markdown, image checks and generated manual, then reconcile the affected rows. Keep raw evidence private. Publication is separate.
