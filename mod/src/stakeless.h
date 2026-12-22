// Standalone, disposable banked road for the zero-stake experiment on the supported public build.
// None of these functions creates a Stick, edits an area or rebuilds a game cache.
#pragma once
#include "bank.h"
#include "junction.h"
#include "pad_transition.h"
#include "dt_game.h"
#include <atomic>
#include <memory>
#include <cstddef>
#include <cstdio>
#include <string>

namespace trial {

// Machine edge returned by the same accessor used for GradeReadout and HoldOnSticks.
// The game's aligned vectors have four lanes, with the fourth lane unused here.
struct alignas(32) Edge {
    double x, y, z, pad;
    float dx, dy, dz, unused, width;
};
static_assert(offsetof(Edge, dx) == 0x20 && offsetof(Edge, width) == 0x30);

inline bool Valid(const Edge& e) {
    const double norm = e.dx*e.dx + e.dy*e.dy + e.dz*e.dz;
    return std::isfinite(e.x) && std::isfinite(e.y) && std::isfinite(e.z) &&
        norm > 0.98 && norm < 1.02 && e.width > 0.1f && e.width <= 12;
}
inline bool Pose(uintptr_t machine, Edge* edge) {
    using Accessor = bool (*)(uintptr_t, Edge*);
    uintptr_t table = 0;
    Accessor get = nullptr;
    if (!machine || !dtg::Rd(machine, &table) || !table ||
        !dtg::Rd(table + (dtg::g_b == &dtg::kPublic ? 0x278 : 0x268), &get) || !get) return false;
    __try { return get(machine, edge) && Valid(*edge); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline bool Supported() {
    return dtg::g_b == &dtg::kPublic &&
        dtg::Is(0xD2B8AA, "41ff9078020000") && dtg::Is(0xD2BDD9, "ff9078020000") &&
        dtg::Is(0x11BE86F, "488d8704060000") && dtg::Is(0x11BE88D, "488d8700060000") &&
        dtg::Is(0x11BE899, "488d87f0050000") && dtg::Is(0x11BE8AC, "e80fccb6ff");
}
inline bool SiteReady(uintptr_t site, bool allowStakes) {
    float step = 0;
    if (!site || !dtg::Rd(site + dtg::g_areasOff + 0x42C, &step) || !(std::abs(step - .02f) < 1e-5f)) return false;
    for (int i = 0; i < 8; ++i) {
        const uintptr_t v = site + dtg::g_areasOff + 8 + i * 32;
        uintptr_t first = 0, last = 0;
        if (!dtg::Rd(v, &first) || !dtg::Rd(v + 8, &last)) return false;
        if (dtg::g_b == &dtg::kPublic) {
            if (last && (!allowStakes || !first || last > 256)) return false;
            continue;
        }
        if (last < first) return false;
        // Native groups may be populated, but the same 25c7 layout must still be present.
        if (first != last && (!allowStakes || !first || (last-first)%24 || (last-first)/24 > 256)) return false;
    }
    return true;
}

inline bool Empty(uintptr_t site) { return SiteReady(site,false); }

// Centre the approach on the cutting edge. The camera selects which way to
// travel along its perpendicular. Level centreline, 6% bank, 12 m transitions.
inline stake::Feature Road(const Edge& e, double heading, double ground) {
    const double angle = heading * align::kPi / 180;
    const double len = std::hypot(e.dx, e.dz);
    double x = -e.dz / len, z = e.dx / len;
    if (x * std::sin(angle) - z * std::cos(angle) < 0) { x = -x; z = -z; }
    stake::Feature f;
    f.name = "Blue road (zero stakes)";
    auto add = [&](double along, double side) {
        const int n = int(f.pts.size()) + 1;
        f.pts.push_back({e.x + along*x - side*z, e.z + along*z + side*x, ground, n, uint32_t(n), 20, 6});
    };
    add(-10, 0); add(35, 0); add(35, 45);
    return f;
}
inline align::Alignment Alignment(const stake::Feature& f) {
    return align::Build(f, 0, [](const stake::P& p) { return p.r; }, 5);
}
inline bank::Surface Surface(const align::Alignment& a) {
    auto s = bank::Make(a, [](const align::Bend& b) { return b.pi.b; }, 12, 1, nullptr, {8,8});
    s.halfWidth = 4;
    return s;
}
inline bool Target(const bank::Surface& s, double x, double z, double* y, double extra=0, double halfBlade=0) {
    bank::Where w;
    if (!bank::Locate(s,x,z,&w)) return false;
    // Only an accepted lateral tip may continue the bank. Clamping its
    // height at the shoulder flattens the commanded tilt on wide blades.
    const double half=bank::WidthAt(s,w.s,2*s.halfWidth)*.5;
    const double margin=junction::Road::TipMargin(extra,halfBlade,half);
    if (!junction::Road::ContainsAt(s,2*s.halfWidth,w,x,z,margin)) return false;
    *y=w.base + bank::Cross(s,w.s)*w.off;
    return std::isfinite(*y);
}

// Match GradeReadout's sign, tip order and offset. Preserve native pitch,
// roll, tool and scale data. Never output a partial set of blade errors.
struct Errors { float plus, minus, centre; };
inline bool Sample(const bank::Surface& s, const Edge& e, float offset, Errors* out, double tipAllowance=0) {
    if (!out || !Valid(e) || !std::isfinite(offset)) return false;
    const double arm=e.width*.5;
    if (!junction::Road::LocalBlade(s,2*s.halfWidth,e.x,e.z,arm*e.dx,arm*e.dz,tipAllowance,arm)) return false;
    auto at = [&](float arm, float* error) {
        double y;
        if (!Target(s, e.x + arm*e.dx, e.z + arm*e.dz, &y, arm==0 ? 0 : tipAllowance, std::abs(arm))) return false;
        *error = float(e.y + arm*e.dy) - float(y) - offset;
        return std::isfinite(*error);
    };
    Errors r;
    if (!at(0, &r.centre) || !at(e.width/2, &r.plus) || !at(-e.width/2, &r.minus)) return false;
    *out = r;
    return true;
}

struct Run {
    uintptr_t site, machine;
    bank::Surface road;
    std::shared_ptr<const junction::Network> fork;
    double tipAllowance = 0;
    bool project = false; // Ctrl+F7 still requires a completely empty site.
    std::shared_ptr<const junction::PadTransition> pad;
    double workingOffset = 0; // immutable vertical translation for this armed pass
    bool Ready() const { return SiteReady(site,project); }
};

// Identify the surface that supplies the centre height. A pad has no
// station. A road reference points into the immutable armed run.
struct Location {
    const bank::Surface* road = nullptr;
    double station = 0, x = 0, z = 0;
    bool SameStretch(const Location& next, double padding=0) const {
        return road==next.road && (!road || bank::StationGap(*road,station,next.station) <=
            junction::Road::LocalReach(std::hypot(x-next.x,z-next.z))+padding);
    }
};
inline Location CentreLocation(const Run& run, const Edge& edge) {
    Location here{nullptr,0,edge.x,edge.z};
    const bank::Surface* road=&run.road;
    bank::Where w;
    if (run.pad) {
        double y;
        if (stake::PadTop(run.pad->pad,edge.x,edge.z,&y)) return here;
        road=&run.pad->road.surface;
    } else if (run.fork) {
        const auto* fork=run.fork->At(edge.x,edge.z);
        if (!fork) return here;
        road=bank::Locate(fork->main.surface,edge.x,edge.z,&w) && fork->main.Contains(w,edge.x,edge.z)
            ? &fork->main.surface : &fork->branch.surface;
        // Different links may own copies of the same fitted road.
        for (const auto* member : run.fork->roads)
            if (member->surface.feature==road->feature) { road=&member->surface; break; }
    }
    if (bank::Locate(*road,edge.x,edge.z,&w)) { here.road=road; here.station=w.s; }
    return here;
}
inline bool Target(const Run& run, double x, double z, double* y) {
    if (!y) return false;
    const bool ok = run.pad ? run.pad->Height(x,z,y) :
        run.fork ? run.fork->Height(x,z,y) : Target(run.road,x,z,y);
    if (ok) *y += run.workingOffset;
    return ok && std::isfinite(*y);
}
inline bool Gradient(const Run& run, double x, double z, double* y, double* dx, double* dz) {
    if (!y) return false;
    const bool ok = run.pad ? run.pad->HeightGrad(x,z,y,dx,dz) :
        run.fork ? run.fork->HeightGrad(x,z,y,dx,dz) :
        Target(run.road,x,z,y) && bank::HeightGrad(run.road,x,z,y,dx,dz);
    if (ok) *y += run.workingOffset;
    return ok && std::isfinite(*y);
}
inline bool Sample(const Run& run, const Edge& e, float offset, Errors* out) {
    if (!out) return false;
    offset += float(run.workingOffset);
    if (!run.fork && !run.pad) return Sample(run.road,e,offset,out,run.tipAllowance);
    if (!Valid(e) || !std::isfinite(offset)) return false;
    junction::Fork::Blade blade;
    const float arm = e.width/2;
    if (run.pad) {
        if (!run.pad->SampleBlade(e.x,e.z,arm*e.dx,arm*e.dz,&blade,run.tipAllowance,arm)) return false;
    } else if (!run.fork->SampleBlade(e.x,e.z,arm*e.dx,arm*e.dz,&blade,run.tipAllowance,arm)) return false;
    Errors r{float(e.y+arm*e.dy)-float(blade.plus)-offset,
             float(e.y-arm*e.dy)-float(blade.minus)-offset,
             float(e.y)-float(blade.centre)-offset};
    if (!std::isfinite(r.plus) || !std::isfinite(r.minus) || !std::isfinite(r.centre)) return false;
    *out = r;
    return true;
}

// One loader-log line on why a blade does or doesn't sample: the edge as the game
// reports it, then the centre and each tip against the run's road (station, distance
// from the centreline, half width, allowed margin, end planes). For a fork or pad the
// geometry is against the linked road and the verdict is the whole-blade Sample.
inline std::string Explain(const Run& run, const Edge& e) {
    std::string out;
    auto add = [&](const char* fmt, auto... v) {
        char buf[256];
        const int n = std::snprintf(buf, sizeof buf, fmt, v...);
        if (n > 0) out.append(buf, size_t(std::min(n, int(sizeof buf) - 1)));
    };
    add("edge=(%.3f,%.3f,%.3f) dir=(%.3f,%.3f,%.3f) width=%.3f allowance=%.2f surface=%s",
        e.x, e.y, e.z, e.dx, e.dy, e.dz, e.width, run.tipAllowance,
        run.pad ? "pad" : run.fork ? "fork" : "road");
    const bool simple = !run.fork && !run.pad;
    const double end = run.road.roadEnd > 0 ? run.road.roadEnd : run.road.total;
    add(" road=%.2f..%.2f closed=%d", run.road.roadStart, end, int(run.road.closed));
    const char* names[] = {"centre", "plus", "minus"};
    const double arms[] = {0, e.width / 2., -e.width / 2.};
    for (int i = 0; i < 3; ++i) {
        const double x = e.x + arms[i] * e.dx, z = e.z + arms[i] * e.dz;
        bank::Where w;
        if (!bank::Locate(run.road, x, z, &w)) { add(" %s=(%.2f,%.2f) unlocated", names[i], x, z); continue; }
        const double half = bank::WidthAt(run.road, w.s, 2 * run.road.halfWidth) * .5;
        const double margin = i ? junction::Road::TipMargin(run.tipAllowance, std::abs(arms[i]), half) : 0;
        const double along = (x - w.fx) * w.tx + (z - w.fz) * w.tz;
        double y = 0;
        const bool ok = i ? Target(run.road, x, z, &y, run.tipAllowance, std::abs(arms[i]))
                          : Target(run, x, z, &y);
        add(" %s=(%.2f,%.2f) s=%.2f d=%.2f half=%.2f margin=%.2f along=%.3f %s", names[i], x, z, w.s, w.d,
            half, margin, along, i && !simple ? "geometry" : ok ? "in" : "OUT");
    }
    {
        Errors r;
        add(" blade=%s", Sample(run, e, 0, &r) ? "in" : "OUT");
    }
    return out;
}
} // namespace trial
