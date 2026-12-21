// outline_test.cpp - #57: an S&D pad inside its drawn outline (src/outline.h, stake::ShapePad with drawnOutline):
// simple outlines triangulate inside themselves (concave notches stay open, every point on the edge, the faces
// cover exactly the outline's area, Delaunay where the outline allows), crossing ones are refused and the pad falls
// back to the convex hull. The Valley P10 pad as saved is the playtest case.
#include <array>
#include "../src/stakeout.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-62s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static void XZ(const std::vector<std::array<double, 2>>& p, std::vector<double>* X, std::vector<double>* Z) {
    X->clear(); Z->clear();
    for (auto& q : p) { X->push_back(q[0]); Z->push_back(q[1]); }
}
static double Covered(const std::vector<double>& X, const std::vector<double>& Z, const std::vector<outline::Tri>& t) {
    double a = 0;
    for (auto& f : t) a += outline::Cross(X[f[0]], Z[f[0]], X[f[1]], Z[f[1]], X[f[2]], Z[f[2]]);
    return a;
}
static bool AllCcw(const std::vector<double>& X, const std::vector<double>& Z, const std::vector<outline::Tri>& t) {
    for (auto& f : t) if (outline::Cross(X[f[0]], Z[f[0]], X[f[1]], Z[f[1]], X[f[2]], Z[f[2]]) <= 0) return false;
    return true;
}
static stake::Feature Pad(std::initializer_list<std::array<double, 3>> pts, bool drawn) {
    stake::Feature f; f.name = "P10"; f.area = 10; f.pad = true; f.drawnOutline = drawn; int n = 0;
    for (auto q : pts) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = 104 + n; f.pts.push_back(p); }
    stake::ShapePad(f);
    return f;
}

