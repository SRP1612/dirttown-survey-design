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
    bool allowFork = true;
    bool bounds = false;
    double x0 = 0, z0 = 0, x1 = 0, z1 = 0;
};
inline stake::P* Point(Project& p, uint32_t id) {
    for (auto& f : p.features) for (auto& q : f.pts) if (q.id == id) return &q;
    return nullptr;
}
inline bool SyncForks(Project& p, const std::vector<Ref>& refs, std::string& error) {
    // An interior point can be shared by more than one branch. Propagate
    // the edited coordinate to the whole group, independent of link order.
    std::map<uint32_t,uint32_t> parent;
    for (const auto& link : p.forks) {
        parent[link.main] = link.main;
        parent[link.tip] = link.main;
    }
    std::map<uint32_t,stake::P*> source;
    for (auto ref : refs) if (parent.count(ref.id)) {
        auto* q = Point(p,ref.id);
        if (!q) { error = "Detach the fork before deleting a linked point"; return false; }
        auto*& first = source[parent[ref.id]];
        if (first && (first->x!=q->x || first->z!=q->z || first->y!=q->y)) {
            error = "Linked points need the same position and height";
            return false;
        }
        first = q;
    }
    for (auto [id,main] : parent) if (source.count(main)) {
        auto* q = Point(p,id);
        if (!q) return false;
        const auto* a = source[main];
        q->x=a->x; q->z=a->z; q->y=a->y;
    }
    return true;
}

// Subdivide one authored leg without losing its explicit width or the
// direction of a neighbouring Via. IDs outside the leg stay unchanged.
inline void InsertPoint(Project& p,stake::Feature& f,size_t at,const stake::P& q) {
    if (at && at < f.pts.size()) {
        const auto a=f.pts[at-1].id, b=f.pts[at].id;
        auto it = p.widths.find(bank::RoadWidthKey(f.area,a,b));
        if (it != p.widths.end()) {
            p.widths[bank::RoadWidthKey(f.area,a,q.id)] = it->second;
            p.widths[bank::RoadWidthKey(f.area,q.id,b)] = it->second;
        }
        for (auto& l : p.forks)
            if ((l.main==a && l.approach==b) || (l.main==b && l.approach==a)) l.approach=q.id;
    }
    f.pts.insert(f.pts.begin()+at,q);
}

