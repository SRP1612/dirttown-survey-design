// pad_outline.h - a pad's edges as the world overlay draws them (DT-0521). With the depth test on, a straight line at
// design height disappears under any ground left to cut, so each edge is laid on the ground there, as road ribbons are
// (cutfill.h Drape). Display only: the design's points, triangles and heights are never changed. No game, no ImGui.
// Tested by tests/pad_outline_test.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "cutfill.h"

namespace padline {

struct Point { double x = 0, y = 0, z = 0; };
struct Segment { Point a, b; };

inline constexpr double kPiece = 8;        // metres: visibility and detail are chosen per piece
inline constexpr double kDrapeReach = 250; // metres in plan: farther pieces stay straight and read no ground
inline constexpr int kMaxPieces = 1024;    // one leg

inline Point Mix(const Point& a, const Point& b, double t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}
// plan distance from the eye to the nearest spot on a piece
inline double Away(const Point& a, const Point& b, const Point& eye) {
    const double dx = b.x - a.x, dz = b.z - a.z, l2 = dx * dx + dz * dz;
    const double t = l2 > 0 ? std::clamp(((eye.x - a.x) * dx + (eye.z - a.z) * dz) / l2, 0.0, 1.0) : 0;
    return std::hypot(a.x + dx * t - eye.x, a.z + dz * t - eye.z);
}
// ground samples closer together near the eye
inline double Step(double away) { return away < 30 ? 1 : away < 90 ? 2 : away < 180 ? 4 : kPiece; }

// One leg as line segments. ground(x, z) is called only for pieces that visible(a, b) keeps and that are in reach.
// Pieces meet at the same spots whatever their detail, so the line has no gaps.
template<class Visible, class Ground, class Emit>
void Drape(const Point& a, const Point& b, const Point& eye, Visible visible, Ground ground, Emit emit) {
    const double length = std::hypot(b.x - a.x, b.z - a.z);
    if (!std::isfinite(length)) return;
    const int pieces = int(std::clamp(std::ceil(length / kPiece - 1e-9), 1.0, double(kMaxPieces)));
    auto raised = [&](Point p) { p.y = cutfill::Drape(p.y, ground(p.x, p.z)); return p; };
    bool distant = false;
    Point from;                                            // far pieces in a row become one segment
    for (int i = 0; i < pieces; ++i) {
        const Point p = Mix(a, b, double(i) / pieces), q = Mix(a, b, double(i + 1) / pieces);
        const double away = Away(p, q, eye);
        if (away > kDrapeReach) {
            if (!distant) { from = p; distant = true; }
            continue;
        }
        if (distant) { emit(from, p); distant = false; }
        if (!visible(p, q)) continue;
        const int n = int(std::clamp(std::ceil(length / pieces / Step(away) - 1e-9), 1.0, kPiece));
        Point last = raised(p);
        for (int j = 1; j <= n; ++j) {
            const Point next = raised(Mix(p, q, double(j) / n));
            emit(last, next);
            last = next;
        }
    }
    if (distant) emit(from, b);
}

// Short marks on the inner side of an edge, on the pad's surface. c is the third corner of the triangle on that edge,
// so they point inward on concave and trimmed pads too.
inline constexpr double kTickEvery = 2, kTickLength = 0.7, kTickReach = 90;
template<class Emit>
void Ticks(const Point& a, const Point& b, const Point& c, const Point& eye, Emit emit) {
    const double dx = b.x - a.x, dz = b.z - a.z, length = std::hypot(dx, dz);
    if (!(length > 0.5) || !std::isfinite(length)) return;
    const double ux = dx / length, uz = dz / length;
    double nx = -uz, nz = ux, depth = (c.x - a.x) * nx + (c.z - a.z) * nz;
    if (depth < 0) { nx = -nx; nz = -nz; depth = -depth; }
    if (!(depth > 1e-3)) return;
    const double along = (c.x - a.x) * ux + (c.z - a.z) * uz;
    const double fall = (c.y - (a.y + (b.y - a.y) * along / length)) / depth;   // rise per metre inward
    const double reach = std::min(kTickLength, depth * 0.5);
    const int n = int(std::clamp(std::round(length / kTickEvery), 1.0, 4096.0));
    for (int i = 0; i < n; ++i) {
        const Point p = Mix(a, b, (i + 0.5) / n);
        if (std::hypot(p.x - eye.x, p.z - eye.z) > kTickReach) continue;
        emit(p, Point{p.x + nx * reach, p.y + fall * reach, p.z + nz * reach});
    }
}

// the corner facing edge (i, j) in the triangle that owns it, -1 without one
inline int Facing(const std::vector<std::array<int, 3>>& tri, int i, int j) {
    for (const auto& t : tri) for (int e = 0; e < 3; ++e) {
        const int p = t[e], q = t[(e + 1) % 3];
        if ((p == i && q == j) || (p == j && q == i)) return t[(e + 2) % 3];
    }
    return -1;
}

}  // namespace padline
