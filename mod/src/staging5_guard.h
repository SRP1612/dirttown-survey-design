// Private staging5 preflight. These checks never grant production eligibility.
#pragma once
#include "staging5.h"
#include <psapi.h>
#include <atomic>
#include <string>

namespace staging5 {
enum class Edition { Plugin, Complete, Standalone };
enum class Stop { None, Identity, Mapping, Host, Event, Terrain, Digest, Site, Read, Write, Share, Camera, Edge, Session, Functions };
struct Capabilities {
    bool digest{}, site{}, stakeRead{}, stakeWrite{}, share{}, camera{}, edge{}, session{}, functions{};
};
inline constexpr Capabilities verified{}; // no exact-build evidence for these capabilities
inline Stop Missing(const Capabilities& c) {
    if (!c.digest) return Stop::Digest;
    if (!c.site) return Stop::Site;
    if (!c.stakeRead) return Stop::Read;
    if (!c.stakeWrite) return Stop::Write;
    if (!c.share) return Stop::Share;
    if (!c.camera) return Stop::Camera;
    if (!c.edge) return Stop::Edge;
    if (!c.session) return Stop::Session;
    return c.functions ? Stop::None : Stop::Functions;
}
struct Call { uint32_t at, target; };
inline constexpr Call calls[] = {
    {0xE514A4,0xC54450}, {0xE54317,0xC54450}, {0x92498D,0x9075A0},
    {0x924A18,0xC60EA0}, {0x92006F,0}
};
inline bool Events(const uint8_t* image) {
    for (auto [at,target] : calls) {
        auto p = image + at;
        if (!target) {
            if (memcmp(p,"\x3a\x84\x24\x60\x04\x00\x00",7)) return false;
        } else {
            int32_t rel;
            memcpy(&rel,p+1,4);
            if (*p != 0xE8 || int64_t(at)+5+rel != target) return false;
        }
    }
    return true;
}
inline size_t Extent(const uint8_t* image) {
    MODULEINFO info{};
    HMODULE exe = GetModuleHandleW(nullptr);
    if (!image || image != reinterpret_cast<uint8_t*>(exe) ||
        !K32GetModuleInformation(GetCurrentProcess(),exe,&info,sizeof info) || info.lpBaseOfDll != image) return 0;
    return info.SizeOfImage;
}
inline Stop Inspect(Edition edition, const uint8_t* p, size_t mapped) {
    if (!p || mapped != mappedSize) return Stop::Mapping;
    __try {
        if (!HostSignatures(p,mapped)) return Stop::Host;
        // Upstream can already own the five event sites in Plugin and Complete.
        if (edition == Edition::Standalone && !Events(p)) return Stop::Event;
        if (memcmp(p+0x8B6410,"\x48\x83\xec\x28\x89\xd0\x41\x89\xd1\x31\xd2\x49\x89\xc8\xf7\xb1\x9c\x00\x00\x00",20) ||
            memcmp(p+0x8B6C00,"\x41\x57\x41\x56\x55\x57\x56\x53\x48\x83\xec\x58\x0f\x11\x74\x24\x40",17) ||
            memcmp(p+0x8CAD28,"\xe8\xd3\xbe\xfe\xff",5)) return Stop::Terrain;
        return Stop::None;
    } __except(EXCEPTION_EXECUTE_HANDLER) { return Stop::Mapping; }
}
// Directly testable downstream of Refusal. The caller owns the next step.
template<class Next>
Stop Preflight(Edition edition, std::string_view game, uint64_t bytes, const uint8_t* p, size_t mapped,
               const Capabilities& caps, Next next) {
    if (game != id || bytes != fileSize) return Stop::Identity;
    auto stop = Inspect(edition,p,mapped);
    if (stop != Stop::None) return stop;
    stop = Missing(caps);
    if (stop != Stop::None) return stop;
    next();
    return Stop::None;
}

// The loader has no unsubscribe. Partial registrations stay inert indefinitely.
struct Pair {
    std::atomic<bool> ready{false};
    template<class Tick, class Frame, class Setup>
    bool Bind(Tick tick, Frame frame, Setup setup) {
        ready = false;
        const bool t = tick(), f = frame();
        if (!t || !f) return false;
        if (!setup()) return false;
        ready = true;
        return true;
    }
    template<class Fn> void Dispatch(Fn fn) const { if (ready.load()) fn(); }
};

enum class Role { Unknown, Solo, Host, Guest };
struct Session {
    uintptr_t site{}, tickSite{};
    bool confirmed{}, scanned{}, sdkRead{}, onlineRead{}, playerRead{};
    int sdkOnline{-1}, sdkPlayer{-1}, online{-1}, player{-1};
};
inline Role Resolve(const Session& s) {
    if (!s.site || s.site != s.tickSite || !s.confirmed || !s.scanned || !s.sdkRead ||
        !s.onlineRead || !s.playerRead || s.sdkOnline != s.online || s.player != s.sdkPlayer ||
        s.player < 0 || (s.online != 0 && s.online != 1)) return Role::Unknown;
    if (!s.online) return s.player == 0 ? Role::Solo : Role::Unknown;
    return s.player == 0 ? Role::Host : Role::Guest;
}
// Independent provider evidence for the exact load event. Never constructed
// by production from the log. The reader only corroborates an observation.
struct LoadProof {
    std::string log,line;
    size_t offset{};
    uint64_t volume{},file{},created{};
    bool operator==(const LoadProof&) const = default;
    bool Present() const { return !log.empty() && !line.empty() && file && created; }
};
struct Context {
    uintptr_t site{}, object{};
    uint64_t generation{};
    std::string map, save;
    // Positive new-game evidence is independent of a missing save name.
    bool verifiedNewGame{};
    LoadProof load;
    bool operator==(const Context&) const = default;
    bool Loaded() const {
        return site && object && generation && !map.empty() && map != "site" && map != "start" &&
               !save.empty() && (verifiedNewGame == (save == "~unsaved"));
    }
    bool Known() const {
        return Loaded() && !verifiedNewGame;
    }
};
enum class Action { Edit, Undo, Draft, Queue, Track, Share, Request };
inline bool Permit(Action op, const Context& captured, const Context& current, Role role) {
    if (captured != current || !(op == Action::Draft ? captured.Loaded() : captured.Known())) return false;
    if (op == Action::Request) return role == Role::Guest;
    if (op == Action::Track || op == Action::Draft) return role == Role::Solo;
    if (op == Action::Share) return role == Role::Host;
    return role == Role::Solo || role == Role::Host;
}
// No confirmed generation or scan status in SDK v5. Never manufacture them
// from the log, frame address, a player number or a previous successful read.
#if defined(SD_N1_TEST_INPUTS)
#if !defined(SD_PANEL_FIXTURE) || defined(SURVEY_STANDALONE) || defined(_WINDLL) || defined(_USRDLL)
#error "SD_N1_TEST_INPUTS requires the isolated panel test executable"
#endif
// Requires a provider definition in the opting-in fixture translation unit.
namespace fixture {
    Context Observation();
    Session Evidence(uintptr_t site);
    Role WorkerRole();
}
inline Context ConfirmedContext() { return fixture::Observation(); }
#else
inline Context ConfirmedContext() { return {}; }
#endif
// Workers require independent published authority. They cannot query MLApi or game memory.
#if defined(SD_N1_TEST_INPUTS)
inline Role PublishedRole() { return fixture::WorkerRole(); }
#else
inline Role PublishedRole() { return Role::Unknown; }
#endif
struct Pending {
    Action action;
    Context origin;
    bool Current(const Context& now, Role role) const { return Permit(action,origin,now,role); }
};
} // namespace staging5
