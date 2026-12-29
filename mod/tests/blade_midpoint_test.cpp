#define NOMINMAX
#include "../src/stakeless.h"
#include <cassert>
#include <cstdio>

using namespace trial;

// Read the completed transform separately from the in-place update. With
// MSVC /O2 + ASan, an inlined calculation reused the pre-Corner plate x.
__declspec(noinline) static double CentreError(const Edge& measured, const Edge& expected) {
    return std::hypot(measured.x-expected.x, measured.y-expected.y, measured.z-expected.z);
}

int main() {
    // A 7.4 m edge on a 7.32 m road. Roll around the direction of travel.
    stake::Feature road;
    road.pts={{-30,0,8},{30,0,8}};
    auto surface=bank::Make(align::Build(road,0,[](const stake::P&){return 0.;},2),0.,0.);
    surface.halfWidth=3.66;
    Errors errors{};
    for (double sign : {-1.,1.}) for (double end : {.365,1.475}) {
        double tilt=-sign*.24, level=std::sqrt(1-tilt*tilt);
        blade_midpoint::Frame frame{{0,8,0},{0,tilt,level},{0,level,-tilt},{-1,0,0}};
        auto edgeAt=[&](double x,double y,double z) {
            return Edge{-z,8+x*tilt+y*level,x*level-y*tilt,0,0,float(tilt),float(level),0,7.4f};
        };
        auto wing=edgeAt(sign*3.615,-.703,end);
        const auto main=edgeAt(0,-1.0135,.930);
        assert(!Sample(surface,wing,0,&errors,2.22));
        assert(blade_midpoint::Resolve(frame,wing));
        assert(std::abs(wing.x-main.x)<.001 && std::abs(wing.y-main.y)<.001 && std::abs(wing.z-main.z)<.001);
        assert(Sample(surface,wing,0,&errors,2.22));
        assert(std::abs(errors.centre-(main.y-8))<.001);
        assert(std::abs(errors.plus-errors.minus-7.4*tilt)<.001);
        auto centred=main;
        // A sweep begins level and the blade then moves in all three axes.
        blade_midpoint::SweepReference ref;
        blade_midpoint::Frame initial{{0,8,0},{0,0,1},{0,1,0},{-1,0,0}};
        initial.origin={1,8.4,0};
        assert(!ref.Learn(initial,edgeAt(sign*3.615,-.703,end)));
        assert(ref.Learn(initial,Edge{-.930,8-1.0135,0,0,0,0,1,0,7.4f}));
        auto shiftedFrame=frame;
        shiftedFrame.origin={1,8+.4*level,-.4*tilt};
        auto plate=edgeAt(sign*3.615,-.703,end);
        assert(!blade_midpoint::Resolve(shiftedFrame,plate));
        auto unrelated=plate;
        unrelated.x+=.01;
        assert(!ref.Corner(shiftedFrame,unrelated));
        assert(!ref.Corner(shiftedFrame,centred));
        assert(CentreError(plate,main)>3.0);
        assert(ref.Corner(shiftedFrame,plate));
        assert(CentreError(plate,main)<.001);
        // K11 v11 places the blade origin 4.99 m ahead of the body.
        // The level reading includes sub-millimetre measurement error.
        initial.origin={4.99,8.247,0};
        Edge start{-.92989,8-1.01384,0,0,0,0,1,0,7.4f};
        if (!ref.Learn(initial,start)) {
            puts("FAIL K11 v11 rejected the measured level cutting line");
            return 1;
        }
        shiftedFrame.origin={4.99,8+.247*level,-.247*tilt};
        plate=edgeAt(sign*3.615,-.703,end);
        assert(CentreError(plate,main)>3.0);
        assert(ref.Corner(shiftedFrame,plate));
        assert(CentreError(plate,main)<.001);
        initial.origin.x+=.01;
        assert(!ref.Learn(initial,start));
        initial.origin={4.99,8.257,0};
        assert(!ref.Learn(initial,start));
        initial.origin={-4.99,8.247,0};
        assert(!ref.Learn(initial,start));
        assert(blade_midpoint::Resolve(frame,centred) && centred.x==main.x && centred.y==main.y && centred.z==main.z);
        auto wrong=edgeAt(sign*2,-.703,end);
        assert(!blade_midpoint::Resolve(frame,wrong));
        auto shifted=wing;
        shifted.z+=sign*5;
        assert(!Sample(surface,shifted,0,&errors,2.22));
        auto invalid=frame;
        invalid.up.y=NAN;
        assert(!blade_midpoint::Resolve(invalid,wing));
        invalid=frame;
        invalid.forward=frame.up;
        assert(!blade_midpoint::Resolve(invalid,wing));
        invalid.forward={1,0,0};
        assert(!blade_midpoint::Resolve(invalid,wing));
        auto flipped=main;
        flipped.dz*=-1;
        assert(!blade_midpoint::Resolve(frame,flipped));
    }
    puts("PASS blade midpoint, both side plates and ends, genuine misses and invalid transforms");
}
