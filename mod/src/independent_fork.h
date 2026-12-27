// Resolve authored connections outside the vehicle tick. Each fitted fork
// owns copies of the two surfaces, so later edits cannot change a live run.
#pragma once
#include "independent.h"
#include "junction.h"
#include "pad_transition.h"
#include "ramp.h"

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
    std::vector<bank::Width> legs;
    const double base = bank::LegWidth(widths,a.area,0,0,opt.width);
    const auto& pts = a.pts;
    for (size_t i = 1; i < pts.size(); ++i)
        legs.push_back(bank::LegSides(widths,a.area,pts[i-1].id,pts[i].id,base));
    if (a.closed && legs.size() > 1)
        // the closing leg runs from the last point back to the first
        legs.front() = legs.back() = bank::LegSides(widths,a.area,pts[pts.size()-2].id,pts[1].id,base);
    else if (legs.size() > 1) {
        if (!pts.front().id) legs.front() = legs[1];
        if (!pts.back().id) legs.back() = legs[legs.size()-2];
    }
    if (std::all_of(legs.begin(),legs.end(),[&](const auto& w){ return w == opt.width; })) legs.clear();
    auto pct = [&](const align::Bend& b) {
        if (b.pi.b >= 0) return b.pi.b;
        return opt.speed > 0 ? bank::AutoPct(opt.speed,b.R,opt.maxBank) : opt.bankPct;
    };
    auto runoff = [&](const bank::Curve& c) {
        const double width = c.bend+1 < legs.size() ? std::max(legs[c.bend].Reach(),legs[c.bend+1].Reach()) : opt.width;
        return opt.autoTransition ? std::max(opt.runoff,bank::AutoRunoff(width,c.e,opt.speed)) : 0.;
    };
    auto s = bank::Make(a,pct,opt.autoTransition ? opt.runoff : 0.,opt.onTan,runoff,legs);
    s.designWidth=opt.width;
    bank::SmoothGrades(s,opt.gradeRadius,opt.gradeLength,[&](size_t i){
        const auto& p = a.bends[i].pi;
        return bank::GradeChoice{p.grade,p.gradeRadius};
    });
    return s;
}

inline align::Alignment JoinedAlignment(const Project& p, size_t fi, const RoadSettings& opt) {
    align::Tie start, end;
    for (const auto& link : p.forks) {
        ForkRef r;
        if (ResolveFork(p,link,r) && r.branch==fi) (r.atEnd ? end : start)=r.tangent;
    }
    return RoadAlignment(p.features[fi],fi,opt,start,end);
}

struct Continuation {
    stake::P start;
    std::string error;
    bool branch=false, moved=false;
};

inline Continuation ContinueAt(const Project& p, uint32_t element, uint32_t first, uint32_t next,
                               double x, double z, const RoadSettings& opt, bool curves) {
    auto refuse=[](const char* why) { return Continuation{{},why}; };
    const auto it=std::find_if(p.features.begin(),p.features.end(),[&](const auto& f){ return f.elementId==element; });
    if (it==p.features.end() || it->pad || it->closed) return refuse("Choose an open road");
    if (p.locks.contains(element)) return refuse("Unlock the road before continuing");
    const auto& road=*it;
    const int point=ramp::Find(road.pts,first);
    if (point<0 || (next && (size_t(point+1)>=road.pts.size() || road.pts[point+1].id!=next)))
        return refuse("Choose the road point or segment again");
    const auto& q=road.pts[point];
    if (!next && (point==0 || size_t(point+1)==road.pts.size())) {
        if (std::any_of(p.forks.begin(),p.forks.end(),[&](const auto& f){ return f.tip==first; }) ||
            std::any_of(p.pads.begin(),p.pads.end(),[&](const auto& link){ return link.tip==first; }))
            return refuse("That end already has a junction. Choose a segment to branch");
        return {q};
    }
    if (!curves) return refuse("Enable Road curves to preview a branch");
    const auto a=JoinedAlignment(p,size_t(it-p.features.begin()),opt);
    const auto s=RoadSurface(a,opt,p.widths);
    const int at=ramp::Find(a.pts,first);
    if (at<0) return refuse("The road surface is unavailable");
    if (!next) { x=q.x; z=q.z; }
    bank::Where local;
    local.d=std::numeric_limits<double>::infinity();
    for (size_t i=0; i<s.el.size(); ++i) {
        const auto& e=s.el[i];
        const int owner=int(e.arc ? e.bend+1 : e.leg);
        const bool candidate=next ? owner==at || (e.arc && owner==at+1)
                                  : owner==at || (!e.arc && owner==at-1);
        if (!candidate) continue;
        auto w=bank::Project(s,i,x,z);
        if (w.s>=s.roadStart && w.s<=(s.roadEnd>0 ? s.roadEnd : s.total) && w.d<local.d) local=w;
    }
    if (!(local.d<=15)) return refuse("No fitted join nearby. Choose a point on the curved road");
    const bool samePoint=!next && junction::Road::ContainsAt(s,opt.width,local,x,z,0);
    if (!samePoint) { x=local.fx; z=local.fz; }
    bank::Where fit;
    if (!bank::Locate(s,x,z,&fit) || !junction::Road::ContainsAt(s,opt.width,fit,x,z,0) ||
        bank::StationGap(s,fit.s,local.s)>junction::Road::LocalReach(0))
        return refuse("This spot is ambiguous. Choose a clear stretch of the fitted road");
    return {{x,z,fit.base+bank::Rise(s,fit.s,fit.off)},{},true,!samePoint && !next};
}

// The caller supplies a validated project. Never infer an approach from
// proximity or feature order. At a square T the branch needs no virtual leg.
inline bool FitFork(const Project& p, const ForkLink& link, const RoadSettings& opt,
                    junction::Fork* out, std::string* error = nullptr) {
    ForkRef ref;
    if (!ResolveFork(p,link,ref,error)) return false;
    auto main = JoinedAlignment(p,ref.main,opt), branch = JoinedAlignment(p,ref.branch,opt);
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
