# Feature ledger (what is waiting for an in-game test)

One row per merge to `main` since the game was last available. Work down it in order at the next play-test. A feature
that fails and can't be fixed quickly: `git revert -m 1 <merge>`. Workflow: `WAVE5.md`, "Offline workflow".

Game status: `untested` / `passed` / `failed` / `reverted`. Risk: what could hurt a player's save or game if it's wrong.

| # | Feature | Branch | Merge | TESTING.md section | Setting toggle | Risk | Game status |
|---|---|---|---|---|---|---|---|
| 0 | Waves 1-4 (as one block; merged before this ledger) | `wave1-*`..`wave4-fixes` (deleted) | up to `6d02498` | W1, W1G, W2, W2G, W3C, W3O, W3G, W4, DD | - | medium | untested |
| 1 | Hitch log: frames > 100 ms write the mod's per-layer/per-hook cost (`hitch` events); review lists spike frames | `w5/hitch-log` | `aa09083` | Wave 5: hitch log (HL-1..5) | `playtest mode` (off unless benchmark/record/guided) | low (evidence-only; timers already existed) | untested |
| 2 | Loop roads: a road colour closed in the mod's order (Ctrl+Num7 on / tidy / twice off, Ctrl+Num1 swap), graded via the blade hook; road edges along whole roads; **blades follow curves on by default** | `w5/closed-loop` | `d8baf89` | Wave 5: loop roads (LP-1..12) | `blades follow curves` (now default on; off = old behaviour) | medium (per-save `<save>_loops.txt`; default change affects every road with a curve) | untested |
| 3 | Legend shows locked colours: padlock on the swatch, "LOCKED", empty locked colours listed; full lock tooltip | `w5/legend-locks` | `9426d5b` | Wave 5: legend shows locked colours (LL-1..4) | - | low (map drawing only) | untested |
| 4 | Loop fixes: order kept while a load settles (R-LOOP-1); undo keeps a loop's slots / survives CLEAR; closing leg drawn; profile stretch from R1; loops not read from the per-map seed; export once per stick; cross-slope wraps the seam; loop keys need CanEdit | `w5/loop-load-guard` | `0130214` | Wave 5: loop roads (LP-5/6/8/10/11 extended, LP-13..17) | - | medium (loop order file written on sync / undo / save prune) | untested |
| 5 | ImGui context bound at the top of each frame, before `Update` reads it (Gemini R2 #1: likely first-frame crash after a load) | `w5/imgui-context` | `df16bd4` | Wave 4 (W4-04, W4-04b) | - | low (one frame-order change; rig covers no-ImGui and bound frames) | untested |
| 6 | NEW ROAD Lock buttons lock the value the preview showed (were 0.50 m / 0 % / H 0 / 0 deg); refuse with a note before any preview (Gemini R2 #3) | `w5/pen-locks` | `4aff562` | Wave 2 (W2-5), Wave 4 (W4-09b) | - | low (map tool UI only) | untested |
| 7 | Round-2 playtest fixes: deleted-stick undo keeps road/pad mode (#28); freeform pad readout (#4); locked colours refuse typed heights, the stick menu and ramp/finding clicks (#5, #6/#18); cancelled box select never pans (#20); first-person cycle survives camera sway (#14) | `w5/r2-fixes` | `1516f08` | Wave 5: round-2 playtest fixes (R2-4..R2-28); RR1/RR6/LP-3/W2G-1/W3C-01 text | - | low (map UI and refusals; one FP targeting rule) | untested |
| 8 | Road profile along the curved centreline (arc chainage, the overlay's heights on arcs); a bend's stick at its arc's middle; ties to another road shown; curves off: old chords | `w5/profile-arc` | `c380e06` | Wave 5: profile arc chainage (PA-1..7) | `road curves` (off = old chord profile) | low (PROFILE panel display only; marker drags still edit sticks) | untested |
