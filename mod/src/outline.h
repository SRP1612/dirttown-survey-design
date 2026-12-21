// outline.h - an S&D pad inside its drawn outline (#57). The game's pad wraps the convex hull of its sticks, so a
// row drawn as a notch (a pad beside a road) fills in. An S&D pad with a drawn outline keeps its points in the order
// drawn as a simple polygon, concave allowed, and triangulates inside it: ear clipping, then Lawson flips to the
// constrained Delaunay triangulation (every diagonal locally Delaunay; the outline's own edges are never flipped,
// since each is in one triangle only). A crossing outline is refused (Simple), and the caller keeps the hull.
// Triangles come out counter-clockwise in (x, z) with indices into the input. Pure maths; tests/outline_test.cpp.
#pragma once
#include <array>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

namespace outline {

using Tri = std::array<int, 3>;

inline double Cross(double ax, double az, double bx, double bz, double cx, double cz) {
    return (bx - ax) * (cz - az) - (bz - az) * (cx - ax);
}
// twice the signed area (counter-clockwise in x, z positive)
inline double Area2(const std::vector<double>& X, const std::vector<double>& Z) {
    double a = 0;
    for (size_t i = 0, n = X.size(); i < n; ++i) { const size_t j = (i + 1) % n; a += X[i] * Z[j] - X[j] * Z[i]; }
    return a;
}

// a closed polygon whose edges meet only at shared corners, with some area
inline bool Simple(const std::vector<double>& X, const std::vector<double>& Z) {
    const size_t n = X.size();
    if (n < 3 || Z.size() != n || std::fabs(Area2(X, Z)) < 1e-9) return false;
    auto orient = [&](size_t a, size_t b, size_t c) {
        const double v = Cross(X[a], Z[a], X[b], Z[b], X[c], Z[c]);
        return v > 1e-12 ? 1 : v < -1e-12 ? -1 : 0;
    };
    auto on = [&](size_t a, size_t b, size_t p) {      // p on segment ab (collinear already)
        return std::min(X[a], X[b]) - 1e-12 <= X[p] && X[p] <= std::max(X[a], X[b]) + 1e-12 &&
               std::min(Z[a], Z[b]) - 1e-12 <= Z[p] && Z[p] <= std::max(Z[a], Z[b]) + 1e-12;
    };
    for (size_t i = 0; i < n; ++i) {
        const size_t a = i, b = (i + 1) % n;
        for (size_t j = i + 1; j < n; ++j) {
            const size_t c = j, d = (j + 1) % n;
            const bool adjacent = b == c || d == a;
            if (adjacent) {                              // neighbours share a corner: only folding back on it is a crossing
                const size_t shared = b == c ? b : a, p = b == c ? a : b, q = b == c ? d : c;
                if (orient(p, shared, q) == 0 && (on(shared, p, q) || on(shared, q, p))) return false;
                continue;
            }
            const int o1 = orient(a, b, c), o2 = orient(a, b, d), o3 = orient(c, d, a), o4 = orient(c, d, b);
            if (o1 != o2 && o3 != o4) return false;
            if ((o1 == 0 && on(a, b, c)) || (o2 == 0 && on(a, b, d)) || (o3 == 0 && on(c, d, a)) || (o4 == 0 && on(c, d, b)))
                return false;
        }
    }
    return true;
}

// the triangles inside a simple polygon (empty: not simple, or no triangulation found)
inline std::vector<Tri> Triangulate(const std::vector<double>& X, const std::vector<double>& Z) {
    std::vector<Tri> tri;
    if (!Simple(X, Z)) return tri;
    const size_t n = X.size();
    std::vector<int> v(n);
    const bool ccw = Area2(X, Z) > 0;
    for (size_t i = 0; i < n; ++i) v[i] = int(ccw ? i : n - 1 - i);
    auto inside = [&](int a, int b, int c, int p) {      // p in triangle abc (ccw), edges included
        return Cross(X[a], Z[a], X[b], Z[b], X[p], Z[p]) >= -1e-12 && Cross(X[b], Z[b], X[c], Z[c], X[p], Z[p]) >= -1e-12 &&
               Cross(X[c], Z[c], X[a], Z[a], X[p], Z[p]) >= -1e-12;
    };
    // ear clipping on the counter-clockwise ring
    while (v.size() > 3) {
        bool clipped = false;
        for (size_t k = 0; k < v.size() && !clipped; ++k) {
            const int a = v[(k + v.size() - 1) % v.size()], b = v[k], c = v[(k + 1) % v.size()];
            if (Cross(X[a], Z[a], X[b], Z[b], X[c], Z[c]) <= 1e-12) continue;   // reflex or straight: not an ear
            bool empty = true;
            for (int p : v) if (p != a && p != b && p != c && inside(a, b, c, p)) { empty = false; break; }
            if (!empty) continue;
            tri.push_back({a, b, c});
            v.erase(v.begin() + std::ptrdiff_t(k));
            clipped = true;
        }
        if (!clipped) return {};
    }
    if (Cross(X[v[0]], Z[v[0]], X[v[1]], Z[v[1]], X[v[2]], Z[v[2]]) <= 1e-12) return {};
    tri.push_back({v[0], v[1], v[2]});
    // Lawson flips: a diagonal whose far corner is inside the other triangle's circumcircle is swapped, while the
    // four corners make a convex quad. Each flip shrinks the largest angle sum: it ends.
    auto incircle = [&](int a, int b, int c, int d) {    // d inside the circle through ccw a, b, c
        const double adx = X[a] - X[d], adz = Z[a] - Z[d], bdx = X[b] - X[d], bdz = Z[b] - Z[d], cdx = X[c] - X[d], cdz = Z[c] - Z[d];
        const double det = (adx * adx + adz * adz) * (bdx * cdz - cdx * bdz) - (bdx * bdx + bdz * bdz) * (adx * cdz - cdx * adz) +
                           (cdx * cdx + cdz * cdz) * (adx * bdz - bdx * adz);
        return det > 1e-9;
    };
    for (int pass = 0; pass < 64 * int(n) + 64; ++pass) {
        std::map<std::pair<int, int>, std::pair<int, int>> edge;   // (lo, hi) -> triangle, its edge index
        bool flipped = false;
        for (int t = 0; t < int(tri.size()) && !flipped; ++t)
            for (int e = 0; e < 3 && !flipped; ++e) {
                const int a = tri[t][e], b = tri[t][(e + 1) % 3];
                const auto key = std::minmax(a, b);
                const auto it = edge.find(key);
                if (it == edge.end()) { edge[key] = {t, e}; continue; }
                const auto [u, f] = it->second;
                const int c = tri[t][(e + 2) % 3], d = tri[u][(f + 2) % 3];
                // t = (a, b, c), u = (b, a, d), both ccw: flip ab to cd when d is in abc's circle and acbd... is convex
                if (!incircle(a, b, c, d)) continue;
                if (Cross(X[c], Z[c], X[a], Z[a], X[d], Z[d]) <= 1e-12 || Cross(X[d], Z[d], X[b], Z[b], X[c], Z[c]) <= 1e-12) continue;
                tri[t] = {c, a, d};
                tri[u] = {d, b, c};
                flipped = true;
            }
        if (!flipped) break;
    }
    return tri;
}

}  // namespace outline
