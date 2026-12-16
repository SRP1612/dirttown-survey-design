// delaunay.h - the mod's one Delaunay triangulation, as the game does it for a pad. stake::ShapePad (a pad's top, the
// mod's map and volumes) and bake::PadTin (the offline check of a baked road) both call tin::Delaunay.
//
// Bowyer-Watson in a super-triangle 10000 x the box (as the game: its far corners keep the hull's thin edges out, so a
// near-collinear hull leaves a sliver of the hull uncovered; bake::PadTin's gap fill, the game's own, closes those), the
// triangles touching it dropped. The in-circle test is the determinant about the new point, and the hole grows only
// across edges from the triangle that holds the point, so it is always one piece (the old circumcentre-and-radius
// test of ShapePad could make overlapping triangles on cyclic quads and on repeated corners).
// The points go in sorted by (x, then z), as the game's BuildAreaGeometry copies a pad's sticks before its Delaunay
// (research/stick_functions.md §2 step 1, §3), so the input order never changes the result: not a cyclic quad's
// diagonal (every rectangle pad) and not which of two near points survives. The sort compares the values as given
// (bake::PadTin passes the floats the game holds); it is stable, so exact ties keep the input order (the game's
// introsort is not stable: which of two identical sticks it keeps is unknown, and only matters for their heights).
// A point within 1e-6 m of one earlier in that order is skipped (the game's rule): it is in no triangle. A triangle
// under 1e-9 in area (twice) is dropped. Triangles come out counter-clockwise in (x, z); their order in the list is not
// specified. Indices refer to the input arrays. Pure maths; tested by tests/shapepad_test.cpp and tests/bake_test.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <map>
#include <set>

namespace tin {

inline std::vector<std::array<int, 3>> Delaunay(const std::vector<double>& X0, const std::vector<double>& Z0) {
    const size_t n = X0.size();
    std::vector<std::array<int, 3>> out;
    if (n < 3 || Z0.size() != n) return out;
    double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
    for (size_t i = 0; i < n; i++) { x0 = std::min(x0, X0[i]); x1 = std::max(x1, X0[i]); z0 = std::min(z0, Z0[i]); z1 = std::max(z1, Z0[i]); }
    const double cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, span = std::max({x1 - x0, z1 - z0, 1.0});
    std::vector<int> perm(n);                               // insertion order: by (x, then z), as the game sorts them
    for (size_t i = 0; i < n; i++) perm[i] = int(i);
    std::stable_sort(perm.begin(), perm.end(), [&](int a, int b) { return X0[a] != X0[b] ? X0[a] < X0[b] : Z0[a] < Z0[b]; });
    std::vector<double> X(n + 3), Z(n + 3);                 // sorted, in a frame round the middle (keeps the numbers small)
    for (size_t i = 0; i < n; i++) { X[i] = X0[perm[i]] - cx; Z[i] = Z0[perm[i]] - cz; }
    X[n] = -1e4 * span; Z[n] = -1e4 * span; X[n + 1] = 1e4 * span; Z[n + 1] = -1e4 * span; X[n + 2] = 0; Z[n + 2] = 1e4 * span;
    auto orient = [&](int a, int b, int c) { return (X[b] - X[a]) * (Z[c] - Z[a]) - (Z[b] - Z[a]) * (X[c] - X[a]); };
    auto inCircle = [&](const std::array<int, 3>& t, int d) {   // > 0: d inside the circle of counter-clockwise t
        const double ax = X[t[0]] - X[d], az = Z[t[0]] - Z[d], bx = X[t[1]] - X[d], bz = Z[t[1]] - Z[d], qx = X[t[2]] - X[d], qz = Z[t[2]] - Z[d];
        return (ax * ax + az * az) * (bx * qz - qx * bz) - (bx * bx + bz * bz) * (ax * qz - qx * az) + (qx * qx + qz * qz) * (ax * bz - bx * az);
    };
    std::vector<std::array<int, 3>> T = {{int(n), int(n + 1), int(n + 2)}};
    std::vector<bool> alive = {true};
    std::unordered_map<uint64_t, int> at;                   // a live triangle's directed edge (a -> b): the triangle
    auto key = [](int a, int b) { return (uint64_t(uint32_t(a)) << 32) | uint32_t(b); };
    for (int e = 0; e < 3; e++) at[key(T[0][e], T[0][(e + 1) % 3])] = 0;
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
            const auto t = T[cav[q]];
            for (int e = 0; e < 3; e++) {
                auto it = at.find(key(t[(e + 1) % 3], t[e]));   // the neighbour holds the edge the other way round
                if (it == at.end()) continue;
                const int k = it->second;
                if (!alive[k] || in[k]) continue;
                if (inCircle(T[k], d) > 0) { in[k] = true; cav.push_back(k); }
            }
        }
        std::vector<std::pair<int, int>> edges;
        for (int k : cav) for (int e = 0; e < 3; e++) edges.push_back({T[k][e], T[k][(e + 1) % 3]});
        for (int k : cav) { alive[k] = false; for (int e = 0; e < 3; e++) at.erase(key(T[k][e], T[k][(e + 1) % 3])); }
        for (auto& e : edges) {
            bool shared = false;
            for (auto& f : edges) if (f.first == e.second && f.second == e.first) { shared = true; break; }
            if (shared) continue;
            const int k = int(T.size());
            T.push_back({e.first, e.second, d}); alive.push_back(true);
            for (int s = 0; s < 3; s++) at[key(T[k][s], T[k][(s + 1) % 3])] = k;
        }
    }
    for (size_t k = 0; k < T.size(); k++) {
        const auto& t = T[k];
        if (!alive[k] || t[0] >= int(n) || t[1] >= int(n) || t[2] >= int(n)) continue;
        if (std::fabs(orient(t[0], t[1], t[2])) > 1e-9) out.push_back({perm[t[0]], perm[t[1]], perm[t[2]]});   // back to the caller's indices
    }
    return out;
}

struct PadResult { std::vector<std::array<int, 3>> tri; bool oneLoop = false; int filled = 0, peeled = 0; };

inline PadResult Postprocess(std::vector<std::array<int, 3>> triangles, const std::vector<double>& X, const std::vector<double>& Z) {
    PadResult t; t.tri = std::move(triangles);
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
            const double vax = X[a] - X[v], vaz = Z[a] - Z[v], abx = X[b] - X[a], abz = Z[b] - Z[a];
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
                const double ax = X[x] - X[o], az = Z[x] - Z[o], bx = X[y] - X[o], bz = Z[y] - Z[o];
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

}  // namespace tin
