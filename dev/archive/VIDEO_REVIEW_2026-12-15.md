# Video + dump review — 2026-12-15 evening session (installed build `6901d44`, log says 0.8.3)

Sources
- Video: `C:\Users\AJFon\Videos\Bandicam\bandicam 2026-12-15 23-36-51-539.mp4` (9:37, 1920x1080 downscaled
  from the 2560x1369 game window). Video t=0 is about 23:36:51.5, so `clock = 23:36:51 + t`.
- F8 dumps: `231027_t5061` (before the recording), `234459_t27847` (= video t≈488),
  `234624_t32773` (= t≈573, Esc/VALLEY screen, not a shot).
- `mods\modloader.log` from the same session.
- Frames and crops: `DT\captures\bandicam_2026-12-15\` (crops at the top level, untouched frames in `full\`).
  How they were made: ffmpeg from `uv run --with imageio-ffmpeg` (no system ffmpeg), contact sheet every 3 s, then
  single frames at the times below. Repeat with `uv run dev/video_frames.py` (sheets / frames / crop).

Session outline: start → SETTINGS → empty map → key card (t 36–45) → planting R1 on foot (t 50–100) →
DRAW > NEW ROAD, red road and bend/bank edits (t 120–290) → ROAD PROFILE (t 312) → cut/fill tint on (t 318+) →
red road made a 5-stick loop, banks up to 20 % (t 336–400) → blue pad inside it (t 411–425) → world views
(t 432–453) → QUANTITIES (t 456–495, dump at 488) → yellow road (t 513) → maximized map (t 531–546) →
CHECK DESIGN (t 562) → Esc menu + dump (t 573).

## Shot candidates (nothing ticked; review before using)

Video frames are 1920x1080 and the job note (Ore) is in every frame. For published images prefer an F8 retake
at native resolution; these show the framing works.

| Target | Candidate | Verdict |
|---|---|---|
| #14 / #20 / R3 `key_card.png` | `key_card_t040.jpg` | **Strong.** Two columns, default bindings, has Ctrl+Num4 snap, Ctrl+Num6 bake, Ctrl+Num9/3 bank, Num+, Num/ ramp. Only gap: 1920 video, not native. One F8 with the card open makes it final. |
| N1 `curves_indicator_slip.png` | `curves_not_in_effect_slip_t040.jpg` | **Usable but blemished**: the reason wraps mid-word (`straigh` / `t lines`). Fix the wrap first (finding 2), then retake. |
| W3O `road_profile.png` | `road_profile_t312.jpg` | **Partial.** Profile, selected marker, brown/blue lines, R3 card. Problems: the PROFILE tooltip covers the EDIT row; grey "current" line is hidden under brown (nothing dug); -59.3 % leg and TOO STEEP make the design look broken. Retake with the mouse off the toolbar on a tamer road. |
| W3C `check_design.png` | `check_design_t562.jpg` | **Partial.** Warning (3) + Advisory (1) list over the map. The CHECK DESIGN tooltip covers the first warning. Retake with no hover, and with a finding selected so its sticks highlight. |
| QTY `remaining_work.png` | `remaining_work_slip_t561.jpg`, `full\t570.jpg` | **Partial.** Slip shows ORIGINAL CUT/FILL/NET, REMAINING, COMPLETE 3.9 %. Nothing dug yet, and two slip lines wrap mid-word (`m`/`ore`, `aga`/`in`). Retake after some grading. |
| #9 `volumes_slip.png` style | `quantities_menu_blue_pad_t492.jpg` (= dump 234459) | Slip with VOLUMES 100 %, ORIGINAL rows and the Blue pad cut 7756 / fill 658 row; map has QUANTITIES open (UNFINISHED, TOLERANCE, REFRESH). Good reference for a QUANTITIES-menu shot. |
| #41 vehicle footprint (VM6–VM8) | `vehicle_footprint_t537.jpg` | **Strong for content**: excavator footprint on the ring road, `excavator 4.7 x 3.5 m, turns on the spot / turns in 5.8 m`. The label sits on rings 9–11, so it's busy. Real sizes or placeholders? Check against VM1–VM4. |
| R2 `map_cutfill_tint.jpg` | `map_edit_bend_card_tint_t324.jpg` | **Good framing**: tint bends with the curves, side slopes fan out, bend card shows RADIUS/BANK. EDIT row is on and the key card is open beside it (crop is fine). Ground is undug, so it is all "proposed" tint. |
| #4 / row 31 `map_overview.jpg` | `map_maximized_overview_t537.jpg` | Maximized map, EDIT off, 3 colours in legend. No `(hidden)` colour, and the card is open. Good base; retake with one swatch hidden and no selection. |
| #5 / row 32 `map_edit.jpg` | `map_edit_ramp_card_t264.jpg`, `map_draw_menu_t123.jpg` | t264: EDIT row (ADD TO: AS SELECTED, IS: ROAD…), R4 card with RAMP FROM HERE / TO HERE, toast. Card text is clipped (finding 3). t123: the DRAW menu open (EDIT / NEW ROAD / NEW PAD) on an empty map. |
| #12 `road_curves_map.jpg` | dump `231027_t5061` `shot_ui.jpg` | **Strong**: native 2560, S-curve with PC, `PT/PC`, PT, rings 1–11. EDIT row on, so crop below the toolbar. |
| #25 / H2 banked world | `full\t448.5.jpg`, `full\t264.jpg` (right half), `full\t570.jpg` | World ribbon in the new cut/fill colours (blue = fill), `bank 20% R 30 high side ->`, machines in frame. No machine on it and the bank is extreme, so it's a reference, not the hero. |

## Findings

Status 2026-12-16: 1-5, 7 and 9 fixed on main (Wave 9, see HANDOFF); 6 checked, not a bug (R1 was gone before
NEW ROAD; NEW ROAD only uses an empty colour). 8 open.

1. **REFRESH QUANTITIES refuses while volumes are off.** Toast/slip: `Volumes: not refreshed (volumes are off: press
   the volumes key)` (t 480). `modloader.log` has **35** of these lines, so it also fires on its own (each design
   change?) = log spam. Suggest: the map button turns volumes on and measures, and log it once.
2. **Slip text wraps mid-word / mid-number.** `game's straigh|t lines` (curves box), `m|ore earthwork`,
   `press volumes aga|in`, and in dump 231027 `N -173|.320`. Wrap on spaces.
