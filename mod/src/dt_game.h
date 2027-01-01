// dt_game.h - the few game facts the survey_design mod needs, taken from Dirt Town Mod Loader 3.0.0 (MIT) source.
// Portions: Dirt Town Mod Loader, Copyright (c) 2026 veilednet, MIT License (https://github.com/veilednet/DirtTownModLoader).
// Paths below are relative to DirtTownModLoader-3.0.0\. Nothing here patches the game: it only reads memory and
// calls one game routine (ground height) after checking its first bytes, like the loader does.
//
//   bool DtGameInit(const MLApi* ml, const char* mod);          // once, after MLBind (DllMain is fine)
//   bool DtGround(uintptr_t site, float x, float z, float* y);  // ground height at (x, z)
//   bool DtHeading(uintptr_t site, float* deg);                 // compass: 0 = north = -Z, 90 = east = +X
//   bool DtMapRect(uintptr_t site, DtMap* out);                 // the terrain grid's rectangle (5c25db8fe242 only)
//
// Threads. The loader's kit_cmd "ground x z" (src/kit_bring.cpp:465-466) runs in kbr::CmdTick, called from
// kit::bring::Tick (kit_bring.cpp:1066-1069), which despite its name is called from KitBringFrame inside the HUD
// hook (src/kit_spawner.cpp:958, 964) - the very same hook in which ML_FRAME fires (kit_spawner.cpp:860). So
// calling DtGround / DtHeading from ML_FRAME is exactly the loader's tested path. ML_TICK fires from the game's
// springs call (src/kit.cpp:673-677, KitLightSprings) on the main thread (sdk/modloader.h:44); the ground routine
// only reads the site's height grid, so it should be fine there too, but the loader itself never calls it from
// the tick: prefer ML_FRAME. Never call these from ML_PHYSICS_STEP (physics thread).
#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "modloader.h"
#include "game_build.h"

