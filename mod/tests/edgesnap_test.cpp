// edgesnap_test.cpp - snap to a road's edge (src/edgesnap.h): the nearest point on the centreline offset by the road
// half width, along straight legs and arcs, which side, the road's ends, the height there (grade + bank), no road
// in range.
#include <array>
#include "../src/edgesnap.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-62s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static stake::Feature Road(const char* name, int area, std::initializer_list<std::array<double, 3>> pts, bool pad = false) {
    stake::Feature f; f.name = name; f.area = area; f.pad = pad; int n = 0;
    for (auto q : pts) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = n + 100 * (area + 1); f.pts.push_back(p); }
    return f;
}

int main() {
    using edgesnap::Hit;
    {
        auto f = Road("loop", 0, {{0, 0, 0}, {20, 0, 0}, {20, 20, 0}});
        True("open endpoints eligible", edgesnap::CanSnapStick(f, 0) && edgesnap::CanSnapStick(f, 2));
        True("open middle ineligible", !edgesnap::CanSnapStick(f, 1));
        auto open = edgesnap::Straight(f, 0);
        True("open road has two legs", !open.closed && open.el.size() == 2);
        f.closed = true;
        True("loop has no eligible ends", !edgesnap::CanSnapStick(f, 0) && !edgesnap::CanSnapStick(f, 2));
        auto loop = edgesnap::Straight(f, 0);
        True("loop includes closing leg", loop.closed && loop.el.size() == 3);
    }
    // ---- a straight 2-stick road east, 10 -> 12 over 20 m, half width 4 (left of travel = +z)
    {
        auto s = edgesnap::Straight(Road("Red road", 0, {{0, 0, 10}, {20, 0, 12}}), 0);
        Hit h;
        True("straight: found", edgesnap::OnRoad(s, 4, 10, 6, &h));
        Near("left edge x", h.x, 10); Near("left edge z", h.z, 4); Near("height on the grade", h.y, 11);
        True("left side", h.side == 1); Near("distance", h.d, 2); True("not at an end", !h.atEnd);
        edgesnap::OnRoad(s, 4, 10, -5, &h);
        Near("right edge z", h.z, -4); True("right side", h.side == -1); Near("right distance", h.d, 1);
        edgesnap::OnRoad(s, 4, 8, 1, &h);                              // on the road, nearer the left edge
        Near("from on the road: nearer edge z", h.z, 4); Near("... distance", h.d, 3);
        // past the end: the edge stops at the last stick (no end cap, no run-on)
        edgesnap::OnRoad(s, 4, 25, 5, &h);
        Near("past the end: x", h.x, 20); Near("past the end: z", h.z, 4); Near("past the end: height", h.y, 12);
        True("past the end: at an end", h.atEnd);
        edgesnap::OnRoad(s, 4, -3, -9, &h);
        Near("before the start: x", h.x, 0); Near("before the start: z", h.z, -4); True("... right, at an end", h.side == -1 && h.atEnd);
        Near("... height", h.y, 10);
        True("no width: nothing", !edgesnap::OnRoad(s, 0, 10, 6, &h));
    }
    // ---- an L of straight legs (curves off): east 20 m, then north 20 m; half 2. Left turn at (20, 0).
    {
        auto s = edgesnap::Straight(Road("Blue road", 1, {{0, 0, 5}, {20, 0, 5}, {20, 20, 5}}), 3);
        Hit h;
        edgesnap::OnRoad(s, 2, 23, -3, &h);                            // off the outside corner
        Near("outside corner mitred: x", h.x, 22); Near("outside corner mitred: z", h.z, -2); True("outside is the right", h.side == -1);
        edgesnap::OnRoad(s, 2, 19, 1.5, &h);                           // just inside the inside corner
        Near("inside corner trimmed: x", h.x, 18); Near("inside corner trimmed: z", h.z, 2); True("inside is the left", h.side == 1);
        edgesnap::OnRoad(s, 2, 25, 10, &h);
        Near("second leg right edge x", h.x, 22); Near("... z", h.z, 10);
        True("feature kept", h.feature == 3);
    }
    // ---- a curved road (align.h + bank.h): east then north, R 10: PC (10, 0), PT (20, 10), centre (10, 10)
    stake::Design d;
    d.f.push_back(Road("Red road", 0, {{0, 0, 10}, {20, 0, 10}, {20, 20, 10}}));
    const auto al = align::Build(d.f[0], 0, [](const stake::P&) { return 10.0; }, 5);
    {
        const auto s = bank::Make(al, 0, 20);
        Hit h; const double r2 = 1 / std::sqrt(2.0);
        edgesnap::OnRoad(s, 2, 10 + 15 * r2, 10 - 15 * r2, &h);        // 15 m from the centre at 45 degrees
        Near("arc outside edge x (radius 12)", h.x, 10 + 12 * r2, 1e-9); Near("... z", h.z, 10 - 12 * r2, 1e-9);
        True("arc outside is the right", h.side == -1); Near("... distance", h.d, 3, 1e-9);
        Near("... station mid-arc", h.s, 10 + 10 * align::kPi / 4, 1e-6);
        edgesnap::OnRoad(s, 2, 10 + 5 * r2, 10 - 5 * r2, &h);          // 5 m from the centre
        Near("arc inside edge x (radius 8)", h.x, 10 + 8 * r2, 1e-9); Near("... z", h.z, 10 - 8 * r2, 1e-9);
        True("arc inside is the left", h.side == 1);
        edgesnap::OnRoad(s, 2, 25, 26, &h);                            // past the last stick (20, 20)
        Near("curved road's end: x", h.x, 22); Near("... z", h.z, 20); True("... at an end", h.atEnd);
        // no mitre corner at the PI on a curved road: (23, -3) goes to the arc's outside edge, not to (22, -2)
        edgesnap::OnRoad(s, 2, 23, -3, &h);
        Near("curved: PI corner region lies on the outer arc (radius 12)", std::hypot(h.x - 10, h.z - 10), 12, 1e-9);
    }
    // ---- banked 10 %, runoff 0 (full at once on the arc), and a grade: the edge height is the surface's own
    {
        stake::Design g;
        g.f.push_back(Road("Red road", 0, {{0, 0, 10}, {20, 0, 12}, {20, 20, 14}}));
        const auto ag = align::Build(g.f[0], 0, [](const stake::P&) { return 10.0; }, 5);
        const auto s = bank::Make(ag, 10, 0);
        Hit h; const double r2 = 1 / std::sqrt(2.0);
        edgesnap::OnRoad(s, 2, 10 + 15 * r2, 10 - 15 * r2, &h);
        double c; bank::Height(s, 10 + 10 * r2, 10 - 10 * r2, &c);
        Near("banked: outside edge is 0.2 above the centreline (10 % x 2 m)", h.y - c, 0.2, 1e-6);
        Near("banked: cross-slope reported", h.q, -0.1, 1e-9);
        edgesnap::OnRoad(s, 2, 10 + 5 * r2, 10 - 5 * r2, &h);
        Near("banked: inside edge is 0.2 below", h.y - c, -0.2, 1e-6);
        // everywhere: a hit lies half width from the centreline and has the surface's height there
        int bad = 0, n = 0;
        for (double x = -6; x <= 30; x += 1.3) for (double z = -8; z <= 28; z += 1.7) {
            Hit k;
            if (!edgesnap::OnRoad(s, 2, x, z, &k)) { bad++; continue; }
            bank::Where w; double y;
            bank::Locate(s, k.x, k.z, &w); bank::Height(s, k.x, k.z, &y);
            if (std::fabs(w.d - 2) > 1e-6 || std::fabs(y - k.y) > 1e-6) bad++;
            n++;
        }
        printf("     (%d grid points)\n", n);
        True("grid: every hit is 2 m from the centreline at the surface's height", bad == 0);
    }
    // ---- a curve tighter than the half width: the inside edge folds away; hits are never inside the road
    {
        const auto at = align::Build(d.f[0], 0, [](const stake::P&) { return 3.0; }, 5);
        const auto s = bank::Make(at, 0, 20);
        int inside = 0;
        for (double x = 10; x <= 22; x += 0.5) for (double z = -2; z <= 10; z += 0.5) {
            Hit k;
            if (!edgesnap::OnRoad(s, 4, x, z, &k)) continue;
            bank::Where w; bank::Locate(s, k.x, k.z, &w);
            if (w.d < 4 - 0.011) inside++;
        }
        True("tight curve (R 3, half 4): no hit inside the road", inside == 0);
    }
    // ---- several roads: pads and the selected stick's own road left out; the nearest wins; none in range
    {
        stake::Design m;
        m.f.push_back(Road("Red road", 0, {{0, 0, 10}, {20, 0, 10}, {20, 20, 10}}));
        m.f.push_back(Road("Green pad", 2, {{30, 0, 3}, {40, 0, 3}, {40, 10, 3}, {30, 10, 3}}, true));
        m.f.push_back(Road("Blue road", 1, {{0, 30, 7}, {40, 30, 7}}));
        const auto am = align::Build(m.f[0], 0, [](const stake::P&) { return 10.0; }, 5);
        const auto pj = proj::Build(m, {bank::Make(am, 0, 20)}, 1.0);
        auto all = edgesnap::Roads(pj);
        True("roads: two (the pad left out)", all.size() == 2);
        True("roads: the curved one is its surface", all.size() == 2 && all[0].Curved() && !all[1].Curved());
        auto others = edgesnap::Roads(pj, 0);
        True("roads: skip the selected stick's own road", others.size() == 1 && others[0].feature == 2);
        // a pad corner at (35, 25): Blue's right edge (z 26) is 1 m away
        Hit h = edgesnap::Nearest(all, 4, 35, 25, 30);
        True("nearest: Blue road", h.ok && h.feature == 2); Near("... onto z 26", h.z, 26); Near("... height", h.y, 7);
        True("nearest: Blue's right edge (travel east)", h.side == -1);
        h = edgesnap::Nearest(all, 4, 25, 15, 30);                      // nearer Red's right edge (x 24, going north)
        True("nearest: Red road", h.ok && h.feature == 0); Near("... onto x 24", h.x, 24, 1e-9);
        h = edgesnap::Nearest(all, 4, 200, 200, 30);
        True("no road within 30 m: nothing", !h.ok);
        True("no roads: nothing", !edgesnap::Nearest({}, 4, 0, 0, 30).ok);
    }

    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
