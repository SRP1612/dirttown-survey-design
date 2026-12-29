// align.h - a road's sticks read as a horizontal alignment: each inner stick is a PI (the tangents' intersection),
// with a circular curve of a chosen radius from its PC to its PT. Guides the player: every bend gets a state
// (straight / ok / radius reduced to fit / too tight / too sharp) and a note saying what to do about it, and the
// alignment gets numbered rings (start, each curve's PC, points along the arc, PT, end) where the real road's
// sticks go, in order, so the game's straight legs follow the curves.
//
// Heights: the game grades straight between sticks, so a PC or PT takes the height of its leg at that point and an
// arc goes evenly from its PC's height to its PT's.
#pragma once
#include "readout.h"
#include "stakeout.h"
#include <algorithm>
#include <functional>
#include <iterator>

namespace align {

enum State { Straight, Ok, Reduced, Tight, Sharp };
struct Bend {
    int n = 0; uint32_t id = 0;                 // the PI stick (game number, id)
    State st = Straight;
    double delta = 0, R = 0, want = 0, T = 0, L = 0;   // deflection (rad), radius, wanted radius, tangent, arc length
    double fitR = 0;                            // Tight / Sharp: the radius that bend would have (R stays 0: no curve is built); else = R
    double capR = 0;                            // the most radius its legs allow with the neighbouring curves as they are (0: straight / sharp)
    int turn = 0;                               // +1 / -1
    stake::P pi{}, pc{}, pt{}; double cx = 0, cz = 0;
    std::string note;
};
struct Ring { stake::P p{}; int num = 0; std::string tag; };
// A road end that sits on another road (a fork or a junction): the other road's direction there, the way that
// turns least into this road, its grade along that direction (m per m), and how far that road runs back from the
// tie point (the curve's PC must stay on it). The end stick then becomes a bend that leaves / joins the other road
// on a tangent.
struct Tie { bool on = false; double dx = 0, dz = 0, grade = 0, avail = 0; std::string to; };
struct Alignment {
    int area = -1; size_t feature = 0; std::string name;
    std::vector<stake::P> pts;                  // the sticks, in road order, overlaps dropped
    std::vector<Bend> bends;                    // one per inner stick
    std::vector<stake::P> path;                 // tangents and arcs, for drawing
    std::vector<Ring> rings;
    std::vector<std::string> warn;
    bool tieStart = false, tieEnd = false;     // pts.front() / pts.back() is then a virtual point on the other road
    bool closed = false;                       // a loop (loop.h): pts.front() and pts.back() are one virtual point, the seam
    stake::LegFalls falls;
    stake::LegTapers tapers;
    bool rough=false; // working stage, never a change to point heights
    double crown = 0;                          // the road's crown, percent (stakeout.h Feature)
};

constexpr double kPi = 3.14159265358979;
constexpr double kSharp = 150 * kPi / 180;      // over this the bend is nearly a U-turn: no curve
constexpr double kStraight = 0.5 * kPi / 180;

inline double Lerp(double a, double b, double f) { return a + (b - a) * f; }

// Radius edits (the map's field and steps, the curve keys, the radial, both design sources) work on the radius a
// bend really has and stop at its legs' limit (capR), so the shown radius always matches the drawn curve.
constexpr double kMinEditR = 3, kMaxEditR = 200;
inline bool Curved(const Bend& b) { return b.st == Ok || b.st == Reduced; }
inline double CurrentRadius(const Bend& b) { return Curved(b) ? b.R : b.want; }
enum class RadiusEdit { Change, Limit, NoFit };
// One press up / down from `now`, before the legs' limit. S&D points move by a metre, the stick design by round
// numbers. The map's buttons show this step, so both editors must take it from here.
inline double StepRadius(double now, int dir, bool metre) {
    if (metre) return std::clamp(now + dir, kMinEditR, kMaxEditR);
    static constexpr double R[] = {3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40, 50, 60, 80, 100, 150, 200};
    if (dir > 0) { for (double r : R) if (r > now + 1e-6) return r; }
    else for (size_t i = std::size(R); i-- > 0;) if (R[i] < now - 1e-6) return R[i];
    return now;
}
// `to`: the asked radius, clamped here to the limit. Limit: a step up at the limit (nothing to do); NoFit: the
// bend cannot hold even the smallest edit radius (too sharp, or legs too short): move its sticks instead.
inline RadiusEdit LimitRadius(const Bend& b, int dir, double& to) {
    if (b.st == Straight) return RadiusEdit::Change;          // no curve yet: the request is kept for later
    if (b.st == Sharp || b.capR < kMinEditR - 1e-9) return RadiusEdit::NoFit;
    if (dir > 0 && (CurrentRadius(b) >= b.capR - 1e-6 || b.want >= b.capR - 1e-6)) return RadiusEdit::Limit;
    to = std::clamp(to, kMinEditR, b.capR);
    return RadiusEdit::Change;
}

// A bend can use the space left by its neighbour, with half the leg guaranteed.
// Use the same allocation for the virtual loop seam, the fit and radius edits.
inline double TangentLimit(double length, double other) {
    return std::max(length - other, length / 2);
}

// radius(stick): the radius the player chose for that PI (or the default); spacing: metres between rings on arcs
inline Alignment Build(const stake::Feature& ft, size_t feature, const std::function<double(const stake::P&)>& radius,
                       double spacing, double minR = 2, const Tie& tieS = Tie(), const Tie& tieE = Tie(),
                       double pointTolerance = 0.05) {
    Alignment a; a.area = ft.area; a.feature = feature; a.name = ft.name; a.crown = ft.pad ? 0 : ft.crown;
    if (!ft.pad) { a.falls=ft.falls; a.tapers=ft.tapers; a.rough=ft.rough; }
    const char tag = ft.name.empty() ? '?' : ft.name[0];
    std::vector<stake::P> p(ft.pts);
    // the road in its given order: the game's link order for live sticks (stakeout.h GameRoadOrder), file order otherwise
    for (auto& q : p) {
        if (!a.pts.empty() && std::hypot(q.x - a.pts.back().x, q.z - a.pts.back().z) < pointTolerance) {
            char w[96]; snprintf(w, sizeof w, "%c%d and %c%d are on the same spot: move one", tag, a.pts.back().n, tag, q.n);
            a.warn.push_back(w);
            continue;
        }
        a.pts.push_back(q);
    }
    // a loop: open it at a seam on its longest leg, so every stick is a bend. The seam sits where the two curves at
    // that leg's ends leave the leg between them (their requested tangents, else the usual leg sharing rule).
    if (ft.closed && a.pts.size() >= 3 && std::hypot(a.pts.back().x - a.pts.front().x, a.pts.back().z - a.pts.front().z) < pointTolerance) {
        char w[96]; snprintf(w, sizeof w, "%c%d and %c%d are on the same spot: move one", tag, a.pts.back().n, tag, a.pts.front().n);
        a.warn.push_back(w); a.pts.pop_back();
    }
    if (ft.closed && a.pts.size() >= 3) {
        const size_t m = a.pts.size();
        auto L = [&](size_t i) { const auto &A = a.pts[i % m], &B = a.pts[(i + 1) % m]; return std::hypot(B.x - A.x, B.z - A.z); };
        size_t s = 0; for (size_t i = 1; i < m; i++) if (L(i) > L(s)) s = i;   // the seam leg: s -> s+1
        auto wantT = [&](size_t i) {                                        // the tangent the bend at stick i wants
            const auto &A = a.pts[(i + m - 1) % m], &B = a.pts[i], &C = a.pts[(i + 1) % m];
            const double l1 = std::hypot(B.x - A.x, B.z - A.z), l2 = std::hypot(C.x - B.x, C.z - B.z);
            if (l1 < 1e-6 || l2 < 1e-6) return 0.0;
            const double ux = (B.x - A.x) / l1, uz = (B.z - A.z) / l1, vx = (C.x - B.x) / l2, vz = (C.z - B.z) / l2;
            const double d = std::fabs(std::atan2(ux * vz - uz * vx, ux * vx + uz * vz));
            if (d < kStraight || d > kSharp) return 0.0;
            double r = radius(B); if (!std::isfinite(r) || r <= 0) r = 15;
            return r * std::tan(d / 2);
        };
        const double Ls = L(s), ta = wantT(s), tb = wantT((s + 1) % m);
        double f = 0.5;
        if (Ls > 1e-6) {
            f = ta + tb <= Ls ? (Ls + ta - tb) / (2 * Ls) : std::min(ta, TangentLimit(Ls, tb)) / Ls;
            // A straight or sharp end wants no tangent. If the other end
            // uses the whole leg, a seam on the stick leaves zero length
            // to normalise below. Keep both parts at least 0.1 mm long
            // (a quarter leg for very short independent roads).
            const double margin = std::min(0.25, 1e-4 / Ls);
            f = std::clamp(f, margin, 1 - margin);
        }
        const auto &A = a.pts[s], &B = a.pts[(s + 1) % m];
        stake::P seam{Lerp(A.x, B.x, f), Lerp(A.z, B.z, f), Lerp(A.y, B.y, f)}; seam.n = 0; seam.id = 0; seam.idx = -1;
        std::vector<stake::P> r; r.reserve(m + 2);
        r.push_back(seam);
        for (size_t k = 1; k <= m; k++) r.push_back(a.pts[(s + k) % m]);
        r.push_back(seam);
        a.pts.swap(r); a.closed = true;
    }
    if (!a.closed && a.pts.size() >= 2 && tieS.on && tieS.avail > 0.05) {    // a virtual point back along the other road
        const auto& S = a.pts.front();
        stake::P v{S.x - tieS.dx * tieS.avail, S.z - tieS.dz * tieS.avail, S.y - tieS.grade * tieS.avail};
        a.pts.insert(a.pts.begin(), v); a.tieStart = true;
    }
    if (!a.closed && a.pts.size() >= 2 && tieE.on && tieE.avail > 0.05) {    // and on along it from the end
        const auto& E = a.pts.back();
        a.pts.push_back({E.x + tieE.dx * tieE.avail, E.z + tieE.dz * tieE.avail, E.y + tieE.grade * tieE.avail});
        a.tieEnd = true;
    }
    const size_t n = a.pts.size();
    if (n < 2) return a;
    std::vector<double> leg(n - 1);
    for (size_t i = 0; i + 1 < n; i++) leg[i] = std::hypot(a.pts[i + 1].x - a.pts[i].x, a.pts[i + 1].z - a.pts[i].z);

    // the bends: deflection and the tangent each wants
    a.bends.resize(n >= 2 ? n - 2 : 0);
    std::vector<double> want(n, 0.0);
    for (size_t i = 1; i + 1 < n; i++) {
        Bend& b = a.bends[i - 1];
        const auto &A = a.pts[i - 1], &B = a.pts[i], &C = a.pts[i + 1];
        b.n = B.n; b.id = B.id; b.pi = B;
        double ux = (B.x - A.x) / leg[i - 1], uz = (B.z - A.z) / leg[i - 1], vx = (C.x - B.x) / leg[i], vz = (C.z - B.z) / leg[i];
        double cr = ux * vz - uz * vx, dt = ux * vx + uz * vz;
        b.delta = std::fabs(std::atan2(cr, dt)); b.turn = cr >= 0 ? 1 : -1;
        b.want = radius(B);
        if (!std::isfinite(b.want) || b.want <= 0) b.want = 15;   // a bad radius setting: the usual default
        if (b.delta < kStraight) { b.st = Straight; continue; }
        if (b.delta > kSharp) {
            b.st = Sharp;
            { const double r = std::min(leg[i - 1], leg[i]) * 0.5 / std::tan(b.delta / 2); b.fitR = std::isfinite(r) && r > 0 ? r : 0.1; }   // the half legs' radius: far under any vehicle
            char w[96]; snprintf(w, sizeof w, "too sharp (%.0f\xC2\xB0): add a stick to split the turn", b.delta * 180 / kPi);
            b.note = w; continue;
        }
        b.st = Ok;                                   // a curve, sized below
        want[i] = b.want * std::tan(b.delta / 2);
    }
    // The edit limit: the most radius this bend gets in full with its neighbours as they are. On each leg it keeps
    // whatever the far end's curve leaves, and at least half the leg (the sharing rule below). A loop's seam leg
    // is one leg here, shared with the bend across the seam.
    {
        const double seam = a.closed ? leg[0] + leg[n - 2] : 0;
        for (size_t i = 1; i + 1 < n; i++) {
            Bend& b = a.bends[i - 1];
            if (b.st != Ok) continue;
            const double l = a.closed && i == 1 ? TangentLimit(seam, want[n - 2]) : TangentLimit(leg[i - 1], want[i - 1]);
            const double r = a.closed && i + 2 == n ? TangentLimit(seam, want[1]) : TangentLimit(leg[i], want[i + 1]);
            const double cap = std::min(l, r) / std::tan(b.delta / 2);
            b.capR = std::isfinite(cap) && cap > 0 ? std::floor(cap * 1000) / 1000 : 0;   // whole mm, at or under the fit
        }
    }
    // share each leg between the curves at its two ends: neither may run past the other
    std::vector<double> lim(n, 1e300);
    for (size_t j = 0; j + 1 < n; j++) {
        lim[j] = std::min(lim[j], TangentLimit(leg[j], want[j + 1]));
        lim[j + 1] = std::min(lim[j + 1], TangentLimit(leg[j], want[j]));
    }
    for (size_t i = 1; i + 1 < n; i++) {
        Bend& b = a.bends[i - 1];
        if (b.st == Straight || b.st == Sharp) continue;
        double T = std::min(want[i], lim[i]), t2 = std::tan(b.delta / 2);
        double R = T / t2;
        if (R < minR) {
            b.st = Tight; b.fitR = R;
            const char ta = tag; int na = a.pts[i - 1].n, nc = a.pts[i + 1].n;
            if (a.closed && n > 3) {                           // a loop: the seam (n 0) is not a stick: name the one round it
                if (i - 1 == 0) na = a.pts[n - 2].n;
                if (i + 1 == n - 1) nc = a.pts[1].n;
            }
            char w[112]; snprintf(w, sizeof w, "too tight (R %.1f fits): move %c%d or %c%d further away", readout::Length(R), ta, na, ta, nc);
            b.note = w; continue;
        }
        b.T = T; b.R = R; b.fitR = R; b.L = R * b.delta;
        b.st = T < want[i] - 1e-6 ? Reduced : Ok;
        if (b.st == Reduced) { char w[96]; snprintf(w, sizeof w, "R %.0f does not fit: %.1f is the most the legs allow", readout::Length(b.want), readout::Length(R)); b.note = w; }
        const auto &A = a.pts[i - 1], &B = a.pts[i], &C = a.pts[i + 1];
        double ux = (B.x - A.x) / leg[i - 1], uz = (B.z - A.z) / leg[i - 1], vx = (C.x - B.x) / leg[i], vz = (C.z - B.z) / leg[i];
        b.pc = {B.x - ux * T, B.z - uz * T, Lerp(A.y, B.y, (leg[i - 1] - T) / leg[i - 1])};
        b.pt = {B.x + vx * T, B.z + vz * T, Lerp(B.y, C.y, T / leg[i])};
        double nx = b.turn > 0 ? -uz : uz, nz = b.turn > 0 ? ux : -ux;   // toward the centre
        b.cx = b.pc.x + nx * R; b.cz = b.pc.z + nz * R;
    }
    // a point f (0..1) along a bend's arc
    auto arc = [](const Bend& b, double f) {
        double a0 = std::atan2(b.pc.z - b.cz, b.pc.x - b.cx), t = a0 + b.turn * b.delta * f;
        return stake::P{b.cx + b.R * std::cos(t), b.cz + b.R * std::sin(t), Lerp(b.pc.y, b.pt.y, f)};
    };
    auto curved = [](const Bend& b) { return b.st == Ok || b.st == Reduced; };
    // the path and the rings
    int num = 0;
    auto ring = [&](const stake::P& q, const char* t) {         // one ring per spot: a PC on the start or a PT merge
        if (!a.rings.empty() && std::hypot(q.x - a.rings.back().p.x, q.z - a.rings.back().p.z) < 0.05) {
            if (*t) a.rings.back().tag += std::string(a.rings.back().tag.empty() ? "" : "/") + t;
            return;
        }
        a.rings.push_back({q, ++num, t});
    };
    auto tieNote = [&](Bend& b, const std::string& to) {
        if (b.st == Ok || b.st == Reduced) b.note = (b.note.empty() ? "" : b.note + "; ") + "joins " + to + " on a tangent";
    };
    if (a.tieStart && !a.bends.empty()) tieNote(a.bends.front(), tieS.to);
    if (a.tieEnd && !a.bends.empty()) tieNote(a.bends.back(), tieE.to);
    // a tied end starts / stops at its curve's PC / PT on the other road (or at the stick when there is no curve)
    const bool s0 = a.tieStart && !a.bends.empty(), e0 = a.tieEnd && !a.bends.empty();
    if (s0) {
        const Bend& b = a.bends.front();
        if (!curved(b)) { a.path.push_back(b.pi); ring(b.pi, "tie"); }
    } else { a.path.push_back(a.pts.front()); ring(a.pts.front(), a.closed ? "seam" : "start"); }
    for (auto& b : a.bends) {
        if (!curved(b)) { if (!((s0 && &b == &a.bends.front()) || (e0 && &b == &a.bends.back()))) a.path.push_back(b.pi); continue; }
        int seg = std::max(8, int(b.L / 0.5));
        for (int k = 0; k <= seg; k++) a.path.push_back(arc(b, double(k) / seg));
        int m = std::max(1, int(std::ceil(b.L / std::max(spacing, 0.5) - 1e-9)));
        const bool first = s0 && &b == &a.bends.front(), last = e0 && &b == &a.bends.back();
        for (int k = 0; k <= m; k++) ring(arc(b, double(k) / m), k == 0 ? (first ? "PC tie" : "PC") : k == m ? (last ? "PT tie" : "PT") : "");
    }
    if (e0) {
        const Bend& b = a.bends.back();
        if (!curved(b)) { a.path.push_back(b.pi); ring(b.pi, "tie"); }
    } else { a.path.push_back(a.pts.back()); if (!a.closed) ring(a.pts.back(), "end"); }
    return a;
}

}  // namespace align
