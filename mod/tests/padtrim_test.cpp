// padtrim_test.cpp - "pad max edge m" (src/padtrim.h, stake::TrimPad / Legs / PadPlace): long triangles left out,
// the kept surface equals the game's planes inside, level from the nearest kept edge outside, a pad that would lose
// everything keeps it all, 0 = off. The Green pad from the 2026-12-14 F8 dump (a row of sticks snapped to a road's
// edge and three sticks up the hill: the "pyramid").
#include "../src/stakeout.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-62s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static stake::Feature Pad(std::initializer_list<std::array<double, 3>> pts, double maxEdge) {
    stake::Feature f; f.name = "Green pad"; f.area = 3; f.pad = true; int n = 0;
    for (auto q : pts) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.idx = n - 1; f.pts.push_back(p); }
    stake::ShapePad(f);
    stake::TrimPad(f, maxEdge);
    return f;
}
static double Longest(const stake::Feature& f) {
    double m = 0; auto v = stake::PadVerts(f);
    for (auto& t : f.tri) m = std::max(m, padtrim::MaxEdge(v, t));
    return m;
}

int main() {
    // Recorded 1 m soft width (HANDOFF, T0) and the formula in stick_functions.md.
    // Planes y=10 and y=10+z meet at z=0. At half width the other plane weighs 1/4.
    {
        stake::Feature f; f.pad = true;
        f.pts = {{-3,0,10},{3,0,10},{0,4,14},{0,-4,10},{20,5,30}};
        f.tri = {{0,1,2},{1,0,3},{1,4,2}};
        stake::TrimPad(f, 7);
        True("fixture trimmed", stake::Trimmed(f));
        auto s = padtrim::Make(stake::PadVerts(f), f.tri);
        auto check = [&](double z, double expected, double slope) {
            double h, gx, gz, top;
            True("on pad", padtrim::HeightGrad(s,0,z,&h,&gx,&gz));
            Near("crease height",h,expected);
            Near("along crease",gx,0);
            Near("across crease",gz,slope);
            True("on trimmed stakeout", stake::PadTop(f,0,z,&top));
            Near("stakeout matches hold",top,h);
        };
        check(-1.5,10,0); check(-1,10,0); check(-.5,9.875,-.125);
        check(0,10,.5); check(.5,10.375,1.125); check(1,11,1); check(1.5,11.5,1);
        double h;
        padtrim::HeightGrad(s,1.49,2,&h,nullptr,nullptr);
        Near("cut neighbour cannot soften outline",h,12);
        std::reverse(f.tri.begin(), f.tri.end());
        s = padtrim::Make(stake::PadVerts(f), f.tri);
        check(0,10,.5);
    }
    const auto green = {std::array<double, 3>{60.714, 36.665, 7.56}, {71.465, 40.906, 6.28}, {75.695, 38.641, 6.72},
                        {79.442, 37.220, 7.08}, {85.140, 35.962, 7.60}, {91.281, 35.303, 7.56}, {74.553, 26.876, 12.00},
                        {85.355, 25.526, 10.00}, {60.918, 51.404, 4.94}, {53.693, 32.479, 11.00}, {64.864, 46.338, 5.52},
                        {68.404, 43.081, 5.94}, {74.397, 39.255, 6.58}};
    // ---- off: the game's whole pad
    {
        auto f = Pad(green, 0);
        True("off: nothing cut", f.cut.empty() && !stake::Trimmed(f));
        True("off: a triangle longer than 30 m (the road-bay chord)", Longest(f) > 30);
        True("off: the legs are the hull ring", stake::Legs(f).size() == stake::Ring(f));
    }
    // ---- 20 m: the long chords and the far fans go
    {
        auto full = Pad(green, 0);
        auto f = Pad(green, 20);
        True("20 m: trimmed", stake::Trimmed(f));
        True("20 m: kept + cut = all", f.tri.size() + f.cut.size() == full.tri.size());
        True("20 m: no kept triangle longer than 20 m", Longest(f) <= 20 + 1e-9);
        auto v = stake::PadVerts(f);
        bool allLong = true;
        for (auto& t : f.cut) allLong = allLong && padtrim::MaxEdge(v, t) > 20;
        True("20 m: every cut triangle has an edge over 20 m", allLong);
        // the stick up the hill at (53.693, 32.479) is only on long triangles: left out
        size_t far = 0; for (size_t i = 0; i < f.pts.size(); i++) if (std::fabs(f.pts[i].x - 53.693) < 1e-6) far = i;
        True("20 m: the far stick is left out", stake::PadPlace(f, far) == 2);
        // a stick in the row along the road is still used
        size_t row = 0; for (size_t i = 0; i < f.pts.size(); i++) if (std::fabs(f.pts[i].x - 71.465) < 1e-6) row = i;
        True("20 m: a road-row stick is kept", stake::PadPlace(f, row) != 2);

        // the surface: inside a kept triangle it is that triangle's plane (= PadTop)
        auto s = padtrim::Make(v, f.tri);
        const auto& t = f.tri.front();
        const double cx = (f.pts[t[0]].x + f.pts[t[1]].x + f.pts[t[2]].x) / 3, cz = (f.pts[t[0]].z + f.pts[t[1]].z + f.pts[t[2]].z) / 3;
        double h = 0, gx = 0, gz = 0, y = 0;
        True("inside: the hook answers inside", padtrim::HeightGrad(s, cx, cz, &h, &gx, &gz));
        True("inside: PadTop agrees it is on the pad", stake::PadTop(f, cx, cz, &y));
        Near("inside: same height as PadTop", h, y);
        const double e = 0.01; double h2 = 0;
        padtrim::HeightGrad(s, cx + e, cz, &h2, nullptr, nullptr); Near("inside: gx matches the plane", gx, (h2 - h) / e, 1e-6);
        padtrim::HeightGrad(s, cx, cz + e, &h2, nullptr, nullptr); Near("inside: gz matches the plane", gz, (h2 - h) / e, 1e-6);
        // the stick heights themselves are exact
        for (size_t i = 0; i < f.pts.size(); i++) {
            if (stake::PadPlace(f, i) == 2) continue;
            padtrim::HeightGrad(s, f.pts[i].x, f.pts[i].z, &h, nullptr, nullptr);
            if (std::fabs(h - f.pts[i].y) > 1e-6) { True("a kept stick's height is exact", false); break; }
        }
        // outside (the road bay between the row and the old 34 m chord): off the pad for the mod, level from the edge
        const double bx = 80, bz = 45;
        True("road bay: not on the pad (PadTop)", !stake::PadTop(f, bx, bz, &y));
        True("road bay: the hook still answers (outside)", !padtrim::HeightGrad(s, bx, bz, &h, &gx, &gz));
        Near("road bay: level (gx)", gx, 0); Near("road bay: level (gz)", gz, 0);
        True("road bay: between the road row's heights", h > 6.0 && h < 7.7);
        // far outside: the nearest edge's height, continuous with the inside at the edge
        const auto lg = stake::Legs(f).front();  // a copy: Legs returns a temporary
        const double mx = (f.pts[lg.first].x + f.pts[lg.second].x) / 2, mz = (f.pts[lg.first].z + f.pts[lg.second].z) / 2;
        double hin = 0; padtrim::HeightGrad(s, mx, mz, &hin, nullptr, nullptr);
        Near("edge: the midpoint is the mean of its sticks", hin, (f.pts[lg.first].y + f.pts[lg.second].y) / 2, 1e-6);
        True("legs: a closed outline (every stick on it twice)", [&] {
            std::map<int, int> deg; for (auto& e : stake::Legs(f)) { deg[e.first]++; deg[e.second]++; }
            for (auto& [k, d] : deg) if (d % 2) return false;
            return !deg.empty();
        }());
    }
    // ---- too small: every triangle would go, so the pad stays whole
    {
        auto f = Pad(green, 2);
        True("2 m: nothing kept would be left: the pad stays whole", !stake::Trimmed(f) && Longest(f) > 30);
    }
    // ---- a plain 4-corner pad with short edges: 20 m cuts nothing, so the game keeps it
    {
        auto f = Pad({{0, 0, 5}, {10, 0, 5}, {10, 10, 6}, {0, 10, 6}}, 20);
        True("small square: not trimmed", !stake::Trimmed(f) && f.tri.size() == 2);
        True("small square: a hull stick is on the outline", stake::PadPlace(f, 0) == 1);
    }

    // ---- a near-collinear sliver (sticks snapped along a 45 degree line): no slack outside it, no huge planes
    {
        std::vector<padtrim::V> v = {{500, 500, 5}, {510, 510, 6}, {520, 520 + 3e-5, 7}, {510, 530, 6}};
        auto s = padtrim::Make(v, {{0, 1, 2}, {0, 2, 3}});
        True("sliver: a point off it is not in it", !padtrim::In(s, 0, 512, 515));
        double h = 0;
        True("sliver: a point beside it is in the real triangle", padtrim::HeightGrad(s, 512, 515, &h, nullptr, nullptr));
        True("sliver: a sane height there", h > 4.9 && h < 7.1);
    }

    // ---- #57: Valley S&D pad P10 (points 105-117, as saved): a road-facing row inside the hull. Full, partial,
    // then a limit under every triangle, which keeps the whole pad and says so (stake::TrimKeepsAll)
    {
        const auto p10 = {std::array<double, 3>{84.054, 37.982, 9.444}, {81.977, 27.613, 9.444}, {76.663, 22.667, 9.444},
                          {68.254, 14.839, 9.444}, {64.508, 11.351, 8.963}, {78.259, -6.003, 9.444}, {93.454, -15.822, 9.444},
                          {110.186, -14.177, 9.444}, {119.018, -3.315, 9.444}, {118.024, 12.160, 9.444}, {96.076, 44.938, 9.444},
                          {85.245, 57.728, 7.675}, {84.469, 46.834, 9.444}};
        auto full = Pad(p10, 0);
        True("P10 off: 16 triangles", full.tri.size() == 16 && !stake::TrimKeepsAll(full));
        size_t before = full.tri.size() + 1;
        for (double m : {30.5, 22.9, 15.2}) {
            auto f = Pad(p10, m);
            const size_t kept = f.tri.size();
            True("P10 partial: trimmed, fewer each step", stake::Trimmed(f) && kept < before && kept + f.cut.size() == 16 && !stake::TrimKeepsAll(f));
            before = kept;
            double top;   // a trimmed-out spot reads the kept outline (level outward), a kept one its plane
            True("P10 partial: a kept triangle's centre is on the pad", [&] {
                const auto& t = f.tri.front();
                const double x = (f.pts[t[0]].x + f.pts[t[1]].x + f.pts[t[2]].x) / 3, z = (f.pts[t[0]].z + f.pts[t[1]].z + f.pts[t[2]].z) / 3;
                return stake::PadTop(f, x, z, &top);
            }());
        }
        auto all = Pad(p10, 3);
        const double least = stake::TrimKeepsAll(all);
        True("P10 3 m: whole pad kept, and reported", !stake::Trimmed(all) && all.tri.size() == 16 && least > 3);
        auto at = Pad(p10, least);
        True("P10 at the reported limit: trimming starts", stake::Trimmed(at) && !stake::TrimKeepsAll(at));
    }

    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
