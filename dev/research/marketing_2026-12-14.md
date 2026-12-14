# Marketing & Presentation Analysis — Survey and Design (v0.8.0)

*Prepared 2026-12-14 for Dirt Town mod **Survey and Design** (Nexus Mods #397, GitHub `SRP1612/dirttown-survey-design`).*

---

## 1. Core Positioning Shift

Right now, the Nexus draft reads like a civil engineering spec sheet: it opens with *"easting, northing, elevation"*, puts *"Work in progress"* in paragraph two, and hides the most exciting features—banked turns, blades that follow curves, and sharing builds—at the bottom under scary *"Experimental"* warnings.

Most Dirt Town players are **sandbox earthmoving gamers**, not licensed surveyors. They download mods because they want **cleaner builds, less busywork, and cooler roads to drive and dig**. Lead with what they get to *build and drive*:

> **Old framing:** "Survey, design and check earthworks in game: a survey slip, the original ground, an editable site map with contours..."
> **New framing:** "Plan smooth curved roads, banked turns, and level pads on a live topo map—then let your dozer's Hold Grade follow the curve as you dig."

Keep the real surveying accuracy and Civil 3D round-trip—they give the mod huge credibility—just put them *after* the fun player outcomes.

---

## 2. Target Audiences & What Each Wants

| Audience | What They Want | What Makes Them Click Download |
|---|---|---|
| **1. Sandbox Earthmovers (Core Players)** | Less tedious running around planting sticks; smooth curved roads instead of jagged zigzags; clean pads without guessing heights. | Seeing a D11 carving a sweeping 11% banked turn with `Hold grade` locked onto the curve, plus a 2D map where you can click-and-drag sticks. |
| **2. Site Planners & Perfectionists** | Plan a whole map before touching a shovel; balance cut and fill so they don't run out of dirt; carve hillsides in clean layers. | Top-down parchment topo map with red/blue cut-fill tint, 2:1 side slopes to daylight, and live cubic-metre / cubic-yard volume totals. |
| **3. Co-op Hosts & Community Builders** | Share custom job sites or road challenges with friends; stop multiplayer guests from accidentally wrecking each other's grade sticks. | One-click `.dtdesign` export/import (with terrain matching and 1-key undo) and host-only colour locks (`Ctrl+G`). |
| **4. Real Operators, Surveyors & Engineers** | Real stakeout HUD, original-ground baselines, design-speed superelevation, and real CAD/Civil 3D workflows. | Seeing authentic terminology handled properly (`CROSS`, `BEND`, runoff, LandXML/DEM/PNEZD) without cluttering the game UI. |

---

## 3. Headline Hooks Ranked by Appeal

### #1. Smooth Curved Roads & Banked Turns (with Blades That Follow Them)
- **Player outcome:** Build real sweeping haul roads with banked bends instead of straight-line zigzags. Toggle **Blades follow curves (`Num+`)** and your dozer or grader's native **Hold grade** follows both the curve and the cross-slope automatically. You can also **bake** a banked road into ordinary grade sticks (`Ctrl+Num6`) so the game—and friends without the mod—can grade it natively.
- **Why #1:** Instant visual "wow" factor. Vanilla Dirt Town only connects road sticks with straight, flat segments. Seeing a D11 tilted into a glowing 11% banked curve is immediately legible in a 1-second thumbnail glance.
- **Best existing screenshots:** `blades_follow_curves.jpg` (D11 sitting `ON GRADE` on an 11% banked bend with `AUTO hold` active) and `bank_curve_world.jpg` (front 3/4 of the D11 pushing dirt down the banked ribbon). Supporting: `road_curves_world.jpg`, `road_curves_map.jpg`.

### #2. Plan Your Whole Site on a Live Topo Map
- **Player outcome:** Stop sprinting across hillsides to tweak one stick at a time. Press `Ctrl+M` to open a Dirt Town–styled contour map, turn on **EDIT**, and drag sticks, right-click to add corners, middle-click to delete, level a whole pad with `Num*`, or ramp a road evenly with `Num/`. Every edit uses the game's own stick tool and supports 50-step undo (`Num0`).
- **Why #2:** Solves the biggest day-to-day friction in vanilla Dirt Town. Every player who has ever tried to lay out a multi-stick pad or winding road feels this pain immediately.
- **Best existing screenshots:** `map_edit.jpg` (crisp topo contours, curved road with numbered rings, stick card, EDIT toolbar) and `map_overview.jpg` (multi-colour site with pads, roads, contours, and cut/fill tint).

### #3. See Your Grade While You Dig (3D World Overlay + Survey Slip)
- **Player outcome:** See pad edges, road slopes, and cut/fill heights right in the 3D world—on foot or from the cab—with clean detail modes (`Ctrl+I`) so the screen never gets cluttered. The parchment **Survey Slip** (`Ctrl+U`) tells you at a glance whether you're high (`CUT`), low (`FILL`), or `ON GRADE` right under your machine.
- **Why #3:** Bridges planning and digging. Players love using a sloped pad as a temporary layer to bench a steep hillside down safely.
- **Best existing screenshots:** `gallery_pad_slope_cut.jpg` (D11 benching a hillside inside a sloped blue pad with a curved road beside it), `gallery_road_and_pad_above.jpg`, `gallery_layered_cut_slip.jpg`, and `world_overlay_machine.jpg`.

### #4. Balance Your Dirt Before You Dig (Original Ground & Volumes)
- **Player outcome:** The mod automatically snapshots the untouched map on your first visit. Press `Ctrl+B` to see exact **CUT**, **FILL**, and **NET** (`spare` / `short`) in m³ or yd³—including curved roads, banks, and 2:1 side slopes out to daylight—so you know whether your build balances before you move a single bucket.
- **Why #4:** Deeply satisfying for sandbox planners and realism fans; gives a concrete goal ("get net dirt close to zero") to open-ended digging.
- **Best existing screenshots:** `volumes_slip.png` (`CUT 231 m³ / FILL 187 m³ / NET +44 m³ spare`) and `map_cutfill_tint.jpg` (dug pit with red/blue cut/fill tint and `VS NOW` / `ORIG` comparison).

### #5. Share Builds with Friends & Lock Colours in Co-op
- **Player outcome:** Export your entire layout—pads, roads, curve radii, and banks—as a tiny `.dtdesign` file (`Ctrl+E`). Friends drop it in `import\`, check the green `same terrain` match, and plant the whole site in two clicks (`Ctrl+J`), with 1-key undo. In multiplayer, the host can lock each stick colour to specific players (`Ctrl+G`)—and **only the host needs the mod**.
- **Why #5:** Unlocks community sharing (Discord build challenges, YouTube save packs) and solves a real co-op headache.
- **Best existing screenshots:** `map_import_list.jpg` (clean list of `.dtdesign` files with green `same terrain` badges and `PLANT` buttons).

### #6. Optional Civil 3D Round-Trip (For Pros)
- **Player outcome:** Export any Dirt Town map's terrain to LandXML, Esri DEM (`.asc`), or PNEZD CSV, design pads and roads in Autodesk Civil 3D, and bring feature lines straight back into the game—no Python required for the in-game route (optional Python helpers available separately).
- **Why #6:** Niche audience, massive "whoa, this mod is legit" prestige factor. Mention it proudly at the end of the feature list, not in the opening hook.
- **Best existing screenshots:** None yet (planned in `dev/SCREENSHOTS.md` Phase 2).

---

## 4. Audit of Existing Screenshots & What Is Missing

### Critique of Current Assets (`docs/images/`)
- **Retire `hero_overview.jpg` as the Nexus main image.** Right now it shows a player on a dirt bike in tall grass surrounded by a confusing spiderweb of 7 overlapping colours, a giant green pyramid spike, a red warning (`R 15 does not fit`), and `HERE: off design`. It makes the mod look messy and hard to understand.
- **Promote `blades_follow_curves.jpg` or `bank_curve_world.jpg` to Main Image immediately.** Both feature a massive yellow D11 bulldozer actively cutting an 11% banked bend with glowing orange cross-bars, crisp red/blue contours on the dirt, and a clean parchment Survey Slip.
  - *Minor blemishes to note:* `bank_curve_world.jpg` has `"R 50 does not fit: 38.6 is the most the legs allow"` sitting right over the D11 cab, and both shots show the vanilla top-right job list ("Jump the river with the truck"). They are still 10× better than `hero_overview.jpg`, and can be swapped out once a clean retake is captured.
- **Strong keepers:** `gallery_pad_slope_cut.jpg`, `gallery_road_and_pad_above.jpg`, `map_edit.jpg`, `map_overview.jpg`, `map_cutfill_tint.jpg`, `road_curves_world.jpg`, `volumes_slip.png`, `map_import_list.jpg`, `world_overlay_machine.jpg`, `quick_start_pad.jpg`.
- **Demote or skip on Nexus:** `world_overlay.jpg` (same clutter/warning issue as `hero_overview.jpg`), `map_stick_card.png` (too small/niche for a Nexus gallery; keep in the PDF guide), `survey_slip.png` (the slip is already clearly visible in the gameplay shots, plus `survey_slip.png` shows the purple debug `GAME / MOD` mismatch row), `key_card.png` (outdated—missing the new `Ctrl+Num9`/`Ctrl+Num3`, `Ctrl+Num6`, and `Num+` keys).

### Missing Stills (Prioritized for Marketing Impact)
1. **Clean Hero Retake (Top Priority):** Daylight 3/4 view of a D11 or grader on a finished/half-cut banked road bend (e.g. 6–8% bank where the chosen radius fits cleanly so **no** `"does not fit"` warning appears). Hide the vanilla job note. Have **Blades follow curves (`Num+`)** ON so the new 0.8.0 green **`FOLLOWING CURVES`** box and lit lamp show on the slip, alongside `HERE: ON GRADE` and `CROSS`.
2. **0.8.0 Map with Curved Cut/Fill Tint + 2:1 Side Slopes + Bank Diagram:** Open `Ctrl+M` zoomed onto a banked S-curve or bend with the new 0.8.0 grouped toolbar (`VIEW / SHARE / SHOW / EDIT`), smooth/banded cut-fill tint following the curve and daylighting along the side slopes, and the **SUPERELEVATION** (`Bank diagram`) panel open in the bottom right.
3. **Baked Banked Road (`Ctrl+Num6`):** World view showing the baked pad stick pairs along a banked bend with the game's native grade grid hugging the banked surface—proves visually that it works natively even without the blade hook.
4. **Refreshed `key_card.png`:** Re-capture `Num.` with v0.8.0 default bindings so players see all curve, bank, bake, and `Num+` shortcuts.
5. **Multiplayer Group Owners (`Ctrl+G`) & One Civil 3D Shot:** `mp_group_owners.png` showing `Checking: on` with mixed `All / Host / 1, 2` permissions, and one Civil 3D viewport shot (`c3d_import_surface.png`) of Flower Hill's terrain imported into CAD—huge eye-candy for the pro audience.

### Missing GIFs & Short Clips (10–20 Seconds Each)
Short looping clips (GIF/WebM/MP4 for Discord, Reddit, Steam, and YouTube Shorts) will sell this mod faster than any wall of text:

1. **"Blades Follow the Bank" (12–15 s)**
   - *Scene:* D11 or motor grader entering a 6–8% banked hillside curve.
   - *Camera:* Rear 3/4 chase view (close enough to see the blade tilt and dirt rolling).
   - *On screen:* Press `Num+` (green `FOLLOWING CURVES` indicator lights up), engage Hold grade (`/`), and drive smoothly through the arc as the blade tilts into the bank and `HERE: ON GRADE` stays green.
2. **"Level Pad in 10 Seconds" (12–15 s)**
   - *Scene:* Open grassy hillside with zero sticks.
   - *Camera:* Start on foot -> open `Ctrl+M` map -> close map.
   - *On screen:* Click `EDIT`, right-click 4 corners on the topo map, tap `Num*` to level them, press `Ctrl+M` to close—instantly revealing a crisp 3D pad outline in the world with cut/fill readouts.
3. **"Dial In a Banked Curve Live" (10–12 s)**
   - *Scene:* Elevated view overlooking a 90° road bend.
   - *Camera:* Static high-angle view looking down the road.
   - *On screen:* Tap `Ctrl+Num8` a few times to watch the curve arc widen smoothly, then tap `Ctrl+Num9` to watch the orange banked edge ribbon tilt up in real time with `level` and `full bank` markers sliding along the road.
4. **"Plant a Friend's Build in 2 Clicks" (10 s)**
   - *Scene:* Empty site.
   - *Camera:* Map `IMPORT` panel -> click `PLANT` -> `SURE? PLANT` -> close map.
   - *On screen:* An entire multi-colour site (pads + curved banked roads) pops into place in seconds; then press `Num0` to show it cleanly undo in one step.
5. **"Balance Your Cut & Fill" (12 s)**
   - *Scene:* Site map with cut/fill tint and `Ctrl+B` volumes open.
   - *Camera:* Map view + slip visible.
   - *On screen:* Nudge a pad's height up/down (`Num8`/`Num2`) and watch the red/blue tint shift and the `NET` dirt readout drop toward `0 m³`.

---

## 5. Recommended Nexus Image Order & Captions

Upload in this order (11 focused images instead of 17 cluttered ones):

1. **`blades_follow_curves.jpg` (Main Image)** — *"Carve sweeping banked turns: turn on Blades Follow Curves (Num+) and the game's Hold Grade follows the arc and cross-slope automatically."* *(Swap for the clean Hero Retake once captured.)*
2. **`bank_curve_world.jpg`** — *"11% banked curve in the 3D world: orange edge ribbon, cross-bars, numbered curve rings, and live cross-slope on the Survey Slip."*
3. **`map_edit.jpg`** — *"Plan the whole site on a live topo map (Ctrl+M): drag sticks, right-click to add, middle-click to delete, and fit smooth curves."*
4. **`gallery_pad_slope_cut.jpg`** — *"Use a sloped pad to bench a steep hillside down in clean layers while your curved road sweeps past below."*
5. **`gallery_road_and_pad_above.jpg`** — *"See pads, curved roads, grades, and cut/fill contours together from above."*
6. **`map_overview.jpg`** — *"Manage up to 8 colour groups at once with elevation contours, cut/fill tint, and per-colour visibility toggles."*
7. **`volumes_slip.png`** — *"Check your dirt before you dig (Ctrl+B): total cut, fill, and net spare/short measured against the untouched original ground."*
8. **`map_cutfill_tint.jpg`** — *"Compare your work against the ground right now or the original untouched map—every cut and fill zone shaded clearly."*
9. **`road_curves_world.jpg`** — *"Smooth circular curves on any road of 3+ sticks, with adjustable radius per bend and numbered rings for planting sticks."*
10. **`world_overlay_machine.jpg`** — *"Works right from the cab or chase view: live 3D grade lines and cut/fill right under your machine."*
11. **`map_import_list.jpg`** — *"Share entire sites as tiny .dtdesign files: terrain matching checks the map before you plant in two clicks (and Num0 undoes it)."*

*(Add the 0.8.0 Bank Diagram map shot, Baked Pad shot, and a Civil 3D shot right after #2 / #11 as soon as they are captured.)*

---

## 6. Title & Tagline Options

### Mod Name
Keep **`Survey and Design`** so the Nexus URL (`mods/397`), GitHub repo, and `survey_design` folder name all match cleanly.

### One-Line Nexus Summary Options (max 255 characters)
- **Option A (Recommended — 218 chars):**
  > Plan level pads, curved roads, and banked turns on a live topo map—then dig with 3D grade guides, blades that follow curves, cut/fill volumes, and 2-click design sharing. Optional Civil 3D LandXML support included.
- **Option B (Action-forward — 205 chars):**
  > Build better roads and pads in Dirt Town: live 2D topo map editor, smooth banked curves, Hold Grade that follows curves, cut/fill volumes vs original ground, shareable .dtdesign files, and Civil 3D export.
- **Option C (Short & punchy — 179 chars):**
  > A full site-planning and grade-control toolkit for Dirt Town: editable topo map, smooth banked road curves, 3D grade guides, cut/fill volumes, shareable builds, and Civil 3D sync.

### Opening Taglines (for top of Nexus page / trailers)
- *"Plan the whole site on a map. Carve banked turns that your blade actually follows."*
- *"From rough hillside to finished banked haul road—without the stick-planting headache."*
- *"Design it on the map. Dig it on grade. Share it with friends."*

---

## 7. Short-Video Trailer Storyboard (38 Seconds)

*Target aspect: 16:9 (1080p60) for Nexus/YouTube/Steam; keep key action centred so it crops cleanly to 9:16 for Shorts/TikTok/Discord.*

| Time | Visual / Camera | On-Screen Text | Audio / SFX |
|---|---|---|
| **0:00–0:05** | **Hook:** Chase-cam behind a yellow D11 pushing dirt through an 11% banked curve. Orange edge ribbon glows ahead; blade tilts smoothly; `HERE: ON GRADE` glows green. | **BANKED TURNS. SMOOTH CURVES.** | Heavy D11 diesel rumble + dirt scraping |
| **0:05–0:11** | **Map Editor:** Cut to `Ctrl+M` parchment topo map. Cursor right-clicks 4 corners, drags a bend into a sweeping curve, taps `Num*` to level a pad. | **PLAN YOUR WHOLE SITE ON THE MAP** | Crisp click/paper UI ticks, upbeat light percussion enters |
| **0:11–0:18** | **Live Digging:** Close map (`Ctrl+M`) -> 3D overlay pops over the hillside. Quick cuts: D11 cutting a sloped pad layer (`gallery_pad_slope_cut` angle), grader holding grade around a curve with `Num+` (`FOLLOWING CURVES` green lamp lit). | **BLADES FOLLOW YOUR CURVES** | Machine engine + hydraulic hiss |
| **0:18–0:24** | **Volumes & Daylight Slopes:** Map cut/fill tint flips on along the curved road with 2:1 side slopes; `Ctrl+B` slip readout shows `CUT / FILL / NET`. | **CHECK YOUR DIRT BEFORE YOU DIG** | Subtle chime on volume readout |
| **0:24–0:31** | **Share & Co-op:** Click `IMPORT` -> `PLANT` -> a full multi-colour site appears in 3D. Quick flash of `Ctrl+G` Group Owners + 1-second flash of Civil 3D terrain. | **SHARE BUILDS. PROTECT CO-OP. (OPTIONAL CIVIL 3D)** | Fast swoosh transitions |
| **0:31–0:38** | **End Card:** Wide sunlit shot of the finished banked haul road and pad with machines parked on it. | **SURVEY AND DESIGN — Free on Nexus Mods & GitHub** *(Requires Dirt Town Mod Loader 4.0.1)* | Engine idle fades out |

---

## 8. Where to Post & Draft Announcements

### Nexus Mods (Sticky Comment / Update Post for v0.8.0)
> **v0.8.0 is live!** Curved roads and banked turns now carry all the way through your cut/fill map tint, proposed contours, and volume totals (`Ctrl+B`), plus new **2:1 side slopes to daylight** so you can see the whole earthwork footprint before you dig. **Blades follow curves** has also moved to **`Num+`** (no more accidentally hopping out of your machine!) with a new green `FOLLOWING CURVES` status indicator right on the Survey Slip, and the map toolbar is now neatly grouped into `VIEW / SHARE / SHOW / EDIT`. Grab the update on the Files tab, press `Num.` in game for the key card, and let me know how the banked curves feel on your builds!

### Dirt Town Discord (Mods / Showcase Channel)
> Hey everyone — I just updated **Survey and Design (v0.8.0)** for Dirt Town 0.2.0! If you're tired of running around on foot placing straight-line sticks, it adds a live topo map editor (`Ctrl+M`) where you can drag sticks, lay out smooth curved roads, dial in banked turns (`Ctrl+Num9`/`Ctrl+Num3`), and even toggle **Blades follow curves (`Num+`)** so your dozer's Hold Grade follows the curve and cross-slope automatically. You also get live cut/fill volumes against the untouched ground, 2:1 side slopes, 2-click `.dtdesign` build sharing, and optional Civil 3D support. Free on Nexus Mods (#397) and GitHub—would love to see the banked haul roads you build with it! *(Attach `blades_follow_curves.jpg` + `map_edit.jpg` or a 12 s clip.)*

### Steam Community (Dirt Town Discussions / Artwork)
> **Mod Showcase: Survey and Design v0.8.0 — Live Topo Map Editor, Banked Curves & Cut/Fill Volumes**
> Built a free mod (requires Dirt Town Mod Loader 4.0.1) for anyone who likes planning big earthmoving projects before firing up the D11. You can draw pads and curved roads directly on a 2D contour map (`Ctrl+M`), dial in banked turns per bend or from a design speed, and toggle `Num+` so your machine's Hold Grade follows the curved, banked road instead of straight chords. It also snapshots the original ground on first load so you can track exact cut/fill volumes (`Ctrl+B`), share layouts with friends as `.dtdesign` files, and optionally export/import with Civil 3D. Full illustrated PDF guide included—link on Nexus Mods (mod #397) and GitHub (`SRP1612/dirttown-survey-design`).

### Reddit (check which Dirt Town / sim-gaming subreddits exist and allow mod posts)
> **I made a free Dirt Town mod that lets you design banked curved roads on a live topo map—and your D11's Hold Grade actually follows the bank**
> Vanilla Dirt Town grade sticks only connect in flat straight lines, so I built **Survey and Design** (just hit v0.8.0) to bring real site planning into the game without breaking the sandbox feel. You can open a parchment topo map (`Ctrl+M`) to drag/add/level sticks, fit smooth circular curves with banked turns, check your cut/fill volumes with 2:1 side slopes before digging, and press `Num+` so your dozer or grader holds grade right around the banked arc. You can also bake a banked road into ordinary sticks for friends without the mod, share whole builds as tiny `.dtdesign` files, or even round-trip terrain into Civil 3D if you're into real CAD. Free & MIT open-source on Nexus Mods (#397) and GitHub—happy to answer questions! *(Post as an image/video post using `blades_follow_curves.jpg` or the 12 s banked-turn clip.)*

---

## 9. Audit of the Current `docs/NEXUS_PAGE.md` Draft

| Issue in Current Draft | Why It Hurts Downloads | Suggested Fix |
|---|---|---|
| **Opens with "Work in progress" warning in paragraph 2** | Tells casual players "this might be broken" before they even read what the mod does. | Move experimental status to **one short, calm note** near the bottom (after Features & Install), clearly distinguishing what's already seen working in game vs. what's still being tested. |
| **Leads Features with "Survey slip: easting, northing..."** | Dry engineering jargon right at the top; hides the star features (banked curves, map editing, blades following curves). | Reorder Features by player appeal: **1. Curved & Banked Roads → 2. Live Topo Map Editor → 3. 3D World Guides & Survey Slip → 4. Cut/Fill Volumes & Side Slopes → 5. Share Builds & Co-op → 6. Optional Civil 3D**. |
| **Jargon without plain-English translation** (`easting, northing`, `PC / PT curves`, `LandXML feature lines`, `address-based features`, `hooks the same game code`) | Confuses non-engineers and makes the mod sound complicated to use. | Translate on first mention: e.g., *"smooth circular curves"* instead of *"PC / PT curves"*; *"tilted banked turns"* before *"superelevation"*; *"automatically turns off safely on an unknown game update"* instead of *"address-based features turn themselves off"*. |
| **"Experimental" repeated 4 times across the page** | Creates anxiety and makes the page feel fragmented; `Blades follow curves` isn't even listed in the main Features section—it's buried in the Experimental warning box! | Put `Blades follow curves (Num+)` right in the main **Curved & Banked Roads** feature section with a small *(experimental)* tag, and consolidate all caveats into one short, honest **What's still in testing** note. |
| **Out of date for v0.8.0** | Still lists `0.7.0`, omits `Num+` for blades follow curves, omits v0.8.0's curved cut/fill + 2:1 side slopes + `FOLLOWING CURVES` slip lamp + grouped map toolbar, and says *"No bank / bake shots yet"* even though `bank_curve_world.jpg` and `blades_follow_curves.jpg` exist. | Update all version numbers (`0.8.0`), add the v0.8.0 highlights, and lead the image list with `blades_follow_curves.jpg` and `bank_curve_world.jpg`. |
| **No Quick Start teaser** | Players wonder "is this 50 hotkeys I have to memorize?" | Add a 3-line *"First 60 seconds in game"* tip (`Ctrl+M` for the map, `Num.` for the live key card, `Num0` to undo anything). |
