// Commands edit authoring order by ID. Never edit the hull-sorted display copy.
#pragma once
#include "independent_fork.h"
#include "independent_share.h"
#include "mapview.h"
#include <optional>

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
// In single-point placement, split the nearest leg if the point projects
// between its ends. Keep the actual coordinates and height of the new point.
inline std::optional<size_t> InsertAt(const stake::Feature& f, double px, double pz, bool explicitInsert) {
    const size_t n = f.pts.size();
    std::optional<size_t> at;
    double best = std::numeric_limits<double>::infinity();
    for (size_t i = 1; i < n + size_t(f.closed); ++i) {
        const auto &a = f.pts[i-1], &b = f.pts[i%n];
        const double x = b.x-a.x, z = b.z-a.z;
        const double length2 = x*x+z*z;
        if (length2 == 0) continue;
        const double t = std::clamp(((px-a.x)*x+(pz-a.z)*z)/length2, 0., 1.);
        const double d = std::hypot(px-a.x-t*x, pz-a.z-t*z);
        if (d < best) {
            best = d;
            if (explicitInsert || f.closed || (t > 0 && t < 1)) at = i;
            else at.reset();
        }
    }
    return at;
}

// #57: a click on a pad that follows its drawn outline goes onto the outline (its nearest leg) when it is outside the
// outline or within kOnOutlineM of it. Further inside it is an inside point that lifts or drops the middle, as in the
// game's pad, and the outline stays as drawn.
constexpr double kOnOutlineM = 1.0;
inline bool InsideOutline(const stake::Feature& f, double x, double z) {
    const size_t m = stake::Ring(f);
    if (!f.pad || m < 3) return false;
    bool in = false;
    double best = std::numeric_limits<double>::infinity();
    for (size_t i = 0, j = m - 1; i < m; j = i++) {
        const auto &a = f.pts[j], &b = f.pts[i];
        if ((a.z > z) != (b.z > z) && x < (b.x - a.x) * (z - a.z) / (b.z - a.z) + a.x) in = !in;
        const double vx = b.x - a.x, vz = b.z - a.z, l2 = vx * vx + vz * vz;
        const double t = l2 > 0 ? std::clamp(((x - a.x) * vx + (z - a.z) * vz) / l2, 0., 1.) : 0;
        best = std::min(best, std::hypot(x - a.x - t * vx, z - a.z - t * vz));
    }
    return in && best > kOnOutlineM;
}
inline bool InsideDrawnPad(const stake::Feature& f, double x, double z) { return f.drawnOutline && InsideOutline(f, x, z); }
// the first k points are a simple outline with every later point inside it and triangulated in it
inline bool OutlineFits(const stake::Feature& f, size_t k) {
    const size_t n = f.pts.size();
    if (k < 3 || k >= n) return false;
    std::vector<double> X(n), Z(n);
    for (size_t i = 0; i < n; ++i) { X[i] = f.pts[i].x; Z[i] = f.pts[i].z; }
    if (!outline::Simple(std::vector<double>(X.begin(), X.begin() + std::ptrdiff_t(k)), std::vector<double>(Z.begin(), Z.begin() + std::ptrdiff_t(k))))
        return false;
    stake::Feature ring = f; ring.ring = k;
    for (size_t i = k; i < n; ++i) if (!InsideOutline(ring, X[i], Z[i])) return false;
    return !outline::TriangulateInside(X, Z, k).empty();
}
// Keep an authored boundary even when all points would also make a simple polygon.
// The 1 m placement threshold doesn't apply to points moved after placement.
// Only infer the boundary for pads that have no saved outline count.
inline size_t DrawnRing(const stake::Feature& f) {
    const size_t n = f.pts.size();
    if (f.ring >= 3 && f.ring < n) return f.ring;
    std::vector<double> X(n), Z(n);
    for (size_t i = 0; i < n; ++i) { X[i] = f.pts[i].x; Z[i] = f.pts[i].z; }
    if (n < 4 || outline::Simple(X, Z)) return 0;
    for (size_t k = n - 1; k >= 3; --k) if (OutlineFits(f, k)) return k;
    return 0;
}

