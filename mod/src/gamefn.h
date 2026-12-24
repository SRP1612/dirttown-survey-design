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
// rebuild fn+0, edit fn+0 and fn+0x21 (which holds the take flag's offset, g+0x1630A in 5c25, g+0x15CAA in 25c7).
struct FnBuild { const char* id; uint32_t height, rebuild, edit; const char* heightPat2; const char* editPat2; };
inline const FnBuild kFnBuilds[] = {
    { "778e4f870e24", 0xCB37B0, 0x1173330, 0x1173AF0, "89d2488b8150090000c5fa115c2420", "0fb63a4889cb4889d680b9e221010000" },
};
inline uint32_t kHeight = 0, kRebuild = 0, kEdit = 0;
constexpr const char* kHeightPat = "4883ec4831c083fa0777";   // up to the rel8 wildcard
inline const char* kHeightPat2 = "";                                        // after it (fn+11), per build
constexpr const char* kRebuildPat = "41554154555756534881eca8000000c5f811b42490000000";
constexpr const char* kEditPat = "4157415641554154555756534881ec58010000";        // fn+0
inline const char* kEditPat2 = "";                                          // fn+0x21, per build
using RebuildFn = void (*)(void* g, int area);
using EditFn = bool (*)(void* g, const void* op);
inline RebuildFn g_rebuild = nullptr;
inline EditFn g_edit = nullptr;
inline bool g_share = false;                  // the host's "send this area" flags check out (Share)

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
    g_ok = false; g_height = nullptr; g_rebuild = nullptr; g_edit = nullptr; g_share = false;
    const char* id = ml && ml->version >= 3 && ml->game_id ? ml->game_id : "";
    const FnBuild* fb = nullptr;
    for (auto& r : kFnBuilds) if (!strcmp(r.id, id)) fb = &r;
    if (!fb || !g_ib) {
        if (ml) ml->Log(mod, "gamefn: game build %s is not one this mod knows: the game's stick functions are off", *id ? id : "(none)");
        return false;
    }
    kHeight = fb->height; kRebuild = fb->rebuild; kEdit = fb->edit; kHeightPat2 = fb->heightPat2; kEditPat2 = fb->editPat2;
    const bool h = Is(kHeight, kHeightPat) && Is(kHeight + 11, kHeightPat2);
    const bool r = Is(kRebuild, kRebuildPat) && Is(kRebuild + 0x1C, "488b99500900004863") && Is(0x1173705, "e826fcffff");
    const bool e = Is(kEdit, kEditPat) && Is(kEdit + 0x1A, kEditPat2) && Is(kEdit + 0x30, "4c8b895009000080b9e021010000");
    // The logged apply sets a bit per area once these three session bytes say this game is the host:
    // Staging4 tests site.session, stakes.ready and site.host before setting the paced send bit.
    g_share = Is(0x117370A, "4180bde021010000") && Is(0x1173714, "4180be0c04000000") && Is(0x117371E, "4180bd601a010000") &&
              Is(0x1173A70, "41088629040000") && Is(0xB9C696, "410ab829040000") && Is(0xB9C6C8, "209029040000");
    if (h) g_height = (HeightFn)(g_ib + kHeight);
    if (r) g_rebuild = (RebuildFn)(g_ib + kRebuild);
    if (e) g_edit = (EditFn)(g_ib + kEdit);
    g_ok = h && r;
    if (ml) ml->Log(mod, "gamefn: design height %s, rebuild %s, stick edit %s", h ? "found" : "PATTERN MISMATCH",
                    r ? "found" : "PATTERN MISMATCH", e ? "found" : "PATTERN MISMATCH");
    if (ml && !g_share) ml->Log(mod, "gamefn: host sharing PATTERN MISMATCH: guests will not see S&D stake moves or heights until another edit");
    return g_ok;
}

// The public stick interaction checks the belt tool (1 = sticks) before
// accessing the area list. Verify both instructions before reading this field.
inline bool GradeSticks(uintptr_t site, bool fallback) {
    const bool known = dtg::g_b == &dtg::kStaging4 &&
        dtg::Is(0x1174915, "83bb7008000001") && dtg::Is(0x1174922, "488b8350090000");
    int tool = -1;
    return known && site && dtg::Rd(site + 0x870, &tool) && tool >= 0 && tool <= 9 ? tool == 1 : fallback;
}

