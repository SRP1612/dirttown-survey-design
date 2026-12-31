#pragma once
#include "sync_log.h"
#include "sync_steam.h"
#include "sync_wire.h"

namespace syncsteam {
static SessionLog hints;
static int hintPlayer=-1;
// The loader and the log can disagree for a moment around a join. Withhold the
// hints until they agree. Clearing them would read the whole log again each time.
static uint64_t HostHint() { return hints.player==hintPlayer ? hints.host : 0; }
// Local continuity check for queued requests. Game permissions are still checked for each write.
struct GuestSession {
    uint64_t host = HostHint(), join = hints.guestJoin;
    unsigned log = hints.generation;
    bool operator==(const GuestSession&) const = default;
};
static std::vector<uint32_t> ConnectionHints() {
    return hints.player==hintPlayer ? hints.Eligible() : std::vector<uint32_t>{};
}

static void RefreshHints(int player) {
    static const auto suffix="."+std::to_string(GetCurrentProcessId())+".log";
    hintPlayer=player;
    // A log that cannot be opened this time keeps the last hints. Steam still
    // checks every connection before use.
    WithLogText([](const std::string& text,unsigned gen) {
        if (g_logTextFile.ends_with(suffix)) hints.Advance(text,gen,g_logTextFile);
        else hints={};
    });
}
}

namespace coop {
static syncsteam::Link link;
static syncwire::Wire wire;
static bool enabled=true, ready=false;
static int sessionPlayer=-1;
static uint64_t nextHints=0;
static syncwire::Wire& Network() { return wire; }
static bool AutoActive() { return enabled && ready && (sessionPlayer==0 || wire.GuestReady()); }
// Still connected to the same host, but newer updates may be waiting unread.
static bool CatchingUp() { return enabled && ready && sessionPlayer>0 && wire.connected && !wire.GuestReady(); }
static const std::string& AutoRules() {
    static owners::Table last;
    static std::string rules;
    static const std::string missing;
    if (!mpown::g_online || !mpown::g_host || mpown::g_site!=g_site) return missing;
    auto effective=mpown::g_table;
    if (mpown::g_hookState!=1) effective.on=false;
    if (rules.empty() || last!=effective) {
        last=effective;
        rules=owners::Serialise(last);
    }
    return rules;
}
}
