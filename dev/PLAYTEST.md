# Agent-assisted solo playtests

Choose one [batch](checklist/RUNS.md) per approved run, normally 5–10 cases around the same controls. Use [a numbered sheet](checklist/README.md#choose-cases-for-a-recording) for the verified build and edition. Start with `--next` for solo discovery or select the requested cases for a retest. The queue never starts a run.

## Debug recording during normal play

Set `playtest mode = debug` in `mod_configs\survey_design.ini` and load the site. Bandicam is optional. Tap **Alt+End** to bookmark an issue, release both keys to request an F8 dump and keep playing for five seconds. Rebind `debug bookmark` in **Map > Keys F1 > Change keys**. Switch back to `off` when finished.

The bookmark toast confirms local queuing. Check **Esc > Open Dumps Folder** for the ZIP and match it with the S&D snapshot. If the game does not confirm a dump, check for the ZIP before pressing **F8** manually. Stay focused on the game and release modifiers within two seconds. Typing and key capture block the shortcut. Automatic alerts never request dumps.

From the checkout root, run `python -I dev/evidence.py --journal-only` and open the printed HTML path in a local browser. This reviews the latest journal without scanning dump ZIPs. Use `--journal-only --list` and `--session ID` for another run, `--evidence FOLDER` for custom output, or `--out FOLDER` to keep reports separate. Search a tool, action or value, filter for bookmarks and alerts, or click a sequence number for raw details. A request records intent. Check the subsequent commit, save result, state and footage for the outcome.

The report matches local journal timestamps to `dirttown` and `bandicam` MP4 filenames and movie durations in `E:\S&D\VideoDumps`. Select an offset to seek in the local player. Use `--videos FOLDER` for another location. A positive `--video-shift 0.5` moves all clip starts half a second later. Check alignment visually, especially after recording pauses or clock changes. Overlaps show all candidates and gaps stay unlinked. The recorder never starts Bandicam or uploads files.

- Default history is 5 Hz (`debug sample hz`, 1 to 10). A one-second overview, map actions, state changes and timing events persist without a bookmark. Bookmarks and alerts retain up to 30 seconds of past samples plus five seconds at the selected rate. Changing save or site clears pending history.
- A failed project write, background save failure, tracking timeout, loss of coverage or pose, or sampled off-plane warning can trigger a review. These signals alone cannot establish a defect. Machine readings depend on solo support, active tracking and available inputs. The recorder does not replace F8 measurements, native stake comparisons or screenshots.
- `debug limit mb` defaults to 64 MiB per journal (1 to 512). The budget reserves space for event metadata. On `debug_limit` the extra stream stops. Regular events, timing data and F8 captures continue. Older files are never deleted. Check dropped records and keep journals, video and reports private.

## Automated checks with Alt+End

Use a disposable single-player save, Num Lock on, default Steam install and output folder, and **playtest mode = debug**. Load the site and leave Dirt Town in front. Ask the agent to run a specific checklist item, then return focus to the game. Let the agent control the mouse and keyboard during the run. Switch away to stop subsequent input. This Windows tool checks focus before input but cannot prevent a focus change during a keypress. It never activates a window, launches the game or installs a build.

For on-foot demonstrations, screenshots and GIF footage, use the [Skydive playbook](SKYDIVE.md). The Python workflow below is separate.

## First run

From the repository root, run `python -I dev/evidence.py --list`. Match the session suffix to the running dirttown process ID. In PowerShell set `$session` to that numeric journal ID as a string. Verify the journal has a recent entry and `debug_start` lists `Alt+End`. Restore the original mode after the run.

1. Run `python -I dev/playtest.py $session capture`. Open the returned full-size image and read the snapshot. Start in the world with the map closed and no dialogs.
2. Use `python -I dev/playtest.py $session map --source 42`, replacing 42 with the inspected capture sequence. Allow more than five seconds between captures. The helper taps Alt+End and releases both keys. S&D requests the game dump automatically. Do not press F8 again. Check for a map event with open true, map_open true in the snapshot and a visible map in the image.
3. Inspect the toolbar against DD-1. For a menu, use `python -I dev/playtest.py $session click X Y WIDTH HEIGHT --source SEQ` with the button centre and dimensions in original screenshot pixels. Inspect the next frame. Click the same button again to close it. Verify each required menu interaction separately. Use another map action to restore the initial view and verify the closed state.
4. For a slow redraw, use capture again after it settles. If anything fails, inspect state before retrying. An action may already have taken effect. A missing F8, mismatched capture, stale build or incomplete journal leaves the check open.

Check `bookmark_seq` against the new `debug_bookmark` and `seq` against the following capture and paired ZIP. Use the **capture** sequence for `--source`. The helper waits five seconds for follow-up samples. Held wheel and mouse probes use direct F8 to preserve the held state. Mark these as screenshot-only captures without a bookmark. Offline review still accepts previous F8 bundles.

Other toggles are `world`, `slip`, `volumes` and `keys`. They require the recorded default binding. Verify the result visually. Input requires a recent source capture from this session and no intervening recorded changes except performance and periodic debug samples. The tool checks client size and cursor ownership for clicks. **Read the active tool and button label before clicking.** Even with edit false, NEW ROAD can be active. Some controls change data immediately. Keep the first run to viewing and opening menus. Drags, driving, text entry and save management still need manual input.

For a disposable solo source comparison, finish the draft, close the map and confirm the player is on foot with Grade Sticks stowed and tracking off. Run `python -I dev/playtest.py $session source --source SEQ` using the inspected F8 sequence. This sends Ctrl+F6 and records the change. The save remembers the choice. Check the same site and save in both captures. Game stakes uses `live: true`, while S&D points uses `independent: true` with the native reader off. A design file preview does not qualify. Compare the native stick records in the paired game dumps before and after switching back.

Run `python -I dev/compare_stakes.py SESSION:SEQ SESSION:SEQ` with two or more reviewed captures from the same named save. Add `--dumps FOLDER` for private copies of the original F8 ZIPs. The helper checks the paired screenshots and compares the native `sticks.toml` bytes, excluding only the tick, player and anchor line. An empty S&D project can coexist with native stakes. A missing native file is inconclusive. Unnamed captures cannot establish save identity. Run `python -I dev/test_compare_stakes.py` for the offline fixtures.

Use `hover`, `right-click` or `shift-click` with the same arguments as `click` to preview a target, choose a previous preset or check a snap. A Shift+click on a segment can insert a point. In EDIT, ordinary clicks are blocked. Use the `edit-` prefix for these four actions only after inspecting the active EDIT screenshot and identifying the intended control. To exit EDIT, open DRAW and click EDIT again, checking the new capture between actions. These clicks can change the design.

**New road.** Choose Edit > Draw > New road with the inspected Edit controls. The Edit tab stays highlighted, but the pen now owns clicks (`edit=false`, `draw_tool=1`). On an authorized disposable solo site, use `road-click X Y WIDTH HEIGHT --source SEQ` for each point and the visible Finish button. Inspect the destination, draft count and newest capture after each action. Ordinary left clicks and `edit-click` are refused during road drawing. After Finish check the native stakes and current mode before choosing Undo. Verify the original stake count and geometry after Undo.

Use `volume-details` for Ctrl+Shift+B once the capture shows volumes on. For SDE-10, `tracking-request` checks the on-foot Ctrl+T refusal only. Confirm the walker in the current image first. This action requires explicit solo and no-machine flags, closed map, stowed Grade Sticks and idle tracking. Never use it for machine tests.

For multi-selection, use `ctrl-click X Y WIDTH HEIGHT` to toggle one stick or `box X1 Y1 X2 Y2 WIDTH HEIGHT` to Shift-drag from empty terrain. Both require VIEW with EDIT off. Check the screenshot for any active drawing tool first. Inspect the rings and the selected count after release. The snapshot names only the primary stick.

**Newer shortcuts.** Each takes `--source SEQ`, needs its default key and a solo site with the map closed, Grade Sticks stowed and tracking off. A blank Test Drive works except where a named save is listed.

| Action | Key | Where |
|---|---|---|
| `add-point` | Alt+Insert | On foot, named save. Changes the design |
| `bake-preview` | Ctrl+Num6 | On foot, named save, one road point selected |
| `machine-list`, `machine-return` | Alt+V, Alt+Home | On foot or seated, parked. Return changes seats |
| `limiter-cycle`, `limiter-toggle` | Alt+F7, Alt+T | Seated. Changes the saved limiter mode |
| `slip-view`, `minimap-in`, `minimap-out` | Ctrl+Shift+Home, Ctrl+=, Ctrl+- | On foot or seated |

The result is inconclusive unless the journal shows that one shortcut and no other. Limiter actions also check the mode, and a bake preview must leave Undo unchanged. The journal cannot show a clash with a game key, so check the image. The helper cannot click a machine list row or press Alt+Home twice quickly.

## Evidence, fixes and documentation

At handoff, review each observed case against its [checklist](CHECKLIST.md) expectation and capture target. Fill its Result line, retain the evidence reference and run `python -I dev/checklist.py --progress --edition EDITION --build ID` with the tested values. Include the private progress link, outstanding bugs and missing guide shots in the handoff. Repeat after verified guide edits. Keep proposed changes open until applied and checked.

Each action writes an illustrated Markdown note, action JSON, snapshot and original UI JPEG under `surveys/playtest/SESSION/SEQ/`. Complete the note with the checklist ID, expectation, journal observations, visible result and verdict. Reopening a capture preserves written notes. To practice offline, run `python -I dev/playtest.py 134418937385898591_38504 review 99` on the original recording machine. This Flower Hill frame shows B4 and a same-colour warning. It supports only the toolbar layout portion of DD-1.

Run `python -I dev/evidence.py --session $session --out surveys/evidence/$session` for the full report and proposed checks. Compare the recorded commit with the tested build. A dirty build needs a separate record of the exact changes. Tick [TESTING.md](TESTING.md) only when all conditions are demonstrated. For a bug, keep the failing note, steps and starting save, fix the cause, add a regression test, rebuild and rerun on the same starting state after loading the new build. Cross-link the two notes and compare the recorded commits.

For verified guide changes, follow [SCREENSHOTS.md](SCREENSHOTS.md). Record the source session, sequence, dump and crop. Check for private details and debug banners. Copy only the reviewed image into docs/images, update GUIDE.md with the observed labels and alt text, rebuild with `python docs/build_manual.py` and inspect the rendered page. Keep raw dumps and local reports private.

## Multiplayer reports

Reserve host and guest checks for two players. A tester can send a report without providing a save or full dump. Ask both sides to identify the same attempt and include the following.

- Checklist ID, attempt label, host or guest, game build, loader and mod versions
- Starting state, relevant settings, numbered actions and which player performed each
- Expected and actual result on each side, including what persisted after rejoining
- Time with zone, screenshot, session and sequence or F8 ID, relevant redacted journal excerpt

If a tester wants to provide an F8 ZIP, ask them to review it for account details, screenshots, logs and other players' information first. They can send it privately in a Discord DM to Stickypow2821 (username `stickypow_2821`) and identify it in the report by date, time and host or guest role. Keep the ZIP and full filename out of public reports.

Record one-sided reports as reported. Check both perspectives before closing a synchronization or ownership test. Leave missing evidence open.

Run `python -I dev/test_playtest.py` to exercise offline pairing and input guards without sending input.
