// bladehook.h - "blades follow curves": the machines' grade hold (and the grade grid) take the mod's curved and
// banked road surface (bank.h) instead of the game's straight chords, for road colours with a fitted curve.
//
// How (dev/research/blade_follow_2026-12-13.md): every design-height query of the game goes through one sampler,
// DesignHeightGrad(sticks, cache, ctx, x, z, &h, &gx, &gz). It is called from 6 places: the per-colour wrapper
// (the grade grid, the mod's own gamefn::Height), the per-edge target (the cab's target line), the grade readout
// that the hold's servo reads (blade centre and both ends: 3 calls) and the "hold on the sticks" capture. The
// loader's HookCall sends those 6 calls here (chained: CAEG Smooth Grading hooks the same 6 calls; whichever mod
// hooked last is called first, so this mod hooks late, on its first frame with the setting on). For a road colour
// with a fitted curve the mod's surface answers; anything else (pads, straight roads, curves off, an unknown
// colour, the setting off) goes on to the next in the chain, untouched.
// Also "pad max edge m" (padtrim.h): a pad colour that lost long triangles is answered with the trimmed pad, so
// the hold and the grid match what the mod draws. Pads with nothing trimmed stay the game's.
//
// "Nearest" hold colour (dev/research/blade_follow_2026-12-13.md): the game's NearestColour(g, x, z) picks the colour
// of the nearest STICK, with no distance limit, so a road with sticks far apart loses the hold to a pad's sticks
// beside it (2026-12-14 session: the dozer on the red curve went to the blue dugout's level). Its 3 calls (the hold's
// colour, the hold capture, a display) come here too: within road half width + 1 m of a curved road's centreline
// (this mod's curve, inside its stations) prefer the closest curve, respecting the game's closer road or a pad in the extra metre. Else the
// game's choice stands (in the dugout: its pad). Only while the curves are on (the snapshot has roads).
//
// Addresses per game build, keyed by ml->game_id; each checked against byte patterns before HookCall (which
// checks the call itself again). Unknown build or a mismatch: off, logged once.
#pragma once
#include "bank.h"
#include "padtrim.h"
#include "dt_game.h"
#include "stakeless.h"
#include "grade_vehicle.h"
#include <atomic>
#include <memory>

