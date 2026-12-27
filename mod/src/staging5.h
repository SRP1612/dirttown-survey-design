// Facts published in Dirt Town Mod Loader v4.1.7 (MIT, veilednet).
// Identification and eligibility are separate. Never fall back to public or older staging.
#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace staging5 {
inline constexpr char id[] = "d92831bb5c11";
inline constexpr char branch[] = "staging5";
inline constexpr uint64_t fileSize = 31951640;
// Read-only version markers in depot 5275592, manifest 248104323712822514.
inline constexpr uint32_t mappedSize = 0x20B0000;
inline constexpr char marker[] = "d92831bb5c11\0" "0.2.0";
inline constexpr uint32_t machines = 0x11820, seat = 0x11A4C, player = 0x11B14, walkers = 0x11750;
inline constexpr uint32_t online = 0x121C0, centre = 0x1A317F0, positionSlot = 31;
inline constexpr uint32_t ground = 0xC39920, rotation = 0x1A31D90, heading = 0x1190;
inline constexpr char groundBytes[] = "c5d857e4448b81f8100000c5fa109964";
inline constexpr uint32_t grid = 0x1BB8;

// Validate published signatures without executing the image. No events or memory changes here.
inline bool HostSignatures(const uint8_t* image, size_t size) {
    if (!image || size != mappedSize) return false;
    const auto at = [=](uint32_t rva, const char* bytes, size_t n) {
        return rva <= size && n <= size - rva && !memcmp(image+rva, bytes, n);
    };
    return at(0x1BF26C1, marker, sizeof(marker)) && at(0x1C3777B, marker, sizeof(marker))
        && at(centre, "\x56\x53\x48\x81\xec\xe8\x00\x00\x00\xc5\xf8\x11\x74\x24\x40\xc5", 16)
        && at(rotation, "\x48\x81\xec\xb8\x00\x00\x00\xc5\xf8\x11\x74\x24\x10\xc5\xf8\x11", 16)
        && at(ground, "\xc5\xd8\x57\xe4\x44\x8b\x81\xf8\x10\x00\x00\xc5\xfa\x10\x99\x64", 16)
        && at(0x924A0D, "\x48\x89\xfa\x48\x8d\x8c\x24\x90\x32\x00\x00", 11)
        && at(0x1718A90, "\x48\x8b\x05\x31\xd2\x94\x00\x48\x8b\x09\x83\x88\x58\x20\x00\x00\x02\x48\x89\x88\x7c\x20\x00\x00", 24)
        && at(0x176ACCE, "\x48\x8b\x15\x6b\xb0\x8f\x00\x48\x89\xcb\xb9\x60\x2d\x00\x00\xff\x15\xb5\xbf\x3e\x00", 21);
}

inline uint64_t CurrentSize() {
    wchar_t path[MAX_PATH]{};
    const auto n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    WIN32_FILE_ATTRIBUTE_DATA fa{};
    if (!n || n >= MAX_PATH || !GetFileAttributesExW(path, GetFileExInfoStandard, &fa)) return 0;
    return (uint64_t(fa.nFileSizeHigh) << 32) | fa.nFileSizeLow;
}

inline const char* Refusal(std::string_view game, uint64_t size) {
    if (game != id) return "wrong game ID";
    if (size != fileSize) return "wrong executable size";
    // No approved S&D site, terrain, camera and stake profile for these bytes yet.
    return "staging5 profile pending verification";
}
// Loader effects have their own lifetime, independent of S&D readiness.
inline const char* Duplicate(bool eligible) {
    return eligible ? "external S&D suppressed by Complete, built-in pending startup"
                    : "external S&D suppressed by Complete, built-in inactive";
}
template<class Patch, class Menu, class Engine>
bool LoaderStart(bool requested, bool eligible, Patch patch, Menu menu, Engine engine) {
    if (!requested && !eligible) { menu(); return false; }
    return patch() && eligible && engine();
}
template<class Start, class Report>
bool Worker(bool run, Start start, Report report) {
    const bool ready = run && start();
    report();
    return ready;
}
} // namespace staging5
