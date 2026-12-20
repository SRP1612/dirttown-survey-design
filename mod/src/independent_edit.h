// Commands edit authoring order by ID. Never edit the hull-sorted display copy.
#pragma once
#include "independent_fork.h"
#include "mapview.h"

namespace independent {
using Event = mapview::MapEvent;
using Ref = selection::StickRef;

// PlayerPos drifts by fractions of a micrometre even while standing still.
// Match the editor's existing tolerance for coincident project points.
inline bool SamePosition(const stake::P& p, double x, double z) {
    return std::hypot(p.x - x, p.z - z) < dtools::kPointTolerance;
}

inline Ref At(const stake::Design& d, size_t index) {
    size_t i, j;
    if (!d.At(index, &i, &j)) return {};
    return {d.f[i].area, d.f[i].pts[j].id};
}
inline size_t Index(const stake::Design& d, Ref ref) {
    size_t k = 0;
    for (auto& f : d.f) for (auto& p : f.pts) {
        if (f.area == ref.area && p.id == ref.id) return k;
        ++k;
    }
    return SIZE_MAX;
}
inline stake::Feature* Group(Project& p, int area) {
    for (auto& f : p.features) if (f.area == area) return &f;
    return nullptr;
}
inline size_t InsertAt(const stake::Feature& f, const stake::P& q) {
    size_t at = f.pts.size();
    double best = 1e100;
    for (size_t i = 1; i < f.pts.size(); ++i) {
        const auto &a = f.pts[i-1], &b = f.pts[i];
        const double x = b.x-a.x, z = b.z-a.z;
        const double t = std::clamp(((q.x-a.x)*x+(q.z-a.z)*z)/(x*x+z*z), 0., 1.);
        const double d = std::hypot(q.x-a.x-t*x, q.z-a.z-t*z);
        if (d < best) { best = d; at = i; }
    }
    return at;
}

struct Options : RoadSettings {
    const bank::Surface* road = nullptr;
    double selectedBankPct = -1;
    bool bounds = false;
    double x0 = 0, z0 = 0, x1 = 0, z1 = 0;
};
inline stake::P* Point(Project& p, uint32_t id) {
    for (auto& f : p.features) for (auto& q : f.pts) if (q.id == id) return &q;
    return nullptr;
}
inline bool SyncForks(Project& p, const std::vector<Ref>& refs, std::string& error) {
    auto edited = [&](uint32_t id) {
        return std::any_of(refs.begin(),refs.end(),[&](auto r){ return r.id == id; });
    };
    for (const auto& link : p.forks) {
        const bool main = edited(link.main), tip = edited(link.tip);
        if (!main && !tip) continue;
        auto* a = Point(p,link.main);
        auto* b = Point(p,link.tip);
        if (!a || !b) { error = "Detach the fork before deleting a linked point"; return false; }
        // A multi-selection has already applied its delta to each point once.
        // Let validation reject conflicting absolute targets.
        if (main && tip) continue;
        if (tip) std::swap(a,b);
        b->x = a->x; b->z = a->z; b->y = a->y;
    }
    return true;
}
inline bool Change(Project& p, const stake::Design& d, const Event& e, Ref& selected,
                   const Options& opt, std::string& error) {
    auto fail = [&](const char* message) { error = message; return false; };
    const auto target = At(d, e.stake);
    const int area = e.area >= 0 ? e.area : target.area;
    constexpr auto baked = "Clear the baked pad and bake its source road again";
    if (e.kind == Event::JoinFork || e.kind == Event::DetachFork) {
        for (auto r : e.refs) if (Index(d,r) == SIZE_MAX) return fail("Fork selection changed");
        if (e.kind == Event::DetachFork) {
            if (e.refs.size() != 1) return fail("Select one linked point");
            const auto id = e.refs[0].id;
            if (!std::erase_if(p.forks,[&](auto& f){ return f.main == id || f.tip == id; }))
                return fail("This point has no fork");
        } else {
            if (e.refs.size() < 2 || e.refs.size() > 3) return fail("Select the main point and branch endpoint");
            ForkLink link{e.refs[0].id,e.refs[1].id,e.refs.size()==3 ? e.refs[2].id : 0,
                          e.x,e.z == 0 ? ForkLink{}.gradeLimit : e.z};
            auto it = std::find_if(p.forks.begin(),p.forks.end(),[&](auto& f){
                return f.main == link.main && f.tip == link.tip;
            });
            if (it != p.forks.end()) *it = link;
            else p.forks.push_back(link);
        }
    } else if (e.kind == Event::JoinPad || e.kind == Event::DetachPad || e.kind == Event::PadLength) {
        if (e.refs.size() != 1 || Index(d,e.refs.front()) == SIZE_MAX || !e.elementId)
            return fail("Pad transition selection changed");
        const uint32_t tip = e.refs.front().id;
        auto it = std::find_if(p.pads.begin(),p.pads.end(),[&](const auto& link) {
            return link.tip == tip && link.pad == e.elementId;
        });
        if (e.kind == Event::JoinPad) {
            if (it != p.pads.end()) return fail("This road already joins the pad");
            p.pads.push_back({tip,e.elementId,e.x});
        } else {
            if (it == p.pads.end()) return fail("This pad transition has changed");
            if (e.kind == Event::DetachPad) p.pads.erase(it);
            else it->length = e.x;
        }
    } else if (e.kind == Event::NameColour) {
        auto* f = Group(p, area);
        if (!f || f->elementId != e.elementId) return fail("Element selection changed");
        f->name = design_names::Clean(e.name);
    } else if (e.kind == Event::BakeBank) {
        if (!opt.road) return fail("Select a road to bake");
        const int a = FirstFreeSlot(p);
        if (a < 0) return fail("No free S&D slot");
        stake::Feature pad;
        if (!road_strip::Build(*opt.road, opt.width, &pad, &error)) return false;
        pad.area = a;
        pad.elementId = p.nextElementId++;
        for (auto& q : pad.pts) q.id = p.nextId++;
        selected = {a,pad.pts.front().id};
        p.features.push_back(std::move(pad));
    } else if (e.kind == Event::Add || e.kind == Event::PlantMany) {
        if (area < 0) return fail("Choose an S&D element first");
        auto f = Group(p, area);
        if (!f) {
            f = &p.Create(area, !e.road);
        } else if (f->shapedPad) return fail(baked);
        else if (e.kind == Event::PlantMany && f->pad == e.road) return fail("Element already in use");
        auto add = [&](double x, double z, double y) {
            stake::P q{x,z,y,0,p.nextId++};
            selected = {area,q.id};
            if (e.value == "insert" && !f->pad) f->pts.insert(f->pts.begin()+InsertAt(*f,q), q);
            else f->pts.push_back(q);
        };
        if (e.kind == Event::Add) add(e.x,e.z,e.y);
        else for (const auto& q : e.pts) add(q.x,q.z,q.y);
    } else if (e.kind == Event::ClearAll || e.kind == Event::Clear) {
        if (e.kind == Event::Clear && !Group(p,area)) return fail("Choose a feature first");
        std::erase_if(p.features,[&](const auto& f) { return e.kind == Event::ClearAll || f.area == area; });
        std::erase_if(p.forks,[&](auto& f){ return !Point(p,f.main) || !Point(p,f.tip); });
        std::erase_if(p.pads,[&](const auto& link) {
            return !Point(p,link.tip) || std::none_of(p.features.begin(),p.features.end(),
                [&](const auto& f){ return f.elementId == link.pad; });
        });
    } else if (e.kind == Event::MoveAll) {
        for (auto& f : p.features) for (auto& q : f.pts) { q.x += e.x; q.z += e.z; }
    } else {
        auto refs = e.refs;
        if (e.kind == Event::Move || e.kind == Event::Delete) refs = {target};
        if (refs.empty()) return fail("This tool is unavailable in the S&D preview");
        double y = e.y;
        for (size_t i = 0; i < refs.size(); ++i) {
            auto* f = Group(p,refs[i].area);
            if (!f) return fail("Selection changed");
            if (f->shapedPad) return fail(baked);
            auto it = std::find_if(f->pts.begin(),f->pts.end(),[&](const auto& q){ return q.id == refs[i].id; });
            if (it == f->pts.end()) return fail("Selection changed");
            auto& q = *it;
            switch (e.kind) {
            case Event::Move:
                if (SamePosition(q, e.x, e.z) && (!std::isfinite(y) || y == q.y))
                    return fail("Already there. No change.");
                q.x=e.x; q.z=e.z; if (std::isfinite(y)) q.y=y; selected = target; break;
            case Event::MoveMany: q.x+=e.x; q.z+=e.z; break;
            case Event::Delete: case Event::DeleteMany:
                f->pts.erase(it);
                if (f->pts.size()<3) f->closed=false;
                break;
            case Event::Heights: q.y+=y; break;
            case Event::Level: if (!std::isfinite(y)) y=q.y; q.y=y; break;
            case Event::SetHeight: q.y=y; break;
            case Event::ToGround:
                if (i>=e.ys.size() || !std::isfinite(e.ys[i])) return fail("Missing ground elevation");
                q.y=e.ys[i]; break;
            case Event::Radius:
                if (e.x) q.r=std::clamp((q.r>0?q.r:opt.radius)+e.x,3.,200.);
                else if (!mapview::ParseRange(e.value.c_str(),q.r,3,200)) return fail("Invalid radius");
                break;
            case Event::Bank: {
                // Zero is a manual override. A further step down clears it.
                if (e.x < 0 && q.b >= 0 && q.b <= 1e-9) {
                    q.b = -1;
                    break;
                }
                const double current = q.b >= 0 ? q.b : (opt.selectedBankPct >= 0 ? opt.selectedBankPct : opt.bankPct);
                q.b = std::clamp(current + e.x * .5, 0., bank::kMaxBankPct);
                break;
            }
            case Event::SetBank:
                if (!mapview::ParseZeroToThirty(e.value.c_str(),q.b)) return fail("Invalid bank");
                break;
            case Event::AutoGrade: q.grade=q.gradeRadius=-1; break;
            case Event::SetGrade: case Event::SetGradeRadius: {
                const bool vertical = e.kind == Event::SetGradeRadius;
                q.grade=q.gradeRadius=-1;
                if (!mapview::ParseRange(e.value.c_str(),vertical?q.gradeRadius:q.grade,0,vertical?200:30))
                    return fail("Invalid grade transition");
                break;
            }
            default: return fail("This tool is unavailable in the S&D preview");
            }
        }
        if (!SyncForks(p,refs,error)) return false;
        std::erase_if(p.features,[](const auto& f){ return f.pts.empty(); });
    }
    if (opt.bounds) for (auto& f : p.features) for (auto& q : f.pts)
        if (q.x<opt.x0 || q.z<opt.z0 || q.x>opt.x1 || q.z>opt.z1) return fail("Point outside the site");
    return Validate(p,&error);
}

// Use project snapshots for the preview. An unsuccessful write never changes
// the active project or consumes a history entry. IDs never rewind on undo.
struct Editor {
    Project project;
    std::vector<Project> undo, redo;
    template<class Save>
    bool Apply(const stake::Design& view, const Event& e, Ref& selected, const Options& opt,
               size_t cap, Save save, std::string& error) {
        const bool back = e.kind==Event::Undo, forward = e.kind==Event::Redo;
        auto& src = back ? undo : redo;
        auto& dst = back ? redo : undo;
        Ref next = selected;
        Project after;
        if (back || forward) {
            if (src.empty()) { error = "No more history"; return false; }
            after = src.back();
            after.nextId = std::max(after.nextId,project.nextId);
            after.nextElementId = std::max(after.nextElementId,project.nextElementId);
        } else {
            after = project;
            if (!Change(after,view,e,next,opt,error)) return false;
            // Compare the complete persisted project, including stable IDs and
            // counters. An unchanged edit must not consume history or redo.
            const auto beforeText = Encode(project);
            if (!beforeText.empty() && beforeText == Encode(after)) {
                error = "No change.";
                return false;
            }
        }
        for (const auto& link : after.forks) {
            junction::Fork fit;
            if (!FitFork(after,link,opt,&fit,&error)) {
                if (back || forward) error += ". Restore the previous road settings and retry";
                return false;
            }
        }
        for (const auto& link : after.pads) {
            junction::PadTransition fit;
            if (!FitPad(after,link,opt,&fit,&error)) {
                if (back || forward) error += ". Restore the previous road settings and retry";
                return false;
            }
        }
        if (!save(after,error)) return false;
        if (back || forward) src.pop_back(); else redo.clear();
        dst.push_back(std::move(project));
        if (dst.size()>cap) dst.erase(dst.begin(),dst.end()-cap);
        project=std::move(after);
        selected=next;
        return true;
    }
};
} // namespace independent
