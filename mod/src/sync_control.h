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
static void PollNetwork(uint64_t now) {
    const int player=Player();
    if (sessionPlayer!=player) {
        ResetSession();
        sessionPlayer=player;
    }
    if (!enabled || player<0 || player>7 || !g_fromSticks || g_trial || g_independent) {
        if (ready) Disconnect();
        return;
    }
    if (now>=nextHints) {
        nextHints=now+500;
        syncsteam::RefreshHints(player);
    }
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
    if (player) {
        if (!wire.connected || oldEpoch!=wire.epoch) AutoReset();
        mpown::LiveRules(wire.connected ? std::string_view(wire.rules) : std::string_view{});
    }
}
static std::string NetworkStatus() {
    if (!enabled) return "Manual snapshots";
    if (!ready) return link.status.empty() ? "Waiting for Steam session" : link.status;
    return wire.status;
}
}
