# Shared interfaces for waves 1–4

Agreed 2026-12-15 (main thread), checked against `mapview.h`, `undo.h`, `gap.h`, `session_stats.h` and
`survey_design.cpp` at `5ca9eba`. Every wave-1+ agent works to these rules. A change to them goes through the
main thread and is recorded here first.

## Ownership

- The main thread owns `mod/src/survey_design.cpp`, `mod/src/mapview.h` and `mod/mod.toml`, and integrates.
  Waves run one delegate at a time, so a delegate may edit these files when its brief says so; it keeps the
  edits small and puts new logic in its own header (pure, no game access) with a test in `mod/tests/`.
- Headers never touch the game, settings or files. Only `survey_design.cpp` reads or writes game memory,
  calls `ml->Setting` / `ml->SetSetting` / `ml->KeyName` / `ml->KeyPressed`, and edits `mod.toml`.

## 1. Selection and edits

**The map never changes the game.** `mapview::Draw` reports what the player did as `MapEvent`s in
`MapState::events` (cleared and refilled each Draw). `MapEdit` in `survey_design.cpp` applies them after Draw,
before the design is rebuilt. This is how it works today; new tools follow it.

**Stick identity is (area, id).** `area` is the colour 0–7, `id` the game's stick id (unique within one save).
Indices (`stake`, Design order; `P::idx`, the game's list order) are hints that shift after a rebuild or a
road re-sort, never an identity.

```cpp
// mapview.h
struct StickRef { int area = -1; uint32_t id = 0; };   // == compares both; area < 0: none
```

- **Single selection** stays `g_stake` (the slip, the keys and `MapInput::selected` use it). After an edit the
  main thread sets `g_pickArea` / `g_pickId` and re-finds the index after the rebuild (as now).
- **Multiple selection** is `std::vector<StickRef> MapState::multi` (UI state, kept by the map). The map adds
  and removes refs (Ctrl+click, box select); the main thread prunes refs whose stick is gone after each
  rebuild. A single click replaces `multi` with that one stick; `multi.size() <= 1` means single selection.
- **New event kinds** carry their sticks in `MapEvent::refs` (`std::vector<StickRef>`), never as indices.
  Existing kinds keep `stake` until they are touched; a touched kind also fills `refs`.
- **Locked designs** (P2): the lock set is per colour, kept by the main thread and passed in `MapInput`.
  The map greys out locked sticks; `MapEdit` refuses edits to them as well (the map is not trusted to filter).

**Moves.** Every plan move goes through `MoveStick(area, idx, x, z, height, id, nudge, ...)`, so the 0.5 m gap
(`gap.h`) holds: `nudge = true` for drags and move-here (pushed out), `false` for snaps (refused). A batch
move checks the gap against the sticks' *new* places (move them in an order that does not trip on each other,
or refuse the batch and say which stick).

## 2. Undo and redo

- **One user action = one `undo::Step` = one Num0.** A step has a short label naming the action and the
  colour(s), e.g. `"Move 5 sticks (Red)"`, `"Ramp G3–G9"`, `"Clear All"`.
- `undo.h` change (wave 1, Claude A): `Stack::Push(Step, std::string label)`; `Stack::TopLabel()`; labels kept
  beside the steps (`Step` stays `std::vector<Was>`, so existing call sites only add a label).
- **Grouping:** `survey_design.cpp` gets an RAII `UndoGroup g("label");`. While one is open, every
  `g_undo.Push` (from `MoveStick`, `DeleteStick`, height sets ...) appends to the group; its destructor pushes
  one step. Nested groups join the outer one. Generated roads/pads (wave 2) and batch edits use it.
- **Redo:** a second `undo::Stack` of the same type. When `UndoTop` restores a stick it records the stick's
  state just before (same `Was` fields) as the redo step, with the same label; any new user Push clears redo.
  Redo of an undone add/delete uses the same Pull/Plant ops, so ids are remapped on both stacks.
- Both stacks clear when another save opens (ids are per save), as `g_undo` does now.
- The map shows Undo / Redo with the top labels; it sends `MapEvent::Undo` / `Redo`, and the main thread runs
  the same code as the keys.

## 3. Rendering, layers and timing

- Layer visibility and detail live in `MapState` (`contours`, `proposed`, `tint`, `curves`, `cfContours`,
  `grades`, `vehicle` ... plus wave 1's `detail` Low/Normal/High). Defaults follow PLAN P0 "Reduce clutter".
- Persisted layer preferences are saved by the main thread (section 4); the map only flips its own flags and
  reports the change.
- **Timing outputs:** only `MapState::timer` (`LayerTimer`: ground, design, contours, tint; add new layers as
  new pointer fields) and `session::Counters`. New layers add a counter to both and to `Window::Summary`.
  No other timing or logging from map code.
- **Caches** never read the game. They are keyed by what `MapInput` gives: `surfaceSig` (the proposed
  surface), the design hash (`designHash`), `groundGen`, the layer flags, and the view (centre, ppm, canvas
  size). `MapState::Reset` drops them on a site change.

## 4. Settings and key bindings

- UI code (map panels, the settings screen, onboarding) returns **change requests**: `MapEvent::Setting`
  with `std::string name, value` (the `mod.toml` setting name and its new text). The main thread validates,
  clamps, calls `ml->SetSetting`, re-reads its globals at once (set `g_nextSettings = 0`; the 1 s refresh block reads them) and says what changed. A
  refused or clamped value is reported back through `Say`, not by the UI guessing.
- Current values go into the UI through `MapInput` (a small read-only struct of the settings it shows).
- Bindings: same rule. Key names shown in tips come from `ml->KeyName` through `MapInput` (as `keyRamp`,
  `keyUndo` do now); a rebind is a change request.
- Settings shown in game keep their existing names and values in `mod.toml`. Grading half-width
  (`road half width`) and banked road width (`road width m`) are labelled separately and both kept.

## 5. Tests and delivery

- New pure logic gets a `*_test.cpp` in `mod/tests/` and runs in `run_tests.bat` (and `run_tests_zig.bat`).
  Map input changes extend `mapview_test.cpp`.
- After changing how the map or minimap looks, run the [offline visual check](VISUAL_TESTS.md).
- A delegate builds with `mod\build.bat`, runs the suites, commits on its own branch
  (`wave1-claude-a` etc.), does not install into the game, and reports in 10 lines or fewer.
- New behaviour gets TESTING.md items marked "not yet tried in game".