struct Options : RoadSettings {
    const bank::Surface* road = nullptr;
    const align::Alignment* alignment = nullptr;
    double selectedBankPct = -1;
    bool allowFork = true;
    bool bounds = false;
    double x0 = 0, z0 = 0, x1 = 0, z1 = 0;
};
// Ties can create a real bend at an otherwise terminal point.
inline bool BendControl(const stake::Feature& road, size_t i, bool fitted) {
    return !road.pad && i<road.pts.size() &&
        (fitted || road.closed || (i>0 && i+1<road.pts.size()));
}
inline stake::P* Point(Project& p, uint32_t id) {
    for (auto& f : p.features) for (auto& q : f.pts) if (q.id == id) return &q;
    return nullptr;
}
inline bool SyncForks(Project& p, const std::vector<Ref>& refs, std::string& error) {
    // An interior point can be shared by more than one branch. Propagate
    // the edited coordinate to the whole group, independent of link order.
    std::map<uint32_t,uint32_t> parent;
    for (const auto& link : p.forks) {
        if (link.surfaceAnchor) continue;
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
    if (at && (at < f.pts.size() || (at == f.pts.size() && f.closed))) {
        const auto a=f.pts[at-1].id, b=f.pts[at%f.pts.size()].id;
        const auto fall=stake::LegFall(f.falls,a,b);
        if (fall.mode!=stake::FallMode::Automatic) {
            stake::SetFall(f.falls,a,b,{});
            stake::SetFall(f.falls,a,q.id,fall);
            stake::SetFall(f.falls,q.id,b,fall);
        }
        // A taper stays with the end it runs from. The new leg beyond it has the same width, so it has no change to ease.
        if (const double m=stake::LegTaper(f.tapers,a,b); m!=0) {
            stake::SetTaper(f.tapers,a,b,0);
            if (m>0) stake::SetTaper(f.tapers,a,q.id,m);
            else stake::SetTaper(f.tapers,q.id,b,m);
        }
        if (p.widths.contains(bank::RoadWidthKey(f.area,a,b))) {
            const auto w = bank::LegSides(p.widths,f.area,a,b,0); // the new ID can sort differently
            bank::SetLegWidth(p.widths,f.area,a,q.id,w);
            bank::SetLegWidth(p.widths,f.area,q.id,b,w);
        }
        for (auto& l : p.forks)
            if ((l.main==a && l.approach==b) || (l.main==b && l.approach==a)) l.approach=q.id;
    }
    f.pts.insert(f.pts.begin()+at,q);
}

// A road is one ordered chain. Breaking a link creates separate elements,
// keeping point IDs, authored geometry and the widths of surviving legs.
inline void RetainWidths(Project& p) {
    for (auto& f:p.features) if (!f.falls.empty()) {
        stake::LegFalls keep;
        ForLegs(f,[&](auto a,auto b){stake::SetFall(keep,a,b,stake::LegFall(f.falls,a,b));});
        f.falls.swap(keep);
    }
    for (auto& f:p.features) if (!f.tapers.empty()) {
        stake::LegTapers keep;
        ForLegs(f,[&](auto a,auto b){stake::SetTaper(keep,a,b,stake::LegTaper(f.tapers,a,b));});
        f.tapers.swap(keep);
    }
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
inline double CleanCrownInputPct(double value, bool slopePercent) {
    if (!std::isfinite(value)) return value;
    if (!slopePercent) return value <= 0 ? value : bank::DegToPct(value);
    const double maxShown = std::ceil(bank::kMaxCrownPct * 1e4) / 1e4;
    return value > bank::kMaxCrownPct && value <= maxShown + 1e-9 ? bank::kMaxCrownPct : value;
}
inline bool PathEdit(Project& p, const Event& e, Ref& selected, const Options& opt, std::string& error) {
    auto fail = [&](const char* why){ error = why; return false; };
    const bool pair = e.kind == Event::PathConnect || e.kind == Event::PathBreak ||
                      e.kind == Event::SegmentWidth || e.kind == Event::SegmentSides || e.kind == Event::LegCrossfall ||
                      e.kind == Event::SegmentTaper;
    if (e.refs.size() != (pair ? 2 : 1)) return fail("Select road points first");
    const Ref a = e.refs.front(), b = e.refs.back();
    auto *f = Group(p,a.area), *g = Group(p,b.area);
    if (!f || !g || f->pad || g->pad) return fail("Choose road points");
    const size_t i = ramp::Find(f->pts,a.id), j = ramp::Find(g->pts,b.id);
    const size_t n = f->pts.size();
    if (i >= n || j >= g->pts.size() || (pair && a.id == b.id)) return fail("Road selection changed");
    const bool adjacent = f == g && (i+1 == j || j+1 == i || (f->closed && std::min(i,j)==0 && std::max(i,j)==n-1));
    const auto baseKey = bank::RoadWidthKey(a.area,0,0);
    if (e.kind==Event::RoadStage) {
        f->rough=e.rough;
        return true;
    }
    if (e.kind == Event::LegCrossfall) {
        if (!adjacent) return fail("Select two adjacent road points");
        using Mode=stake::FallMode;
        const Mode mode=e.fallMode;
        if (mode<Mode::Automatic || mode>Mode::Right) return fail("Invalid leg crossfall");
        double pct=0;
        if (mode!=Mode::Automatic && mode!=Mode::Level) {
            pct=CleanCrownInputPct(e.x,e.slopePercent);
            if (!std::isfinite(e.x) || e.x<=0 || (!e.slopePercent && e.x>bank::kMaxCrownDeg) || !bank::ValidCrown(pct))
                return fail("Enter a positive crossfall up to 10 degrees (about 17.6327%). Use Level for zero.");
        }
        const bool forward=i+1==j || (f->closed && i+1==n && j==0);
        stake::SetFall(f->falls,forward?a.id:b.id,forward?b.id:a.id,{mode,pct});
        return true;
    }
    if (e.kind == Event::RoadCrown) {
        const double pct = CleanCrownInputPct(e.x, e.slopePercent);
        if (!std::isfinite(e.x) || (!e.slopePercent && e.x > bank::kMaxCrownDeg) || !bank::ValidCrown(pct))
            return fail(e.slopePercent ? "Crown must be between 0% and the slope of 10 degrees (about 17.6327%)" : "Enter a crown from 0 to 10 degrees");
        f->crown = pct;
        return true;
    }
    if (e.kind == Event::SegmentSides) {
        if (!adjacent) return fail("Select two adjacent road points");
        if (!settings_spec::ValidSideWidths(e.x,e.z)) return fail("Enter at least 0.01 m on each side and up to 25 m in total");
        bank::SetLegWidth(p.widths,a.area,a.id,b.id,bank::SeenSides(e.x,e.z));
        return true;
    }
    if (e.kind == Event::SegmentTaper) {
        if (!adjacent) return fail("Select two adjacent road points");
        if (!stake::ValidTaper(e.x)) return fail("Enter a taper of up to 1000 m (3280 ft), or 0 for the usual 2 m ease");
        stake::SetTaper(f->tapers,a.id,b.id,e.x);        // the refs name the direction of travel
        return true;
    }
    if (e.kind == Event::WholeRoadWidth || e.kind == Event::SegmentWidth) {
        if (pair && !adjacent) return fail("Select two adjacent road points");
        if (pair && e.value == "auto") {                 // back to the road's own width
            if (!p.widths.erase(bank::RoadWidthKey(a.area,a.id,b.id))) return fail("No change.");
            return true;
        }
        const auto value = settings_spec::ValidateSetting("road width m",e.value,{});
        if (!value.ok) return fail("Enter a road width of at least 0.01 m");
        if (!pair) std::erase_if(p.widths,[&](const auto& item){ return std::get<0>(item.first)==a.area; });
        if (!pair) f->tapers.clear();                    // one width leaves nothing to taper
        const double width = std::stod(value.normalizedValue);
        if (pair) bank::SetLegWidth(p.widths,a.area,a.id,b.id,
            bank::Resized(bank::LegSides(p.widths,a.area,a.id,b.id,width),width)); // keep a wider side
        else p.widths[baseKey] = width;
        return true;
    }
    selected = a;
    if (e.kind == Event::LoopStickLater) {
        if (!f->closed || n < 3) return fail("Select a point on a closed road to swap");
        std::swap(f->pts[i], f->pts[(i+1)%n]);
        return true;
    }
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
            // One road has one stage and one crown. Joining two would change the shape of the second without a word.
            // A lone point has no surface yet and takes both from the road it joins.
            const bool two = f->pts.size() > 1 && g->pts.size() > 1;
            if (two && f->rough!=g->rough) return fail("Set both roads to the same stage before joining");
            if (two && std::abs(f->crown-g->crown) > 1e-9)
                return fail("Set both roads to the same crown before connecting them");
            if (f->pts.size() < 2) { f->crown = g->crown; f->rough = g->rough; }
            // The first road keeps its direction, name and future extension width.
            if ((i == 0) == (j == 0)) std::reverse(g->pts.begin(),g->pts.end());
            const double base = bank::LegWidth(p.widths,a.area,0,0,opt.width);
            const double other = bank::LegWidth(p.widths,b.area,0,0,opt.width);
            ForLegs(*g,[&](auto u,auto v){
                const auto w = bank::LegSides(p.widths,b.area,u,v,other);
                if (!(w == base) || p.widths.count(bank::RoadWidthKey(b.area,u,v)))
                    bank::SetLegWidth(p.widths,a.area,u,v,w);
            });
            f->falls.insert(g->falls.begin(),g->falls.end());
            f->tapers.insert(g->tapers.begin(),g->tapers.end());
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
    const double crown = f->crown;
    const auto falls = f->falls;
    const auto tapers = f->tapers;
    const bool rough = f->rough;
    bool first = true;
    auto part = [&](size_t lo, size_t hi) {
        if (lo == hi) return;
        auto& road = first ? *f : p.Create(FirstFreeSlot(p),false);
        first = false;
        road.name = name;
        road.crown = crown;
        road.rough = rough;
        road.falls.clear();
        road.tapers.clear();
        road.pts.assign(pts.begin()+lo,pts.begin()+hi);
        if (!falls.empty()) ForLegs(road,[&](auto u,auto v){stake::SetFall(road.falls,u,v,stake::LegFall(falls,u,v));});
        if (!tapers.empty()) ForLegs(road,[&](auto u,auto v){stake::SetTaper(road.tapers,u,v,stake::LegTaper(tapers,u,v));});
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
    if (e.kind == Event::LockColour) {
        const auto* f = Group(p,area);
        if (!f || (e.elementId && f->elementId != e.elementId)) return fail("Element selection changed");
        if (!p.locks.erase(f->elementId)) {
            p.locks.insert(f->elementId);
            if (selected.area == area) selected = {};
        }
        return true;
    }
    constexpr auto baked = "Clear the baked pad and bake its source road again";
    if (e.kind == Event::Import || e.kind == Event::RestoreSavedRoad || e.kind == Event::AdoptElement) {
        Project source;
        const size_t first = p.features.size();
        if (!Decode(e.value,&source,&error) || !AppendProject(p,source,error)) return false;
        selected = {p.features[first].area,p.features[first].pts.front().id};
    } else if (e.kind == Event::PathConnect || e.kind == Event::PathBreak || e.kind == Event::PathAutoSnap ||
        e.kind == Event::LoopRoad || e.kind == Event::LoopStickLater ||
        e.kind == Event::WholeRoadWidth || e.kind == Event::SegmentWidth || e.kind == Event::SegmentSides ||
        e.kind == Event::RoadCrown || e.kind == Event::LegCrossfall || e.kind == Event::RoadStage ||
        e.kind == Event::SegmentTaper) {
        if (!PathEdit(p,e,selected,opt,error)) return false;
    } else if (e.kind == Event::PlaceCurveSticks) {
        // Use the displayed alignment, including fork tangents and the loop seam.
        // A separate road can coincide with the original at full precision.
        const auto* a = opt.alignment;
        if (!a || a->rings.size() < 2 || a->feature >= d.f.size() || d.f[a->feature].pad || d.f[a->feature].area != a->area ||
            e.refs.size() != 1 || e.refs.front().area != a->area || Index(d,e.refs.front()) == SIZE_MAX)
            return fail("Select a road with rings and enable road curves");
        // On a tight loop the last curve can end exactly on the first ring.
        // The closing leg is implicit, so that location needs only one ID.
        size_t count = a->rings.size();
        const auto &start = a->rings.front().p, &end = a->rings.back().p;
        if (a->closed && std::hypot(start.x-end.x,start.z-end.z) <= kTolerance) --count;
        if (a->closed && count < 3) return fail("A loop needs at least three distinct rings");
        const int slot = FirstFreeSlot(p);
        if (slot < 0) return fail("No free S&D slot");
        const auto& from = d.f[a->feature];
        auto& road = p.Create(slot,false);
        road.closed = a->closed;
        road.crown = from.crown;
        road.rough = from.rough;
        road.pts.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            const auto& q = a->rings[i].p;
            road.pts.push_back({q.x,q.z,q.y,0,p.nextId++});
        }
        // Rings run in road order. A new leg keeps a crossfall when it lies on that one straight.
        if (!from.falls.empty()) {
            auto point = [&](uint32_t id) {
                return *std::find_if(from.pts.begin(),from.pts.end(),[&](const auto& q){ return q.id==id; });
            };
            auto copy = [&](const stake::P& u, const stake::P& v) {
                ForLegs(from,[&](uint32_t s, uint32_t t) {
                    const auto fall = stake::LegFall(from.falls,s,t);
                    if (fall.mode == stake::FallMode::Automatic) return;
                    const auto A = point(s), B = point(t);
                    const double len = std::hypot(B.x-A.x,B.z-A.z);
                    auto on = [&](const stake::P& q) {
                        const double x = q.x-A.x, z = q.z-A.z, dx = (B.x-A.x)/len, dz = (B.z-A.z)/len;
                        const double along = x*dx+z*dz;
                        return std::abs(x*dz-z*dx) < 1e-3 && along > -1e-3 && along < len+1e-3;
                    };
                    if (len > 1e-3 && on(u) && on(v)) stake::SetFall(road.falls,u.id,v.id,fall);
                });
            };
            for (size_t i = 1; i < road.pts.size(); ++i) copy(road.pts[i-1],road.pts[i]);
            if (road.closed) copy(road.pts.back(),road.pts.front());
        }
        selected = {slot,road.pts.front().id};
    } else if (e.kind == Event::RampApply) {
        if (e.refs.size()!=2 || e.refs[0].area!=e.refs[1].area) return fail("Select two ramp ends on one road");
        auto* road = Group(p,e.refs[0].area);
        if (!road || road->pad) return fail("Select a road for the ramp");
        if (p.locks.contains(road->elementId)) return fail("Unlock this road before applying a ramp");
        auto& pts = road->pts;
        const auto from = ramp::Find(pts,e.refs[0].id), to = ramp::Find(pts,e.refs[1].id);
        const auto plan = ramp::Make2(pts,from,to);
        if (!plan.ok) return fail("Ramp needs points between the two ends");
        std::vector<Ref> changed;
        for (const auto& [i,y] : plan.plan.to) {
            pts[i].y = y;
            changed.push_back({road->area,pts[i].id});
        }
        if (!SyncForks(p,changed,error)) return false;
        stretches::Stretch s{road->area,pts[from].id,pts[to].id,plan.markedGrade*100,"",false,{}};
        for (auto i=from;; i+=from<to ? 1 : -1) {
            const auto& q=pts[i];
            s.points.push_back({q.id,q.x,q.z,q.y});
            if (i==to) break;
        }
        stretches::Replace(p.ramps,std::move(s));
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
            if (!opt.allowFork) return fail("Turn on Road curves in Roads & Curves");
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
            if (it != p.forks.end()) { link.surfaceAnchor=it->surfaceAnchor; *it = link; }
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
    } else if (e.kind == Event::RecolourElement) {
        auto* f=Group(p,area);
        if (!f || f->elementId!=e.elementId || e.x!=std::floor(e.x) || e.x < -1 || e.x > 7)
            return fail("Choose a display colour for this element");
        f->displayColour=int(e.x);
    } else if (e.kind == Event::ContinueRoad) {
        if (e.refs.empty() || e.refs.size()>2 || e.pts.size()!=2) return fail("Preview the road continuation again");
        const uint32_t first=e.refs.front().id, next=e.refs.size()==2 ? e.refs.back().id : 0;
        const auto plan=ContinueAt(p,e.elementId,first,next,e.x,e.z,opt,opt.allowFork);
        if (!plan.error.empty()) { error=plan.error; return false; }
        const auto& start=e.pts.front();
        const auto& to=e.pts.back();
        if (e.road!=plan.branch || std::hypot(start.x-plan.start.x,start.z-plan.start.z)>kTolerance ||
            std::abs(start.y-plan.start.y)>kTolerance) return fail("Road geometry changed. Preview the join again");
        if (std::hypot(to.x-start.x,to.z-start.z)<.5) return fail("Place the next point at least 0.5 m (1.64 ft) from the start");
        auto* f=Group(p,area);
        if (!f || f->elementId!=e.elementId) return fail("Choose the road again");
        if (plan.branch) {
            const int slot=FirstFreeSlot(p);
            if (slot<0) return fail("No free S&D slot");
            auto& branch=p.Create(slot,false);
            const uint32_t tip=p.nextId++;
            branch.pts={{start.x,start.z,start.y,0,tip},{to.x,to.z,to.y,0,p.nextId++}};
            p.forks.push_back({first,tip,0,0,.20,true});
            selected={slot,branch.pts.back().id};
        } else {
            const stake::P q{to.x,to.z,to.y,0,p.nextId++};
            f->pts.insert(first==f->pts.front().id ? f->pts.begin() : f->pts.end(),q);
            selected={area,q.id};
        }
    } else if (e.kind == Event::NameColour) {
        auto* f = Group(p, area);
        if (!f || f->elementId != e.elementId) return fail("Element selection changed");
        f->name = design_names::Clean(e.name);
    } else if (e.kind == Event::PadOutline) {                  // #57: drawn outline <-> the game's convex hull
        auto* f = Group(p, area);
        if (!f || f->elementId != e.elementId) return fail("Element selection changed");
        if (!f->pad || f->shapedPad) return fail("Select an ordinary pad");
        if (p.locks.contains(f->elementId)) return fail("Unlock this pad first");
        f->drawnOutline = !f->drawnOutline;
        if (f->drawnOutline) f->ring = DrawnRing(*f);   // the hull keeps ring, so switching back restores the outline
    } else if (e.kind == Event::BakeBank) {
        if (!opt.road) return fail("Select a road to bake");
        // A detached pad loses its finished reference. Keep the road through
        // the final native triangulation and confirmation instead.
        if (opt.road->rough) return fail("For Rough use Bake roadway to game pad directly so the finish can be checked.");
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
            f->drawnOutline = !e.road && e.kind == Event::PlantMany;   // #57: a pad drawn on the map keeps its outline
        } else if (f->shapedPad) return fail(baked);
        else if (e.kind == Event::PlantMany && f->pad == e.road) return fail("Element already in use");
        const size_t existing = f->pts.size();
        const bool explicitInsert = e.value == "insert";
        const bool prepend = !explicitInsert && (e.kind == Event::Add
            ? dtools::NearerStart(*f,e.x,e.z)
            : !e.pts.empty() && dtools::NearerStart(*f,e.pts.front().x,e.pts.front().z));
        auto add = [&](double x, double z, double y) {
            stake::P q{x,z,y,0,p.nextId++};
            selected = {area,q.id};
            // #57: a new drawn pad keeps its points in the order drawn. Adding to one: inside, or onto the nearest leg
            if (f->pad && f->drawnOutline && existing && stake::Ring(*f) >= 3) {
                if (InsideDrawnPad(*f, x, z)) {
                    if (!f->ring) f->ring = f->pts.size();
                    f->pts.push_back(q);
                    return true;
                }
                stake::Feature ring = *f; ring.closed = true; ring.pts.resize(stake::Ring(*f)); ring.ring = 0;
                if (const auto at = InsertAt(ring, x, z, true)) {
                    f->pts.insert(f->pts.begin() + std::ptrdiff_t(*at), q);    // at = ring: between the last and the first
                    if (f->ring) f->ring++;
                    return true;
                }
            }
            if (!f->pad && (explicitInsert || e.kind == Event::Add)) {
                if (const auto at = InsertAt(*f, x, z, explicitInsert)) {
                    InsertPoint(p,*f,*at,q);
                    return true;
                }
            }
            // a hull pad remembering a drawn outline (#57) forgets it when a point lands outside it
            if (f->pad && !f->drawnOutline && f->ring && !InsideOutline(*f, x, z)) f->ring = 0;
            f->pts.push_back(q);
            return false;
        };
        bool inserted = false;
        if (e.kind == Event::Add) inserted = add(e.x,e.z,e.y);
        else for (const auto& q : e.pts) add(q.x,q.z,q.y);
        if (prepend && !inserted) {
            // Keep IDs in click order. Only the new span runs backwards in the chain.
            auto& pts = f->pts;
            std::reverse(pts.begin()+existing,pts.end());
            std::rotate(pts.begin(),pts.begin()+existing,pts.end());
        }
    } else if (e.kind == Event::ClearAll || e.kind == Event::Clear) {
        const auto* f=Group(p,area);
        if (e.kind == Event::Clear && (!f || (e.elementId && f->elementId!=e.elementId)))
            return fail("Choose a feature first");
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
        std::set<int> checkedPads;
        double y = e.y;
        for (size_t i = 0; i < refs.size(); ++i) {
            auto* f = Group(p,refs[i].area);
            if (!f) return fail("Selection changed");
            if (f->shapedPad && checkedPads.insert(f->area).second && !(e.kind==Event::MoveMany &&
                std::all_of(f->pts.begin(),f->pts.end(),[&](const auto& q){ return selection::Has(refs,{f->area,q.id}); })))
                return fail(baked);
            auto it = std::find_if(f->pts.begin(),f->pts.end(),[&](const auto& q){ return q.id == refs[i].id; });
            if (it == f->pts.end()) return fail("Selection changed");
            auto& q = *it;
            if (e.kind==Event::Radius || e.kind==Event::Bank || e.kind==Event::SetBank) {
                const bool fitted=opt.alignment && opt.alignment->area==f->area &&
                    std::any_of(opt.alignment->bends.begin(),opt.alignment->bends.end(),
                                [&](const auto& bend){return bend.id==q.id;});
                if (!BendControl(*f,size_t(it-f->pts.begin()),fitted))
                    return fail("Choose a road bend to change radius or bank.");
            }
            switch (e.kind) {
            case Event::Move:
                if (SamePosition(q, e.x, e.z) && (!std::isfinite(y) || y == q.y))
                    return fail("Already there. No change.");
                q.x=e.x; q.z=e.z; if (std::isfinite(y)) q.y=y; selected = target; break;
            case Event::MoveMany: q.x+=e.x; q.z+=e.z; break;
            case Event::Delete: case Event::DeleteMany: {
                const size_t at = size_t(it - f->pts.begin());
                f->pts.erase(it);
                if (f->pts.size()<3) f->closed=false;
                if (f->ring) {                           // #57: a drawn pad's outline count; under three: all outline
                    if (at < f->ring) --f->ring;
                    if (f->ring < 3 || f->ring >= f->pts.size()) f->ring = 0;
                }
                break;
            }
            case Event::Heights: q.y+=y; break;
            case Event::Level: if (!std::isfinite(y)) y=q.y; q.y=y; break;
            case Event::SetHeight: q.y=y; break;
            case Event::ToGround:
                if (i>=e.ys.size() || !std::isfinite(e.ys[i])) return fail("Missing ground elevation");
                q.y=e.ys[i]; break;
            case Event::Radius: {
                if (!e.x && e.value == "auto") {         // back to the default radius
                    if (!(q.r>0)) return fail("No change.");
                    q.r=0;
                    break;
                }
                // Step from the fitted curve and stop at the legs' limit (align::LimitRadius)
                const align::Bend* b = nullptr;
                if (opt.alignment && opt.alignment->area == f->area)
                    for (const auto& c : opt.alignment->bends) if (c.id == q.id) { b = &c; break; }
                const double now = b ? align::CurrentRadius(*b) : (q.r>0?q.r:opt.radius);
                double to;
                if (e.x) to=align::StepRadius(now,e.x>0?1:-1,true);
                else if (!mapview::ParseRange(e.value.c_str(),to,align::kMinEditR,align::kMaxEditR)) return fail("Invalid radius");
                if (b) switch (align::LimitRadius(*b,e.x>0?1:e.x<0?-1:0,to)) {
                case align::RadiusEdit::NoFit: return fail(b->note.empty() ? "No room for a curve here" : b->note.c_str());
                case align::RadiusEdit::Limit: {
                    char w[80]; snprintf(w,sizeof w,"%.1f %s is the most its legs allow",readout::Length(b->capR),readout::Unit());
                    return fail(w);
                }
                case align::RadiusEdit::Change: break;
                }
                if (q.r>0 && std::fabs(q.r-to)<1e-6) return fail("No change.");
                q.r=to;
                break;
            }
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
                if (e.value == "auto") {                 // back to the automatic or default bank
                    if (q.b<0) return fail("No change.");
                    q.b=-1;
                    break;
                }
                if (!mapview::ParseBankAngle(e.value.c_str(),q.b,e.slopePercent))
                    return fail(e.slopePercent ? "Enter a bank from 0 to 100 percent" : "Enter a bank angle from 0 to 45 degrees");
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
    RefreshRamps(p);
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

// Check the committed result, including secondary edits such as moving a
// connected fork tip. A slot can be recycled, so identify the original IDs.
inline bool LocksPreserved(const Project& before, const Project& after) {
    if (before.locks.empty()) return true;
    std::set<uint32_t> points;
    std::set<int> areas;
    auto coords = [](const stake::P& q) { return std::tie(q.id,q.x,q.z,q.y,q.r,q.b,q.grade,q.gradeRadius); };
    for (const auto& f : before.features) if (before.locks.contains(f.elementId)) {
        auto it = std::find_if(after.features.begin(),after.features.end(),
                               [&](const auto& g){ return g.elementId == f.elementId; });
        if (it == after.features.end() || it->area != f.area || it->closed != f.closed ||
            it->name != f.name || it->displayColour != f.displayColour || it->crown != f.crown || it->falls != f.falls || it->tapers != f.tapers || it->rough != f.rough || it->tri != f.tri || it->pad != f.pad ||
            it->drawnOutline != f.drawnOutline || it->ring != f.ring ||
            !std::equal(f.pts.begin(),f.pts.end(),it->pts.begin(),it->pts.end(),
                        [&](const auto& a,const auto& b){ return coords(a)==coords(b); })) return false;
        areas.insert(f.area);
        for (const auto& q : f.pts) points.insert(q.id);
    }
    auto links = [&](const Project& p) {
        std::vector<std::tuple<uint32_t,uint32_t,uint32_t,double,double,bool>> forks;
        std::vector<std::tuple<uint32_t,uint32_t,double,double>> pads;
        bank::RoadWidths widths;
        for (const auto& l : p.forks) if (points.contains(l.main) || points.contains(l.tip))
            forks.emplace_back(l.main,l.tip,l.approach,l.length,l.gradeLimit,l.surfaceAnchor);
        for (const auto& l : p.pads) if (points.contains(l.tip) || before.locks.contains(l.pad))
            pads.emplace_back(l.tip,l.pad,l.length,l.gradeLimit);
        for (const auto& [key,w] : p.widths) if (areas.contains(std::get<0>(key))) widths.emplace(key,w);
        return std::make_tuple(std::move(forks),std::move(pads),std::move(widths));
    };
    return links(before)==links(after);
}

inline const char* EditLabel(const Event& e, const Project& before) {
    switch (e.kind) {
    case Event::LockColour:
        for (const auto& f : before.features) if (f.area == e.area)
            return before.locks.contains(f.elementId) ? "Unlock element" : "Lock element";
        return "Element lock";
    case Event::NameColour: return "Rename element";
    case Event::RecolourElement: return "Change element colour";
    case Event::ContinueRoad: return "Continue road";
    case Event::PadOutline: return "Pad outline";
    case Event::Move: return "Move point";
    case Event::MoveMany: return "Move points";
    case Event::MoveAll: return "Move all elements";
    case Event::Clear: return "Clear element";
    case Event::ClearAll: return "Clear project";
    case Event::Add: return e.value == "insert" ? "Insert point" : "Add point";
    case Event::PlantMany: return e.road ? "Draw road" : "Draw pad";
    case Event::Delete: return "Delete point";
    case Event::DeleteMany: return "Delete points";
    case Event::SetHeight: return e.value == "road" ? "To road surface" : "Set height";
    case Event::Heights: return "Offset heights";
    case Event::Level: return "Level points";
    case Event::ToGround: return "Set to ground";
    case Event::RoadGrade: return "Grade road";
    case Event::RampApply: return "Apply ramp";
    case Event::Radius: return "Bend radius";
    case Event::SetBank: case Event::Bank: return "Road bank";
    case Event::AutoGrade: return "Automatic grade";
    case Event::SetGrade: return "Grade transition";
    case Event::SetGradeRadius: return "Vertical radius";
    case Event::LoopRoad: return "Toggle road loop";
    case Event::LoopStickLater: return "Swap loop points";
    case Event::PlaceCurveSticks: return "Curve points";
    case Event::BakeBank: return "Bake road to pad";
    case Event::PathBreak: return "Break road link";
    case Event::PathConnect: return "Connect points";
    case Event::PathAutoSnap: return "Unlink point";
    case Event::SegmentWidth: case Event::SegmentSides: return "Segment width";
    case Event::WholeRoadWidth: return "Road width";
    case Event::SegmentTaper: return "Width taper";
    case Event::RoadCrown: return "Road crown";
    case Event::RoadStage: return "Road stage";
    case Event::LegCrossfall: return "Leg crossfall";
    case Event::JoinFork: return "Join roads";
    case Event::DetachFork: return "Detach fork";
    case Event::JoinPad: return "Join pad";
    case Event::DetachPad: return "Detach pad";
    case Event::PadLength: return "Pad transition length";
    case Event::Import: return "Import design";
    case Event::RestoreSavedRoad: return "Restore saved road";
    case Event::AdoptElement: return "Copy shared element";
    default: return "Edit project";
    }
}

// Orders this PC's own steps and its edits to other players' projects together.
// Never reset, so a step from before a reload cannot look newer than one after it.
inline uint64_t HistoryStamp() {
    static uint64_t last = 0;
    return ++last;
}
// Who made a step. Empty for this PC. Otherwise a shared edit's live connection and request.
struct Origin {
    uint64_t connection = 0, operation = 0;
    bool operator==(const Origin&) const = default;
};

// Use project snapshots for the preview. An unsuccessful write never changes
// the active project or consumes a history entry. IDs never rewind on undo.
struct Editor {
    Project project;
    struct Step : Project {
        const char* label;
        uint64_t at = HistoryStamp();
        Origin origin;
        bool withdrawn = false; // in redo: its remote author reversed it, so only they may restore it
        Step(Project p = {}, const char* action = "Edit project") : Project(std::move(p)), label(action) {}
    };
    std::vector<Step> undo, redo;
    void TrimHistory(size_t cap) {
        for (auto* history : {&undo, &redo})
            if (history->size() > cap) history->erase(history->begin(), history->end() - cap);
    }
    template<class Save>
    bool Apply(const stake::Design& view, const Event& e, Ref& selected, const Options& opt,
               size_t cap, Save save, std::string& error) {
        return ApplyWithBytes(view, e, selected, opt, cap,
            [&](const Project& after, std::string& why, const std::optional<std::string>&) { return save(after, why); }, error);
    }

    // Supply the validated candidate bytes when the no-op comparison encoded
    // them. A disengaged optional asks the writer to encode the candidate.
    template<class Save>
    bool ApplyWithBytes(const stake::Design& view, const Event& e, Ref& selected, const Options& opt,
                        size_t cap, Save save, std::string& error) {
        const bool back = e.kind==Event::Undo, forward = e.kind==Event::Redo;
        auto& src = back ? undo : redo;
        auto& dst = back ? redo : undo;
        Ref next = selected;
        Project after;
        std::optional<std::string> afterText;
        if (back || forward) {
            if (src.empty()) { error = "No more history"; return false; }
            after = src.back();
            after.nextId = std::max(after.nextId,project.nextId);
            after.nextElementId = std::max(after.nextElementId,project.nextElementId);
        } else {
            after = project;
            if (!Change(after,view,e,next,opt,error)) return false;
            if (!LocksPreserved(project,after)) {
                error = "Unlock the affected element first";
                return false;
            }
            // Compare the complete persisted project, including stable IDs and
            // counters. An unchanged edit must not consume history or redo.
            const auto beforeText = Encode(project);
            if (!beforeText.empty()) {
                afterText = Encode(after);
                if (beforeText == *afterText) {
                    error = "No change.";
                    return false;
                }
            }
        }
        if (!CheckForks(after,opt,error)) {
            if (back || forward) error += ". Restore the previous road settings and retry";
            else if (e.kind==Event::PathConnect && error=="Branch must start on the through road")
                error += ". Use Continue from here to preview a nearby fitted join";
            return false;
        }
        for (const auto& link : after.pads) {
            junction::PadTransition fit;
            // A local edge limit can suspend an existing transition. Still validate
            // its authored geometry without blocking unrelated edits or detaches.
            double limit = stake::g_padMaxEdge;
            if (limit > 0 && std::any_of(project.pads.begin(),project.pads.end(),[&](const auto& old) {
                return old.tip == link.tip && old.pad == link.pad && old.length == link.length && old.gradeLimit == link.gradeLimit;
            })) {
                for (const auto& f : view.f)
                    if (f.elementId == link.pad && stake::Trimmed(f)) { limit = 0; break; }
            }
            if (!FitPad(after,link,opt,&fit,&error,limit)) {
                if (back || forward) error += ". Restore the previous road settings and retry";
                return false;
            }
        }
        if (!save(after,error,std::move(afterText))) return false;
        const char* label = back || forward ? src.back().label : EditLabel(e,project);
        const Origin origin = back || forward ? src.back().origin : Origin{};
        if (back || forward) src.pop_back(); else redo.clear();
        dst.emplace_back(std::move(project),label);
        dst.back().origin = origin;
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
