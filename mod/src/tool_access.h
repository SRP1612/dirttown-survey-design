#pragma once

// S&D edits go directly to the host's stakes. Group Owners controls the
// game's own stick requests, even when the rules arrive by auto sync.
struct ToolAccess {
    bool multiplayer;
    int player; // 0 host, positive guest, negative while joining
    bool followingHost;

    bool EditGameStakes() const { return !followingHost && (!multiplayer || player == 0); }
    bool EditPoints(bool independent) const { return independent || EditGameStakes(); }
    bool LocalColours() const { return multiplayer && player > 0; }
    bool StartTracking() const { return !multiplayer && !followingHost; }
    static constexpr const char* hostHint = "Only the host can edit game stakes in S&D.";
};
