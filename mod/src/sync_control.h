#pragma once
namespace coop {
// Only the frame thread owns the transport. A manual file operation and
// automatic updates never compete for the same guest overlay.
static void Disconnect() {
    AutoReset();
    wire.Reset();
    link.Reset();
    ready=false;
    nextHints=0;
    mpown::LiveRules({});
}
static void ResetSession() {
    Disconnect();
    Stop();
    enabled=true;
    sessionPlayer=-1;
    syncsteam::hints={};
}
static void SetAutomatic(bool on) {
    if (on==enabled) return;
    Disconnect();
    Stop();
    enabled=on;
}
// Catching up hides the host view and withholds its rules without discarding
// the decoded survey. A lost connection or a new host session discards both.
static void FollowHost(uint64_t oldEpoch) {
    if (!wire.connected || oldEpoch!=wire.epoch) AutoReset();
    mpown::LiveRules(wire.GuestReady() ? std::string_view(wire.rules) : std::string_view{});
}
static void PollNetwork(uint64_t now) {
    const int player=Player();
    if (sessionPlayer!=player) {
        // A guest can briefly lose its number before returning in a new slot.
        // Drop the old view and permissions, but keep a manual pause until
        // explicit resume, a host role change or ResetSession on site unload.
        const bool keepPause=!enabled && sessionPlayer!=0 && player!=0;
        ResetSession();
        sessionPlayer=player;
        if (keepPause) enabled=false;
    }
    // Guest projects need the host identity even with Game stakes sync paused.
    // Reading the game's session log opens no connection and sends no project data.
    const bool sync = enabled && player>=0 && player<=7 && g_fromSticks && !ZeroTrial() && !g_independent;
    if (!sync && ready) Disconnect();
    if ((sync || player>0) && now>=nextHints) {
        nextHints=now+500;
        syncsteam::RefreshHints(player);
    }
    if (!sync) return;
    const auto oldHost=link.host;
    const bool available=link.Update(player,now);
    if (!available || (oldHost && link.host!=oldHost)) {
        if (ready) { AutoReset(); wire.Reset(); mpown::LiveRules({}); }
        ready=false;
        if (!available) return;
    }
    ready=true;
    const auto oldEpoch=wire.epoch;
    // A crew can set permissions before placing the very first stake.
    if (!player) wire.PublishRules(AutoRules());
    wire.Tick(link,now);
    if (player) FollowHost(oldEpoch);
}
static std::string NetworkStatus() {
    if (!enabled) return "Manual snapshots";
    if (!ready) return link.status.empty() ? "Waiting for Steam session" : link.status;
    return wire.status;
}
}
