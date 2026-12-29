#pragma once

// Direct writes belong to the host. Group Owners controls the
// game's own stick requests, even when the rules arrive by auto sync.
struct ToolAccess {
    // Build policy for native guest requests. Never authorizes direct writes or host saves.
    static constexpr bool kGuestStakeRequests = true;
    bool multiplayer;
    int player; // 0 host, positive guest, negative while joining
    bool followingHost;

    bool EditGameStakes() const { return !followingHost && (!multiplayer || player == 0); }
    bool RequestStakes() const { return kGuestStakeRequests && multiplayer && player > 0 && !followingHost; }
    bool EditPoints(bool independent) const { return independent || EditGameStakes() || RequestStakes(); }
    bool LocalColours() const { return multiplayer && player > 0; }
    // Tracking never edits the design. Each player grades with their own seat, a shared view included.
    bool StartTracking() const { return multiplayer ? player >= 0 : !followingHost; }
    static constexpr const char* hostHint = "Editing needs an active player slot and a local design.";
};
