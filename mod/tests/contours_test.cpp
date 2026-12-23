// contours_test.cpp - contour::Trace on shapes with known contours. Prints PASS / FAIL, non-zero exit on failure.
#include "../src/contours.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) g_fail++;
}
static std::vector<float> Make(int w, int h, double x0, double z0, double cell, const std::function<double(double, double)>& f) {
    std::vector<float> y(size_t(w) * h);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) y[size_t(j) * w + i] = float(f(x0 + i * cell, z0 + j * cell));
    return y;
}
static double Len(const contour::Seg& s) { return std::hypot(double(s.x1) - s.x0, double(s.z1) - s.z0); }
static std::map<double, double> LengthByLevel(const std::vector<contour::Seg>& s) {
    std::map<double, double> m;
    for (auto& q : s) m[std::round(q.level * 1000.0) / 1000.0] += Len(q);
    return m;
}
// every end point is shared by an even number of segment ends (two, or more where a level passes through a sample
// and sub-millimetre pieces meet), except ends on the border: open lines must end there
static bool Joined(const std::vector<contour::Seg>& s, double x0, double z0, double x1, double z1) {
    std::map<std::pair<long long, long long>, int> ends[64];
    std::map<float, int> level;
    for (auto& q : s) {
        if (!level.count(q.level)) { const int n = int(level.size()); if (n >= 64) return false; level[q.level] = n; }
        auto& e = ends[level[q.level]];
        e[{std::llround(q.x0 * 1000.0), std::llround(q.z0 * 1000.0)}]++;
        e[{std::llround(q.x1 * 1000.0), std::llround(q.z1 * 1000.0)}]++;
    }
    for (auto& e : ends) for (auto& [p, n] : e) {
        const double x = p.first / 1000.0, z = p.second / 1000.0;
        const bool border = std::fabs(x - x0) < 0.01 || std::fabs(x - x1) < 0.01 || std::fabs(z - z0) < 0.01 || std::fabs(z - z1) < 0.01;
        if (n % 2 != 0 && !border) return false;
    }
    return true;
}

static void Plane() {                                     // y = 10 + 0.3 x + 0.4 z: parallel lines 2 m apart at 1 m
    const int w = 41, h = 31; const double x0 = -7, z0 = 3, cell = 0.5;
    auto f = [](double x, double z) { return 10 + 0.3 * x + 0.4 * z; };
    const auto y = Make(w, h, x0, z0, cell, f);
    const auto s = contour::Trace(y.data(), w, h, x0, z0, cell, 1.0);
    bool on = !s.empty(), whole = true, index = true;
    for (auto& q : s) {
        on = on && std::fabs(f(q.x0, q.z0) - q.level) < 1e-3 && std::fabs(f(q.x1, q.z1) - q.level) < 1e-3;
        whole = whole && std::fabs(q.level - std::round(q.level)) < 1e-6;
        index = index && q.index == (std::llround(q.level) % 5 == 0);
    }
    Check(on, "plane: every point lies on its level");
    Check(whole, "plane: levels are multiples of the interval");
    Check(index, "plane: every 5th level is an index contour");
    Check(Joined(s, x0, z0, x0 + (w - 1) * cell, z0 + (h - 1) * cell), "plane: lines are unbroken, ending at the border");
    // levels in range: min 10 - 2.1 + 1.2 = 9.1, max 10 + 3.9 + 7.2 = 21.1 -> 10 .. 21
    std::set<long long> levels; for (auto& q : s) levels.insert(std::llround(q.level));
    Check(levels.size() == 12 && *levels.begin() == 10 && *levels.rbegin() == 21, "plane: every level across the grid, no more");
    // each contour's length is the line's length inside the rectangle
    bool lengths = true;
    for (auto& [lv, len] : LengthByLevel(s)) {
        const double x1 = x0 + (w - 1) * cell, z1 = z0 + (h - 1) * cell;
        double a = (lv - 10 - 0.4 * z1) / 0.3, b = (lv - 10 - 0.4 * z0) / 0.3;        // x where the line meets z1, z0
        a = std::max(a, x0); b = std::min(b, x1);
        const double expect = b > a ? (b - a) * std::hypot(1.0, 0.3 / 0.4) : 0;
        lengths = lengths && std::fabs(len - expect) < 0.02;
    }
    Check(lengths, "plane: contour lengths match the straight lines");
}

