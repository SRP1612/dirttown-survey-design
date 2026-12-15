# Packet: untested-features-review

Status: applied (round 2 on c0ad4cb checked on 640f12d: ../REVIEW_R2_PLAYTEST.md, 17 confirmed; round 1 applied 2026-12-15)
Model: Gemini Pro (Thinking). Deep Research: no
Attach: `untested-features-review.bundle.txt` (build with `python -I dev/gemini_app/pack.py untested-features-review`; about 1.2 MB)
Answer goes in: `untested-features-review.answer.md`
Feeds: Wave 6 fixes. This stands in for the play-test while there is no game access: it predicts which open
TESTING.md checks would fail, so we can fix them before anyone plays.

## Round 1 verdict (checked by Claude, 2026-12-15)

Answer: `untested-features-review.round1.answer.md` (bundle from `5caaabc`, so loop roads were **not** reviewed). Every item
still holds on `197a4a5`. Gemini's severities were too high in places; corrected below.

| # | Claim | Verdict | Severity (ours) |
|---|---|---|---|
| 1 | `ChangeHeights`: `!isfinite(value)` returns before the `isnan` → `LevelHeight` fallback | Confirmed, but dead code: the map passes finite values today | Low |
| 2 | FP radial: target can change while open; `WantCaptureMouse` cancels it | Partly: the radial uses the foreground draw list, so it only cancels if the freed cursor crosses another ImGui window (HUD slip); retarget needs the aim to move while the mouse is freed | Medium (check in W2G-1/2) |
| 3a | `StartImport` pulls and replants a **locked** colour | **Confirmed** | High (breaks W4-01's promise) |
| 3b | `BakeRoad` picks a locked empty colour | Confirmed; same in the loop-roads "Curve sticks" path (`survey_design.cpp:1457` on `197a4a5`), not in the audit | Low |
| 3c | Undo/redo ignores locks | Confirmed; a design call (undo is a key, and locks say "keys will not edit it") | Low: refuse steps touching a locked colour |
| 3d | Radius/Bank on a locked stick says "Bend: select one road stick" | Confirmed; still refused, wrong message | Low |
| 4 | Guests run `stretches::MarkEdited` + `SaveStretches` (no `Guest()` check) | **Confirmed** | Medium |
| 5 | Capture started after volumes finished: original cut/fill never re-runs | Confirmed (`survey_design.cpp:797` only waits when `g_vol.Running()`) | Medium |
| 6 | TESTING.md line 1 still says "integration pending" | Confirmed; doc only | Low |

Wave 6 item 1 tasks, in order: 3a (import vs locks), 4 (guest ramps), 5 (capture then volumes), 2 (freeze target,
don't cancel on `WantCaptureMouse` once open), then 3b-3d, 1 and 6 as one small cleanup branch. Each with a rig or
unit test first, per WAVE5. Loop roads still need their own review (rebuild this packet's bundle on `main` and resend).

## Files

```files
mod/src/*.h
mod/src/survey_design.cpp
dev/TESTING.md
dev/INTERFACES.md
```

## Prompt (pack.py puts everything below this line at the top of the bundle)

You are reviewing "Survey and Design", a C++ mod DLL for the game Dirt Town (terrain survey and road/pad design; an
ImGui map window in `mapview.h`, game hooks in `survey_design.cpp`). The attached bundle has every source file plus
`dev/TESTING.md`, the manual in-game checklist, all with line numbers. Cite locations as `path:line` using those
numbers. Do not guess at code that is not in the bundle.

**Situation:** a lot of features were built and unit-tested but **never tried in the game**. Their checks are the
unticked `- [ ]` items in `dev/TESTING.md`, mainly in these sections: "Wave 1: selection, panel, menu, history, ramp
preview", "Wave 2: New Road / New Pad / snapping", "Map: drop-down toolbar and selection fixes", and the Wave 1G / 2G /
3C / 3O / 3G / 4 items (settings and onboarding, first-person Mouse4/Mouse5 selection and radial menu, CHECK DESIGN,
road profile and ramp stretches, import preflight, review fixes), and "Wave 5: loop roads". Unit tests exercise pure logic only, not ImGui input,
game hooks, or the game's own data.

**Task:** act as the play-tester. For each unticked check in those sections, read the code that implements it and
predict whether it would pass in the game. Concentrate on what unit tests miss:
1. ImGui input and state: focus, hover, popups/menus, IDs that collide, key repeat, Enter/Escape handling, a click
   that reaches both the map and a widget, state kept across frames or reset too early.
2. Hook and game interplay: work done in the wrong hook or frame, keys and mouse buttons the game also uses,
   behaviour in a vehicle vs. on foot, assumptions about game data.
3. Edge cases a player hits quickly: empty design, one point, a closed or very short road, undo right after an action,
   switching tools mid-action, reopening the map, loading another save.
4. Places where the checklist text and the code disagree (the check asks for something the code doesn't do).

### Answer format

1. A table of **at most 30 rows**, most likely failures first: `#`, TESTING.md `path:line` of the check, code
   `path:line`, predicted result (fail / doubtful / pass-with-caveat), the reason in one or two sentences,
   confidence (high/medium/low).
2. **Top 5 fixes:** for each, the smallest code change, and how we could test it **without the game** (a unit test
   or an integration-rig scenario).
3. Checks you think are **untestable outside the game** no matter what (one line each, at most 10).

Skip checks you predict will plainly pass. Keep it under about 1,500 words. Don't rewrite whole files.

### Round 2: what is new and what is already known

This is a second pass. **New since the first pass:** loop roads (closed road colours; `mod/src/loop.h`, its use in
`survey_design.cpp`, `align.h`, `validate.h`, `volumes.h`, `profile.h`, `stakeout.h`, `mapview.h`). Give the
"Wave 5: loop roads" section of `dev/TESTING.md` (LP- items) the most attention, including how loops interact with the
Wave 1-4 features (undo/redo, colour locks, CHECK DESIGN, profile, New Road, snapping, multiplayer guests, volumes).

**Already known, do not report again:** import (`StartImport`) replants locked colours; BakeRoad and Curve sticks can
pick a locked empty colour; undo/redo ignores locks; Radius/Bank on a locked stick gives the wrong message; guests run
`stretches::MarkEdited` + `SaveStretches`; an original-ground capture started after volumes finished never re-runs the
original cut/fill; the first-person radial can retarget or cancel while open; `ChangeHeights` NaN fallback is
unreachable; TESTING.md line 1 says "integration pending".
