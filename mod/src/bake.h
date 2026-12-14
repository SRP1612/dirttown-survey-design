// bake.h - a banked road (bank.h) baked into a pad colour's grade sticks, so the game itself (its ghost grid, cut /
// fill contours and grade hold, the save, players without the mod) has the bank. dev/research/superelevation_2026-12-13.md
// section 3 (b).
//
// Pairs of sticks at both edges, +-W/2 from the centreline, at the design height there (bank::Edges: the centreline's
// height plus the cross-slope times W/2), snapped to the game's 0.02 m steps. Stations:
//   - the road's ends and every grade break (each stick on a straight, each PC / PT): between them a plain tangent is
//     planar, so nothing else is needed there;
//   - on each curve (and its run-in / run-out when banked) every N m, N = min(W, sqrt(0.4 R), 5): the ghost outline's
//     chords sag at most 5 cm, and with N <= W no road triangle is ever thin enough for the game's 5 degree peel;
//     where the bank twists (the run-offs) N also shrinks so that a twisted quad's diagonal stays within 4 mm of the
//     design at a triangle's centroid (W x dq/ds x N / 9 <= 0.004; the 0.02 m height snap adds up to 1 cm; this rule
//     is the mod's own, not the research's);
//   - the critical stations (level, full bank in / out) too.
// Stations closer than the game's 0.5 m gap at either edge are dropped (a critical station wins over an evenly spaced
// one); a pair with a point within 0.5 m of another colour's stick is dropped and counted; more than 256 sticks is
// refused with the count it needed.
// Then the check the research asks for before writing: the game's own pad triangulation done offline (Delaunay over
// all the sticks as the game does it; the hull's concave gaps filled; 5 degree slivers peeled; the boundary must be one
// loop) and every triangle whose centroid is on the road must use two neighbouring pairs only (no triangle across
// another leg of the road), lie within the road's width, and agree with bank::Height at its centroid.
// Pure maths: no game calls. Tested by tests/bake_test.cpp.
#pragma once
#include "bank.h"
#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <string>

