// bank.h - a road's alignment (align.h) as a design surface, for the blade hook (bladehook.h) and the drawings.
//
// The game's road surface is straight chords between sticks, level across. This one follows the alignment instead:
//   - along: the tangents and the circular arcs (PC to PT) of align::Build, heights as align.h gives them (straight
//     between sticks on the tangents, even from the PC's height to the PT's along an arc). Past the first and last
//     stick the end tangent's grade carries on, as the game's does.
//   - across: level on tangents; each curve has its own bank e (a fraction, the player's per bend) with the OUTSIDE
//     of the curve higher. The bank runs in linearly over `runoff` metres: a share `onTan` of it on the tangent
//     before the PC, the rest on the curve (1 = all on the tangent; 0.67 = AASHTO's usual two thirds), and runs out
//     the same way at the PT. The critical stations of a curve: level (runoff starts), full bank, full bank ends,
//     level again. On a short tangent the bank blends from one curve to the next, passing through level on a
//     reverse curve. A curve too short for its runoff never reaches full bank.
// A point takes the nearest part of the centreline (foot F, station s along it, offset o to the left of travel):
//     h = base(s) + q(s) * o        q = rise per metre toward the left (n = (-tz, tx)) = -turn * e on a curve
// A crowned road (Surface::crown) falls from the survey line to both edges instead of lying level. Its two lanes then
// have their own slopes (Lanes). Into a bend the outside lane rolls up from the crown through level to the bank, at the
// bank's own rate, and the inside lane keeps the crown until the bank is steeper. A bend with no bank keeps the crown.
// Pure maths: no game calls. Tested by tests/bank_test.cpp.
#pragma once
#include "align.h"
#include <functional>
#include <iterator>
#include <map>
#include <tuple>

