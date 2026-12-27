#pragma once
#include "selection.h"
#include "design_tools.h"

namespace roadtools {
using selection::StickRef;
struct Run {
    const stake::Feature* road = nullptr;
    size_t first = 0;
    std::vector<double> heights;
};

// Numbered link order is independent of click order and game storage order.
inline std::string Plan(const stake::Design& d, const std::vector<StickRef>& refs, unsigned locked,
                        double pct, Run& out, bool project = false) {
    out = {};
    if (refs.size() < 2 || !refs.front().Ok()) return "Select two or more road sticks.";
    const int a = refs.front().area;
    if (!project && a >= 8) return "Select a Game stakes road.";
    if (!project && ((locked >> a) & 1)) return "Unlock the road first.";
    if (!std::isfinite(pct)) return "Enter a finite grade in percent.";
    for (const auto& f : d.f) if (f.area == a && !f.pad && !f.unlinked && !f.closed) {
        size_t first = 0;
        while (first < f.pts.size() && !selection::Has(refs, {a, f.pts[first].id})) ++first;
        if (first >= f.pts.size()) continue;
        if (refs.size() > f.pts.size() - first) return "Select consecutive sticks on one open road.";
        double run = 0;
        for (size_t i = first; i < first + refs.size(); ++i) {
            const auto& p = f.pts[i];
            if (!p.id || !selection::Has(refs, {a, p.id})) return "Select consecutive sticks on one open road.";
            if (i > first) {
                const auto& prev = f.pts[i-1];
                const double len = std::hypot(p.x-prev.x, p.z-prev.z);
                if (!(len > 0)) return "Invalid road segment.";
                run += len;
            }
            double y = f.pts[first].y + run * (pct / 100);
            if (!std::isfinite(y) || std::abs(y) >= 10000) return "Grade puts a height outside the game limits.";
            out.heights.push_back(y);
        }
        out.road = &f; out.first = first;
        return {};
    }
    return "Select consecutive sticks on one open road.";
}

inline std::string Branch(const stake::Design& d, const Run& r, double t, double gapM, dtools::PlantPoint& point) {
    if (!std::isfinite(t) || t <= 0 || t >= 1) return "Choose a spot between two sticks.";
    const auto& a = r.road->pts[r.first];
    const auto& b = r.road->pts[r.first+1];
    point = {a.x+(b.x-a.x)*t, a.z+(b.z-a.z)*t, a.y+(b.y-a.y)*t};
    std::vector<gap::Pt> others;
    for (const auto& f : d.f) for (const auto& p : f.pts) others.push_back({p.x,p.z});
    return dtools::SpacingWhy(others, {}, gapM > 0 ? gapM : gap::kDefault, point.x, point.z);
}

inline std::string SplitWhy(const Run& r, bool manual = false) {
    if (manual) return "Split needs automatic links. Manual path is on.";
    const auto& p = r.road->pts;
    const size_t cut = r.first + 1;
    if (cut < 2 || p.size()-cut < 2) return "Leave at least two sticks on each side.";
    auto linked = [](std::vector<stake::P> part) {
        const auto order = stake::GameRoadOrder(part);
        for (size_t i = 0; i < order.size(); ++i)
            if (order[i] != (order.front() == 0 ? i : order.size()-1-i)) return false;
        return true;
    };
    if (!linked({p.begin(), p.begin()+cut}) || !linked({p.begin()+cut, p.end()}))
        return "The game would change the road links.";
    return {};
}

// One leg of a road, found by the IDs of its ends. from comes before to in road order.
struct Leg {
    const stake::Feature* road = nullptr;
    size_t feature = 0, from = 0, to = 0;
    explicit operator bool() const { return road != nullptr; }
    StickRef From() const { return {road->area, road->pts[from].id}; }
    StickRef To() const { return {road->area, road->pts[to].id}; }
    bool Has(size_t point) const { return point == from || point == to; }
};
inline size_t LegCount(const stake::Feature& f) {
    const size_t n = f.pts.size();
    return f.pad || f.unlinked || n < 2 ? 0 : f.closed && n > 2 ? n : n - 1;
}
// Empty when either end is gone, they are no longer neighbours or their order changed.
inline Leg FindLeg(const stake::Design& d, const StickRef& a, const StickRef& b) {
    if (!a.Ok() || !b.Ok() || a.area != b.area || a.id == b.id) return {};
    for (size_t fi = 0; fi < d.f.size(); ++fi) {
        const auto& f = d.f[fi];
        if (f.area != a.area) continue;
        for (size_t i = 0; i < LegCount(f); ++i) {
            const size_t next = (i + 1) % f.pts.size();
            if (f.pts[i].id == a.id && f.pts[next].id == b.id) return {&f, fi, i, next};
        }
    }
    return {};
}
// The leg to show for a point: the wanted one while it still meets this point, else the one ahead, else the one behind.
inline Leg LegAt(const stake::Design& d, size_t feature, size_t point, const std::vector<StickRef>& wanted) {
    if (feature >= d.f.size()) return {};
    const auto& f = d.f[feature];
    const size_t legs = LegCount(f), n = f.pts.size();
    if (!legs || point >= n) return {};
    if (wanted.size() == 2)
        if (const Leg leg = FindLeg(d, wanted[0], wanted[1]); leg && leg.feature == feature && leg.Has(point)) return leg;
    if (point < legs) return {&f, feature, point, (point + 1) % n};
    return {&f, feature, point - 1, point};
}
inline bool SamePlace(const stake::P& now, const dtools::PlantPoint& was) {
    return std::hypot(now.x - was.x, now.z - was.z) < 0.005 && std::abs(now.y - was.y) < 0.005;
}
// Where a new point goes at t along a leg. Returns the reason it cannot, as Shift+click on a road does.
inline std::string InsertSpot(const stake::Design& d, const Leg& leg, double t, double gapM, bool project, dtools::PlantPoint& point) {
    if (!leg || !std::isfinite(t) || t <= 0 || t >= 1)
        return project ? "Choose a spot between two points." : "Choose a spot between two sticks.";
    const auto& a = leg.road->pts[leg.from];
    const auto& b = leg.road->pts[leg.to];
    point = {a.x+(b.x-a.x)*t, a.z+(b.z-a.z)*t, a.y+(b.y-a.y)*t};
    if (!project)
        if (auto why = dtools::CapacityWhy(size_t(dtools::SticksIn(d, leg.road->area)), 0); !why.empty()) return why;
    const double gap = project ? dtools::kPointTolerance : gapM > 0 ? gapM : gap::kDefault;
    return dtools::SpacingWhy(dtools::SpacingPoints(d, leg.road->area, project), {}, gap, point.x, point.z);
}
// Distance along sampled points (x, z, chain) nearest to a spot on the map.
template<class Sample>
inline double ChainNear(const std::vector<Sample>& line, double x, double z) {
    double best = 1e300, chain = std::numeric_limits<double>::quiet_NaN();
    for (size_t i = 1; i < line.size(); ++i) {
        const auto& a = line[i-1];
        const auto& b = line[i];
        const double dx = b.x-a.x, dz = b.z-a.z, len = dx*dx + dz*dz;
        const double t = len > 0 ? std::clamp(((x-a.x)*dx + (z-a.z)*dz) / len, 0.0, 1.0) : 0;
        const double off = std::hypot(x-a.x-dx*t, z-a.z-dz*t);
        if (off < best) { best = off; chain = a.chain + (b.chain-a.chain)*t; }
    }
    return chain;
}
} // namespace roadtools