namespace bake {

struct Pt { double x = 0, z = 0, y = 0; int pair = 0; bool left = true; };
struct Options {
    double width = 6;             // road width W, m
    double gap = 0.5;             // the game's least distance between any two sticks
    double step = 0.02;           // the game's height step
    size_t cap = 256;             // sticks a colour holds
    double lo = 0, hi = -1;       // the stretch of road (stations; hi < 0: to the end)
    std::vector<std::array<double, 2>> others;   // (x, z) of every stick already planted, any colour
};
struct Result {
    bool ok = false; std::string why;
    std::vector<Pt> pts;          // left, right, left, right ... (pair = station index)
    std::vector<double> st;       // the stations baked
    size_t needed = 0;            // sticks needed (2 per station), whether or not over the cap
    int nearOthers = 0;           // pairs dropped: a point within the gap of another stick
};

inline double Snap(double y, double step) { return step > 0 ? std::round(y / step) * step : y; }

// the edges at station st; a corner of two straights (a bend too tight or sharp for a curve) gets a mitre
inline bool EdgePair(const bank::Surface& s, double st, double half, bank::Edge* L, bank::Edge* R) {
    if (!bank::Edges(s, st, half, L, R)) return false;
    for (size_t i = 0; i + 1 < s.el.size(); i++) {
        const bank::El &a = s.el[i], &b = s.el[i + 1];
        if (a.arc || b.arc || std::fabs(a.s0 + a.len - st) > 1e-6) continue;
        const double cr = a.tx * b.tz - a.tz * b.tx;
        if (std::fabs(cr) < 1e-3) break;                     // straight on
        double tx = a.tx + b.tx, tz = a.tz + b.tz, l = std::hypot(tx, tz);
        if (l < 1e-6) break;
        tx /= l; tz /= l;
        const double m = half / std::max(tx * a.tx + tz * a.tz, 1.0 / 3);   // mitre, at most 3 x
        const double q = bank::Cross(s, st), x = b.ax, z = b.az, y = b.ay;
        L->x = x - tz * m; L->z = z + tx * m; L->y = y + q * half;
        R->x = x + tz * m; R->z = z - tx * m; R->y = y - q * half;
        break;
    }
    return true;
}

// the stations to bake (sorted, critical first on a clash, edges at least `gap` apart)
inline std::vector<double> Stations(const bank::Surface& s, double W, double lo, double hi, double gap = 0.5) {
    struct C { double st; bool crit; };
    std::vector<C> c;
    auto add = [&](double st, bool crit) { if (st >= lo - 1e-9 && st <= hi + 1e-9) c.push_back({std::clamp(st, lo, hi), crit}); };
    add(lo, true); add(hi, true);
    for (auto& e : s.el) add(e.s0, true);
    for (auto& cv : s.cv) {
        add(cv.sPC, true); add(cv.sPT, true);
        if (cv.e > 0) { add(cv.sLevelIn, true); add(cv.sFullIn, true); add(cv.sFullOut, true); add(cv.sLevelOut, true); }
    }
    std::vector<double> crit;
    for (auto& x : c) crit.push_back(x.st);
    std::sort(crit.begin(), crit.end());
    for (auto& cv : s.cv) {                                   // each curve and its run-offs: evenly between critical stations
        const bool banked = cv.e > 0;
        const double a = std::max(lo, banked ? std::min(cv.sLevelIn, cv.sPC) : cv.sPC), b = std::min(hi, banked ? std::max(cv.sLevelOut, cv.sPT) : cv.sPT);
        if (!(b > a)) continue;
        const double base = std::min({W, std::sqrt(0.4 * std::max(cv.R, 0.1)), 5.0});
        std::vector<double> cut = {a};
        for (double x : crit) if (x > a + 1e-9 && x < b - 1e-9) cut.push_back(x);
        cut.push_back(b);
        for (size_t i = 0; i + 1 < cut.size(); i++) {
            const double v = cut[i + 1];
            for (double st = cut[i]; st < v - 1e-9;) {
                double rate = 0;                              // how fast the bank twists over the next stretch
                for (int k = 0; k <= 4; k++) {
                    const double u = std::min(v, st + base * k / 4.0);
                    rate = std::max(rate, std::fabs(bank::Cross(s, u + 0.05) - bank::Cross(s, u - 0.05)) / 0.1);
                }
                double n = base;
                if (rate > 1e-9) n = std::min(n, 0.036 / (W * rate));
                n = std::max(n, gap + 0.1);
                const int k = std::max(1, int(std::ceil((v - st) / n - 1e-9)));   // even steps up to v: no short last one
                st += (v - st) / k;
                if (st < v - 1e-9) add(st, false);
            }
        }
    }
    std::sort(c.begin(), c.end(), [](const C& x, const C& y) { return x.st != y.st ? x.st < y.st : x.crit > y.crit; });
    const double half = W * 0.5;
    auto apart = [&](double a, double b) {                     // both edges at least the gap apart
        bank::Edge la, ra, lb, rb;
        if (!EdgePair(s, a, half, &la, &ra) || !EdgePair(s, b, half, &lb, &rb)) return false;
        return std::hypot(la.x - lb.x, la.z - lb.z) >= gap + 0.02 && std::hypot(ra.x - rb.x, ra.z - rb.z) >= gap + 0.02;
    };
    std::vector<C> k;
    for (auto& x : c) {
        if (k.empty()) { k.push_back(x); continue; }
        if (apart(k.back().st, x.st)) { k.push_back(x); continue; }
        if (x.crit && !k.back().crit && (k.size() < 2 || apart(k[k.size() - 2].st, x.st))) k.back() = x;   // the critical one wins
    }
    if (k.size() >= 2 && k.back().st < hi - 1e-9) {          // the far end must stay: drop what crowds it
        while (k.size() >= 2 && !apart(k.back().st, hi)) k.pop_back();
        k.push_back({hi, true});
    }
    std::vector<double> out;
    for (auto& x : k) out.push_back(x.st);
    return out;
}

inline Result Bake(const bank::Surface& s, const Options& o) {
    Result r;
    const double W = o.width;
    if (!(W >= 2 * o.gap + 0.1) || !std::isfinite(W)) { r.why = "road width too small for the game's 0.5 m stick gap"; return r; }
    if (s.el.empty()) { r.why = "no road"; return r; }
    const double lo = std::max(0.0, o.lo), hi = o.hi < 0 ? s.total : std::min(o.hi, s.total);
    if (!(hi > lo)) { r.why = "no road"; return r; }
    for (auto& cv : s.cv)                                     // the inside edge would fold over itself
        if (cv.R < W * 0.5 + 1 && cv.sPT > lo && cv.sPC < hi) {
            char w[128]; snprintf(w, sizeof w, "a curve of R %.1f is too tight for a %g m road (R %g or more)", cv.R, W, W * 0.5 + 1);
            r.why = w; return r;
        }
    const auto st = Stations(s, W, lo, hi, o.gap);
    const double half = W * 0.5;
    for (double x : st) {
        bank::Edge L, R;
        if (!EdgePair(s, x, half, &L, &R)) continue;
        bool close = false;
        for (auto& q : o.others)
            if (std::hypot(q[0] - L.x, q[1] - L.z) < o.gap + 0.01 || std::hypot(q[0] - R.x, q[1] - R.z) < o.gap + 0.01) { close = true; break; }
        if (close) { r.nearOthers++; continue; }
        const int pi = int(r.st.size());
        r.st.push_back(x);
        r.pts.push_back({L.x, L.z, Snap(L.y, o.step), pi, true});
        r.pts.push_back({R.x, R.z, Snap(R.y, o.step), pi, false});
    }
    r.needed = r.pts.size();
    if (r.needed > o.cap) {
        char w[96]; snprintf(w, sizeof w, "needs %zu sticks, a colour holds %zu", r.needed, o.cap);
        r.why = w; return r;
    }
    if (r.st.size() < 2) { r.why = "too short to bake"; return r; }
    r.ok = true;
    return r;
}

// ------------------------------------------------------------------ the game's pad triangulation, offline
struct Tin { std::vector<std::array<int, 3>> tri; bool oneLoop = false; int filled = 0, peeled = 0; };

// Delaunay of the points (x, z) as the game does it (Bowyer-Watson in a super-triangle 10000 x the box, triangles
// touching it dropped). Not stake::ShapePad: the bake's pairs make cyclic quads (rectangles on straights, isosceles
// trapezoids on arcs), where ShapePad's circumcentre-and-radius test can make overlapping triangles. Here the
// in-circle test is the determinant about the new point, and the hole grows only across edges from the triangle
// that holds the point, so it is always one piece.
inline std::vector<std::array<int, 3>> Delaunay(const std::vector<double>& X0, const std::vector<double>& Z0) {
    const size_t n = X0.size();
    std::vector<std::array<int, 3>> out;
    if (n < 3) return out;
    double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
    for (size_t i = 0; i < n; i++) { x0 = std::min(x0, X0[i]); x1 = std::max(x1, X0[i]); z0 = std::min(z0, Z0[i]); z1 = std::max(z1, Z0[i]); }
    const double cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, span = std::max({x1 - x0, z1 - z0, 1.0});
    std::vector<double> X(n + 3), Z(n + 3);
    for (size_t i = 0; i < n; i++) { X[i] = X0[i] - cx; Z[i] = Z0[i] - cz; }
    X[n] = -1e4 * span; Z[n] = -1e4 * span; X[n + 1] = 1e4 * span; Z[n + 1] = -1e4 * span; X[n + 2] = 0; Z[n + 2] = 1e4 * span;
    auto orient = [&](int a, int b, int c) { return (X[b] - X[a]) * (Z[c] - Z[a]) - (Z[b] - Z[a]) * (X[c] - X[a]); };
    auto inCircle = [&](const std::array<int, 3>& t, int d) {   // > 0: d inside the circle of counter-clockwise t
        const double ax = X[t[0]] - X[d], az = Z[t[0]] - Z[d], bx = X[t[1]] - X[d], bz = Z[t[1]] - Z[d], qx = X[t[2]] - X[d], qz = Z[t[2]] - Z[d];
        return (ax * ax + az * az) * (bx * qz - qx * bz) - (bx * bx + bz * bz) * (ax * qz - qx * az) + (qx * qx + qz * qz) * (ax * bz - bx * az);
    };
    std::vector<std::array<int, 3>> T = {{int(n), int(n + 1), int(n + 2)}};
    std::vector<bool> alive = {true};
    for (size_t i = 0; i < n; i++) {
        const int d = int(i);
        bool dup = false;                                     // the game skips a point within 1e-6 of another
        for (size_t j = 0; j < i && !dup; j++) dup = std::fabs(X[j] - X[d]) < 1e-6 && std::fabs(Z[j] - Z[d]) < 1e-6;
        if (dup) continue;
        int start = -1; double bestMin = -1e300;              // the triangle holding d (the least-outside one)
        for (size_t k = 0; k < T.size(); k++) {
            if (!alive[k]) continue;
            const auto& t = T[k];
            const double m = std::min({orient(t[0], t[1], d), orient(t[1], t[2], d), orient(t[2], t[0], d)});
            if (m > bestMin) { bestMin = m; start = int(k); }
        }
        if (start < 0) continue;
        std::vector<int> cav = {start}; std::vector<bool> in(T.size(), false); in[start] = true;
        for (size_t q = 0; q < cav.size(); q++) {             // grow across edges into triangles whose circle holds d
            const auto& t = T[cav[q]];
            for (int e = 0; e < 3; e++) {
                const int a = t[e], b = t[(e + 1) % 3];
                for (size_t k = 0; k < T.size(); k++) {
                    if (!alive[k] || in[k]) continue;
                    const auto& u = T[k];
                    bool shares = false;
                    for (int f = 0; f < 3; f++) if (u[f] == b && u[(f + 1) % 3] == a) shares = true;
                    if (shares && inCircle(u, d) > 0) { in[k] = true; cav.push_back(int(k)); }
                }
            }
        }
        std::vector<std::pair<int, int>> edges;
        for (int k : cav) for (int e = 0; e < 3; e++) edges.push_back({T[k][e], T[k][(e + 1) % 3]});
        for (int k : cav) alive[k] = false;
        for (auto& e : edges) {
            bool shared = false;
            for (auto& f : edges) if (f.first == e.second && f.second == e.first) { shared = true; break; }
            if (!shared) { T.push_back({e.first, e.second, d}); alive.push_back(true); }
        }
    }
    for (size_t k = 0; k < T.size(); k++) {
        const auto& t = T[k];
        if (!alive[k] || t[0] >= int(n) || t[1] >= int(n) || t[2] >= int(n)) continue;
        if (std::fabs(orient(t[0], t[1], t[2])) > 1e-9) out.push_back(t);
    }
    return out;
}

inline Tin PadTin(const std::vector<Pt>& p) {
    Tin t;
    // as the game holds them: floats
    std::vector<double> X, Z;
    for (auto& q : p) { X.push_back(double(float(q.x))); Z.push_back(double(float(q.z))); }
    t.tri = Delaunay(X, Z);
    if (t.tri.empty()) return t;
    using E = std::pair<int, int>;
    auto boundary = [&](std::vector<E>* out) {               // directed edges no other triangle shares
        std::map<E, int> cnt;
        for (auto& a : t.tri) for (int k = 0; k < 3; k++) cnt[{a[k], a[(k + 1) % 3]}]++;
        out->clear();
        for (auto& kv : cnt) if (!cnt.count({kv.first.second, kv.first.first})) out->push_back(kv.first);
    };
    std::vector<E> bd;
    // hull gap fill: wherever the boundary turns in (v -> a -> b turning right), add (v, b, a)
    for (int guard = 0; guard < 4096; guard++) {
        boundary(&bd);
        std::map<int, int> next;
        for (auto& e : bd) next[e.first] = e.second;
        bool any = false;
        for (auto& e : bd) {
            const int v = e.first, a = e.second;
            auto it = next.find(a); if (it == next.end()) continue;
            const int b = it->second; if (b == v) continue;
            const double vax = p[a].x - p[v].x, vaz = p[a].z - p[v].z, abx = p[b].x - p[a].x, abz = p[b].z - p[a].z;
            const double cr = vax * abz - vaz * abx;
            if (cr < -1e-6 * std::hypot(vax, vaz) * std::hypot(abx, abz)) { t.tri.push_back({v, b, a}); t.filled++; any = true; break; }
        }
        if (!any) break;
    }
    // sliver peeling: a triangle with exactly one boundary edge, its third corner not on the boundary, both base angles
    // under 5 degrees; the flattest first, again and again
    const double kTan5 = 0.0874887;
    for (int guard = 0; guard < 4096; guard++) {
        boundary(&bd);
        std::set<E> be(bd.begin(), bd.end()); std::set<int> bv;
        for (auto& e : bd) { bv.insert(e.first); bv.insert(e.second); }
        int best = -1; double flat = 1e300;
        for (size_t i = 0; i < t.tri.size(); i++) {
            const auto& a = t.tri[i]; int nb = 0, k0 = -1;
            for (int k = 0; k < 3; k++) if (be.count({a[k], a[(k + 1) % 3]})) { nb++; k0 = k; }
            if (nb != 1) continue;
            const int u = a[k0], v = a[(k0 + 1) % 3], w = a[(k0 + 2) % 3];
            if (bv.count(w)) continue;
            auto tanAt = [&](int o, int x, int y) {          // tan of the angle at o between o->x and o->y
                const double ax = p[x].x - p[o].x, az = p[x].z - p[o].z, bx = p[y].x - p[o].x, bz = p[y].z - p[o].z;
                const double d = ax * bx + az * bz; if (d <= 0) return 1e300;
                return std::fabs(ax * bz - az * bx) / d;
            };
            const double t1 = tanAt(u, v, w), t2 = tanAt(v, u, w);
            if (t1 < kTan5 && t2 < kTan5 && std::max(t1, t2) < flat) { flat = std::max(t1, t2); best = int(i); }
        }
        if (best < 0) break;
        t.tri.erase(t.tri.begin() + best); t.peeled++;
    }
    // the boundary must be one closed loop (else the game clears the pad)
    boundary(&bd);
    std::map<int, int> next; bool ok = !bd.empty();
    for (auto& e : bd) { if (next.count(e.first)) ok = false; next[e.first] = e.second; }
    if (ok) {
        int at = bd.front().first; size_t n = 0;
        do { auto it = next.find(at); if (it == next.end()) { ok = false; break; } at = it->second; n++; } while (at != bd.front().first && n <= bd.size());
        ok = ok && n == bd.size();
    }
    t.oneLoop = ok;
    return t;
}

struct Check {
    bool ok = false; std::string why;
    int onRoad = 0, offRoad = 0;  // triangles with their centroid on / off the road
    int across = 0;               // on the road but not from two neighbouring pairs (a triangle reaching another leg)
    int wide = 0;                 // on the road with a corner farther than W/2 from the centreline
    int high = 0;                 // on the road, off bank::Height at the centroid by more than tol
    double worst = 0;             // the largest height difference at a road triangle's centroid, m
};
inline Check Verify(const bank::Surface& s, const std::vector<Pt>& p, const Tin& t, double W, double tol = 0.02, double lo = 0, double hi = -1) {
    Check c;
    if (hi < 0) hi = s.total;
    const double half = W * 0.5;
    for (auto& a : t.tri) {
        const double cx = (p[a[0]].x + p[a[1]].x + p[a[2]].x) / 3, cz = (p[a[0]].z + p[a[1]].z + p[a[2]].z) / 3;
        const double cy = (p[a[0]].y + p[a[1]].y + p[a[2]].y) / 3;   // a plane's height at the centroid
        bank::Where w;
        if (!bank::Locate(s, cx, cz, &w) || w.d > half - 1e-3 || w.s < lo - 1e-6 || w.s > hi + 1e-6) { c.offRoad++; continue; }
        c.onRoad++;
        const int pmin = std::min({p[a[0]].pair, p[a[1]].pair, p[a[2]].pair}), pmax = std::max({p[a[0]].pair, p[a[1]].pair, p[a[2]].pair});
        if (pmax - pmin > 1) c.across++;
        for (int k = 0; k < 3; k++) {
            bank::Where v;
            if (!bank::Locate(s, p[a[k]].x, p[a[k]].z, &v) || v.d > half + 0.01) { c.wide++; break; }
        }
        double h = 0;
        if (!bank::Height(s, cx, cz, &h)) { c.high++; continue; }
        c.worst = std::max(c.worst, std::fabs(h - cy));
        if (std::fabs(h - cy) > tol) c.high++;
    }
    char w[160] = "";
    if (!t.oneLoop) snprintf(w, sizeof w, "the pad's outline would not be one loop (the game would clear it)");
    else if (c.across) snprintf(w, sizeof w, "%d triangle(s) would reach across to another part of the road (legs too close)", c.across);
    else if (c.wide) snprintf(w, sizeof w, "%d triangle(s) wider than the road", c.wide);
    else if (c.high) snprintf(w, sizeof w, "%d triangle(s) off the design by more than %.0f cm (worst %.1f cm)", c.high, tol * 100, c.worst * 100);
    else if (!c.onRoad) snprintf(w, sizeof w, "no triangle on the road");
    c.why = w;
    c.ok = !w[0];
    return c;
}

}  // namespace bake
