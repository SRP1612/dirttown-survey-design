#define NOMINMAX
#include "../src/calibration.h"
#include <cassert>
#include <iostream>
using namespace calibration;

int main(int argc,char** argv) {
    Model blade;
    blade.fixedBlade=true;
    blade.id="blade";blade.build="test";blade.revision="1";blade.attachment="none";
    blade.axes={{"pitch","Pitch"},{"tilt","Tilt"}};
    auto& pitch=blade.axes[0];
    pitch.low=-10;pitch.high=12;
    pitch.Set(1,11.96,false);
    assert(!pitch.EstimateRest() && !pitch.Valid());
    pitch.Set(2,-4,false);
    assert(!pitch.EstimateRest() && !pitch.Valid());
    pitch.Set(2,-10.06,false);
    assert(pitch.EstimateRest() && FullTravel(pitch) && pitch.estimated && !pitch.manual);
    assert(std::abs(pitch.value[0]-.95)<1e-8 && pitch.value[1]>pitch.value[2]);
    auto& tilt=blade.axes[1];
    tilt.Set(0,2,false);tilt.Set(1,-15,false);tilt.Set(2,15,false);
    auto encoded=Encode(blade);
    Model again=blade;
    for (auto& axis:again.axes) axis.Clear();
    assert(Decode(again,encoded) && again.axes[0].estimated && !again.axes[1].estimated);
    assert(again.axes[1].value[0]==2 && Encode(again)==encoded);
    assert(!Decode(again,"SDCAL2 "+blade.Key()+"\npitch 8 12 -10 0 midpoint\n"));
    pitch.Set(1,12,true);
    assert(pitch.estimated && pitch.manual==2 && std::abs(pitch.value[0]-.97)<1e-8);
    pitch.Set(2,0,false);
    assert(!pitch.estimated && !pitch.Valid() && pitch.seen==6);
    pitch.Set(2,-10,false);pitch.Set(0,4,false);
    assert(!pitch.estimated && pitch.Valid() && Encode(blade).starts_with("SDCAL1 "));
    assert(Decode(again,Encode(blade)) && !again.axes[0].estimated && again.axes[0].value[0]==4);
    Model fixed,detachable;
    // CAL-FIXED-1. Scripted rams may have no literal lever mapping.
    Definition(fixed,R"(
[[ram]]
joint = "curl"
[[grade_hold]]
edge = { body = "bucket", across = [1, 0, 0], width = 2.15 }
)");
    assert(fixed.fixedBucket && !fixed.pinned && fixed.axes.empty());
    Model mod;
    Definition(mod,R"(
[scripts]
step="work.luau"
[[grade_hold]]
name="grade"
edge={body="bucket",across=[1,0,0],width=3.5}
[[joint]]
name="raise"
kind="hinge"
child="boom"
min_deg=-40
max_deg=50
[[ram]]
joint="raise"
ask="boom.value"
[[control]]
name="boom"
kind="axis"
ends=["Lower","Raise"]
)");
    auto& joint=mod.axes.at(0);
    assert(Implement(mod,joint)==Role::Boom);
    joint.Set(0,0,false);joint.Set(1,48,false);joint.Set(2,-39,false);
    assert(FullTravel(joint));
    joint.Set(2,-20,false);assert(joint.Valid() && !FullTravel(joint));
    mod.leverForJoint["second"]="boom";assert(Implement(mod,joint)==Role::None);
    mod.leverForJoint.erase("second");
    mod.controls[0].name=mod.leverForJoint["raise"]="steer";
    assert(Implement(mod,joint)==Role::None);
    Pose seated;
    assert(ParseSeat("[machine 14 delivered_pc900lc11_default_dig]\nseated 1\ncarries -\n",
                     "pc900lc11_default_dig",seated) && seated.attachment=="none");
    Definition(detachable,"[[grade_hold]]\nedge = \"pinned\"\n");
    assert(detachable.pinned && !detachable.fixedBucket);
    Model m;
    m.id="excavator"; m.build="test"; m.revision="1"; m.attachment="bucket";
    m.axes.push_back({"boom","Boom"});
    auto& a=m.axes.front();
    a.Set(0,10,false);a.Set(1,60,true);
    assert(!a.Valid());
    a.Set(2,-40,false);
    assert(a.Valid() && a.manual==2);
    auto data=Encode(m);
    auto loaded=m; loaded.axes[0].seen=0;
    assert(Decode(loaded,data) && loaded.axes[0].value==a.value);
    assert(!Decode(loaded,data+"boom 0 1 2 0\n"));
    loaded.attachment="ripper";assert(!Decode(loaded,data));
    loaded=m; loaded.revision="2";assert(!Decode(loaded,data));
    a.Set(0,100,false);assert(!a.Valid());
    Model d11;
    d11.id="dozer"; d11.build="fixture"; d11.revision="2"; d11.attachment="none";
    Definition(d11,R"(
[[ram]]
joint="angle"
ask="blade_angle.value"
[[ram]]
joint="tilt"
ask="blade_tilt.value"
[[control]]
name="blade_tilt"
[[control]]
name="blade_angle"
)");
    assert(d11.axes.size()==2 && d11.axes.front().key=="tilt");
    assert(Decode(d11,"SDCAL1 "+d11.Key()+"\nangle -0.00443 -0.00465 -0.00558 0\ntilt -2.18 -8.49 8.50 0\n"));
    assert(d11.Find("angle")->TooLittleTravel() && d11.Find("tilt")->Valid());
    assert(Encode(d11).find("angle")==string::npos);
    Pose p;
    string seat="[machine 12 excavator_2]\r\nseated 1\r\ncarries 2 delivered_bucket\r\njoints boom 64.98 stick 100 bucket -40\n";
    assert(ParseSeat(seat,"excavator_2",p) && p.attachment=="bucket" && p.joints.at("boom")==64.98);
    assert(!ParseSeat(seat,"excavator",p) && !ParseSeat(seat+seat,"excavator_2",p));
    Model test;
    Definition(test,R"(
[[body]]
name="base"
[[body]]
name="tool"
[[joint]]
name="curl"
kind="hinge"
parent="base"
child="tool"
axis=[1,0,0]
min_deg=-40
max_deg=120
[[ram]]
joint="curl"
ask="bucket.value"
[[control]]
name="bucket"
label="Bucket curl"
ends=["dump","curl"]
)");
    assert(test.axes.size()==1 && test.axes[0].second=="curl" && test.axes[0].low==-40);
    p.bodies={{0,{0,0,0,1}},{1,{.5,0,0,std::sqrt(.75)}}};
    Measure(test,p);assert(std::abs(p.joints.at("curl")-60)<.0001);
    // Cat 24M v38 as delivered, from a live F8. Blade height and side shift slide in metres, so they come from
    // body positions: the game stores no joint reading for a scripted machine.
    {
        Model grader;
        Definition(grader,R"(
[[body]]
name="front"
[[body]]
name="bank_frame"
origin=[0, 1.444, 6.33449]
[[body]]
name="blade_lift"
origin=[0, 1.444, 6.33449]
[[body]]
name="moldboard"
origin=[0, 0.10656, 6.20264]
[[joint]]
name="height"
kind="slider"
parent="bank_frame"
child="blade_lift"
axis=[0, 1, 0]
min=-0.657
max=0.634
[[joint]]
name="offset"
kind="slider"
parent="front"
child="moldboard"
axis=[-1, 0, 0]
min=-1.2
max=1.2
[[ram]]
joint="height"
ask="blade_height.value"
[[control]]
name="blade_height"
label="Moldboard height"
kind="axis"
ends=["Lower", "Raise"]
)");
        auto dump=[](string blade,string board) {
            return "[machine 12 delivered_cat24m]\nseated 1\ncarries -\n"
                "body 0 id 8 position 47.482 29.853 14.195 rotation 0.0003 1.0000 0.0014 0.0000 velocity 0 0 0\n"
                "body 1 id 9 position 47.483 31.315 7.865 rotation 0.0003 1.0000 0.0014 0.0000 velocity 0 0 0\n"
                "body 2 id 10 position "+blade+" rotation 0.0003 1.0000 0.0014 0.0000 velocity 0 0 0\n"
                "body 3 id 11 position "+board+" rotation 0.0003 1.0000 0.0014 0.0000 velocity 0 0 0\n";
        };
        Pose at;
        // The board sits half a metre to one side, seen from a machine turned half way round.
        assert(ParseSeat(dump("47.483 31.864 7.867","46.982 29.977 7.993"),"cat24m",at));
        Measure(grader,at);
        assert(at.joints.contains("height") && std::abs(at.joints.at("height")-.549)<.002);   // starts at 0.55
        assert(at.joints.contains("offset") && std::abs(at.joints.at("offset")+.5)<.01);
        // Knocked sideways off its rail, or turned on it: no reading rather than a wrong one.
        for (string bad:{"47.983 31.864 7.867","47.483 31.864 7.367"}) {
            Pose off;
            assert(ParseSeat(dump(bad,"46.982 29.977 7.993"),"cat24m",off));
            Measure(grader,off);
            assert(!off.joints.contains("height"));
        }
        Pose lost=at;
        lost.joints.clear();lost.positions.erase(2);
        Measure(grader,lost);
        assert(!lost.joints.contains("height") && lost.joints.contains("offset"));
        Pose turned=at;
        turned.joints.clear();turned.bodies[2]={0,0,0,1};
        Measure(grader,turned);
        assert(!turned.joints.contains("height"));
        // Metres need metre tolerances. A quarter of a metre short is not the stop.
        auto& lift=*grader.Find("height");
        assert(lift.unit=="m");
        lift.Set(1,-.657,false);lift.Set(2,.45,false);
        assert(!lift.AtStops());
        lift.Set(2,.63,false);
        assert(lift.AtStops() && lift.EstimateRest() && lift.Valid());
        // Reading a slider gives no controller or sweep a role.
        assert(Implement(grader,lift)==Role::None);
    }
    std::cout<<"PASS axis discovery, reversed limits, seat, attachment and version checks\n";
    // Optional local replay. Never depends on a particular Steam account.
    // [--fixed] machine definition.toml dump.zip [dump.zip ...]
    if (argc==1) return 0;
    if (string_view(argv[1])=="--discover") {
        for (int i=2;i<argc;++i) {
            Model v;
            std::ifstream file(argv[i]);assert(file);std::ostringstream raw;raw<<file.rdbuf();
            Definition(v,raw.str());
            std::cout<<fs::path(argv[i]).filename()<<" ";
            for (auto& axis:v.axes) if (Implement(v,axis)!=Role::None) std::cout<<axis.key<<" ";
            std::cout<<"\n";
        }
        return 0;
    }
    const bool expectFixed=string_view(argv[1])=="--fixed";
    const int machine=expectFixed ? 2 : 1;
    assert(argc>=machine+3);
    Model vehicle;
    std::ifstream in(argv[machine+1]);assert(in);std::ostringstream def;def<<in.rdbuf();
    Definition(vehicle,def.str());
    if (expectFixed) assert(vehicle.fixedBucket && !vehicle.pinned);
    for (int i=machine+2;i<argc;++i) {
        Pose actual;
        assert(ParseSeat(StateFile(argv[i]),argv[machine],actual));
        Measure(vehicle,actual);
        std::cout<<actual.attachment<<" ";
        for (auto& [key,value]:actual.joints) std::cout<<key<<"="<<value<<" ";
        std::cout<<"\n";
        if (expectFixed) assert(actual.attachment=="none");
        else assert(!actual.joints.empty());
    }
}