int main() {
    std::vector<double> X, Z;
    {   // an L: six corners, one reflex. Four triangles cover exactly its area, none across the notch
        XZ({{0, 0}, {20, 0}, {20, 10}, {10, 10}, {10, 20}, {0, 20}}, &X, &Z);
        True("L: simple", outline::Simple(X, Z));
        auto t = outline::Triangulate(X, Z);
        True("L: n - 2 triangles, all counter-clockwise", t.size() == 4 && AllCcw(X, Z, t));
        Near("L: the faces cover the outline", Covered(X, Z, t), outline::Area2(X, Z));
        double y = 0;
        stake::Feature f; f.pad = true; f.drawnOutline = true;
        for (size_t i = 0; i < X.size(); ++i) f.pts.push_back({X[i], Z[i], 5.0});
        stake::ShapePad(f);
        True("L pad: every point on the outline, in drawn order", f.ring == 6 && f.pts[3].x == 10 && f.pts[3].z == 10 && !f.outlineCrossed);
        True("L pad: inside the L is on the pad", stake::PadTop(f, 5, 15, &y) && stake::PadTop(f, 15, 5, &y));
        True("L pad: the notch is not", !stake::PadTop(f, 15, 15, &y));
        f.drawnOutline = false; stake::ShapePad(f);
        True("L as a hull: the notch fills in", stake::PadTop(f, 15, 15, &y));
    }
    {   // clockwise drawing works the same
        XZ({{0, 20}, {10, 20}, {10, 10}, {20, 10}, {20, 0}, {0, 0}}, &X, &Z);
        auto t = outline::Triangulate(X, Z);
        True("clockwise L: triangulated, counter-clockwise faces", t.size() == 4 && AllCcw(X, Z, t));
        Near("clockwise L: covers its area", Covered(X, Z, t), -outline::Area2(X, Z));
    }
    {   // a bow tie crosses itself: refused, and the pad uses the hull and says so
        XZ({{0, 0}, {10, 10}, {10, 0}, {0, 10}}, &X, &Z);
        True("bow tie: not simple", !outline::Simple(X, Z) && outline::Triangulate(X, Z).empty());
        auto f = Pad({{0, 0, 1}, {10, 10, 1}, {10, 0, 1}, {0, 10, 1}}, true);
        True("bow tie pad: the hull, flagged", f.outlineCrossed && f.ring == 4 && f.tri.size() == 2);
        True("a straight line: not simple", !outline::Simple({0, 1, 2}, {0, 0, 0}));
        True("folding back on itself: not simple", !outline::Simple({0, 10, 5, 0}, {0, 0, 0, 10}));
    }
    {   // a fan that ear clipping makes thin is flipped to Delaunay: a regular-ish hexagon has no sliver
        XZ({{10, 0}, {5, 8.66}, {-5, 8.66}, {-10, 0}, {-5, -8.66}, {5, -8.66}}, &X, &Z);
        auto t = outline::Triangulate(X, Z);
        double minAngle = 180;
        for (auto& f : t) for (int k = 0; k < 3; ++k) {
            const int a = f[k], b = f[(k + 1) % 3], c = f[(k + 2) % 3];
            const double ux = X[b] - X[a], uz = Z[b] - Z[a], vx = X[c] - X[a], vz = Z[c] - Z[a];
            minAngle = std::min(minAngle, std::acos((ux * vx + uz * vz) / std::hypot(ux, uz) / std::hypot(vx, vz)) * 180 / 3.14159265358979);
        }
        True("hexagon: four faces, the smallest angle at least 29 degrees", t.size() == 4 && minAngle > 29);
    }
    // ---- the Valley P10 pad as saved (points 105-117 in drawn order): a row beside R01 makes a notch the hull fills
    const auto p10 = {std::array<double, 3>{84.054, 37.982, 9.444}, {81.977, 27.613, 9.444}, {76.663, 22.667, 9.444},
                      {68.254, 14.839, 9.444}, {64.508, 11.351, 8.963}, {78.259, -6.003, 9.444}, {93.454, -15.822, 9.444},
                      {110.186, -14.177, 9.444}, {119.018, -3.315, 9.444}, {118.024, 12.160, 9.444}, {96.076, 44.938, 9.444},
                      {85.245, 57.728, 7.675}, {84.469, 46.834, 9.444}};
    {
        auto hull = Pad(p10, false), drawn = Pad(p10, true);
        True("P10 hull: 16 triangles, points inside the outline", hull.tri.size() == 16 && hull.ring < 13);
        True("P10 drawn: simple, 11 triangles, all 13 points on the edge", !drawn.outlineCrossed && drawn.tri.size() == 11 && drawn.ring == 13);
        std::vector<double> PX, PZ;
        for (auto& q : drawn.pts) { PX.push_back(q.x); PZ.push_back(q.z); }
        Near("P10 drawn: the faces cover the outline", Covered(PX, PZ, drawn.tri), std::fabs(outline::Area2(PX, PZ)), 1e-6);
        // a spot in the hull's fill beyond the drawn edge (between the road-facing row and the hull chord)
        double y;
        const double mx = (drawn.pts[1].x + drawn.pts[2].x) / 2 - 3, mz = (drawn.pts[1].z + drawn.pts[2].z) / 2 + 3;
        True("P10: beside the road row is pad in the hull only", stake::PadTop(hull, mx, mz, &y) != stake::PadTop(drawn, mx, mz, &y));
        True("P10 drawn: the middle is on the pad", stake::PadTop(drawn, 100, 10, &y) && std::fabs(y - 9.444) < 1e-6);
        for (double m : {3.0, 15.2}) {          // a drawn outline is the shape already: never trimmed, nothing to report
            auto t = drawn; stake::TrimPad(t, m);
            True("P10 drawn: pad max edge leaves it alone and says nothing", !stake::Trimmed(t) && !stake::TrimKeepsAll(t) && t.padEdgeLimit == 0 && t.tri.size() == 11);
        }
        auto hull3 = hull; stake::TrimPad(hull3, 3);
        True("P10 hull: a limit under every face still reports it", stake::TrimKeepsAll(hull3) > 3);
    }
    {   // inside points (#57, 06:01 playtest): a square with a raised middle point, the outline as drawn
        XZ({{0, 0}, {10, 0}, {10, 10}, {0, 10}, {5, 5}}, &X, &Z);
        auto t = outline::TriangulateInside(X, Z, 4);
        True("square + middle: four counter-clockwise faces round the middle", t.size() == 4 && AllCcw(X, Z, t));
        Near("square + middle: the faces cover the outline", Covered(X, Z, t), 200);
        XZ({{0, 0}, {10, 0}, {10, 10}, {0, 10}, {3, 3}}, &X, &Z);
        t = outline::TriangulateInside(X, Z, 4);
        True("square + a point on the diagonal: four faces", t.size() == 4 && AllCcw(X, Z, t));
        Near("square + diagonal point: covers its area", Covered(X, Z, t), 200);
        XZ({{0, 0}, {10, 0}, {10, 10}, {0, 10}, {15, 5}}, &X, &Z);
        True("an inside point outside the outline: refused", outline::TriangulateInside(X, Z, 4).empty());
        XZ({{0, 0}, {10, 0}, {10, 10}, {0, 10}, {10, 5}}, &X, &Z);
        True("an inside point on the outline: refused", outline::TriangulateInside(X, Z, 4).empty());
        // the L keeps its notch with a point inside each arm, which lifts the middle of that arm
        auto inside = [](std::initializer_list<std::array<double, 3>> pts, size_t ring) {
            stake::Feature f; f.pad = true; f.drawnOutline = true;
            for (auto q : pts) f.pts.push_back({q[0], q[1], q[2]});
            f.ring = ring; stake::ShapePad(f);
            return f;
        };
        auto f = inside({{0, 0, 5}, {20, 0, 5}, {20, 10, 5}, {10, 10, 5}, {10, 20, 5}, {0, 20, 5}, {5, 15, 7}, {15, 5, 3}}, 6);
        double y = 0;
        True("L + two inside: outline of six, in drawn order, not flagged", f.ring == 6 && f.pts[6].x == 5 && !f.outlineCrossed && !f.strayInside);
        True("L + two inside: the notch stays open", !stake::PadTop(f, 15, 15, &y));
        Near("L + two inside: the raised point is the top there", stake::PadTop(f, 5, 15, &y) ? y : -1, 7);
        Near("L + two inside: the lowered one too", stake::PadTop(f, 15, 5, &y) ? y : -1, 3);
        std::vector<double> LX, LZ;
        for (size_t i = 0; i < 6; ++i) { LX.push_back(f.pts[i].x); LZ.push_back(f.pts[i].z); }
        std::vector<double> AX = LX, AZ = LZ; AX.push_back(5); AZ.push_back(15); AX.push_back(15); AZ.push_back(5);
        Near("L + two inside: covers the L", Covered(AX, AZ, f.tri), outline::Area2(LX, LZ));
        auto stray = inside({{0, 0, 5}, {20, 0, 5}, {20, 10, 5}, {10, 10, 5}, {10, 20, 5}, {0, 20, 5}, {15, 15, 7}}, 6);
        True("an inside point dragged into the notch: the hull, flagged as stray (not crossed)", stray.strayInside && !stray.outlineCrossed && stake::PadTop(stray, 15, 15, &y));
        stake::TrimPad(stray, 3);
        True("the hull fallback is trimmed as a hull", stray.padEdgeLimit == 3);
    }
    printf(g_fail ? "\n%d FAILED\n" : "\nall passed\n", g_fail);
    return g_fail ? 1 : 0;
}
