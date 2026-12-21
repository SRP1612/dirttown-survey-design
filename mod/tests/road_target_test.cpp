// road_target_test.cpp - #55: a point to the proposed road surface under it (keeps x / z, takes the road's height
// with grade and bank, only inside the road's width and between its ends, the overlap owner first), and onto the
// nearest road centre.
#include <array>
#include "../src/road_target.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-62s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static stake::Feature Road(int area, std::initializer_list<std::array<double, 3>> pts) {
    stake::Feature f; f.name = "road"; f.area = area; int n = 0;
    for (auto q : pts) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = n + 100 * (area + 1); f.pts.push_back(p); }
    return f;
}

int main() {
    // a straight road east along z = 0, rising 1 m in 20 m, 8 m wide (half 4)
    auto flat = edgesnap::Straight(Road(0, {{0, 0, 10}, {20, 0, 11}}), 0);
    {
        auto h = roadtarget::Surface({flat}, 4, 10, -3);                 // 3 m off centre, inside the width
        True("straight: on the road", h.ok && h.feature == 0 && h.roads == 1);
        Near("straight: keeps x", h.x, 10); Near("straight: keeps z", h.z, -3);
        Near("straight: the grade's height, level across", h.y, 10.5);
        True("straight: beside the road (side slope) is not on it", !roadtarget::Surface({flat}, 4, 10, -5).ok);
        True("straight: past the end is not on it", !roadtarget::Surface({flat}, 4, 21, 0).ok);
        auto c = roadtarget::Centre({flat}, 4, 10, -6, 30);
        True("centre: found beside the road", c.ok);
        Near("centre: the foot x", c.x, 10); Near("centre: the foot z", c.z, 0); Near("centre: its height", c.y, 10.5);
        True("centre: out of reach", !roadtarget::Centre({flat}, 4, 10, -40, 30).ok);
    }
    {   // The outside of a sharp internal corner belongs to the rounded footprint.
        auto f = Road(0, {{0,0,1}, {20,0,2}, {20,20,3}});
        auto s = edgesnap::Straight(f, 0);
        const auto corner = roadtarget::Surface({s}, 4, 21, -1);
        True("internal vertex is on the road", corner.ok);
        Near("corner uses vertex elevation", corner.y, 2);
        True("corner excludes beyond radial width", !roadtarget::Surface({s}, 4, 23, -3).ok);
        True("before open start excluded", !roadtarget::Surface({s}, 4, -1, -1).ok);
        True("after open end excluded", !roadtarget::Surface({s}, 4, 21, 21).ok);
        f.closed = true;
        True("loop seam is internal", roadtarget::Surface({edgesnap::Straight(f, 0)}, 4, -1, -1).ok);
    }
    // a banked 90 degree curve: the outside edge higher, a point off centre takes the bank at its own offset
    {
        auto f = Road(1, {{0, 0, 10}, {40, 0, 10}, {40, 40, 10}});
        auto a = align::Build(f, 1, [](const stake::P&) { return 20.0; }, 5);
        auto s = bank::Make(a, 6.0, 20);                                  // 6 % bank
        s.feature = 1;
        // the middle of the arc: centre (20, 20), radius 20; 45 degrees round
        const double cx = 20 + 20 * std::cos(-3.14159265358979 / 4), cz = 20 + 20 * std::sin(-3.14159265358979 / 4);
        const double ox = cx + (cx - 20) / 20 * 2, oz = cz + (cz - 20) / 20 * 2;   // 2 m to the outside
        const double ix = cx - (cx - 20) / 20 * 2, iz = cz - (cz - 20) / 20 * 2;   // 2 m to the inside
        auto out = roadtarget::Surface({s}, 4, ox, oz), in = roadtarget::Surface({s}, 4, ix, iz);
        double centreY; bank::Height(s, cx, cz, &centreY);
        True("bank: both sides on the road", out.ok && in.ok);
        Near("bank: outside 2 m higher by the bank", out.y - centreY, 0.12, 1e-3);
        Near("bank: inside 2 m lower by the bank", in.y - centreY, -0.12, 1e-3);
        Near("bank: matches the design surface", out.y, [&] { double y; bank::Height(s, ox, oz, &y); return y; }(), 1e-9);
    }
    // a taper: 8 m wide at the start, 4 m at the end; 3 m off centre is on it near the start, beside it near the end
    {
        auto t = flat; t.widths = {{0, 8}, {20, 4}};
        True("taper: 3 m off centre at the wide end", roadtarget::Surface({t}, 4, 2, -3).ok);
        True("taper: 3 m off centre at the narrow end is beside it", !roadtarget::Surface({t}, 4, 18, -3).ok);
    }
    // a crossing: two roads hold the point; the projection's owner wins, else the nearer centreline
    {
        auto other = edgesnap::Straight(Road(2, {{12, -10, 20}, {12, 10, 20}}), 2);
        auto near = roadtarget::Surface({flat, other}, 4, 11.5, -2);   // 2 m off one, 0.5 m off the other
        True("overlap: both counted", near.ok && near.roads == 2);
        True("overlap: the nearer centreline without an owner", near.feature == 2);
        auto owned = roadtarget::Surface({flat, other}, 4, 11, -1, 0);
        True("overlap: the owner wins", owned.ok && owned.feature == 0);
        Near("overlap: the owner's height", owned.y, 10.55);
        // a projection height (a fork's blended surface) overrides the road's own
        auto blended = roadtarget::Surface({flat}, 4, 10, 0, SIZE_MAX, [](size_t, double, double, double* y) { *y = 42; return true; });
        Near("own height: the projection's", blended.y, 42);
    }
    True("no roads: nothing", !roadtarget::Surface({}, 4, 0, 0).ok && !roadtarget::Centre({}, 4, 0, 0, 30).ok);
    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
