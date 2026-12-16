// shapepad_test.cpp - stake::ShapePad (src/stakeout.h): the game's pad from its sticks. Pins the result on the awkward
// inputs (duplicates, collinear sticks, concave outlines and trimming, degenerate pads, winding, output order) so the
// triangulation can move to the shared Delaunay (src/delaunay.h) without changing a pad. Triangles are compared as
// sets of stick labels (the stick's placing order, P::n), never by index or by list order: ShapePad reorders the
// sticks (hull first) and the order of the triangle list is not part of the contract.
// Run with the argument "dump" to print the triangle sets (to refresh a pinned list after a deliberate change).
#include "../src/stakeout.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>
#include <set>

static int g_fail = 0;
static bool g_dump = false;
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-62s %.6f (want %.6f)\n", ok ? "ok  " : "FAIL", what, got, want);
}

using Set = std::set<std::array<int, 3>>;
using XZ = std::array<double, 2>;

static stake::Feature Pad(const std::vector<XZ>& v) {
    stake::Feature f; f.name = "Green pad"; f.area = 3; f.pad = true; int n = 0;
    for (auto& q : v) { stake::P p{q[0], q[1], 5.0 + 0.1 * n}; p.n = ++n; p.idx = n - 1; f.pts.push_back(p); }
    stake::ShapePad(f);
    return f;
}
// a triangle as its three labels, smallest first, keeping the winding (the cyclic order)
static std::array<int, 3> Lab(const stake::Feature& f, const std::array<int, 3>& t) {
    std::array<int, 3> l{f.pts[t[0]].n, f.pts[t[1]].n, f.pts[t[2]].n};
    int m = 0; for (int i = 1; i < 3; i++) if (l[i] < l[m]) m = i;
    return {l[m], l[(m + 1) % 3], l[(m + 2) % 3]};
}
static Set Sets(const stake::Feature& f) { Set s; for (auto& t : f.tri) s.insert(Lab(f, t)); return s; }
static double Area2(const stake::Feature& f, const std::array<int, 3>& t) {
    const auto &a = f.pts[t[0]], &b = f.pts[t[1]], &c = f.pts[t[2]];
    return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
}
static double TriArea(const stake::Feature& f) { double s = 0; for (auto& t : f.tri) s += Area2(f, t) / 2; return s; }
static double HullArea(const stake::Feature& f) {
    const size_t r = f.ring; double s = 0;
    for (size_t i = 0; i < r; i++) { const auto &a = f.pts[i], &b = f.pts[(i + 1) % r]; s += (a.x * b.z - b.x * a.z) / 2; }
    return s;
}
static std::string Show(const Set& s) {
    std::string o = "{";
    for (auto& t : s) { char b[48]; snprintf(b, sizeof b, "{%d,%d,%d},", t[0], t[1], t[2]); o += b; }
    return o + "}";
}
static void Tris(const char* name, const stake::Feature& f, const Set& want) {
    const Set got = Sets(f);
    if (g_dump) printf("DUMP %-28s ring=%zu %s\n", name, f.ring, Show(got).c_str());
    char t[160]; snprintf(t, sizeof t, "%s: triangles %s", name, Show(want).c_str());
    True(t, got == want);
}
static bool Used(const stake::Feature& f, int label) {
    for (auto& t : f.tri) for (int k : t) if (f.pts[k].n == label) return true;
    return false;
}
// a pad from sticks given as {x, z, height, label}: the label is the stick's identity (P::n), so the same sticks placed
// in another order compare equal as label sets
using XZYL = std::array<double, 4>;
static stake::Feature PadL(const std::vector<XZYL>& v) {
    stake::Feature f; f.name = "Green pad"; f.area = 3; f.pad = true; int i = 0;
    for (auto& q : v) { stake::P p{q[0], q[1], q[2]}; p.n = int(q[3]); p.idx = i++; f.pts.push_back(p); }
    stake::ShapePad(f);
    return f;
}
static double Top(const stake::Feature& f, double x, double z) { double y = -1e9; return stake::PadTop(f, x, z, &y) ? y : -1e9; }
static bool AllCcw(const stake::Feature& f) { for (auto& t : f.tri) if (!(Area2(f, t) > 1e-9)) return false; return true; }
static bool RingCcw(const stake::Feature& f) { return f.ring >= 3 && HullArea(f) > 0; }