// The frame supplies the site. Never derive it by subtracting an offset from
// the separately allocated staging4 stake object. Revalidate before each edit.
inline uintptr_t frameSite = 0;
inline uintptr_t CurrentAreas() {
    uintptr_t p = 0;
    return frameSite && dtg::Rd(frameSite + 0x950, &p) && p >= 65536 && !(p & 7) ? p : 0;
}
inline uintptr_t SiteFor(uintptr_t areas) {
    if (dtg::g_b != &dtg::kStaging4) return areas - dtg::g_areasOff;
    return areas && areas == CurrentAreas() ? frameSite : 0;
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
    const uintptr_t g = SiteFor(areas);
    if (!g) return false;
    Probe q;
    bool ok = Rd(g + 0x12C04, &q.tick) && Rd(areas + 0x400, &q.gen) && Rd(areas + 0x404, &q.genTick) && Rd(areas + 0x408, &q.selArea) &&
              Rd(areas + 0x4D4, &q.heightArea) && Rd(areas + 0x4D8, &q.heightId) && Rd(g + 0x121E2, &q.take) && Rd(g + 0x121E0, &q.net);
    for (int i = 0; i < 9 && ok; i++) ok = Rd(areas + 0x42C + 4 * i, &q.ctx[i]);
    // The old public diagnostic grid no longer resides at the same address.
    for (auto& value : q.grid) value = NAN;
    for (int a = 0; a < 8 && ok; a++) {
        const uintptr_t c = areas + 0x100 + a * 0x60;
        uintptr_t v[8];
        for (int k = 0; k < 4 && ok; k++) ok = Rd(c + k * 0x18, &v[2 * k]) && Rd(c + k * 0x18 + 8, &v[2 * k + 1]);
        if (!ok) break;
        auto n = [&](int k, size_t sz) { if (dtg::g_b == &dtg::kPublic || dtg::g_b == &dtg::kStaging4) return v[2*k+1]; return v[2 * k + 1] >= v[2 * k] ? (v[2 * k + 1] - v[2 * k]) / sz : SIZE_MAX; };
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
    return areas && (dtg::g_b != &dtg::kStaging4 || SiteFor(areas)) && dtg::Rd(areas + 0x42C, &step) && std::fabs(step - 0.02f) < 1e-4f;
}

// T2: the game's design height of an area at (x, z)
inline bool Height(uintptr_t areas, int area, double x, double z, float* h) {
    if (!g_ok || !g_height || !areas || area < 0 || area > 7 || !Sane(areas)) return false;
    void* g = (void*)(SiteFor(areas));
    bool r = false; float out = NAN;
    __try { r = g_height(g, area, float(x), float(z), &out, nullptr, nullptr); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!r || !std::isfinite(out)) return false;
    *h = out;
    return true;
}

// the game rebuilds an area's road order / pad triangles and its grade grid (after the mod moved a stick)
inline bool Rebuild(uintptr_t areas, int area) {
    if (!g_rebuild || !areas || area < 0 || area > 7 || !Sane(areas)) return false;
    __try { g_rebuild((void*)(SiteFor(areas)), area); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return true;
}
// A direct write to a stick (a move or a height) skips the game's apply, which is what tells a host's game to send
// the area. Without this a guest keeps the old stakes until the next native edit of that colour. Sets the bit the
// game uses for height steps: the whole area goes out on the next paced send, so a drag cannot flood the link.
// Nothing is written unless the game itself says it is hosting. Same thread and conditions as the game's own write.
inline bool Share(uintptr_t areas, int area) {
    if (!g_share || area < 0 || area > 7 || !Sane(areas)) return false;
    const uintptr_t g = SiteFor(areas);
    uint8_t session = 0, ready = 0, host = 0;
    if (dtg::g_b == &dtg::kStaging4) {
        if (!g || !dtg::Rd(g + 0x121E0, &session) || !dtg::Rd(areas + 0x40C, &ready) ||
            !dtg::Rd(g + 0x11A60, &host) || session != 1 || ready != 1 || host != 1) return false;
        __try { *(uint8_t*)(areas + 0x429) |= uint8_t(1u << area); }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
        return true;
    }
    if (!dtg::Rd(g + 0x163B8, &session) || !dtg::Rd(g + 0x1A5C, &ready) || !dtg::Rd(g + 0x15B39, &host) ||
        !session || !ready || !host) return false;
    __try { *(uint8_t*)(g + 0x1A79) |= uint8_t(1u << area); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return true;
}
// a stick edit through the game (validated, logged, rebuilt, sent to the host in a net game); true = applied / queued
inline bool Edit(uintptr_t areas, const StickOp& op) {
    if (!g_edit || !areas || op.area > 7 || !Sane(areas)) return false;
    bool r = false;
    __try { r = g_edit((void*)(SiteFor(areas)), &op); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return r;
}

}  // namespace gfn
