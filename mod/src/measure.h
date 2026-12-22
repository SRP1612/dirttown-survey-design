// Map ruler. All distances are horizontal metres in the design's X/Z plane.
#pragma once
#include "align.h"
#include <limits>

namespace measure {

inline bool IsRoad(const stake::Feature& f) {
    return !f.pad && !f.unlinked && f.pts.size() >= 2;
}

// Visit exactly the segments shown on the map. A fitted loop already
// starts and ends at its seam. Only a raw chain needs a closing segment.
template<class Visit>
inline void RoadSegments(const stake::Feature& f, const align::Alignment* a, Visit visit) {
    if (!IsRoad(f)) return;
    const bool fitted = a && a->path.size() >= 2;
    const auto& p = fitted ? a->path : f.pts;
    for (size_t i = 1; i < p.size(); ++i) visit(p[i-1], p[i]);
    if (!fitted && f.closed && p.size() >= 3) visit(p.back(), p.front());
}

inline double RoadLength(const stake::Feature& f, const align::Alignment* a) {
    if (!IsRoad(f)) return 0;
    double length = 0;
    auto line = [&](const stake::P& p, const stake::P& q) {
        length += std::hypot(q.x - p.x, q.z - p.z);
    };
    if (a && a->path.size() >= 2) {
        // The displayed endpoints exclude the virtual approaches on the
        // adjoining roads. Use exact fitted arc lengths between tangents.
        const stake::P* from = &a->path.front();
        for (const auto& b : a->bends) {
            if (align::Curved(b)) {
                line(*from, b.pc);
                length += b.L;
                from = &b.pt;
            } else {
                line(*from, b.pi);
                from = &b.pi;
            }
        }
        line(*from, a->path.back());
    } else RoadSegments(f, nullptr, line);
    return length;
}

inline double RoadDistance(const stake::Feature& f, const align::Alignment* a, double x, double z) {
    double best = std::numeric_limits<double>::infinity();
    RoadSegments(f, a, [&](const stake::P& p, const stake::P& q) {
        const double dx = q.x - p.x, dz = q.z - p.z, len2 = dx*dx + dz*dz;
        if (len2 <= 0) return;
        const double t = std::clamp(((x-p.x)*dx + (z-p.z)*dz) / len2, 0., 1.);
        const double ex = x - p.x - t*dx, ez = z - p.z - t*dz;
        best = std::min(best, ex*ex + ez*ez);
    });
    return std::sqrt(best);
}

} // namespace measure
