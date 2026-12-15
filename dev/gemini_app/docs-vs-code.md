# Packet: docs-vs-code

Status: applied (2026-12-15: every row fixed in the docs or the code, or listed in [RELEASE_VERIFY_6.6D.md](../RELEASE_VERIFY_6.6D.md); checked again at `0ead717` by 6.6D).
Model: Gemini Pro (Thinking). Deep Research: no
Attach: all `docs-vs-code.bundle-<k>-of-<n>.txt` parts in one message (build with `python -I dev/gemini_app/pack.py docs-vs-code`;
about 1.3 MB in parts of at most 300 KB)
Answer goes in: `docs-vs-code.answer.md`
Feeds: Wave 6 item 6. The player guide, key list and changelog were rewritten for 0.9.0 by Codex (Wave 5 task 6) from
notes and the code, and the code has changed since (Wave 6 fixes). This checks every player-facing claim before the
0.9.0 release, while there's no game to check them in.

## Wave 6.6 follow-up

[Full Gemini response](docs-vs-code.answer.md). Initial source checks at `e92dd52`, no game test.

- [x] Correct GUIDE sections 5-7 and Unreleased. Blades follow curves defaults on. Volumes include 2:1 slopes until ground or the 15 m default reach. Start volumes with Ctrl+B before refreshing. Profile distance follows the curved surface when available, with a chord fallback (mod.toml 234-275, survey_design.cpp 4358-4373, profile.h 35-93).
- [x] Update GUIDE and KEYS for per-save locks (session only for guests), Mouse5 clearing selection, drawing controls and tolerance cycling from 1 to 50 cm. Check menu names, examples, save files and the tools overview against the remaining audit rows.
- [x] Document validation thresholds and settings limits. Keep zero as the vehicle preset sentinel. Positive overrides are clamped and length is at least wheelbase (turn.h 78-84). Playtest hitch records cover frames over 100 ms with a 600-record session cap (session_stats.h 74-78).
- [x] Correct the ramp hint to Ctrl+Shift+click (survey_design.cpp 2554, mapview.h 2635). Include both loop bindings in the Num Lock warning (survey_design.cpp 4679).
- [x] Resolve guest radius and bank behavior before promising a restriction. EditKeys checks colour locks but routes bend steps without CanEdit, and the steps call SaveRadii or SaveBank (survey_design.cpp 2594-2637, 2735-2776). Check keyboard, radial and map paths with a guest.
- [x] Check remaining claims individually before marking applied. Keep release version changes separate.

## Applied on `w6/audit-docs` (6.6B + 6.6C), then closed by 6.6D

Each claim was checked in `mod/src` / `mod/mod.toml` before it went into the docs.

- **Mismatch rows applied:** blades follow curves default (GUIDE 7.4); side slopes counted in volumes; profile chainage
  (GUIDE, CHANGELOG); QUANTITIES needs Ctrl+B (and Refresh / Tolerance behaviour); KEYS lock line; Mouse5 selects no
  stake (GUIDE, KEYS); road edges / ribbon along the whole road; per-save files table (+ unsaved_, Save as);
  slip row names; FILE v / LAYERS v references (GUIDE, KEYS); settings ranges; key-card omissions; `Long triangles`
  section ref; both bake messages; `Sure? click again` / `Sure? clear all`; `R min 7.0` (haul truck named); stake
  `ID` on the slip; version wording (header says 0.8.3 covering upcoming 0.9.0, bug-report example uses
  `<version>`, tools zip name `<version>`); tools README "Three".
- **Missing items applied:** #1 (Shift on radial Radius / Bank), #2-#6 (NEW ROAD Ctrl+click, Shift+click, Offset,
  Level, Reverse; NEW PAD Turn), #7 (lock from a stick's right-click menu), #8 (CHECK DESIGN thresholds and the
  40-per-code cap), #9 (Tolerance 1-50 cm), #10 (settings not in the SETTINGS panel), #11 (hitch log: > 100 ms, 600
  records, `evidence\`).
- **Left to 6.6A (code):** the ramp hint `Ctrl+click` -> `Ctrl+Shift+click` (survey_design.cpp:2554); guest radius /
  bank gate (the docs describe the host-only rule, with a comment marker in GUIDE section 9); the Num Lock
  warning list (missing loop keys); the README.txt the mod writes lists only radii / bank / owners files
  (survey_design.cpp:2177).
- **Kept as is:** the "Latest release 0.8.1" lines in README and GUIDE install text, every "(not yet tried in game)" marker.

## Files

```files
# the docs first, then the code they describe
docs/GUIDE.md
docs/KEYS.md
CHANGELOG.md
README.md
tools/README.md
mod/mod.toml
tools/dt_preflight.py
mod/src/*.h
mod/src/survey_design.cpp
```

## Prompt (pack.py puts everything below this line at the top of the bundle)

You are checking the documentation of "Survey and Design", a C++ mod DLL for the game Dirt Town (terrain survey and
road/pad design: an ImGui map window in `mod/src/mapview.h`, game hooks and key handling in `mod/src/survey_design.cpp`,
key bindings and their help text in `mod/mod.toml`, settings in `mod/src/settings_spec.h`). The bundle has the player
docs (`docs/GUIDE.md`, `docs/KEYS.md`, the `## Unreleased` section at the top of `CHANGELOG.md`, `README.md`,
`tools/README.md`) and all the source, every line numbered. Cite locations as `path:line` using those numbers. Do not
guess at code that is not in the bundle.

Distinguish unreleased 0.9.0 behavior from the 0.8.3 manifest. Check the latest guide control changes carefully.

**Task:** find every place where the docs tell a player something the code doesn't do, or where the code does something
a player needs to know that the docs leave out. Concentrate on:
1. **Keys and mouse:** every key, mouse button and modifier named in GUIDE/KEYS (and the defaults in `mod.toml`) against
   the code that reads it. Wrong key, wrong modifier, wrong default, a key the code ignores, or a binding with no doc.
2. **Settings:** names, defaults, allowed values and ranges in the docs against `settings_spec.h` and `mod.toml`.
3. **Buttons, menus and messages:** button labels, which drop-down menu holds them (FILE v, LAYERS v, QUANTITIES v,
   DRAW v, RAMP v), and quoted on-screen messages, against `mapview.h` / `survey_design.cpp`.
4. **Files:** per-save file names and folders (`site_data\<site>\<save>_*.txt`, export/import folders), against
   `persave.h` and the code that writes them.
5. **Behaviour claims:** what undo covers, what colour locks block, what guests in multiplayer can do, loop roads,
   ramps, CHECK DESIGN thresholds, the preflight tool's options.
6. Sections that describe something removed or renamed, and new features (in the CHANGELOG `Unreleased` section) that
   the GUIDE never explains.

Ignore wording, style and spelling unless it misleads. Features marked "(not yet tried in game)" are expected to be
untested: still check that the text matches the code.

### Answer format

1. **Mismatch table**, at most 40 rows, most misleading first: doc `path:line`, code `path:line`, what the doc says,
   what the code does, the smallest doc fix (or "code bug" when the doc describes clearly intended behaviour and the
   code is wrong), confidence (high/medium/low).
2. **Missing from the docs:** at most 15 one-line items (feature, where in the code, which doc section it belongs in).
3. **Stale sections:** at most 10 one-line items (doc `path:line`, what's no longer true).

Keep it under about 2,000 words. If a part of the bundle is missing or cut short, say which part and stop.
