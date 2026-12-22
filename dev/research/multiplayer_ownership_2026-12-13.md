# Multiplayer: how a guest's stick edit reaches the host, and group ownership (static RE, 2026-12-13)

Static analysis only (capstone + pefile). Nothing was run in a session. All addresses are **RVAs** (image base
0x140000000). Two builds were read:

- **`5c25db8fe242`** (0.2.0, the build the mod was made on): a copy of the exe kept in an earlier scratch folder
  (32,745,472 bytes).
- **`25c710534b58`**: the exe Steam installed on 2026-12-13 at 18:32 (33,303,552 bytes). `5c25db8fe242` is no longer
  in `dirttown.exe`. **Dirt Town Mod Loader 3.0.0 does not know this build**: its events (frame, tick) do not fire
  there, so nothing of this mod runs on it until the loader updates (HookCall still works, but the mod only installs
  its hooks from the frame event).

Confidence: **high** = disassembly read and two paths agree; **medium** = structure clear, a detail inferred;
**low** = a guess.

## 1. The path of a guest's edit (high)

1. Guest: the stick tool calls `RequestStickEdit(g, &op)` (5c25 `0x1105C20`, 25c7 `0x1170A20`). A guest is
   `g+session && g+0x1A1C && !g+host && !g+0x16290` (5c25 offsets; see section 5 for 25c7). The op is validated
   against the guest's sticks plus its pending ops, logged `tick %d sticks area %d %s asked of the host`, and
   **pushed into a `std::vector<StickOp>` at `g+0x1A20`** (begin/end/cap, 28-byte records; `0x1105EEA..0x110614B`).
   It is **not applied on the guest**. The function returns 1.
2. The vector is drained by the net send code (reads/zeroes `g+0x1A20..0x1A30` in `0xB4A010`, medium) into a frame of
   **kind 0x22**. Payload (from the decoder below): `[0]=0x22, [1]=area, [2]=kind (<=4), [3..6]=id, [7]=road (0/1),
   [8..11]=steps, then x, z, y floats`.
3. Host: the net pump (`0xB5CFB0`) calls the **frame dispatcher**
   `Dispatch(Net* net /*rcx*/, G* site /*rdx -> r13*/, Peer* peer /*r8 -> r14*/, vector<u8>* frame /*r9*/)`
   at two places. `site` is the same object as the stick object `g` (`g+0x16308` is the loader's in-session flag at
   `site+0x16308`, `g+0x15C14` its player number).
4. In the dispatcher, case 0x22 (5c25 `0xB5AB40`): `if (!net->isHost /*byte [net+0x1B9C]*/) drop;`
   `op = {}` (road = 1); `if (!Decode(frame, size, &op)) report malformed; else ApplyStickEditLogged(site, &op)`.
   `ApplyStickEditLogged` (5c25 `0x11056E0`) is the same validate + apply + cache rebuild + dirty bits + log the host's
   own stick tool ends in (research/stick_functions.md section 1). Its return value is ignored here.
5. The host's dirty bits (`g+0x1A38/0x1A39`) make it send the changed area to every guest, which replaces its copy
   (`0x1106450`, "from the host").

