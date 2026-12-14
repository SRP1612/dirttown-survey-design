// proj_test.cpp - the proposed surface: curved roads along their curves (src/proj.h), side slopes (src/volumes.h)
#include <array>
#include "../src/proj.h"
#include "../src/volumes.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-62s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

int main() {
    // a 90 degree bend east then north (+z), R 10: PC (10, 0), PT (20, 10), centre (10, 10). Level 10.
    stake::Design d; stake::Feature f; f.name = "Red road"; f.area = 0; int n = 0;
    for (auto q : std::initializer_list<std::array<double, 3>>{{0, 0, 10}, {20, 0, 10}, {20, 20, 10}}) {
        stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = n + 1; f.pts.push_back(p);
    }
    d.f.push_back(f);
    const auto al = align::Build(d.f[0], 0, [](const stake::P&) { return 10.0; }, 5);
    std::vector<bank::Surface> banks{bank::Make(al, 0, 20)};
    const proj::Projection pj = proj::Build(d, banks, 1.0);
    True("road replaced by a dense centreline", pj.Curved(0) && pj.d.f[0].pts.size() > 20);
    Near("starts at the first stick", pj.d.f[0].pts.front().x, 0);
    Near("ends at the last stick", pj.d.f[0].pts.back().z, 20);
    double y; std::string on;
    // the PI corner (20, 0): on the chords, off the curve (it is 4.14 m outside the arc's middle at 14.14 from the centre)
    True("straight legs: the PI corner is on the road", stake::Elevation(d, 20, 0, 2, &y, &on));
    True("proposed: the PI corner is off the road (half width 2)", !proj::Elevation(pj, 20, 0, 2, &y, &on));
    // the arc's middle (17.07, 2.93): 2.93 m from both legs, on the curve
    True("straight legs: the arc's middle is off the road", !stake::Elevation(d, 17.0710678, 2.9289322, 2, &y, &on));
    True("proposed: the arc's middle is on the road", proj::Elevation(pj, 17.0710678, 2.9289322, 2, &y, &on) && on == "Red road");

    // banked: 10 % on the curve, runoff 0 (jumps in at the PC): outside (away from the centre) high
    std::vector<bank::Surface> b2{bank::Make(al, 10, 0)};
    const proj::Projection pb = proj::Build(d, b2, 1.0);
    size_t fi = 9;
    proj::Elevation(pb, 10 + 7.0710678 * 1.1, 10 - 7.0710678 * 1.1, 2, &y, &on, &fi);   // 1 m outside the arc's middle
    Near("banked: 1 m outside the arc's middle is 0.1 higher", y, 10.1, 1e-3);
    True("banked: feature index reported", fi == 0);

    // side slopes on the proposed surface, flat ground at 8 (design 2 m above: fill at 2:1 -> daylight 4 m out)
    vol::Params pr; pr.roadHalf = 2; pr.cutSlope = 2; pr.fillSlope = 2; pr.maxReach = 15;
    vol::Surface s; s.Set(pj.d, pr);
    s.SetExact([&pj](int f, double x, double z, double* yy) { return f >= 0 && pj.Height(size_t(f), x, z, yy); });
    const vol::Ground flat8 = [](float, float, float* g) { *g = 8; return true; };
    vol::Hit h;
    True("on the top", s.At(5, 1, flat8, &h) && !h.slope); Near("top height", h.y, 10);
    True("1 m past the shoulder: fill slope", s.At(5, 3, flat8, &h) && h.slope); Near("fill slope 1 m out at 2:1", h.y, 9.5, 1e-9);
    True("5 m past the shoulder: daylighted (off)", !s.At(5, 7, flat8, &h));
    // slope beside the curve: 1 m outside the arc's middle shoulder (radius 13 from the centre)
    True("fill slope follows the curve", s.At(10 + 13 / 1.41421356, 10 - 13 / 1.41421356, flat8, &h) && h.slope);
    Near("... 1 m out", h.y, 9.5, 1e-3);
    // cut: ground at 13 -> 3 m above; 2:1 -> 6 m out
    const vol::Ground flat13 = [](float, float, float* g) { *g = 13; return true; };
    True("cut slope 2 m out", s.At(5, 4, flat13, &h) && h.slope); Near("... height", h.y, 11, 1e-9);

    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
