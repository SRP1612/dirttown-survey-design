# Iron Ridge turning trial

Keep this work on prototype/tractor-lowboy until an owner drive confirms it. No
settings, game data or Workshop assets are needed by the preview. Both hosts
use the same map code. The separate Lowboy toggle leaves all regular preset
checks intact.

## Dimensions in metres

From the locally installed Workshop specifications, 2026-12-22.

- 3857414214, Copperhead Viper 6x6 V21. Forward is +z. Steer axle 7.08,
  tandem 0.84 and -0.53, fifth plate centre 1.10, steer limit 55 degrees.
  Effective wheelbase 6.925. The fifth wheel is 0.945 ahead of tandem centre.
  Front track 2.76 plus tyre width 0.74. Bumper at 8.50, rear estimate -1.66.
- 3857416374, Viper hydraulic lowboy V26. Positive z points aft. Use the
  cylindrical pin at -2.23, not the recovery eye. Axles 9.77, 11.10, 12.50.
  Effective span 13.3533 using equal weights. Track 2.96 plus tyre width 0.94.
  Deck width encloses the widest fitting on both sides. Raised ramps end near
  14.66. The combined straight footprint is about 24.29 by 4.23.

## Limits and verification

Follow the centre of the steer axle through the sampled alignment in road order
or from the other end. Start straight up to 180 m upstream, walking across loop
seams. Integrate lateral displacement at the tractor and trailer at steps of
at most 0.20 m. Show 30 m either side of the pointer. A path requiring over
55 degrees steering or 90 degrees articulation is flagged in the local preview.
The latter is a warning threshold, not a measured mechanical stop. Tyre and
ramp traces are samples, not a full swept envelope. This does not simulate
load overhang, reversing, contact, tyre scrub, speed, grade, or roll.

For a settled circle of steer radius R, the group radius squared equals
R squared minus wheelbase squared plus fifth offset squared minus span squared.
The automated checks compare both directions on 20 and 35 m circles.
A single 90 degree bend will usually show less cut-in than a settled circle.

Pending owner test (road.lowboy): drive the empty rig slowly on a flat 20 m
quarter turn with long tangents, in both directions. Keep the steer axle on the
line. Compare the trailer tyre edges and ramp corners at entry, midpoint,
exit and 15 m past the exit. Repeat on an S bend. Record the largest discrepancy
and any fifth-wheel movement or scrub before using this for width advice.
