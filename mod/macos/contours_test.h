#pragma once
#include "contours.h"
#include <cassert>

namespace macsurvey {
inline void contourTests() {
    Project p{};
    Contours c;
    int calls = 0, lines = 0;
    auto slope = [&](double x, double, double& y) { ++calls; y = x - 21.5; return true; };
    auto count = [&](Point,Point,bool) { ++lines; };
    c.step(slope,100);
    assert(!calls && !c.done);
    assert(c.begin(p,{20,70,0}));
    c.step(slope,0);
    c.step(slope,7);
    c.segments(1,count);
    assert(!lines && calls == 7 && c.samples == 7 && !c.hasData());
    c.step(slope,Contours::total);
    c.step(slope,1);
    assert(c.done && c.hasData() && c.progress()==1 && calls==Contours::total && !c.missing);
    assert(c.low == -17.5 && c.high == 14.5 && c.effectiveInterval(1) == 1);
    c.segments(1,[&](Point a, Point b, bool major) {
        assert(a.ground == b.ground && a.x == b.x && a.ground == a.x-21.5);
        assert(major == (int(a.ground)%5 == 0) && std::abs(b.z-a.z)==1);
        ++lines;
    });
    assert(lines == 1024);

    // A failed survey reading suppresses every cell sharing that corner.
    assert(c.begin(p,{}));
    c.step([](double x, double z, double& h) {
        h = x+.5;
        return x != 0 || z != 0;
    },Contours::total);
    lines = 0;
    c.segments(1,count);
    assert(c.missing == 1 && lines == 1020);
    assert(c.begin(p,{}));
    c.step([](double,double,double& h) { h = NAN; return true; },Contours::total);
    assert(!c.hasData() && c.done && c.missing == Contours::total);

    p.count = 2;
    p.points[0] = {-10, -20, 0};
    p.points[1] = {10, 20, 0};
    assert(c.begin(p,{8000,8000,0}));
    c.step([](double x, double z, double& h) {
        assert(std::abs(x) <= 12 && std::abs(z) <= 24);
        h = 3;
        return true;
    },Contours::total);
    lines = 0;
    c.segments(.25,count);
    assert(!lines && c.low == 3 && c.high == 3);
    p.points[1].x = 501;
    assert(!c.begin(p,{}) && !c.hasData());
    p.points[1].x = NAN;
    assert(!c.begin(p,{}));

    // Every cell is a saddle. Tiny requested intervals must stay bounded.
    assert(c.begin({},{}));
    c.step([](double x, double z, double& h) {
        h = (int(x+z)%2 == 0) ? 900000. : -900000.;
        return true;
    },Contours::total);
    assert(c.effectiveInterval(.01) > 900000);
    c.segments(.01,count);
    assert(lines == 2048);
}
} // namespace macsurvey
