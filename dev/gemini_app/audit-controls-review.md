# Packet: audit-controls-review

Status: answered (triaged in ../REVIEW_GEMINI_W7.md)
Model: Gemini Pro (Thinking). Deep Research: no
Attach: all `audit-controls-review.bundle-<k>-of-<n>.txt` parts in one message (build with
`python -I dev/gemini_app/pack.py audit-controls-review` **with `w6/audit-controls` checked out**, or on `main` after it
merges: the diff block is `git diff 147c495..HEAD`; about 0.4 MB, two parts)
Answer goes in: `audit-controls-review.answer.md`
Feeds: Wave 6 task 6.6A (`w6/audit-controls`), before or soon after its merge; 6.6D release verification.
Written 2026-12-15 on `w6/audit-controls` (base `147c495`).

## Files

```files
# the diff first (pack.py puts it at the top), then the code it changes and the tests
mod/src/survey_design.cpp
mod/src/settings_spec.h
mod/src/owners.h
mod/src/ramp.h
mod/mod.toml
mod/tests/playtest_integration.cpp
mod/tests/settings_spec_test.cpp
```

```diff
147c495
mod
dev/TESTING.md
```

## Prompt (pack.py puts everything below this line at the top of the bundle)

You are reviewing part of a C++ mod for the game Dirt Town. The attached bundle contains the source, and every line has
a number. Cite locations as `path:line` using those numbers. Do not guess at code that is not in the bundle.

### Context

The mod ("Survey and Design") adds design tools to the game's grade sticks. In multiplayer the host's game owns the
sticks; the mod's policy is that only the host (or a player alone) edits with the mod's tools. That policy is
`CanEdit()` in `mod/src/survey_design.cpp` (it also refuses while a shared design is being imported or CLEAR ALL is
running), and `Guest()` (the loader's `Session()` reports a player number other than 0).

Bend radii and banks (per-bend settings kept by the mod in `<save>_curve_radii.txt` / `<save>_curve_bank.txt`, not in
the game's save) used to skip that policy: the numpad keys (`EditKeys`), the first-person radial menu (it calls
`EditKeys` with an action number) and the map's Radius / Bank buttons (`MapEdit`, `MapEvent::Radius` / `Bank`) all
reach `BendRadiusStep` / `BendBankStep`, which had no `CanEdit()`, and `SaveRadii()` / `SaveBank()` had no guest check,
so a guest could change its own copy and write files.

The change under review (the diff at the top of the bundle, `147c495..HEAD`):

1. `BendRadiusStep` and `BendBankStep` call `CanEdit()` first: one gate for every caller.
2. `SaveRadii()` and `SaveBank()` write nothing for a guest (as `SaveLocks` / `SaveStretches` already did).
3. Smaller fixes: the one-end ramp message names Ctrl+Shift+click; the Num Lock warning list moved to
   `settings_spec::kNumLockBindings` and gained `loop road` / `loop stick later`; `mod/mod.toml` help text.
4. Tests: a rig block in `mod/tests/playtest_integration.cpp` (guest refused on every path, no files written, the lone
   player still edits and saves, refused mid-import) and a `mod.toml` cross-check in `settings_spec_test.cpp`.

### Task

Review the guest gate. Specifically:

1. **Coverage.** Find every path that changes `g_radius` or `g_bankE` or writes the radii / bank / loops files. For
   each, say whether a guest can still reach it after this change, and whether that is a bug (a guest editing or
   writing) or intended (e.g. reading the files on load, pruning, the host's import completing).
2. **Over-blocking.** Could the new checks refuse or drop something a host or a lone player needs? Consider: the site
   not yet known (radii held then saved by `LoadRadii`), a new game's first save / save-as moving files (`FollowSave`),
   an import finishing (`g_impRadii` / `g_impBanks`), undo/redo restoring a deleted stick's bend (`RestoreBend`),
   `PruneBends`, and a player who leaves a session (does `Guest()` change mid-session, and can that lose a write?).
3. **Messages.** Is the guest's refusal shown once and not overwritten by a later success or "select a bend" line on
   any path (keys, radial, map)? Is a refusal for a locked colour still shown before the guest refusal where it was?
4. **Tests.** Does the rig block actually fail without the fix on every path it claims to cover? Name any path or
   condition it misses.
5. Anything else in the diff that looks wrong (the Num Lock list, the ramp hint, the `mod.toml` wording against what
   the code does).

Do not review unrelated code beyond what these questions need.

### Answer format

A table, most important first, at most 15 rows: `#`, `path:line`, finding (one or two sentences), bug / intended /
test gap, suggested fix (one line), confidence (high / medium / low). Then at most 5 lines: your overall verdict on
the gate (sound / sound with gaps / unsound). Keep the whole answer under about 900 words.
