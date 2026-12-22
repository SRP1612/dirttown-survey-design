// bake_test.cpp - a banked road baked to pad sticks (src/bake.h), checked against the game's pad triangulation done
// offline (Delaunay + hull fill + 5 degree peel): road triangles span neighbouring pairs only, stay within the road's
// width and match bank::Height at their centroids within 2 cm.
#include "../src/bake.h"
#include <cstdio>
#include <algorithm>
#include <set>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-62s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static stake::Feature F(std::initializer_list<std::array<double, 3>> v) {
    stake::Feature f; f.name = "Black road"; f.area = 4; int n = 0;
    for (auto& q : v) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = n + 1; f.pts.push_back(p); }
    return f;
}
static align::Alignment A(const stake::Feature& f, double R) { return align::Build(f, 0, [&](const stake::P&) { return R; }, 5); }

// every property a bake must have, for one road
static void Props(const char* name, const bank::Surface& s, const bake::Result& r, double W) {
    char t[160];
    snprintf(t, sizeof t, "%s: baked (%s)", name, r.why.c_str()); True(t, r.ok);
    if (!r.ok) return;
    snprintf(t, sizeof t, "%s: two sticks a station, at most 256", name); True(t, r.pts.size() == 2 * r.st.size() && r.pts.size() <= 256);
    bool snapped = true, gap = true, edges = true;
    for (auto& p : r.pts) if (std::fabs(p.y / 0.02 - std::round(p.y / 0.02)) > 1e-6) snapped = false;
    for (size_t i = 0; i < r.pts.size(); i++)
        for (size_t j = i + 1; j < r.pts.size(); j++)
            if (std::hypot(r.pts[i].x - r.pts[j].x, r.pts[i].z - r.pts[j].z) < 0.5) gap = false;
    for (auto& p : r.pts) { bank::Where w; if (!bank::Locate(s, p.x, p.z, &w) || std::fabs(w.d - W / 2) > 1e-6) edges = false; }
    snprintf(t, sizeof t, "%s: heights on the 0.02 m steps", name); True(t, snapped);
    snprintf(t, sizeof t, "%s: no two sticks within 0.5 m", name); True(t, gap);
    snprintf(t, sizeof t, "%s: every stick on an edge (W/2 from the centreline)", name); True(t, edges);
    // heights: each stick is the design at its spot, within the 0.01 m snap
    double worst = 0;
    for (auto& p : r.pts) { double h = 0; bank::Height(s, p.x, p.z, &h); worst = std::max(worst, std::fabs(h - p.y)); }
    snprintf(t, sizeof t, "%s: sticks at the design height (snap only)", name); Near(t, worst, 0, 0.0100001);
    // spacing: <= W and <= sqrt(0.4 R) on curves and run-offs
    bool spaced = true;
    for (size_t i = 0; i + 1 < r.st.size(); i++) {
        const double a = r.st[i], b = r.st[i + 1];
        for (auto& c : s.cv) {
            const double lo = c.e > 0 ? std::min(c.sLevelIn, c.sPC) : c.sPC, hi = c.e > 0 ? std::max(c.sLevelOut, c.sPT) : c.sPT;
            if (a >= lo - 1e-9 && b <= hi + 1e-9 && b - a > std::min({W, std::sqrt(0.4 * c.R), 5.0}) + 1e-6) spaced = false;
        }
    }
    snprintf(t, sizeof t, "%s: on curves and run-offs no wider than min(W, sqrt(0.4 R), 5)", name); True(t, spaced);
    // the game's pad, offline
    const bake::Tin tin = bake::PadTin(r.pts);
    const bake::Check c = bake::Verify(s, r.pts, tin, W);
    printf("     %s: %zu sticks, %zu triangles (%d on the road, %d off it), %d filled, %d peeled, worst %.1f mm\n",
           name, r.pts.size(), tin.tri.size(), c.onRoad, c.offRoad, tin.filled, tin.peeled, c.worst * 1000);
    snprintf(t, sizeof t, "%s: the pad's outline is one loop", name); True(t, tin.oneLoop);
    snprintf(t, sizeof t, "%s: road triangles span neighbouring pairs only", name); True(t, c.onRoad > 0 && c.across == 0);
    snprintf(t, sizeof t, "%s: road triangles no wider than the road", name); True(t, c.wide == 0);
    snprintf(t, sizeof t, "%s: pad = bank::Height at road triangle centroids (2 cm)", name); True(t, c.high == 0 && c.worst <= 0.02);
    snprintf(t, sizeof t, "%s: Verify passes (%s)", name, c.why.c_str()); True(t, c.ok);
}

