// Optional Windows x64 Steam transport. Dirt Town guests leave the Steam lobby
// immediately after discovering the host. Use the game's live connections instead.
// We never initialize Steam, pump its callbacks, or close its shared sessions.
#pragma once
#include <windows.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace syncsteam {
static uint64_t HostHint();
static std::vector<uint32_t> ConnectionHints();

namespace detail {
// Public Steamworks flat ABI (steam_api_flat.h and steamnetworkingtypes.h).
// SteamNetworkingIdentity has 128 bytes of payload and is packed. All
// identities below occur at 8-byte-aligned offsets. Use Steam's ID accessors.
struct Identity { unsigned char bytes[136]; };
struct ConnectionInfo {
    Identity remote;
    uint64_t userData;
    uint32_t listenSocket;
    unsigned char addressAndPad[20];
    uint32_t remotePop, relayPop;
    int state, endReason;
    char reason[128], description[128];
    int flags;
    uint32_t reserved[63];
};
// Only the prefix is read. Steam owns the message and must release it.
struct Message {
    const void* data;
    int size;
    uint32_t connection;
    Identity sender;
};
static_assert(sizeof(void*) == 8 && offsetof(Message, sender) == 16);
static_assert(sizeof(ConnectionInfo) == 696 && offsetof(ConnectionInfo, state) == 176 &&
              offsetof(ConnectionInfo, flags) == 440);

struct Api {
    HMODULE module = nullptr;
    void* (*user)() = nullptr;
    void* (*sockets)() = nullptr;
    void* (*messages)() = nullptr;
    uint64_t (*localId)(void*) = nullptr;
    uint64_t (*id)(const Identity*) = nullptr;
    bool (*info)(void*, uint32_t, ConnectionInfo*) = nullptr;
    bool (*accept)(void*, const Identity*) = nullptr;
    int (*send)(void*, const Identity*, const void*, uint32_t, int, int) = nullptr;
    int (*receive)(void*, int, Message**, int) = nullptr;
    void (*release)(Message*) = nullptr;

    template<typename T>
    static bool Bind(HMODULE dll, T& target, const char* name) {
        target = reinterpret_cast<T>(GetProcAddress(dll, name));
        return target != nullptr;
    }
    bool Available() {
        HMODULE dll = GetModuleHandleW(L"steam_api64.dll");
        if (!dll) return false;
        if (dll == module) return true;
        module = nullptr;
        if (!Bind(dll, user, "SteamAPI_SteamUser_v023") ||
            !Bind(dll, sockets, "SteamAPI_SteamNetworkingSockets_SteamAPI_v012") ||
            !Bind(dll, messages, "SteamAPI_SteamNetworkingMessages_SteamAPI_v002") ||
            !Bind(dll, localId, "SteamAPI_ISteamUser_GetSteamID") ||
            !Bind(dll, id, "SteamAPI_SteamNetworkingIdentity_GetSteamID64") ||
            !Bind(dll, info, "SteamAPI_ISteamNetworkingSockets_GetConnectionInfo") ||
            !Bind(dll, accept, "SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser") ||
            !Bind(dll, send, "SteamAPI_ISteamNetworkingMessages_SendMessageToUser") ||
            !Bind(dll, receive, "SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel") ||
            !Bind(dll, release, "SteamAPI_SteamNetworkingMessage_t_Release")) return false;
        module = dll;
        return true;
    }
};
} // namespace detail

class Link {
    int kChannel = 0x53444e31; // SDN1
    bool mesh = false;
    static constexpr int kReliableRestart = 8 | 32;
    static constexpr int kMaxPacket = 64 * 1024;
    detail::Api api;
    void* sockets = nullptr;
    void* messages = nullptr;
    struct Route { uint64_t id; uint32_t handle; };
    std::vector<Route> routes;
    uint64_t nextCheck = 0;
    int slot = -1;

