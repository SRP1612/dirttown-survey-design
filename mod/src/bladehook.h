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
// Addresses per game build, keyed by ml->game_id; each checked against byte patterns before HookCall (which
// checks the call itself again). Unknown build or a mismatch: off, logged once.
#pragma once
#include "bank.h"
#include "padtrim.h"
#include "dt_game.h"
#include <atomic>
#include <memory>

namespace blade {

struct HookBuild { const char* id; uint32_t grad; uint32_t site[6]; };
inline const HookBuild kHookBuilds[] = {
    // 5c25: the 6 sites as dev/research/stick_functions.md section 4 lists them (and CAEG Smooth Grading hooks them)
    { "5c25db8fe242", 0x4CA250, {0xC687F1, 0xC689C9, 0xC68E47, 0xC68F0C, 0xC68FB6, 0xC691DE} },
    // 25c7 (0.2.0, 2026-12-13 18:32): found by the same patterns; every site sits at the same offset in its function
    { "25c710534b58", 0x513E50, {0xCD0971, 0xCD0B49, 0xCD0FC7, 0xCD108C, 0xCD1136, 0xCD135E} },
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
inline int g_state = 0;                      // 0 not tried, 1 hooked (some or all sites), -1 off (build / patterns)

// what the hooks answer: per colour, the surface and the state of the game's sticks it was built from
struct Snap {
    uintptr_t g = 0;                         // the game's stick object (areas - 0x1610)
    struct A { bool on = false; bool pad = false; uint32_t gen = 0; size_t count = 0; bank::Surface s; padtrim::Surface p; } a[8];
};
inline SRWLOCK g_lk = SRWLOCK_INIT;
inline std::shared_ptr<const Snap> g_snap;
inline std::atomic<uint64_t> g_calls{0}, g_ours{0}, g_oursPad{0};   // for the log (g_ours: curves; the FOLLOWING CURVES lamp)

// an area's mode (1 road), the game's rebuild generation and its stick count; read under SEH
inline bool ReadArea(uintptr_t g, int area, uint8_t* mode, uint32_t* gen, size_t* count) {
    __try {
        const uintptr_t blk = g + 0x1610 + uintptr_t(area) * 0x20;
        *mode = *(const uint8_t*)blk;
        const uintptr_t b = *(const uintptr_t*)(blk + 8), e = *(const uintptr_t*)(blk + 16);
        *gen = *(const uint32_t*)(g + 0x1A10);
        *count = e >= b ? (e - b) / 24 : 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// which colour a sampler call is for: sticks = g+0x1618+area*0x20, cache = g+0x1710+area*0x60, ctx = g+0x1A3C
inline bool Identify(const void* sticks, const void* cache, const void* ctx, uintptr_t* g, int* area) {
    const uintptr_t c = (uintptr_t)ctx;
    if (c < 0x10000) return false;
    const uintptr_t gg = c - 0x1A3C, off = (uintptr_t)sticks - (gg + 0x1618);
    if (off % 0x20 || off / 0x20 > 7) return false;
    const int a = int(off / 0x20);
    if ((uintptr_t)cache != gg + 0x1710 + uintptr_t(a) * 0x60) return false;
    float step = 0;
    if (!dtg::Rd(c, &step) || std::fabs(step - 0.02f) > 1e-4f) return false;   // the height step: this is the stick object
    *g = gg; *area = a;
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
    uint8_t mode = 0; uint32_t gen = 0; size_t count = 0;
    if (!ReadArea(g, area, &mode, &gen, &count) || mode != (a.pad ? 0 : 1) || gen != a.gen || count != a.count) return false;   // changed since
    double hh = 0, ggx = 0, ggz = 0;
    if (a.pad) padtrim::HeightGrad(a.p, x, z, &hh, gx ? &ggx : nullptr, gz ? &ggz : nullptr);   // outside: level from its edge
    else if (!bank::HeightGrad(a.s, x, z, &hh, gx ? &ggx : nullptr, gz ? &ggz : nullptr)) return false;
    *h = float(hh);
    if (gx) *gx = float(ggx);
    if (gz) *gz = float(ggz);
    (a.pad ? g_oursPad : g_ours).fetch_add(1, std::memory_order_relaxed);
    return true;
}
template <int I> bool Hook(const void* sticks, const void* cache, const void* ctx, float x, float z, float* h, float* gx, float* gz) {
    if (Ours(sticks, cache, ctx, x, z, h, gx, gz)) return true;
    return g_orig[I](sticks, cache, ctx, x, z, h, gx, gz);
}
inline void* const kHooks[6] = {(void*)&Hook<0>, (void*)&Hook<1>, (void*)&Hook<2>, (void*)&Hook<3>, (void*)&Hook<4>, (void*)&Hook<5>};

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
    for (int i = 0; i < 6; i++)
        if (!dtg::Is(b->site[i] - kFnOff[i], kFnPat[i])) {
            ml->Log(mod, "blades follow curves: build %s: %s at +0x%X: its function's bytes do not match: off", id, kSiteName[i], b->site[i]);
            return false;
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
                g_hooked[i] && (uint8_t*)orig != ml->game + b->grad ? " (after another mod's hook, e.g. CAEG Smooth Grading)" : "");
    }
    const bool servo = g_hooked[2] && g_hooked[3] && g_hooked[4];
    g_state = servo ? 1 : -1;                // the readout not hooked: off for good (not "on" on the next call)
    ml->Log(mod, "blades follow curves: build %s, %d of 6 calls hooked; the grade hold %s", id, n, servo ? "follows the curves" : "does NOT follow (readout not hooked)");
    return servo;
}

// the frame publishes what the hooks answer (null: nothing)
inline void Publish(std::shared_ptr<const Snap> s) {
    AcquireSRWLockExclusive(&g_lk); g_snap = std::move(s); ReleaseSRWLockExclusive(&g_lk);
}

}  // namespace blade
