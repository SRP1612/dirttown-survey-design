// independent.h - Authoring data and versioned storage for S&D's own designs.
// P::id is a project-wide identity. Order, not distance, defines a road.
// Only the display copy may renumber or rearrange points to shape a pad.
#pragma once
#include "stakeout.h"
#include "stretches.h"
#include "bank.h"
#include "settings_spec.h"
#include "road_strip.h"
#include <algorithm>
#include <charconv>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <type_traits>

namespace independent {

inline constexpr double kTolerance = 1e-5;

// Point IDs are unique across a project. A snapped point alone is never a
// connection. An optional neighbouring main point selects the approach leg.
struct ForkLink {
    uint32_t main = 0, tip = 0, approach = 0;
    double length = 0, gradeLimit = .20;
    bool surfaceAnchor = false; // The branch tip is on the fitted surface, free of the control point.
};
// Unlike a fork, a transition connects a point to an entire pad surface.
// Neither an individual pad vertex nor the authored road height is constrained.
struct PadLink {
    uint32_t tip = 0, pad = 0; // Endpoint point ID and pad element ID.
    double length = 0, gradeLimit = .20;
};
struct Project {
    std::vector<stake::Feature> features;
    uint32_t nextId = 1;
    std::vector<ForkLink> forks;
    uint32_t nextElementId = 1; // One sequence for roads, pads and baked pads.
    std::vector<PadLink> pads;
    std::set<uint32_t> locks; // Stable element IDs, never display slots.
    bank::RoadWidths widths; // (slot,0,0) for new legs, otherwise adjacent stable point IDs.
    std::vector<stretches::Stretch> ramps;
    stake::Feature& Create(int slot, bool pad) {
        auto& f = features.emplace_back();
        f.area = slot;
        f.pad = pad;
        f.elementId = nextElementId++;
        return f;
    }
};

// A slot is a sparse display handle, not a vector index. Among N elements,
// one slot in [0,N] is always free, regardless of the largest authored slot.
inline int FirstFreeSlot(const std::vector<stake::Feature>& features) {
    if (features.size() > size_t((std::numeric_limits<int>::max)())) return -1;
    std::vector<bool> occupied(features.size()+1);
    for (const auto& f : features) {
        if (f.area >= 0 && size_t(f.area) < occupied.size()) occupied[f.area] = true;
    }
    return int(std::find(occupied.begin(), occupied.end(), false) - occupied.begin());
}
inline int FirstFreeSlot(const Project& p) { return FirstFreeSlot(p.features); }
inline int FirstFreeSlot(const stake::Design& d) { return FirstFreeSlot(d.f); }

// A segment snap has no persistent point ID until the player chooses a join.
// Use the same projection when advertising a join and when committing it.
inline bool SegmentAnchor(const stake::P& a,const stake::P& b,const stake::P& q,stake::P& anchor) {
    const double dx=b.x-a.x, dz=b.z-a.z, d2=dx*dx+dz*dz;
    if (d2 <= kTolerance*kTolerance) return false;
    const double t=((q.x-a.x)*dx+(q.z-a.z)*dz)/d2;
    if (!(t>0 && t<1) || std::min(t,1-t)*std::sqrt(d2)<=kTolerance) return false;
    anchor = {a.x+t*dx,a.z+t*dz,a.y+t*(b.y-a.y)};
    return std::hypot(q.x-anchor.x,q.z-anchor.z) <= .05;
}

struct ForkRef {
    size_t main = SIZE_MAX, branch = SIZE_MAX;
    bool atEnd = false;
    align::Tie tangent;
};
inline bool ResolveFork(const Project& p, const ForkLink& link, ForkRef& result, std::string* error = nullptr) {
    auto fail = [&](const char* reason) { if (error) *error = reason; return false; };
    if (!(link.length >= 0 && std::isfinite(link.length) && link.gradeLimit > 0 && link.gradeLimit <= 1))
        return fail("Invalid fork length or slope");
    ForkRef r;
    size_t anchor = 0, tip = 0;
    for (size_t i = 0; i < p.features.size(); ++i) {
        const auto& f = p.features[i];
        if (f.pad || f.closed) continue;
        for (size_t j = 0; j < f.pts.size(); ++j) {
            if (f.pts[j].id == link.main) { r.main = i; anchor = j; }
            if (f.pts[j].id == link.tip) { r.branch = i; tip = j; }
        }
    }
    if (r.main == SIZE_MAX || r.branch == SIZE_MAX || r.main == r.branch)
        return fail("A fork needs two separate open roads");
    const auto& main = p.features[r.main].pts;
    const auto& branch = p.features[r.branch].pts;
    if ((!link.surfaceAnchor && (!anchor || anchor+1 >= main.size())) || main.size()<2 ||
        branch.size() < 2 || (tip && tip+1 != branch.size()))
        return fail("Join a branch endpoint to an interior through-road point");
    const auto& a = main[anchor];
    const auto& b = branch[tip];
    if (!link.surfaceAnchor && (a.x != b.x || a.z != b.z || a.y != b.y))
        return fail("Snap the branch endpoint to the through-road point first");
    r.atEnd = tip != 0;
    if (link.surfaceAnchor && link.approach) return fail("A surface join has no authored approach");
    if (link.approach) {
        const auto& v = main[anchor-1].id == link.approach ? main[anchor-1] : main[anchor+1];
        if (v.id != link.approach) return fail("Fork approach must be an adjacent through-road point");
        const double length = std::hypot(a.x-v.x, a.z-v.z);
        if (!(length > .05)) return fail("Fork approach is too short for a tangent");
        const double scale = (r.atEnd ? -1. : 1.) / length;
        r.tangent = {true,(a.x-v.x)*scale,(a.z-v.z)*scale,(a.y-v.y)*scale,length};
    }
    result = r;
    return true;
}

struct PadRef {
    size_t road = SIZE_MAX, pad = SIZE_MAX;
    bool atEnd = false;
};
// Resolve stable references without triangulating the pad on each UI frame.
// Validate checks footprint containment and FitPad checks the approach geometry.
inline bool ResolvePad(const Project& p, const PadLink& link, PadRef& result, std::string* error = nullptr) {
    auto fail = [&](const char* reason) { if (error) *error = reason; return false; };
    if (!(link.length >= 0 && std::isfinite(link.length) && link.gradeLimit > 0 && link.gradeLimit <= 1))
        return fail("Invalid pad transition length or slope");
    PadRef r;
    for (size_t i = 0; i < p.features.size(); ++i) {
        const auto& f = p.features[i];
        if (f.pad && !f.shapedPad && f.elementId == link.pad) r.pad = i;
        if (f.pad || f.closed || f.pts.size() < 2) continue;
        if (f.pts.front().id == link.tip || f.pts.back().id == link.tip) {
            r.road = i;
            r.atEnd = f.pts.back().id == link.tip;
        }
    }
    if (r.road == SIZE_MAX) return fail("Keep the linked point at the end of an open road or detach the pad first");
    if (r.pad == SIZE_MAX) return fail("A road transition needs an editable pad");
    result = r;
    return true;
}

template<class Visit> inline void ForLegs(const stake::Feature& f, Visit visit) {
    if (f.pad || f.pts.size() < 2) return;
    for (size_t i = 1; i < f.pts.size(); ++i) visit(f.pts[i-1].id, f.pts[i].id);
    if (f.closed) visit(f.pts.back().id, f.pts.front().id);
}

// Point IDs are project-wide. Resolve the current road after a split, merge
// or slot change instead of letting a new road inherit old ramp history.
struct RampIndex {
    std::map<uint32_t,std::pair<const stake::Feature*,size_t>> points;
    explicit RampIndex(const Project& p) {
        for (const auto& f : p.features) if (!f.pad)
            for (size_t i=0; i<f.pts.size(); ++i) points.emplace(f.pts[i].id,std::make_pair(&f,i));
    }
    bool Resolve(stretches::Stretch& s) const {
        if (s.points.size()<3 || !std::isfinite(s.gradePct) ||
            s.points.front().id!=s.fromId || s.points.back().id!=s.toId) return false;
        auto a = points.find(s.fromId), b = points.find(s.toId);
        if (a==points.end() || b==points.end()) return false;
        const auto [road,first] = a->second;
        const auto last = b->second.second;
        std::set<uint32_t> seen;
        for (size_t i=0; i<s.points.size(); ++i) {
            const auto& p = s.points[i];
            const auto it = points.find(p.id);
            if (it==points.end() || it->second.first!=road || !seen.insert(p.id).second ||
                !(std::abs(p.x)<=1e5 && std::abs(p.z)<=1e5 && std::abs(p.y)<=1e5)) return false;
            const size_t at = it->second.second;
            const auto& q = road->pts[at];
            if ((first<last ? at!=first+i : at+i!=first) ||
                std::hypot(p.x-q.x,p.z-q.z)>kTolerance || std::abs(p.y-q.y)>kTolerance)
                s.edited = true;
        }
        s.area = road->area;
        char label[96];
        snprintf(label,sizeof label,"Ramp %s %zu-%zu %+.1f%%",road->Code().c_str(),first+1,last+1,s.gradePct);
        s.label = label;
        return true;
    }
};
inline void RefreshRamps(Project& p) {
    if (p.ramps.empty()) return;
    const RampIndex index(p);
    for (auto& s : p.ramps) if (!index.Resolve(s)) s.area = -1;
    std::erase_if(p.ramps,[](const auto& s){ return s.area<0; });
}
inline bool ValidRamps(const Project& p) {
    if (p.ramps.empty()) return true;
    const RampIndex index(p);
    for (auto s : p.ramps) {
        const int area = s.area;
        const bool edited = s.edited;
        if (!index.Resolve(s) || s.area!=area || s.edited!=edited) return false;
    }
    return true;
}
inline void WriteRamps(std::ostream& out,const Project& p) {
    out << "ramps " << p.ramps.size() << '\n';
    for (const auto& s : p.ramps) {
        out << "ramp " << s.gradePct << ' ' << s.edited << ' ' << s.points.size() << '\n';
        for (const auto& q : s.points)
            out << "rp " << q.id << ' ' << q.x << ' ' << q.z << ' ' << q.y << '\n';
    }
}

inline bool Validate(const Project& project, std::string* error = nullptr) {
    if (error) error->clear();
    auto fail = [&](const std::string& reason) { if (error) *error = reason; return false; };
    if (!project.nextId) return fail("Invalid next point ID");
    if (!project.nextElementId) return fail("Invalid next element ID");
    std::set<uint32_t> ids, elements;
    std::set<int> slots;
    for (const auto& f : project.features) {
        if (f.area < 0 || !slots.insert(f.area).second) return fail("Invalid or repeated display slot");
        if (!f.elementId || f.elementId >= project.nextElementId || !elements.insert(f.elementId).second)
            return fail("Missing, duplicate or stale element ID");
        if (f.displayColour < -1 || f.displayColour > 7) return fail("Invalid element display colour");
        if (f.pad && f.rough) return fail("Rough requires a road");
        if (!f.falls.empty()) {
            size_t seen=0;
            ForLegs(f,[&](uint32_t a,uint32_t b) {
                auto value=stake::LegFall(f.falls,a,b);
                using Mode=stake::FallMode;
                if (value.mode==Mode::Level ? value.pct==0 :
                    (value.mode==Mode::Crown || value.mode==Mode::Left || value.mode==Mode::Right) &&
                    value.pct>0 && bank::ValidCrown(value.pct)) ++seen;
            });
            if (seen!=f.falls.size()) return fail("Invalid leg crossfall");
        }
        if (!f.tapers.empty()) {
            size_t seen=0;
            if (!f.pad) ForLegs(f,[&](uint32_t a,uint32_t b) {
                const double m=stake::LegTaper(f.tapers,a,b);
                if (m!=0 && stake::ValidTaper(m)) ++seen;
            });
            if (seen!=f.tapers.size()) return fail("Invalid width taper");
        }
        if (!bank::ValidCrown(f.crown) || (f.pad && f.crown != 0)) return fail("Invalid road crown");
        if (f.name.find_first_of("\r\n\0", 0, 3) != std::string::npos) return fail("Invalid feature name");
        if (f.pts.empty() || f.pts.size() > size_t((std::numeric_limits<int>::max)()) ||
            (f.closed && f.pts.size() < 3)) return fail("Invalid feature point count");
        if (f.closed && f.pad) return fail("Only a road can be marked as a loop");
        if (f.drawnOutline && (!f.pad || f.shapedPad)) return fail("Only an ordinary pad can follow its drawn outline");
        if (f.chain || f.unlinked || f.tieStartId || f.tieEndId || f.capStart || f.capEnd)
            return fail("This project version supports one chain per element");
        // #57: a drawn pad may keep points inside its outline: ring = the outline count, 3 .. n - 1. A pad switched to
        // the hull keeps it, so switching back restores the same outline
        const bool insidePoints = f.pad && !f.shapedPad && f.ring >= 3 && f.ring < f.pts.size();
        if (!f.cut.empty() || (!f.shapedPad && (!f.tri.empty() || (f.ring && !insidePoints)))) return fail("Unexpected pad geometry");

        // Only coincident points WITHIN one feature are ambiguous. A fresh
        // spatial index for each feature permits exact snaps across elements.
        constexpr double tol = kTolerance;
        std::map<std::pair<int64_t, int64_t>, std::vector<const stake::P*>> cells;
        for (const auto& p : f.pts) {
            if (!p.id || p.id >= project.nextId || !ids.insert(p.id).second)
                return fail("Missing, duplicate or stale point ID");
            // Reject out-of-world values before conversion to a spatial cell.
            if (!(std::abs(p.x) <= 1e5 && std::abs(p.z) <= 1e5 && std::abs(p.y) <= 1e5))
                return fail("Invalid point coordinates or height");
            auto optional = [](double v) { return v == -1 || (std::isfinite(v) && v >= 0); };
            if (!std::isfinite(p.r) || p.r < 0 || !optional(p.b) || p.b > bank::kMaxBankPct ||
                !optional(p.grade) || !optional(p.gradeRadius)) return fail("Invalid bend or grade setting");
            const auto x = int64_t(std::floor(p.x / tol)), z = int64_t(std::floor(p.z / tol));
            for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
                const auto it = cells.find({x+i, z+j});
                if (it != cells.end()) for (auto q : it->second)
                    if (std::hypot(p.x - q->x, p.z - q->z) <= tol)
                        return fail("Two points in the same feature have the same position");
            }
            cells[{x,z}].push_back(&p);
        }
        if (f.shapedPad) {
            if (!f.pad || (f.ring && f.ring != f.pts.size() && !road_strip::Crowned(f))) return fail("Invalid strip perimeter");
            // Regenerate from the perimeter alone. Never dereference untrusted indices.
            stake::Feature mesh;
            mesh.pts = f.pts;
            mesh.ring = f.ring;
            if (!road_strip::Mesh(&mesh, error)) return false;
            if (mesh.tri != f.tri) return fail("Strip faces do not match the neighbouring edge pairs");
        }
    }
    for (auto id : project.locks)
        if (!elements.contains(id)) return fail("Unlock the element before removing it");
    if (!ValidRamps(project)) return fail("Invalid saved ramp");
    if (!project.widths.empty()) {
        std::set<bank::WidthKey> allowed;
        for (const auto& f : project.features) if (!f.pad) {
            allowed.emplace(f.area,0,0);
            ForLegs(f,[&](auto a, auto b){ allowed.insert(bank::RoadWidthKey(f.area,a,b)); });
        }
        for (const auto& [key,w] : project.widths)
            if (!allowed.count(key) || !(w.total >= settings_spec::kMinRoadWidthM && w.total <= settings_spec::kMaxRoadWidthM) ||
                !bank::ValidSides(w) || (w.shift != 0 && std::get<1>(key) == std::get<2>(key)))
                return fail("Invalid S&D road width or missing leg");
    }
    // Each branch tip has one owner. An interior anchor may serve several branches.
    std::set<uint32_t> tips;
    std::set<size_t> joined;
    for (const auto& link : project.forks) {
        ForkRef r;
        if (!ResolveFork(project,link,r,error)) return false;
        if (!tips.insert(link.tip).second) return fail("That road end already has a junction");
        joined.insert(r.main);
        joined.insert(r.branch);
    }
    std::map<size_t,stake::Feature> shaped;
    for (const auto& link : project.pads) {
        PadRef r;
        if (!ResolvePad(project,link,r,error)) return false;
        if (!joined.insert(r.road).second) return fail("Detach the existing road connection first");
        auto [it, inserted] = shaped.try_emplace(r.pad,project.features[r.pad]);
        if (inserted) stake::ShapePad(it->second);
        const auto& pts = project.features[r.road].pts;
        const auto& tip = r.atEnd ? pts.back() : pts.front();
        double y;
        if (!stake::PadTop(it->second,tip.x,tip.z,&y))
            return fail("Keep the road endpoint inside or on the pad edge, or detach the pad first");
    }
    return true;
}

