// Shared Windows game profiles. Only DtGameInit selects a profile, before callbacks start.
// Keep model and calibration checks independent of the Windows and loader headers.
#pragma once
#include <cstdint>
#include <string_view>

namespace dtg {
struct Build {
    const char* id; uint64_t size;
    uint32_t ground; const char* hGround; uint32_t rot; uint32_t heading;
    uint32_t mach, seat, player, walkers;
    uint32_t online, pending, inputs, inputStride, attachments, carrier, loaderRegistry;
    uint32_t poseSlot, scriptTable, scriptPose, bodyIndex, mounted;
    uint32_t holdSite, holdTarget, eligible, enter, cameraState, cameraTransition;
    uint32_t cellAt, materials;
};
// Steam public 27535554. Areas are part of the site.
inline constexpr Build kPublic{
    "8bc760ee0dcf", 34397464, 0xD19D00, "c5e057db448b81202c0000", 0x1BE02F0, 0x1190,
    0x15760, 0x15B5C, 0x15C14, 0x15690,
    0x163B8, 0x15E28, 0x15958, 0xE4, 0x11BE8, 0x1050, 0x11BD8,
    0x278, 0x1F3F870, 0x1E1F40, 0x1064, 0x1068,
    0x11BE8AC, 0xD2B4C0, 0xD61250, 0xDB1C90, 0x35800, 0x37200,
    0x8F9FB0, 0x31B8};
// Steam staging5 27700264. The site owns a separate stake object.
inline constexpr Build kStaging{
    "d92831bb5c11", 31951640, 0xC39920, "c5d857e4448b81f8100000c5fa109964", 0x1A31D90, 0x1190,
    0x11820, 0x11A4C, 0x11B14, 0x11750,
    0x121C0, 0x11D28, 0x11A00, 0xE8, 0xE5D8, 0x1060, 0xE7A8,
    0x280, 0x1D1CB60, 0x1C2DE0, 0x1184, 0x1188,
    0x10A9B0A, 0xC48A90, 0xC77CE0, 0xCA5890, 0x23820, 0x35640,
    0x8B6410, 0x13E8};
inline const Build* g_b = nullptr;
inline bool Staging() { return g_b == &kStaging; }
inline bool SupportedBuild() { return g_b == &kPublic || Staging(); }
// A saved machine definition cannot select a game profile. Offline catalog checks
// have no running game. In game the definition must match this process exactly.
inline bool ReviewedBuild(std::string_view id) {
    return g_b ? SupportedBuild() && id == g_b->id : id == kPublic.id || id == kStaging.id;
}
} // namespace dtg