// A road is one ordered chain. Breaking a link creates separate elements,
// keeping point IDs, authored geometry and the widths of surviving legs.
inline void RetainWidths(Project& p) {
    if (p.widths.empty()) return;
    bank::RoadWidths keep;
    for (const auto& f : p.features) if (!f.pad) {
        auto copy = [&](uint32_t a, uint32_t b) {
            auto it = p.widths.find(bank::RoadWidthKey(f.area,a,b));
            if (it != p.widths.end()) keep.insert(*it);
        };
        copy(0,0);
        ForLegs(f,copy);
    }
    p.widths.swap(keep);
}
inline bool PathEdit(Project& p, const Event& e, Ref& selected, const Options& opt, std::string& error) {
    auto fail = [&](const char* why){ error = why; return false; };
    const bool pair = e.kind == Event::PathConnect || e.kind == Event::PathBreak || e.kind == Event::SegmentWidth;
    if (e.refs.size() != (pair ? 2 : 1)) return fail("Select road points first");
    const Ref a = e.refs.front(), b = e.refs.back();
    auto *f = Group(p,a.area), *g = Group(p,b.area);
    if (!f || !g || f->pad || g->pad) return fail("Choose road points");
    const size_t i = ramp::Find(f->pts,a.id), j = ramp::Find(g->pts,b.id);
    const size_t n = f->pts.size();
    if (i >= n || j >= g->pts.size() || (pair && a.id == b.id)) return fail("Road selection changed");
    const bool adjacent = f == g && (i+1 == j || j+1 == i || (f->closed && std::min(i,j)==0 && std::max(i,j)==n-1));
    const auto baseKey = bank::RoadWidthKey(a.area,0,0);
    if (e.kind == Event::WholeRoadWidth || e.kind == Event::SegmentWidth) {
        if (pair && !adjacent) return fail("Select two adjacent road points");
        const auto value = settings_spec::ValidateSetting("road width m",e.value,{});
        if (!value.ok) return fail("Enter a road width of at least 0.01 m");
        if (!pair) std::erase_if(p.widths,[&](const auto& item){ return std::get<0>(item.first)==a.area; });
        p.widths[pair ? bank::RoadWidthKey(a.area,a.id,b.id) : baseKey] = std::stod(value.normalizedValue);
        return true;
    }
    selected = a;
    if (e.kind == Event::LoopRoad) {
        if (n < 3) return fail("A loop needs at least three points");
        f->closed = !f->closed;
        return true;
    }
    if (e.kind == Event::PathConnect) {
        if (f->closed || g->closed) return fail("Open the loop before connecting roads");
        const bool endA = !i || i+1 == n, endB = !j || j+1 == g->pts.size();
        if (f == g) {
            if (!endA || !endB || n < 3) return fail("Choose both ends of an open road to close a loop");
            f->closed = true;
        } else if (endA && endB) {
            // The first road keeps its direction, name and future extension width.
            if ((i == 0) == (j == 0)) std::reverse(g->pts.begin(),g->pts.end());
            const double base = bank::LegWidth(p.widths,a.area,0,0,opt.width);
            const double other = bank::LegWidth(p.widths,b.area,0,0,opt.width);
            ForLegs(*g,[&](auto u,auto v){
                const auto w = bank::LegWidth(p.widths,b.area,u,v,other);
                if (w != base || p.widths.count(bank::RoadWidthKey(b.area,u,v)))
                    p.widths[bank::RoadWidthKey(a.area,u,v)] = w;
            });
            f->pts.insert(i ? f->pts.end() : f->pts.begin(),g->pts.begin(),g->pts.end());
            std::erase_if(p.features,[&](const auto& road){return road.area == b.area;});
        } else {
            if (!opt.allowFork) return fail("Enable road curves before creating a fork");
            if (!endA && !endB) return fail("Choose a branch end and a through-road point");
            auto& branch = endA ? f->pts : g->pts;
            const size_t tip = endA ? i : j;
            const auto& main = endA ? g->pts[j] : f->pts[i];
            uint32_t id = branch[tip].id;
            if (!SamePosition(branch[tip],main.x,main.z)) {
                id = p.nextId++;
                branch.insert(tip ? branch.end() : branch.begin(),stake::P{main.x,main.z,main.y,0,id});
            }
            p.forks.push_back({main.id,id});
        }
        return true;
    }
    const bool unlink = e.kind == Event::PathAutoSnap;
    if (unlink) {
        if (std::count_if(p.forks.begin(),p.forks.end(),[&](const auto& l){return l.main==a.id;})>1)
            return fail("Choose the junction to detach in Properties");
        if (std::erase_if(p.forks,[&](const auto& l){return l.tip==a.id || l.main==a.id;}) ||
            std::erase_if(p.pads,[&](const auto& l){return l.tip==a.id;})) return true;
        if (n < 2) return fail("Point already separate. Use Connect to join it");
    } else if (!adjacent) return fail("Choose a road leg to split");
    // Open a loop at the chosen leg. Isolating a point on a loop leaves one chain.
    size_t cut = std::max(i,j);
    if (f->closed) {
        const size_t start = unlink ? i : (std::min(i,j)==0 && cut==n-1 ? 0 : cut);
        std::rotate(f->pts.begin(),f->pts.begin()+start,f->pts.end());
        f->closed = false;
        if (!unlink) return true;
        cut = 0;
    }
    const size_t after = cut + (unlink ? 1 : 0);
    auto pts = std::move(f->pts);
    const auto name = f->name;
    bool first = true;
    auto part = [&](size_t lo, size_t hi) {
        if (lo == hi) return;
        auto& road = first ? *f : p.Create(FirstFreeSlot(p),false);
        first = false;
        road.name = name;
        road.pts.assign(pts.begin()+lo,pts.begin()+hi);
        if (road.area != a.area) {
            auto copy = [&](uint32_t u,uint32_t v){
                auto it = p.widths.find(bank::RoadWidthKey(a.area,u,v));
                if (it != p.widths.end()) p.widths[bank::RoadWidthKey(road.area,u,v)] = it->second;
            };
            copy(0,0);
            ForLegs(road,copy);
        }
        if (ramp::Find(road.pts,a.id)>=0) selected.area = road.area;
    };
    part(0,cut);
    part(after,n);
    if (unlink) part(cut,after);
    return true;
}

