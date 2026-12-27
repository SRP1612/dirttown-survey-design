#pragma once

// Direct writes belong to the host. Group Owners controls the
// game's own stick requests, even when the rules arrive by auto sync.
struct ToolAccess {
    // Build policy for native guest requests. Never authorizes direct writes or host saves.
    static constexpr bool kGuestStakeRequests = true;
    bool multiplayer;
    int player; // 0 host, positive guest, negative while joining
    bool followingHost;
    bool named;
    constexpr ToolAccess(bool online, int slot, bool viewing, bool namedSave)
        : multiplayer(online), player(slot), followingHost(viewing), named(namedSave) {}

    bool EditGameStakes() const { return named && !followingHost && (!multiplayer || player == 0); }
    bool RequestStakes() const { return named && kGuestStakeRequests && multiplayer && player > 0 && !followingHost; }
    bool EditPoints(bool independent) const { return independent || EditGameStakes() || RequestStakes(); }
    bool LocalColours() const { return named && multiplayer && player > 0; }
    bool StartTracking() const { return named && !multiplayer && !followingHost; }
    static constexpr const char* hostHint = "Editing needs an active player slot and a local design.";
};
