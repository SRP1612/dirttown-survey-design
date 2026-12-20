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
} // namespace roadtools