static void Cone() {                                      // y = 20 - distance from (3.2, -1.7): circles of radius 20 - level
    const int w = 101, h = 101; const double cell = 0.25, x0 = -9.3, z0 = -14.2, mx = 3.2, mz = -1.7;
    auto f = [&](double x, double z) { return 20 - std::hypot(x - mx, z - mz); };
    const auto y = Make(w, h, x0, z0, cell, f);
    const auto s = contour::Trace(y.data(), w, h, x0, z0, cell, 2.0);
    bool radius = !s.empty();
    for (auto& q : s) {
        radius = radius && std::fabs(std::hypot(q.x0 - mx, q.z0 - mz) - (20 - q.level)) < 0.02;
        radius = radius && std::fabs(std::hypot(q.x1 - mx, q.z1 - mz) - (20 - q.level)) < 0.02;
    }
    Check(radius, "cone: points lie on circles of the right radius");
    bool round = true;
    const auto len = LengthByLevel(s);
    for (double lv : {10.0, 12.0, 14.0, 16.0, 18.0}) {     // radius 10, 8, 6, 4, 2: all inside the grid
        const auto it = len.find(lv);
        const double r = 20 - lv, expect = 2 * 3.14159265358979 * r;
        round = round && it != len.end() && std::fabs(it->second - expect) < expect * 0.01;
    }
    Check(round, "cone: whole circles (length 2 pi r)");
    Check(Joined(s, x0, z0, x0 + (w - 1) * cell, z0 + (h - 1) * cell), "cone: circles are closed");
}

static void Holes() {                                     // a slope with a block of NaN, and one lone NaN
    const int w = 21, h = 21; const float nan = std::numeric_limits<float>::quiet_NaN();
    auto y = Make(w, h, 0, 0, 1, [](double x, double) { return 0.5 * x + 0.25; });
    for (int j = 5; j <= 9; j++) for (int i = 6; i <= 10; i++) y[size_t(j) * w + i] = nan;
    y[size_t(15) * w + 15] = nan;
    y[size_t(16) * w + 3] = std::numeric_limits<float>::infinity();
    const auto s = contour::Trace(y.data(), w, h, 0, 0, 1, 1.0);
    bool clear = !s.empty(), finite = true;
    for (auto& q : s) {
        const double x = (q.x0 + q.x1) * 0.5, z = (q.z0 + q.z1) * 0.5;
        if (x > 5 && x < 11 && z > 4 && z < 10) clear = false;
        if (x > 14 && x < 16 && z > 14 && z < 16) clear = false;
        if (x > 2 && x < 4 && z > 15 && z < 17) clear = false;
        finite = finite && std::isfinite(q.x0) && std::isfinite(q.z0) && std::isfinite(q.x1) && std::isfinite(q.z1);
    }
    Check(clear, "holes: no segment in a cell touching a NaN / infinite sample");
    Check(finite, "holes: every coordinate is finite");
    std::vector<float> all(size_t(w) * h, nan);
    Check(contour::Trace(all.data(), w, h, 0, 0, 1, 1.0).empty(), "holes: an all-NaN grid gives nothing");
}

static void Flat() {
    for (float v : {10.0f, 10.3f, -2.0f, 0.0f}) {
        std::vector<float> y(100, v);
        char t[64]; snprintf(t, sizeof t, "flat at %g: no segments", v);
        Check(contour::Trace(y.data(), 10, 10, 0, 0, 1, 1.0).empty(), t);
    }
}

static void OnVertex() {                                  // levels falling exactly on sample columns
    const int w = 11, h = 6;
    const auto y = Make(w, h, 0, 0, 1, [](double x, double) { return x; });
    const auto s = contour::Trace(y.data(), w, h, 0, 0, 1, 1.0);
    const auto len = LengthByLevel(s);
    bool once = !s.empty();
    for (int lv = 1; lv <= 10; lv++) {
        const auto it = len.find(double(lv));
        once = once && it != len.end() && std::fabs(it->second - 5) < 1e-3;
    }
    for (auto& q : s) once = once && std::fabs(q.x0 - q.level) < 1e-3 && std::fabs(q.x1 - q.level) < 1e-3;
    Check(once && !len.count(0.0), "on a vertex: each level drawn once, straight along its column");
    // a single peak exactly on a level: nothing but (at most) a speck
    std::vector<float> peak(25, 0.0f); peak[12] = 1.0f;
    double total = 0; for (auto& q : contour::Trace(peak.data(), 5, 5, 0, 0, 1, 1.0)) if (q.level > 0.5f) total += Len(q);
    Check(total < 0.01, "on a vertex: a peak that only touches a level is not ringed");
}