// V3 stores a stable element ID independent of the display slot. V4 has
// the same layout with extended slots. V5 adds pad transitions and V6 adds widths.
// Keep writing the oldest compatible format after detaching or clearing.
inline unsigned ProjectVersion(const Project& p) {
    // V16 adds the authored length of a width change. The usual ease has no record.
    for (const auto& f:p.features) if (!f.tapers.empty()) return 16;
    // V15 stores the reversible working stage independently of all heights.
    for (const auto& f:p.features) if (f.rough) return 15;
    // V14 adds only authored straight-leg crossfalls. Automatic has no record.
    for (const auto& f : p.features) if (!f.falls.empty()) return 14;
    // V13: a road can have a crown, and a strip baked from one has a row of points along it
    for (const auto& f : p.features) if (f.crown != 0 || (f.shapedPad && f.ring && f.ring < f.pts.size())) return 13;
    // V12: a road leg can be wider on one side (its width record gains the shift)
    for (const auto& [key,w] : p.widths) if (w.shift != 0) return 12;
    for (const auto& f : p.features) if (f.displayColour != -1) return 11;
    for (const auto& link : p.forks) if (link.surfaceAnchor) return 11;
    // V10: a pad with points inside its drawn outline keeps its outline count in ring (#57)
    for (const auto& f : p.features) if (f.pad && !f.shapedPad && f.ring) return 10;
    // V9: a pad's loop flag is its drawn outline (#57); older readers would take it as a road loop and refuse it
    for (const auto& f : p.features) if (f.pad && f.drawnOutline) return 9;
    if (!p.locks.empty() || !p.ramps.empty()) return 8;
    // V7 allows a road to participate in multiple forks. Earlier readers
    // assume disjoint pairs, even if the number of links happens to fit.
    std::set<size_t> roads;
    for (const auto& link : p.forks) {
        ForkRef r;
        if (ResolveFork(p,link,r) && (!roads.insert(r.main).second || !roads.insert(r.branch).second)) return 7;
    }
    if (!p.widths.empty()) return 6;
    if (!p.pads.empty()) return 5;
    for (const auto& f : p.features) if (f.area >= 8) return 4;
    return 3;
}

