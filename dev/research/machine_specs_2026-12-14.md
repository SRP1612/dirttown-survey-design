# The game's machine sizes, from its spec files (2026-12-14)

Source: `machines/<class>.toml` in the game's `data.pack` (Dirt Town 0.2.0 build 25c7), copied out with the Mod
Loader's read-only `tools/dt_files.py get "machines/*.toml"`. Used for the design vehicle presets in
`mod/src/turn.h` (#12) instead of measuring with sticks (TESTING.md VM1). No game files are kept in the repo.

Conventions in the files: forward is +z, x is across, half sizes. Articulated machines give each axle in its own
body's frame, plus `hinge_front_z` (front body) and `hinge_rear_z` (rear body).

**Check against a dump:** F8 dump in the hauler (2026-12-14 19:17, `state.txt [machine 2 hauler]`): body 0 (front)
and body 1 (rear) are 4.27 m apart in plan; the spec puts the hinge 1.75 m behind the front body's origin and
2.525 m ahead of the rear body's, 4.275 m. So the frames read as assumed. (Body 2, 2.06 m further back, is the bed:
`[bed] pivot z = -2.075`.) The dumps hold no wheel positions or sizes, only state.

| class (preset) | from the file | derived |
|---|---|---|
| `hauler` (haul truck) | front `front_axle_z -0.425`, hinge front -1.75; rear tandem `mid_axle_z 0.405`, `rear_axle_z -1.405`, hinge rear 2.525; `track 2.18`, tyre `width 0.60`, `radius 0.84`; boxes / tailgate half width 1.43; `steer_max_deg 45` | a = 1.325 m ahead of the hinge, b = 3.025 m behind (tandem middle -0.5); wheelbase 4.35; width 2.86 (tyres 2.78); front-most +1.49 front frame = 3.24 ahead of the hinge, rear-most (tyre) 4.77 behind: length 8.0, front overhang 1.915 |
| `hooklift` (dump truck) | `front_axle_z 2.6375`, `mid -1.7625`, `rear -3.1325`; `track 2.06` / `width 0.315`, `tandem_track 1.86` / `tandem_width 0.63`; `chassis_half z 4.13`, cab half x 1.21; `steer_max_deg 35` | wheelbase to the tandem middle 5.085; width 2.49; length 8.26; front overhang 1.49 |
| `large_loader` (loader) | `front_axle_z 0.44` / hinge front -1.32; `rear_axle_z -0.88` / hinge rear 0.88; `track 2.266`, tyre `width 0.66`; bucket `load_half_width 1.5111`; arm pivot z -0.41, `length 3.14`, bucket lip 1.36; `steer_max_deg 40` | a = b = 1.76, wheelbase 3.52; width 3.02 (bucket; tyres 2.93); rear-most 3.69 behind the hinge, bucket carried about 4.8 ahead: length about 8.5, front overhang 3.04 |
| `excavator` | `[tracks] x 1.2741`, track `width 0.93`, 7 road wheels 0.6572 apart, radius 0.372; house boxes to z -3.255 | 3.48 over the tracks; track 4.7 long; tail swing about 3.4 m from the centre |
| `truck` (pickup) | `front_axle_z 1.9235`, `rear_axle_z -1.4035`; `track 1.67`, `width 0.31`; `chassis_half [1.0, ., 2.80]`; `steer_max_deg 35` | wheelbase 3.327; width 2.0; length 5.6; front overhang 0.88 |
| `dozer` (new) | `[tracks] x 1.08`, `width 0.84`, 8 road wheels 0.445 apart, radius 0.4; hull boxes to z -2.03; arm pivot z 0.798, `length 2.04`; blade `width 4.08`, profile to +0.74 | 3.0 over the tracks, blade 4.08; track about 3.9 long; blade to rear about 5.6 |

Lengths come from collision boxes and are good to about 0.2 m.

**Articulated turning with the hinge off the middle** (now in `turn.h`): hinge angle g, front axle a ahead, rear b
behind. Front axle radius `Rf = (b + a cos g) / sin g`, rear `Rr = (a + b cos g) / sin g` (both
`(L/2) / tan(g/2)` when a = b). The hinge is on both: `Rf^2 + a^2 = Rr^2 + b^2`, so with the front on a bend of
radius R the rear runs on `sqrt(R^2 + a^2 - b^2)` (offtracking). Hauler: Rf 5.60, Rr 4.90, R min 7.03 (outer front
wheel), turning circle about 14.6 m.

**Not from the files:** the real turning circle with tyre slip (VM2) and climbable grades (VM4); both deferred.
`[drive]` gives `rimpull`, `power`, `climb_boost`, gear ratios, which could estimate a grade later.
