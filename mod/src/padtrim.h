// padtrim.h - "pad max edge m": a pad without its long triangles.
//
// The game's pad is a Delaunay triangulation over the convex hull of its sticks (dev/research/design_surface.md
// section 2). A row of sticks along a road with a few far ones up a hill gives long, thin triangles fanning from
// the far sticks and long chords across a curved row (the "pyramid"). With `pad max edge m` > 0 every triangle with
// an edge longer than that (in plan) is left out, like Civil 3D's "maximum triangle length".
//
// The surface (what the mod draws, the slip's HERE, volumes, and what the machines' grade hold and grid read through
// bladehook.h): inside, planes with a 1 m soft crease at shared edges; elsewhere the nearest point on the kept
// triangles' outline, level outward (gradient 0). A pad that would lose every triangle keeps them all.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

namespace padtrim {

struct V { double x = 0, z = 0, y = 0; };
using Tri = std::array<int, 3>;
using Edge = std::pair<int, int>;

// the longest plan edge of a triangle
inline double MaxEdge(const std::vector<V>& v, const Tri& t) {
    double m = 0;
    for (int e = 0; e < 3; e++) {
        const V &a = v[t[e]], &b = v[t[(e + 1) % 3]];
        m = std::max(m, std::hypot(b.x - a.x, b.z - a.z));
    }
    return m;
}

// split the triangles: kept (every edge <= maxEdge) and cut. maxEdge <= 0, or nothing would be kept: all kept.
inline void Split(const std::vector<V>& v, const std::vector<Tri>& all, double maxEdge, std::vector<Tri>* keep, std::vector<Tri>* cut) {
    keep->clear(); cut->clear();
    if (maxEdge > 0)
        for (auto& t : all) (MaxEdge(v, t) <= maxEdge + 1e-9 ? keep : cut)->push_back(t);
    if (maxEdge <= 0 || keep->empty()) { *keep = all; cut->clear(); }
}

// undirected edges of the triangles, sorted (a < b): those used once (the outline) and those used twice (inside)
inline void Edges(const std::vector<Tri>& tri, std::vector<Edge>* outline, std::vector<Edge>* inner) {
    std::map<Edge, int> n;
    for (auto& t : tri)
        for (int e = 0; e < 3; e++) {
            int a = t[e], b = t[(e + 1) % 3];
            if (a > b) std::swap(a, b);
            n[{a, b}]++;
        }
    if (outline) outline->clear();
    if (inner) inner->clear();
    for (auto& [e, c] : n) {
        if (c == 1 && outline) outline->push_back(e);
        if (c > 1 && inner) inner->push_back(e);
    }
}

// the sticks no kept triangle uses
inline std::vector<int> Loose(size_t nPts, const std::vector<Tri>& keep) {
    std::vector<bool> used(nPts, false);
    for (auto& t : keep) for (int k : t) if (k >= 0 && size_t(k) < nPts) used[k] = true;
    std::vector<int> out;
    for (size_t i = 0; i < nPts; i++) if (!used[i]) out.push_back(int(i));
    return out;
}

// what the hooks answer for a trimmed pad
struct Surface {
    std::vector<V> v;
    std::vector<Tri> tri;
    struct Plane { double x0, z0, x1, z1; double a, gx, gz, absDen; bool ok; };   // box; y = a + gx x + gz z; |2 x area|
    std::vector<Plane> pl;
    std::vector<Tri> neighbour; // across edge j -> (j+1)%3, -1 on the trimmed outline
    std::vector<Edge> outline;
    bool Empty() const { return tri.empty(); }
};

inline Surface Make(const std::vector<V>& v, const std::vector<Tri>& keep) {
    Surface s; s.v = v; s.tri = keep;
    for (auto& t : keep) {
        const V &A = v[t[0]], &B = v[t[1]], &C = v[t[2]];
        Surface::Plane p{};
        p.x0 = std::min({A.x, B.x, C.x}); p.x1 = std::max({A.x, B.x, C.x});
        p.z0 = std::min({A.z, B.z, C.z}); p.z1 = std::max({A.z, B.z, C.z});
        const double ux = B.x - A.x, uz = B.z - A.z, uy = B.y - A.y, wx = C.x - A.x, wz = C.z - A.z, wy = C.y - A.y;
        const double den = ux * wz - uz * wx;
        p.absDen = std::fabs(den);
        p.ok = p.absDen > 1e-9;                                // as stake::InTri / ShapePad: no near-collinear slivers
        if (p.ok) {
            p.gx = (uy * wz - uz * wy) / den;
            p.gz = (ux * wy - uy * wx) / den;
            p.a = A.y - p.gx * A.x - p.gz * A.z;
        }
        s.pl.push_back(p);
    }
    std::map<Edge, Edge> owner;
    s.neighbour.resize(keep.size(), {-1,-1,-1});
    for (int k = 0; k < int(keep.size()); ++k) if (s.pl[k].ok)
        for (int j = 0; j < 3; ++j) {
            const auto& t = keep[k];
            auto [it, first] = owner.emplace(std::minmax(t[j], t[(j+1)%3]), Edge{k,j});
            if (!first) {
                const auto [other, edge] = it->second;
                s.neighbour[k][j] = other;
                s.neighbour[other][edge] = k;
            }
        }
    Edges(keep, &s.outline, nullptr);
    return s;
}

// is (x, z) in triangle t (with a small tolerance)
inline bool In(const Surface& s, size_t k, double x, double z) {
    const auto& p = s.pl[k];
    if (!p.ok || x < p.x0 - 1e-6 || x > p.x1 + 1e-6 || z < p.z0 - 1e-6 || z > p.z1 + 1e-6) return false;
    const V &A = s.v[s.tri[k][0]], &B = s.v[s.tri[k][1]], &C = s.v[s.tri[k][2]];
    auto side = [&](const V& a, const V& b) { return (b.x - a.x) * (z - a.z) - (b.z - a.z) * (x - a.x); };
    const double d1 = side(A, B), d2 = side(B, C), d3 = side(C, A);
    const double eps = 1e-6 * p.absDen;                        // relative to the triangle: a sliver gets no slack
    const bool neg = d1 < -eps || d2 < -eps || d3 < -eps, pos = d1 > eps || d2 > eps || d3 > eps;
    return !(neg && pos);
}

// dev/research/design_surface.md section 2 and stick_functions.md: blend the two
// planes across the nearest interior edge. Differentiate the weight as well.
inline bool InsideHeight(const Surface& s, double x, double z, double* h, double* gx, double* gz) {
    for (size_t k = 0; k < s.tri.size(); k++)
        if (In(s, k, x, z)) {
            const auto& p = s.pl[k];
            *h = p.a + p.gx * x + p.gz * z;
            if (gx) *gx = p.gx;
            if (gz) *gz = p.gz;
            const auto& t = s.tri[k];
            double best = 1, nx = 0, nz = 0;
            int other = -1;
            for (int j = 0; j < 3; ++j) {
                const auto &a = s.v[t[j]], &b = s.v[t[(j+1)%3]];
                if (x == a.x && z == a.z) { *h = a.y; return true; }
                if (s.neighbour[k][j] < 0) continue;
                const double dx = b.x - a.x, dz = b.z - a.z;
                const double len = std::hypot(dx, dz);
                const double d = ((z-a.z)*dx - (x-a.x)*dz) / len;
                if (std::abs(d) >= best) continue;
                best = std::abs(d); other = s.neighbour[k][j];
                nx = (d < 0 ? dz : -dz) / len;
                nz = (d < 0 ? -dx : dx) / len;
            }
            if (other >= 0) {
                const auto& q = s.pl[other];
                const double diff = q.a + q.gx*x + q.gz*z - *h;
                const double w = .5 * (1 - best*best*(3 - 2*best));
                const double dw = -3 * best * (1-best);
                *h += w * diff;
                if (gx) *gx += w*(q.gx-p.gx) + dw*diff*nx;
                if (gz) *gz += w*(q.gz-p.gz) + dw*diff*nz;
            }
            return true;
        }
    return false;
}

inline bool HeightGrad(const Surface& s, double x, double z, double* h, double* gx, double* gz) {
    if (InsideHeight(s, x, z, h, gx, gz)) return true;
    double best = 1e300, hy = 0;
    for (auto& e : s.outline) {
        const V &a = s.v[e.first], &b = s.v[e.second];
        const double vx = b.x - a.x, vz = b.z - a.z, L = vx * vx + vz * vz;
        const double t = L > 0 ? std::clamp(((x - a.x) * vx + (z - a.z) * vz) / L, 0.0, 1.0) : 0;
        const double d = std::hypot(x - (a.x + vx * t), z - (a.z + vz * t));
        if (d < best) { best = d; hy = a.y + (b.y - a.y) * t; }
    }
    *h = best < 1e300 ? hy : 0;
    if (gx) *gx = 0;
    if (gz) *gz = 0;
    return false;
}

}  // namespace padtrim
