// edgesnap.h - "snap to edge" (issue #10): a pad's stick or a road's end stick onto the nearest EDGE of another
// road, at the edge's design height.
//
// A road's edge is its centreline offset `half` m (the "road half width") to the left or right of travel (travel =
// from the road's first stick to its last):
//   - a road with an alignment (bank.h Surface: curves, banks) follows its tangents and arcs; an arc's edge is an
//     arc of radius R -/+ half about the same centre. Its height is the centreline's plus the bank across:
//     base(s) + the lane's slope * offset, so the edge on the outside of a banked curve is higher.
//   - any other road (curves off, 2 sticks, no bend) is the game's own: straight legs between sticks, level across.
// Where two straight legs meet at a stick with no curve, the edges are mitred: the inside edges stop where they
// cross, the outside ones run on to their corner (at most a 150 degree turn's worth). The edges stop at the road's
// first and last sticks (no end caps). A point on an edge that lies inside the road (closer than `half` to the
// centreline: a fold on the inside of a tight curve, or another leg of the same road) is not an edge.
// Pure maths: no game calls. Tested by tests/edgesnap_test.cpp.
#pragma once
#include "bank.h"
#include "proj.h"
#include <cstdint>
#include <vector>

namespace edgesnap {

inline bool CanSnapStick(const stake::Feature& ft, size_t pi) {
    return ft.pad || (!ft.unlinked && !ft.closed && (pi == 0 || pi + 1 == ft.pts.size()));
}

// a road with no alignment as a Surface: its straight legs between sticks (in road order), level across
inline bank::Surface Straight(const stake::Feature& ft, size_t feature) {
    bank::Surface s; s.area = ft.area; s.feature = feature;
    double st = 0; const stake::P* prev = nullptr;
    for (const auto& q : ft.pts) {
        if (!prev) { prev = &q; continue; }
        const double L = std::hypot(q.x - prev->x, q.z - prev->z);
        if (!(L > 0.05)) continue;                              // the same spot twice: skip the second
        bank::El e; e.s0 = st; e.len = L; e.ax = prev->x; e.az = prev->z; e.ay = prev->y; e.bx = q.x; e.bz = q.z; e.by = q.y;
        e.tx = (q.x - prev->x) / L; e.tz = (q.z - prev->z) / L;
        s.el.push_back(e); st += L; prev = &q;
    }
    if (ft.closed && ft.pts.size() >= 3 && prev) {
        const auto& q = ft.pts.front();
        const double L = std::hypot(q.x - prev->x, q.z - prev->z);
        if (L > 0.05) {
            bank::El e; e.s0 = st; e.len = L; e.ax = prev->x; e.az = prev->z; e.ay = prev->y; e.bx = q.x; e.bz = q.z; e.by = q.y;
            e.tx = (q.x - prev->x) / L; e.tz = (q.z - prev->z) / L;
            s.el.push_back(e); st += L;
        }
        s.closed = true;
    }
    s.total = st;
    return s;
}

// every road of the projection but `skip` (the selected stick's own feature): curved ones as their surface, the
// rest as straight legs. Pads and roads of under 2 sticks are left out.
inline std::vector<bank::Surface> Roads(const proj::Projection& p, size_t skip = SIZE_MAX) {
    std::vector<bank::Surface> out;
    for (size_t j = 0; j < p.d.f.size(); j++) {
        const auto& ft = p.d.f[j];
        if (j == skip || ft.pad || ft.unlinked || ft.pts.size() < 2) continue;
        if (p.Curved(j)) {
            auto s = p.surf[size_t(p.bank[j])];
            // the road stops at its end sticks here: an endless first / last line would call a real edge further
            // along (a hairpin, a road coming back) "inside the road" in OnRoad
            if (!s.el.empty()) { s.el.front().openStart = false; s.el.back().openEnd = false; }
            out.push_back(std::move(s));
        }
        else {
            auto s = Straight(ft, j);
            if (!s.el.empty()) out.push_back(std::move(s));
        }
    }
    return out;
}

struct Hit {
    bool ok = false;
    size_t feature = 0;           // the road's index in the design
    int side = 0;                 // +1 the left edge (of travel, first stick to last), -1 the right
    double x = 0, z = 0, y = 0;   // the point on the edge and its design height
    double s = 0;                 // station along the road's centreline
    double d = 1e300;             // plan distance from the asked point
    double q = 0;                 // cross-slope there (rise per m toward the left)
    bool atEnd = false;           // at the edge's first or last point (the road's first / last stick)
};

constexpr double kMaxTurn = 150 * align::kPi / 180;              // mitre limit (align.h's "too sharp")

// the signed turn (left +) from direction a to b
inline double Turn(double ax, double az, double bx, double bz) { return std::atan2(ax * bz - az * bx, ax * bx + az * bz); }

// the nearest point on one road's two edges to (x, z)
inline bool OnRoad(const bank::Surface& s, double half, double x, double z, Hit* out) {
    if (s.el.empty() || !(half > 0) || !std::isfinite(x) || !std::isfinite(z)) return false;
    Hit best; best.feature = s.feature;
    const double tol = std::min(0.01, half * 0.01);
    for (size_t i = 0; i < s.el.size(); i++) {
        const bank::El& e = s.el[i];
        for (int side : {1, -1}) {
            const double o = side * half;
            Hit h; h.feature = s.feature; h.side = side;
            double base = 0;
            if (!e.arc) {
                // mitre with a straight neighbour (arcs meet their tangents smoothly: no join)
                double u0 = 0, u1 = e.len;
                if (i > 0 && !s.el[i - 1].arc) {
                    const double th = std::clamp(Turn(s.el[i - 1].tx, s.el[i - 1].tz, e.tx, e.tz), -kMaxTurn, kMaxTurn);
                    u0 = o * std::tan(th / 2);
                }
                if (i + 1 < s.el.size() && !s.el[i + 1].arc) {
                    const double th = std::clamp(Turn(e.tx, e.tz, s.el[i + 1].tx, s.el[i + 1].tz), -kMaxTurn, kMaxTurn);
                    u1 = e.len - o * std::tan(th / 2);
                }
                if (u1 < u0) continue;                          // trimmed away by both inside joins
                const double u = std::clamp((x - e.ax) * e.tx + (z - e.az) * e.tz, u0, u1);
                h.x = e.ax + e.tx * u - e.tz * o; h.z = e.az + e.tz * u + e.tx * o;
                const double uc = std::clamp(u, 0.0, e.len);
                h.s = e.s0 + uc; base = e.ay + (e.by - e.ay) * uc / e.len;
                h.atEnd = (i == 0 && u <= 1e-9) || (i + 1 == s.el.size() && u >= e.len - 1e-9);
            } else {
                const double r = e.R - e.turn * o;              // the left of travel is toward the centre on a left turn
                if (!(r > 0.05)) continue;                      // the inside edge folds through the centre: none
                double phi = std::remainder(e.turn * (std::atan2(z - e.cz, x - e.cx) - e.a0), 2 * align::kPi);
                if (phi < 0 || phi > e.delta) {                 // past the arc: the nearer end
                    const double t0 = e.a0, t1 = e.a0 + e.turn * e.delta;
                    const double d0 = std::hypot(x - e.cx - r * std::cos(t0), z - e.cz - r * std::sin(t0));
                    const double d1 = std::hypot(x - e.cx - r * std::cos(t1), z - e.cz - r * std::sin(t1));
                    phi = d0 <= d1 ? 0 : e.delta;
                }
                const double t = e.a0 + e.turn * phi;
                h.x = e.cx + r * std::cos(t); h.z = e.cz + r * std::sin(t);
                h.s = e.s0 + e.R * phi; base = e.yPC + (e.yPT - e.yPC) * phi / e.delta;
                h.atEnd = (i == 0 && phi <= 1e-9) || (i + 1 == s.el.size() && phi >= e.delta - 1e-9);
            }
            h.d = std::hypot(x - h.x, z - h.z);
            if (h.d >= best.d) continue;
            // not an edge where it lies inside the road (another leg, or a fold on a tight inside curve)
            bank::Where w;
            if (bank::Locate(s, h.x, h.z, &w) && w.d < half - tol) continue;
            h.q = bank::LanesAt(s, h.s).On(o);
            h.y = base + h.q * o;
            if (!std::isfinite(h.y)) continue;
            h.ok = true; best = h;
        }
    }
    if (!best.ok) return false;
    if (out) *out = best;
    return true;
}

// Project widths vary linearly between stations. Find the nearest position
// on the tapered edge and resample its exact bank and smoothed elevation.
inline bool ProjectEdge(const bank::Surface& s, double half, double x, double z, Hit* out) {
    Hit best;
    const double end = s.roadEnd > 0 ? s.roadEnd : s.total;
    for (size_t i=1; i<s.widths.size(); ++i) {
        const double lo = std::max(s.roadStart,s.widths[i-1].first);
        const double hi = std::min(end,s.widths[i].first);
        if (hi <= lo) continue;
        const auto it = std::upper_bound(s.el.begin(),s.el.end(),lo,
            [](double at,const auto& el){ return at < el.s0; });
        if (it == s.el.begin()) continue;
        const auto& el = *std::prev(it);
        const int steps = el.arc ? std::max(1,int(std::ceil((hi-lo)/el.R*32))) : 1;
        for (int side : {1,-1}) {
            auto edge = [&](double at, bank::Edge& q) {
                bank::Edge l,r;
                if (!bank::Edges(s,at,bank::WidthAt(s,at,half*2)*.5,&l,&r)) return false;
                q = side > 0 ? l : r;
                return true;
            };
            bank::Edge a,b,q;
            if (!edge(lo,a)) continue;
            double start = lo;
            for (int n=1; n<=steps; ++n) {
                const double finish = std::lerp(lo,hi,double(n)/steps);
                if (!edge(finish,b)) break;
                const double dx=b.x-a.x, dz=b.z-a.z, len2=dx*dx+dz*dz;
                const double t = len2 > 0 ? std::clamp(((x-a.x)*dx+(z-a.z)*dz)/len2,0.,1.) : 0;
                const double at = std::lerp(start,finish,t);
                a=b; start=finish;
                if (!edge(at,q)) continue;
                const double d = std::hypot(q.x-x,q.z-z);
                if (!(d < best.d)) continue;
                bank::Where w;
                if (bank::Locate(s,q.x,q.z,&w) && w.d+.0001 < bank::HalfAt(s,w.s,half*2,w.off)) continue;
                best = {true,s.feature,side,q.x,q.z,q.y,at,d,bank::LanesAt(s,at).On(side),at==s.roadStart || at==end};
            }
        }
    }
    if (best.ok && out) *out=best;
    return best.ok;
}

// the nearest edge of any of the roads within maxD of (x, z)
inline Hit Nearest(const std::vector<bank::Surface>& roads, double half, double x, double z, double maxD, bool project = false) {
    Hit best; best.d = maxD;
    for (const auto& s : roads) {
        Hit h;
        const bool ok = project && !s.widths.empty() ? ProjectEdge(s,half,x,z,&h) : OnRoad(s,half,x,z,&h);
        if (ok && h.d < best.d) best = h;
    }
    return best;
}

}  // namespace edgesnap
