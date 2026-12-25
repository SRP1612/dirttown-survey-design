// proj.h - the PROPOSED surface for cut / fill: the design as the mod means it, not the game's straight legs.
//
// A road with an alignment (align.h / bank.h: 3+ sticks with a bend, or a tie-in) runs along its curves, not along
// the chords between its sticks: its feature is replaced by points along the curved centreline (every `step` m, and
// closer on arcs), so every footprint test (stake::Elevation, vol::Surface) follows the curve, and its height at a
// point is bank::Height (the curve's grade and its bank across). Pads, and roads with no alignment, stay as they are.
// Feature order and names are kept, so a feature index means the same in the design and in the projection.
// Pure maths: no game calls. Tested by tests/proj_test.cpp.
#pragma once
#include "stakeout.h"
#include "bank.h"
#include "junction.h"
#include "pad_transition.h"
#include <memory>
#include <vector>

namespace proj {

struct Projection {
    stake::Design d;                    // the design, curved roads as dense centrelines
    std::vector<int> bank;              // per feature: index into surf, -1 = none (the design's own surface)
    std::vector<bank::Surface> surf;
    std::vector<std::shared_ptr<const junction::Network>> forks; // indexed by member road
    // Index by road only. A pad can serve multiple independent approaches.
    std::vector<std::shared_ptr<const junction::PadTransition>> pads;
    // Control point boundaries for quantities, in fractional centreline indices.
    // A control at 12.5 splits the segment between projected points 12 and 13.
    std::vector<std::vector<double>> sections;
    // the proposed height of feature f at (x, z) where it has a curved surface; false = use the feature's own
    bool Height(size_t f, double x, double z, double* y) const {
        if (f < pads.size() && pads[f]) return pads[f]->Height(x,z,y);
        if (f < forks.size() && forks[f]) return forks[f]->Height(x,z,y);
        if (f >= bank.size() || bank[f] < 0) return false;
        return bank::Height(surf[size_t(bank[f])], x, z, y);
    }
    bool Curved(size_t f) const { return f < bank.size() && bank[f] >= 0; }
};

// the centreline of a surface as points from its first stick (station 0) to its last (total): every `step` m on
// lines, at most every step / 4 or 0.5 m (whichever is larger) on arcs, and always at each element's ends
inline std::vector<stake::P> Centreline(const bank::Surface& s, double step, bool trim = false, bool localWidth = false,
                                        std::vector<double>* sections = nullptr) {
    std::vector<stake::P> out;
    if (sections) sections->clear();
    if (s.el.empty() || !(s.total > 0)) return out;
    if (!(step > 0.05)) step = 1;
    auto put = [&](double st) {
        double x, z, y, tx, tz;
        if (!bank::At(s, st, &x, &z, &y, &tx, &tz)) return;
        if (!out.empty() && std::hypot(x - out.back().x, z - out.back().z) < 1e-3) return;
        stake::P q{x, z, y};
        if (localWidth) {
            const auto sides = bank::SidesAt(s,st,0);
            q.projectedHalf = sides.total*.5; q.projectedShift = sides.shift;
        }
        out.push_back(q);
    };
    // Match road_strip::ControlStation without changing the sampling grid.
    // At a bend, the incoming tangent and the arc share the same endBend.
    // The arc replaces the tangent's endpoint with its midpoint.
    if (sections && !s.closed) sections->push_back(0);
    for (const auto& e : s.el) {
        const double a = std::max(e.s0, trim ? s.roadStart : 0.0);
        const double b = std::min(e.s0 + e.len, trim && s.roadEnd > 0 ? s.roadEnd : s.total);
        if (b < a) continue;
        const double ds = e.arc ? std::max(step / 4, 0.5) : step;
        const int n = std::max(1, int(std::ceil((b - a) / ds - 1e-9)));
        const size_t start = out.empty() ? 0 : out.size() - 1;
        for (int i = 0; i <= n; i++) put(a + (b - a) * i / n);
        if (sections && !s.closed && !out.empty()) {
            const double end = double(out.size() - 1);
            const double boundary = e.arc ? (start + end) * .5 : end;
            if (e.arc && sections->size() == e.bend + 2) sections->back() = boundary;
            else sections->push_back(boundary);
        }
    }
    if (sections && sections->size() >= 2) {
        // A bend may use the entire last tangent.
        if (s.el.back().arc) sections->push_back(double(out.size() - 1));
        // Virtual junction tangents are not selectable control points.
        if (s.tieStart) sections->erase(sections->begin());
        if (s.tieEnd) sections->pop_back();
    }
    return out;
}

// banks: one surface per alignment, built from the design (bank.h Make); feature: each surface's index in d.f
inline Projection Build(const stake::Design& d, const std::vector<bank::Surface>& banks, double step = 1.0) {
    Projection p;
    p.d = d;
    p.bank.assign(d.f.size(), -1);
    p.sections.resize(d.f.size());
    for (const auto& s : banks) {
        if (s.feature >= d.f.size() || d.f[s.feature].pad || p.bank[s.feature] >= 0) continue;
        auto& cuts = p.sections[s.feature];
        const auto& ft = d.f[s.feature];
        auto pts = Centreline(s, step, false, ft.elementId != 0, &cuts);
        if (pts.size() < 2) continue;
        // Game road anchors are prepended/appended before fitting the alignment.
        if (ft.tieStartId && !cuts.empty()) cuts.erase(cuts.begin());
        if (ft.tieEndId && !cuts.empty()) cuts.pop_back();
        p.bank[s.feature] = int(p.surf.size());
        p.surf.push_back(s);
        p.d.f[s.feature].pts = std::move(pts);
        p.d.f[s.feature].ring = 0;
    }
    return p;
}

// Trim the virtual approach before building footprint queries. Keep the
// fitted heights in the polyline too, for interpolated centreline readouts.
inline void Attach(Projection& p, const std::shared_ptr<const junction::Fork>& fork, double step = 1.) {
    const auto& branch = fork->branch.surface;
    p.forks.resize(p.d.f.size());
    const auto a = p.forks.at(branch.feature), b = p.forks.at(fork->main.surface.feature);
    auto network = std::make_shared<junction::Network>();
    if (a) *network = *a;
    if (b && b != a) for (const auto& other : b->links) network->Add(other);
    network->Add(fork);
    for (const auto* road : network->roads) p.forks.at(road->surface.feature) = network;
    // Rebuild this branch from the common alignment. Include both ends
    // if the opposite end was attached earlier.
    p.sections.resize(p.d.f.size());
    auto pts = Centreline(branch,step,true,true,&p.sections.at(branch.feature));
    for (auto& q : pts) network->Height(q.x,q.z,&q.y);
    p.d.f.at(branch.feature).pts = std::move(pts);
}

inline void Attach(Projection& p, const std::shared_ptr<const junction::PadTransition>& join) {
    const size_t fi = join->road.surface.feature;
    for (auto& q : p.d.f.at(fi).pts) join->Height(q.x,q.z,&q.y);
    p.pads.resize(p.d.f.size());
    p.pads.at(fi) = join;
}

// the proposed design height at (x, z): stake::Elevation's footprint over the projection, bank::Height on curves
inline bool Elevation(const Projection& p, double x, double z, double roadHalf, double* y, std::string* on, size_t* feature = nullptr) {
    if (!stake::Elevation(p.d, x, z, roadHalf, y, on)) return false;
    for (size_t i = 0; i < p.d.f.size(); i++) if (p.d.f[i].name == *on) {
        if (feature) *feature = i;
        double h; if (p.Height(i, x, z, &h) && std::isfinite(h)) *y = h;
        break;
    }
    return true;
}

}  // namespace proj