// Historical native-hold pilot, retained for the offline replay fixtures only.
namespace trial {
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

namespace blade {

struct HookBuild { const char* id; uint32_t grad; uint32_t site[6]; };
inline const HookBuild kHookBuilds[] = {
    // 5c25: the 6 sites as dev/research/stick_functions.md section 4 lists them (and CAEG Smooth Grading hooks them)
    { "5c25db8fe242", 0x4CA250, {0xC687F1, 0xC689C9, 0xC68E47, 0xC68F0C, 0xC68FB6, 0xC691DE} },
    // 25c7 (0.2.0, 2026-12-13 18:32): found by the same patterns; every site sits at the same offset in its function
    { "25c710534b58", 0x513E50, {0xCD0971, 0xCD0B49, 0xCD0FC7, 0xCD108C, 0xCD1136, 0xCD135E} },
    // 6b14 (0.2.0 staging3 27489676, 2026-12-17): same patterns and function offsets; machine fields +0x30, areas +0x40
    { "6b14b4017d86", 0x562F50, {0xD54CE1, 0xD54EB9, 0xD55337, 0xD553FC, 0xD554A6, 0xD556CE} },
};
inline const char* const kSiteName[6] = {"colour height (grid)", "edge target (cab line)", "readout centre", "readout end 1",
                                         "readout end 2", "hold capture"};
// each site's function starts kFnOff bytes before it with these bytes (the same in both builds)
inline const uint32_t kFnOff[6] = {0x61, 0x79, 0x3D7, 0x49C, 0x546, 0x12E};
inline const char* const kFnPat[6] = {
    "4883ec4831c083fa0777",                 // DesignHeightForArea(g, area, x, z, &h, &gx, &gz)
    "4883ec4880babc05000000",               // EdgeTarget(g, machine, area, x, z, &h): level hold or the design
    "415541545557565348" "81ec08010000",    // GradeReadout(&out, g, machine): blade centre / ends -> machine+0x5E0
    "415541545557565348" "81ec08010000",
    "415541545557565348" "81ec08010000",
    "5756534881ecd0000000488b02",           // HoldOnSticks(g, machine): logs "hold: on the sticks, ..."
};
inline const char* const kGradPat = "555756534883ec68c5f81174245048" "8b8424b8000000";   // DesignHeightGrad, fn+0

using GradFn = bool (*)(const void* sticks, const void* cache, const void* ctx, float x, float z, float* h, float* gx, float* gz);
inline GradFn g_orig[6] = {};
inline bool g_hooked[6] = {};
inline std::atomic<bool> g_on{false};        // a snapshot is live (curves and / or trimmed pads)
inline std::atomic<bool> g_stdTracking{false}; // true = STD Contour Tracking owns road surfaces & Nearest; false = pure in-game tracking
inline int g_state = 0;                      // 0 not tried, 1 hooked (some or all sites), -1 off (build / patterns)

// what the hooks answer: per colour, the surface and the state of the game's sticks it was built from
struct Snap {
    uintptr_t g = 0;                         // the game's stick object (areas - 0x1610)
    struct A {
        bool on = false; bool pad = false; bool customPath = false;
        uint32_t gen = 0; size_t count = 0;
        bank::Surface s;
        std::vector<bank::Surface> extra;    // additional chains in the same colour (roadpath.h)
        padtrim::Surface p;
    } a[8];
    double reach = 5;                        // Nearest: a curved road wins within this of its centreline (half width + 1 m)
};
inline SRWLOCK g_lk = SRWLOCK_INIT;
inline std::shared_ptr<const Snap> g_snap;
inline std::atomic<uint64_t> g_calls{0}, g_ours{0}, g_oursPad{0};
inline std::atomic<uint64_t> g_nearCalls{0}, g_nearRoad{0}, g_nearChanged{0};   // Nearest: asked, a road answered, not the game's pick   // for the log (g_ours: curves; the FOLLOWING CURVES lamp)
// Implement contour-plane tracking telemetry (from GradeReadout): tracks whether the seated machine's active contour hold is staying on plane
inline std::atomic<uintptr_t> g_controlledMachine{0}; // seated/controlled machine pointer from ml->Controlled(site) (0 = none)
inline std::atomic<uint64_t> g_holdActiveAt{0};   // tick ms when controlled machine last had contour hold active (not level mode)
inline std::atomic<uint64_t> g_holdEngagedAt{0};  // tick ms when contour hold started (0 = not holding); used for engage-settle grace window
inline std::atomic<uint64_t> g_holdOffSince{0};   // tick ms when edge continuously exceeded g_offPlaneM (0 = on plane)
inline std::atomic<uint64_t> g_holdOffAt{0};      // tick ms when edge was last seen exceeding g_offPlaneM
inline std::atomic<int> g_holdErrMm{0};           // latest max |edge - design| in mm while holding
inline std::atomic<int> g_holdCtrErrMm{0};        // latest centre |ctr| in mm while holding
inline std::atomic<int> g_holdTipErrMm{0};        // latest max tip |e1|, |e2| in mm while holding
inline std::atomic<bool> g_holdOnCorridor{false}; // true if last controlled GradeReadout sampled an STD surface
inline constexpr float kOffPlaneM = 0.15f;        // default 15 cm off the contour plane = cannot maintain following
inline constexpr uint64_t kEngageSettleMs = 1000; // grace window after engaging hold while blade/bucket lowers to plane
inline std::atomic<float> g_offPlaneM{kOffPlaneM}; // user-configurable OFF PLANE tolerance (m)
inline thread_local bool g_readoutRoad = false; // the blade centre sampled an STD road

// Dirt Town's Hold grade action validates the seat, tool and driver. Check the
// entry, branch to HoldOnSticks and release before allowing either operation.
using ToggleFn = int (*)(uintptr_t site);
inline ToggleFn toggleGrade = nullptr;
inline bool readHooked = false;
inline void InitGradeControl(const MLApi* ml, const char* mod) {
    if (!dtg::g_b || !ml->game || !ml->Controlled) return;
    const bool staging = !strcmp(dtg::g_b->id, "6b14b4017d86");
    if (!staging && strcmp(dtg::g_b->id, "25c710534b58")) return;
    const uint32_t capture = staging ? 0xD555A0 : 0xCD1230;
    const uint32_t action = capture + 0x420;
    if (dtg::Is(capture, kFnPat[5]) &&
        dtg::Is(action, staging ? "4883ec384989c883b9a0580100020f8584000000" : "4883ec384989c883b9f0540100020f8584000000") &&
        dtg::Is(action + 0x80, staging ? "80baec05000000751f4c89c14883c438e94bfbffff" : "80babc05000000751f4c89c14883c438e94bfbffff") &&
        dtg::Is(action + 0xA8, staging ? "31c0c682ec05000000" : "31c0c682bc05000000"))
        toggleGrade = (ToggleFn)(ml->game + action);
    ml->Log(mod, "STD Hold grade action: %s", toggleGrade ? "verified" : "unavailable, use in-game control");
}

using grade_vehicle::Vehicle;
using grade_vehicle::Holding;
inline void ResetTelemetry() {
    g_holdEngagedAt = 0; g_holdActiveAt = 0; g_holdOffSince = 0; g_holdOffAt = 0; g_holdOnCorridor = false;
}
inline bool Following(uint64_t now) {
    return g_stdTracking && g_holdOnCorridor && now - g_holdActiveAt.load() < 750;
}

// The readout reports a sample only. Invoke the game action from the main
// thread, outside the sampler, after checking the seat again.
inline std::atomic<uintptr_t> g_roadSample{0}; // machine, 0 awaiting readout, UINTPTR_MAX invalid

// Main thread only (frame and simulation tick). Only an
// explicit toggle requests capture. Never carry one to another seat or site.
struct Control {
    uintptr_t site = 0, machine = 0;
    uint64_t deadline = 0;
    bool owned = false;
    void Release() {
        trial::heldMachine = 0;
        deadline = 0;
        if (owned && toggleGrade && Vehicle(site) == machine && Holding(machine)) toggleGrade(site);
        owned = false;
        ResetTelemetry();
    }
    bool Seat(uintptr_t s, uintptr_t m, bool resetHold = true) {
        if (site == s && machine == m) return false;
        trial::heldMachine = 0;
        *this = {s, m};
        ResetTelemetry();
        g_controlledMachine = m;
        if (resetHold && m && toggleGrade && Vehicle(s) == m && Holding(m)) toggleGrade(s);
        return true;
    }
    void Request(uint64_t now) {
        g_roadSample = 0;
        deadline = now + 500;
    }
    void Capture(uint64_t now) {
        const auto sample = g_roadSample.load();
        if (!deadline || (!sample && now <= deadline)) return;
        const bool fresh = now <= deadline;
        deadline = 0;
        int pick = -2;
        uint8_t on = 1;
        if (!fresh || !machine || sample != machine || !toggleGrade || Vehicle(site) != machine ||
            !dtg::Rd(machine + 0x5DC + dtg::g_machShift, &pick) || pick < -1 || pick > 7 ||
            !dtg::Rd(machine + 0x5BC + dtg::g_machShift, &on) || on) return;
        auto run = trial::active.load();
        if (!run) {
            owned = toggleGrade(site) == 0 && Holding(machine);
            return;
        }
        if (run->machine != machine || run->site != site || pick != -1 ||
            trial::lost || !run->Ready()) return;
        trial::Capture attempt{run.get()};
        trial::capture = &attempt;
        const int result = toggleGrade(site);
        trial::capture = nullptr;
        owned = Holding(machine);
        if (result || !owned || !attempt.answered) {
            Release();
            trial::lost = true;
        } else {
            trial::heldMachine = machine;
            ++trial::captures;
        }
    }
};
inline Control control;

// an area's mode (1 road), the game's rebuild generation and its stick count; read under SEH
inline bool ReadArea(uintptr_t g, int area, uint8_t* mode, uint32_t* gen, size_t* count) {
    __try {
        const uintptr_t areas = g + dtg::g_areasOff;
        const uintptr_t blk = areas + uintptr_t(area) * 0x20;
        *mode = *(const uint8_t*)blk;
        const uintptr_t b = *(const uintptr_t*)(blk + 8), e = *(const uintptr_t*)(blk + 16);
        *gen = *(const uint32_t*)(areas + 0x400);
        *count = e >= b ? (e - b) / 24 : 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// which colour a sampler call is for: sticks = areas+8+area*0x20, cache = areas+0x100+area*0x60, ctx = areas+0x42C
inline bool Identify(const void* sticks, const void* cache, const void* ctx, uintptr_t* g, int* area) {
    const uintptr_t c = (uintptr_t)ctx;
    if (c < 0x10000) return false;
    const uintptr_t areas = c - 0x42C, off = (uintptr_t)sticks - (areas + 8);
    if (off % 0x20 || off / 0x20 > 7) return false;
    const int a = int(off / 0x20);
    if ((uintptr_t)cache != areas + 0x100 + uintptr_t(a) * 0x60) return false;
    float step = 0;
    if (!dtg::Rd(c, &step) || std::fabs(step - 0.02f) > 1e-4f) return false;   // the height step: this is the stick object
    *g = areas - dtg::g_areasOff; *area = a;
    return true;
}

template <class Fn> inline void ForEachRoad(const Snap::A& a, Fn&& fn) {
    if (!a.s.el.empty()) fn(a.s);
    for (const auto& ex : a.extra) if (!ex.el.empty()) fn(ex);
}

inline double Ease(double t) {
    t = std::clamp(t, 0., 1.);
    return t * t * (3 - 2 * t);
}

// Multi-chain road height & gradient for one colour: fast-path for 1 chain, smoothstep blend near T-junctions for N chains.
inline bool RoadHeightGrad(const Snap::A& a, double reach, double x, double z, double* h, double* gx, double* gz) {
    if (a.extra.empty()) return bank::HeightGrad(a.s, x, z, h, gx, gz);
    const double R = reach > 0 ? reach : 5.0;
    struct Cand { const bank::Surface* s; double w, dist; };
    std::vector<Cand> cands;
    double nearestIn = R;
    const bank::Surface* bestAny = nullptr;
    double bestAnyD = 1e300;
    ForEachRoad(a, [&](const bank::Surface& s) {
        bank::Where w;
        if (!bank::Locate(s, x, z, &w)) return;
        if (w.d < bestAnyD) { bestAnyD = w.d; bestAny = &s; }
        if (w.d >= R || w.s < 0 || w.s > s.total) return;
        const double ends = s.closed ? 1.0 : Ease(std::min(w.s, s.total - w.s));
        const double wt = ends * Ease(R - w.d);
        if (wt <= 0) return;
        const double effD = w.d + (R - w.d) * (1.0 - ends);
        nearestIn = std::min(nearestIn, effD);
        cands.push_back({&s, wt, effD});
    });
    if (cands.empty()) return bestAny && bank::HeightGrad(*bestAny, x, z, h, gx, gz);
    double sum = 0;
    for (auto& c : cands) { c.w *= Ease(1.0 + nearestIn - c.dist); sum += c.w; }
    if (!(sum > 0)) return bestAny && bank::HeightGrad(*bestAny, x, z, h, gx, gz);
    double yh = 0, yx = 0, yz = 0;
    for (const auto& c : cands) {
        if (!(c.w > 0)) continue;
        double ch = 0, cgx = 0, cgz = 0;
        if (!bank::HeightGrad(*c.s, x, z, &ch, gx ? &cgx : nullptr, gz ? &cgz : nullptr)) continue;
        const double f = c.w / sum;
        yh += f * ch; yx += f * cgx; yz += f * cgz;
    }
    *h = yh;
    if (gx) *gx = yx;
    if (gz) *gz = yz;
    return true;
}

inline bool Ours(const void* sticks, const void* cache, const void* ctx, float x, float z, float* h, float* gx, float* gz) {
    if (!g_on.load(std::memory_order_relaxed) || !h || !std::isfinite(x) || !std::isfinite(z)) return false;
    g_calls.fetch_add(1, std::memory_order_relaxed);
    uintptr_t g = 0; int area = -1;
    if (!Identify(sticks, cache, ctx, &g, &area)) return false;
    std::shared_ptr<const Snap> sp;
    AcquireSRWLockShared(&g_lk); sp = g_snap; ReleaseSRWLockShared(&g_lk);
    if (!sp || sp->g != g) return false;
    const Snap::A& a = sp->a[area];
    if (!a.on) return false;
    if (!a.pad && !g_stdTracking.load(std::memory_order_relaxed)) return false;   // STD contour tracking off: pass road queries straight to the game
    uint8_t mode = 0; uint32_t gen = 0; size_t count = 0;
    if (!ReadArea(g, area, &mode, &gen, &count) || mode != (a.pad ? 0 : 1) || gen != a.gen || count != a.count) return false;   // changed since
    double hh = 0, ggx = 0, ggz = 0;
    if (a.pad) padtrim::HeightGrad(a.p, x, z, &hh, gx ? &ggx : nullptr, gz ? &ggz : nullptr);   // outside: level from its edge
    else if (!RoadHeightGrad(a, sp->reach, x, z, &hh, gx ? &ggx : nullptr, gz ? &ggz : nullptr)) return false;
    *h = float(hh);
    if (gx) *gx = float(ggx);
    if (gz) *gz = float(ggz);
    (a.pad ? g_oursPad : g_ours).fetch_add(1, std::memory_order_relaxed);
    return true;
}
// The active hold caches its colour (+5C8), so a NearestColour call need not precede
// a sample. Scope the choice to one GradeReadout, including nested calls. Use the
// centre's weights at both blade ends so crossing a seam doesn't twist the blade.
struct Readout {
    uintptr_t g;
    std::shared_ptr<const Snap> snap;
    int area = -1;
    double weight[8]{};
};
inline thread_local Readout* current = nullptr;
using ReadFn = void* (*)(void*, void*, void*);
inline ReadFn originalRead = nullptr;
inline void* ReadHook(void* out, void* g, void* machine) {
    Readout r{uintptr_t(g)};
    struct Restore {
        Readout* old;
        bool oldUsed;
        ~Restore() { current = old; g_readoutRoad = oldUsed; }
    } restore{current, g_readoutRoad};
    const bool stdOn = g_on.load(std::memory_order_relaxed) && g_stdTracking.load(std::memory_order_relaxed);
    int colour = 0;
    current = stdOn && machine && dtg::Rd(uintptr_t(machine) + 0x5DC + dtg::g_machShift, &colour) && colour == -1 ? &r : nullptr;
    g_readoutRoad = false;
    void* ret = originalRead(out, g, machine);
    if (stdOn && machine && out) {
        const uintptr_t ctrl = g_controlledMachine.load(std::memory_order_relaxed);
        if (uintptr_t(machine) == ctrl) {
            uint8_t levelMode = 0, valid = 0;
            // Keep native pose telemetry. A project may overlap a valid native
            // surface, but all three errors must come from one captured surface.
            if (auto run = trial::active.load(); run && run->site == uintptr_t(g) && run->machine == ctrl) {
                const bool owned = trial::heldMachine.load() == ctrl;
                const bool manual = !owned && Holding(ctrl);
                auto& validByte = *static_cast<uint8_t*>(out);
                g_readoutRoad = !manual && !trial::lost && (run->project || !validByte) && trial::Read(*run, ctrl, out);
                if (!g_readoutRoad) {
                    // Never feed native errors to the servo while we own hold.
                    // A manual hold started during capture keeps its native data.
                    if (owned) validByte = 0;
                    trial::lost = true;
                }
            }
            const bool ok = dtg::Rd(uintptr_t(out), &valid) && valid;
            g_roadSample = ok && g_readoutRoad ? ctrl : UINTPTR_MAX;
            const bool active = ok && Holding(ctrl) &&
                                dtg::Rd(ctrl + 0x5C4 + dtg::g_machShift, &levelMode) && !levelMode;
            if (!active) {
                g_holdEngagedAt.store(0, std::memory_order_relaxed);
                g_holdOffSince.store(0, std::memory_order_relaxed);
                g_holdOnCorridor.store(false, std::memory_order_relaxed);
            } else {
                float e1 = 0, e2 = 0, ctr = 0;
                if (dtg::Rd(uintptr_t(out) + 0x04, &e1) && dtg::Rd(uintptr_t(out) + 0x08, &e2) && dtg::Rd(uintptr_t(out) + 0x0C, &ctr)) {
                    const float ctrErr = std::fabs(ctr);
                    const float tipErr = (std::max)(std::fabs(e1), std::fabs(e2));
                    const float err = (std::max)(ctrErr, tipErr);
                    if (std::isfinite(err)) {
                        const uint64_t now = GetTickCount64();
                        uint64_t zero = 0;
                        g_holdEngagedAt.compare_exchange_strong(zero, now, std::memory_order_relaxed);
                        const uint64_t engagedAt = g_holdEngagedAt.load(std::memory_order_relaxed);
                        const bool settled = engagedAt > 0 && now >= engagedAt && (now - engagedAt) >= kEngageSettleMs;
                        const bool onCorridor = g_readoutRoad;
                        const float tol = std::clamp(g_offPlaneM.load(std::memory_order_relaxed), 0.02f, 2.0f);
                        g_holdActiveAt.store(now, std::memory_order_relaxed);
                        g_holdErrMm.store(int(std::lround(err * 1000.0f)), std::memory_order_relaxed);
                        g_holdCtrErrMm.store(int(std::lround(ctrErr * 1000.0f)), std::memory_order_relaxed);
                        g_holdTipErrMm.store(int(std::lround(tipErr * 1000.0f)), std::memory_order_relaxed);
                        g_holdOnCorridor.store(onCorridor, std::memory_order_relaxed);
                        if (onCorridor && settled && err > tol) {
                            uint64_t z2 = 0;
                            g_holdOffSince.compare_exchange_strong(z2, now, std::memory_order_relaxed);
                            g_holdOffAt.store(now, std::memory_order_relaxed);
                        } else {
                            g_holdOffSince.store(0, std::memory_order_relaxed);
                        }
                    }
                }
            }
        }
    }
    return ret;
}

inline bool Live(const Snap& sn, int i) {
    const auto& a = sn.a[i];
    uint8_t mode; uint32_t gen; size_t count;
    return a.count && ReadArea(sn.g, i, &mode, &gen, &count) && mode == (a.pad ? 0 : 1)
        && gen == a.gen && count == a.count;
}
inline bool Weights(Readout& r, const Snap& sn, int area, double x, double z) {
    double dist[8]{}, nearest = sn.reach, coverage = 0;
    int pad = -1;
    bool haveRoad = false;
    if (!Live(sn, area)) return false;
    for (int i = 0; i < 8; ++i) {
        const auto& a = sn.a[i];
        if (a.pad || !Live(sn, i)) continue;
        haveRoad = true;
        double bestW = 0, bestEff = sn.reach;
        ForEachRoad(a, [&](const bank::Surface& s) {
            bank::Where w;
            if (!bank::Locate(s, x, z, &w) || w.d >= sn.reach || w.s < 0 || w.s > s.total) return;
            const double ends = s.closed ? 1 : Ease(std::min(w.s, s.total - w.s));
            const double wt = ends * Ease(sn.reach - w.d);
            if (wt <= 0) return;
            const double eff = w.d + (sn.reach - w.d) * (1 - ends);
            if (wt > bestW) { bestW = wt; bestEff = eff; }
        });
        if (bestW <= 0) continue;
        r.weight[i] = bestW;
        dist[i] = bestEff;
        nearest = std::min(nearest, dist[i]);
        coverage = std::max(coverage, r.weight[i]);
    }
    if (!haveRoad || (!coverage && sn.a[area].pad)) return false;
    if (coverage < 1) for (int i = 0; i < 8; ++i) {
        const auto& a = sn.a[i];
        if (!a.pad || !Live(sn, i)) continue;
        for (size_t k = 0; k < a.p.tri.size(); ++k)
            if (padtrim::In(a.p, k, x, z)) { pad = i; break; }
        if (pad >= 0) break; // stable colour order in overlapping pads
    }
    double sum = 0;
    for (int i = 0; i < 8; ++i)
        sum += (r.weight[i] *= Ease(1 + nearest - dist[i]));
    if (sum > 0) for (auto& w : r.weight) w = w / sum * (pad < 0 ? 1 : coverage);
    if (pad >= 0) r.weight[pad] = 1 - coverage;
    return (sum > 0 || pad >= 0) && r.weight[area] < 1;
}

inline bool Follow(int site, const void* sticks, const void* cache, const void* ctx, float x, float z,
                   float* h, float* gx, float* gz) {
    auto& r = *current;
    uintptr_t g; int area;
    if (!h || !g_on.load() || !std::isfinite(x) || !std::isfinite(z) ||
        !Identify(sticks, cache, ctx, &g, &area) || g != r.g) return false;
    AcquireSRWLockShared(&g_lk); auto sn = g_snap; ReleaseSRWLockShared(&g_lk);
    if (!sn || sn->g != g) return false;
    if (site == 2) {
        r = Readout{g};
        if (!Weights(r, *sn, area, x, z)) return false;
        r.snap = sn; r.area = area;
    }
    if (r.snap != sn || r.area != area || !Live(*sn, area)) return false;
    double y = 0, dx = 0, dz = 0;
    for (int i = 0; i < 8; ++i) {
        const double w = r.weight[i];
        if (!(w > 0)) continue;
        if (!Live(*sn, i)) return false;
        const uintptr_t areas = g + dtg::g_areasOff;
        const void* st = (const void*)(areas + 8 + i * 0x20);
        const void* ca = (const void*)(areas + 0x100 + i * 0x60);
        float v = 0, u = 0, t = 0;
        const auto sample = sn->a[i].on ? &Ours : g_orig[site];
        if (!sample(st, ca, ctx, x, z, &v, gx ? &u : nullptr, gz ? &t : nullptr) ||
            !std::isfinite(v) || !std::isfinite(u) || !std::isfinite(t)) return false;
        y += w * v; dx += w * u; dz += w * t;
    }
    AcquireSRWLockShared(&g_lk); const bool valid = sn == g_snap; ReleaseSRWLockShared(&g_lk);
    if (!valid || !g_on.load() || !Live(*sn, area)) return false;
    *h = float(y);
    if (gx) *gx = float(dx);
    if (gz) *gz = float(dz);
    return true;
}
template <int I> bool Hook(const void* sticks, const void* cache, const void* ctx, float x, float z, float* h, float* gx, float* gz) {
    if constexpr (I == 0) {
        if (g_stdTracking.load(std::memory_order_relaxed)) {
            const auto reply = trial::Refresh(sticks, cache, ctx, x, z, h, gx, gz);
            if (reply != trial::Reply::Native) return reply == trial::Reply::Answered;
        }
    }
    if constexpr (I == 5) {
        auto* c = trial::capture;
        if (c && c->run && uintptr_t(ctx) == c->run->site + 0x1A3C) {
            if (!c->selected || c->answered || !h || gx || gz || trial::lost ||
                uintptr_t(sticks) != c->run->site + 0x1618 || uintptr_t(cache) != c->run->site + 0x1710)
                return false;
            *h = c->height;
            c->answered = true;
            return true;
        }
    }
    if constexpr (I >= 2 && I <= 4)
        if (current && Follow(I, sticks, cache, ctx, x, z, h, gx, gz)) {
            if constexpr (I == 2) for (int j = 0; j < 8; ++j) {
                const auto& a = current->snap->a[j];
                if (current->weight[j] > 0 && a.on && !a.pad) g_readoutRoad = true;
            }
            return true;
        }
    if (Ours(sticks, cache, ctx, x, z, h, gx, gz)) {
        if constexpr (I == 2) {
            uint8_t mode = 0;
            g_readoutRoad = dtg::Rd(uintptr_t(sticks) - 8, &mode) && mode == 1;
        }
        return true;
    }
    return g_orig[I] ? g_orig[I](sticks, cache, ctx, x, z, h, gx, gz) : false;
}
inline void* const kHooks[6] = {(void*)&Hook<0>, (void*)&Hook<1>, (void*)&Hook<2>, (void*)&Hook<3>, (void*)&Hook<4>, (void*)&Hook<5>};

// ---- "Nearest" hold colour
// the curved road whose centreline is within reach of (x, z), the nearest; -1: none (the game's choice stands)
struct NearTrace {
    float x = 0, z = 0;
    int game = -1, curve = -1, result = -1;
    double distance = -1, reach = 0;
    const char* reason = "game";
    ULONGLONG at = 0;
};
inline SRWLOCK g_traceLock = SRWLOCK_INIT;
inline NearTrace g_trace[3];
inline int NearRoad(const Snap& sn, float x, float z, int game = -1, NearTrace* trace = nullptr) {
    int best = -1; double bestD = sn.reach;
    for (int ar = 0; ar < 8; ar++) {
        const Snap::A& a = sn.a[ar];
        if (!a.on || a.pad) continue;
        bool eligible = a.customPath;
        if (!eligible) ForEachRoad(a, [&](const bank::Surface& s) { if (s.Curved()) eligible = true; });
        if (!eligible) continue;
        uint8_t mode = 0; uint32_t gen = 0; size_t count = 0;
        if (!ReadArea(sn.g, ar, &mode, &gen, &count) || mode != 1 || gen != a.gen || count != a.count) continue;   // changed since
        ForEachRoad(a, [&](const bank::Surface& s) {
            if (!a.customPath && !s.Curved()) return;
            bank::Where w;
            if (!bank::Locate(s, x, z, &w) || w.s < 0 || w.s > s.total) return;   // past the road's ends: not on it
            if (w.d <= bestD) { bestD = w.d; best = ar; }
        });
    }
    if (best < 0) return -1;
    if (trace) { trace->curve = best; trace->distance = bestD; trace->reason = "curve"; }
    if (game < 0 || game >= 8 || game == best) return best;
    const auto& a = sn.a[game];
    uint8_t mode = 0; uint32_t gen = 0; size_t count = 0;
    if (!a.count || !ReadArea(sn.g, game, &mode, &gen, &count) || gen != a.gen ||
        count != a.count || mode != (a.pad ? 0 : 1)) return best;
    if (a.pad) {
        // Only the extra metre yields. Never treat extrapolated pad heights as coverage.
        if (bestD > sn.reach - 1.0)
            for (size_t k = 0; k < a.p.tri.size(); ++k)
                if (padtrim::In(a.p, k, x, z)) {
                    if (trace) trace->reason = "pad-edge";
                    return -1;
                }
    } else {
        double minD = 1e300;
        bool anyCurved = a.customPath;
        ForEachRoad(a, [&](const bank::Surface& s) {
            if (s.Curved()) anyCurved = true;
            bank::Where w;
            if (bank::Locate(s, x, z, &w) && w.s >= 0 && w.s <= s.total && w.d < minD) minD = w.d;
        });
        if (minD <= bestD) {
            if (trace) trace->reason = "closer-or-equal-road";
            return a.on && anyCurved ? game : -1;
        }
    }
    return best;
}
using NearFn = int (*)(void* g, float x, float z);
constexpr int kNearSites = 3;
inline NearFn g_nearOrig[kNearSites] = {};
inline bool g_nearHooked[kNearSites] = {};
template <int I> int NearHook(void* g, float x, float z) {
    if constexpr (I == 1) {
        auto* c = trial::capture;
        if (c && c->run && c->run->site == uintptr_t(g))
            return trial::Select(uintptr_t(g), x, z) ? 0 : -1;
    }
    const int game = g_nearOrig[I](g, x, z);
    if (!g_on.load(std::memory_order_relaxed) || !g_stdTracking.load(std::memory_order_relaxed) || !std::isfinite(x) || !std::isfinite(z)) return game;
    g_nearCalls.fetch_add(1, std::memory_order_relaxed);
    std::shared_ptr<const Snap> sp;
    AcquireSRWLockShared(&g_lk); sp = g_snap; ReleaseSRWLockShared(&g_lk);
    if (!sp || sp->g != (uintptr_t)g) return game;
    NearTrace t;
    t.game = game; t.x = x; t.z = z; t.reach = sp->reach;
    const int road = NearRoad(*sp, x, z, game, &t);
    t.result = road < 0 ? game : road;
    t.at = GetTickCount64();
    if (TryAcquireSRWLockExclusive(&g_traceLock)) {
        g_trace[I] = t;
        ReleaseSRWLockExclusive(&g_traceLock);
    }
    if (road < 0) return game;
    g_nearRoad.fetch_add(1, std::memory_order_relaxed);
    if (road != game) g_nearChanged.fetch_add(1, std::memory_order_relaxed);
    return road;
}
inline void* const kNearHooks[kNearSites] = {(void*)&NearHook<0>, (void*)&NearHook<1>, (void*)&NearHook<2>};
struct NearBuild { const char* id; uint32_t fn; uint32_t site[kNearSites]; };
inline const NearBuild kNearBuilds[] = {
    { "25c710534b58", 0x1172010, {0xCD0A49, 0xCD143C, 0x112B58F} },   // 5c25: not looked for
    { "6b14b4017d86", 0x122C3D0, {0xD54DB9, 0xD557AC, 0x11E437F} },
};
inline const char* const kNearName[kNearSites] = {"hold colour", "hold capture colour", "display colour"};
inline const char* const kNearFnPat = "4883ec28c5fa101d";            // NearestColour: sub rsp,28; vmovss xmm3,[rip+..] (FLT_MAX)
inline const char* const kNearPrePat[kNearSites] = {"c5f35ac9", "c5f877", "4889f9"};   // the instruction before each call
inline const uint32_t kNearPreLen[kNearSites] = {4, 3, 3};
inline void InstallNearest(const MLApi* ml, const char* mod, const char* id) {
    const NearBuild* b = nullptr;
    for (auto& r : kNearBuilds) if (!strcmp(r.id, id)) b = &r;
    if (!b) { ml->Log(mod, "blades follow curves: Nearest hold colour not known on build %s: the game's nearest stick decides", id); return; }
    if (!dtg::Is(b->fn, kNearFnPat)) { ml->Log(mod, "blades follow curves: NearestColour at +0x%X does not match: the game's nearest stick decides", b->fn); return; }
    int n = 0;
    for (int i = 0; i < kNearSites; i++) {
        if (!dtg::Is(b->site[i] - kNearPreLen[i], kNearPrePat[i])) {
            ml->Log(mod, "blades follow curves: Nearest %s call at +0x%X: the bytes before it do not match: not hooked", kNearName[i], b->site[i]);
            continue;
        }
        g_nearOrig[i] = (NearFn)(ml->game + b->fn);
        g_nearHooked[i] = ml->HookCall(mod, b->site[i], b->fn, kNearHooks[i], (void**)&g_nearOrig[i]) != 0 && g_nearOrig[i];
        if (g_nearHooked[i]) n++;
        ml->Log(mod, "blades follow curves: Nearest %s call at +0x%X %s", kNearName[i], b->site[i], g_nearHooked[i] ? "hooked" : "NOT hooked");
    }
    // 25c7 per-machine update: GradeReadout(&out, g, machine), then store out at +5E0.
    if (!strcmp(id, "25c710534b58") && dtg::Is(0x11639E8, "4d89e84c89f2") &&
        dtg::Is(0x11639F3, "c5fe6f842400030000c4c17e7f85e0050000")) {
        originalRead = (ReadFn)(ml->game + 0xCD0BF0);
        const bool ok = ml->HookCall(mod, 0x11639EE, 0xCD0BF0, (void*)&ReadHook, (void**)&originalRead) != 0;
        readHooked = ok && originalRead;
        ml->Log(mod, "blades follow curves: Nearest height handoff %s", ok ? "on" : "off");
    }
    // 6b14 per-machine update: GradeReadout(&out, g, machine), then store out at +610.
    if (!strcmp(id, "6b14b4017d86") && dtg::Is(0x121D2A8, "4d89e84c89e2") &&
        dtg::Is(0x121D2B3, "c5fe6f842400030000c4c17e7f8510060000")) {
        originalRead = (ReadFn)(ml->game + 0xD54F60);
        const bool ok = ml->HookCall(mod, 0x121D2AE, 0xD54F60, (void*)&ReadHook, (void**)&originalRead) != 0;
        readHooked = ok && originalRead;
        ml->Log(mod, "blades follow curves: Nearest height handoff %s", ok ? "on" : "off");
    }
    ml->Log(mod, "blades follow curves: Nearest hold colour: %d of %d calls hooked; %s", n, kNearSites,
            g_nearHooked[0] ? "on a curved road the hold keeps that road" : "the game's nearest stick decides");
}

// hook the 6 calls (once). True when at least the readout's 3 calls (what the hold's servo reads) are in.
inline bool Install(const MLApi* ml, const char* mod) {
    if (g_state) return g_state > 0;
    g_state = -1;
    if (!ml || ml->version < 3 || !ml->HookCall || !ml->game) {
        if (ml) ml->Log(mod, "blades follow curves: the loader has no HookCall / game id (API %d): off", ml->version);
        return false;
    }
    const char* id = ml->game_id ? ml->game_id : "";
    const HookBuild* b = nullptr;
    for (auto& r : kHookBuilds) if (!strcmp(r.id, id)) b = &r;
    if (!b) { ml->Log(mod, "blades follow curves: game build %s is not one this mod knows: off", *id ? id : "(none)"); return false; }
    // dtg::Is reads at dtg::g_ib (set by DtGameInit from ml->game, on any build)
    if (!dtg::g_ib) dtg::g_ib = ml->game;
    if (!dtg::Is(b->grad, kGradPat)) { ml->Log(mod, "blades follow curves: build %s: the sampler at +0x%X does not match: off", id, b->grad); return false; }
    for (int i = 0; i < 6; i++) {
        const char* pat = (i == 1 && dtg::g_machShift == 0x30) ? "4883ec4880baec05000000" : kFnPat[i];
        if (!dtg::Is(b->site[i] - kFnOff[i], pat)) {
            ml->Log(mod, "blades follow curves: build %s: %s at +0x%X: its function's bytes do not match: off", id, kSiteName[i], b->site[i]);
            return false;
        }
    }
    int n = 0;
    for (int i = 0; i < 6; i++) {
        // the loader writes the original into g_orig[i] BEFORE it patches the call, so a game thread that reaches
        // Hook<i> at once never calls a null original (a local copied afterwards left that window open)
        g_orig[i] = (GradFn)(ml->game + b->grad);
        g_hooked[i] = ml->HookCall(mod, b->site[i], b->grad, kHooks[i], (void**)&g_orig[i]) != 0 && g_orig[i];
        const void* orig = (const void*)g_orig[i];
        if (g_hooked[i]) n++;
        ml->Log(mod, "blades follow curves: %s call at +0x%X %s%s", kSiteName[i], b->site[i], g_hooked[i] ? "hooked" : "NOT hooked",
                g_hooked[i] && (uint8_t*)orig != ml->game + b->grad ? " (after another mod's hook)" : "");
    }
    const bool servo = g_hooked[2] && g_hooked[3] && g_hooked[4];
    if (servo) InstallNearest(ml, mod, id);   // optional: without it a hold set to a colour still follows the curve
    g_state = servo ? 1 : -1;                // the readout not hooked: off for good (not "on" on the next call)
    ml->Log(mod, "blades follow curves: build %s, %d of 6 calls hooked; the grade hold %s", id, n, servo ? "follows the curves" : "does NOT follow (readout not hooked)");
    return servo;
}

// the frame publishes what the hooks answer (null: nothing)
inline void Publish(std::shared_ptr<const Snap> s) {
    AcquireSRWLockExclusive(&g_lk); g_snap = std::move(s); ReleaseSRWLockExclusive(&g_lk);
}

}  // namespace blade