// No display indices or live-game records. Classic decimal notation preserves
// double coordinates across machines with different system locales.
inline std::string Encode(const Project& project) {
    if (!Validate(project)) return {};
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10);
    const unsigned version = ProjectVersion(project);
    out << "SDPROJECT " << version << ' ' << project.nextElementId << ' ' << project.nextId << ' ' << project.features.size() << '\n';
    for (const auto& f : project.features) {
        out << (f.shapedPad ? "strip" : f.pad ? "pad" : "road") << ' ' << f.elementId << ' ' << f.area << ' '
            << (f.pad ? f.drawnOutline : f.closed) << ' '
            << f.pts.size() << ' ' << f.ring << ' ' << f.tri.size() << ' ' << std::quoted(f.name);
        if (version >= 11) out << ' ' << f.displayColour;
        if (version >= 13) out << ' ' << f.crown;
        if (version >= 15) out << ' ' << int(f.rough);
        out << '\n';
        for (const auto& p : f.pts)
            out << "p " << p.id << ' ' << p.x << ' ' << p.z << ' ' << p.y << ' ' << p.r << ' ' << p.b
                << ' ' << p.grade << ' ' << p.gradeRadius << '\n';
        if (version >= 14) {
            out << "falls " << f.falls.size() << '\n';
            for (const auto& [ids,v] : f.falls)
                out << "fall " << ids.first << ' ' << ids.second << ' ' << int(v.mode) << ' ' << v.pct << '\n';
        }
        if (version >= 16) {
            out << "tapers " << f.tapers.size() << '\n';
            for (const auto& [ids,m] : f.tapers) out << "taper " << ids.first << ' ' << ids.second << ' ' << m << '\n';
        }
        for (const auto& t : f.tri) out << "t " << t[0] << ' ' << t[1] << ' ' << t[2] << '\n';
    }
    {
        out << "forks " << project.forks.size() << '\n';
        for (const auto& f : project.forks) {
            out << "fork " << f.main << ' ' << f.tip << ' ' << f.approach << ' ' << f.length << ' ' << f.gradeLimit;
            if (version >= 11) out << ' ' << f.surfaceAnchor;
            out << '\n';
        }
    }
    if (version >= 5) {
        out << "pads " << project.pads.size() << '\n';
        for (const auto& link : project.pads)
            out << "join " << link.tip << ' ' << link.pad << ' ' << link.length << ' ' << link.gradeLimit << '\n';
    }
    if (version >= 6) {
        out << "widths " << project.widths.size() << '\n';
        for (const auto& [key,w] : project.widths) {
            auto [slot,a,b] = key;
            out << "width " << slot << ' ' << a << ' ' << b << ' ' << w.total;
            if (version >= 12) out << ' ' << w.shift;
            out << '\n';
        }
    }
    if (version >= 8) {
        out << "locks " << project.locks.size() << '\n';
        for (auto id : project.locks) out << "lock " << id << '\n';
        WriteRamps(out, project);
    }
    out << "end\n";
    return out.str();
}