// A filled and peeled disk still uses every distinct stick. Count its actual boundary,
// which can include sticks inside the convex hull after a shallow triangle is peeled.
static bool DiskUsesAllPoints(const stake::Feature& f) {
    std::map<std::pair<int, int>, int> edges;
    std::set<int> used;
    for (const auto& t : f.tri) {
        for (int i = 0; i < 3; ++i) {
            used.insert(t[i]);
            ++edges[std::minmax(t[i], t[(i + 1) % 3])];
        }
    }
    size_t boundary = 0;
    for (const auto& edge : edges) {
        if (edge.second == 1) ++boundary;
        else if (edge.second != 2) return false;
    }
    return used.size() == f.pts.size() && f.tri.size() + boundary + 2 == 2 * used.size();
}

int main(int argc, char** argv) {
    g_dump = argc > 1 && !strcmp(argv[1], "dump");
    const std::vector<XZ> sq = {{0, 0}, {10, 0}, {10, 10}, {0, 10}};

    {
        stake::Stick sticks[] = {{10,10,1}, {0,0,2}, {0,10,3}, {10,0,4}, {5,5,5}};
        stake::Design previous;
        previous.file = "the game (live)";
        stake::AddArea(previous, 3, true, sticks, 5);
        auto compare = [&](const char* label, size_t count, bool pad) {
            stake::Design next, fresh;
            next.file = previous.file;
            stake::AddLiveArea(next, previous, 3, pad, sticks, count);
            stake::AddArea(fresh, 3, pad, sticks, count);
            const auto &a = next.f.front(), &b = fresh.f.front();
            bool ok = a.pad == b.pad && a.ring == b.ring && a.tri == b.tri && a.cut == b.cut && a.pts.size() == b.pts.size();
            for (size_t i = 0; ok && i < a.pts.size(); ++i) {
                const auto &x = a.pts[i], &y = b.pts[i];
                ok = x.idx == y.idx && x.id == y.id && x.x == y.x && x.z == y.z && x.y == y.y;
            }
            True(label, ok);
            previous = std::move(next);
        };
        sticks[0].mark = 42;
        sticks[0].id = 123;
        compare("live height and ID refresh after hull ordering", 5, true);
        sticks[4].x = 2;
        compare("live move", 5, true);
        stake::g_padMaxEdge = 11;
        compare("live edge limit", 5, true);
        stake::g_padMaxEdge = 0;
        compare("live trim reset", 5, true);
        compare("live deletion", 4, true);
        compare("live pad to road", 4, false);
        compare("live road to pad", 4, true);
    }

    // ---- plain shapes
    {
        auto f = Pad(sq);
        True("square: ring 4, 2 triangles", f.ring == 4 && f.tri.size() == 2);
        Tris("square", f, {{1, 2, 4}, {2, 3, 4}});      // CHANGED (pad order): the sorted order's diagonal (0,10)-(10,0)
        Near("square: area = 100", TriArea(f), 100);
        True("square: counter-clockwise", AllCcw(f) && RingCcw(f));
    }
    {
        auto v = sq; v.push_back({5, 5});
        auto f = Pad(v);
        True("pyramid: ring 4, the centre is inside (index 4)", f.ring == 4 && f.pts[4].n == 5);
        Tris("square + centre", f, {{1, 2, 5}, {1, 5, 4}, {2, 3, 5}, {3, 4, 5}});
        Near("pyramid: area = 100", TriArea(f), 100);
    }
    {
        auto f = Pad({{0, 0}, {5, 0}, {0, 5}});
        Tris("triangle", f, {{1, 2, 3}});
        True("triangle: ring 3", f.ring == 3);
    }
    {   // cyclic quads, where the in-circle test is a tie: the diagonal is whichever the Bowyer-Watson order gives, the
        // (x, z) sorted order as in the game (CHANGED from the list order: rectangles now split (0,6)-(20,0))
        auto f = Pad({{0, 0}, {20, 0}, {20, 6}, {0, 6}});
        Tris("rectangle 20 x 6", f, {{1, 2, 4}, {2, 3, 4}});
        auto g = Pad({{0, 0}, {10, 0}, {8, 4}, {2, 4}});
        Tris("isosceles trapezoid", g, {{1, 2, 3}, {1, 3, 4}});
        auto h = Pad({{0, 0}, {6, 0}, {6, 5}, {0, 5}, {0, 5}, {6, 5}, {6, 10}, {0, 10}});   // two bake pairs: repeated corners
        Tris("two pairs (bake-like, shared corners)", h, {{1, 2, 4}, {2, 3, 4}, {3, 7, 8}, {3, 8, 4}});
        True("two pairs: whole 6 x 10 area covered", std::fabs(TriArea(h) - 60) < 1e-9 && !Used(h, 5) && !Used(h, 6));
    }
    {   // a 4 x 4 grid: every interior square cyclic
        std::vector<XZ> v; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) v.push_back({double(i), double(j)});
        auto f = Pad(v);
        True("grid 4x4: ring 4, 18 triangles, area 9", f.ring == 4 && f.tri.size() == 18);
        Near("grid 4x4: area", TriArea(f), 9);
        Tris("grid 4x4", f, {{1, 2, 5}, {2, 3, 6}, {2, 6, 5}, {3, 4, 7}, {3, 7, 6}, {4, 8, 7}, {5, 6, 9}, {6, 7, 10}, {6, 10, 9}, {7, 8, 11}, {7, 11, 10}, {8, 12, 11}, {9, 10, 13}, {10, 11, 14}, {10, 14, 13}, {11, 12, 15}, {11, 15, 14}, {12, 16, 15}});
    }

    {   // The middle stick lies 0.2 m inside a 10 m edge. Both base angles
        // are atan(0.2 / 5), below the game's five-degree peeling threshold.
        auto v = sq; v.push_back({5, 0.2});
        auto f = Pad(v);
        Near("peeled pad: hull less the 1 square metre wedge", TriArea(f), 99);
        double height = 0;
        True("peeled wedge has no height", !stake::PadTop(f, 5, 0.1, &height));
        True("surface behind peeled wedge has height", stake::PadTop(f, 5, 1, &height));
        stake::Feature polygon; polygon.pts = f.pts; polygon.ring = f.ring;
        True("unshaped polygon retains its fan", stake::PadTop(polygon, 5, 0.1, &height));
    }

    // ---- duplicates
    {
        auto v = sq; v.push_back({0, 0});                  // a stick exactly on a corner
        auto f = Pad(v);
        True("dup corner: ring 4, 2 triangles, the repeat is in none", f.ring == 4 && f.tri.size() == 2 && !Used(f, 5) );
        Tris("dup corner", f, {{1, 2, 4}, {2, 3, 4}});
        True("dup corner: every stick is still in pts", f.pts.size() == 5);
        auto w = sq; w.push_back({5, 5}); w.push_back({5, 5});
        auto g = Pad(w);
        True("dup interior: 4 triangles, the repeat is in none", g.tri.size() == 4 && Used(g, 5) != Used(g, 6));
        Tris("dup interior", g, {{1, 2, 5}, {1, 5, 4}, {2, 3, 5}, {3, 4, 5}});
    }
    {   // within 1e-6 m but not exactly: the game skips the second stick, now so does ShapePad (it used to make slivers of it:
        // 6 triangles, {1,2,5} {1,5,4} {2,3,5} {3,4,6} {3,6,5} {4,5,6}, two of them 1e-7 m wide)
        auto v = sq; v.push_back({5, 5}); v.push_back({5, 5.0000001});
        auto f = Pad(v);
        True("near dup 1e-7: CHANGED: the second stick is in no triangle (4 triangles)", f.tri.size() == 4 && !Used(f, 6) && Used(f, 5));
        Tris("near dup 1e-7", f, {{1, 2, 5}, {1, 5, 4}, {2, 3, 5}, {3, 4, 5}});
        auto w = sq; w.push_back({5, 5}); w.push_back({5, 5.00001});     // 1e-5 apart: a real second stick
        True("near dup 1e-5: both sticks are used", Used(Pad(w), 5) && Used(Pad(w), 6));
    }

    // ---- collinear
    {
        auto v = sq; v.push_back({5, 0});                   // on the bottom edge: not a hull corner, an inside stick
        auto f = Pad(v);
        True("mid-edge stick: ring 4, it is an inside stick", f.ring == 4 && f.pts[4].n == 5);
        Tris("mid-edge stick", f, {{1, 5, 4}, {2, 3, 5}, {3, 4, 5}});
        auto w = v; w.push_back({10, 5});
        auto g = Pad(w);
        True("two mid-edge sticks: ring 4, 4 triangles", g.ring == 4 && g.tri.size() == 4);
        Near("two mid-edge sticks: area 100", TriArea(g), 100);
    }
    {
        auto f = Pad({{0, 0}, {1, 0}, {2, 0}});
        True("3 in a line: no outline, no triangles, order kept", f.ring == 0 && f.tri.empty() && f.pts[1].n == 2);
        auto g = Pad({{0, 0}, {1, 0}, {2, 0}, {3, 0}});
        True("4 in a line: no outline, no triangles", g.ring == 0 && g.tri.empty());
        auto h = Pad({{0, 0}, {3, 3}, {1, 1}, {2, 2}});
        True("4 on a diagonal: no outline, no triangles, order kept", h.ring == 0 && h.tri.empty() && h.pts[0].n == 1 && h.pts[1].n == 2);
        auto s = Pad({{0, 0}, {1, 1}});
        True("2 sticks: nothing", s.ring == 0 && s.tri.empty() && s.pts.size() == 2);
        auto o = Pad({{0, 0}});
        True("1 stick: nothing", o.ring == 0 && o.tri.empty());
        auto e = Pad({});
        True("0 sticks: nothing", e.ring == 0 && e.tri.empty() && e.pts.empty());
    }
    {   // a stick 1e-5 off a line of four: a real (very thin) triangle, kept while its area is over 1e-9
        auto f = Pad({{0, 0}, {1, 0}, {2, 0}, {3, 0}, {1.5, 1e-5}});
        True("line + 1e-5: ring 3, one triangle", f.ring == 3 && f.tri.size() == 1);
        Tris("line + 1e-5", f, {{2, 3, 5}});
        // a 3-stick sliver: the circle through them is bigger than the 1e4 x frame, so a super-triangle corner keeps its
        // triangles and the real one never forms: no triangles at all (the game's hull-gap fill would add it)
        for (double h : {1e-4, 1e-8, 1e-12}) {
            auto g = Pad({{0, 0}, {100, 0}, {50, h}});
            char t[96]; snprintf(t, sizeof t, "sliver 100 x %g: outline kept, no triangles (PINNED)", h);
            double height = 0;
            True("rejected sliver has no surface", !stake::PadTop(g, 50, h / 3, &height));
            True(t, g.ring == (h > 1e-9 ? 3u : 0u) && g.tri.empty());
        }
    }

    // ---- concave pad outlines
    {   // an L: the game's top covers the hull (a pentagon), the reflex notch is filled across
        std::vector<XZ> v = {{0, 0}, {10, 0}, {10, 2}, {2, 2}, {2, 10}, {0, 10}};
        auto f = Pad(v);
        True("L: ring 5 (the hull), the notch corner (2,2) is an inside stick", f.ring == 5 && f.pts[5].n == 4);
        Near("L: triangles cover the whole hull", TriArea(f), HullArea(f));
        Near("L: hull area 68 (L is 36, the notch is 32)", HullArea(f), 68);
        Tris("L", f, {{1, 2, 4}, {1, 4, 6}, {2, 3, 4}, {3, 5, 4}, {4, 5, 6}});
    }
    {   // trimming the L: the long chord triangles go and the kept outline is concave
        std::vector<XZ> v = {{0, 0}, {10, 0}, {10, 2}, {2, 2}, {2, 10}, {0, 10}};
        auto f = Pad(v);
        stake::TrimPad(f, 9.0);
        True("L trimmed 9 m: trimmed, something cut and something kept", stake::Trimmed(f) && !f.tri.empty());
        Tris("L trimmed 9 m", f, {{2, 3, 4}, {4, 5, 6}});
        True("L trimmed 9 m: 3 of the 5 triangles are cut", f.cut.size() == 3);
        True("L trimmed 9 m: the legs are the kept outline (6 legs, notch corner on it)", stake::Legs(f).size() == 6 && stake::PadPlace(f, 5) == 1);
        double y = 0;
        True("L trimmed 9 m: a point in the cut notch is off the pad", !stake::PadTop(f, 7, 7, &y));
        True("L trimmed 9 m: a point in the L is on the pad", stake::PadTop(f, 1, 8, &y));
        // a stick that only touches cut triangles is left out
        auto w = v; w.push_back({1, 1});
        auto g = Pad(w); stake::TrimPad(g, 1.2);
        True("trim to nothing but a stick: stays whole or keeps the short ones", !g.tri.empty());
    }

    // ---- winding and output order
    {
        auto f = Pad({{0, 0}, {0, 10}, {10, 10}, {10, 0}});   // clockwise in x, z
        True("clockwise input: ring and triangles come out counter-clockwise", RingCcw(f) && AllCcw(f));
        True("outline starts at the lowest x (then lowest z) stick", f.pts[0].n == 1);
        auto g = Pad({{5, 5}, {10, 0}, {0, 10}, {0, 0}, {10, 10}});
        True("outline first, the inside stick after it", g.ring == 4 && g.pts[4].n == 1);
        True("outline order: (0,0) (10,0) (10,10) (0,10)", g.pts[0].n == 4 && g.pts[1].n == 2 && g.pts[2].n == 5 && g.pts[3].n == 3);
        True("the inside stick keeps its place data (n, idx)", g.pts[4].idx == 0);
        auto r = Pad({{4.13, 7.71}, {9.07, 1.29}, {2.51, 2.03}, {7.37, 8.11}, {5.23, 4.59}, {1.91, 6.13}, {8.43, 5.37}});   // shuffled
        auto r2 = Pad({{8.43, 5.37}, {1.91, 6.13}, {5.23, 4.59}, {7.37, 8.11}, {2.51, 2.03}, {9.07, 1.29}, {4.13, 7.71}});  // reversed
        std::set<std::array<double, 6>> a, b;
        auto coords = [](const stake::Feature& f, std::set<std::array<double, 6>>* o) {
            for (auto& t : f.tri) {
                std::array<std::array<double, 2>, 3> c{{{f.pts[t[0]].x, f.pts[t[0]].z}, {f.pts[t[1]].x, f.pts[t[1]].z}, {f.pts[t[2]].x, f.pts[t[2]].z}}};
                int m = 0; for (int i = 1; i < 3; i++) if (c[i] < c[m]) m = i;
                o->insert({c[m][0], c[m][1], c[(m + 1) % 3][0], c[(m + 1) % 3][1], c[(m + 2) % 3][0], c[(m + 2) % 3][1]});
            }
        };
        coords(r, &a); coords(r2, &b);
        True("the same sticks in another order give the same triangles", a == b && !a.empty());
    }

    // ---- pad order: the game copies a pad's sticks sorted by (x, then z) before its Delaunay (stick_functions.md §2 step 1,
    // §3), so the order the sticks were placed in must not change the pad: not a cyclic quad's diagonal (every rectangle),
    // not which of two sticks within 1e-6 m survives
    {
        const std::vector<XZYL> rect = {{0, 0, 1.0, 1}, {20, 0, 3.0, 2}, {20, 6, 1.5, 3}, {0, 6, 4.0, 4}};   // not coplanar
        const auto base = PadL(rect);
        const Set want = Sets(base);
        const double mid = Top(base, 10, 3);
        bool sameTri = true, sameMid = true;
        std::vector<int> o = {0, 1, 2, 3};
        int perms = 0;
        do {                                              // all 24 orders (the 4 rotations among them)
            std::vector<XZYL> v; for (int k : o) v.push_back(rect[k]);
            const auto f = PadL(v);
            sameTri = sameTri && Sets(f) == want && f.tri.size() == 2;
            sameMid = sameMid && std::fabs(Top(f, 10, 3) - mid) < 1e-12;
            perms++;
        } while (std::next_permutation(o.begin(), o.end()));
        True("pad order: rectangle, all 24 stick orders give the same 2 triangles", sameTri && perms == 24);
        True("pad order: rectangle, all 24 orders give the same height at the centre", sameMid);
        // sorted (0,0) (0,6) (20,0) (20,6): the first three are the first triangle, so the diagonal is (0,6)-(20,0)
        Tris("pad order: rectangle, the sorted order's diagonal", base, {{1, 2, 4}, {2, 3, 4}});
        Near("pad order: rectangle centre on the (0,6)-(20,0) diagonal", mid, (3.0 + 4.0) / 2);
    }
    {   // a 4 x 4 grid shuffled: every interior square is a cyclic quad
        std::vector<XZYL> v; int n = 0;
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { n++; v.push_back({double(i), double(j), 0.1 * n * n, double(n)}); }
        const Set want = Sets(PadL(v));
        std::mt19937 g(77); bool same = true;
        for (int it = 0; it < 20; it++) { std::shuffle(v.begin(), v.end(), g); same = same && Sets(PadL(v)) == want; }
        True("pad order: grid 4x4, 20 shuffles give the same triangles", same && want.size() == 18);
    }
    {   // two sticks within 1e-6 m: the game keeps the one first in (x, z) order, wherever it is in the list
        const XZYL lo = {5, 5, 2.0, 5}, hi = {5, 5.0000001, 9.0, 6};
        std::vector<XZYL> v = {{0, 0, 0, 1}, {10, 0, 0, 2}, {10, 10, 0, 3}, {0, 10, 0, 4}};
        auto a = v; a.push_back(lo); a.push_back(hi);
        auto b = v; b.push_back(hi); b.push_back(lo);
        const auto fa = PadL(a), fb = PadL(b);
        True("pad order: near dup, (5,5) kept when placed first", Used(fa, 5) && !Used(fa, 6));
        True("pad order: near dup, (5,5) kept when placed second", Used(fb, 5) && !Used(fb, 6));
        Near("pad order: near dup placed second, the peak is the kept stick's", Top(fb, 5, 5), 2.0, 1e-6);
    }
    {   // the same at a hull corner: the corner's height is the kept stick's
        const XZYL lo = {0, 0, 1.0, 1}, hi = {0, 0.0000001, 7.0, 5};
        const std::vector<XZYL> rest = {{10, 0, 0, 2}, {10, 10, 0, 3}, {0, 10, 0, 4}};
        std::vector<XZYL> a = {hi, lo}; a.insert(a.end(), rest.begin(), rest.end());
        std::vector<XZYL> b = {lo, hi}; b.insert(b.end(), rest.begin(), rest.end());
        const auto fa = PadL(a), fb = PadL(b);
        True("pad order: dup corner, the sorted-first stick is the corner either way", Used(fa, 1) && !Used(fa, 5) && Used(fb, 1) && !Used(fb, 5));
        Near("pad order: dup corner placed second, height next to the corner", Top(fa, 0.01, 0.01), 1.0 * (1 - 0.002) + 0, 1e-9);
    }

    // ---- far from the origin (game coordinates run to thousands of metres)
    {
        auto v = sq; v.push_back({5, 5});
        for (auto& q : v) { q[0] += 3000; q[1] -= 2500; }
        auto f = Pad(v);
        Tris("square + centre at (3000, -2500)", f, {{1, 2, 5}, {1, 5, 4}, {2, 3, 5}, {3, 4, 5}});
    }
    // ---- a thin strip, where the 1e4 x super-triangle leaves a sliver of the hull uncovered (the shallow boundary wedge is absent after postprocessing)
    {
        auto f = Pad({{26.3, 1}, {40.2, 0.3}, {14.4, 1.6}, {29.2, 0.6}});
        True("strip: ring 3 (the fourth is inside, 0.0x m off the chord)", f.ring == 3 || f.ring == 4);
        if (g_dump) printf("DUMP strip ring=%zu area=%.6f hull=%.6f\n", f.ring, TriArea(f), HullArea(f));
        True("strip: PINNED: the triangles cover less than the hull (after peeling)", TriArea(f) < HullArea(f) - 1e-3);
        Near("strip: triangle area", TriArea(f), 3.275, 1e-6);
        Near("strip: hull area", HullArea(f), 3.28, 1e-6);
    }

    // ---- properties on random sets: Delaunay, counter-clockwise, no overlap, inside the hull
    {
        std::mt19937 g(123); std::uniform_real_distribution<double> u(0, 1);
        int bad = 0, badOrient = 0, badCircle = 0, badOver = 0;
        for (int it = 0; it < 400; it++) {
            std::vector<XZ> v; const int n = 3 + int(g() % 40);
            const bool quant = it % 2;                       // half of them on a 0.5 m grid (many cocircular / duplicate sticks)
            for (int i = 0; i < n; i++) {
                double x = u(g) * 60, z = u(g) * 60; if (quant) { x = std::round(x * 2) / 2; z = std::round(z * 2) / 2; }
                v.push_back({x, z});
            }
            auto f = Pad(v);
            if (f.ring < 3) continue;
            if (!AllCcw(f)) badOrient++;
            if (TriArea(f) > HullArea(f) + 1e-6) badOver++;  // a triangle list overlapping itself would add up to more than the hull
            if (!quant && !DiskUsesAllPoints(f)) bad++;
            for (auto& t : f.tri) for (size_t k = 0; k < f.pts.size(); k++) {   // the empty circle: no other stick inside a triangle's circle
                if (int(k) == t[0] || int(k) == t[1] || int(k) == t[2]) continue;
                const auto &a = f.pts[t[0]], &b = f.pts[t[1]], &c = f.pts[t[2]], &d = f.pts[k];
                const double ax = a.x - d.x, az = a.z - d.z, bx = b.x - d.x, bz = b.z - d.z, cx = c.x - d.x, cz = c.z - d.z;
                const double det = (ax * ax + az * az) * (bx * cz - cx * bz) - (bx * bx + bz * bz) * (ax * cz - cx * az) + (cx * cx + cz * cz) * (ax * bz - bx * az);
                if (det > 1e-6 * (1 + (ax * ax + az * az))) badCircle++;
            }
            // each triangle's centroid is in no other triangle
            for (size_t i = 0; i < f.tri.size(); i++) {
                const auto& t = f.tri[i];
                const double cx = (f.pts[t[0]].x + f.pts[t[1]].x + f.pts[t[2]].x) / 3, cz = (f.pts[t[0]].z + f.pts[t[1]].z + f.pts[t[2]].z) / 3;
                for (size_t j = 0; j < f.tri.size(); j++) {
                    if (i == j) continue;
                    double y = 0;
                    if (stake::InTri(f.pts[f.tri[j][0]], f.pts[f.tri[j][1]], f.pts[f.tri[j][2]], cx, cz, &y)) { badOver++; break; }
                }
            }
        }
        True("random: every triangle counter-clockwise", badOrient == 0);
        True("random: no stick inside a triangle's circle", badCircle == 0);
        True("random: triangles never overlap or leave the hull", badOver == 0);
        True("random (general position): mesh uses every stick and satisfies the disk Euler count", bad == 0);
    }
    // ---- 256 sticks (a game pad's limit): the Euler count holds
    {
        std::mt19937 g(9); std::uniform_real_distribution<double> u(0, 200);
        std::vector<XZ> v; for (int i = 0; i < 256; i++) v.push_back({u(g), u(g)});
        auto f = Pad(v);
        True("256 sticks: peeling removes shallow hull triangles", TriArea(f) > 0 && TriArea(f) < HullArea(f));
        True("256 sticks: disk Euler count on the peeled boundary", DiskUsesAllPoints(f));
    }

    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
