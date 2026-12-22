// Local, forward-only Iron Ridge trial. Plan view, no tyre slip or load overhang.
// Dimensions and conventions in dev/research/lowboy.md.
#pragma once
#include "stakeout.h"
#include "turn.h"

namespace lowboy {
constexpr double drive = (0.84 - 0.53) / 2;
constexpr double wheelbase = 7.08 - drive;
constexpr double fifth = 1.10 - drive;                 // ahead of tandem centre
constexpr double axles[] = {9.77 + 2.23, 11.10 + 2.23, 12.50 + 2.23};
constexpr double draw = (axles[0] + axles[1] + axles[2]) / 3;
constexpr double nose = 8.50 - 7.08, tail = 14.66 + 2.23;
constexpr double length = nose + wheelbase - fifth + tail;
constexpr double halfWidth = 2.115;                    // includes outboard fittings

struct Point {
    double x, z;
    Point operator+(Point q) const { return {x + q.x, z + q.z}; }
    Point operator-(Point q) const { return {x - q.x, z - q.z}; }
    Point operator*(double d) const { return {x * d, z * d}; }
    double Len() const { return std::hypot(x, z); }
    double Heading() const { return std::atan2(z, x); }
    Point Left() const { return {-z, x}; }
    double Cross(Point q) const { return x * q.z - z * q.x; }
};
inline Point Unit(double a) { return {std::cos(a), std::sin(a)}; }
inline double Delta(double a, double b) { return std::remainder(a - b, 2 * turn::kPi); }

struct Pose {
    Point front;
    double tractor, trailer;
    Point Pin() const { return front - Unit(tractor) * (wheelbase - fifth); }
    Point Group() const { return Pin() - Unit(trailer) * draw; }
    double Angle() const { return Delta(tractor, trailer); }
};

// No lateral motion at the trailing axle: d(heading) = lateral hitch travel / span.
// Midpoint integration, first at the steer axle, then at the moving fifth wheel.
inline double Follow(double heading, Point travel, double span) {
    const double mid = heading + Unit(heading).Cross(travel) / (2 * span);
    return heading + Unit(mid).Cross(travel) / span;
}
inline void Advance(Pose& p, Point front) {
    const Point old = p.Pin();
    p.tractor = Follow(p.tractor, front - p.front, wheelbase);
    p.front = front;
    p.trailer = Follow(p.trailer, p.Pin() - old, draw);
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
        const double n = d.x * d.x + d.z * d.z;
        if (!(n > 1e-8)) continue;
        const Point at = a + d * std::clamp((v.x * d.x + v.z * d.z) / n, 0., 1.);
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

struct Sample {
    Pose pose;
    bool overLock, folded;
};
struct Trace {
    std::vector<Sample> samples;
    size_t here = 0;
    double offset = 0;   // axle group distance to the traversed centreline, not extra pavement
};
inline Trace Simulate(const Hit& h, bool flip) {
    Trace trace;
    if (!h.road) return trace;
    auto before = Walk(h, !flip, 180);   // settle from a straight approach before drawing the local tracks
    auto after = Walk(h, flip, 30);
    if (before.size() + after.size() < 3) return trace;
    std::reverse(before.begin(), before.end());
    const size_t target = before.size() - 1;
    before.insert(before.end(), after.begin() + 1, after.end());
    const double start = (before[1] - before[0]).Heading();
    Pose p{before[0], start, start};
    trace.samples.push_back({p, false, false});
    for (size_t i = 1; i < before.size(); ++i) {
        const Point a = before[i-1], d = before[i] - a;
        const int steps = std::max(1, int(std::ceil(d.Len() / 0.20)));
        const double heading = d.Heading();
        for (int j = 1; j <= steps; ++j) {
            const bool over = std::fabs(Delta(heading, p.tractor)) > 55 * turn::kPi / 180;
            Advance(p, a + d * (double(j) / steps));
            trace.samples.push_back({p, over, std::fabs(p.Angle()) >= turn::kPi / 2});
        }
        if (i == target) trace.here = trace.samples.size() - 1;
    }
    const Point group = trace.samples[trace.here].pose.Group();
    // Search the nearby approach only. An earlier crossing or a distant start's
    // imaginary extension must not erase the offset on a later bend.
    trace.offset = (group - h.at).Len();
    double distance = 0;
    for (size_t i = target; i && distance < 35; --i) {
        const Point a = before[i-1], d = before[i] - a, q = group - a;
        const double n = d.Len();
        if (!(n > 0)) continue;
        const double t = std::clamp((q.x*d.x + q.z*d.z) / (n*n), std::max(0., 1 - (35-distance)/n), 1.);
        trace.offset = std::min(trace.offset, (q - d*t).Len());
        distance += n;
    }
    if (distance < 35 && !h.loop) {
        const Point entry = Unit(start), v = group - before.front();
        if (v.x * entry.x + v.z * entry.z < 0)
            trace.offset = std::min(trace.offset, std::fabs(entry.Cross(v)));
    }
    return trace;
}
} // namespace lowboy
