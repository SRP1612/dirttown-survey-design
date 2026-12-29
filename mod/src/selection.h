// selection.h - the map's multiple selection and batch edits (pure logic, no game, no ImGui).
//
// A stick is named by (area, id): its native colour or project slot and its stick id (INTERFACES.md
// section 1). Indices (Design order, P::idx) shift after a rebuild or a road re-sort and are only hints.
//
//     selection::Toggle(multi, ref);                    // Ctrl+click
//     selection::Pick(design, x0, z0, x1, z1, &refs);    // box select
//     selection::Prune(multi, design);                   // drop what is gone after a rebuild
//     auto found = selection::Resolve(design, multi);    // refs -> feature / point / game index, in Design order
//     // a batch move: where every stick would land, checked against the sticks NOT in the batch
//     auto plan = selection::PlanMove(found, dx, dz, others, minGap);
//     // in the order plan.order: leading sticks first, so no stick of the batch lands next to one that has not moved yet
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>
#include "gap.h"
#include "stakeout.h"
#include "slot_mask.h"

namespace selection {

struct StickRef {
    int area = -1; uint32_t id = 0;                       // area < 0: none
    bool Ok() const { return area >= 0 && id != 0; } // project slots may exceed the native range
    bool operator==(const StickRef& o) const { return area == o.area && id == o.id; }
    bool operator!=(const StickRef& o) const { return !(*this == o); }
};

struct StickRefHash {
    size_t operator()(const StickRef& r) const {
        const uint64_t key = (uint64_t(uint32_t(r.area)) << 32) | r.id;
        return std::hash<uint64_t>{}(key);
    }
};
using RefSet = std::unordered_set<StickRef, StickRefHash>;

// Membership only. The vector still owns the pick order.
inline RefSet Index(const std::vector<StickRef>& refs) {
    RefSet index;
    if (!refs.empty()) {
        index.reserve(refs.size());
        index.insert(refs.begin(), refs.end());
    }
    return index;
}

inline bool Has(const std::vector<StickRef>& v, const StickRef& r) { return std::find(v.begin(), v.end(), r) != v.end(); }
// Borrow a stable selection for one pass or draw. A handful of picks
// costs less to scan directly than to hash and allocate each frame.
inline constexpr size_t linearLimit = 4;
class Membership {
    const std::vector<StickRef>& refs;
    std::optional<RefSet> index;
public:
    explicit Membership(const std::vector<StickRef>& current) : refs(current) {
        if (refs.size() > linearLimit) index.emplace(Index(refs));
    }
    Membership(std::vector<StickRef>&&) = delete;
    bool contains(StickRef ref) const {
        return index ? index->contains(ref) : Has(refs, ref);
    }
};
// Ctrl+click: add the stick, or take it out when it is in. True when it was added.
inline bool Toggle(std::vector<StickRef>& v, const StickRef& r) {
    if (!r.Ok()) return false;
    const auto it = std::find(v.begin(), v.end(), r);
    if (it != v.end()) { v.erase(it); return false; }
    v.push_back(r);
    return true;
}
inline void Add(std::vector<StickRef>& v, const StickRef& r) { if (r.Ok() && !Has(v, r)) v.push_back(r); }
inline bool Selectable(const stake::Feature& f) {
    return f.area >= 0 && (f.elementId || f.area < 8);
}
// a stick as the design lists it
inline bool RefAt(const stake::Design& d, size_t i, StickRef* out) {
    size_t fi = 0, pi = 0;
    if (!d.At(i, &fi, &pi)) return false;
    *out = {d.f[fi].area, d.f[fi].pts[pi].id};
    return Selectable(d.f[fi]) && out->Ok();
}

// Points closer in plan than this count as one stack (metres).
inline constexpr double stackGap = 0.05;
// An explicit aim wins the first pick even when another post is directly above it.
inline size_t InStack(const stake::Design& d, const stake::P& at, size_t aimed, size_t current, const slots::Mask& hidden) {
    size_t first = size_t(-1), next = size_t(-1);
    bool inStack = false;
    size_t i = 0;
    for (const auto& ft : d.f) {
        if (hidden.Has(ft.area)) { i += ft.pts.size(); continue; }
        for (const auto& q : ft.pts) {
            if (std::hypot(q.x - at.x, q.z - at.z) <= stackGap) {
                if (first == size_t(-1)) first = i;
                if (i == current) inStack = true;
                else if (inStack && next == size_t(-1)) next = i;
            }
            ++i;
        }
    }
    if (!inStack) return aimed;
    return next != size_t(-1) ? next : first;
}

// The design index of the point nearest (x, z), or size_t(-1) with none. Hidden slots are skipped.
// When `current` is already in the nearest stack, the next point of that stack in design order, wrapping:
// repeated presses reach every point of a shared corner.
inline size_t Nearest(const stake::Design& d, double x, double z, size_t current, const slots::Mask& hidden = {}) {
    auto eligible = [&](const stake::Feature& ft) { return ft.area < 0 || !hidden.Has(ft.area); };
    size_t best = size_t(-1), i = 0;
    const stake::P* at = nullptr;
    double bestDistance = INFINITY;
    for (const auto& ft : d.f) {
        if (!eligible(ft)) { i += ft.pts.size(); continue; }
        for (const auto& q : ft.pts) {
            const double distance = std::hypot(q.x - x, q.z - z);
            if (distance < bestDistance) { bestDistance = distance; best = i; at = &q; }
            ++i;
        }
    }
    if (!at) return best;
    return InStack(d, *at, best, current, hidden);
}

// Every selectable point in the box, skipping locked or hidden slots.
inline size_t Pick(const stake::Design& d, double x0, double z0, double x1, double z1, std::vector<StickRef>* out, const slots::Mask& locked = {}) {
    if (x0 > x1) std::swap(x0, x1);
    if (z0 > z1) std::swap(z0, z1);
    auto picked = Index(*out);
    const size_t before = out->size();
    for (const auto& ft : d.f) {
        if (!Selectable(ft) || locked.Has(ft.area)) continue;
        for (const auto& q : ft.pts) {
            if (!q.id || q.x < x0 || q.x > x1 || q.z < z0 || q.z > z1) continue;
            const StickRef ref{ft.area, q.id};
            if (picked.insert(ref).second) out->push_back(ref);
        }
    }
    return out->size() - before;
}

// a ref found in the design
struct Found {
    StickRef ref; size_t feature = 0, point = 0; size_t stake = 0;   // stake: Design order (as Design::At counts)
    int idx = -1;                                         // the game's list index (P::idx), -1 if none
    double x = 0, z = 0, y = 0;
};
// the refs that are in the design, in Design order (a ref whose stick is gone is left out)
inline std::vector<Found> Resolve(const stake::Design& d, const std::vector<StickRef>& refs) {
    std::vector<Found> out;
    if (refs.empty()) return out;
    const Membership index(refs);
    size_t stake = 0;
    for (size_t fi = 0; fi < d.f.size(); fi++) {
        const auto& ft = d.f[fi];
        if (!Selectable(ft)) { stake += ft.pts.size(); continue; }
        for (size_t pi = 0; pi < ft.pts.size(); pi++, stake++) {
            const auto& q = ft.pts[pi];
            const StickRef ref{ft.area, q.id};
            if (!q.id || !index.contains(ref)) continue;
            out.push_back({ref, fi, pi, stake, q.idx, q.x, q.z, q.y});
        }
    }
    return out;
}
// drop refs whose stick is gone. Returns how many.
inline size_t Prune(std::vector<StickRef>& v, const stake::Design& d) {
    if (v.empty()) return 0;
    if (v.size() <= linearLimit) {
        return std::erase_if(v, [&](StickRef ref) {
            for (const auto& ft : d.f) {
                if (!Selectable(ft) || ft.area != ref.area) continue;
                for (const auto& q : ft.pts) if (q.id == ref.id) return false;
            }
            return true;
        });
    }
    auto missing = Index(v);
    slots::Mask areas;
    for (const auto& ref : v) areas.Set(ref.area);
    for (const auto& ft : d.f) {
        if (!Selectable(ft) || !areas.Has(ft.area)) continue;
        for (const auto& q : ft.pts) {
            missing.erase({ft.area, q.id});
            if (missing.empty()) return 0;
        }
    }
    return std::erase_if(v, [&](const StickRef& ref) { return missing.contains(ref); });
}
inline slots::Mask Colours(const std::vector<Found>& f) {
    slots::Mask selected;
    for (const auto& s : f) selected.Set(s.ref.area);
    return selected;
}

// ---- batch move
struct MovePlan {
    bool ok = false;
    std::vector<size_t> order;                            // indices into the batch: the order to move them in
    size_t bad = size_t(-1);                              // refused: the batch member that would land too close ...
    int nearest = -1; double dist = 0;                       // ... to this one of `others`, this far
};
// shift every stick by (dx, dz). Refused (the whole batch, nothing moves) when any lands within minGap of a stick that
// is not in the batch: a rigid move keeps the batch's own spacing, so only the outsiders matter. `others`: every stick
// of all 8 colours that is not in the batch, where it is now. order: leading sticks first (by how far along the move),
// so even a stick that has not moved yet never ends up nearer to a moved one than it was.
inline MovePlan PlanMove(const std::vector<Found>& batch, double dx, double dz, const std::vector<gap::Pt>& others, double minGap) {
    MovePlan p;
    for (size_t i = 0; i < batch.size(); i++) {
        double d = 0;
        const int k = gap::TooClose(others, minGap, batch[i].x + dx, batch[i].z + dz, &d);
        if (k >= 0) { p.bad = i; p.nearest = k; p.dist = d; return p; }
    }
    p.order.resize(batch.size());
    for (size_t i = 0; i < batch.size(); i++) p.order[i] = i;
    std::stable_sort(p.order.begin(), p.order.end(), [&](size_t a, size_t b) {
        return batch[a].x * dx + batch[a].z * dz > batch[b].x * dx + batch[b].z * dz;
    });
    p.ok = true;
    return p;
}

// ---- batch heights
enum class Level { ToFirst, ToMean };
// Resolve() intentionally returns design order for geometry and labels. Keep the
// order in refs separately when an action needs the first point the player picked.
// A stale, hidden or locked ref may be absent from found; skip it rather than
// borrowing an unrelated point's height. The pointer belongs to found.
inline const Found* FirstPicked(const std::vector<Found>& found, const std::vector<StickRef>& refs) {
    for (const auto& ref : refs) {
        const auto it = std::find_if(found.begin(), found.end(), [&](const Found& f) { return f.ref == ref; });
        if (it != found.end()) return &*it;
    }
    return nullptr;
}
// The first point in the supplied batch, or the mean. Resolve() supplies design
// order; use FirstPicked() when the selection's pick order is required.
inline double LevelHeight(const std::vector<Found>& batch, Level how = Level::ToFirst) {
    if (batch.empty()) return 0;
    if (how == Level::ToFirst) return batch.front().y;
    double s = 0; for (const auto& b : batch) s += b.y;
    return s / double(batch.size());
}

// ---- the label of a selection: "R5" for one stick, "5 sticks (Red, Blue)" for several
inline std::string Name(const stake::Design& d, const std::vector<Found>& f) {
    if (f.empty()) return "nothing selected";
    if (d.f[f[0].feature].elementId) {
        const auto& ft = d.f[f.front().feature];
        if (f.size() == 1) {
            const auto& q = ft.pts[f.front().point];
            return ft.Code() + "." + std::to_string(q.n ? q.n : int(f.front().point)+1);
        }
        const auto selected = Colours(f);
        std::string codes;
        for (const auto& feature : d.f) if (selected.Has(feature.area)) {
            if (!codes.empty()) codes += ", ";
            codes += feature.Code();
        }
        return std::to_string(f.size()) + " points (" + codes + ")";
    }
    if (f.size() == 1) {
        const stake::P& q = d.f[f[0].feature].pts[f[0].point];
        char t[48]; snprintf(t, sizeof t, "%s %d", stake::kStickCol[f[0].ref.area & 7], q.n ? q.n : int(f[0].point) + 1);
        return t;
    }
    std::string s = std::to_string(f.size()) + " sticks (";
    const unsigned m = Colours(f).Native(); bool first = true; int c = 0;
    for (int i = 0; i < 8; i++) if (m >> i & 1) c++;
    if (c > 3) return s + std::to_string(c) + " colours)";
    for (int i = 0; i < 8; i++) if (m >> i & 1) { if (!first) s += ", "; s += stake::kStickCol[i]; first = false; }
    return s + ")";
}

}  // namespace selection
