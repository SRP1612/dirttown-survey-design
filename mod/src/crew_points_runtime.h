// crew_points_runtime.h - shares S&D points between the players in a session who have S&D (crew_points.h).
// Runs whichever stakeout source is chosen, with or without S&D on the host. Frame thread only.
#pragma once
namespace crewpoints {
static syncsteam::Link link = syncsteam::Link::Mesh();
static crew::Wire wire;
static uint64_t nextHints = 0, published = 0, siteNow = 0, hostNow = 0;
static std::string triedLoad;                              // the file last opened for sharing: a broken one is reported once
static std::vector<Peer> known;                           // everything received, also what cannot be shown here
static std::set<uint64_t> announced;                       // Steam IDs

static uint64_t SiteDigest() {
    if (g_atSite.empty() || g_atSite == "site") return 0;
    uint64_t h = 14695981039346656037ull;
    for (char c : g_atSite) h = (h ^ (unsigned char)c) * 1099511628211ull;
    return h ? h : 1;
}
static bool RoleMatches() {
    const auto role = CurrentRole();
    return g_projectLoaded && role != Role::None && projectGuest == (role == Role::Guest) &&
           (!projectGuest || (!g_projectPath.empty() && g_projectPath == GuestPath()));
}
// The view is mine first, then the others by player number. Anything that would not fit is left out whole.
static void Merge(bool anySource) {
    merged = false;
    view = {};
    for (auto& p : peers) p.usable = false;
    if ((!g_independent && !anySource) || peers.empty() || !RoleMatches() || g_editor.project.nextId >= crew::kIdSpan ||
        g_editor.project.nextElementId >= crew::kIdSpan ||
        std::any_of(g_editor.project.features.begin(),g_editor.project.features.end(),
            [](const auto& f) { return f.area >= crew::kSlotSpan; })) return;
    view = g_editor.project;
    for (auto& p : peers) {
        p.usable = crew::Append(view,p.data);
        merged |= p.usable;
    }
    if (!merged) view = {};
}
static void Rebuild() {
    if (!g_independent) { Merge(); return; }
    const auto picked = independent::At(g_design,g_stake);
    Merge();
    g_design = ShownDesign();
    g_stake = independent::Index(g_design,picked);
    std::erase_if(g_map.multi,[](auto r) { return independent::Index(g_design,r) == kNoStake; });
    g_postGround.Clear();
}
static void Reset() {
    link.Reset();
    wire.Reset();
    nextHints = published = siteNow = hostNow = 0;
    triedLoad.clear();
    announced.clear();
    known.clear();
    if (peers.empty()) return;
    peers.clear();
    Rebuild();
}
// Sharing needs the project open, but not the view: a host who works in Game stakes still shares their S&D roads.
static void OpenForSharing() {
    const auto role = CurrentRole();
    if (projectGuest && !g_independent && role != Role::None &&
        (role != Role::Guest || (!GuestPath().empty() && GuestPath() != g_projectPath))) Unload();
    if (g_projectLoaded || g_dormantConflict || (role == Role::Save && (!g_saveSolo || g_atSave.empty()))) return;
    const auto path = role == Role::Guest ? GuestPath() : persave::File(SitesDir(),g_atSite,g_atSave,"_points.sdpoints");
    if (path.empty() || path == triedLoad) return;
    triedLoad = path;
    if (!MissingProject(path)) LoadProject();
}
static void Publish(int player) {
    crew::Shared mine{player,siteNow,ProjectSettings(),stake::g_padMaxEdge,{}};
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](double v) { unsigned char b[8]; memcpy(b,&v,8); for (auto c : b) { h ^= c; h *= 1099511628211ull; } };
    for (const auto& f : crew::Fields(mine.settings)) mix(*f.value);
    const bool share = RoleMatches() && !g_editor.project.features.empty();
    mix(mine.settings.autoTransition); mix(mine.trim); mix(player); mix(double(projectRevision)); mix(share);
    if (h == published) return;
    published = h;
    crew::Wire::Bytes bytes;
    if (share) {
        mine.project = g_editor.project;
        auto text = crew::Pack(std::move(mine));
        crew::Shared check;
        if (crew::Unpack(text,check)) bytes = std::make_shared<const std::string>(std::move(text));
        else Say("Your S&D points are too large to share with other players.");
    }
    wire.Publish(std::move(bytes));
}
static void Receive(int player) {
    const bool same = std::equal(wire.peers.begin(),wire.peers.end(),known.begin(),known.end(),
        [](const auto& w,const Peer& p) { return w.id == p.id && w.design == p.bytes && w.live == p.live; });
    if (same) return;
    std::vector<Peer> next;
    for (const auto& w : wire.peers) {
        const auto old = std::find_if(known.begin(),known.end(),[&](const Peer& p) { return p.id == w.id; });
        Peer p;
        if (old != known.end() && old->bytes == w.design) p = *old;
        else {
            p.id = w.id;
            p.bytes = w.design;
            if (!w.design || !crew::Unpack(*w.design,p.data)) p.data.player = -1;
        }
        p.live = w.live;
        next.push_back(std::move(p));
    }
    known = next;
    // Only the host's own account may speak as the host. A slot reused after somebody left goes to whoever is here.
    std::erase_if(next,[&](const Peer& p) {
        return p.data.player < 0 || p.data.player == player || p.data.site != siteNow || (p.data.player == 0) != (p.id == link.host);
    });
    std::stable_sort(next.begin(),next.end(),[](const Peer& a,const Peer& b) {
        return a.data.player != b.data.player ? a.data.player < b.data.player : a.live > b.live;
    });
    next.erase(std::unique(next.begin(),next.end(),[](const Peer& a,const Peer& b) { return a.data.player == b.data.player; }),next.end());
    const bool changed = !std::equal(next.begin(),next.end(),peers.begin(),peers.end(),
        [](const Peer& a,const Peer& b) { return a.id == b.id && a.bytes == b.bytes; });
    if (!changed) { for (size_t i=0;i<next.size();++i) peers[i].live = next[i].live; return; }
    peers = std::move(next);
    Rebuild();
    for (const auto& p : peers) if (announced.insert(p.id).second) {
        const auto name = Name(p.data.player);
        if (g_independent) Say("%s shared S&D points. You can select and track them.",name.c_str());
        else Say("%s shares S&D points. Choose S&D points as the source to see and track them.",name.c_str());
    }
}
static void Poll(uint64_t now) {
    const int player = Player();
    const auto site = SiteDigest();
    if (player < 0 || player >= crew::kPlayers || !site) {
        if (siteNow) Reset();
        return;
    }
    if (siteNow != site) { Reset(); siteNow = site; }
    if (now >= nextHints) {
        nextHints = now+500;
        syncsteam::RefreshHints(player);
    }
    // Refresh identity before queuing a design. A different host can use the same map.
    const auto host = syncsteam::HostHint();
    if (!host || syncsteam::hintPlayer != player) return;
    if (hostNow && hostNow != host) { Reset(); siteNow = site; }
    hostNow = host;
    OpenForSharing();
    Publish(player);
    // A short gap keeps the shared points. The messages resume where they stopped.
    if (link.Update(player,now)) {
        wire.Tick(link,now);
        Receive(player);
    }
}
}