// Require a complete numeric token. In particular, unsigned extraction via
// iostreams alone would silently accept a negative ID as a large unsigned ID.
template<class T> inline bool Number(std::istream& in, T& value) {
    std::string token;
    if (!(in >> token)) return false;
    // Apple libc++ gates floating-point from_chars on macOS 26. Exercise the
    // same decimal reader in the portable Mac test host. Keep IDs on from_chars.
#if defined(__APPLE__) || defined(SURVEY_MAC_TEST)
    if constexpr (std::is_floating_point_v<T>) {
        if (token.empty() || token.front() == '+' ||
            token.find_first_not_of("0123456789.-+eE") != std::string::npos) return false;
        std::istringstream decimal(token);
        decimal.imbue(std::locale::classic());
        T parsed{};
        if (!(decimal >> std::noskipws >> parsed) || !decimal.eof() || !std::isfinite(parsed)) return false;
        if (parsed == 0 && token.substr(0, token.find_first_of("eE")).find_first_of("123456789") != std::string::npos)
            return false; // underflow
        value = parsed;
        return true;
    } else
#endif
    {
        const auto end = token.data() + token.size();
        const auto r = std::from_chars(token.data(), end, value);
        return r.ec == std::errc{} && r.ptr == end;
    }
}

inline bool ReadRamps(std::istream& in,Project& p) {
    std::string tag;
    size_t count;
    if (!(in>>tag) || tag!="ramps" || !Number(in,count) || count>=p.nextId) return false;
    if (!count) return true;
    const RampIndex index(p);
    for (size_t i=0; i<count; ++i) {
        stretches::Stretch s{};
        size_t n;
        unsigned edited;
        if (!(in>>tag) || tag!="ramp" || !Number(in,s.gradePct) || !Number(in,edited) ||
            edited>1 || !Number(in,n) || n<3 || n>index.points.size()) return false;
        for (size_t j=0; j<n; ++j) {
            stretches::Point q{};
            if (!(in>>tag) || tag!="rp" || !Number(in,q.id) || !Number(in,q.x) ||
                !Number(in,q.z) || !Number(in,q.y)) return false;
            s.points.push_back(q);
        }
        s.fromId=s.points.front().id;
        s.toId=s.points.back().id;
        s.edited=edited!=0;
        if (!index.Resolve(s) || s.edited!=bool(edited)) return false;
        p.ramps.push_back(std::move(s));
    }
    return true;
}