3. **Stick card text clipped on the right:** `no bend here (a bend needs a stick either sid` (t 264, t 537, dump
   231027). Wrap it or shorten it.
4. **Tooltips cover what they describe.** PROFILE tooltip sits over the EDIT row (t 312); CHECK DESIGN tooltip sits
   over the first warning (t 562). Place them below the panel or offset them.
5. **Stale status line.** t 66: slip footer says `No stake selected` while STAKEOUT shows `Red road 1/1 ID 1`. The log
   has 12× `No stake selected` early on.
6. **Undo order oddity, worth a check.** After `Undone New Red road (3): 3 stick(s) back`, the next undo is
   `Undone Height 1 stick (Red): 0 stick(s) back, 1 no longer there`. R1 was planted and raised (28.40, 28.50)
   *before* NEW ROAD. If NEW ROAD started from R1, undoing the road may have deleted a stick that existed before
   it.
7. **Bank goes to 20 % on R 30 with no warning.** `R1 bank 20.0%` (the cap, pressed 3 more times). CHECK DESIGN lists
   grades only and doesn't mention it. Decide whether a bank over some limit should be an advisory.
8. **Mod draw cost with tint + ring road.** perf lines: drawing avg 0.06 ms at start → **1.39 ms** with the tinted
   5-bend loop, 917 frames over 2 ms in that minute (107 fps). The volumes measure produced one 288 ms frame. Startup
   update max 115 ms. Not a bug, but it's the case to profile (map_draw_perf).
9. **COMPLETE 3.9 % before any digging.** REMAINING moved only ~0.2 % from ORIGINAL (cut 11194→11168, fill
   17926→17884). This is probably cells already inside the 38 cm tolerance. Check the label explains that, or a new
   player reads it as progress.
10. CHECK DESIGN shows 15 % as "max" and 10 % as "OK limit". The card says TOO STEEP at 17.6 % and the world says
    RISKY at 11.6 %. They agree, and it reads well.
11. Version string: the log still says `survey_design 0.8.3` (expected until the 0.9.0 bump, per HANDOFF).
12. Game side, not ours: `ground probe (dump): ... 4095 of 4096 differ` appears in every dump back to 2026-12-12.
    Pre-existing, ignore.
