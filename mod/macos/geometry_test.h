#pragma once
#include "geometry.h"
#include <cassert>
#include <limits>

namespace macsurvey {
inline void geometryTests() {
    const auto close = [](double x, double y) { return std::abs(x - y) < 1e-8; };
    Project p{};
    assert(!validBoundary(p) && nearest(p, {}).segment == -1);
    p.points[p.count++] = {0, 0, 1};
    p.points[p.count++] = {4, 0, 10};
    auto g = nearest(p, {2, 3, -8});
    assert(g.segment == 0 && g.east == 0 && g.north == 3 && g.distance == 3);
    g = nearest(p, {7, -4, 0});
    assert(g.east == -3 && g.north == -4 && g.distance == 5);
    p.points[p.count++] = {4, 3, 0};
    p.points[p.count++] = {0, 3, 0};
    assert(validBoundary(p) && length(p) == 11 && area(p) == 0 && !inside(p, 1, 1));
    Estimate e;
    assert(!e.begin(p));
    p.closed = true;
    assert(!e.begin(p));
    assert(length(p) == 14 && area(p) == 12 && inside(p, 4, 3) && inside(p, 0, 2));
    assert(inside(p, 2, 1) && !inside(p, -.001, 2));
    g = nearest(p, {-2, 1, 100});
    assert(g.segment == 3 && g.east == 2 && g.north == 0);
    p.hasDesign = true;
    p.design = 5;
    assert(e.begin(p));
    int calls = 0;
    auto slope = [&](double x, double z, double& h) {
        assert(inside(p, x, z));
        ++calls;
        h = p.design + x - 2;
        return true;
    };
    e.step(p, slope, 0);
    assert(!calls && e.progress() == 0);
    e.step(p, slope, 3);
    assert(calls == 3 && e.samples == 3 && !e.done && e.progress() > 0 && e.progress() < 1);
    e.step(p, slope, 4096);
    assert(e.done && !e.missing && e.samples == calls && e.progress() == 1);
    assert(close(e.cut, e.fill) && std::abs(e.cut - 6) < .25);
    e.step(p, slope, 1);
    assert(calls == e.samples);
    // No partial number may escape a failed or superseded survey.
    assert(e.begin(p));
    e.step(p, slope, 1);
    e.step(p, [](double, double, double&) { return false; }, 1);
    e.step(p, [](double, double, double& h) { h = std::numeric_limits<double>::quiet_NaN(); return true; }, 1);
    e.step(p, slope, 4096);
    assert(e.done && e.missing == 2 && !e.cut && !e.fill);
    assert(e.begin(p));
    e.step(p, slope, 3);
    p.points[0].x = .2;
    e.step(p, slope, 4096);
    assert(e.done && e.missing && !e.cut && !e.fill);
    p.points[0].x = 0;
    std::swap(p.points[1], p.points[2]);
    assert(!validBoundary(p) && !e.begin(p)); // bow tie
    p.points[2] = p.points[1];
    assert(!validBoundary(p) && !e.begin(p));
    p.points[1] = {2, 0, 0};
    p.points[2] = {1, 0, 0};
    assert(!validBoundary(p)); // doubles back

    // Re-entrant corner. Never sample the notch, in either winding.
    p = {{{0,0,0}, {4,0,0}, {4,1,0}, {1,1,0}, {1,3,0}, {0,3,0}}, 6, true, true, 30};
    for (double depth : {-1.5, 2.5}) {
        assert(validBoundary(p) && area(p) == 6 && !inside(p, 2, 2));
        assert(e.begin(p));
        e.step(p, [&](double x, double z, double& h) {
            assert(x >= 0 && z >= 0 && x <= 4 && z <= 3 && (x <= 1 || z <= 1));
            h = p.design + depth;
            return true;
        }, 4096);
        assert(e.done && !e.missing && close(e.cut - e.fill, 6 * depth));
        assert((depth < 0 && !e.cut) || (depth > 0 && !e.fill));
        std::reverse(p.points, p.points + p.count);
    }
    // A long thin outline far from the origin still receives budgeted probes.
    p = {{{900000,0,0},{910000,0,0},{910000,.001,0},{900000,.001,0}}, 4, true, true, 0};
    assert(validBoundary(p) && e.begin(p));
    e.step(p, [](double, double, double& h) { h = 1; return true; }, 4096);
    assert(e.done && e.samples <= 4096 && close(e.cut, 10) && !e.fill);
    p.design = std::numeric_limits<double>::infinity();
    assert(!e.begin(p) && !e.cut && !e.fill);
}
} // namespace macsurvey
