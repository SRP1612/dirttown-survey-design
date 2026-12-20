// gamefn.h - the game's own stick object and functions (static RE: dev/research/stick_functions.md; addresses per game
// build below, keyed by the loader's game_id: 5c25 from that research, 25c7 by the same byte patterns
// (dev/research/blade_follow_2026-12-13.md). The probe's struct offsets (tick, take flag) are 5c25's: a log line only.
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

// DesignHeightForArea(g, area, x, z, &h, &gx, &gz); RebuildAreaCache(g, area): after the mod moves a stick's x / z;
// RequestStickEdit(g, &op): what the stick tool calls per click. Patterns: height fn+0 (up to a rel8) and fn+11,
// rebuild fn+0, edit fn+0 and fn+0x18 (which holds the take flag's offset, g+0x1630A in 5c25, g+0x15CAA in 25c7).
struct FnBuild { const char* id; uint32_t height, rebuild, edit; const char* heightPat2; const char* editPat2; };
inline const FnBuild kFnBuilds[] = {
    { "5c25db8fe242", 0xC68790, 0x1105410, 0x1105C20, "89d2c5fa115c24204c8d813c1a0000", "0fb63a4889cb4889d680b90a63010000" },
    { "25c710534b58", 0xCD0910, 0x1170210, 0x1170A20, "89d2c5fa115c24204c8d813c1a0000", "0fb63a4889cb4889d680b9aa5c010000" },
    { "6b14b4017d86", 0xD54C80, 0x122A5D0, 0x122ADE0, "89d2c5fa115c24204c8d817c1a0000", "0fb63a4889cb4889d680b9fa60010000" },
};
inline uint32_t kHeight = 0, kRebuild = 0, kEdit = 0;
constexpr const char* kHeightPat = "4883ec4831c083fa0777";   // up to the rel8 wildcard
inline const char* kHeightPat2 = "";                                        // after it (fn+11), per build
constexpr const char* kRebuildPat = "56534881ec880000004863f24889cb488d4c2420";
constexpr const char* kEditPat = "415741564154555756534881ec500100";        // fn+0
inline const char* kEditPat2 = "";                                          // fn+0x18, per build
using RebuildFn = void (*)(void* g, int area);
using EditFn = bool (*)(void* g, const void* op);
inline RebuildFn g_rebuild = nullptr;
inline EditFn g_edit = nullptr;

// the game's 28-byte stick edit (dev/research/stick_functions.md section 1)
#pragma pack(push, 1)
struct StickOp {
    uint8_t area = 0, kind = 0; uint16_t pad0 = 0;
    uint32_t id = 0;
    uint8_t road = 1, pad1[3] = {};
    int32_t steps = 0;
    float x = 0, z = 0, y = 0;
};
#pragma pack(pop)
static_assert(sizeof(StickOp) == 28, "StickOp is 28 bytes");
enum Kind : uint8_t { kPlant = 0, kPull = 1, kSteps = 2, kMode = 3, kClear = 4 };

inline bool Init(const MLApi* ml, const char* mod) {
    using namespace dtg;
    g_ok = false; g_height = nullptr; g_rebuild = nullptr; g_edit = nullptr;
    const char* id = ml && ml->version >= 3 && ml->game_id ? ml->game_id : "";
    const FnBuild* fb = nullptr;
    for (auto& r : kFnBuilds) if (!strcmp(r.id, id)) fb = &r;
    if (!fb || !g_ib) {
        if (ml) ml->Log(mod, "gamefn: game build %s is not one this mod knows: the game's stick functions are off", *id ? id : "(none)");
        return false;
    }
    kHeight = fb->height; kRebuild = fb->rebuild; kEdit = fb->edit; kHeightPat2 = fb->heightPat2; kEditPat2 = fb->editPat2;
    const bool h = Is(kHeight, kHeightPat) && Is(kHeight + 11, kHeightPat2);
    const bool r = Is(kRebuild, kRebuildPat);
    const bool e = Is(kEdit, kEditPat) && Is(kEdit + 0x18, kEditPat2);
    if (h) g_height = (HeightFn)(g_ib + kHeight);
    if (r) g_rebuild = (RebuildFn)(g_ib + kRebuild);
    if (e) g_edit = (EditFn)(g_ib + kEdit);
    g_ok = h && r;
    if (ml) ml->Log(mod, "gamefn: design height %s, rebuild %s, stick edit %s", h ? "found" : "PATTERN MISMATCH",
                    r ? "found" : "PATTERN MISMATCH", e ? "found" : "PATTERN MISMATCH");
    return g_ok;
}

// The 25c7 stick interaction checks the belt tool (1 = sticks) before
// accessing the area list. Verify both instructions before reading this field.
inline bool GradeSticks(uintptr_t site, bool fallback) {
    static const bool known = dtg::g_b && !strcmp(dtg::g_b->id, "25c710534b58") &&
        dtg::Is(0x1171425, "83bb580a00000174") && dtg::Is(0x1171462, "4a8d8c0310160000");
    int tool = -1;
    return known && site && dtg::Rd(site + 0xA58, &tool) && tool >= 0 && tool <= 9 ? tool == 1 : fallback;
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

// T0 before every call: g = areas - 0x1610 must be the game's stick object (its height step reads 0.02); a wrong or
// stale g would let the game free or grow memory that is not its vectors
inline bool Sane(uintptr_t areas) {
    float step = 0;
    return areas && dtg::Rd(areas + 0x42C, &step) && std::fabs(step - 0.02f) < 1e-4f;
}

// T2: the game's design height of an area at (x, z)
inline bool Height(uintptr_t areas, int area, double x, double z, float* h) {
    if (!g_ok || !g_height || !areas || area < 0 || area > 7 || !Sane(areas)) return false;
    void* g = (void*)(areas - dtg::g_areasOff);
    bool r = false; float out = NAN;
    __try { r = g_height(g, area, float(x), float(z), &out, nullptr, nullptr); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!r || !std::isfinite(out)) return false;
    *h = out;
    return true;
}

// the game rebuilds an area's road order / pad triangles and its grade grid (after the mod moved a stick)
inline bool Rebuild(uintptr_t areas, int area) {
    if (!g_rebuild || !areas || area < 0 || area > 7 || !Sane(areas)) return false;
    __try { g_rebuild((void*)(areas - dtg::g_areasOff), area); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return true;
}
// a stick edit through the game (validated, logged, rebuilt, sent to the host in a net game); true = applied / queued
inline bool Edit(uintptr_t areas, const StickOp& op) {
    if (!g_edit || !areas || op.area > 7 || !Sane(areas)) return false;
    bool r = false;
    __try { r = g_edit((void*)(areas - dtg::g_areasOff), &op); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return r;
}

}  // namespace gfn
