// crew_points_runtime.h - shares S&D points between the players in a session who have S&D (crew_points.h).
// Runs whichever stakeout source is chosen, with or without S&D on the host. Frame thread only.
#pragma once
namespace crewpoints {
static syncsteam::Link link = syncsteam::Link::Mesh();
static crew::Wire wire;
static bool shareSeats = false;
static driver_seats::Roster drivers;
static void SetShareSeats(bool enabled) {
    shareSeats=enabled;
    drivers={};
    wire.ClearSeats();
}
static uint64_t nextHints = 0, published = 0, siteNow = 0, hostNow = 0;
static std::optional<syncsteam::GuestSession> guestSession;
static std::optional<std::pair<unsigned,uint64_t>> hostingSession;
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
// A player number is a display label. Do not carry a selection, preview or
// armed road across a handover, even when the new geometry is identical.
static void CancelPointGesture(int player, const independent::Project* replacement = nullptr);
static void Retire(int player) {
    CancelPointGesture(player);
    auto theirs = [player](uint32_t element) { return element / crew::kIdSpan == uint32_t(player+1); };
    if (g_independent) {
        if (theirs(TrackingElement())) g_stake = kNoStake;
        std::erase_if(g_map.multi,[&](auto ref) { return crew::Owner(ref.area) == player; });
        if (theirs(g_pass.element)) g_pass = {};
        if (g_follow && (theirs(g_trackingElement) || (g_trial && g_trial->chain &&
            std::any_of(g_trial->chain->parts.begin(),g_trial->chain->parts.end(),
                [&](const auto& part) { return theirs(part.element); })))) StopContour();
    }
    if (g_map.gameBake && !g_map.gameBake->nativeBake && theirs(g_map.gameBake->elementId)) {
        g_map.gameBake.reset();
        g_map.fitBake = false;
        g_confirmProjectBake = -1;
    }
}
// Consent applies to this open project and its edits, never to the next save
// or connection. Receiving someone else's design does not publish ours.
struct ProjectConsent {
    int player;
    std::string path;
    syncsteam::GuestSession session;
    uint64_t hosting;
    uint32_t route;
};
static std::optional<ProjectConsent> sharing;
// The project whose sharing ended without its owner's choice, such as on a
// rejoin. It only explains how to share again. It never restores consent.
static std::string shareAgain;
static bool shareReminder = false;
static bool ShareAgain(int player) {
    return !sharing && player >= 0 && !shareAgain.empty() && shareAgain == (player ? GuestPath() : g_projectPath);
}
static crew::Wire::Peer* EditPeer(const Peer& p) {
    if (p.usable) for (auto& w : wire.peers)
        if (w.id == p.id && w.Connection() == p.connection && w.design == p.bytes && w.Editable()) return &w;
    return nullptr;
}
static bool Editable(const Peer& p) { return EditPeer(p) != nullptr; }
static bool CanRequestEdit(int area) {
    const auto* p = PeerOf(area);
    return p && Editable(*p);
}
static bool ReadyToShare(int player) {
    return player >= 0 && player < crew::kPlayers && player == syncsteam::hintPlayer &&
           siteNow && siteNow == SiteDigest() && hostNow && hostNow == syncsteam::HostHint() &&
           link.host == hostNow && link.self && (!player || link.RouteHandle(hostNow)) &&
           !g_projectPath.empty() && RoleMatches();
}
// A displayed player number is a label only. Bind the click to the
// authenticated connection, including when the player has no shared design.
static bool Identified(const crew::Wire::Peer& w,int player) {
    const int slot=w.Player();
    if (!w.live || slot<0 || slot==player || (slot==0)!=(w.id==link.host)) return false;
    for (const auto& other:wire.peers)
        if (other.live && other.id!=w.id && other.Player()==slot) return false;
    for (const auto& p:known) if (p.live && p.bytes && (p.id==w.id)!=(p.data.player==slot)) return false;
    return true;
}
static mapview::MapInput::PointSharing SharingStatus() {
    mapview::MapInput::PointSharing s;
    const int player = Player();
    s.active = sharing.has_value();
    s.edits = wire.AllowsEdits();
    s.drivers = shareSeats;
    s.empty = g_editor.project.features.empty();
    s.ready = ReadyToShare(player);
    s.needsSave = !player && g_projectPath.empty();
    s.firstSave = !player && g_atSave.empty();
    s.again = ShareAgain(player);
    for (const auto& w : wire.peers) if (w.live) {
        ++s.connected;
        if (Identified(w,player)) s.editors.push_back({w.Player(),w.Connection(),w.Granted()});
    }
    std::sort(s.editors.begin(),s.editors.end(),[](const auto& a,const auto& b){return a.player<b.player;});
    for (const auto& p : peers) {
        const bool allowed=Editable(p);
        s.projects.emplace_back(p.data.player,allowed);
        if (allowed) {
            const int slot=independent::FirstFreeSlot(p.data.project);
            if (slot>=0 && slot<crew::kSlotSpan)
                s.newSlots.emplace((p.data.player+1)*crew::kSlotSpan+slot,p.data.player);
        }
    }
    return s;
}
static void StopSharing() {
    if (sharing) {
        shareAgain = sharing->path;
        shareReminder = true;
    }
    sharing.reset();
    wire.AllowEdits(false);
    published = 0;
    wire.Publish({}); // withdraw the last revision and cancel any unsent chunks
}
static void SetShareProject(bool enabled) {
    StopSharing();
    const int player = Player();
    if (enabled && g_independent && ReadyToShare(player))
        sharing = ProjectConsent{player,g_projectPath,{},syncsteam::hints.hostStart,link.RouteHandle(hostNow)};
    if (!enabled || sharing) {   // the owner has chosen, so there is nothing to remind them about
        shareAgain.clear();
        shareReminder = false;
    }
}
static void Disconnect() {
    StopSharing();
    drivers={};
    wire.Disconnect();
    known.clear();
    if (peers.empty()) return;
    for (const auto& p : peers) Retire(p.data.player);
    peers.clear();
    Rebuild();
}
static void Reset() {
    SetShareSeats(false);
    link.Reset();
    wire.Reset();
    nextHints = published = siteNow = hostNow = 0;
    guestSession.reset();
    hostingSession.reset();
    announced.clear();
    Disconnect();
}
static void Publish(int player) {
    if (!sharing) return;
    // Switching to Game stakes keeps the existing view-only share, never write access.
    if (!g_independent) wire.AllowEdits(false);
    if (sharing->player != player || sharing->session != syncsteam::GuestSession{} ||
        sharing->hosting != syncsteam::hints.hostStart || sharing->path != g_projectPath ||
        sharing->route != link.RouteHandle(hostNow) || !ReadyToShare(player)) {
        StopSharing();
        return;
    }
    crew::Shared mine{player,siteNow,ProjectSettings(),stake::g_padMaxEdge,{}};
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](double v) { unsigned char b[8]; memcpy(b,&v,8); for (auto c : b) { h ^= c; h *= 1099511628211ull; } };
    for (const auto& f : crew::Fields(mine.settings)) mix(*f.value);
    const bool share = !g_editor.project.features.empty();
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
        [](const auto& w,const Peer& p) { return w.id == p.id && w.Connection() == p.connection && w.design == p.bytes && w.live == p.live; });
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
        p.connection = w.Connection();
        next.push_back(std::move(p));
    }
    known = next;
    // Only the host's own account may speak as the host. Withhold a disputed slot.
    std::array<int,crew::kPlayers> claims{};
    std::erase_if(next,[&](const Peer& p) {
        if (!p.live || p.data.player < 0 || p.data.player == player || p.data.site != siteNow ||
            (p.data.player == 0) != (p.id == link.host)) return true;
        ++claims[p.data.player];
        return false;
    });
    std::erase_if(next,[&](const Peer& p) { return claims[p.data.player] != 1; });
    std::sort(next.begin(),next.end(),[](const Peer& a,const Peer& b) { return a.data.player < b.data.player; });
    const bool changed = !std::equal(next.begin(),next.end(),peers.begin(),peers.end(),
        [](const Peer& a,const Peer& b) { return a.id == b.id && a.connection == b.connection && a.bytes == b.bytes; });
    if (!changed) return;
    for (const auto& p : peers) {
        const auto current = std::find_if(next.begin(),next.end(),[&](const Peer& n) {
            return n.id == p.id && n.connection == p.connection && n.data.player == p.data.player;
        });
        if (current == next.end()) Retire(p.data.player);
        else if (current->bytes != p.bytes) CancelPointGesture(p.data.player,&current->data.project);
    }
    peers = std::move(next);
    Rebuild();
    for (const auto& p : peers) if (announced.insert(p.id).second) {
        const auto name = Name(p.data.player);
        if (g_independent) Say("%s shared S&D points. You can select and track them.",name.c_str());
        else Say("%s shares S&D points. Choose S&D points as the source to see and track them.",name.c_str());
    }
}
static driver_seats::Roster DriverReports(int player, uint64_t now) {
    driver_seats::Roster result;
    for (const auto& peer : wire.peers) {
        const auto* r=peer.Seat(now);
        if (!r || r->site!=siteNow || r->player==player || (r->player==0)!=(peer.id==link.host)) continue;
        // When the peer also shares geometry its player number must agree.
        if (std::any_of(known.begin(),known.end(),[&](const Peer& p) {
            return p.live && p.bytes && (p.id==peer.id ? p.data.player!=r->player || p.data.site!=siteNow
                                                       : p.data.player==r->player);
        })) continue;
        result.Add(*r);
    }
    return result;
}
static void ProcessPointEdits(int player, uint64_t now);
template<class Link> static void FlushEditSteps(Link& channel, uint64_t now);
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
    const auto hosting = std::pair{syncsteam::hints.generation,syncsteam::hints.hostStart};
    if ((guestSession && (!player || *guestSession != syncsteam::GuestSession{})) ||
        (hostingSession && (player || !host || *hostingSession != hosting))) {
        // A guest rejoin or a new lobby on the same save invalidates the
        // previous session's peers, consent and pending previews.
        g_map.gameBake.reset();
        g_map.fitBake = false;
        g_confirmProjectBake = -1;
        Reset();
        siteNow = site;
    }
    if (!host || syncsteam::hintPlayer != player) { link.Reset(); Disconnect(); return; }
    if (hostNow && hostNow != host) { Reset(); siteNow = site; }
    if (player) guestSession.emplace();
    else hostingSession = hosting;
    hostNow = host;
    if (projectGuest && !g_independent && (!player || g_projectPath != GuestPath())) Unload();
    // A missing transport cannot vouch for the last session's targets.
    if (link.Update(player,now)) {
        Publish(player);
        const driver_seats::Report local{site,player};
        wire.Tick(link,now,shareSeats ? &local : nullptr,[](int who) {
            const auto seat=vehicle_markers::ReadSeat(g_site,ml,who);
            return seat.simulator==-1 || seat.simulator==who ? seat.machine : driver_seats::Machine{};
        },player);
        Receive(player);
        for (const auto& w:wire.peers)
            if (w.Granted() && !Identified(w,player)) wire.Grant(w.Connection(),false);
        FlushEditSteps(link,now);
        ProcessPointEdits(player,now);
        drivers=shareSeats ? DriverReports(player,now) : driver_seats::Roster{};
        if (shareReminder && ShareAgain(player)) {
            shareReminder = false;
            Say("Project sharing turned off when you left or reconnected. Open Multiplayer to share again.");
        }
    } else Disconnect();
}
}