int main() {
    {
        std::vector<bake::Pt> points={{0,0,1,0},{0,6,1,0},{1,1,1,1},{2,0,1,2}};
        bake::Tin tin;
        tin.tri={{0,1,2},{0,2,3}};
        auto report=bake::InspectCoverage(points,tin,true,3);
        True("only the bridge is extra",report.extra.size()==2 && !report.extra[0] && report.extra[1]);
        True("coverage uses plan area",report.totalArea==4 && report.extraArea==1);
        True("S&D trim leaves one face",report.kept==1);
        auto ordinary=bake::InspectCoverage(points,tin,false,0);
        True("whole ordinary pad",ordinary.extraArea==0 && ordinary.kept==2);
        True("all cut is the keep-all fallback",bake::InspectCoverage(points,tin,true,1).kept==2);
        stake::Feature pad;
        pad.pad=true;
        for (const auto& p : points) pad.pts.push_back({p.x,p.z,p.y});
        pad.tri=tin.tri;
        stake::TrimPad(pad,3);
        True("HERE identifies a removed face",stake::OnTrimmedFace(pad,.2,3));
        True("HERE distinguishes retained and outside points",!stake::OnTrimmedFace(pad,1,.25) &&
            !stake::OnTrimmedFace(pad,4,4));
        stake::TrimPad(pad,0);
        True("clearing trim clears the HERE warning",!stake::OnTrimmedFace(pad,.2,3));
    }
    for (double peak : {16., 4.}) {
        auto s = bank::Make(A(F({{20,80,10}, {50,80,peak}, {80,80,10}}), 15), 0, 20);
        bank::SmoothGrades(s, 30, 6);
        bake::Options o; o.width = 6; o.others = {{20,80}, {50,80}, {80,80}};
        const auto r = bake::Bake(s, o);
        Props(peak > 10 ? "smoothed crest" : "smoothed sag", s, r, 6);
        True("no pairs dropped near centre stakes", r.nearOthers == 0);
        if (r.ok) {
            const auto tin = bake::PadTin(r.pts);
            for (double x : {44., 47., 50., 53., 56.}) {
                double want = 0, got = 0;
                bool found = false;
                for (const auto& tri : tin.tri) {
                    const auto& a = r.pts[tri[0]];
                    const auto& b = r.pts[tri[1]];
                    const auto& c = r.pts[tri[2]];
                    const double det = (b.x-a.x)*(c.z-a.z) - (c.x-a.x)*(b.z-a.z);
                    const double u = ((x-a.x)*(c.z-a.z) - (80-a.z)*(c.x-a.x)) / det;
                    const double v = ((80-a.z)*(b.x-a.x) - (x-a.x)*(b.z-a.z)) / det;
                    if (u >= 0 && v >= 0 && u+v <= 1) { got = a.y + u*(b.y-a.y) + v*(c.y-a.y); found = true; break; }
                }
                True("profile is covered", found && bank::Height(s, x, 80, &want));
                Near("native centreline follows vertical curve", got, want, 0.02);
            }
        }
    }
    {
        bank::Surface s;
        s.el = {
            {.s0=0, .len=2, .ay=10, .bx=2, .by=11, .tx=1},
            {.s0=2, .len=2, .ax=2, .ay=11, .bx=2, .bz=2, .by=10, .tz=1}
        };
        s.total = s.roadEnd = 4;
        bank::SmoothGrades(s, 30, 6);
        bank::Edge left, right;
        double x, z, y = 0, tx, tz;
        True("smoothed grade break has two straight legs", s.el.size() == 2 && !s.el[0].arc && !s.el[1].arc && !s.grades.empty());
        True("mitre can be sampled", bank::At(s, 2, &x, &z, &y, &tx, &tz) && bake::EdgePair(s, 2, .5, &left, &right));
        Near("mitre stays centered on the smoothed grade", (left.y+right.y)*.5, y);
    }
    {
        const auto alignment = A(F({{0,0,0},{20,0,0},{40,0,0}}), 8);
        const auto road = bank::Make(alignment, nullptr, 0, 1, nullptr, {4, 12});
        const auto baked = bake::Bake(road, {});
        True("variable-width road bakes", baked.ok);
        if (baked.ok) {
            Near("first baked pair width", std::fabs(baked.pts[0].z - baked.pts[1].z), 4);
            Near("last baked pair width", std::fabs(baked.pts.back().z - baked.pts[baked.pts.size() - 2].z), 12);
            True("variable-width bake verifies", bake::Verify(road, baked.pts, bake::PadTin(baked.pts), 6).ok);
        }
    }
    {   // the 90 degree bend of bank_test, 6 % bank, 20 m runoff all on the tangent, 6 m road
        const auto al = A(F({{0, 0, 10}, {20, 0, 10}, {20, 20, 12}}), 10);
        const bank::Surface s = bank::Make(al, 6, 20);
        bake::Options o; o.width = 6;
        const bake::Result r = bake::Bake(s, o);
        Props("90 bend", s, r, 6);
        True("90 bend: starts at the road's start", !r.st.empty() && std::fabs(r.st.front()) < 1e-9);
        True("90 bend: ends at the road's end", !r.st.empty() && std::fabs(r.st.back() - s.total) < 1e-9);
        bool pc = false, pt = false;
        for (double x : r.st) { pc |= std::fabs(x - s.cv[0].sPC) < 1e-9; pt |= std::fabs(x - s.cv[0].sPT) < 1e-9; }
        True("90 bend: a pair at the PC and at the PT", pc && pt);
        // full bank at the PC: outside (right) edge up 18 cm, inside down 18 cm
        for (size_t i = 0; i < r.st.size(); i++)
            if (std::fabs(r.st[i] - s.cv[0].sPC) < 1e-9) {
                Near("90 bend: PC left (inside) edge 10.00 - 0.18", r.pts[2 * i].y, 9.82, 1e-9);
                Near("90 bend: PC right (outside) edge 10.00 + 0.18", r.pts[2 * i + 1].y, 10.18, 1e-9);
            }
    }
    {   // reverse curves, auto bank at 20 km/h, auto runoff, 2/3 on the tangent, a rising road, 8 m wide
        const auto al = A(F({{0, 0, 10}, {60, 0, 11}, {60, 50, 12}, {120, 50, 12.5}}), 15);
        const bank::Surface s = bank::Make(al, [](const align::Bend& b) { return bank::AutoPct(20, b.R, 8); }, 20, 0.67,
                                           [](const bank::Curve& c) { return bank::AutoRunoff(8, c.e, 20); });
        Near("S: auto bank of R 15 at 20 km/h", s.cv[0].e, 0.08, 1e-12);
        bake::Options o; o.width = 8;
        Props("S curves", s, bake::Bake(s, o), 8);
    }
    {   // a long road: grade breaks on the straights (sticks in line, heights changing) and one gentle curve
        const auto al = A(F({{0, 0, 10}, {40, 0, 12}, {80, 0, 11}, {140, 0, 11}, {200, 40, 13}, {260, 40, 13}}), 30);
        const bank::Surface s = bank::Make(al, [](const align::Bend& b) { return bank::AutoPct(30, b.R, 8); }, 20, 0.67);
        bake::Options o; o.width = 6;
        const bake::Result r = bake::Bake(s, o);
        Props("long road", s, r, 6);
        bool at40 = false, at80 = false; int between = 0;
        for (double x : r.st) { at40 |= std::fabs(x - 40) < 1e-6; at80 |= std::fabs(x - 80) < 1e-6; if (x > 0.5 && x < 39.5) between++; }
        True("long road: pairs at the grade breaks (40 m, 80 m)", at40 && at80);
        True("long road: none on the plain tangent between them", between == 0);
    }
    {   // the cap: a winding road of tight curves needs more than 256 sticks
        stake::Feature f; f.name = "Black road"; f.area = 4;
        for (int i = 0; i < 40; i++) { stake::P p{i * 20.0, (i % 2) * 20.0, 10}; p.n = i + 1; p.id = i + 2; f.pts.push_back(p); }
        const auto al = A(f, 8);
        const bank::Surface s = bank::Make(al, 8, 20, 0.67);
        bake::Options o; o.width = 6;
        const bake::Result r = bake::Bake(s, o);
        True("cap: refused", !r.ok);
        True("cap: says how many it needed", r.needed > 256 && r.why.find(std::to_string(r.needed)) != std::string::npos);
        printf("     cap: %s\n", r.why.c_str());
    }
    {   // another colour's stick on an edge: that pair is left out (the game would refuse the stick)
        const auto al = A(F({{0, 0, 10}, {20, 0, 10}, {20, 20, 12}}), 10);
        const bank::Surface s = bank::Make(al, 6, 20);
        bake::Options o; o.width = 6;
        const bake::Result a = bake::Bake(s, o);
        o.others.push_back({a.pts[2].x + 0.1, a.pts[2].z});    // beside the second pair's left stick
        const bake::Result b = bake::Bake(s, o);
        True("others: one pair dropped", b.ok && b.nearOthers == 1 && b.pts.size() == a.pts.size() - 2);
        bake::Options n; n.width = 0.9;
        True("width under 1 m refused (the 0.5 m gap)", !bake::Bake(s, n).ok);
    }
    {   // a hairpin whose legs run 12 m apart, 8 m wide: 4 m between the legs. A grade break on the way back puts a
        // pair inside the circles of the outward leg's long triangles, so Delaunay reaches across: Verify must catch it
        // (the mod then refuses the bake)
        const auto al = A(F({{0, 0, 10}, {60, 0, 10}, {60, 12, 10}, {30, 12, 10.5}, {0, 12, 10}}), 6);
        const bank::Surface s = bank::Make(al, 4, 10);
        bake::Options o; o.width = 8;
        const bake::Result r = bake::Bake(s, o);
        True("hairpin: baked", r.ok);
        const bake::Tin tin = bake::PadTin(r.pts);
        const bake::Check c = bake::Verify(s, r.pts, tin, 8);
        printf("     hairpin: %zu triangles, %d across, %d wide, %d high: %s\n", tin.tri.size(), c.across, c.wide, c.high, c.why.c_str());
        True("hairpin: Verify refuses it: triangles across the legs", !c.ok && c.across > 0);
        // R 3 on a 6 m road: the inside edge folds over itself; refused before any stick
        const auto t = A(F({{0, 0, 10}, {60, 0, 10}, {60, 7, 10}, {0, 7, 10}}), 3);
        bake::Options o6; o6.width = 6;
        const bake::Result q = bake::Bake(bank::Make(t, 4, 10), o6);
        True("tight: R 3 on a 6 m road refused", !q.ok && q.why.find("too tight") != std::string::npos);
    }
    {   // PadTin on its own: a square with a point inside: 4 triangles, one loop; a thin sliver on the hull is peeled
        std::vector<bake::Pt> p = {{0, 0, 0, 0}, {10, 0, 0, 1}, {10, 10, 0, 2}, {0, 10, 0, 3}, {5, 5, 1, 4}};
        const bake::Tin t = bake::PadTin(p);
        True("tin: square + middle = 4 triangles, one loop", t.tri.size() == 4 && t.oneLoop);
        // a point just inside the middle of an edge: the hull triangle under it has 2.3 degree base angles -> peeled
        std::vector<bake::Pt> q = {{0, 0, 0, 0}, {10, 0, 0, 1}, {10, 10, 0, 2}, {0, 10, 0, 3}, {5, 0.2, 0, 4}};
        const bake::Tin u = bake::PadTin(q);
        printf("     tin: %zu triangles, %d peeled\n", u.tri.size(), u.peeled);
        True("tin: the hull sliver is peeled", u.peeled >= 1 && u.oneLoop);
    }
    {   // pad order: the game sorts the sticks by (x, z) before its Delaunay, so PadTin must not depend on the list order.
        // Triangles compared as sets of the sticks' labels (Pt::pair here), smallest first, winding kept.
        using Set = std::set<std::array<int, 3>>;
        auto labels = [](const std::vector<bake::Pt>& p, const bake::Tin& t) {
            Set s;
            for (auto& a : t.tri) {
                std::array<int, 3> l{p[a[0]].pair, p[a[1]].pair, p[a[2]].pair};
                int m = 0; for (int i = 1; i < 3; i++) if (l[i] < l[m]) m = i;
                s.insert({l[m], l[(m + 1) % 3], l[(m + 2) % 3]});
            }
            return s;
        };
        auto allOrders = [&](const std::vector<bake::Pt>& p, Set* want, int* filled) {
            const bake::Tin t0 = bake::PadTin(p);
            *want = labels(p, t0); *filled = t0.filled;
            std::vector<int> o(p.size()); for (size_t i = 0; i < o.size(); i++) o[i] = int(i);
            bool same = true;
            do {
                std::vector<bake::Pt> q; for (int k : o) q.push_back(p[k]);
                const bake::Tin t = bake::PadTin(q);
                same = same && labels(q, t) == *want && t.oneLoop == t0.oneLoop && t.filled == t0.filled;
            } while (std::next_permutation(o.begin(), o.end()));
            return same;
        };
        Set want; int filled = 0;
        // a rectangle with uneven corners: a cyclic quad, the diagonal is the sorted order's (0,6)-(20,0)
        std::vector<bake::Pt> rect = {{0, 0, 1, 1}, {20, 0, 3, 2}, {20, 6, 1.5, 3}, {0, 6, 4, 4}};
        True("pad order: tin rectangle, all 24 orders give the same triangles", allOrders(rect, &want, &filled));
        True("pad order: tin rectangle, diagonal (0,6)-(20,0)", want == Set{{1, 2, 4}, {2, 3, 4}});
        // a thin strip 3 km from the origin: the super-triangle leaves a hull gap, the fill closes it (filled > 0)
        std::vector<bake::Pt> strip = {{3017.0088, 2000.0048, 0, 1}, {3033.9661, 2000.0554, 0, 2}, {3019.6694, 2000.0249, 0, 3}, {3191.5779, 2000.3937, 0, 4}};
        True("pad order: strip at 3 km, all 24 orders give the same triangles, fill and loop", allOrders(strip, &want, &filled));
        printf("     strip at 3 km: %zu triangles, %d filled\n", want.size(), filled);
        True("pad order: strip at 3 km forces the hull gap fill", filled > 0 && !want.empty());
        // a short strip near the origin forces it too
        std::vector<bake::Pt> s2 = {{26.3, 1, 0, 1}, {40.2, 0.3, 0, 2}, {14.4, 1.6, 0, 3}, {29.2, 0.6, 0, 4}};
        True("pad order: strip near 0, all 24 orders give the same triangles", allOrders(s2, &want, &filled));
        True("pad order: strip near 0 forces the hull gap fill", filled > 0);
        // a duplicate (within 1e-6) at a hull corner: the stick first in (x, z) order is the corner, wherever it is listed
        std::vector<bake::Pt> d = {{0, 0.0000001, 7, 5}, {10, 0, 0, 2}, {10, 10, 0, 3}, {0, 10, 0, 4}, {0, 0, 1, 1}};
        const bake::Tin td = bake::PadTin(d);
        bool usesLo = false, usesHi = false;
        for (auto& a : td.tri) for (int k : a) { usesLo |= d[k].pair == 1; usesHi |= d[k].pair == 5; }
        True("pad order: dup corner listed first loses to the sorted-first stick", usesLo && !usesHi && td.oneLoop);
    }
    printf(g_fail ? "%d FAILED\n" : "all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
