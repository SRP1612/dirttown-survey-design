# 1.0.0.0 solo upgrade and rollback audit

20 December 2026 UTC. The starting release was Nexus 0.9.3.3, Git tag
`v0.9.3.3` at `e6d282e`. The candidate was the working tree based on `c5515ab`.

## What to tell players

**Keep your save.** An upgrade or a switch to S&D points should leave existing
Grade Sticks in place. An empty S&D project is normal. Close the map and switch
back with **Ctrl+F6** or the survey slip to see your configured source, usually
**Game stakes**. Editing, clearing or confirming a replacement import in Game
stakes changes real sticks. Check the active source first.

Back up the game save, old mod, INI and whole output folder together. A named
S&D project saves each edit separately from Dirt Town. Loading an older game
save alone will leave the latest project in place. Use a fresh Save As slot if
the slip says **Session only** or **Draft**, and confirm the copy before leaving.
The game grid and Hold Grade use the game design. The
[upgrade guide](../../docs/GUIDE.md#upgrade-from-0933) explains the changed tracking controls.

## Reproduction and results

Run [`mod\tests\migration_integration.bat`](../../mod/tests/migration_integration.bat)
from the checkout root with MSVC and the loader SDK available. It extracts only
the tagged source to a private temporary directory. The [same fixture](../../mod/tests/migration_integration.cpp)
compiles twice. The tagged executable writes the legacy files, the candidate
reads and edits synthetic designs, then the tagged executable checks rollback.
The fixture uses local stick arrays, simulated loader calls and synthetic game
logs. It never launches Dirt Town or opens a player save.

The same 129 assertions produced 20 failures before the fixes and zero afterward.
Several assertions measured the same missing file. Local evidence is in
`surveys/evidence/migration-20261220/` with logs, source snapshots, input hashes
and fixture files. SHA-256 prefixes for `survey_design.cpp` and `project_draft.h`
were `040ef3751cf7` and `6ac8a6bf1e5b` before, `9f7a49ad1061` and `f2e89cd90f52`
after. The test source was `864a8a8d1e72` in both runs. All 129 passed again
with the Workshop changes in `survey_design.cpp` at `f5199fa87379`. The
`verified.zip` snapshot and `verified.log` cover that run.

| Check | Observed result after the fixes |
| --- | --- |
| Native isolation | Four road and three pad records remained byte-identical across S&D drawing at matching positions, setting a bank, Clear All, Undo, switching back, project reload and a second switch back. The six tagged radii, bank, lock, loop, name and ramp files also stayed byte-identical. Loading the old save created no project or source preference. |
| Legacy files | A tagged `.dtdesign` retained its loop, radii, bank and grade overrides. A custom `sites` folder merged into `site_data` without replacing a newer file. Per-save banks took priority over older map defaults. |
| Banks | Both 0.9.3.3 and the starting candidate discarded numeric banks above 30 on load. A later save could erase those rows. The revised reader preserves 0, 30.5, 84 and 100, rejects negative and over-100 values and keeps the independent 30 m grade-length limit. Settings already erased by an older writer require a backup. |
| Save As | An unopened project and colour names followed the save without opening the map, also with background writes enabled. Collisions protected the destination's project and source choice, including after a source toggle. Game stake settings still followed the game save. A fresh name rescued the active project. |
| Leaving a site | A completed last write before the next poll carried the project and road settings. Partial lines and writes beyond a menu boundary were ignored. New games skipped stale unsaved names and ramps. |
| Preview project upgrades | A ninth element created a byte-exact pre-v4 backup. IDs, a fork, coincident points and baked faces survived reload. A yard join on a copy created an exact pre-v5 backup. Automatic and manual transitions persisted. Detaching restored the v4 bytes and clearing the ninth element returned to v3 with counters advanced. Blocking the backup refused the edit without consuming history. A malformed project stayed untouched. |

The per-save, colour name, project, draft, bank and save I/O suites passed.
The separate playtest integration fixture passed RR4 and RR5. Its expected
unpaired synthetic snapshot provides no live F8 evidence.

## Consecutive Save As writes

The expanded fixture has 152 checks. With the same test source
(`4928cd778787`), eight checks failed against the earlier working copy
(`458297a04907`, `f2e89cd90f52`). All passed against `d3df5f5e0c42` and
`89eef9c41160` for `survey_design.cpp` and `project_draft.h` respectively.
The isolated `project_draft_test.cpp` and `persave_test.cpp` suites also passed.

Two distinct Save As operations inside one poll interval originally left only
the second project. The first slot was missing with the editor active, with a
dormant project on exit, and when linking a new draft. The mod now reads each
complete write since the previous poll in order. A menu, another site or a
save load stops that sequence. Teardown checks the previously consumed log
tail on disk before reading any remaining writes. The tests also exercise a
split line, a truncated log, earlier history, a return to the starting slot
and a same-map reload.

A separate collision check caught the first attempted fix copying a protected
slot's 12-byte placeholder into the next fresh slot. The final build preserved
the protected slot and copied the original 117-byte dormant project and source
choice to the fresh slot. The tests also verify the active project can relink
after a collision. `ordered-reproduced.zip`, `ordered-collision.zip` and
`ordered-verified.zip` in the evidence folder contain the corresponding fixture
files, logs and hashes. The first and last archives include the source snapshots.

Both operations use the mod's state at the time it sees the completed writes.
An edit between two writes inside a single poll interval cannot be reconstructed
from the game log. For distinct project snapshots, allow a few seconds after
each Save As and verify that the new slot's `_points.sdpoints` file exists in
the site's output folder before editing again.

## Limits for sign-off

Keep live MAN-5, MAN-8 and SDE-15 separate from these results. Compare actual
native records and marks on a disposable packaged run before and after a game
save and reload. The simulated non-solo guard establishes no multiplayer result.

If Dirt Town closes before any callback after Save As, a previously named
project may still be filed under the prior slot. First-save draft recovery
depends on the original run log and a free destination. Keep the originals.
Manually renaming a save or changing the output folder can also separate it from
its files. Earlier builds could map different punctuation to the same save key.

## Addendum for b9f2bd7

All 157 offline upgrade and rollback checks passed. Ordinary numbered and
Workshop saves kept their keys. In 22,620 generated map titles, all 15,240
usable keys stayed unchanged. The 7,380 titles previously mistaken for the
menu, including non-ASCII cases, received distinct keys in this sample.

For [WORKSHOP-ID-1](../releases/1.0.0.0.toml), the [integration tests](../../mod/tests/playtest_integration.cpp)
verified public item and recipe paths without profile directories. A matching
recipe hash restored missing source metadata. Changed or unverifiable Workshop
ground stayed on disk, unused, without automatic recapture.

The private sweep passed 31 of 32 checks. Identical site and slot names still
share mod files across profiles using one output folder. Use separate short
roots. Long custom paths or preview backup suffixes can exceed Windows limits.
Back up `site_data` before matching manually renamed saves to old files.
A shared legacy key alone cannot establish which save owns those files.

Local evidence under `surveys/evidence/migration-20261220/workshop-identity/`
includes `site-sweep.log` and `migration-sitekey-sweep.log`. Keep
[UPGRADE-1 and MAN-WORKSHOP-1](../TESTING.md#workflow-checks) separate.
These fixtures cannot verify live native marks, a packaged Workshop reload
or multiplayer.

## Live upgrade and interrupted writes

[UPGRADE-1](../OVERNIGHT_2026-12-20.md) used a disposable Flower Hill slot
on public build `25c710534b58` with Loader 4.0.6. The live starting ZIP was a
local 0.9.3.3 build. The offline writer and reader above came directly from
the tagged source. Keep those two results separate.

All eight original native records, including order, IDs, coordinates, steps,
heights and the recorded operations, matched after reopening the site, drawing
an independent project and switching sources. The native 84% bank survived.
At `fc08cb8` #884, Dirt Town still listed the four Red pad sticks and four
Blue road sticks while the slip showed **S&D points** and **Saved project**.
The selected project contained 103 points. The matching original payload hash
was `f8f3bb28163980cbd9c50486bfc562a551f7f5790908b3faa820cb29ef0d051f`.
The [comparison helper](../compare_stakes.py) excludes the tick, player and
anchor header. Project point IDs and heights are checked separately.

The expanded migration fixture passed **243 checks** at `23429ac`. With
background writes on and off, a denied temporary file or denied replacement
kept the existing destination and the corresponding unnamed source intact.
Only a successful commit retires the matching source. A queued cleanup cannot
delete another game's later write. Opening the owners panel in another new
game no longer adopts a recovered unnamed table. Named Save As still carries
existing owners. These were local file tests only.

If the game reports a write failure, fix the folder and try a fresh **Save As**
before leaving. Check the files in the destination. A failed write can leave
that destination absent or stale. Copy any retained `~unsaved_` files aside
before starting another site. That name can be reused.

The [integration replay](../../mod/tests/playtest_integration.cpp) interrupted
Clear All and Import after 64 of 80 native pulls. With a new save reusing the
same storage address, all 80 replacement sticks stayed intact. A partial log
line paused both operations. A complete same-load Save As let them finish on
the correct layout. Replacement logs with identical size and write time were
also tested. No real save was deliberately interrupted.

In a rollback rehearsal, merely reading the new file with the older reader
left it intact. Editing a different bend with that old build rewrote the file
without its high bank or width rows. **Restore the matching output backup
before editing with the old mod.** Backups cannot recover rows erased before
the backup was taken.
