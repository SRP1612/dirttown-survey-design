#pragma once
#include "sync_log.h"
#include "sync_steam.h"
#include "sync_wire.h"

namespace syncsteam {
static SessionLog hints;
static uint64_t HostHint() { return hints.host; }
static std::vector<uint32_t> ConnectionHints() { return hints.handles; }

static void RefreshHints(int player) {
    static const auto suffix="."+std::to_string(GetCurrentProcessId())+".log";
    if (!WithLogText([](const std::string& text,unsigned gen) {
        if (g_logTextFile.ends_with(suffix)) hints.Advance(text,gen);
        else hints={};
    })) hints={};
    if (hints.player!=player) hints={};
}
}

namespace coop {
static syncsteam::Link link;
static syncwire::Wire wire;
static bool enabled=true, ready=false;
static int sessionPlayer=-1;
static uint64_t nextHints=0;
static syncwire::Wire& Network() { return wire; }
static bool AutoActive() { return enabled && ready && (sessionPlayer==0 || wire.connected); }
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
