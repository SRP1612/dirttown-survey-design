#define NOMINMAX
#include "../src/pad_transition.h"
#include <cassert>
#include <cstdio>

static stake::Feature Yard(double slope=0) {
    stake::Feature pad;
    pad.pad=true;
    pad.pts={{-20,-10,10},{0,-10,10},{0,10,10},{-20,10,10}};
    for (auto& p : pad.pts) p.y+=p.z*slope;
    stake::ShapePad(pad);
    return pad;
}
static junction::Road Road(std::vector<stake::P> pts) {
    stake::Feature road;
    road.pts=std::move(pts);
    auto line=align::Build(road,0,[](const auto&){ return 10.; },5);
    return {bank::Make(line,6,10),6};
}
static double Height(const junction::PadTransition& t,double x,double z) {
    double h;
    assert(t.Height(x,z,&h));
    return h;
}

int main() {
    const auto yard=Yard(.03);
    const auto road=Road({{0,0,11},{60,0,11}});
    junction::PadTransition t;
    std::string why;
    assert(junction::BuildPad(road,yard,{false,0,.2},&t,&why));
    assert(why.empty() && t.exit<.001 && t.finish>5 && t.finish<15);
    for (double z : {-3.,-2.,-.37,0.,1.33,2.,3.}) {
        assert(std::abs(Height(t,-8,z)-(10+.03*z))<1e-8);
        assert(std::abs(Height(t,.001,z)-(10+.03*z))<1e-6);
        assert(std::abs(Height(t,t.finish,z)-11)<1e-8);
        double prev=Height(t,0,z);
        for (int i=1;i<=800;i++) {
            const double y=Height(t,i*.02,z);
            assert(y>=prev-1e-8 && y<=prev+.2*.02+1e-7);
            prev=y;
        }
    }
    double h,gx,gz;
    assert(t.HeightGrad(0,0,&h,&gx,&gz,.01) && std::abs(gx)<.001 && std::abs(gz-.03)<1e-5);
    assert(!t.Height(3,3.1,&h) && !t.Height(61,0,&h) && !t.Height(-21,0,&h));
    junction::Fork::Blade b;
    assert(!t.SampleBlade(2,0,0,3.2,&b));
    const double shoulder=Height(t,2,3), slope=(shoulder-Height(t,2,2.875))/.125;
    assert(t.SampleBlade(2,0,0,3.2,&b,.25) && std::abs(b.plus-shoulder-.2*slope)<1e-7);
    assert(!t.SampleBlade(2,3.1,0,.3,&b,.5));
    assert(!t.SampleBlade(59.9,0,.3,0,&b,.5));
    assert(t.SampleBlade(2,.75,0,3.7,&b,.75,3.7) && std::abs(b.plus-shoulder-1.45*slope)<1e-7);
    // 6 m road: the 2 m shoulder allowance beats the blade's 1.45 m margin.
    assert(t.SampleBlade(2,1.3,0,3.7,&b,.75,3.7));
    assert(!t.SampleBlade(2,1.31,0,3.7,&b,.75,3.7));
    assert(!t.SampleBlade(-8,6.5,0,3.7,&b,.75,3.7)); // pad edge stays strict
    assert(t.SampleBlade(.25,0,1,2,&b));
    assert(b.plus==Height(t,1.25,2) && b.minus==Height(t,-.75,-2));

    {   // The same crowned section needs the same clearance, whether the road or one leg sets it.
        auto crowned=[&](double road,double leg,double length) {
            stake::Feature f;
            f.pts={{0,0,11},{60,0,11}};
            f.pts[0].id=1; f.pts[1].id=2;
            f.crown=road;
            if (leg>0) stake::SetFall(f.falls,1,2,{stake::FallMode::Crown,leg});
            junction::PadTransition out;
            const auto line=align::Build(f,0,[](const auto&){ return 10.; },5);
            assert(junction::BuildPad({bank::Make(line,6,10),6},Yard(),{false,length,.2},&out));
            return out;
        };
        for (double length : {0.,25.}) {
            const auto whole=crowned(8,0,length), leg=crowned(0,8,length);
            assert(whole.finish==leg.finish && whole.grade==leg.grade);
        }
    }

    // Same approach, reversed point order and the tip five metres inside.
    junction::PadTransition reverse;
    assert(junction::BuildPad(Road({{60,0,11},{-5,0,11}}),yard,{true,0,.2},&reverse));
    assert(std::abs(reverse.exit-5)<.001);
    for (double x=-6;x<=20;x+=.1)
        assert(std::abs(Height(t,x,1.2)-Height(reverse,x,1.2))<1e-7);
    assert(junction::BuildPad(road,yard,{false,25,.2},&reverse));
    assert(reverse.grade<t.grade && Height(reverse,3,0)<Height(t,3,0));
    const double previous=reverse.finish;
    assert(!junction::BuildPad(road,yard,{false,1,.2},&reverse,&why));
    assert(!why.empty() && reverse.finish==previous);
    assert(!junction::BuildPad(road,Yard(.25),{false,0,.2},&reverse));
    assert(!junction::BuildPad(road,yard,{true,0,.2},&reverse));
    assert(!junction::BuildPad(Road({{-1,0,10},{-10,0,10}}),yard,{},&reverse));
    assert(!junction::BuildPad(Road({{0,0,11},{40,0,11},{40,40,11},{-10,40,11},{-10,0,11}}),yard,{},&reverse));

    // A non-planar pad with an interior high point still owns the whole pad.
    auto crown=Yard();
    crown.pts.push_back({-10,0,10.6});
    stake::ShapePad(crown);
    assert(junction::BuildPad(road,crown,{},&t));
    assert(std::abs(Height(t,-10,0)-10.6)<1e-7);
    assert(t.HeightGrad(0,0,&h,&gx,&gz,.01) && std::abs(gx+.06)<.002);
    // An oblique crossing blends both edges back to a banked road.
    auto curve=Road({{-2,-1,11},{12,6,11},{12,50,11}});
    assert(junction::BuildPad(curve,yard,{false,18,.2},&t));
    for (int i=0;i<=64;i++) {
        const double st=t.Station(t.finish);
        bank::Edge l,r;
        assert(bank::Edges(t.road.surface,st,3*(i/32.-1),&l,&r));
        assert(std::abs(Height(t,l.x,l.z)-l.y)<1e-6);
    }
    puts("Pad transition checks passed");
}
