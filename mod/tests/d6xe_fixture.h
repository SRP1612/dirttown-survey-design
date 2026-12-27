#pragma once
#include "../src/calibration.h"

// Minimal format-2 declaration for the verified linkage and control roles.
inline calibration::Model D6XEFixtureModel() {
    using namespace calibration;
    Model m;
    m.id="cat_d6xe";m.build="8bc760ee0dcf";m.revision="12-7268123333846727397";m.attachment="none";
    Definition(m,R"(
[scripts]
step="step.luau"
[[body]]
name="hull"
[[body]]
name="push_frame"
[[body]]
name="blade"
[[joint]]
name="lift"
kind="hinge"
parent="hull"
child="push_frame"
min_deg=-16
max_deg=25
[[joint]]
name="blade_mount"
kind="gimbal"
parent="push_frame"
child="blade"
axes=[
  {name="level",axis=[1,0,0],set=true,reads="lift"},
  {name="tilt",axis=[0,0,-1],min_deg=-8.5,max_deg=8.5},
  {name="angle",axis=[0,1,0],min_deg=-24,max_deg=24},
  {name="pitch",axis=[-1,0,0],min_deg=-10,max_deg=6},
]
[[joint]]
name="ripper_lift"
kind="hinge"
parent="hull"
child="ripper_arm"
min_deg=-36.8
max_deg=20.3
[[ram]]
joint="ripper_lift"
ask="ripper.value"
[[ram]]
joint="lift"
ask="blade_lift.value"
[[ram]]
joint="blade_mount.tilt"
ask="blade_tilt.value"
[[ram]]
joint="blade_mount.angle"
ask="blade_angle.value"
[[ram]]
joint="blade_mount.pitch"
ask="blade_pitch.value"
[[control]]
name="blade_lift"
kind="axis"
ends=["lower","raise"]
[[control]]
name="blade_tilt"
kind="axis"
ends=["right down","left down"]
[[control]]
name="blade_angle"
kind="axis"
ends=["angle right","angle left"]
[[control]]
name="blade_pitch"
kind="axis"
ends=["top forward","top back"]
[[control]]
name="ripper"
kind="axis"
ends=["lower","raise"]
[[grade_hold]]
name="hold"
edge={body="blade",width=4.18,across=[1,0,0]}
)");
    return m;
}
