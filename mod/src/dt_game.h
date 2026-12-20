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
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "modloader.h"

namespace dtg {
// Per build, from the loader's tables. id + exe size: src/kit.cpp:597-648 (the loader requires both to match,
// kit.cpp:746-748). ground/hGround/rot/heading: the Build table, src/kit_bring.cpp:84-159 (fields in the order of
// kit_bring.cpp:75-80: ground is the 3rd value of the 3rd row, rot the 6th of the 2nd row, heading the last of the
// 1st row, hGround the 4th string of the 6th string row; hRot is "4883ec78" on every build).
// mach/seat/player/walkers: kit.cpp LightBuild rows (siteMachines, siteSeat, sitePlayer, siteWalkers; kit.cpp:594).
struct Build {
    const char* id; uint64_t size;
    uint32_t ground; const char* hGround; uint32_t rot; uint32_t heading;
    uint32_t mach, seat, player, walkers;
};
inline const Build kBuilds[] = {
    { "d688fe6ae923", 32177152, 0xBDC6B0, "c5d857e4448b81982b0000", 0x19D4380, 0xEF0,  0x15290, 0x1567C, 0x15734, 0x151C0 }, // kit_bring.cpp:84-97, kit.cpp:598-606
    { "6567e33bb70c", 32364032, 0xBF87D0, "c5d857e4448b81582c0000", 0x1A00C00, 0xEF0,  0x158A0, 0x15C8C, 0x15D54, 0x157D0 }, // kit_bring.cpp:100-113, kit.cpp:608-616
    { "48a77946f76f", 32450048, 0xC1B690, "c5d857e4448b81382c0000", 0x1A0EFE0, 0x10F0, 0x15750, 0x15B3C, 0x15BF4, 0x15680 }, // kit_bring.cpp:116-129, kit.cpp:618-626
    { "5c25db8fe242", 32745472, 0xC55750, "c5d857e4448b81582c0000", 0x1A4E620, 0x10F0, 0x15770, 0x15B5C, 0x15C14, 0x156A0 }, // kit_bring.cpp:132-145, kit.cpp:629-637
    { "4b79ec0bbdee", 32819200, 0xC619F0, "c5d857e4448b81582c0000", 0x1A5F160, 0x1110, 0x15790, 0x15B7C, 0x15C34, 0x156C0 }, // kit_bring.cpp:146-159, kit.cpp:639-647
    { "3c3449b46d64", 33298944, 0xCBD8F0, "c5d857e4448b81582c0000", 0x1AC7760, 0x1110, 0x15110, 0x154EC, 0x155B4, 0x15040 }, // loader 4.0.0 k3c34
    { "25c710534b58", 33303552, 0xCBD930, "c5d857e4448b81582c0000", 0x1AC8320, 0x1110, 0x15110, 0x154EC, 0x155B4, 0x15040 }, // local loader port (research/port_tools)
    { "6b14b4017d86", 34386712, 0xD42890, "c5e057db448b81a82c0000", 0x1BB0AE0, 0x1170, 0x154A0, 0x1589C, 0x15954, 0x153D0 }, // loader 4.0.6 kB6b1 (staging3 27489676)
};
using GroundFn = float (*)(uintptr_t site, float x, float z);   // kit_bring.cpp:367
using RotFn = float* (*)(float* out, uintptr_t m);              // kit_bring.cpp:57: out = quaternion (x, y, z, w)
inline const MLApi* g_ml = nullptr;
inline const char* g_mod = "";
inline uint8_t* g_ib = nullptr;          // the game's image base: ml->game (sdk/modloader.h:91); the loader uses
                                         // GetModuleHandleW(nullptr) (kit.cpp:663) - the same module
inline const Build* g_b = nullptr;
inline GroundFn g_ground = nullptr;
inline RotFn g_rot = nullptr;
inline uintptr_t g_autosaveHz = 0;      // address of the simulation rate used by the verified autosave check
inline bool g_grid = false;              // DtMapRect verified (5c25, 25c7, 6b14)
inline uint32_t g_gridOff = 0x3990;      // site + this: terrain grid (5c25/25c7 0x3990, 6b14 0x39F0)
inline uint32_t g_gridShift = 0;         // grid fields +0x18 on 25c7 (ground routine reads grid+0xC4 for the cell, not +0xAC)
inline uint32_t g_renderCam = 0x35BA0;   // site + this: the render camera (5c25 0x35BA0, 25c7 0x34EC0, 6b14 0x356A0)
inline uint32_t g_areasOff = 0x1610;     // stick object g -> areas offset (5c25/25c7 0x1610, 6b14 0x1650)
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
// a machine by number in the site's vector<Machine*> (src/ml_api.cpp:190-194, MachineAt)
inline uintptr_t MachineAt(uintptr_t s, int64_t n) {
    uintptr_t b = 0, e = 0, m = 0;
    if (!Rd(s + g_b->mach, &b) || !Rd(s + g_b->mach + 8, &e)) return 0;
    if (n < 0 || !b || e < b || (e - b) / 8 > 4096 || (uint64_t)n >= (e - b) / 8) return 0;
    return Rd(b + (uint64_t)n * 8, &m) ? m : 0;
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
    g_autosaveHz = 0;
    g_ml = ml; g_mod = mod ? mod : "";
    if (!ml) return false;
    if (ml->version < 3) { ml->Log(g_mod, "dt_game: loader API %d has no game_id (needs 3): no ground height", ml->version); return false; }
    g_ib = ml->game;
    const char* id = ml->game_id ? ml->game_id : "";
    // the exe's size, as kit.cpp:743-748 checks it next to the id
    wchar_t exe[MAX_PATH] = L""; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    WIN32_FILE_ATTRIBUTE_DATA fa{}; uint64_t size = 0;
    if (GetFileAttributesExW(exe, GetFileExInfoStandard, &fa)) size = ((uint64_t)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
    for (const Build& b : kBuilds) if (!strcmp(id, b.id) && size == b.size) g_b = &b;
    if (!g_b || !g_ib) {
        ml->Log(g_mod, "dt_game: game %s (%llu bytes) is not a build the loader's tables have: no ground height", *id ? id : "(no id)", (unsigned long long)size);
        return false;
    }
    // the same checks the loader makes before using these routines (kit_bring.cpp:989-990, 998)
    g_ground = Is(g_b->ground, g_b->hGround) ? (GroundFn)(g_ib + g_b->ground) : nullptr;
    g_rot = Is(g_b->rot, "4883ec78") ? (RotFn)(g_ib + g_b->rot) : nullptr;
    // Map grid (5c25 only). The loader's grid layout (luau_bridge.cpp:940-947, g_gridShift 0 up to 5c25 per
    // luau_bridge.cpp:897): width u32 +0x9C, height u32 +0xA0, cell float +0xAC, origin cells i32 +0xBC/+0xC0. The
    // loader finds the grid by "lea r10, [rcx + disp32]" in the height code (luau_bridge.cpp:930); in 5c25's ground
    // routine that is lea r10, [rcx+0x3990] at +0x10F, and the same routine reads every field above at grid+offset
    // (cell +0x0B, ox +0xC4, oz +0xD8, width +0xE4, height +0xF0), all from rcx = site. Those bytes are checked here.
    // 25c7 (research/port_tools/dtgame_25c7.py): same routine, every grid field read +0x18 further (the loader's
    // g_gridShift); the render camera moved to site+0x34EC0 (lea rax, [r12+0x34EC0] at 0x9097F6).
    if (g_ground && !strcmp(g_b->id, "5c25db8fe242"))
        g_grid = Is(g_b->ground + 0x0B, "c5fa10993c3a0000") && Is(g_b->ground + 0xC4, "442b894c3a0000") &&
                 Is(g_b->ground + 0xD8, "442b81503a0000") && Is(g_b->ground + 0xE4, "448b912c3a0000") &&
                 Is(g_b->ground + 0xF0, "443b81303a0000") && Is(g_b->ground + 0x10F, "4c8d9190390000");
    if (g_ground && !strcmp(g_b->id, "25c710534b58")) {
        g_grid = Is(g_b->ground + 0x0B, "c5fa1099543a0000") && Is(g_b->ground + 0xC4, "442b89643a0000") &&
                 Is(g_b->ground + 0xD8, "442b81683a0000") && Is(g_b->ground + 0xE4, "448b91443a0000") &&
                 Is(g_b->ground + 0xF0, "443b81483a0000") && Is(g_b->ground + 0x10F, "4c8d9190390000");
        g_gridOff = 0x3990; g_gridShift = 0x18;
        // 25c7 main loop: save_minutes, minutes to seconds, site tick, then seconds to ticks.
        if (Is(0x915985, "c4c17a10a424d42c0000") && Is(0x917888, "c5da590560e63b01418b9c24446d0100") &&
            Is(0x9178A1, "c5fa5905f71c3201"))
            g_autosaveHz = uintptr_t(g_ib + 0x1C395A0);
    }
    if (g_ground && !strcmp(g_b->id, "6b14b4017d86")) {
        // 6b14: ground tail-calls 0xD427C0, which reads grid at site+0x39F0 with unshifted field offsets (cell +0xAC, w +0x9C, h +0xA0, ox +0xBC, oz +0xC0)
        g_grid = Is(0xD427C0 + 0x00, "c5fa10819c3a0000") && Is(0xD427C0 + 0x1A, "442b81b03a0000") &&
                 Is(0xD427C0 + 0x2E, "442b89ac3a0000") && Is(0xD427C0 + 0x3A, "448b918c3a0000") &&
                 Is(0xD427C0 + 0x46, "443981903a0000") && Is(0xD427C0 + 0x65, "4c8d91f0390000");
        g_gridOff = 0x39F0; g_gridShift = 0;
        g_areasOff = 0x1650; g_machShift = 0x30;
    }
    if (!strcmp(g_b->id, "5c25db8fe242")) g_gameCam = Is(0x89A6A7, "498d8424a05b0300");
    if (!strcmp(g_b->id, "25c710534b58")) { g_gameCam = Is(0x9097F6, "498d8424c04e0300"); g_renderCam = 0x34EC0; }
    if (!strcmp(g_b->id, "6b14b4017d86")) { g_gameCam = Is(0x985AA3, "498d87a0560300"); g_renderCam = 0x356A0; }
    ml->Log(g_mod, "dt_game: game %s: ground height %s (game+0x%X), machine rotation %s, map rectangle %s, camera %s",
            g_b->id, g_ground ? "on" : "OFF (routine bytes differ)", g_b->ground, g_rot ? "on" : "off", g_grid ? "on" : "off", g_gameCam ? "the game's render camera" : "by search (on foot only)");
    return g_ground != nullptr;
}

// New sites start at tick zero. Mirror the game's lroundf threshold, but never
// infer a successful save from it. Zero means unavailable or already due.
inline int DtFirstAutosaveSeconds(uintptr_t site) {
    using namespace dtg;
    float minutes, hz;
    int tick;
    if (!site || !g_autosaveHz || !Rd(g_autosaveHz, &hz) || !Rd(site + 0x2CD4, &minutes) ||
        !Rd(site + 0x16D44, &tick) || tick < 0 || !(hz >= 1 && hz <= 1000) ||
        !(minutes > 0 && minutes <= 1440)) return 0;
    const int due = std::max(1L, std::lround(minutes * 60.f * hz));
    return tick < due ? int(std::ceil((due - tick) / double(hz))) : 0;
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
//  2. seated: the machine's forward (+Z) from the game's rotation routine, as kit_bring.cpp:217-220 computes it;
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
        if (!g_rot) return false;
        alignas(16) float q[4] = {};
        __try { g_rot(q, m); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
        return Bearing(2 * (q[0] * q[2] + q[3] * q[1]), 1 - 2 * (q[0] * q[0] + q[1] * q[1]), deg);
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
