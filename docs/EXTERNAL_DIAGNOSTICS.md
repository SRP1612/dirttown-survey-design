# External diagnostics for S&D test hosts

This opt-in interface lets a trusted local helper report a hosted session
and request a diagnostic capture. S&D reads and writes three files on the
game PC. It opens no network port and sends nothing to Discord. A bot on
another machine still needs a local helper. Keep tester notes on the bot
side and associate them with the request ID.

## Host setup

Before starting Dirt Town, edit `mod_configs\survey_design.ini` on the host.

```ini
external diagnostics = on
playtest mode = debug
```

The first setting defaults to `off`. For status alone, leave playtest mode
off. Use one running game and one helper per private local output folder.
The three files live in `<output folder>\diagnostics\`, normally
`mod_configs\survey_design\diagnostics\` under the game folder. With Proton,
use the corresponding local filesystem paths. Keep the folder private.
Anyone able to write there could request a screenshot while testing.
Turn both settings off when done.

## Read status

Read `status.json` as UTF-8 JSON and close it promptly. While a site is
loaded S&D replaces it about every two seconds. This illustrative example
uses placeholder build values.

```json
{
  "schema": 1,
  "utc_ms": 1798668000000,
  "role": "host",
  "save": "test-yard",
  "game_version": "example",
  "game_build": "example",
  "mod_version": "example",
  "revision": "example",
  "edition": "Standalone",
  "debug_recording": true,
  "sync_peers": 2,
  "request_id": "134431416000000000-1234-7"
}
```

- Check freshness on the host PC. Treat a missing, unreadable or unknown
  schema, a future timestamp, or an age of 10 seconds or more as unavailable.
  Both JSON files use UTC milliseconds since the Unix epoch. A crash or a
  paused frame loop can leave a file behind.
- Report hosting only for a fresh `host` role. Other roles are `guest`,
  `solo`, `joining` and `unknown`. This heartbeat cannot prove another
  player can connect.
- Use `schema` to decide whether a helper can read the files. Report
  `mod_version`, `revision` and `game_build` without requiring exact values,
  so a new beta with the same schema needs no helper update.
- `save` is S&D's private host save identifier, or `null` when unavailable.
  Map it to an approved display name before posting. Game metadata can be
  missing or null. Editions are `Plugin`, `Standalone` and `Complete`.
- `sync_peers` counts observed Auto sync peers excluding the host, or is
  `null` when unavailable. It cannot establish the total player count.
- A non-null `request_id` is an opaque single-use string offered to a
  multiplayer host in debug mode. Keep it private. A null value means the
  helper should disable capture requests for now.

## Request one bookmark

1. Allow only trusted testers. Read fresh status when the command arrives.
   Save the note, time and offered ID privately. Send one request at a time.
2. Write only that ID as ASCII with an optional LF or CRLF. Close the
   temporary file and rename it to `bookmark.request` in the same directory.
   Do not put JSON, chat text, keys or paths in the request.
3. S&D polls about twice a second. IDs expire after 10 seconds. Accepting
   one invalidates all outstanding IDs and starts a 10-second cooldown.
   Old, malformed or repeated requests produce no new result. Never replay
   a request automatically after a timeout or restart.
4. Wait up to 25 seconds for `bookmark.result.json` with schema 1 and the
   exact ID. The previous result stays in place until replaced. If no
   match arrives, report the outcome as unknown and check the host locally.

```json
{
  "schema": 1,
  "request_id": "134431416000000000-1234-7",
  "utc_ms": 1798668001500,
  "journal_queued": true,
  "dump": "complete",
  "zip_suffix": "20261230-162000_t988.zip"
}
```

| Dump outcome | What the helper can report |
| --- | --- |
| `complete` | The game finished the ZIP and S&D attached its log with this ID. |
| `zip_only` | The game reported a ZIP but the S&D attachment failed. Check the ZIP locally. |
| `attachment_unconfirmed` | The game finished the ZIP. S&D could not confirm the log write in time. Check before copying. |
| `input_blocked` | Typing, binding capture or held modifiers prevented an F8 request. Betas through B034.14 also return it when the game is not focused. |
| `busy` | Another capture or key action was in progress. |
| `not_sent` | S&D could not identify the game window, or an input check prevented the F8 tap. |
| `unconfirmed` | No matching game completion was observed within five seconds. Check for a late ZIP. |
| `cancelled` | Session or recorder context changed. Check locally for any files already written. |

## Collect evidence privately

`journal_queued` reports whether the recorder accepted the bookmark.
The journal and ZIP can succeed independently. Allow at least five seconds
of continued play after the mark. Check for a `debug_bookmark` row with
the matching `request_id` in `<output folder>\evidence\*.jsonl`.
The journal writer is asynchronous and has a recording budget.

Use **Esc > Open Dumps Folder** to find the ZIP name. On Proton, use the
[Linux file manager steps](GUIDE.md#f8-debug-dumps-and-bug-reporting)
to find the folder for the copy and account you launched. Match
the end of the ZIP filename to `zip_suffix` when supplied. For a complete
capture verify the ID in `survey_design.log` inside the ZIP. If a later manual
F8 is added, label it supplemental and keep the original request outcome.
Do not pair a dump solely because it is the newest file. Avoid manual
F8 during a request. The game log identifies the next dump by sequence,
without identifying which input initiated it. Hold no modifier keys on
the host PC, even in another program.

After B034.14, requests also work while Dirt Town is unfocused or minimized.
S&D sends the F8 tap to the game's own window without restoring it. While
minimized, expect `shot_ui.jpg` to show the site without menus or overlays.
A Windows probe confirmed that the game writes a full ZIP in both states.
On Proton, verify the request ID before relying on a background capture.
In B034.13 a Proton
host returned `complete` when focused and `input_blocked` when minimized.
The player's own bookmark shortcut still needs the game focused.

Minimizing alone saves little power. In one Windows session the game kept
rendering the site at over 110 frames per second with no UI drawn. Cap the
frame rate outside S&D to reduce GPU use. On Proton,
`VKD3D_FRAME_RATE=60` in the Steam launch options is untested here.

The host capture covers only the host. Ask the affected guest to press
**F8** at the same time. Review screenshots, account numbers, filenames,
save names, coordinates and logs before sending anything privately. See
the [reporting guide](GUIDE.md#f8-debug-dumps-and-bug-reporting).