**The sender is known at the apply** (high): `peer+8` is the sender's player number. The dispatcher reads it
(`mov ecx, [r14+8]` at 5c25 `0xB5064A`, `mov r9d, [r14+8]` at 25c7 `0xBC4399`) and passes it as the `player %d` of
its own log lines ("net: player %d sent a frame of kind 0x%02x ...", 5c25 `0xB50D55`; "net: a malformed %s frame of
%zu byte(s) from player %d" reads `[r8+8]`, 25c7 `0xB8C599`). The pump tests `[peer+8] < 0` before calling the
dispatcher (a link not yet on the roster).

**A refused op leaves nothing behind** (high): the guest never applied it, only queued it, and the queue is drained
on sending. When `ApplyStickEditLogged` refuses (validator message), it logs and returns 0 without setting dirty bits
(`0x1105910..0x110592E` -> `0x11058B1`); skipping the call has the same effect. **There is no message back to the
guest**: the dispatcher sends nothing on a refusal. So the guest's stick simply does not appear.

## 2. Addresses used by the mod (`mod/src/mpowner.h`, keyed by `ml->game_id`)

| what | 5c25db8fe242 | 25c710534b58 | check |
|---|---|---|---|
| Dispatch (frame dispatcher) | `0xB505A0` | `0xBC42E0` | fn+0 `41 57 41 56 41 55 41 54 55 57 56 53 48 81 EC E8 0A 00 00` |
| its calls (hooked: note the sender) | `0xB5D143`, `0xB5D1B1` | `0xBD08B3`, `0xBD0921` | E8 to Dispatch (HookCall checks too) |
| `mov r13, rdx; mov r14, r8` | `0xB50618` | `0xBC4359` | `49 89 D5 4D 89 C6` |
| sender read `[r14+8]` | `0xB5064A` | `0xBC4399` | `41 8B 4E 08` / `45 8B 4E 08` |
| Decode0x22(frame, size, &op) | `0x81E4D0` | `0x8840F0` | fn+0 `49 89 C9 48 85 D2 7E 11 80 39 22 0F 95 C0` |
| its call | `0xB5ABA2` | `0xBCC0A6` | E8 to Decode0x22 |
| the apply call (hooked: refuse) | `0xB5ABBA` | `0xBCC0BE` | 11 bytes before: `48 8D 94 24 60 06 00 00 4C 89 E9` (lea rdx,[rsp+0x660]; mov rcx,r13); E8 to Apply |
| ApplyStickEditLogged | `0x11056E0` | `0x11704E0` | fn+0 `41 57 41 56 41 55 41 54 55 57 56 53 48 81 EC C8 00 00 00`, fn+0x4A `48 8D A9 3C 1A 00 00 48 8D B9 10 16 00 00` |

How the 25c7 addresses were found (so the next build can be done the same way): the decoder by its bytes (two hits:
kind 0x22 and kind 0x27, pick 0x22); its only caller; the next `call` after it is the apply (confirmed by the apply's
own pattern, research/stick_functions.md section 7, which still matches at fn+0x4A); the function containing the
caller is the dispatcher; its two callers are the dispatch sites. Script: `find.py` in the scratch folder (not kept).

Both builds' dispatchers have the same prologue, the same `r13 = site, r14 = peer` set-up and the same 0x22 case;
the frame kind numbers did not change (25c7 accepts kinds up to 0x35, 5c25 up to 0x31).

## 3. The hooks (what the mod does)

- **Not installed** in single player, on a guest, or on a host until it turns checking on (the frame event sees
  `ml->Session(&p) == 1 && p == 0 && table.on`). So single player runs the game's code untouched, and the DLL stays
  hot-reloadable there (HookCall pins a DLL).
- Every check in the table above must pass, else nothing is hooked and the log says `PATTERN MISMATCH` once. An
  unknown `game_id` logs "not one this mod knows".
- Dispatch hook (both sites): reads `peer+8` under SEH, stores it with the thread id, calls the original, restores.
- Apply hook: if checking is on, the sender was noted on this thread, and `owners::Allowed(mask[op.area], sender)`
  is false: the op is dropped (`return false`) and queued for a host note + log line. Otherwise the original is
  called. An op with no known sender is let through (counted, logged once): a fail-open, so a chained mod or a
  path we did not see cannot lock players out.
- The host (player 0) is never refused; its own edits do not pass through these calls anyway (they go
  `RequestStickEdit` -> tail jump to the apply).

Risks (medium): the two hooks are installed one after the other while the game runs (the loader writes each call
offset atomically); an op that arrives in between is let through. If another mod hooks the same apply call and is
called first, our hook still runs (chained) and the thread check keeps the sender right. Threads: the pump, the
dispatcher and the apply run on the game's main thread (the apply rebuilds the area cache, which only the main
thread does; medium).

## 4. Players: numbers yes, names maybe (medium / low)

