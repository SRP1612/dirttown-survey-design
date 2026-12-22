// Swept path of a vehicle or combination along a road the player drew. Read only: nothing here edits a design.
// Plan view, forward travel, no tyre slip or load overhang. Conventions and limits in dev/research/lowboy.md.
#pragma once
#include "stakeout.h"
#include "turn.h"
#include <array>

namespace rig {
// World points are game x, z. In a section's own frame x is forward and z is to its right.
struct Point {
    double x = 0, z = 0;
    Point operator+(Point q) const { return {x + q.x, z + q.z}; }
    Point operator-(Point q) const { return {x - q.x, z - q.z}; }
    Point operator*(double d) const { return {x * d, z * d}; }
    double Len() const { return std::hypot(x, z); }
    double Heading() const { return std::atan2(z, x); }
    Point Right() const { return {-z, x}; }               // map north is -z, so +z is right of +x
    double Dot(Point q) const { return x * q.x + z * q.z; }
    double Cross(Point q) const { return x * q.z - z * q.x; }
};
inline Point Unit(double a) { return {std::cos(a), std::sin(a)}; }
inline double Delta(double a, double b) { return std::remainder(a - b, 2 * turn::kPi); }
constexpr double kDeg = turn::kPi / 180;

// One rigid piece. Positions along it share any origin. Each piece is pulled at its pivot and its axle group follows.
struct Section {
    std::vector<Point> hull;                             // convex plan outline
    std::vector<double> axles;
    double tyre = 0;                                     // centreline to the outer tyre edge
    double pivot = 0, axle = 0, next = 0;                // pulled at, mean of the trailing axles, pulls the next piece at
    double limit = 0;                                    // yaw limit at the pivot in degrees, 0 = unknown
    double Span() const { return pivot - axle; }
    double Front() const { double v = -1e9; for (auto p : hull) v = std::max(v, p.x); return v; }
    double Back() const { double v = 1e9; for (auto p : hull) v = std::min(v, p.x); return v; }
    double Half() const { double v = 0; for (auto p : hull) v = std::max(v, std::fabs(p.z)); return v; }
};
enum class Steer { None, Front, Hinge, Tracks };         // None: a trailer
constexpr size_t kMaxSections = 6;
struct Rig {
    std::vector<Section> sec;
    size_t tow = 1;                                      // how many leading sections belong to the driven vehicle
    Steer steer = Steer::Front;
    double lock = 0;                                     // degrees, 0 = unknown
    bool Ok() const { return !sec.empty() && sec.size() <= kMaxSections && tow && tow <= sec.size(); }
};

struct Pose {
    Point front;                                         // the first section's pivot, kept on the road
    std::array<double, kMaxSections> h{};
};
// Origin of section i, and its pivot
inline Point Pivot(const Rig& r, const Pose& p, size_t i) {
    Point at = p.front;
    for (size_t j = 0; j < i; ++j) at = at + Unit(p.h[j]) * (r.sec[j].next - r.sec[j].pivot);
    return at;
}
inline Point On(const Rig& r, const Pose& p, size_t i, Point local) {
    const Point u = Unit(p.h[i]);
    return Pivot(r, p, i) + u * (local.x - r.sec[i].pivot) + u.Right() * local.z;
}
inline Point Group(const Rig& r, const Pose& p, size_t i) { return On(r, p, i, {r.sec[i].axle, 0}); }
inline double Length(const Rig& r) {                     // bumper to tail with everything in line
    double front = -1e9, back = 1e9, at = 0;
    for (const auto& s : r.sec) {
        front = std::max(front, at + s.Front() - s.pivot);
        back = std::min(back, at + s.Back() - s.pivot);
        at += s.next - s.pivot;
    }
    return front - back;
}
inline double Width(const Rig& r) { double w = 0; for (const auto& s : r.sec) w = std::max(w, 2 * s.Half()); return w; }

// No lateral motion at the trailing axle: d(heading) = lateral pivot travel / span. Midpoint integration.
inline double Follow(double heading, Point travel, double span) {
    const double mid = heading + Unit(heading).Cross(travel) / (2 * span);
    return heading + Unit(mid).Cross(travel) / span;
}
inline void Advance(const Rig& r, Pose& p, Point front) {
    const Pose old = p;
    p.front = front;
    for (size_t i = 0; i < r.sec.size(); ++i) {
        const Point travel = Pivot(r, p, i) - Pivot(r, old, i);
        if (r.sec[i].Span() > 0.05) p.h[i] = Follow(p.h[i], travel, r.sec[i].Span());
        else if (travel.Len() > 1e-9) p.h[i] = travel.Heading();   // its own axle is the pivot: it points where it rolls
    }
}

struct Hit {
    const std::vector<stake::P>* road = nullptr;
    bool loop = false;
    size_t segment = 0;
    Point at{};
    double distance = 0;
};
inline Point XY(const stake::P& p) { return {p.x, p.z}; }
inline void Nearest(Hit& hit, Point cursor, const std::vector<stake::P>& road, bool loop, double within) {
    if (road.size() < 2) return;
    for (size_t i = 0; i < road.size() - (loop ? 0 : 1); ++i) {
        const Point a = XY(road[i]), d = XY(road[(i + 1) % road.size()]) - a, v = cursor - a;
        const double n = d.Dot(d);
        if (!(n > 1e-8)) continue;
        const Point at = a + d * std::clamp(v.Dot(d) / n, 0., 1.);
        const double r = (at - cursor).Len();
        if (r < within && (!hit.road || r < hit.distance)) hit = {&road, loop, i, at, r};
    }
}

// Walk to either side of the cursor. Limit both distance and vertex work on very dense loops.
inline std::vector<Point> Walk(const Hit& h, bool backwards, double remaining) {
    const auto& path = *h.road;
    size_t i = backwards ? h.segment : (h.segment + 1) % path.size();
    std::vector<Point> out{h.at};
    for (size_t count = 0; count < 2048 && remaining > 0; ++count) {
        const Point end = XY(path[i]), d = end - out.back();
        const double n = d.Len();
        if (!std::isfinite(n)) break;
        if (n > 1e-7) {
            if (n >= remaining) { out.push_back(out.back() + d * (remaining / n)); break; }
            out.push_back(end);
            remaining -= n;
        }
        if (!h.loop && (backwards ? i == 0 : i + 1 == path.size())) break;
        i = (i + (backwards ? path.size() - 1 : 1)) % path.size();
    }
    return out;
}

constexpr double kSettle = 180, kWindow = 30, kStep = 0.20;
struct Sample {
    Pose pose;
    double s = 0;                                        // distance driven from the start of the approach
    bool overLock = false, folded = false;
};
// The room every outline used while passing one metre of road, measured from the followed line. Both are >= 0.
struct Room {
    double s = 0, left = 0, right = 0;
    Point at, side;                                      // a point on the line and the unit vector to its right
};
struct Trace {
    std::vector<Sample> samples;
    size_t here = 0, first = 0, last = 0;                // the cursor, and the range that is drawn
    std::vector<Room> room;
    double cutIn = 0;                                    // last axle group's distance from the line, + = right of it
    bool overLock = false, folded = false;               // anywhere in the drawn range
    const Room* Here() const {
        const Room* best = nullptr;
        for (const auto& r : room) if (!best || std::fabs(r.s - samples[here].s) < std::fabs(best->s - samples[here].s)) best = &r;
        return best;
    }
};
// Distance along and to the right of the driven line for a point that should be near station `guess`.
// Only descends locally, so another leg of a hairpin or a crossing cannot claim the point.
struct Along { double s, side; bool before, after; };
inline Along Project(const std::vector<Sample>& path, Point q, double guess) {
    const auto it = std::lower_bound(path.begin(), path.end(), guess, [](const Sample& a, double s) { return a.s < s; });
    size_t j = std::min<size_t>(it - path.begin(), path.size() - 1);
    auto away = [&](size_t i) { return (path[i].pose.front - q).Len(); };
    double best = away(j);
    for (size_t step : {16, 4, 1}) for (;;) {
        const size_t lo = j >= step ? j - step : 0, hi = std::min(j + step, path.size() - 1);
        const double a = away(lo), b = away(hi);
        if (std::min(a, b) >= best) break;
        j = a < b ? lo : hi; best = std::min(a, b);
    }
    Along out{path[j].s, 0, false, false};
    double nearest = 1e18;
    for (size_t i = j ? j - 1 : 0; i <= j && i + 1 < path.size(); ++i) {
        const Point a = path[i].pose.front, d = path[i+1].pose.front - a, v = q - a;
        const double n = d.Len();
        if (!(n > 1e-9)) continue;
        const double t = v.Dot(d) / (n * n), u = std::clamp(t, 0., 1.), r = (v - d * u).Len();
        if (r >= nearest) continue;
        nearest = r;
        const double side = d.Cross(v) / n;
        out = {path[i].s + u * n, side, i == 0 && t < 0, i + 2 == path.size() && t > 1};
        // Outside a corner the closest point is the vertex. Keep the full distance to it.
        if (!out.before && !out.after) out.side = std::copysign(r, side);
    }
    return out;
}
inline Trace Simulate(const Rig& r, const Hit& h, bool flip) {
    Trace t;
    if (!h.road || !r.Ok()) return t;
    const double length = Length(r);
    auto path = Walk(h, !flip, kSettle);                  // settle from a straight approach before drawing
    const auto after = Walk(h, flip, kWindow + length);   // the tail still has to clear the end of the drawn range
    if (path.size() + after.size() < 3) return t;
    std::reverse(path.begin(), path.end());
    const size_t target = path.size() - 1;
    path.insert(path.end(), after.begin() + 1, after.end());
    Pose p{path[0]};
    p.h.fill((path[1] - path[0]).Heading());
    t.samples.push_back({p});
    double s = 0;
    for (size_t i = 1; i < path.size(); ++i) {
        const Point a = path[i-1], d = path[i] - a;
        const int steps = std::max(1, int(std::ceil(d.Len() / kStep)));
        const double heading = d.Heading();
        for (int j = 1; j <= steps; ++j) {
            bool over = r.steer == Steer::Front && r.lock > 0 && std::fabs(Delta(heading, p.h[0])) > r.lock * kDeg;
            Advance(r, p, a + d * (double(j) / steps));
            over |= r.steer == Steer::Hinge && r.lock > 0 && r.sec.size() > 1 && std::fabs(Delta(p.h[0], p.h[1])) > r.lock * kDeg;
            bool folded = false;
            for (size_t k = r.tow; k < r.sec.size(); ++k)
                folded |= std::fabs(Delta(p.h[k-1], p.h[k])) >= (r.sec[k].limit > 0 ? r.sec[k].limit : 90) * kDeg;
            t.samples.push_back({p, s + d.Len() * j / steps, over, folded});
        }
        s += d.Len();
        if (i == target) t.here = t.samples.size() - 1;
    }
    const double at = t.samples[t.here].s, from = std::max(0., at - kWindow), to = std::min(s, at + kWindow);
    t.first = t.here; t.last = t.here;
    while (t.first && t.samples[t.first-1].s >= from) --t.first;
    while (t.last + 1 < t.samples.size() && t.samples[t.last+1].s <= to) ++t.last;
    for (size_t i = t.first; i <= t.last; ++i) { t.overLock |= t.samples[i].overLock; t.folded |= t.samples[i].folded; }

    const size_t rear = r.sec.size() - 1;
    const Point group = Group(r, t.samples[t.here].pose, rear);
    double behind = 0;
    for (size_t i = 0; i < rear; ++i) behind += r.sec[i].pivot - r.sec[i].next;
    t.cutIn = Project(t.samples, group, at - behind - r.sec[rear].Span()).side;

    // Outline points close enough together that a long flat side cannot slip past the inside of a bend.
    struct Mark { size_t section; Point local; double ahead; };
    std::vector<Mark> marks;
    double ahead = 0;
    for (size_t i = 0; i < r.sec.size(); ++i) {
        const auto& hull = r.sec[i].hull;
        for (size_t j = 0; j < hull.size(); ++j) {
            const Point a = hull[j], d = hull[(j+1) % hull.size()] - a;
            const int n = std::max(1, int(std::ceil(d.Len() / 0.7)));
            for (int k = 0; k < n; ++k) {
                const Point q = a + d * (double(k) / n);
                marks.push_back({i, q, ahead + q.x - r.sec[i].pivot});
            }
        }
        ahead += r.sec[i].next - r.sec[i].pivot;
    }
    const size_t bins = std::max<size_t>(1, size_t(to - from + 1e-6));   // the last one takes any remainder
    t.room.resize(bins);
    for (size_t i = 0, j = t.first; i < bins; ++i) {
        const double want = std::min(to, from + i + 0.5);
        while (j < t.last && t.samples[j].s < want) ++j;
        const size_t b = std::max<size_t>(j, 1);
        const Point d = t.samples[b].pose.front - t.samples[b-1].pose.front;
        t.room[i] = {t.samples[j].s, 0, 0, t.samples[j].pose.front, Unit(d.Heading()).Right()};
    }
    double next = -1;
    for (const auto& sample : t.samples) {
        if (sample.s < from - 12 || sample.s < next) continue;
        next = sample.s + 0.5;
        for (const auto& m : marks) {
            const double guess = sample.s + m.ahead;
            if (guess < from - 8 || guess > to + 8) continue;
            const auto a = Project(t.samples, On(r, sample.pose, m.section, m.local), guess);
            if (a.before || a.after || a.s < from || a.s > to) continue;
            auto& room = t.room[std::min(bins - 1, size_t(a.s - from))];
            room.right = std::max(room.right, a.side);
            room.left = std::max(room.left, -a.side);
        }
    }
    return t;
}
} // namespace rig
