// crew_points_view.h - what S&D points mode shows: my project, plus the ones other players share in this session.
// Included by survey_design.cpp. Only my own project is ever edited, saved or shared from this PC.
#pragma once
#include "crew_points.h"
#include "crew_history.h"
namespace syncsteam { static uint64_t HostHint(); }
static bool SoloSession();

namespace crewpoints {
// Whose files the open project belongs to. A guest keeps their points on their own PC, never with the host's save.
enum class Role { None, Save, Guest };
static int Player() {
    int player = -1;
    return ml->version >= 5 && ml->Session && ml->Session(&player) ? player : -1;
}
static Role CurrentRole() {
    if (SoloSession()) return Role::Save;
    const int player = Player();
    return player == 0 ? Role::Save : player > 0 && player < crew::kPlayers ? Role::Guest : Role::None;
}
static bool projectGuest = false;                          // the open project is a guest's own file
static uint64_t projectRevision = 1;                       // every load, save and reset of g_editor.project
static crew::History shared;                               // my edits to other players' projects, dropped with my own history

struct Peer {
    uint64_t id = 0, connection = 0;
    crew::Wire::Bytes bytes;
    crew::Shared data;
    bool live = false, usable = false;
};
static std::vector<Peer> peers;
// A received snapshot is unique to one transfer, even if a new owner
// publishes the same bytes. Keep this identity through multi-frame bakes.
static crew::Wire::Bytes SourceFor(uint32_t element) {
    for (const auto& p : peers)
        if (p.live && p.usable && p.data.player == int(element/crew::kIdSpan)-1) return p.bytes;
    return {};
}
static bool SourceCurrent(const crew::Wire::Bytes& source) {
    return !source || std::any_of(peers.begin(),peers.end(),
        [&](const auto& p) { return p.live && p.bytes == source; });
}
static independent::Project view;
static bool merged = false;

static const Peer* PeerOf(int area) {
    const int owner = merged ? crew::Owner(area) : -1;
    if (owner < 0) return nullptr;
    for (const auto& p : peers) if (p.usable && p.data.player == owner) return &p;
    return nullptr;
}
static std::string Name(int player) { return player ? "Player " + std::to_string(player) : "The host"; }
}
static const independent::Project& ShownProject() { return crewpoints::merged ? crewpoints::view : g_editor.project; }
// The owner's default road width, so every PC builds the same surface.
static double ElementWidth(int area);
namespace crewpoints {
static void Merge(bool anySource = false);
// Reads shared elements while another source is shown, for the last check before a bake.
struct Scope {
    Scope() { Merge(true); }
    ~Scope() { Merge(); }
    Scope(const Scope&) = delete;
};
}