- **Loader Session API** (SDK `modloader.h`, API version 5, loader 2.3.1+): `int Session(int* player)` = 1 in a session,
  `*player` = this game's number, 0 = host. There is **no player list** in the SDK. The loader finds the fields by
  pattern (`luau_bridge.cpp FindSession`, from the string "not in this session"): 5c25 in-session `site+0x16308`,
  this player `site+0x15C14`, simulators `site+0x15C18` (from the loader's log).
- **Roster** (medium): `site+0x16278 .. +0x16280` (5c25), `site+0x15C18 .. +0x15C20` (25c7) is a vector of 0x28-byte
  records `{i32 player; pad; std::string ...}`; the "{0} joined" notice (`0xB191F0`, 5c25) compares `[record+0]` with
  this game's player number. 5c25 formats "{0} joined" once from `"Player {0}"` and once from the record's string
  (`[rbx+8]` data, `[rbx+0x10]` size): probably a display name, **low** confidence. In 25c7 only one "{0} joined"
  reference is left. The mod therefore **does not read names**: groups are given to player numbers (what the game's
  own notices say: "Player {0}"), and each guest sees its number in the panel.
- Player numbers: in join order; "net: back with the host as player %d after ..." suggests a reconnect keeps it;
  a fresh join may get a new one (unverified, test P8).

## 5. Build 25c710534b58: other offsets that moved (for gamefn.h / stick_functions.md, unverified beyond this)

| | 5c25 | 25c7 |
|---|---|---|
| RequestStickEdit | `0x1105C20` | `0x1170A20` (its fn+0x18 pattern no longer matches: the flag offsets inside changed) |
| ApplyStickEditLogged | `0x11056E0` | `0x11704E0` |
| ValidateStickOp | `0x4CA460` | `0x514060` |
| playing a take | `g+0x1630A` | `g+0x15CAA` |
| in session | `g+0x16308` | `g+0x15CA8` |
| is host | `g+0x15B59` | `g+0x154E9` |
| (client gate) | `g+0x16290` | `g+0x15C30` |
| this game's player | `g+0x15C14` | `g+0x155B4` |
| roster vector | `g+0x16278` | `g+0x15C18` |
| areas, ctx, pending queue | `g+0x1610`, `+0x1A3C`, `+0x1A20` | unchanged |

`gamefn.h` and `dt_game.h` only accept 5c25, so on 25c7 the mod's live-stick functions are off until ported.

## 6. Patch notes of 2026-12-13, checked against the 25c7 exe

- "Joining a session downloads the host's mods, for that session only": the new strings are about mods **the game
  loads** ("the host's mod set names '%s' ..., which no game loads", "Getting the host's mod {0} from the Workshop",
  "You play with the host's mods: {0} of your own are off for this game"). Code mods are loaded by the third-party
  loader (`version.dll`), not the game, so guests most likely do **not** get this DLL from the host (medium). The
  design does not need them to: only the host's game checks.
- "'Area' is now called 'group' everywhere": the mod's new UI says "group". The game's own log strings in 25c7 still
  say "area" ("tick %d sticks area %d %s asked of the host").

## 6b. Build 8bc760ee0dcf: sending an area to the guests (read 2026-12-22)

- `ApplyStickEditLogged` (`0x11C4FD0`) sets one bit per area when `g+0x163B8`, `g+0x1A5C` and `g+0x15B39` are all set:
  `g+0x1A79` for steps, `g+0x1A78` for the other kinds. Nothing else sets them, so a direct write to a stick is never sent.
- The send loop (`0xBEFE10`) sends the whole area: `0x1A78` bits at once, `0x1A79` bits every N ticks. It clears what it sent.
- The frame (kind 0x23, encoder `0x8E06B0`) carries id, x, z, mark, base and steps as raw values. Nothing is rounded.
- `gfn::Share` sets the `0x1A79` bit after a direct write, under the same three conditions.

## 7. Not done / unverified

- Nothing ran in a session (no way to test yet): tests P1-P9 in TESTING.md.
- No message reaches a refused guest (the game has no path for it). A cooperative guest-side check (hooking the
  guest's tool calls to `RequestStickEdit` and refusing before the request is sent) is possible (5c25 call sites
  `0x1106D98` plant, `0x11067D6` pull, `0x11068D4` steps, `0x11069AD` road/pad, `0x8ABBDC` remove sticks), but only
  helps guests who run the mod and imported the table; left out to keep the change small.
- Player names (section 4) not used.
