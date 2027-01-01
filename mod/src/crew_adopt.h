// crew_adopt.h - copies one shared element into a project of its own. The source is never changed.
// AppendProject gives the copy fresh IDs. The caller checks who may copy and that the source is current.
#pragma once
#include "crew_points.h"
namespace crew {

enum class Adopt { Ok, Gone, Locked, Joined, Settings, PadLimit, Invalid };

// The same ground surface, however its width or bank was chosen.
inline bool SameFit(const bank::Surface& a, const bank::Surface& b) {
    constexpr double tol = 1e-6;
    if (a.el != b.el || a.grades.size() != b.grades.size() || a.closed != b.closed || a.rough != b.rough ||
        a.total != b.total || a.roadStart != b.roadStart || a.roadEnd != b.roadEnd) return false;
    for (size_t i = 0; i < a.grades.size(); ++i) {
        const auto &u = a.grades[i], &v = b.grades[i];
        if (u.station != v.station || u.change != v.change || std::abs(u.half-v.half) > tol) return false;
    }
    const auto same = [&](double st) {
        const auto u = bank::SidesAt(a,st,a.designWidth), v = bank::SidesAt(b,st,b.designWidth);
        if (std::abs(u.total-v.total) > tol || std::abs(u.shift-v.shift) > tol) return false;
        for (double off : {-u.Right(),-u.Right()/2,u.Left()/2,u.Left()})
            if (std::abs(bank::Rise(a,st,off)-bank::Rise(b,st,off)) > tol) return false;
        return true;
    };
    for (const auto* s : {&a,&b}) for (const auto& c : s->cv)
        for (double st : {c.sLevelIn,c.sFullIn,c.sPC,c.sPT,c.sFullOut,c.sLevelOut})
            if (!same(std::clamp(st,0.,a.total))) return false;
    const int steps = int(std::clamp(a.total/.25,1.,20000.));
    for (int i = 0; i <= steps; ++i) if (!same(a.total*i/steps)) return false;
    return true;
}

// element is the owner's own ID. slot is free in the destination. The owner's defaults become the element's own
// values where the two projects differ. Anything that would still change its shape is refused.
inline Adopt CopyElement(const Shared& s, uint32_t element, int slot, const independent::RoadSettings& mine,
                         double padLimit, independent::Project& out) {
    const auto& p = s.project;
    const auto it = std::find_if(p.features.begin(),p.features.end(),[&](const auto& f) { return f.elementId == element; });
    if (it == p.features.end()) return Adopt::Gone;
    if (p.locks.contains(element)) return Adopt::Locked; // the exchange removes locks, so this only sees one that arrives
    const auto& from = *it;
    const auto has = [&](uint32_t id) {
        return std::any_of(from.pts.begin(),from.pts.end(),[&](const auto& q) { return q.id == id; });
    };
    for (const auto& l : p.forks) if (has(l.main) || has(l.tip)) return Adopt::Joined;
    for (const auto& l : p.pads) if (l.pad == element || has(l.tip)) return Adopt::Joined;

    independent::Project one;
    one.nextId = p.nextId;
    one.nextElementId = p.nextElementId;
    one.features.push_back(from);
    auto& f = one.features.front();
    f.area = slot;
    for (const auto& [key,w] : p.widths) if (const auto [area,a,b] = key; area == from.area)
        one.widths.emplace(bank::RoadWidthKey(slot,a,b),w);
    if (from.pad) {
        if (!from.shapedPad && s.trim != padLimit) for (double limit : {s.trim,padLimit}) {
            auto shape = from;
            independent::ShapeProjectPad(shape,limit);
            if (stake::Trimmed(shape)) return Adopt::PadLimit;
        }
    } else if (from.pts.size() > 1) {
        const auto& theirs = s.settings;
        const auto base = bank::RoadWidthKey(slot,0,0);
        if (theirs.width != mine.width && !one.widths.contains(base)) one.widths.emplace(base,bank::Width{theirs.width});
        const auto fit = independent::RoadAlignment(from,0,theirs);
        const auto bankOf = [](const independent::RoadSettings& o, double R) {
            return o.speed > 0 ? bank::AutoPct(o.speed,R,o.maxBank) : o.bankPct;
        };
        for (const auto& b : fit.bends) {
            const auto q = std::find_if(f.pts.begin(),f.pts.end(),[&](const auto& v) { return v.id == b.pi.id; });
            if (q == f.pts.end()) continue;
            if (!(q->r > 0) && theirs.radius != mine.radius) q->r = theirs.radius;
            if (q->b < 0) if (const double pct = bankOf(theirs,b.R); pct != bankOf(mine,b.R)) q->b = pct;
            if (q->grade < 0 && q->gradeRadius < 0 && theirs.gradeRadius != mine.gradeRadius) q->gradeRadius = theirs.gradeRadius;
        }
        if (!independent::Validate(one)) return Adopt::Invalid;
        if (!SameFit(independent::RoadSurface(fit,theirs,p.widths),
                     independent::RoadSurface(independent::RoadAlignment(f,0,mine),mine,one.widths))) return Adopt::Settings;
    }
    if (!independent::Validate(one)) return Adopt::Invalid;
    out = std::move(one);
    return Adopt::Ok;
}

} // namespace crew
