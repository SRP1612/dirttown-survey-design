# Packet: untested-features-review

Status: ready
Model: Gemini Pro (Thinking). Deep Research: no
Attach: `untested-features-review.bundle.txt` (build with `python -I dev/gemini_app/pack.py untested-features-review`; about 1.2 MB)
Answer goes in: `untested-features-review.answer.md`
Feeds: Wave 6 fixes. This stands in for the play-test while there is no game access: it predicts which open
TESTING.md checks would fail, so we can fix them before anyone plays.

## Files

```files
mod/src/*.h
mod/src/survey_design.cpp
dev/TESTING.md
dev/INTERFACES.md
```

## Prompt (paste everything below this line)

You are reviewing "Survey and Design", a C++ mod DLL for the game Dirt Town (terrain survey and road/pad design; an
ImGui map window in `mapview.h`, game hooks in `survey_design.cpp`). The attached bundle has every source file plus
`dev/TESTING.md`, the manual in-game checklist, all with line numbers. Cite locations as `path:line` using those
numbers. Do not guess at code that is not in the bundle.

**Situation:** a lot of features were built and unit-tested but **never tried in the game**. Their checks are the
unticked `- [ ]` items in `dev/TESTING.md`, mainly in these sections: "Wave 1: selection, panel, menu, history, ramp
preview", "Wave 2: New Road / New Pad / snapping", "Map: drop-down toolbar and selection fixes", and the Wave 1G / 2G /
3C / 3O / 3G / 4 items (settings and onboarding, first-person Mouse4/Mouse5 selection and radial menu, CHECK DESIGN,
road profile and ramp stretches, import preflight, review fixes). Unit tests exercise pure logic only, not ImGui input,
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
