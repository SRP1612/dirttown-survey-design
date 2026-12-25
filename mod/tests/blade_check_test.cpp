#include "../src/blade_check.h"
#include <cassert>
#include <iostream>

using namespace blade_check;
// The Cat 24M's rates at the probe's lever strength. Slope is blocked at the upper stop, as its own script does.
struct Blade {
    double h=.549, slope=0, top=.634;
    int slopeWay=1, liftWay=1;
    bool stuckSlope=false, oneWay=false, drift=false;
    void Step(const Test& t,double dt) {
        const int d=t.Direction();
        if (t.Lift()) {
            h=std::min(top,h+d*liftWay*.27*.55*dt);
            if (drift && d) slope+=2*dt;
        } else if (!stuckSlope && h<top-.02) slope+=(oneWay?std::abs(d):d)*slopeWay*3.4*.55*dt;
    }
};
static Test Run(Blade& b,uint64_t gapAt=0) {
    Test t;
    uint64_t now=1000;
    t.Begin(now,{b.h,b.slope});
    double low=b.h, most=0;
    for (int i=0;i<4000 && t.phase!=Test::Done && t.phase!=Test::Failed;++i) {
        now+=16;
        if (gapAt && now>gapAt) { now+=400; gapAt=0; }
        b.Step(t,.016);
        t.Update(now,{b.h,b.slope});
        low=std::min(low,b.h); most=std::max(most,std::abs(b.slope));
    }
    // Whatever happens, the low tip stays in the air. Live captures put it 0.489 m up when the lift reads 0.549 m.
    assert(.489-(.549-low)-3.6576*std::sin(most*.017453293)>.05);
    if (t.phase==Test::Failed) assert(!t.Direction() && *t.reason);
    return t;
}
static const char* grader=R"(
[[body]]
name="front"
[[body]]
name="bank_frame"
[[body]]
name="blade_lift"
[[body]]
name="moldboard"
[[joint]]
name="drawbar_bank"
kind="hinge"
parent="front"
child="bank_frame"
axis=[0, 0, 1]
min_deg=-12
max_deg=12
[[joint]]
name="height"
kind="slider"
parent="bank_frame"
child="blade_lift"
axis=[0, 1, 0]
min=-0.657
max=0.634
[[joint]]
name="turntable"
kind="hinge"
parent="blade_lift"
child="moldboard"
axis=[0, 1, 0]
min_deg=-35
max_deg=35
[[ram]]
joint="height"
ask="blade_height.value"
[[ram]]
joint="drawbar_bank"
ask="slope.value"
[[control]]
name="blade_height"
kind="axis"
ends=["Lower", "Raise"]
[[control]]
name="slope"
kind="axis"
ends=["Right end up", "Left end up"]
[scripts]
step="grade.luau"
[[grade_hold]]
name="survey"
edge={ body="moldboard", across=[1, 0, 0], width=7.3152 }
)";
int main() {
    {
        Model m; Definition(m,grader);
        auto axes=Find(m);
        assert(axes.lift && axes.lift->key=="height" && axes.slope && axes.slope->key=="drawbar_bank");
        // Finding them gives the ordinary sweep nothing to move.
        for (const auto& a:m.axes) assert(Implement(m,a)==Role::None);
        auto changed=[](string_view from,string_view to) {
            string text=grader; text.replace(text.find(from),from.size(),to);
            Model v; Definition(v,text);
            auto a=Find(v);
            return !a.lift && !a.slope;
        };
        assert(changed("[\"Lower\", \"Raise\"]","[\"In\", \"Out\"]"));          // unknown labels
        assert(changed("child=\"blade_lift\"","child=\"other\""));               // not part of the blade's chain
        assert(changed("ask=\"slope.value\"","ask=\"blade_height.value\""));     // one lever for two joints
        assert(changed("body=\"moldboard\"","body=\"bucket\""));
    }
    {
        Blade b; auto t=Run(b);
        assert(t.phase==Test::Done && t.SlopeSign()==1);
        assert(std::abs(t.lowered-.10)<.02 && t.raised>.07);
        assert(t.firstLean<-2.9 && t.secondLean>2.9 && std::abs(b.slope)<.6);     // ends level
        Blade other; other.slopeWay=-1;
        auto o=Run(other); assert(o.phase==Test::Done && o.SlopeSign()==-1);
        Blade top; top.h=top.top;                                                // already on the upper stop
        assert(Run(top).phase==Test::Done);
    }
    auto fails=[](Blade b,string_view why,uint64_t gap=0) {
        const auto t=Run(b,gap); return t.phase==Test::Failed && string_view(t.reason)==why;
    };
    Blade b;
    b.liftWay=-1;     assert(fails(b,"Raise lowered the blade."));
    b={}; b.stuckSlope=true; assert(fails(b,"The blade did not respond."));
    b={}; b.oneWay=true; assert(fails(b,"Slope moved the wrong way."));
    b={}; b.drift=true; b.h=.40+.05; assert(fails(b,"Another part of the blade moved."));
    b={}; b.slope=4;  assert(fails(b,"Level the blade first."));
    b={};             assert(fails(b,"Edge reading lost.",3500));
    {
        // The outer limits cannot reach flat ground from the lowest allowed start.
        assert(startClear-(Test::drop+.05)-3.6576*std::sin((Test::lean+1)*.017453293)>.03);
        auto flat=[](double,double,double& y){y=30;return true;};
        assert(std::abs(Clearance(0,30.489,0,1,0,0,7.3152,flat)-.489)<1e-9);
        assert(std::abs(Clearance(0,30.489,0,.99863,.052336,0,7.3152,flat)-(.489-3.6576*.052336))<1e-6);   // 3 degrees
        auto mound=[](double x,double,double& y){y=std::abs(x-1.8)<.3?30.3:30;return true;};
        assert(Clearance(0,30.489,0,1,0,0,7.3152,mound)<startClear);      // between the centre and a tip
        auto hole=[](double x,double,double& y){y=30;return x<3;};
        assert(!(Clearance(0,30.489,0,1,0,0,7.3152,hole)>=stopClear));    // a missing reading never passes
        Test t; assert(t.LiftLever());
        t.phase=Test::First; assert(!t.LiftLever());
        t.phase=Test::Raise; assert(t.LiftLever());
    }
    assert(HeightAgrees(-.10,-.101) && !HeightAgrees(-.10,-.14) && !HeightAgrees(.10,-.10) && !HeightAgrees(0,0));
    assert(SlopeAgrees(3,-3.1) && !SlopeAgrees(3,-4) && !SlopeAgrees(0,0));
    std::cout<<"PASS blade check in the air, slope direction, limits and failures\n";
}
