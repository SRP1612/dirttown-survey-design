// Resolve authored connections outside the vehicle tick. Each fitted fork
// owns copies of the two surfaces, so later edits cannot change a live run.
#pragma once
#include "independent.h"
#include "junction.h"
#include "pad_transition.h"

namespace independent {

struct RoadSettings {
    double width = 6, radius = 15, bankPct = 0;
    double spacing = 5, runoff = 20, onTan = 1, speed = 0, maxBank = 8;
    double gradeRadius = 30, gradeLength = 6;
    bool autoTransition = true;
};

inline align::Alignment RoadAlignment(const stake::Feature& road, size_t fi, const RoadSettings& opt,
                                      const align::Tie& start = {}, const align::Tie& end = {}) {
    return align::Build(road,fi,[&](const stake::P& p){ return p.r > 0 ? p.r : opt.radius; },
                        opt.spacing,2,start,end,kTolerance);
}

inline bank::Surface RoadSurface(const align::Alignment& a, const RoadSettings& opt,
                                 const bank::RoadWidths& widths = {}) {
    std::vector<double> legs;
    const double base = bank::LegWidth(widths,a.area,0,0,opt.width);
    const auto& pts = a.pts;
    for (size_t i = 1; i < pts.size(); ++i)
        legs.push_back(bank::LegWidth(widths,a.area,pts[i-1].id,pts[i].id,base));
    if (a.closed && legs.size() > 1)
        legs.front() = legs.back() = bank::LegWidth(widths,a.area,pts[1].id,pts[pts.size()-2].id,base);
    else if (legs.size() > 1) {
        if (!pts.front().id) legs.front() = legs[1];
        if (!pts.back().id) legs.back() = legs[legs.size()-2];
    }
    if (std::all_of(legs.begin(),legs.end(),[&](double w){ return w == opt.width; })) legs.clear();
    auto pct = [&](const align::Bend& b) {
        if (b.pi.b >= 0) return b.pi.b;
        return opt.speed > 0 ? bank::AutoPct(opt.speed,b.R,opt.maxBank) : opt.bankPct;
    };
    auto runoff = [&](const bank::Curve& c) {
        const double width = c.bend+1 < legs.size() ? std::max(legs[c.bend],legs[c.bend+1]) : opt.width;
        return opt.autoTransition ? std::max(opt.runoff,bank::AutoRunoff(width,c.e,opt.speed)) : 0.;
    };
    auto s = bank::Make(a,pct,opt.autoTransition ? opt.runoff : 0.,opt.onTan,runoff,legs);
    bank::SmoothGrades(s,opt.gradeRadius,opt.gradeLength,[&](size_t i){
        const auto& p = a.bends[i].pi;
        return bank::GradeChoice{p.grade,p.gradeRadius};
    });
    return s;
}

// The caller supplies a validated project. Never infer an approach from
// proximity or feature order. At a square T the branch needs no virtual leg.
inline bool FitFork(const Project& p, const ForkLink& link, const RoadSettings& opt,
                    junction::Fork* out, std::string* error = nullptr) {
    ForkRef ref;
    if (!ResolveFork(p,link,ref,error)) return false;
    auto aligned = [&](size_t fi) {
        align::Tie start, end;
        auto use = [&](const ForkRef& r) {
            if (r.branch == fi) (r.atEnd ? end : start) = r.tangent;
        };
        for (const auto& other : p.forks) {
            ForkRef r;
            if (other.tip != link.tip && ResolveFork(p,other,r)) use(r);
        }
        use(ref);
        return RoadAlignment(p.features[fi],fi,opt,start,end);
    };
    auto main = aligned(ref.main), branch = aligned(ref.branch);
    return junction::Build({RoadSurface(main,opt,p.widths),opt.width},{RoadSurface(branch,opt,p.widths),opt.width},
                           {ref.atEnd,link.length,link.gradeLimit},out,error);
}

inline bool FitPad(const Project& p, const PadLink& link, const RoadSettings& opt,
                   junction::PadTransition* out, std::string* error = nullptr, double maxEdge = stake::g_padMaxEdge) {
    PadRef r;
    if (!ResolvePad(p,link,r,error)) return false;
    auto pad = p.features[r.pad];
    ShapeProjectPad(pad, maxEdge);
    const auto road = RoadAlignment(p.features[r.road],r.road,opt);
    return junction::BuildPad({RoadSurface(road,opt,p.widths),opt.width},std::move(pad),
                              {r.atEnd,link.length,link.gradeLimit},out,error);
}

} // namespace independent
