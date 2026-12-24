// A read-only plan of the current design. Borrow the same fitted roads and
// trimmed pad edges as the map, without rebuilding a mesh on the HUD thread.
#pragma once
#include "align.h"
#include "slot_mask.h"
#include <algorithm>
#include <iterator>

namespace minimap {

struct Position {
    bool have;
    double x, z;
    bool headingOk;
    float heading;
    bool Valid() const { return have && std::isfinite(x) && std::isfinite(z); }
};

// Keep the survey slip's scale independent of the editor map and survey radius.
// Each level has a round grid interval in both unit systems.
struct Scale {
    int widthM, gridM, gridFt;
    double GridMetres(bool feet) const { return feet ? gridFt * readout::metresPerFoot : gridM; }
};
class Zoom {
    static constexpr Scale levels[] = {{25,2,10}, {50,5,20}, {100,10,50}, {200,20,100}, {400,50,200},
                                       {1000,100,500}, {2000,200,1000}};
    int index = 2;
public:
    Scale Current() const { return levels[index]; }
    void Step(bool closer, bool farther) {
        if (closer != farther) index = std::clamp(index + (closer ? -1 : 1), 0, int(std::size(levels)) - 1);
    }
};

// A manual Game stakes chain can begin or end on a different chain of the same colour.
inline const stake::P* Anchor(const stake::Design& d, const stake::Feature& f, uint32_t id) {
    if (id) for (const auto& other : d.f) {
        if (&other == &f || other.area != f.area || other.pad || other.unlinked) continue;
        for (const auto& p : other.pts) if (p.id == id) return &p;
    }
    return nullptr;
}

// The visitor returns false when the draw list is full. No per-frame point copies.
template<class Emit>
inline void Lines(const stake::Design& d, const std::vector<align::Alignment>& roads,
                  const slots::Mask& hidden, bool curves, Emit emit) {
    size_t ai = 0; // BuildAlignments emits fitted roads in feature order.
    for (size_t i = 0; i < d.f.size(); ++i) {
        const auto& f = d.f[i];
        if (f.unlinked || f.pts.empty() || hidden.Has(f.area)) continue;
        if (stake::Trimmed(f)) {
            for (auto [a, b] : f.trimmedTop.outline)
                if (size_t(a) < f.pts.size() && size_t(b) < f.pts.size() && !emit(f, f.pts[a], f.pts[b])) return;
            continue;
        }
        while (ai < roads.size() && roads[ai].feature < i) ++ai;
        if (curves && !f.pad && ai < roads.size() && roads[ai].feature == i &&
            roads[ai].area == f.area && roads[ai].path.size() >= 2) {
            const auto& path = roads[ai].path; // includes the loop seam and fitted tie-ins
            for (size_t j = 1; j < path.size(); ++j) if (!emit(f, path[j-1], path[j])) return;
            continue;
        }
        const size_t n = stake::Ring(f);
        for (size_t j = 1; j < n; ++j) if (!emit(f, f.pts[j-1], f.pts[j])) return;
        if (f.pad || f.closed) {
            if (n > 2 && !emit(f, f.pts[n-1], f.pts[0])) return;
        } else {
            if (auto a = Anchor(d, f, f.tieStartId); a && !emit(f, *a, f.pts.front())) return;
            if (auto b = Anchor(d, f, f.tieEndId); b && !emit(f, f.pts.back(), *b)) return;
        }
    }
}

} // namespace minimap
