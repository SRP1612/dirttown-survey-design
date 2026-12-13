// gamefn.h - the game's own stick object and functions (static RE: research/stick_functions.md, build 5c25 only).
// Step 1 of its test plan, read only:
//   T0  the object g = areas - 0x1610: its tick must rise, its height step must read 0.02
//   T1  the derived cache per area (pad triangles, road order) - sizes logged
//   T2  the game's exact design height, DesignHeightForArea(g, area, x, z, &h, 0, 0), next to the mod's own
// Every address is checked against its byte pattern first; nothing is called or read on a mismatch.
#pragma once
#include "dt_game.h"

namespace gfn {

inline bool g_ok = false;                    // the build matches and the patterns check out
using HeightFn = bool (*)(void* g, int area, float x, float z, float* out, float* dhdx, float* dhdz);
inline HeightFn g_height = nullptr;

constexpr uint32_t kHeight = 0xC68790;       // DesignHeightForArea, pattern at fn+0
constexpr const char* kHeightPat = "4883ec4831c083fa0777";   // up to the rel8 wildcard
constexpr const char* kHeightPat2 = "89d2c5fa115c24204c8d813c1a0000";   // after it (fn+11)
constexpr uint32_t kRebuild = 0x1105410;     // RebuildAreaCache prologue (not called yet)
constexpr const char* kRebuildPat = "56534881ec880000004863f24889cb488d4c2420";

inline bool Init(const MLApi* ml, const char* mod) {
    using namespace dtg;
    g_ok = false; g_height = nullptr;
    if (!g_b || !g_ib || strcmp(g_b->id, "5c25db8fe242") != 0) {
        if (ml) ml->Log(mod, "gamefn: not build 5c25: the game's stick functions are off");
        return false;
    }
    const bool h = Is(kHeight, kHeightPat) && Is(kHeight + 11, kHeightPat2);
    const bool r = Is(kRebuild, kRebuildPat);
    if (h) g_height = (HeightFn)(g_ib + kHeight);
    g_ok = h && r;
    if (ml) ml->Log(mod, "gamefn: design height %s, rebuild %s", h ? "found" : "PATTERN MISMATCH", r ? "found" : "PATTERN MISMATCH");
    return g_ok;
}

struct Probe {
    bool valid = false;
    int32_t tick = 0; uint32_t gen = 0, genTick = 0, selArea = 0; float ctx[9] = {};
    int32_t heightArea = -1; uint32_t heightId = 0; float grid[3] = {};
    uint8_t take = 0, net = 0;
    size_t tris[8] = {}, nbrs[8] = {}, loop[8] = {}, order[8] = {};
};

// T0 + T1: everything read under SEH; false if any read fails
inline bool Read(uintptr_t areas, Probe* p) {
    using dtg::Rd;
    if (!areas) return false;
    const uintptr_t g = areas - 0x1610;
    Probe q;
    bool ok = Rd(g + 0x173A4, &q.tick) && Rd(g + 0x1A10, &q.gen) && Rd(g + 0x1A14, &q.genTick) && Rd(g + 0x1A18, &q.selArea) &&
              Rd(g + 0x1AE4, &q.heightArea) && Rd(g + 0x1AE8, &q.heightId) && Rd(g + 0x1630A, &q.take) && Rd(g + 0x16308, &q.net);
    for (int i = 0; i < 9 && ok; i++) ok = Rd(g + 0x1A3C + 4 * i, &q.ctx[i]);
    for (int i = 0; i < 3 && ok; i++) ok = Rd(g + 0x11A08 + 4 * i, &q.grid[i]);
    for (int a = 0; a < 8 && ok; a++) {
        const uintptr_t c = g + 0x1710 + a * 0x60;
        uintptr_t v[8];
        for (int k = 0; k < 4 && ok; k++) ok = Rd(c + k * 0x18, &v[2 * k]) && Rd(c + k * 0x18 + 8, &v[2 * k + 1]);
        if (!ok) break;
        auto n = [&](int k, size_t sz) { return v[2 * k + 1] >= v[2 * k] ? (v[2 * k + 1] - v[2 * k]) / sz : SIZE_MAX; };
        q.tris[a] = n(0, 12); q.nbrs[a] = n(1, 12); q.loop[a] = n(2, 8); q.order[a] = n(3, 4);
    }
    q.valid = ok;
    *p = q;
    return ok;
}

// T2: the game's design height of an area at (x, z)
inline bool Height(uintptr_t areas, int area, double x, double z, float* h) {
    if (!g_ok || !g_height || !areas || area < 0 || area > 7) return false;
    void* g = (void*)(areas - 0x1610);
    bool r = false; float out = NAN;
    __try { r = g_height(g, area, float(x), float(z), &out, nullptr, nullptr); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!r || !std::isfinite(out)) return false;
    *h = out;
    return true;
}

}  // namespace gfn
