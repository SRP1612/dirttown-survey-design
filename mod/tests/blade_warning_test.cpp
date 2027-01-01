#define NOMINMAX
#include "../src/blade_warning.h"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace blade_warning;
constexpr Rig rig{{-8,15},{-15,15}};
static Reading Step(Monitor& m,uint64_t ms,trial::Errors e,Travel t={},float tol=.15f) {
    m.Update(10000,10000+ms,e,tol,rig,t);
    return m.latest.load();
}
static void Timing() {
    // Two tips dropping at different rates. Neither can trigger a warning
    // during steady initial closure, even after the normal debounce.
    Monitor m;
    for (unsigned i=0;i<5;++i) {
        const float h=1.2f-i*.2f;
        auto r=Step(m,i*200,{h+.02f,h-.01f,h});
        assert(r.Settling(10000+i*200) && !r.Alert(10000+i*200));
    }
    auto r=Step(m,950,{.25f,.23f,.24f});
    assert(!r.Alert(10999) && r.Alert(11000));
    assert(!Step(m,1010,{.15f,.14f,.13f}).since);
    const trial::Errors high{.31f,.31f,.31f};
    Monitor stalled,growing,low,mixed,returned;
    r=Step(stalled,0,high);
    assert(!r.Alert(10249) && r.Alert(10250));
    assert(Step(stalled,260,{.2f,.2f,.2f}).Alert(10260));
    Step(growing,0,high);
    assert(!Step(growing,100,{.33f,.3f,.31f}).Settling(10100));
    assert(Step(growing,250,{.2f,.2f,.2f}).Alert(10250));
    r=Step(low,0,{-.18f,-.19f,-.21f});
    assert(!r.Settling(10000) && r.Alert(10250) && !r.tip && r.error==-.21f);
    assert(!strcmp(r.Direction(),"BLADE LOW"));
    assert(!Step(mixed,0,{.4f,-.16f,.12f}).Settling(10000));
    Monitor creeping;
    Step(creeping,0,high);
    Step(creeping,200,{.308f,.308f,.308f});
    assert(Step(creeping,250,{.307f,.307f,.307f}).Alert(10250));
    Step(returned,0,high);
    returned.Lost();
    assert(!returned.latest.load().since);
    assert(!Step(returned,100,high).Settling(10100));
    Monitor pass;
    assert(!Step(pass,0,high,{},.35f).since);
    assert(!Step(pass,100,high).Settling(10100));
    assert(Step(pass,350,high).Alert(10350));
}
// Errors are judged from the line S&D follows. Over a crown its tips stand above their own design.
static void Crown() {
    const trial::CrownLine line{.01,.22};
    auto step=[&](Monitor& m,uint64_t ms,trial::Errors e,Travel t={}) {
        m.Update(10000,10000+ms,e,.15f,rig,t,line);
        return m.latest.load();
    };
    const trial::Errors settled{.22f,.22f,.01f};
    Monitor on,plain,cut,high,tilted,limit;
    assert(!step(on,0,settled).since && !step(on,400,settled).since);
    assert(on.latest.load().errors.plus==.22f && on.latest.load().line.tip==.22);
    Step(plain,0,settled); assert(Step(plain,250,settled).Alert(10250));   // one plane: a real error
    // The tips read 6 cm high, but the blade is 16 cm below its line and into the crown.
    step(cut,0,{.06f,.06f,-.15f});
    auto r=step(cut,250,{.06f,.06f,-.15f});
    assert(r.Alert(10250) && !strcmp(r.Direction(),"BLADE LOW") && std::abs(r.error+.16f)<1e-5f);
    step(high,0,{.4f,.4f,.19f}); r=step(high,250,{.4f,.4f,.19f});
    assert(r.Alert(10250) && !strcmp(r.Direction(),"BLADE HIGH") && std::abs(r.error-.18f)<1e-5f);
    r=step(tilted,0,{.42f,.02f,.01f},{0,15,true});
    assert(r.tip && r.limit==Limit::Tilt && !r.Settling(10000));
    assert(step(limit,0,{.4f,.4f,.19f},{-7.99,0,true}).limit==Limit::Lift);
    assert(step(limit,50,{.22f,.22f,.01f},{-7.99,0,true}).limit==Limit::None);
}
static void Limits() {
    const trial::Errors high{.4f,.3f,.35f},crossfall{.25f,-.21f,.02f};
    Monitor m;
    auto r=Step(m,0,high,{-7.99,0,true});
    assert(r.tip && r.limit==Limit::Lift && !r.Settling(10000));
    assert(r.errors.centre==high.centre && r.errors.plus==r.error && r.tolerance==.15f);
    assert(!strcmp(r.Direction(),"BLADE HIGH") && !strcmp(r.Stop(),"LIFT LIMIT") && r.FullDown());
    assert(Step(m,50,high,{15,0,true}).limit==Limit::None);
    assert(Step(m,100,{-.3f,-.3f,-.3f},{15,0,true}).limit==Limit::Lift);
    assert(Step(m,150,crossfall).limit==Limit::None);
    assert(Step(m,200,crossfall,{0,-15,true}).limit==Limit::None);
    assert(Step(m,250,crossfall,{0,14.7,true}).limit==Limit::None);
    r=Step(m,300,crossfall,{0,15,true});
    assert(r.Alert(10300) && r.limit==Limit::Tilt && !strcmp(r.Stop(),"TILT LIMIT"));
    assert(Step(m,350,{-.21f,.25f,.02f},{0,-15,true}).limit==Limit::Tilt);
    assert(Step(m,400,{.18f,.18f,.02f},{0,15,true}).limit==Limit::None);
    assert(Step(m,450,{0,0,0},{0,15,true}).travel.measured);
}
static void Geometry() {
    // Cab rolled by 30 degrees. World pitch and roll alone would be wrong.
    constexpr double rad=std::numbers::pi/180;
    auto roll=[](double a) {
        return Frame{{},{cos(a),sin(a),0},{-sin(a),cos(a),0},{0,0,1}};
    };
    auto cab=roll(30*rad),arms=cab,blade=roll(15*rad);
    auto p=cab.up;
    double a=-8*rad;
    arms.forward={sin(a)*p.x,sin(a)*p.y,cos(a)};
    arms.up={cos(a)*p.x,cos(a)*p.y,-sin(a)};
    auto t=rig.Measure(cab,arms,blade);
    assert(t.measured && std::abs(t.lift+8)<.0001 && std::abs(t.tilt-15)<.0001);
    assert(!rig.Measure(cab,arms,roll(14*rad)).measured);
    assert(!rig.Measure(cab,blade,blade).measured);
    assert(!rig.Measure(cab,arms,{}).measured);
    assert(!rig.Read(0,{}).measured);
}
// Stock dozer spec and joint values from the 28 December 2026 owner run.
static void StockStop() {
    std::vector<uint8_t> machine(0x1C20), spec(0x4C8);
    auto put=[](auto& to,size_t at,auto v) { memcpy(to.data()+at,&v,sizeof v); };
    const auto m=uintptr_t(machine.data());
    auto lift=[&](double deg) { put(machine,0x1C10,float(deg*std::numbers::pi/180)); return StockLift::At(m); };
    assert(!StockLift::At(0).measured && !lift(0).measured);
    put(machine,0x1090,uintptr_t(spec.data()));
    assert(!lift(0).measured);
    put(spec,0x4BC,-16.f); put(spec,0x4C0,25.f);
    assert(lift(-15.893).FullDown() && std::abs(lift(-15.893).angle+15.893)<.001);
    for (double deg:{-14.9,-1.62,24.972}) assert(lift(deg).measured && !lift(deg).FullDown());
    assert(!lift(-40).measured && !lift(NAN).measured);
    assert(!StockLift::Read(m).measured); // unknown game code

    // Both stalls: 0.349 m and 0.234 m high on the stop. No settling grace.
    for (float gap:{.349f,.234f}) {
        Monitor on,off;
        const trial::Errors e{gap,gap,gap};
        on.Update(10000,10000,e,.15f,{},{},{},true);
        off.Update(10000,10000,e,.15f,{},{});
        assert(on.latest.load().limit==Limit::Lift && !on.latest.load().Settling(10000));
        assert(off.latest.load().limit==Limit::None && off.latest.load().Settling(10000));
    }
    // On the stop at grade or below it, nothing is out of reach.
    for (float gap:{.1f,-.3f}) {
        Monitor m2;
        m2.Update(10000,10000,{gap,gap,gap},.15f,{},{},{},true);
        assert(m2.latest.load().limit==Limit::None);
    }
}
static void DeclaredTravel() {
    calibration::Model model;
    model.build=dtg::kStaging.id;
    model.revision="test";
    model.attachment="none";
    calibration::Definition(model,R"(
[scripts]
step="work.luau"
[[grade_hold]]
name="grade"
edge={body="blade",across=[1,0,0],width=7.4}
[[body]]
name="chassis"
[[body]]
name="frame"
[[body]]
name="blade"
[[joint]]
name="lift"
kind="hinge"
parent="chassis"
child="frame"
axis=[-1,0,0]
min_deg=-8
max_deg=15
[[joint]]
name="mount"
kind="gimbal"
parent="frame"
child="blade"
axes=[
 {name="level",axis=[1,0,0],set=true,reads="lift"},
 {name="yaw",axis=[0,1,0]},
 {name="roll",axis=[0,0,-1],min_deg=-15,max_deg=15},
 {name="pitch",axis=[-1,0,0]}]
)");
    const auto declared=DeclaredRig(model);
    assert(declared.Valid() && declared.lift.low==-8 && declared.tilt.high==15);
    model.ambiguous.insert("frame");
    assert(!DeclaredRig(model).Valid());
    model.ambiguous.clear();
    model.joints["mount"].vectors[1]="00+";
    assert(!DeclaredRig(model).Valid());
    model.joints["mount"].vectors[1]="00-";
    model.declared["mount.roll"].low.reset();
    assert(!DeclaredRig(model).Valid());

    std::vector<unsigned char> machine(0x2000),definition(0x1200),bodies(0x300);
    auto put=[](auto& data,int pos,auto value){ memcpy(data.data()+pos,&value,sizeof value); };
    put(machine,0x1D70,definition.data());
    put(machine,0x1D80,bodies.data());
    put(definition,0x1184,2);
    for (int b:{0,0x100,0x200}) {
        put(bodies,b+0x20,1.f);
        put(bodies,b+0x34,1.f);
        put(bodies,b+0x48,1.f);
    }
    auto m=uintptr_t(machine.data());
    trial::Edge edge{0,0,0,0,1,0,0,0,7.4f};
    assert(declared.Read(m,edge).measured);
    definition[0x1188]=1;
    assert(!declared.Read(m,edge).measured);
    definition[0x1188]=0;
    edge.dx=-1;
    assert(!declared.Read(m,edge).measured);
    edge.dx=1;
    put(bodies,0x134,0.f);
    assert(!declared.Read(m,edge).measured);
}
static void LoaderStop() {
    const LoaderLift loader{{-39.87983,41.88022},1,2,4};
    const Frame base{{},{1,0,0},{0,1,0},{0,0,1}};
    auto boom=[](double angle) {
        const double a=angle*std::numbers::pi/180;
        return Frame{{},{1,0,0},{0,cos(a),-sin(a)},{0,sin(a),cos(a)}};
    };
    assert(loader.AtStop(base,boom(-39.848)));
    assert(!loader.AtStop(base,boom(-29.84)));
    assert(!loader.AtStop(base,boom(-42)));
    assert(!loader.AtStop(base,{}));
    assert(!LoaderLift{}.AtStop(base,boom(-39.848)));
}
int main() {
    dtg::g_b = &dtg::kStaging;
    LoaderStop();
    Timing();
    Limits();
    Crown();
    Geometry();
    DeclaredTravel();
    StockStop();
    puts("Blade warnings: timing, signed errors and joint limits passed");
}