namespace dtg {
using GroundFn = float (*)(uintptr_t site, float x, float z);   // kit_bring.cpp:367
using RotFn = float* (*)(float* out, uintptr_t m);              // kit_bring.cpp:57: out = quaternion (x, y, z, w)
inline const MLApi* g_ml = nullptr;
inline const char* g_mod = "";
inline uint8_t* g_ib = nullptr;          // the game's image base: ml->game (sdk/modloader.h:91); the loader uses
                                         // GetModuleHandleW(nullptr) (kit.cpp:663) - the same module
inline GroundFn g_ground = nullptr;
inline RotFn g_rot = nullptr;
inline bool g_grid = false;              // DtMapRect verified (5c25, 25c7, 6b14)
inline uint32_t g_gridOff = 0x3990;      // site + this: terrain grid (5c25/25c7 0x3990, 6b14 0x39F0)
inline uint32_t g_gridShift = 0;         // grid fields +0x18 on 25c7 (ground routine reads grid+0xC4 for the cell, not +0xAC)
inline uint32_t g_renderCam = 0x35BA0;   // site + this: the render camera (5c25 0x35BA0, 25c7 0x34EC0, 6b14 0x356A0)
inline uint32_t g_areasOff = 0x1610;     // stick object g -> areas offset (5c25/25c7 0x1610, 6b14 0x1650)
inline bool g_cells = false;             // DtGroundCells verified: the terrain cells and the material table
inline uint32_t g_machShift = 0;         // machine grade-hold fields shift from 25c7 (6b14: +0x30)

// kit_bring.cpp:163-170: the bytes at rva are `hex`
inline bool Is(uint32_t rva, const char* hex) {
    if (!rva || !hex || !g_ib) return false;
    __try {
        for (size_t i = 0; hex[2 * i] && hex[2 * i + 1]; i++) {
            unsigned v = 0; sscanf_s(hex + 2 * i, "%2x", &v);
            if (g_ib[rva + i] != (uint8_t)v) return false;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return true;
}
template <class T> inline bool Rd(uintptr_t a, T* v) {
    __try { *v = *(const T*)a; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// Public embeds the areas. On staging5 the site points to a separate stake object.
inline constexpr uint32_t kStakes = 0x910;
inline uintptr_t StakeObject(uintptr_t site) {
    if (!Staging()) return site ? site + g_areasOff : 0;
    uintptr_t p = 0;
    return site && Rd(site + kStakes, &p) && p >= 65536 && !(p & 7) ? p : 0;
}
// a machine by number in the site's vector<Machine*> (src/ml_api.cpp:190-194, MachineAt)
inline uint64_t MachineCount(uintptr_t s) {
    uintptr_t b = 0, e = 0;
    if (!s || !g_b || !Rd(s + g_b->mach, &b) || !Rd(s + g_b->mach + 8, &e) || !b) return 0;
    const uint64_t count = SupportedBuild() ? e : (e >= b ? (e-b)/8 : 0);
    return count > 4096 ? 0 : count;
}
inline uintptr_t MachineAt(uintptr_t s, int64_t n) {
    uintptr_t b = 0, m = 0;
    if (n < 0 || uint64_t(n) >= MachineCount(s) || !Rd(s + g_b->mach, &b)) return 0;
    return Rd(b + (uint64_t)n * 8, &m) ? m : 0;
}
// A machine's forward (local +Z) in the world, from the vtable slot after the position. The slot fills
// three float columns and a double translation at +0x40. Every class with a seat returns its own transform. Loads
// and attachments inherit a base version with no rotation, which must not pass for a heading. g_rot reads the
// walking figure's fields, so on a machine it returns unrelated memory.
inline bool MachineForward(uintptr_t m, float f[3]) {
    if (!m || !SupportedBuild()) return false;
    const int slot = Staging() ? 32 : 31;
    using Transform = void* (*)(void*, uintptr_t);
    struct alignas(32) { float c[3][4]; float pad[4]; double at[4]; } t;
    static_assert(offsetof(decltype(t), at) == 0x40);
    memset(&t, 0xFF, sizeof t);                                // NaN until the game fills it
    __try {
        const auto table = *reinterpret_cast<Transform**>(m);
        if (!table || !table[slot]) return false;
        table[slot](&t, m);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    for (int i = 0; i < 3; ++i) {
        if (!std::isfinite(t.at[i])) return false;
        for (int j = i; j < 3; ++j) {
            const float dot = t.c[i][0] * t.c[j][0] + t.c[i][1] * t.c[j][1] + t.c[i][2] * t.c[j][2];
            if (!(std::fabs(dot - (i == j ? 1.f : 0.f)) < .01f)) return false;
        }
    }
    if (t.c[0][0] == 1 && t.c[1][1] == 1 && t.c[2][2] == 1) return false;
    for (int i = 0; i < 3; ++i) f[i] = t.c[2][i];
    return true;
}
// compass bearing of a horizontal direction (fx, fz): north = -Z, east = +X
inline bool Bearing(float fx, float fz, float* deg) {
    if (!std::isfinite(fx) || !std::isfinite(fz) || fx * fx + fz * fz < 1e-4f) return false;
    float d = std::atan2(fx, -fz) * 57.2957795f;
    *deg = d < 0 ? d + 360.0f : d;
    return true;
}

// The game's camera, found the way the loader's loader.marker finds it (src/luau_bridge.cpp:823-849): a block
// near the site with the eye (3 doubles, z repeated at +0x18 a step behind), the unit forward direction (3 floats
// at +0x20), near plane and vertical FOV (floats at -0x68, -0x64). luau_bridge.cpp:1466-1474 projects markers with
// +0x20 as the direction the camera looks (depth = d . f > 0 in front). Build independent: a rule search, re-checked
// on every use, searched again at most every 2 s.
inline intptr_t g_camOff = 0;
inline bool CamOk(uintptr_t c) {                 // luau_bridge.cpp:827-834, verbatim rules
    double* e = (double*)c; float* f = (float*)(c + 0x20);
    float nearp = *(float*)(c - 0x68), fov = *(float*)(c - 0x64);
    if (!std::isfinite(e[0]) || !std::isfinite(e[1]) || !std::isfinite(e[2]) || !std::isfinite(e[3]) || fabs(e[3] - e[2]) > 2) return false;
    if (fabs(e[0]) > 1e5 || fabs(e[2]) > 1e5 || fabs(e[1]) > 1e4 || fabs(e[0]) + fabs(e[2]) < 1) return false;
    float l = f[0] * f[0] + f[1] * f[1] + f[2] * f[2];
    return l > 0.98f && l < 1.02f && nearp > 0.01f && nearp < 5 && fov > 10 && fov < 150;
}
// once found, a looser check keeps it: a finite eye, a unit forward and a sane FOV (the strict rules' repeated z
// and near-origin tests are only there to pick the block out in the search)
inline bool CamKeep(uintptr_t c) {
    double* e = (double*)c; float* f = (float*)(c + 0x20);
    float fov = *(float*)(c - 0x64);
    if (!std::isfinite(e[0]) || !std::isfinite(e[1]) || !std::isfinite(e[2]) || fabs(e[0]) > 1e5 || fabs(e[2]) > 1e5 || fabs(e[1]) > 1e4) return false;
    float l = f[0] * f[0] + f[1] * f[1] + f[2] * f[2];
    return l > 0.95f && l < 1.05f && fov > 10 && fov < 150;   // DtCamera's range, so a kept camera is a usable one
}
inline int g_camLost = 0;                          // times the camera was lost (logged with the values that failed)
inline bool CamFind(uintptr_t site) {            // luau_bridge.cpp:835-849
    __try { if (g_camOff && CamKeep(site + g_camOff)) return true; } __except (EXCEPTION_EXECUTE_HANDLER) {}
    if (g_camOff && g_ml) {
        double e[4] = {}; float f[3] = {}, nearp = 0, fov = 0;
        __try { uintptr_t c = site + g_camOff; memcpy(e, (void*)c, 32); memcpy(f, (void*)(c + 0x20), 12); nearp = *(float*)(c - 0x68); fov = *(float*)(c - 0x64); }
        __except (EXCEPTION_EXECUTE_HANDLER) {}
        g_ml->Log(g_mod, "dt_game: camera lost at site%+lld: eye %g %g %g (%g), forward %g %g %g, near %g, fov %g; searching again",
                  (long long)g_camOff, e[0], e[1], e[2], e[3], f[0], f[1], f[2], nearp, fov);
        g_camLost++;
    }
    g_camOff = 0;
    static ULONGLONG last = 0; ULONGLONG now = GetTickCount64();
    if (now - last < 2000) return false;
    last = now;
    // a candidate reads c - 0x68 .. c + 0x2C: only inside readable, committed, non-guard regions (reading a guard
    // page would disarm it)
    uintptr_t okLo = 1, okHi = 0;                              // the readable run found so far
    auto readable = [](const MEMORY_BASIC_INFORMATION& mi) {
        return mi.State == MEM_COMMIT && !(mi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
               (mi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
    };
    for (intptr_t o = -0x40000; o < 0x40000; o += 8) {
        uintptr_t c = site + o;
        if (c - 0x68 < okLo || c + 0x30 > okHi) {
            MEMORY_BASIC_INFORMATION mi;
            if (!VirtualQuery((void*)(c - 0x68), &mi, sizeof mi)) return false;
            uintptr_t lo = (uintptr_t)mi.BaseAddress, hi = lo + mi.RegionSize;
            if (!readable(mi)) { o = intptr_t(hi + 0x68 - site) - 8; okLo = 1; okHi = 0; continue; }   // skip the region
            while (hi < c + 0x30) {                            // the next region must be readable too
                MEMORY_BASIC_INFORMATION m2;
                if (!VirtualQuery((void*)hi, &m2, sizeof m2) || !readable(m2)) break;
                hi = (uintptr_t)m2.BaseAddress + m2.RegionSize;
            }
            if (hi < c + 0x30) { o = intptr_t(hi + 0x68 - site) - 8; okLo = 1; okHi = 0; continue; }
            okLo = lo; okHi = hi;
        }
        __try { if (CamOk(c)) { g_camOff = o; if (g_ml) g_ml->Log(g_mod, "dt_game: camera at site%+lld", (long long)o); return true; } }
        __except (EXCEPTION_EXECUTE_HANDLER) { o = (o | 0xFFF) - 7; }
    }
    return false;
}
}  // namespace dtg

struct DtCam { double eye[3]; float fwd[3]; float fov; float roll; };
namespace dtg {
inline bool g_gameCam = false;                     // set by DtGameInit when the 5c25 bytes match
inline bool g_gameCamUsed = false;                 // the last DtCamera read the render camera (not the search's fallback)
inline bool GameCam(uintptr_t site, DtCam* c) {
    double e[4]; float a[6];
    __try { memcpy(e, (void*)(site + g_renderCam), 32); memcpy(a, (void*)(site + g_renderCam + 0x20), 24); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    for (int i = 0; i < 3; i++) if (!std::isfinite(e[i])) return false;   // +0x18 is not z in a machine (the machine transform's 4th lane)
    for (int i = 0; i < 6; i++) if (!std::isfinite(a[i])) return false;
    if (fabs(e[0]) > 1e5 || fabs(e[2]) > 1e5 || fabs(e[1]) > 1e4) return false;
    if (fabs(a[0]) > 100 || fabs(a[1]) > 1.6f || !(a[2] > 10 && a[2] < 150) || fabs(a[3]) > 6.5f || !(a[4] > 0.001f && a[4] < 5)) return false;
    const float cp = std::cos(a[1]);
    for (int i = 0; i < 3; i++) c->eye[i] = e[i];
    c->fwd[0] = std::sin(a[0]) * cp; c->fwd[1] = std::sin(a[1]); c->fwd[2] = -std::cos(a[0]) * cp;
    c->fov = a[2]; c->roll = a[3];
    return true;
}
}  // namespace dtg

inline bool DtGameInit(const MLApi* ml, const char* mod) {
    using namespace dtg;
    g_ib = nullptr; g_b = nullptr; g_ground = nullptr; g_rot = nullptr; g_grid = g_gameCam = g_cells = false;
    g_ml = ml; g_mod = mod ? mod : "";
    if (!ml) return false;
    if (ml->version < 3) { ml->Log(g_mod, "dt_game: loader API %d has no game_id (needs 3): no ground height", ml->version); return false; }
    g_ib = ml->game;
    const char* id = ml->game_id ? ml->game_id : "";
    // the exe's size, as kit.cpp:743-748 checks it next to the id
    wchar_t exe[MAX_PATH] = L""; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    WIN32_FILE_ATTRIBUTE_DATA fa{}; uint64_t size = 0;
    if (GetFileAttributesExW(exe, GetFileExInfoStandard, &fa)) size = ((uint64_t)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
    if (g_ib && !strcmp(id, kPublic.id) && size == kPublic.size &&
        Is(0x1E075B9, "38626337363065653064636600302e322e3000")) g_b = &kPublic;
    else if (g_ib && !strcmp(id, kStaging.id) && size == kStaging.size &&
        Is(0x1BF26C1, "64393238333162623563313100302e322e3000")) g_b = &kStaging;
    if (!g_b || !g_ib) {
        ml->Log(g_mod, "dt_game: game %s (%llu bytes) is unsupported. Expected Steam public 27535554 or staging5 27700264. S&D inactive", *id ? id : "(no id)", (unsigned long long)size);
        return false;
    }
    // the same checks the loader makes before using these routines (kit_bring.cpp:989-990, 998)
    g_ground = Is(g_b->ground, g_b->hGround) ? (GroundFn)(g_ib + g_b->ground) : nullptr;
    g_areasOff = 0x1650; g_machShift = 0x30;
    if (dtg::Staging()) {
        g_rot = Is(g_b->rot, "4881ecb8000000c5f811742410c5f811") ? (RotFn)(g_ib + g_b->rot) : nullptr;
        // Steam 27700264. The ground lookup delegates to the grid routine at C39820.
        g_grid = g_ground && Is(0xC39850, "c5fa1081641c0000") && Is(0xC3986A, "442b81781c0000") &&
                 Is(0xC3987E, "442b89741c0000") && Is(0xC3988A, "448b91541c0000") &&
                 Is(0xC39896, "443981581c0000") && Is(0xC398B5, "4c8d91b81b0000");
        g_gridOff = 0x1BB8; g_gridShift = 0;
        g_gameCam = Is(0x91AB6B, "498986103d0200") && Is(0x91AB72, "c4c1781186003d0200"); g_renderCam = 0x23CE0;
        // Staging5 dump writer calls the grid lookup, indexes 32-byte cells,
        // extracts grass bits, then selects a material from the site's table.
        g_cells = g_grid && Is(g_b->cellAt,"4883ec2889d04189d131d24989c8f7b19c000000") &&
                  Is(0x8B6459,"4489c848c1e005490380f0000000") &&
                  Is(0x105A475,"e896bf85ffc5fa10401c") && Is(0x105A974,"c1e80d83e007") &&
                  Is(0x105FC3A,"498b86f0130000") && Is(0x105FC7C,"4d69c0780100004d0386e8130000") &&
                  Is(0xF448B3,"0fb6460f83e01f4869c078010000");
    } else {
        g_rot = Is(g_b->rot, "4883ec78") ? (RotFn)(g_ib + g_b->rot) : nullptr;
        // Steam 27535554. The ground lookup delegates to the grid routine at D19C30.
        g_grid = g_ground && Is(0xD19C30, "c5fa1081243a0000") && Is(0xD19C4A, "442b81383a0000") &&
                 Is(0xD19C5E, "442b89343a0000") && Is(0xD19C6A, "448b91143a0000") &&
                 Is(0xD19C76, "443981183a0000") && Is(0xD19C95, "4c8d9178390000");
        g_gridOff = 0x3978; g_gridShift = 0;
        // The game's own cell lookup, then three places in its dump writer that show the material table (+0x31B8, 0x178
        // apart), the top layer's material byte and the grass bits.
        g_cells = g_grid && Is(g_b->cellAt, "5756534c8b895808000089d04189d031d2f7b19c000000") &&
                  Is(0x1166945, "498b8fc0310000") && Is(0x1166958, "4d69c0780100004d0387b8310000") &&
                  Is(0x1166CA0, "0fb6460f") && Is(0x1167515, "c1e80d83e007");
        g_gameCam = Is(0x96BB13, "498d86c05c0300"); g_renderCam = 0x35CC0;
    }
    ml->Log(g_mod, "dt_game: game %s: ground height %s (game+0x%X), machine rotation %s, map rectangle %s, ground materials %s, camera %s",
            g_b->id, g_ground ? "on" : "OFF (routine bytes differ)", g_b->ground, g_rot ? "on" : "off", g_grid ? "on" : "off", g_cells ? "on" : "off", g_gameCam ? "the game's render camera" : "by search (on foot only)");
    return g_ground != nullptr;
}

// The game's ground height at (x, z): the routine kit_cmd "ground x z" calls (kit_bring.cpp:466), (site, x, z) -> y.
inline bool DtGround(uintptr_t site, float x, float z, float* y) {
    if (!dtg::g_ground || !site || !y) return false;
    float v = 0;
    __try { v = dtg::g_ground(site, x, z); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!std::isfinite(v)) return false;
    *y = v;
    return true;
}

// Compass heading, degrees [0, 360): 0 = north = -Z, 90 = east = +X.
//  1. the camera's look direction (luau_bridge.cpp:823-849, 1466): what the player looks at, any build; fails
//     when looking straight down or before the camera is found (the search runs at most every 2 s);
//  2. seated: the machine's forward (+Z) from its own transform (MachineForward);
//  3. on foot: the figure's heading, radians at figure+heading, x = sin, z = cos (kit_bring.cpp:27, 212, 218).
// Seated vs on foot: ml->Controlled (the machine at the seat number, ml_api.cpp:195) against the local figure
// (machine number player + walkers, ml_api.cpp:201) - the same test as ApiPlayerPos (ml_api.cpp:215-217).
inline bool DtHeading(uintptr_t site, float* deg) {
    using namespace dtg;
    if (!site || !deg) return false;
    if (g_gameCam) {                                           // 5c25: the render camera (right in machines too)
        DtCam c{};
        if (GameCam(site, &c) && Bearing(c.fwd[0], c.fwd[2], deg)) return true;
    } else if (CamFind(site)) {                                // any build: the camera search needs no offsets
        float f[3] = {};
        __try { memcpy(f, (void*)(site + g_camOff + 0x20), 12); } __except (EXCEPTION_EXECUTE_HANDLER) { f[0] = f[2] = 0; }
        if (Bearing(f[0], f[2], deg)) return true;
    }
    if (!g_b) return false;
    uintptr_t m = g_ml && g_ml->Controlled ? g_ml->Controlled(site) : 0;
    int32_t player = 0; int64_t walkers = 0; uintptr_t w = 0;
    if (Rd(site + g_b->player, &player) && Rd(site + g_b->walkers, &walkers)) w = MachineAt(site, (int64_t)player + walkers);
    if (m && m != w) {
        float f[3];
        return MachineForward(m, f) && Bearing(f[0], f[2], deg);
    }
    float yaw = 0;
    if (!w || !Rd(w + g_b->heading, &yaw) || !std::isfinite(yaw)) return false;
    return Bearing(std::sin(yaw), std::cos(yaw), deg);
}

// The terrain grid's rectangle: cells [ox, ox + w) x [oz, oz + h), cell metres (expect 0.25); world x of cell ix's
// low edge = (ix + ox) * cell (luau_bridge.cpp:979-982). Site name: not in the loader's source, not provided.
struct DtMap { uint32_t w, h; int32_t ox, oz; float cell; double x0, z0, x1, z1; };
inline bool DtMapRect(uintptr_t site, DtMap* out) {
    if (!dtg::g_grid || !site || !out) return false;
    const uintptr_t g = site + dtg::g_gridOff;
    DtMap d{};
    const uint32_t k = dtg::g_gridShift;
    if (!dtg::Rd(g + k + 0x9C, &d.w) || !dtg::Rd(g + k + 0xA0, &d.h) || !dtg::Rd(g + k + 0xAC, &d.cell) ||
        !dtg::Rd(g + k + 0xBC, &d.ox) || !dtg::Rd(g + k + 0xC0, &d.oz)) return false;
    // the loader's sanity rules (luau_bridge.cpp:947)
    if (!d.w || !d.h || d.w > 16384 || d.h > 16384 || !(d.cell > 0.01f && d.cell < 100.0f)) return false;
    d.x0 = (double)d.ox * d.cell; d.z0 = (double)d.oz * d.cell;
    d.x1 = d.x0 + (double)d.w * d.cell; d.z1 = d.z0 + (double)d.h * d.cell;
    *out = d;
    return true;
}

// What the ground is made of. The game keeps 32 bytes a cell: a base height and up to four layers of soil on it, each
// with a thickness and a material number. The highest layer with any thickness is what you see. Layout from the
// writer of the game's own dump ("cell %.3f %.3f top %s ...") and checked against a live site: base + layers gives the
// ground height of every cell. The lookup also asks for a fresh copy of ground the GPU has changed, as DtGround does.
struct DtGroundCell { float y; uint8_t material, grass; };      // material 255: no layer on the base
struct DtMaterial { char name[24]; float rgb[3]; };
namespace dtg { struct GroundCell { float base; uint32_t misc[2]; uint32_t bits; float layer[4]; }; static_assert(sizeof(GroundCell) == 32); }

// Every stride-th cell of one row of the DtMapRect grid. ML_FRAME only, like DtGround.
inline bool DtGroundCells(uintptr_t site, uint32_t row, uint32_t stride, uint32_t count, DtGroundCell* out) {
    using namespace dtg;
    if (!g_cells || !site || !out || !stride || !count) return false;
    const uintptr_t g = site + g_gridOff;
    uint32_t w = 0, h = 0;
    if (!Rd(g + 0x9C, &w) || !Rd(g + 0xA0, &h) || w > 16384 || h > 16384 || row >= h || uint64_t(count - 1) * stride >= w) return false;
    const auto at = (const GroundCell* (*)(uintptr_t, uint32_t))(g_ib + g_b->cellAt);
    __try {
        for (uint32_t i = 0; i < count; i++) {
            const GroundCell& c = *at(g, row * w + i * stride);
            DtGroundCell& o = out[i];
            o = {c.base, 255, uint8_t(c.bits >> 13 & 7)};
            for (int k = 0; k < 4; k++) if (c.layer[k] > 0) { o.y += c.layer[k]; o.material = uint8_t(c.bits >> (8 * k) & 31); }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return true;
}
// Whether grass grows on the cell at (x, z). ML_FRAME only, like DtGround.
inline bool DtGrass(uintptr_t site, float x, float z) {
    DtMap m;
    if (!dtg::g_cells || !DtMapRect(site, &m) || !(x >= m.x0 && x < m.x1 && z >= m.z0 && z < m.z1)) return false;
    const auto col = uint32_t((x - m.x0) / m.cell), row = uint32_t((z - m.z0) / m.cell);
    // A row read starts at its first cell. Two cells, a stride apart, reach any other one.
    DtGroundCell pair[2];
    if (!DtGroundCells(site, row, std::max(col, 1u), col ? 2 : 1, pair)) return false;
    return pair[col ? 1 : 0].grass != 0;
}
// The site's materials by number, with the colours the game paints them. 0: not available.
inline int DtMaterials(uintptr_t site, DtMaterial* out, int max) {
    using namespace dtg;
    uintptr_t table = 0; uint64_t n = 0;
    if (!g_cells || !site || !Rd(site + g_b->materials, &table) || !Rd(site + g_b->materials + 8, &n) || !table || !n || n > 32) return 0;
    const int count = std::min(int(n), max);
    for (int i = 0; i < count; i++) {
        const uintptr_t m = table + uintptr_t(i) * 0x178;
        DtMaterial& o = out[i]; o = {};
        __try {
            const char* s = *(const char* const*)m;
            const uint64_t len = *(const uint64_t*)(m + 8);
            if (len < sizeof o.name) memcpy(o.name, s, size_t(len));
            memcpy(o.rgb, (const void*)(m + 0x150), sizeof o.rgb);
        } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
        for (float& c : o.rgb) if (!(c >= 0 && c <= 1)) c = .5f;
    }
    return count;
}

// The game's camera this frame: eye (world x, y, z), unit forward, vertical FOV in degrees, roll in radians.
//  1. build 5c25: the render camera itself, site + 0x35BA0 (the main loop's "lea rax, [r12 + 0x35BA0]" at
//     0x89A6A7, checked at start). Eye = 3 doubles (+0x18 repeats z on foot only), then floats yaw, pitch (radians; yaw 0 =
//     north = -Z, +pi/2 = east), fov (degrees), roll (radians), near, far. The F8 dump's [camera] block is read
//     from here (forward = (sin yaw cos pitch, sin pitch, -cos yaw cos pitch)), and the 3D scene is drawn from
//     it after the chase camera's smoothing, so it is right in machines too (dev/research/overlay_vehicle_2026-12-13.md).
//  2. any other build: the block loader.marker projects with (luau_bridge.cpp:1466-1481). That is a copy the
//     game only refreshes on foot - in a machine its eye becomes the machine's position and its forward freezes.
inline bool DtCamera(uintptr_t site, DtCam* c) {
    using namespace dtg;
    if (!site || !c) return false;
    g_gameCamUsed = g_gameCam && GameCam(site, c);
    if (g_gameCamUsed) return true;
    if (!CamFind(site)) return false;
    __try {
        uintptr_t p = site + g_camOff;
        memcpy(c->eye, (void*)p, 24); memcpy(c->fwd, (void*)(p + 0x20), 12); c->fov = *(float*)(p - 0x64); c->roll = 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return std::isfinite(c->fov) && c->fov > 10 && c->fov < 150;
}
