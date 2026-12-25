// road_target.h - the proposed road under a point, or nearest to it (#55, #56).
//
// "To road surface" keeps a point's plan position and takes the height of the road it sits on: the fitted
// centreline's grade and the bank across, at the point's own offset, as the design surface (bank.h) and the map
// draw it. Only the road's own footprint counts: within its local width on that side (bank::HalfAt), between its physical
// ends, never the side slopes. Where roads overlap (a fork, a pad transition, a crossing) the projection's own owner
// of that spot wins, so the snap agrees with the contours and quantities; otherwise the nearest centreline.
// "To road centre" moves a point onto the nearest centreline at its height there.
// Roads come from edgesnap::Roads (curved ones as their surface, the rest as straight legs, level across); the
// caller leaves out the point's own feature and any hidden road. Pure maths: tested by tests/road_target_test.cpp.
#pragma once
#include "edgesnap.h"
#include <functional>
#include <limits>
#include <vector>

namespace roadtarget {

struct Hit {
    bool ok = false;
    size_t feature = 0;           // the road's index in the design
    double s = 0, off = 0;        // station along it, offset to the left of travel
    double half = 0;              // from the centreline to its edge on that side
    double x = 0, z = 0, y = 0;   // the target: the point itself (surface) or the centreline foot (centre); its height
    double d = 0;                 // plan distance to the centreline
    int roads = 0;                // how many roads hold the point (surface): over 1 is an overlap
};
// a feature's proposed height at (x, z) where the projection has its own (a fork, a pad transition); false: use the surface
using HeightFn = std::function<bool(size_t feature, double x, double z, double* y)>;

// where (x, z) falls on road s: its nearest centreline part, and whether that is inside the road
inline bool Place(const bank::Surface& s, double fallbackHalf, double x, double z, bank::Where* w, double* half, bool* inside) {
    if (!bank::Locate(s, x, z, w)) return false;
    *half = std::max(s.halfWidth, bank::HalfAt(s, w->s, 2 * fallbackHalf, w->off));
    // Outside an internal corner the nearest foot is the vertex. Use radial distance
    // there, including the seam of a loop. Only physical ends cut the road square.
    const double along = (x - w->fx) * w->tx + (z - w->fz) * w->tz;
    const double lo = s.roadStart, hi = s.roadEnd > 0 ? s.roadEnd : s.total;
    const bool beyond = !s.closed && ((w->s <= lo + 1e-6 && along <= -1e-3) ||
                                      (w->s >= hi - 1e-6 && along >= 1e-3));
    *inside = !beyond && w->d <= *half + 1e-6 && w->s >= lo - 1e-6 && w->s <= hi + 1e-6;
    return true;
}

inline bool HeightAt(const bank::Surface& s, const HeightFn& own, double x, double z, double* y) {
    if (own && own(s.feature, x, z, y) && std::isfinite(*y)) return true;
    return bank::Height(s, x, z, y);
}

// the road whose surface holds (x, z); owner: the projection's choice there (SIZE_MAX: none)
inline Hit Surface(const std::vector<bank::Surface>& roads, double fallbackHalf, double x, double z,
                   size_t owner = SIZE_MAX, const HeightFn& own = nullptr) {
    Hit best; best.d = std::numeric_limits<double>::infinity();
    int count = 0;
    for (const auto& s : roads) {
        bank::Where w; double half; bool inside;
        if (!Place(s, fallbackHalf, x, z, &w, &half, &inside) || !inside) continue;
        double y;
        if (!HeightAt(s, own, x, z, &y)) continue;
        ++count;
        const bool owns = s.feature == owner, bestOwns = best.ok && best.feature == owner;
        if (best.ok && (bestOwns || (!owns && w.d >= best.d))) continue;
        best.ok = true; best.feature = s.feature; best.s = w.s; best.off = w.off; best.half = half;
        best.x = x; best.z = z; best.y = y; best.d = w.d;
    }
    best.roads = count;
    return best;
}

// the nearest centreline within reach m: the foot and the road's height there
inline Hit Centre(const std::vector<bank::Surface>& roads, double fallbackHalf, double x, double z, double reach,
                  const HeightFn& own = nullptr) {
    Hit best; best.d = reach;
    for (const auto& s : roads) {
        bank::Where w; double half; bool inside;
        if (!Place(s, fallbackHalf, x, z, &w, &half, &inside) || w.d > best.d) continue;
        const double lo = s.roadStart, hi = s.roadEnd > 0 ? s.roadEnd : s.total;
        if (w.s < lo - 1e-6 || w.s > hi + 1e-6) continue;                 // a virtual approach is not the road
        double y;
        if (!HeightAt(s, own, w.fx, w.fz, &y)) continue;
        best.ok = true; best.feature = s.feature; best.s = w.s; best.off = 0; best.half = half;
        best.x = w.fx; best.z = w.fz; best.y = y; best.d = w.d; best.roads = 1;
    }
    return best;
}

}  // namespace roadtarget