static void Saddle() {
    // a=(0,0) b=(1,0) c=(1,1) d=(0,1); saddle value (ac - bd) / (a + c - b - d)
    auto run = [](float a, float b, float c, float d, double iv) {
        const float y[4] = {a, b, d, c};
        return contour::Trace(y, 2, 2, 0, 0, 1, iv);
    };
    // does a segment cut off the corner (x, z), i.e. join its two edges?
    auto cuts = [](const std::vector<contour::Seg>& s, double level, double x, double z) {
        for (auto& q : s) {
            if (std::fabs(q.level - level) > 1e-4) continue;
            const bool one = std::fabs(q.x0 - x) < 1e-4 && std::fabs(q.z1 - z) < 1e-4;
            const bool two = std::fabs(q.x1 - x) < 1e-4 && std::fabs(q.z0 - z) < 1e-4;
            if (one || two) return true;
        }
        return false;
    };
    // a, c high (4), b, d low (0): saddle value 2. Below it the highs join (b, d cut off), above it they part.
    const auto s = run(4, 0, 4, 0, 1.0);
    Check(cuts(s, 1, 1, 0) && cuts(s, 1, 0, 1), "saddle: under the saddle value the high corners join");
    Check(cuts(s, 3, 0, 0) && cuts(s, 3, 1, 1), "saddle: over the saddle value the low corners join");
    const auto r = run(0, 4, 0, 4, 1.0);                   // the other diagonal
    Check(cuts(r, 1, 0, 0) && cuts(r, 1, 1, 1), "saddle (other diagonal): under, the high corners join");
    Check(cuts(r, 3, 1, 0) && cuts(r, 3, 0, 1), "saddle (other diagonal): over, the low corners join");
    // lopsided: corner average 3, saddle value (9*3 - 0) / 12 = 2.25: at 2.5 the highs must part
    const auto u = run(9, 0, 3, 0, 2.5);
    Check(cuts(u, 2.5, 0, 0) && cuts(u, 2.5, 1, 1), "saddle: decided by the bilinear surface, not the average");
    // contours of different levels in a saddle cell never cross
    auto crosses = [](const contour::Seg& p, const contour::Seg& q) {
        auto side = [](double ax, double az, double bx, double bz, double x, double z) { return (bx - ax) * (z - az) - (bz - az) * (x - ax); };
        const double d1 = side(p.x0, p.z0, p.x1, p.z1, q.x0, q.z0), d2 = side(p.x0, p.z0, p.x1, p.z1, q.x1, q.z1);
        const double d3 = side(q.x0, q.z0, q.x1, q.z1, p.x0, p.z0), d4 = side(q.x0, q.z0, q.x1, q.z1, p.x1, p.z1);
        return d1 * d2 < -1e-12 && d3 * d4 < -1e-12;
    };
    bool clean = true;
    for (const auto& g : {run(9, 0, 3, 0, 0.25), run(4, 1, 7, 2, 0.25), run(0, 5, 2, 8, 0.25), run(10, 9, 10, 0, 0.5)})
        for (size_t i = 0; i < g.size(); i++) for (size_t j = i + 1; j < g.size(); j++)
            if (g[i].level != g[j].level && crosses(g[i], g[j])) clean = false;
    Check(clean, "saddle: contours of different levels do not cross");
}

static void Guards() {
    const float y[4] = {0, 1, 2, 3};
    Check(contour::Trace(nullptr, 2, 2, 0, 0, 1, 1).empty() && contour::Trace(y, 1, 4, 0, 0, 1, 1).empty() &&
          contour::Trace(y, 2, 2, 0, 0, 0, 1).empty() && contour::Trace(y, 2, 2, 0, 0, 1, 0).empty() &&
          contour::Trace(y, 2, 2, 0, 0, 1, -1).empty(), "guards: bad arguments give nothing");
    bool none = true; for (auto& q : contour::Trace(y, 2, 2, 0, 0, 1, 0.5, 0)) none = none && !q.index;
    Check(none, "guards: indexEvery 0 marks no index contours");
}

static void GroundDisplay() {
    std::vector<float> y(9*9, 30.f);
    auto ground = [&] { return contour::GroundTrace(y.data(), 9, 9, 0, 0, .5, .5); };
    auto raw = [&] { return contour::Trace(y.data(), 9, 9, 0, 0, .5, .5); };
    y[39] = y[40] = y[41] = 29.997f;
    const auto original = y;
    Check(!raw().empty() && ground().empty() && y == original, "ground: hide isolated millimetre tracks only on display");
    y[51] = 29.98f;
    Check(!ground().empty() && ground().size() == raw().size(), "ground: retain full outline beside a diagonal cut");
    y[51] = 30.001f;
    Check(ground().size() == raw().size(), "ground: keep the crossing on a shallow slope");
    y[51] = std::numeric_limits<float>::quiet_NaN();
    Check(!ground().empty() && ground().size() == raw().size(), "ground: holes are not evidence of a flat rim");
    y[51] = 30;
    y[38] = y[37] = y[36] = 29.999f;
    Check(ground().size() == raw().size(), "ground: preserve dips that leave the sampled area");
    y.assign(81, -10.f);
    y[20] = -10.002f;
    y[60] = -10.1f;
    const auto visible = ground();
    Check(!visible.empty() && visible.size() < raw().size() && visible.front().x0 > 2,
          "ground: remove only the shallow component below sea level");
}

int main() {
    Plane(); Cone(); Holes(); Flat(); OnVertex(); Saddle(); Guards(); GroundDisplay();
    printf("%s (%d failed)\n", g_fail ? "FAILED" : "all passed", g_fail);
    return g_fail ? 1 : 0;
}