namespace bank {

// A road-wide default is recorded on each of the road's current stick IDs.
// Two distinct IDs identify a leg override. A single surviving default is enough for extensions.
using WidthKey = std::tuple<int, uint32_t, uint32_t>;
// One leg's full width, and how far its middle sits from the survey line. The points stay put, so a leg can be wider on
// one side. shift > 0 is toward the left. In RoadWidths that is the left of travel from the lower point ID to the higher
// one, so reversing a road cannot swap its sides. Read a leg with LegSides and store it with SetLegWidth.
struct Width {
    double total = 0, shift = 0;
    Width() = default;
    Width(double full, double toLeft = 0) : total(full), shift(toLeft) {}
    bool operator==(const Width&) const = default;
    double Left() const { return total * .5 + shift; }
    double Right() const { return total * .5 - shift; }
    double Reach() const { return total + 2 * std::fabs(shift); }  // the full width if both sides matched the wider one
};
inline Width Sides(double left, double right) { return {left + right, (left - right) * .5}; }
// "Left" in this file is the side of n = (-tz, tx). North is -z, so on the map and from the cab that is the RIGHT of
// travel. Convert what a player types or reads here, and nowhere else: LEFT is Width::Right(), RIGHT is Width::Left().
inline Width SeenSides(double seenLeft, double seenRight) { return Sides(seenRight, seenLeft); }
inline constexpr double kMinSide = .005;                           // half the narrowest road (settings_spec.h)
inline bool ValidSides(const Width& w) {
    return std::isfinite(w.shift) && (w.shift == 0 || w.total * .5 - std::fabs(w.shift) >= kMinSide - 1e-9);
}
// a new full width for a leg: both sides change alike, and the narrow one stops at its minimum
inline Width Resized(const Width& w, double total) {
    const double most = std::max(0., total * .5 - kMinSide);
    return {total, std::clamp(w.shift, -most, most)};
}
// between the stored direction (lower ID to higher) and travel from a to b: the same flip either way
inline Width Oriented(Width w, uint32_t a, uint32_t b) {
    if (a > b && w.shift != 0) w.shift = -w.shift;
    return w;
}
using RoadWidths = std::map<WidthKey, Width>;
inline WidthKey RoadWidthKey(int area, uint32_t a, uint32_t b) {
    return {area, std::min(a, b), std::max(a, b)};
}
inline double RoadDefaultWidth(const RoadWidths& widths, const stake::Feature& road, double fallback) {
    uint32_t owner = 0;
    for (const auto& point : road.pts) {
        if (!point.id || (owner && point.id >= owner)) continue;
        const auto it = widths.find(RoadWidthKey(road.area, point.id, point.id));
        if (it == widths.end()) continue;
        owner = point.id;
        fallback = it->second.total;
    }
    return fallback;
}
inline double LegWidth(const RoadWidths& widths, int area, uint32_t a, uint32_t b, double fallback) {
    const auto it = widths.find(RoadWidthKey(area, a, b));
    return it == widths.end() ? fallback : it->second.total;
}
// the same with its sides, left and right of travel from a to b
inline Width LegSides(const RoadWidths& widths, int area, uint32_t a, uint32_t b, double fallback) {
    const auto it = widths.find(RoadWidthKey(area, a, b));
    return it == widths.end() ? Width(fallback) : Oriented(it->second, a, b);
}
inline void SetLegWidth(RoadWidths& widths, int area, uint32_t a, uint32_t b, const Width& travel) {
    widths[RoadWidthKey(area, a, b)] = Oriented(travel, a, b);
}

struct El {                       // one piece of the centreline
    bool operator==(const El&) const = default;
    bool arc = false;
    double s0 = 0, len = 0;       // station of its start, its length
    // line: from (ax, az, ay) along (tx, tz) for len to (bx, bz, by)
    double ax = 0, az = 0, ay = 0, bx = 0, bz = 0, by = 0, tx = 0, tz = 0;
    bool openStart = false, openEnd = false;     // the first / last line runs on past its end (the grade carries on)
    // arc: centre, radius, start angle (at the PC), turn (+1 / -1, align.h), deflection; heights at PC and PT
    double cx = 0, cz = 0, R = 0, a0 = 0, delta = 0; int turn = 0; double yPC = 0, yPT = 0;
    size_t endBend = size_t(-1); // stick owning the grade break at the end of this element
    size_t bend = 0;              // the align::Bend (index in Alignment::bends) of an arc
    size_t leg = 0;               // input leg index of a tangent
};
// a curve: where it is, which way it turns, its bank and its critical stations
struct Curve {
    bool operator==(const Curve&) const = default;
    double sPC = 0, sPT = 0; int turn = 0; size_t bend = 0;
    double e = 0, R = 0;          // bank (fraction), radius
    double sLevelIn = 0, sFullIn = 0, sFullOut = 0, sLevelOut = 0;   // runoff starts / full bank / full ends / level again
    double len = 0;               // runoff length (0: the bank jumps in at the PC)
};
struct GradeBreak {
    bool operator==(const GradeBreak&) const = default;
    double station, half, change, limit;
};
struct WidthPoint {               // station, full roadway width, and its shift to the left of travel
    double first = 0, second = 0, shift = 0;
    bool operator==(const WidthPoint&) const = default;
};
// Each lane's slope, both as rise per metre toward the left. One plane when they are equal.
struct Lanes {
    double left = 0, right = 0;
    double On(double off) const { return off < 0 ? right : left; }
};
struct FallBand {
    double start=0, end=0;
    stake::Fall value;
    // A missing neighbour means blend into the unmodified road.
    stake::Fall before, after;
    double easeIn=0, easeOut=0;
    bool operator==(const FallBand&) const = default;
};
struct Surface {
    std::vector<GradeBreak> grades;
    int area = -1; size_t feature = 0;
    std::vector<El> el;
    std::vector<Curve> cv;        // the arcs, in station order
    std::vector<WidthPoint> widths; // at each transition point
    double e = 0;                 // the largest bank of any curve (0: none banked)
    double runoff = 20, onTan = 1, total = 0;
    // Physical road stations exclude virtual tangents used to fit junctions.
    double roadStart = 0, roadEnd = 0;
    // The first / last control is virtual. A join curve can use its whole tangent, leaving roadStart at 0.
    bool tieStart = false, tieEnd = false;
    double halfWidth = 0;         // >0: clamp banked cross-slope offset to [-halfWidth, +halfWidth] (flat auto-shoulder beyond edge)
    bool closed = false;          // a loop (align.h): station total is station 0 again; run-offs wrap across the seam
    double crown = 0;             // fall from the survey line to each edge, as a fraction (0: level across)
    std::vector<FallBand> falls;
    std::vector<std::pair<uint32_t,uint32_t>> skippedFalls; // authored legs with no straight left for them
    bool legCrown=false;
    bool rough=false;
    double designWidth=6;
    bool Ridge() const { return !rough && (crown>0 || legCrown); }
    bool FallSkipped(uint32_t a,uint32_t b) const {
        return std::find(skippedFalls.begin(),skippedFalls.end(),std::pair<uint32_t,uint32_t>(std::minmax(a,b)))!=skippedFalls.end();
    }
    bool Curved() const { return !cv.empty(); }
    bool Banked() const { return e > 0; }
};

// The same shape on the ground. Its place in the design may differ: another player's edit can move a road in the list.
inline bool SameShape(const Surface& a, const Surface& b) {
    return a.area==b.area && a.el==b.el && a.cv==b.cv && a.grades==b.grades && a.widths==b.widths && a.falls==b.falls &&
        a.crown==b.crown && a.legCrown==b.legCrown && a.rough==b.rough && a.closed==b.closed && a.total==b.total &&
        a.runoff==b.runoff && a.onTan==b.onTan && a.roadStart==b.roadStart && a.roadEnd==b.roadEnd;
}

inline Width SidesAt(const Surface& s, double station, double fallback) {
    if (s.widths.empty()) return fallback;
    const auto next = std::upper_bound(s.widths.begin(), s.widths.end(), station,
        [](double st, const auto& point) { return st < point.first; });
    if (next == s.widths.begin()) return {next->second, next->shift};
    const auto& [at, width, shift] = *std::prev(next);
    if (next == s.widths.end()) return {width, shift};
    const double t = (station - at) / (next->first - at);
    return {std::lerp(width, next->second, t), std::lerp(shift, next->shift, t)};
}
inline double WidthAt(const Surface& s, double station, double fallback) { return SidesAt(s, station, fallback).total; }
// Width changes are linear between points, so the widest place in a stretch is one of its ends or a point inside it.
template<class Value>
inline double Widest(const Surface& s, double from, double to, Value value) {
    double most = std::max(value(from), value(to));
    const auto first = std::upper_bound(s.widths.begin(), s.widths.end(), from,
        [](double station, const WidthPoint& width) { return station < width.first; });
    for (auto w = first; w != s.widths.end() && w->first < to; ++w)
        most = std::max(most, value(w->first));
    return most;
}
// from the survey line to the edge on the side of `off` (> 0: the left of travel, as Where::off)
inline double HalfAt(const Surface& s, double station, double fallback, double off) {
    const Width w = SidesAt(s, station, fallback);
    return off < 0 ? w.Right() : w.Left();
}

// Equal-tangent vertical parabolas. Limit each side to half its element so
// consecutive transitions can meet but never overlap, including at the loop seam.
struct GradeChoice {
    double length, radius;
    GradeChoice(double m = -1, double r = -1) : length(m), radius(r) {}
};
using GradeOverride = std::function<GradeChoice(size_t)>;
template<class Visit>
inline void EachGrade(const Surface& s, double radius, double maxLength, const GradeOverride& manual, Visit visit) {
    if (s.el.size() < 2) return;
    auto slope = [](const El& e) { return (e.arc ? e.yPT - e.yPC : e.by - e.ay) / e.len; };
    for (size_t i = s.closed ? 0 : 1; i < s.el.size(); ++i) {
        const El& a = i ? s.el[i-1] : s.el.back();
        const El& b = s.el[i];
        const double change = slope(b) - slope(a);
        const GradeChoice choice = manual && a.endBend != size_t(-1) ? manual(a.endBend) : GradeChoice{};
        const double localRadius = choice.radius >= 0 ? choice.radius : radius;
        const double requested = choice.length >= 0 ? choice.length : localRadius * std::fabs(change);
        const double limit = radius > 0 && maxLength > 0 && std::fabs(change) > 1e-10
            ? std::min({maxLength, a.len, b.len}) : 0;
        visit(a.endBend, GradeBreak{b.s0, std::min(requested, limit) / 2, change, limit});
    }
}
inline double StepGrade(double current, double limit, int step) {
    limit = std::min(limit, 30.0);
    const double base = std::min(current, limit);
    return std::clamp(std::round(base * 2 + step) / 2, 0.0, limit);
}
inline void SmoothGrades(Surface& s, double radius, double maxLength, const GradeOverride& manual = {}) {
    s.grades.clear();
    EachGrade(s, radius, maxLength, manual, [&](size_t, GradeBreak g) {
        if (g.half > 5e-7) s.grades.push_back(g);
    });
}

// Offset from the original tangent. Both offset and its derivative vanish at the ends.
inline double GradeOffset(const Surface& s, double st) {
    for (const auto& g : s.grades) {
        double d = std::fabs(st - g.station);
        if (s.closed && g.station == 0) d = std::min(d, std::fabs(s.total - st));
        if (d < g.half) {
            double u = g.half - d;
            return g.change * u * u / (4 * g.half);
        }
    }
    return 0;
}

// Maximum bank (superelevation) on a 0..100 slope scale: 100 = 45.0 degrees (tan(45 deg) = 1.00).
inline constexpr double kMaxBankPct = 100.0;
inline double CleanPct(double pct) { return std::isfinite(pct) ? std::clamp(pct, 0.0, kMaxBankPct) / 100.0 : 0.0; }
inline double PctToDeg(double pct) { return std::isfinite(pct) ? std::atan(pct / 100.0) * 180.0 / align::kPi : 0.0; }

// Crown, on the same percent scale. 10 degrees is far past any real road and still drivable.
inline constexpr double kMaxCrownDeg = 10.0;
inline const double kMaxCrownPct = 100.0 * std::tan(kMaxCrownDeg * align::kPi / 180.0);
inline bool ValidCrown(double pct) { return std::isfinite(pct) && pct >= 0 && pct <= kMaxCrownPct + 1e-9; }

// Editor values are angles. Saved projects, shares and surface maths use percent rise.
inline constexpr double kMaxBankDeg = 45.0;
inline double DegToPct(double deg) {
    if (!std::isfinite(deg) || deg <= 0) return 0;
    return deg >= kMaxBankDeg ? kMaxBankPct : 100.0 * std::tan(deg * align::kPi / 180.0);
}
inline double StepBankPct(double pct, int step) {
    return DegToPct(PctToDeg(pct) + step * 0.5);
}

// ------------------------------------------------------------------ bank from a design speed
// dev/research/superelevation_2026-12-13.md section 1: the point-mass rule e + f = V^2 / (127 R) (V km/h, R m, e and f as
// fractions), R_min = V^2 / (127 (e_max + f_max)), and a curve flatter than R_min gets e = e_max (2x - x^2) with
// x = R_min / R (a fit to AASHTO's Method 5 tables), rounded up to 0.5 %.
// UNVERIFIED: the metric f_max and relative-gradient values below are the Green Book's as the research remembered
// them (the formulas are confirmed; the numbers are not checked against a copy of the book).
struct SpeedRow { double v, f, delta; };            // km/h, side friction f_max, max relative gradient (fraction)
inline const SpeedRow kSpeedRows[] = {
    {20, 0.18, 0.0080}, {30, 0.17, 0.0075}, {40, 0.17, 0.0070}, {50, 0.16, 0.0065},
    {60, 0.15, 0.0060}, {70, 0.14, 0.0055}, {80, 0.14, 0.0050},
};
// the table at speed V (km/h), straight between rows, the end rows beyond them; col 0 = f_max, 1 = delta
inline double SpeedTable(double V, int col) {
    const size_t n = sizeof kSpeedRows / sizeof *kSpeedRows;
    auto val = [col](const SpeedRow& r) { return col == 0 ? r.f : r.delta; };
    if (!(V > kSpeedRows[0].v)) return val(kSpeedRows[0]);
    for (size_t i = 1; i < n; i++)
        if (V <= kSpeedRows[i].v) {
            const double t = (V - kSpeedRows[i - 1].v) / (kSpeedRows[i].v - kSpeedRows[i - 1].v);
            return val(kSpeedRows[i - 1]) + (val(kSpeedRows[i]) - val(kSpeedRows[i - 1])) * t;
        }
    return val(kSpeedRows[n - 1]);
}
inline double FMax(double V) { return SpeedTable(V, 0); }
inline double DeltaMax(double V) { return SpeedTable(V, 1); }
// the smallest radius (m) a design speed V (km/h) may take at bank e_max (%); 0 when V is off
inline double RMin(double V, double emaxPct) {
    if (!(V > 0) || !std::isfinite(V)) return 0;
    const double emax = std::clamp(std::isfinite(emaxPct) ? emaxPct : 8.0, 0.0, kMaxBankPct) / 100.0;
    return V * V / (127.0 * (emax + FMax(V)));
}
// the bank (%) a curve of radius R needs at design speed V with bank at most e_max (%): e_max below R_min (the
// player gets a warning), the Method 5 fit above it, rounded up to 0.5 % and never past e_max. 0 when V is off.
inline double AutoPct(double V, double R, double emaxPct) {
    if (!(V > 0) || !std::isfinite(V) || !(R > 0) || !std::isfinite(R)) return 0;
    const double emax = std::clamp(std::isfinite(emaxPct) ? emaxPct : 8.0, 0.0, kMaxBankPct);
    const double x = std::clamp(RMin(V, emax) / R, 0.0, 1.0);
    const double e = emax * (2 * x - x * x);
    return std::min(emax, std::ceil(e / 0.5 - 1e-9) * 0.5);
}
// the smallest radius (m) that may keep a crown at speed V: its outside lane leans away from the turn, so side friction
// has to hold the vehicle and the lean. V off (0): the 20 km/h row, as AutoRunoff.
inline double RMinCrowned(double V, double crown) {
    const double v = V > 0 && std::isfinite(V) ? V : 20;
    return v * v / (127.0 * std::max(0.01, FMax(v) - crown));
}
// runoff (m) from the relative gradient: the edge, W/2 from the centreline (the pivot), may climb at most delta(V)
// more than the centreline does, so L = (W/2) e / delta, at least 10 m. V off (0): the 20 km/h row.
inline double AutoRunoff(double width, double e, double V) {
    const double w = std::isfinite(width) ? std::clamp(width, 0.0, 100.0) : 6.0, ef = std::isfinite(e) ? std::max(0.0, e) : 0.0;
    return std::clamp(w * 0.5 * ef / DeltaMax(V > 0 ? V : 20), 10.0, 500.0);
}

// a curve's share of its full bank at station st (0 level .. 1 full)
inline double Share(const Curve& c, double st) {
    if (!(c.len > 1e-3)) return st >= c.sPC && st <= c.sPT ? 1.0 : 0.0;
    return std::clamp(std::min(st - c.sLevelIn, c.sLevelOut - st) / c.len, 0.0, 1.0);
}

// where a curve holds its most bank: its full-bank stretch, or (a curve too short for its runoff) its middle; and
// the cross-slope there
inline void Hold(const Curve& c, double* a, double* b, double* q) {
    const double mid = (c.sPC + c.sPT) * 0.5;
    *a = std::min(c.sFullIn, mid); *b = std::max(c.sFullOut, mid);
    *q = -c.turn * c.e * Share(c, mid);
}

// If two overlapping runoffs have almost no tangent left, start the
// transition inside the curves. Use up to a quarter of the shorter
// runoff, keeping each curve's midpoint. Calculate the full-bank limits
// once so the map, baked points and live surface use the same stations.
inline void EaseBankTransitions(Surface& s) {
    const size_t n = s.cv.size();
    if (n < 2 || !(s.e > 0)) return;
    const size_t pairs = s.closed ? n : n - 1;
    for (size_t i = 0; i < pairs; ++i) {
        Curve& c = s.cv[i];
        Curve& next = s.cv[(i + 1) % n];
        const double lap = i + 1 == n ? s.total : 0;
        if (c.len <= 1e-3 || next.len <= 1e-3 || c.sLevelOut <= next.sLevelIn + lap) continue;
        double a, b, q, na, nb, nq;
        Hold(c, &a, &b, &q);
        Hold(next, &na, &nb, &nq);
        const double gap = std::max(0., na + lap - b);
        const double need = .25 * std::min(c.len, next.len) - gap;
        if (need <= 0 || std::fabs(q - nq) < 1e-12) continue;
        c.sFullOut -= std::min(need * .5, b - (c.sPC + c.sPT) * .5);
        next.sFullIn += std::min(need * .5, (next.sPC + next.sPT) * .5 - na);
    }
}

inline void FitFalls(Surface& s,const align::Alignment& a);

// Replace the usual 2 m ease with the lengths chosen for each leg (stake::LegTapers). A leg starts and ends abreast of
// its points, which on a bend is the middle of the arc. A positive length holds the previous leg's width up to that
// point, then runs both edges along this leg's stations to its own sides. A negative one does the same back from the
// leg's end. Each stops where the leg ends or its other width change begins. Points without a chosen length keep their
// ease. If both legs claim a point, they meet there at the mean.
inline void FitTapers(Surface& s, const align::Alignment& a, const std::vector<Width>& legs) {
    const auto& p = a.pts;
    if (a.tapers.empty() || s.widths.empty() || s.el.empty() || p.size() < 3 || legs.size() + 1 != p.size()) return;
    const size_t n = p.size();
    const bool seam = a.closed && !p.front().id && !p.back().id; // the closing leg is split by a virtual point
    auto same = [](const Width& u, const Width& v) { return u.total == v.total && u.shift == v.shift; };
    auto taper = [&](size_t leg) {
        const bool closing = seam && (leg == 0 || leg + 2 == n);
        return stake::LegTaper(a.tapers, p[closing ? n - 2 : leg].id, p[closing ? 1 : leg + 1].id);
    };
    struct Joint { double lo, mid, hi; size_t before, after; }; // where its curve begins and ends, and its two legs
    std::vector<Joint> joints;
    if (a.closed && !seam) joints.push_back({0, 0, 0, n - 2, 0});
    double st = 0;                                              // the same steps as Make, so stations match exactly
    stake::P cur = p.front();
    for (size_t i = 1; i + 1 < n && i - 1 < a.bends.size(); ++i) {
        const align::Bend& b = a.bends[i - 1];
        const bool arc = (b.st == align::Ok || b.st == align::Reduced) && b.R > 0 && b.delta > 0;
        const auto& to = arc ? b.pc : p[i];
        const double L = std::hypot(to.x - cur.x, to.z - cur.z);
        if (L > 1e-6) st += L;
        const double len = arc ? b.R * b.delta : 0;
        joints.push_back({st, st + len * .5, st + len, i - 1, i});
        st += len;
        cur = arc ? b.pt : p[i];
    }
    const size_t m = joints.size();
    if (!m) return;
    // Neighbouring points. An open road's first and last leg run to its ends.
    auto prevMid = [&](size_t j) { return j ? joints[j - 1].mid : a.closed ? joints[m - 1].mid - s.total : 0.; };
    auto prevHi = [&](size_t j) { return j ? joints[j - 1].hi : a.closed ? joints[m - 1].hi - s.total : 0.; };
    auto nextMid = [&](size_t j) { return j + 1 < m ? joints[j + 1].mid : a.closed ? joints[0].mid + s.total : s.total; };
    auto nextLo = [&](size_t j) { return j + 1 < m ? joints[j + 1].lo : a.closed ? joints[0].lo + s.total : s.total; };
    struct Change { bool active = false, chosen = false; double from = 0, to = 0; };
    std::vector<Change> change(m);
    auto entry = [&](size_t j) { return std::max(0., taper(joints[j].after)); };
    auto exit = [&](size_t j) { return std::max(0., -taper(joints[j].before)); };
    for (size_t j = 0; j < m; ++j) {
        const auto& q = joints[j];
        auto& c = change[j];
        c.active = !same(legs[q.before], legs[q.after]);
        c.chosen = entry(j) > 0 || exit(j) > 0;
        const bool arc = q.hi > q.lo;
        c.from = arc ? q.lo : q.lo - std::min(2., (q.lo - prevHi(j)) * .5);
        c.to = arc ? q.hi : q.hi + std::min(2., (nextLo(j) - q.hi) * .5);
    }
    std::vector<WidthPoint> knots;
    auto knot = [&](double at, const Width& w) {
        if (!knots.empty()) at = std::max(at, knots.back().first);
        knots.push_back({at, w.total, w.shift});
    };
    bool any = false;
    for (size_t j = 0; j < m; ++j) {
        const auto& c = change[j];
        if (!c.active) continue;
        const auto& q = joints[j];
        const Width &from = legs[q.before], &to = legs[q.after];
        const Width mean{(from.total + to.total) * .5, (from.shift + to.shift) * .5};
        if (!c.chosen) {
            knot(c.from, from);
            if (q.hi == q.lo) knot(q.mid, mean);
            knot(c.to, to);
            continue;
        }
        any = true;
        const double in = entry(j), out = exit(j);
        const size_t before = j ? j - 1 : m - 1, after = j + 1 < m ? j + 1 : 0;
        const double lap = j ? 0 : s.total, lapNext = j + 1 < m ? 0 : s.total;
        // The other point only takes room on this leg when its own ease is still in place.
        double lo = prevMid(j), hi = nextMid(j);
        if ((j || a.closed) && change[before].active && !change[before].chosen) lo = change[before].to - lap;
        if ((j + 1 < m || a.closed) && change[after].active && !change[after].chosen) hi = change[after].from + lapNext;
        if (out > 0) knot(q.mid - std::min(out, q.mid - lo), from);
        knot(q.mid, in > 0 && out > 0 ? mean : in > 0 ? from : to);
        if (in > 0) knot(q.mid + std::min(in, hi - q.mid), to);
    }
    if (!any) return;
    if (a.closed) {                                            // the same changes one lap either side of the seam
        std::vector<WidthPoint> laps;
        for (double lap : {-s.total, 0., s.total})
            for (auto k : knots) { k.first += lap; laps.push_back(k); }
        knots.swap(laps);
    }
    auto at = [&](double station) -> Width {
        const auto next = std::upper_bound(knots.begin(), knots.end(), station,
            [](double x, const WidthPoint& k) { return x < k.first; });
        if (next == knots.begin()) return {next->second, next->shift};
        const auto& k = *std::prev(next);
        if (next == knots.end() || !(next->first > k.first)) return {k.second, k.shift};
        const double t = (station - k.first) / (next->first - k.first);
        return {std::lerp(k.second, next->second, t), std::lerp(k.shift, next->shift, t)};
    };
    // Edge snapping reads one straight or arc at a time, so every element boundary keeps a point of its own.
    std::vector<double> stations;
    for (const auto& e : s.el) stations.push_back(e.s0);
    stations.push_back(s.total);
    const size_t fixed = stations.size();
    for (const auto& k : knots) {
        if (!(k.first > 0 && k.first < s.total)) continue;
        const auto end = stations.begin() + fixed;
        const auto nearest = std::lower_bound(stations.begin(), end, k.first - 1e-7);
        if (nearest == end || *nearest > k.first + 1e-7) stations.push_back(k.first);
    }
    std::sort(stations.begin(), stations.end());
    s.widths.clear();
    for (double x : stations) {
        if (!s.widths.empty() && x - s.widths.back().first <= 1e-9) continue;
        const Width w = at(x);
        s.widths.push_back({x, w.total, w.shift});
    }
}
// bankPct(bend): the bank in % the player chose for that bend (or the default); runoff in m; onTan 0..1.
// runoffFor (may be empty): a curve's own runoff in m from its bank (c.e, fraction) and radius (c.R), instead of
// the one `runoff` for every curve (the "bank runoff m = 0" auto rule, AutoRunoff)
inline Surface Make(const align::Alignment& a, const std::function<double(const align::Bend&)>& bankPct, double runoff, double onTan = 1.0,
                    const std::function<double(const Curve&)>& runoffFor = nullptr, const std::vector<Width>& legWidths = {}) {
    Surface s; s.area = a.area; s.feature = a.feature; s.closed = a.closed;
    s.tieStart = a.tieStart; s.tieEnd = a.tieEnd;
    s.rough=a.rough;
    s.crown = ValidCrown(a.crown) ? a.crown / 100.0 : 0.0;
    s.runoff = std::isfinite(runoff) ? std::clamp(runoff, 0.0, 500.0) : 20.0;
    s.onTan = std::isfinite(onTan) ? std::clamp(onTan, 0.0, 1.0) : 1.0;
    const auto& p = a.pts;
    if (p.size() < 2) return s;
    const bool variableWidth = legWidths.size() == p.size() - 1;
    double st = 0;
    auto widthPoint = [&](double station, const Width& width) {
        if (!s.widths.empty() && s.widths.back().first == station) s.widths.pop_back();
        s.widths.push_back({station, width.total, width.shift});
    };
    auto mix = [](const Width& from, const Width& to, double t) {
        return Width{std::lerp(from.total, to.total, t), std::lerp(from.shift, to.shift, t)};
    };
    auto mean = [](const Width& from, const Width& to) {
        return Width{(from.total + to.total) * .5, (from.shift + to.shift) * .5};
    };
    auto curved = [](const align::Bend& b) {
        return (b.st == align::Ok || b.st == align::Reduced) && b.R > 0 && b.delta > 0;
    };
    auto lineWidths = [&](size_t leg, double L, bool taperStart, bool taperEnd) {
        // The virtual seam splits a single tangent. Size both tapers on
        // the whole straight stretch, then sample only this fragment.
        const Width width = legWidths[leg];
        double before = 0, after = 0;
        size_t first = leg, last = leg;
        if (a.closed && !a.bends.empty() && legWidths.size() > 2 && legWidths.front() == legWidths.back()) {
            if (leg == 0) {
                first = legWidths.size() - 1;
                const auto& b = a.bends.back();
                taperStart = !curved(b);
                const auto& from = taperStart ? b.pi : b.pt;
                before = std::hypot(p.back().x - from.x, p.back().z - from.z);
            } else if (leg + 1 == legWidths.size()) {
                last = 0;
                const auto& b = a.bends.front();
                taperEnd = !curved(b);
                const auto& to = taperEnd ? b.pi : b.pc;
                after = std::hypot(to.x - p.front().x, to.z - p.front().z);
            }
        }
        const Width startWidth = taperStart ? mean(legWidths[first - 1], width) : width;
        const Width endWidth = taperEnd ? mean(width, legWidths[last + 1]) : width;
        const double length = before + L + after;
        const double taper = std::min(2., length * .5);
        auto value = [&](double d) {
            if (d < taper) return mix(startWidth, width, d / taper);
            if (d > length - taper) return mix(endWidth, width, (length - d) / taper);
            return width;
        };
        widthPoint(st, value(before));
        auto interior = [&](double d) {
            if (d > before && d < before + L) widthPoint(st + (d - before), width);
        };
        if (!(startWidth == width)) interior(taper);
        if (!(endWidth == width)) interior(length - taper);
        widthPoint(st + L, value(before + L));
    };
    auto line = [&](const stake::P& A, const stake::P& B, size_t owner, size_t leg, bool taperStart, bool taperEnd) {
        const double L = std::hypot(B.x - A.x, B.z - A.z);
        if (!(L > 1e-6)) return;
        El e; e.endBend = owner; e.leg = leg; e.s0 = st; e.len = L; e.ax = A.x; e.az = A.z; e.ay = A.y; e.bx = B.x; e.bz = B.z; e.by = B.y;
        e.tx = (B.x - A.x) / L; e.tz = (B.z - A.z) / L;
        if (variableWidth) lineWidths(leg, L, taperStart, taperEnd);
        s.el.push_back(e); st += L;
    };
    stake::P cur = p.front();
    bool taperStart = false;
    for (size_t i = 1; i + 1 < p.size() && i - 1 < a.bends.size(); i++) {
        const align::Bend& b = a.bends[i - 1];
        if (curved(b)) {
            line(cur, b.pc, i - 1, i - 1, taperStart, false);
            El e; e.arc = true; e.s0 = st; e.len = b.R * b.delta; e.cx = b.cx; e.cz = b.cz; e.R = b.R; e.delta = b.delta;
            e.turn = b.turn; e.a0 = std::atan2(b.pc.z - b.cz, b.pc.x - b.cx); e.yPC = b.pc.y; e.yPT = b.pt.y; e.bend = e.endBend = i - 1;
            s.el.push_back(e);
            Curve c; c.sPC = st; c.sPT = st + e.len; c.turn = b.turn; c.bend = i - 1; c.R = b.R;
            c.e = bankPct ? CleanPct(bankPct(b)) : 0.0; c.len = s.runoff;
            if (runoffFor) { const double L = runoffFor(c); c.len = std::isfinite(L) ? std::clamp(L, 0.0, 500.0) : s.runoff; }
            c.sLevelIn = c.sPC - s.onTan * c.len; c.sFullIn = c.sPC + (1 - s.onTan) * c.len;
            c.sFullOut = c.sPT - (1 - s.onTan) * c.len; c.sLevelOut = c.sPT + s.onTan * c.len;
            s.e = std::max(s.e, c.e);
            if (variableWidth) {
                // When the arc starts on a straight width change, keep
                // the midpoint width already emitted by the approach.
                if (s.widths.empty() || s.widths.back().first != st) widthPoint(st, legWidths[i - 1]);
                widthPoint(st + e.len, legWidths[i]);
            }
            s.cv.push_back(c); st += e.len;
            cur = b.pt;
            taperStart = false;
        } else { line(cur, p[i], i - 1, i - 1, taperStart, true); cur = p[i]; taperStart = true; }
    }
    // The first bend starts at its PC (or the first stick for a straight tie).
    // The last bend ends at its PT (or the last stick), before the final tangent.
    if (a.tieStart && !a.bends.empty() && !s.el.empty() && !s.el.front().arc)
        s.roadStart = s.el.front().len;
    s.roadEnd = st;
    line(cur, p.back(), size_t(-1), p.size() - 2, taperStart, false);
    if (!a.tieEnd) s.roadEnd = st;
    if (!s.el.empty() && !a.closed) {                         // a loop has no ends to run on past
        if (!s.el.front().arc) s.el.front().openStart = true;
        if (!s.el.back().arc) s.el.back().openEnd = true;
    }
    s.total = st;
    if (variableWidth) FitTapers(s, a, legWidths);
    EaseBankTransitions(s);
    if (!a.falls.empty()) FitFalls(s,a);
    return s;
}
// every curve the same bank (default angle converted to percent)
inline Surface Make(const align::Alignment& a, double bankPct, double runoff, double onTan = 1.0) {
    return Make(a, [bankPct](const align::Bend&) { return bankPct; }, runoff, onTan);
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

inline Where Project(const Surface& s, size_t i, double x, double z) {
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
        return w;
}

// The nearest part of the centreline to (x, z).
inline double RoughLift(const Surface& s,double st);
inline bool Locate(const Surface& s, double x, double z, Where* out) {
    bool any = false; Where best; best.d = 1e300;
    for (size_t i = 0; i < s.el.size(); i++) {
        const auto w = Project(s,i,x,z);
        if (w.d < best.d) { best = w; any = true; }
    }
    if (any && out) { best.base += GradeOffset(s, best.s);
        if (s.rough) best.base+=RoughLift(s,best.s);
        *out = best; }
    return any;
}

inline double StationGap(const Surface& s, double a, double b) {
    const double gap = std::abs(a-b);
    return s.closed && s.total>0 ? std::abs(std::remainder(gap,s.total)) : gap;
}

// the cross-slope at station s: rise per metre toward the left of travel (outside of a curve high). full (may be
// null) gets the bank of the curve that governs there, so |q| / full is the share of full bank.
// Between two curves whose run-offs overlap (a short tangent) the slope goes straight from one curve's hold to the
// next one's: reverse curves pass through level on the way, curves turning the same way stay banked.
// A loop (s.closed): the last curve one lap back and the first one lap on take part too, so the slope runs on across
// the seam (station 0 = total) without a step (Gemini r2 #26).
inline Curve ShiftedBy(Curve c, double d) {
    c.sPC += d; c.sPT += d; c.sLevelIn += d; c.sFullIn += d; c.sFullOut += d; c.sLevelOut += d;
    return c;
}
// the curve holding its bank at st, else the one held last before st and the next after it
struct Beside {
    const Curve *held = nullptr, *prev = nullptr, *next = nullptr;
    Curve lap[2];
    Beside(const Beside&) = delete;
    Beside(const Surface& s, double st) {
        const bool wrap = s.closed && s.total > 0;
        const size_t n = s.cv.size(), m = wrap ? n + 2 : n;
        if (!n) return;
        if (wrap) { lap[0] = ShiftedBy(s.cv.back(), -s.total); lap[1] = ShiftedBy(s.cv.front(), s.total); }
        for (size_t k = 0; k < m; k++) {
            const Curve& c = !wrap ? s.cv[k] : k == 0 ? lap[0] : k == n + 1 ? lap[1] : s.cv[k - 1];
            double a, b, q; Hold(c, &a, &b, &q);
            if (st >= a && st <= b) { held = &c; return; }
            if (b < st) prev = &c;
            else if (!next && a > st) next = &c;
        }
    }
};
// the bank alone: a crowned road's lanes have their own slopes (Lanes)
inline double CurveCross(const Surface& s, double st, double* full = nullptr) {
    if (full) *full = 0;
    if (!(s.e > 0) || s.cv.empty()) return 0;
    const Beside by(s, st);
    if (by.held) {
        double a, b, q; Hold(*by.held, &a, &b, &q);
        if (full) *full = by.held->e;
        return q;
    }
    const Curve *pi = by.prev, *ni = by.next;
    double pa = 0, pb = 0, pq = 0, na = 0, nb = 0, nq = 0;
    if (pi) Hold(*pi, &pa, &pb, &pq);
    if (ni) Hold(*ni, &na, &nb, &nq);
    if (pi && ni && pi->sLevelOut > ni->sLevelIn && na > pb) {  // run-offs overlap: straight from one hold to the next
        const double q = pq + (nq - pq) * (st - pb) / (na - pb);
        if (full) *full = pi->turn == ni->turn ? std::max(pi->e, ni->e) : q * -pi->turn > 0 ? pi->e : ni->e;
        return q;
    }
    double q = 0, most = 0;
    for (const Curve* c : {pi, ni}) {                           // else the run-in / run-out of the nearer curves
        if (!c || !(c->e > 0)) continue;
        const double w = Share(*c, st);
        if (!(w > 0)) continue;
        q += -c->turn * c->e * w;
        if (c->e * w > most) { most = c->e * w; if (full) *full = c->e; }
    }
    return q;
}

// how far before a bend's level station its outside lane starts to roll up from the crown, at the bank's own rate
inline double CrownRunout(const Curve& c, double crown) {
    return c.len > 1e-3 && c.e > 0 ? c.len * crown / std::max(c.e, crown) : 0;
}
// the lanes with only curve c acting
inline Lanes Rolled(const Curve& c, double st, double crown) {
    double outside = -crown;                                    // rise per metre away from the turn's centre, outside lane
    if (c.e > 0) {
        const double in = std::min(st - c.sLevelIn, c.sLevelOut - st), runout = CrownRunout(c, crown);
        if (!(c.len > 1e-3)) { if (st >= c.sPC && st <= c.sPT) outside = c.e; }
        else outside = in >= 0 ? c.e * std::min(1.0, in / c.len) : -crown * std::min(1.0, -in / runout);
    }
    const double inside = std::max(crown, outside);
    return c.turn < 0 ? Lanes{outside, inside} : Lanes{-inside, -outside};
}
// Two bends on a crowned road with no room for the crown between them: the lanes roll straight from one hold to the
// next. *t is how far along st is.
inline bool CrownJoin(const Surface& s, const Curve* p, const Curve* n, double st, double* t) {
    if (!p || !n || !(p->sLevelOut + CrownRunout(*p, s.crown) > n->sLevelIn - CrownRunout(*n, s.crown))) return false;
    double pa, pb, na, nb, q; Hold(*p, &pa, &pb, &q); Hold(*n, &na, &nb, &q);
    if (!(na > pb)) return false;
    *t = (st - pb) / (na - pb);
    return true;
}
inline Lanes NaturalLanes(const Surface& s, double st) {
    if (!(s.crown > 0)) { const double q = CurveCross(s, st); return {q, q}; }
    const Lanes level{-s.crown, s.crown};
    if (!(s.e > 0) || s.cv.empty()) return level;
    const Beside by(s, st);
    auto hold = [&](const Curve& c) { return Rolled(c, (c.sPC + c.sPT) * 0.5, s.crown); };
    if (by.held) return hold(*by.held);
    const Curve *p = by.prev, *n = by.next;
    const double out = p ? p->sLevelOut + CrownRunout(*p, s.crown) : -1e300, in = n ? n->sLevelIn - CrownRunout(*n, s.crown) : 1e300;
    if (double t; CrownJoin(s, p, n, st, &t)) {
        const Lanes a = hold(*p), b = hold(*n);
        return {std::lerp(a.left, b.left, t), std::lerp(a.right, b.right, t)};
    }
    return p && st < out ? Rolled(*p, st, s.crown) : n && st > in ? Rolled(*n, st, s.crown) : level;
}
// Fit only on actual tangents. A bend, its runoff and the crown runout
// take priority over a straight. Keep the loop seam inside the same leg.
inline void FitFalls(Surface& s,const align::Alignment& a) {
    const auto& p=a.pts;
    for (const auto& leg:a.falls) s.skippedFalls.push_back(leg.first);
    for (const auto& e:s.el) {
        if (e.arc || e.leg+1>=p.size()) continue;
        const bool seam=a.closed && (e.leg==0 || e.leg+2==p.size());
        const uint32_t from=p[seam ? p.size()-2 : e.leg].id, to=p[seam ? 1 : e.leg+1].id;
        const auto value=stake::LegFall(a.falls,from,to);
        if (value.mode==stake::FallMode::Automatic) continue;
        double lo=std::max(e.s0,s.roadStart), hi=std::min(e.s0+e.len,s.roadEnd);
        auto reserve=[&](const Curve& c,double lap) {
            if (c.e<=0) return;
            const double extra=CrownRunout(c,s.crown);
            if (c.sPT+lap<=e.s0+1e-7) lo=std::max(lo,c.sLevelOut+extra+lap);
            if (c.sPC+lap>=e.s0+e.len-1e-7) hi=std::min(hi,c.sLevelIn-extra+lap);
        };
        for (const auto& c:s.cv) {
            reserve(c,0);
            if (s.closed) { reserve(c,-s.total); reserve(c,s.total); }
        }
        if (hi-lo<=1e-6) continue;
        s.falls.push_back({lo,hi,value});
        std::erase(s.skippedFalls,std::pair<uint32_t,uint32_t>(std::minmax(from,to)));
        s.legCrown |= value.mode==stake::FallMode::Crown;
    }
    // Adjacent overrides meet at the same half-way section. Ease only
    // inside the edited tangent, shortening both ramps before they overlap.
    for (size_t i=0;i<s.falls.size();++i) {
        auto& f=s.falls[i];
        const auto& prev=i ? s.falls[i-1] : s.falls.back();
        const auto& next=i+1<s.falls.size() ? s.falls[i+1] : s.falls.front();
        if ((i || s.closed) && std::abs(f.start+(i?0:s.total)-prev.end)<1e-7) f.before=prev.value;
        if ((i+1<s.falls.size() || s.closed) && std::abs(f.end-next.start-(i+1<s.falls.size()?0:s.total))<1e-7) f.after=next.value;
        const double length=std::min(5.,(f.end-f.start)*.5);
        if ((s.closed || f.start>1e-7) && f.before!=f.value) f.easeIn=length;
        if ((s.closed || f.end<s.total-1e-7) && f.after!=f.value) f.easeOut=length;
    }
}
inline Lanes FallLanes(stake::Fall f) {
    const double q=f.pct*.01;
    switch (f.mode) {
        case stake::FallMode::Crown: return {-q,q};
        // Positive offset is the driver's right (north is -z, see SeenSides).
        case stake::FallMode::Right: return {-q,-q};
        case stake::FallMode::Left: return {q,q};
        default: return {};
    }
}
inline const FallBand* FallAt(const Surface& s,double st) {
    if (s.falls.empty()) return nullptr;
    const auto it=std::lower_bound(s.falls.begin(),s.falls.end(),st,[](const FallBand& f,double at){return f.end<at;});
    return it!=s.falls.end() && st>=it->start ? &*it : nullptr;
}
inline Lanes FinishLanes(const Surface& s,double st) {
    const auto* f=FallAt(s,st);
    if (!f) return NaturalLanes(s,st);
    const auto target=FallLanes(f->value);
    const bool enter=st<f->start+f->easeIn;
    if (!enter && st<=f->end-f->easeOut) return target;
    const auto other=enter ? f->before : f->after;
    const bool automatic=other.mode==stake::FallMode::Automatic;
    const Lanes to=automatic ? NaturalLanes(s,enter?f->start:f->end) : FallLanes(other);
    const double t=std::clamp(enter ? (st-f->start)/f->easeIn : (f->end-st)/f->easeOut,0.,1.);
    const double w=(automatic?1.:.5)*(1-t*t*(3-2*t));
    return {std::lerp(target.left,to.left,w),std::lerp(target.right,to.right,w)};
}
inline double Cross(const Surface& s,double st,double* full=nullptr) {
    const auto* f=FallAt(s,st);
    if (!f) {
        // Rough follows the finish where it rolls straight through two bends.
        // Running the bank out to level there would add a hump and lift.
        if (s.rough && s.crown>0 && s.e>0) {
            const Beside by(s,st);
            double t;
            if (!by.held && CrownJoin(s,by.prev,by.next,st,&t)) {
                double a,b,from,to;
                Hold(*by.prev,&a,&b,&from);Hold(*by.next,&a,&b,&to);
                const double q=from+(to-from)*t;
                if (full) *full=by.prev->turn==by.next->turn ? std::max(by.prev->e,by.next->e) : q*-by.prev->turn>0 ? by.prev->e : by.next->e;
                return q;
            }
        }
        return CurveCross(s,st,full);
    }
    const auto q=FinishLanes(s,st);
    const double plane=(q.left+q.right)*.5;
    if (full) *full=std::max(std::abs(plane),f->value.pct*.01);
    return plane;
}
// At a station the finished top is piecewise linear. The largest
// difference from the bank plane occurs at an edge or the survey line.
// Always measure against the finished design, never the last working pass.
inline double RoughLift(const Surface& s,double st) {
    if (!s.rough || !(s.crown>0 || s.legCrown)) return 0;
    const auto finish=FinishLanes(s,st);
    const double q=Cross(s,st);
    const auto w=SidesAt(s,st,s.designWidth);
    return std::max({0.,(finish.left-q)*w.Left(),(q-finish.right)*w.Right()});
}
inline Lanes LanesAt(const Surface& s,double st) {
    if (!s.rough) return FinishLanes(s,st);
    const double q=Cross(s,st);
    return {q,q};
}
// the height above the survey line, off metres to the left of it
inline double Rise(const Surface& s, double st, double off) { return LanesAt(s, st).On(off) * off; }

// the design height at (x, z)
inline bool Height(const Surface& s, double x, double z, double* h, Where* where = nullptr) {
    Where w;
    if (!Locate(s, x, z, &w)) return false;
    double off = w.off;
    if (s.halfWidth > 0) {
        const Width sides = SidesAt(s, w.s, 0);
        off = std::clamp(off, -std::max(s.halfWidth, sides.Right()), std::max(s.halfWidth, sides.Left()));
    }
    const double v = w.base + Rise(s, w.s, off);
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

struct Edge { double x = 0, z = 0, y = 0; };

// A cursor stays with one surface during a station sweep. Exact boundaries
// belong to the preceding element, including when a caller seeks back to one.
class StationCursor {
public:
    explicit StationCursor(const Surface& surface) : s(surface) {}
    size_t ElementIndex() const { return i; }

    bool At(double st, double* x, double* z, double* y, double* tx, double* tz);
    bool Edges(double st, double half, Edge* L, Edge* R, double* q = nullptr);

private:
    const Surface& s;
    size_t i = 0;
};

// The centreline at station st (past the ends along the end tangents): place, height, direction of travel.
inline bool StationCursor::At(double st, double* x, double* z, double* y, double* tx, double* tz) {
    if (s.el.empty()) return false;
    auto end = [&](size_t index) { return s.el[index].s0 + s.el[index].len; };
    if (i && !(st > end(i - 1))) i = 0;
    while (i + 1 < s.el.size() && st > end(i)) ++i;
    const El& e = s.el[i];
    double u = st - e.s0;
    if (!e.arc) {
        *x = e.ax + e.tx * u; *z = e.az + e.tz * u; *y = e.ay + (e.by - e.ay) * u / e.len; *tx = e.tx; *tz = e.tz;
    } else {
        double phi = std::clamp(u / e.R, 0.0, e.delta);
        ArcAt(e, phi, x, z, tx, tz); *y = e.yPC + (e.yPT - e.yPC) * phi / e.delta;
    }
    *y += GradeOffset(s, st);
    if (s.rough) *y+=RoughLift(s,st);
    return true;
}

inline bool At(const Surface& s, double st, double* x, double* z, double* y, double* tx, double* tz) {
    return StationCursor(s).At(st, x, z, y, tx, tz);
}

// for drawings: ticks on the high side along a curve and its run-in / run-out, every `every` m. Each tick is the
// centreline point, the unit direction to the high side and the share of the full bank there (0..1).
struct Tick { double x, z, y, hx, hz, f; };
inline std::vector<Tick> Ticks(const Surface& s, double every) {
    std::vector<Tick> out;
    if (!(s.e > 0) || s.cv.empty() || !(every > 0.05)) return out;
    double lo = 1e300, hi = -1e300;
    for (auto& c : s.cv) if (c.e > 0) { lo = std::min(lo, c.sLevelIn); hi = std::max(hi, c.sLevelOut); }
    if (s.closed && s.total > 0) { lo = 0; hi = std::nextafter(s.total, 0.0); }
    else { lo = std::max(lo, s.roadStart); hi = std::min(hi, s.roadEnd); }
    for (double st = lo; s.closed ? st < s.total : st <= hi + 1e-9; st += every) {
        double full = 0;
        const double q = Cross(s, st, &full);
        if (std::fabs(q) < 1e-6 || !(full > 0)) continue;
        Tick t; double tx, tz;
        if (!At(s, st, &t.x, &t.z, &t.y, &tx, &tz)) continue;
        const double sg = q > 0 ? 1 : -1;                         // q > 0: the left (n) side is high
        t.hx = -tz * sg; t.hz = tx * sg; t.f = std::min(1.0, std::fabs(q) / full);
        out.push_back(t);
    }
    return out;
}

// the road's two edges at station st, `half` m either side of the centreline at the design height: left (of
// travel) and right. A one-sided width there moves both edges sideways, so pass half the full width.
// q gets the bank there (may be null)
inline bool StationCursor::Edges(double st, double half, Edge* L, Edge* R, double* q) {
    double x, z, y, tx, tz;
    if (!At(st, &x, &z, &y, &tx, &tz)) return false;
    const double c = Cross(s, st), nx = -tz, nz = tx, shift = SidesAt(s, st, 0).shift;
    const double left = half + shift, right = half - shift;
    const Lanes lanes = s.Ridge() ? LanesAt(s, st) : Lanes{c, c};   // a side can be negative: past the survey line
    L->x = x + nx * left; L->z = z + nz * left; L->y = y + lanes.On(left) * left;
    R->x = x - nx * right; R->z = z - nz * right; R->y = y - lanes.On(-right) * right;
    if (q) *q = c;
    return true;
}

inline bool Edges(const Surface& s, double st, double half, Edge* L, Edge* R, double* q = nullptr) {
    return StationCursor(s).Edges(st, half, L, R, q);
}

// a point across the road at station st: t = 0 at the left edge, 1 at the right, straight between them on a road that
// is level or banked, and over the crown on one that has it
inline bool Across(const Surface& s, double st, double half, double t, Edge* out) {
    Edge l, r;
    if (!Edges(s, st, half, &l, &r)) return false;
    *out = {std::lerp(l.x, r.x, t), std::lerp(l.z, r.z, t), std::lerp(l.y, r.y, t)};
    if (s.Ridge()) {
        double x, z, y, tx, tz;
        if (!At(s, st, &x, &z, &y, &tx, &tz)) return false;
        out->y = y + Rise(s, st, half + SidesAt(s, st, 0).shift - 2 * half * t);
    }
    return true;
}
// where the lanes meet, for drawing a crowned road as two strips: its share of the way from the left edge
inline double LaneLine(const Surface& s, double st, double half) {
    return std::clamp((half + SidesAt(s, st, 0).shift) / (2 * half), 0.0, 1.0);
}

// the stretch of road a curve's bank covers (runoff in, curve, runoff out), within the road's ends
inline bool Span(const Surface& s, const Curve& c, double* lo, double* hi) {
    *lo = std::max(s.roadStart, c.sLevelIn); *hi = std::min(s.roadEnd, c.sLevelOut);
    return c.e > 0 && *hi > *lo;
}

}  // namespace bank