inline bool Decode(const std::string& text, Project* out, std::string* error = nullptr, unsigned* loadedVersion = nullptr) {
    auto fail = [&](const char* reason) { if (error) *error = reason; return false; };
    if (!out) return fail("Missing project destination");
    std::istringstream in(text);
    in.imbue(std::locale::classic());
    Project project;
    std::string tag;
    size_t count = 0;
    unsigned version;
    if (!(in >> tag) || tag != "SDPROJECT" || !Number(in,version) || version < 1 || version > 16 ||
        (version >= 3 && !Number(in, project.nextElementId)) ||
        !Number(in, project.nextId) || !Number(in, count) || (version < 4 && count > 8) ||
        count >= project.nextId || (version >= 3 && count >= project.nextElementId))
        return fail("Invalid project header or version");
    for (size_t i = 0; i < count; ++i) {
        auto& f = project.features.emplace_back();
        if (version < 3) f.elementId = project.nextElementId++;
        unsigned closed;
        size_t n, faces;
        if (!(in >> tag) || (tag != "road" && tag != "pad" && tag != "strip") ||
            (version >= 3 && !Number(in, f.elementId)) || !Number(in, f.area) ||
            f.area < 0 || (version < 4 && f.area >= 8) || !Number(in, closed) || closed > 1 ||
            !Number(in, n) || !Number(in, f.ring) || !Number(in, faces) ||
            !(in >> std::ws) || in.peek() != '"' || !(in >> std::quoted(f.name)) ||
            !std::isspace(char(in.peek()), std::locale::classic())) return fail("Invalid feature header");
        f.pad = tag != "road";
        f.shapedPad = tag == "strip";
        if (version >= 11 && (!Number(in,f.displayColour) || f.displayColour < -1 || f.displayColour > 7))
            return fail("Invalid element display colour");
        if (version >= 13 && !Number(in,f.crown)) return fail("Invalid road crown");
        if (version >= 15) {
            unsigned rough;
            if (!Number(in,rough) || rough>1 || (f.pad && rough)) return fail("Invalid road stage");
            f.rough=rough!=0;
        }
        // V9 pads: the flag is the drawn outline. Earlier files never set it on a pad (Validate refused a pad loop).
        if (f.pad && version >= 9) f.drawnOutline = closed != 0;
        else f.closed = closed != 0;
        if ((version < 10 && !f.shapedPad && f.ring) || (version < 13 && f.shapedPad && f.ring && f.ring != n))
            return fail("Invalid feature header");
        // Never allocate from an untrusted count. Consume each record first.
        for (size_t j = 0; j < n; ++j) {
            stake::P p{};
            if (!(in >> tag) || tag != "p" || !Number(in, p.id) ||
                !Number(in, p.x) || !Number(in, p.z) || !Number(in, p.y) ||
                !Number(in, p.r) || !Number(in, p.b) || !Number(in, p.grade) || !Number(in, p.gradeRadius))
                return fail("Invalid or incomplete point");
            f.pts.push_back(p);
        }
        if (version >= 14) {
            size_t records;
            if (!(in>>tag) || tag!="falls" || !Number(in,records) || records>n) return fail("Invalid leg crossfall");
            for (size_t j=0;j<records;++j) {
                uint32_t a,b; unsigned mode; double pct;
                if (!(in>>tag) || tag!="fall" || !Number(in,a) || !Number(in,b) || !a || a>=b ||
                    !Number(in,mode) || mode<1 || mode>unsigned(stake::FallMode::Right) || !Number(in,pct) ||
                    !f.falls.emplace(std::make_pair(a,b),stake::Fall{stake::FallMode(mode),pct}).second)
                    return fail("Invalid leg crossfall");
            }
        }
        if (version >= 16) {
            size_t records;
            if (!(in>>tag) || tag!="tapers" || !Number(in,records) || records>n) return fail("Invalid width taper");
            for (size_t j=0;j<records;++j) {
                uint32_t a,b; double m;
                if (!(in>>tag) || tag!="taper" || !Number(in,a) || !Number(in,b) || !a || a>=b || !Number(in,m) ||
                    m==0 || !stake::ValidTaper(m) || !f.tapers.emplace(std::make_pair(a,b),m).second)
                    return fail("Invalid width taper");
            }
        }
        for (size_t j = 0; j < faces; ++j) {
            std::array<int,3> t{};
            if (!(in >> tag) || tag != "t" || !Number(in, t[0]) || !Number(in, t[1]) || !Number(in, t[2]))
                return fail("Invalid or incomplete strip triangle");
            f.tri.push_back(t);
        }
    }
    if (version >= 2) {
        size_t n;
        if (!(in >> tag) || tag != "forks" || !Number(in,n) || (!n && version == 2) || n > (version < 7 ? count/2 : 2*count))
            return fail("Invalid fork count");
        for (size_t i=0; i<n; ++i) {
            auto& f = project.forks.emplace_back();
            if (!(in >> tag) || tag != "fork" || !Number(in,f.main) || !Number(in,f.tip) ||
                !Number(in,f.approach) || !Number(in,f.length) || !Number(in,f.gradeLimit))
                return fail("Invalid fork record");
            unsigned surfaceAnchor=0;
            if (version >= 11 && (!Number(in,surfaceAnchor) || surfaceAnchor>1))
                return fail("Invalid fork attachment");
            f.surfaceAnchor=surfaceAnchor!=0;
        }
    }
    if (version >= 5) {
        size_t n;
        if (!(in >> tag) || tag != "pads" || !Number(in,n) || (!n && version == 5) || (n && n >= count))
            return fail("Invalid pad transition count");
        for (size_t i = 0; i < n; ++i) {
            auto& link = project.pads.emplace_back();
            if (!(in >> tag) || tag != "join" || !Number(in,link.tip) || !Number(in,link.pad) ||
                !Number(in,link.length) || !Number(in,link.gradeLimit))
                return fail("Invalid pad transition record");
        }
    }
    if (version >= 6) {
        size_t n;
        if (!(in >> tag) || tag != "widths" || !Number(in,n) || (!n && version == 6)) return fail("Invalid width count");
        for (size_t i = 0; i < n; ++i) {
            int area;
            uint32_t a,b;
            double w, shift = 0;
            if (!(in >> tag) || tag != "width" || !Number(in,area) || !Number(in,a) || !Number(in,b) ||
                !Number(in,w) || (version >= 12 && (!Number(in,shift) || a > b)) ||
                !project.widths.emplace(bank::RoadWidthKey(area,a,b),bank::Width{w,shift}).second)
                return fail("Invalid or duplicate width record");
        }
    }
    if (version >= 8) {
        size_t n;
        if (!(in >> tag) || tag != "locks" || !Number(in,n) || n > count) return fail("Invalid lock count");
        for (size_t i = 0; i < n; ++i) {
            uint32_t id;
            if (!(in >> tag) || tag != "lock" || !Number(in,id) || !project.locks.insert(id).second)
                return fail("Invalid or duplicate element lock");
        }
        if (!ReadRamps(in, project)) return fail("Invalid saved ramps");
    }
    if (!(in >> tag) || tag != "end" || in >> tag) return fail("Missing project end or unexpected additional data");
    if (!Validate(project, error)) return false;
    if (version < 7 && ProjectVersion(project) == 7) return fail("Multiple junctions require project version 7");
    *out = std::move(project);
    if (loadedVersion) *loadedVersion = version;
    return true;
}

// Apply local trimming only to derived geometry. Validation and saves use
// the full authored pad, and baked strips retain their explicit faces.
inline void ShapeProjectPad(stake::Feature& pad, double maxEdge = stake::g_padMaxEdge) {
    stake::ShapePad(pad);
    stake::TrimPad(pad, maxEdge);
}

inline stake::Design Design(const Project& project) {
    stake::Design d;
    d.file = "S&D project";
    if (!Validate(project, &d.error)) return d;
    d.f = project.features;
    for (auto& f : d.f) {
        // Keep the code in the projected name. Two user labels can match,
        // and projection lookups must still resolve the intended surface.
        f.name = f.Code() + " " + (f.name.empty() ? (f.shapedPad ? "Baked pad" : f.pad ? "Pad" : "Road") : f.name);
        for (size_t i = 0; i < f.pts.size(); ++i) {
            f.pts[i].idx = int(i);
            f.pts[i].n = int(i + 1);
        }
        if (f.pad && !f.shapedPad) ShapeProjectPad(f);
    }
    return d;
}

} // namespace independent