inline bool Change(Project& p, const stake::Design& d, const Event& e, Ref& selected,
                   const Options& opt, std::string& error) {
    auto fail = [&](const char* message) { error = message; return false; };
    const auto target = At(d, e.stake);
    const int area = e.area >= 0 ? e.area : target.area;
    constexpr auto baked = "Clear the baked pad and bake its source road again";
    if (e.kind == Event::PathConnect || e.kind == Event::PathBreak || e.kind == Event::PathAutoSnap ||
        e.kind == Event::LoopRoad || e.kind == Event::WholeRoadWidth || e.kind == Event::SegmentWidth) {
        if (!PathEdit(p,e,selected,opt,error)) return false;
    } else if (e.kind == Event::RoadGrade) {
        roadtools::Run run;
        error = roadtools::Plan(d,e.refs,0,e.y,run,true);
        if (!error.empty()) return false;
        for (size_t i=1; i<run.heights.size(); ++i) {
            auto* q = Point(p,run.road->pts[run.first+i].id);
            if (!q) return fail("Road selection changed");
            q->y = run.heights[i];
        }
        if (!SyncForks(p,e.refs,error)) return false;
    } else if (e.kind == Event::JoinFork || e.kind == Event::DetachFork) {
        for (auto r : e.refs) if (Index(d,r) == SIZE_MAX) return fail("Fork selection changed");
        if (e.kind == Event::DetachFork) {
            if (e.refs.size() != 1) return fail("Select one linked point");
            const auto id = e.refs[0].id;
            if (std::count_if(p.forks.begin(),p.forks.end(),[&](const auto& l){return l.main==id;})>1)
                return fail("Choose the junction to detach in Properties");
            if (!std::erase_if(p.forks,[&](auto& f){ return f.main == id || f.tip == id; }))
                return fail("This point has no fork");
        } else {
            if (e.refs.size() < 2 || e.refs.size() > 3) return fail("Select the main point and branch endpoint");
            ForkLink link{e.refs[0].id,e.refs[1].id,e.refs.size()==3 ? e.refs[2].id : 0,
                          e.x,e.z == 0 ? ForkLink{}.gradeLimit : e.z};
            if (!opt.allowFork) return fail("Turn on Road curves in Roads & Banking");
            if (e.value=="segment") {
                auto* f = Group(p,e.refs[0].area);
                auto* q = Point(p,link.tip);
                const int i = f ? ramp::Find(f->pts,link.main) : -1;
                stake::P anchor;
                if (!q || !f || f->pad || f->area==e.refs[1].area || i<0 || size_t(i+1)>=f->pts.size() ||
                    f->pts[i+1].id!=e.elementId || !SegmentAnchor(f->pts[i],f->pts[i+1],*q,anchor))
                    return fail("Road segment changed. Snap the branch end again");
                link.main = anchor.id = p.nextId++;
                q->x=anchor.x; q->z=anchor.z; q->y=anchor.y;
                InsertPoint(p,*f,size_t(i+1),anchor);
            }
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
        const size_t existing = f->pts.size();
        const bool prepend = e.value != "insert" && (e.kind == Event::Add
            ? dtools::NearerStart(*f,e.x,e.z)
            : !e.pts.empty() && dtools::NearerStart(*f,e.pts.front().x,e.pts.front().z));
        auto add = [&](double x, double z, double y) {
            stake::P q{x,z,y,0,p.nextId++};
            selected = {area,q.id};
            if (e.value == "insert" && !f->pad) {
                InsertPoint(p,*f,InsertAt(*f,q),q);
            }
            else f->pts.push_back(q);
        };
        if (e.kind == Event::Add) add(e.x,e.z,e.y);
        else for (const auto& q : e.pts) add(q.x,q.z,q.y);
        if (prepend) {
            // Keep IDs in click order. Only the new span runs backwards in the chain.
            auto& pts = f->pts;
            std::reverse(pts.begin()+existing,pts.end());
            std::rotate(pts.begin(),pts.begin()+existing,pts.end());
        }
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
                q.b = bank::StepBankPct(current, e.x > 0 ? 1 : -1);
                break;
            }
            case Event::SetBank:
                if (!mapview::ParseBankAngle(e.value.c_str(),q.b)) return fail("Enter a bank angle from 0 to 45 degrees");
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
    RetainWidths(p);
    if (opt.bounds) for (auto& f : p.features) for (auto& q : f.pts)
        if (q.x<opt.x0 || q.z<opt.z0 || q.x>opt.x1 || q.z>opt.z1) return fail("Point outside the site");
    return Validate(p,&error);
}

inline bool CheckForks(const Project& p,const RoadSettings& opt,std::string& error) {
    std::map<size_t,double> runs;
    for (const auto& link : p.forks) {
        junction::Fork fit;
        if (!FitFork(p,link,opt,&fit,&error)) return false;
        const auto& b = fit.branch;
        if ((runs[b.surface.feature]+=fit.finish) > b.End()-b.surface.roadStart+1e-6) {
            error = "Transitions overlap. Shorten a transition or lengthen the road";
            return false;
        }
    }
    return true;
}

// Use project snapshots for the preview. An unsuccessful write never changes
// the active project or consumes a history entry. IDs never rewind on undo.
struct Editor {
    Project project;
    std::vector<Project> undo, redo;
    void TrimHistory(size_t cap) {
        for (auto* history : {&undo, &redo})
            if (history->size() > cap) history->erase(history->begin(), history->end() - cap);
    }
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
        if (!CheckForks(after,opt,error)) {
            if (back || forward) error += ". Restore the previous road settings and retry";
            return false;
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
        TrimHistory(cap);
        project=std::move(after);
        // A split, merge or history step can move the same point to another slot.
        if (next.id) for (const auto& f : project.features)
            if (ramp::Find(f.pts,next.id) >= 0) { next.area=f.area; break; }
        selected=next;
        return true;
    }
};
} // namespace independent
