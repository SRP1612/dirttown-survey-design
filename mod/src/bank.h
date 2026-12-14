// bank.h - a road's alignment (align.h) as a design surface, for the blade hook (bladehook.h) and the drawings.
//
// The game's road surface is straight chords between sticks, level across. This one follows the alignment instead:
//   - along: the tangents and the circular arcs (PC to PT) of align::Build, heights as align.h gives them (straight
//     between sticks on the tangents, even from the PC's height to the PT's along an arc). Past the first and last
//     stick the end tangent's grade carries on, as the game's does.
//   - across: level on tangents; on a curve a cross-slope of e (bank %, as a fraction) with the OUTSIDE of the curve
//     higher, run in linearly over `runoff` metres of tangent before the PC and run out over `runoff` after the PT.
//     Where two curves' run-offs meet on a short tangent they add (reverse curves pass through level), capped at e.
// A point takes the nearest part of the centreline (foot F, station s along it, offset o to the left of travel):
//     h = base(s) + q(s) * o        q = rise per metre toward the left (n = (-tz, tx)) = -turn * e on a curve
// Pure maths: no game calls. Tested by tests/bank_test.cpp.
#pragma once
#include "align.h"

namespace bank {

struct El {                       // one piece of the centreline
    bool arc = false;
    double s0 = 0, len = 0;       // station of its start, its length
    // line: from (ax, az, ay) along (tx, tz) for len to (bx, bz, by)
    double ax = 0, az = 0, ay = 0, bx = 0, bz = 0, by = 0, tx = 0, tz = 0;
    bool openStart = false, openEnd = false;     // the first / last line runs on past its end (the grade carries on)
    // arc: centre, radius, start angle (at the PC), turn (+1 / -1, align.h), deflection; heights at PC and PT
    double cx = 0, cz = 0, R = 0, a0 = 0, delta = 0; int turn = 0; double yPC = 0, yPT = 0;
    size_t bend = 0;              // the align::Bend (index in Alignment::bends) of an arc
};
struct Curve { double sPC = 0, sPT = 0; int turn = 0; size_t bend = 0; };
struct Surface {
    int area = -1; size_t feature = 0;
    std::vector<El> el;
    std::vector<Curve> cv;        // the arcs, in station order
    double e = 0, runoff = 20, total = 0;
    bool Curved() const { return !cv.empty(); }
};

inline Surface Make(const align::Alignment& a, double bankPct, double runoff) {
    Surface s; s.area = a.area; s.feature = a.feature;
    s.e = std::isfinite(bankPct) ? std::clamp(bankPct, 0.0, 20.0) / 100.0 : 0.0;
    s.runoff = std::isfinite(runoff) ? std::clamp(runoff, 0.0, 500.0) : 20.0;
    const auto& p = a.pts;
    if (p.size() < 2) return s;
    double st = 0;
    auto line = [&](const stake::P& A, const stake::P& B) {
        const double L = std::hypot(B.x - A.x, B.z - A.z);
        if (!(L > 1e-6)) return;
        El e; e.s0 = st; e.len = L; e.ax = A.x; e.az = A.z; e.ay = A.y; e.bx = B.x; e.bz = B.z; e.by = B.y;
        e.tx = (B.x - A.x) / L; e.tz = (B.z - A.z) / L;
        s.el.push_back(e); st += L;
    };
    stake::P cur = p.front();
    for (size_t i = 1; i + 1 < p.size() && i - 1 < a.bends.size(); i++) {
        const align::Bend& b = a.bends[i - 1];
        if ((b.st == align::Ok || b.st == align::Reduced) && b.R > 0 && b.delta > 0) {
            line(cur, b.pc);
            El e; e.arc = true; e.s0 = st; e.len = b.R * b.delta; e.cx = b.cx; e.cz = b.cz; e.R = b.R; e.delta = b.delta;
            e.turn = b.turn; e.a0 = std::atan2(b.pc.z - b.cz, b.pc.x - b.cx); e.yPC = b.pc.y; e.yPT = b.pt.y; e.bend = i - 1;
            s.el.push_back(e); s.cv.push_back({st, st + e.len, b.turn, i - 1}); st += e.len;
            cur = b.pt;
        } else { line(cur, p[i]); cur = p[i]; }
    }
    line(cur, p.back());
    if (!s.el.empty()) {
        if (!s.el.front().arc) s.el.front().openStart = true;
        if (!s.el.back().arc) s.el.back().openEnd = true;
    }
    s.total = st;
    return s;
}

// a point on an arc at angle param phi (0 at the PC .. delta at the PT): place and unit direction of travel
inline void ArcAt(const El& e, double phi, double* x, double* z, double* tx, double* tz) {
    const double t = e.a0 + e.turn * phi;
    *x = e.cx + e.R * std::cos(t); *z = e.cz + e.R * std::sin(t);
    *tx = -e.turn * std::sin(t); *tz = e.turn * std::cos(t);
}

struct Where {
    size_t el = 0;
    double s = 0;                 // station along the centreline
    double off = 0;               // offset to the left of travel (n = (-tz, tx)), m
    double d = 0;                 // distance to the centreline
    double base = 0;              // the centreline's height at s
    double fx = 0, fz = 0, tx = 0, tz = 0;   // the foot and the direction of travel there
};

// the nearest part of the centreline to (x, z)
inline bool Locate(const Surface& s, double x, double z, Where* out) {
    bool any = false; Where best; best.d = 1e300;
    for (size_t i = 0; i < s.el.size(); i++) {
        const El& e = s.el[i];
        Where w; w.el = i;
        if (!e.arc) {
            double u = (x - e.ax) * e.tx + (z - e.az) * e.tz;
            if (u < 0 && !e.openStart) u = 0;
            if (u > e.len && !e.openEnd) u = e.len;
            w.fx = e.ax + e.tx * u; w.fz = e.az + e.tz * u; w.tx = e.tx; w.tz = e.tz;
            w.s = e.s0 + u; w.base = e.ay + (e.by - e.ay) * u / e.len;
        } else {
            double phi = e.turn * (std::atan2(z - e.cz, x - e.cx) - e.a0);
            phi = std::remainder(phi, 2 * align::kPi);            // -pi .. pi
            if (phi < 0 || phi > e.delta) {                       // off the arc: the nearer end
                double x0, z0, x1, z1, t0, t1, t2, t3;
                ArcAt(e, 0, &x0, &z0, &t0, &t1); ArcAt(e, e.delta, &x1, &z1, &t2, &t3);
                phi = std::hypot(x - x0, z - z0) <= std::hypot(x - x1, z - z1) ? 0 : e.delta;
            }
            ArcAt(e, phi, &w.fx, &w.fz, &w.tx, &w.tz);
            w.s = e.s0 + e.R * phi; w.base = e.yPC + (e.yPT - e.yPC) * phi / e.delta;
        }
        w.d = std::hypot(x - w.fx, z - w.fz);
        w.off = (x - w.fx) * -w.tz + (z - w.fz) * w.tx;
        if (w.d < best.d) { best = w; any = true; }
    }
    if (any && out) *out = best;
    return any;
}

// the cross-slope at station s: rise per metre toward the left of travel (outside of a curve high)
inline double Cross(const Surface& s, double st) {
    if (!(s.e > 0)) return 0;
    double q = 0;
    for (auto& c : s.cv) {
        if (st >= c.sPC && st <= c.sPT) return -c.turn * s.e;    // on the curve: full bank
        double w = 0;
        if (s.runoff > 1e-3) {
            if (st < c.sPC) w = std::max(0.0, 1 - (c.sPC - st) / s.runoff);
            else w = std::max(0.0, 1 - (st - c.sPT) / s.runoff);
        }
        q += -c.turn * s.e * w;
    }
    return std::clamp(q, -s.e, s.e);
}

// the design height at (x, z)
inline bool Height(const Surface& s, double x, double z, double* h, Where* where = nullptr) {
    Where w;
    if (!Locate(s, x, z, &w)) return false;
    const double v = w.base + Cross(s, w.s) * w.off;
    if (!std::isfinite(v)) return false;
    *h = v;
    if (where) *where = w;
    return true;
}

// height and gradient, the gradient by central differences over `step` m as the game's own sampler takes it
// (DesignHeightGrad: +-0.125 m); gx / gz may be null
inline bool HeightGrad(const Surface& s, double x, double z, double* h, double* gx, double* gz, double step = 0.125) {
    if (!Height(s, x, z, h)) return false;
    double a, b;
    if (gx) { if (!Height(s, x + step, z, &a) || !Height(s, x - step, z, &b)) return false; *gx = (a - b) / (2 * step); }
    if (gz) { if (!Height(s, x, z + step, &a) || !Height(s, x, z - step, &b)) return false; *gz = (a - b) / (2 * step); }
    return true;
}

// the centreline at station st (past the ends along the end tangents): place, height, direction of travel
inline bool At(const Surface& s, double st, double* x, double* z, double* y, double* tx, double* tz) {
    if (s.el.empty()) return false;
    size_t i = 0;
    while (i + 1 < s.el.size() && st > s.el[i].s0 + s.el[i].len) i++;
    const El& e = s.el[i];
    double u = st - e.s0;
    if (!e.arc) {
        *x = e.ax + e.tx * u; *z = e.az + e.tz * u; *y = e.ay + (e.by - e.ay) * u / e.len; *tx = e.tx; *tz = e.tz;
    } else {
        double phi = std::clamp(u / e.R, 0.0, e.delta);
        ArcAt(e, phi, x, z, tx, tz); *y = e.yPC + (e.yPT - e.yPC) * phi / e.delta;
    }
    return true;
}

// for drawings: ticks on the high side along a curve and its run-in / run-out, every `every` m. Each tick is the
// centreline point, the unit direction to the high side and the share of the full bank there (0..1).
struct Tick { double x, z, y, hx, hz, f; };
inline std::vector<Tick> Ticks(const Surface& s, double every) {
    std::vector<Tick> out;
    if (!(s.e > 0) || s.cv.empty() || !(every > 0.05)) return out;
    double lo = std::max(-s.runoff, s.cv.front().sPC - s.runoff), hi = s.cv.back().sPT + s.runoff;
    lo = std::max(lo, s.el.front().openStart ? -1e9 : 0.0); hi = std::min(hi, s.el.back().openEnd ? 1e9 : s.total);
    lo = std::max(lo, 0.0); hi = std::min(hi, s.total);         // the drawn road ends at its end sticks
    for (double st = lo; st <= hi + 1e-9; st += every) {
        const double q = Cross(s, st);
        if (std::fabs(q) < 1e-6) continue;
        Tick t; double tx, tz;
        if (!At(s, st, &t.x, &t.z, &t.y, &tx, &tz)) continue;
        const double sg = q > 0 ? 1 : -1;                         // q > 0: the left (n) side is high
        t.hx = -tz * sg; t.hz = tx * sg; t.f = std::fabs(q) / s.e;
        out.push_back(t);
    }
    return out;
}

}  // namespace bank
