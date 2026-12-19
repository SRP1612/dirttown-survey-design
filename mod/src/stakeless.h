// Standalone, disposable banked road for the zero-stake experiment on 25c7.
// None of these functions creates a Stick, edits an area or rebuilds a game cache.
#pragma once
#include "bank.h"
#include "junction.h"
#include "pad_transition.h"
#include "dt_game.h"
#include <atomic>
#include <memory>
#include <cstddef>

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
        !dtg::Rd(table + 0x268, &get) || !get) return false;
    __try { return get(machine, edge) && Valid(*edge); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
inline bool Supported() {
    return dtg::g_b && !strcmp(dtg::g_b->id, "25c710534b58") &&
        dtg::Is(0xCD0D2A, "41ff9068020000") && dtg::Is(0xCD1259, "ff9068020000") &&
        dtg::Is(0xCD0DA6, "48394808") && dtg::Is(0xCD101A, "c5fa115e0c") &&
        // Per-tick hold refresh passes &height, &gx and &gz to DesignHeightForArea.
        dtg::Is(0x116240A, "488d83d4050000") && dtg::Is(0x1162428, "488d83d0050000") &&
        dtg::Is(0x1162434, "488d83c0050000") && dtg::Is(0x1162447, "e8c4e4b6ff");
}
inline bool SiteReady(uintptr_t site, bool allowStakes) {
    float step = 0;
    if (!site || !dtg::Rd(site + 0x1A3C, &step) || !(std::abs(step - .02f) < 1e-5f)) return false;
    for (int i = 0; i < 8; ++i) {
        const uintptr_t v = site + 0x1618 + i * 32;
        uintptr_t first = 0, last = 0;
        if (!dtg::Rd(v, &first) || !dtg::Rd(v + 8, &last) || last < first) return false;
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
inline bool Target(const bank::Surface& s, double x, double z, double* y) {
    bank::Where w;
    return bank::Height(s, x, z, y, &w) && w.s >= 0 && w.s <= s.total && w.d <= s.halfWidth;
}

// Match GradeReadout's sign, tip order and offset. Preserve native pitch,
// roll, tool and scale data. Never output a partial set of blade errors.
struct Errors { float plus, minus, centre; };
inline bool Sample(const bank::Surface& s, const Edge& e, float offset, Errors* out) {
    if (!Valid(e) || !std::isfinite(offset)) return false;
    auto at = [&](float arm, float* error) {
        double y;
        if (!Target(s, e.x + arm*e.dx, e.z + arm*e.dz, &y)) return false;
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
    std::shared_ptr<const junction::Fork> fork;
    double tipAllowance = 0;
    bool project = false; // Ctrl+F7 still requires a completely empty site.
    std::shared_ptr<const junction::PadTransition> pad;
    bool Ready() const { return SiteReady(site,project); }
};
inline bool Target(const Run& run, double x, double z, double* y) {
    if (run.pad) return run.pad->Height(x,z,y);
    return run.fork ? run.fork->Height(x,z,y) : Target(run.road,x,z,y);
}
inline bool Gradient(const Run& run, double x, double z, double* y, double* dx, double* dz) {
    if (run.pad) return run.pad->HeightGrad(x,z,y,dx,dz);
    if (run.fork) return run.fork->HeightGrad(x,z,y,dx,dz);
    return Target(run.road,x,z,y) && bank::HeightGrad(run.road,x,z,y,dx,dz);
}
inline bool Sample(const Run& run, const Edge& e, float offset, Errors* out) {
    if (!out) return false;
    if (!run.fork && !run.pad) return Sample(run.road,e,offset,out);
    if (!Valid(e) || !std::isfinite(offset)) return false;
    junction::Fork::Blade blade;
    const float arm = e.width/2;
    if (run.pad) {
        if (!run.pad->SampleBlade(e.x,e.z,arm*e.dx,arm*e.dz,&blade,run.tipAllowance)) return false;
    } else if (!run.fork->SampleBlade(e.x,e.z,arm*e.dx,arm*e.dz,&blade,run.tipAllowance)) return false;
    Errors r{float(e.y+arm*e.dy)-float(blade.plus)-offset,
             float(e.y-arm*e.dy)-float(blade.minus)-offset,
             float(e.y)-float(blade.centre)-offset};
    if (!std::isfinite(r.plus) || !std::isfinite(r.minus) || !std::isfinite(r.centre)) return false;
    *out = r;
    return true;
}
inline std::atomic<std::shared_ptr<const Run>> active;
inline std::atomic<uint64_t> samples{0}, captures{0}, refreshes{0};
inline std::atomic<uint64_t> nativeReadouts{0}, rejectedRefreshes{0};
inline std::atomic<uintptr_t> heldMachine{0};
inline std::atomic<bool> lost{false};

// Only the synchronous STD toggle may provide the game's capture colour
// and height. Zero is a return value for its 0..7 selector, never a reserved
// colour. The normal grid, cab display and manual captures stay native.
struct Capture {
    const Run* run;
    bool selected = false, answered = false;
    float height = 0;
};
inline thread_local Capture* capture = nullptr;
inline bool Select(uintptr_t site, float x, float z) {
    auto* c = capture;
    if (!c || !c->run || c->run->site != site || !c->run->Ready()) return false;
    double h;
    if (!Target(*c->run, x, z, &h)) return false;
    c->height = float(h);
    return c->selected = true;
}

// 25c7 +1162447 rechecks the held design every simulation tick. A failed
// query clears Hold grade before the blade can use the next readout.
// Its sampler also handles grid and HUD queries. Only answer the exact
// triplet of outputs for the machine that completed our explicit capture.
enum class Reply { Native, Answered, Reject };
inline Reply Refresh(const void* sticks, const void* cache, const void* ctx, float x, float z,
                    float* h, float* gx, float* gz) {
    const auto m = heldMachine.load();
    if (!m || uintptr_t(h) != m + 0x5C0 || uintptr_t(gx) != m + 0x5D0 || uintptr_t(gz) != m + 0x5D4)
        return Reply::Native;
    auto run = active.load();
    if (!run || run->machine != m || uintptr_t(ctx) != run->site + 0x1A3C) return Reply::Native;
    // From here the game is updating our captured machine's three fields.
    // An invalid target must release hold, never fall through to a nearby native design.
    auto reject = [&] {
        if (active.load() == run && heldMachine.load() == m) {
            lost = true;
            ++rejectedRefreshes;
        }
        return Reply::Reject;
    };
    if (uintptr_t(sticks) != run->site + 0x1618 || uintptr_t(cache) != run->site + 0x1710)
        return reject();
    uint8_t holding = 0, level = 0;
    int pick = -2;
    double y, dx, dz;
    if (lost || !run->Ready() || !dtg::Rd(m + 0x5BC, &holding) || holding != 1 ||
        !dtg::Rd(m + 0x5C4, &level) || level || !dtg::Rd(m + 0x5DC, &pick) || pick != -1 ||
        !Gradient(*run, x, z, &y, &dx, &dz) ||
        !std::isfinite(float(y)) || !std::isfinite(float(dx)) || !std::isfinite(float(dz)) ||
        heldMachine.load() != m || active.load() != run) return reject();
    *h = float(y);
    *gx = float(dx);
    *gz = float(dz);
    ++refreshes;
    return Reply::Answered;
}

inline bool Read(const Run& run, uintptr_t machine, void* out) {
    Edge e{};
    float offset;
    uint8_t holding, level;
    int pick;
    Errors v;
    if (machine != run.machine || !run.Ready() || !dtg::Rd(machine + 0x5DC, &pick) || pick != -1 ||
        !dtg::Rd(machine + 0x5BC, &holding) || !dtg::Rd(machine + 0x5C4, &level) || (holding && level) ||
        !dtg::Rd(machine + 0x5D8, &offset) || !Pose(machine, &e) ||
        !Sample(run, e, offset, &v) || active.load().get() != &run) return false;
    if (*static_cast<uint8_t*>(out)) ++nativeReadouts;
    memcpy(static_cast<uint8_t*>(out) + 4, &v, sizeof v);
    *static_cast<uint8_t*>(out) = 1;
    ++samples;
    return true;
}
} // namespace trial
