// delaunay.h - the mod's one Delaunay triangulation, as the game does it for a pad. stake::ShapePad (a pad's top, the
// mod's map and volumes) and bake::PadTin (the offline check of a baked road) both call tin::Delaunay.
//
// Bowyer-Watson in a super-triangle 10000 x the box (as the game: its far corners keep the hull's thin edges out, so a
// near-collinear hull leaves a sliver of the hull uncovered; bake::PadTin's gap fill, the game's own, closes those), the
// triangles touching it dropped. The in-circle test is the determinant about the new point, and the hole grows only
// across edges from the triangle that holds the point, so it is always one piece (the old circumcentre-and-radius
// test of ShapePad could make overlapping triangles on cyclic quads and on repeated corners).
// A point within 1e-6 m of an earlier one is skipped (the game's rule): it is in no triangle. A triangle under 1e-9 in
// area (twice) is dropped. Triangles come out counter-clockwise in (x, z); their order in the list is not specified.
// Indices refer to the input arrays. Pure maths; tested by tests/shapepad_test.cpp and tests/bake_test.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace tin {

inline std::vector<std::array<int, 3>> Delaunay(const std::vector<double>& X0, const std::vector<double>& Z0) {
    const size_t n = X0.size();
    std::vector<std::array<int, 3>> out;
    if (n < 3 || Z0.size() != n) return out;
    double x0 = 1e300, z0 = 1e300, x1 = -1e300, z1 = -1e300;
    for (size_t i = 0; i < n; i++) { x0 = std::min(x0, X0[i]); x1 = std::max(x1, X0[i]); z0 = std::min(z0, Z0[i]); z1 = std::max(z1, Z0[i]); }
    const double cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, span = std::max({x1 - x0, z1 - z0, 1.0});
    std::vector<double> X(n + 3), Z(n + 3);                 // in a frame round the middle (keeps the numbers small)
    for (size_t i = 0; i < n; i++) { X[i] = X0[i] - cx; Z[i] = Z0[i] - cz; }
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
        if (std::fabs(orient(t[0], t[1], t[2])) > 1e-9) out.push_back(t);
    }
    return out;
}

}  // namespace tin