    uint64_t Connected(uint32_t handle, detail::ConnectionInfo& info) const {
        // k_ESteamNetworkingConnectionState_Connected. Reject unauthenticated peers.
        if (!handle || !api.info(sockets, handle, &info) || info.state != 3 || (info.flags & 1)) return 0;
        return api.id(&info.remote);
    }
    bool Live(uint64_t to, detail::ConnectionInfo& info) const {
        // Check the same handle that identifies this exchange. Falling back
        // to an older socket here would skip Wire's connection reset.
        return to && Connected(RouteHandle(to), info) == to;
    }
    bool Wait(const char* reason) {
        host = lobby = self = 0;
        sockets = messages = nullptr;
        peers.clear();
        routes.clear();
        status = reason;
        return false;
    }

public:
    Link() = default;
    static Link PairedTest() {
        Link l;
        l.kChannel = 0x53445431; // SDT1, separate from designs and point sharing
        return l;
    }
    // Dirt Town also links every pair of guests. A mesh link uses those connections, on a channel of its own, so
    // players with S&D reach each other whether or not the host has it.
    static Link Mesh() {
        Link l;
        l.kChannel = 0x53445031; // SDP1
        l.mesh = true;
        return l;
    }
    // Connection hints are ordered oldest to newest. Remember only the
    // latest verified route for continuity across membership refreshes.
    uint32_t RouteHandle(uint64_t id) const {
        for (auto it = routes.rbegin(); it != routes.rend(); ++it)
            if (it->id == id) return it->handle;
        return 0;
    }
    uint64_t lobby = 0, self = 0, host = 0; // lobby is a host key, never a membership assertion
    std::vector<uint64_t> peers;
    std::string status;

    void Reset() {
        Wait("");
        slot = -1;
        nextCheck = 0;
    }
    bool Update(int player, uint64_t nowMs) {
        if (player < 0 || player > 7) { Reset(); return false; }
        if (player == slot && nowMs < nextCheck) return host != 0;
        slot = player;
        nextCheck = nowMs + 500;
        if (!api.Available()) return Wait("Steam messaging unavailable");
        void* user = api.user();
        sockets = api.sockets();
        messages = api.messages();
        if (!user || !sockets || !messages) return Wait("Waiting for Steam");
        self = api.localId(user);
        host = HostHint();
        if (!self || !host || ((player == 0) != (self == host))) return Wait("Waiting for host identity");
        lobby = host;
        routes.clear();
        peers.clear();
        for (uint32_t handle : ConnectionHints()) {
            detail::ConnectionInfo info{};
            const uint64_t remote = Connected(handle, info);
            if (!remote || remote == self || (player && !mesh && remote != host)) continue;
            routes.push_back({remote, handle});
            if (std::find(peers.begin(), peers.end(), remote) != peers.end()) continue;
            peers.push_back(remote);
            // Guest wire traffic initiates the message session. Accept pending
            // sessions only for verified game peers. Never send unsolicited designs.
            if (!player || mesh) api.accept(messages, &info.remote);
        }
        if (player && peers.empty()) return Wait("Waiting for host connection");
        status.clear();
        return true;
    }
    bool Send(uint64_t to, const std::string& data) const {
        detail::ConnectionInfo info{};
        if (data.empty() || data.size() > kMaxPacket || !Live(to, info)) return false;
        return api.send(messages, &info.remote, data.data(), uint32_t(data.size()), kReliableRestart, kChannel) == 1;
    }
    bool Receive(uint64_t& from, std::string& data) const {
        if (!messages) return false;
        // Bound work even if unrelated packets reach our channel.
        for (int n = 0; n < 4; ++n) {
            detail::Message* raw = nullptr;
            if (api.receive(messages, kChannel, &raw, 1) != 1 || !raw) return false;
            std::unique_ptr<detail::Message, decltype(api.release)> msg(raw, api.release);
            if (!msg->data || msg->size <= 0 || msg->size > kMaxPacket) continue;
            detail::ConnectionInfo info{};
            const uint64_t sender = api.id(&msg->sender);
            if (!Live(sender, info)) continue;
            data.assign(static_cast<const char*>(msg->data), size_t(msg->size));
            from = sender;
            return true;
        }
        // Four discarded messages used one receive slot. Only an empty
        // channel ends the batch. Wire ignores sender zero and keeps its
        // per-tick limit even when an old connection left many packets.
        from = 0;
        data.clear();
        return true;
    }
};
} // namespace syncsteam
