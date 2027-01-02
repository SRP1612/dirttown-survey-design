#pragma once
// Leaving and rejoining a lobby, driven through the real frame poll, map events and project files. Steam is an
// in-memory queue and every player, project and machine here is made up. No game, network or live save.
#include <deque>

namespace rejoin {
// The transport's state is private. Name its members once here rather than widening the class for a test.
#define OPEN_LINK(Tag, member, Type) \
    struct Tag { using type = Type; friend void* Member(syncsteam::Link&, Tag); }; \
    template <auto M> struct Tag##Member { friend void* Member(syncsteam::Link& l, Tag) { return &(l.*M); } }; \
    template struct Tag##Member<&syncsteam::Link::member>;
OPEN_LINK(LinkApi, api, syncsteam::detail::Api)
OPEN_LINK(LinkSockets, sockets, void*)
OPEN_LINK(LinkMessages, messages, void*)
OPEN_LINK(LinkSlot, slot, int)
OPEN_LINK(LinkCheck, nextCheck, uint64_t)
#undef OPEN_LINK
template <class Tag> static typename Tag::type& Open(syncsteam::Link& l, Tag tag) {
    return *static_cast<typename Tag::type*>(Member(l,tag));
}
struct LinkRoutes { friend void SetRoutes(syncsteam::Link&, LinkRoutes, const std::map<uint32_t,uint64_t>&); };
template <auto M> struct LinkRoutesMember {
    friend void SetRoutes(syncsteam::Link& l, LinkRoutes, const std::map<uint32_t,uint64_t>& open) {
        (l.*M).clear();
        for (const auto& [handle,id] : open) (l.*M).push_back({id,handle});
    }
};
template struct LinkRoutesMember<&syncsteam::Link::routes>;

using Packets = std::deque<std::pair<uint64_t,std::string>>;
static std::map<uint64_t,Packets> inbox;            // receiving account -> sender and bytes
static std::map<uint32_t,uint64_t> lines;           // open connection handle -> account at the far end
static uint64_t account = 0;

// Another player's S&D, connected only to the copy under test.
struct Remote {
    uint64_t self = 0, now = 0;
    int slot = -1;
    uint32_t handle = 0;
    crew::Wire wire;
    bool online = false, seats = false;
    driver_seats::Machine machine;
    std::vector<uint64_t> peers;
    uint32_t RouteHandle(uint64_t) const { return handle; }
    bool Send(uint64_t to, const std::string& b) { inbox[to].push_back({self,b}); return true; }
    bool Receive(uint64_t& from, std::string& b) {
        auto& q = inbox[self];
        if (q.empty()) return false;
        from = q.front().first; b = std::move(q.front().second);
        q.pop_front();
        return true;
    }
    void Tick(uint64_t at) {
        now = at;
        peers = {account};
        const driver_seats::Report seat{crewpoints::SiteDigest(),slot,machine};
        wire.Tick(*this,at,seats ? &seat : nullptr,nullptr,slot);
    }
    void Join(int player, uint32_t connection) {    // always a new game process or a new join
        wire.Reset();
        inbox[self].clear();
        slot = player; handle = connection; online = true; seats = false; machine = {};
        lines[handle] = self;
    }
    void Leave() { lines.erase(handle); inbox[self].clear(); online = false; }
    void Share(const independent::Project& p) {
        crew::Shared s;
        s.player = slot; s.site = crewpoints::SiteDigest(); s.settings = ProjectSettings(); s.project = p;
        wire.Publish(std::make_shared<const std::string>(crew::Pack(s)));
    }
    const crew::Wire::Peer* Me() const { return wire.peers.empty() ? nullptr : &wire.peers.front(); }
    bool Received(crew::Shared& out) const { return Me() && Me()->live && Me()->design && crew::Unpack(*Me()->design,out); }
    bool Seat(driver_seats::Machine& out) const {
        const auto* r = Me() ? Me()->Seat(now) : nullptr;
        if (r) out = r->machine;
        return r != nullptr;
    }
};
using Identity = syncsteam::detail::Identity;
static Identity SteamId(uint64_t v) { Identity i{}; i.bytes[0] = 16; memcpy(i.bytes+8,&v,8); return i; }
static uint64_t Account(const Identity* i) { uint64_t v; memcpy(&v,i->bytes+8,8); return v; }

// Stand in for the half-second membership check, which needs the Steam module.
static void Connect(int player) {
    auto& link = crewpoints::link;
    static int service;
    static std::string body;
    static syncsteam::detail::Message message;
    auto& api = Open(link,LinkApi{});
    api.id = Account;
    api.info = [](void*, uint32_t handle, syncsteam::detail::ConnectionInfo* info) {
        const auto line = lines.find(handle);
        if (line == lines.end()) return false;
        info->remote = SteamId(line->second); info->state = 3; info->flags = 0;
        return true;
    };
    api.send = [](void*, const Identity* to, const void* data, uint32_t n, int, int) {
        inbox[Account(to)].push_back({account,std::string(static_cast<const char*>(data),n)});
        return 1;
    };
    api.receive = [](void*, int, syncsteam::detail::Message** out, int) {
        auto& q = inbox[account];
        if (q.empty()) return 0;
        body = std::move(q.front().second);
        message = {body.data(),int(body.size()),0,SteamId(q.front().first)};
        q.pop_front();
        *out = &message;
        return 1;
    };
    api.release = [](syncsteam::detail::Message*) {};
    Open(link,LinkSockets{}) = Open(link,LinkMessages{}) = &service;
    Open(link,LinkSlot{}) = player;
    Open(link,LinkCheck{}) = UINT64_MAX;
    syncsteam::hintPlayer = player;
    link.self = account;
    link.host = link.lobby = syncsteam::HostHint();
    crewpoints::nextHints = UINT64_MAX;             // the fixture feeds the log parser itself
    if (!crewpoints::siteNow) crewpoints::siteNow = crewpoints::SiteDigest();
}
static uint64_t now = 1000;
static void Step(int player, std::initializer_list<Remote*> others, int frames = 120) {
    for (int i = 0; i < frames; ++i) {
        now += 16;
        if (crewpoints::link.self != account || !account) Connect(player);
        SetRoutes(crewpoints::link,LinkRoutes{},lines);
        crewpoints::link.peers.clear();
        for (const auto& [handle,id] : lines) crewpoints::link.peers.push_back(id);
        crewpoints::Poll(now);
        for (auto* r : others) if (r->online) r->Tick(now);
    }
}
static mapview::MapEvent Menu(const char* name, bool on) {
    mapview::MapEvent e{mapview::MapEvent::DesignSync};
    e.name = name; e.area = on;
    if (!strcmp(name,"points_edit"))
        for (const auto& p : crewpoints::SharingStatus().editors) e.editConnections.push_back(p.connection);
    return e;
}
static std::string Grants() {                       // "2+ 3-" for P2 allowed and P3 view only
    std::string out;
    for (const auto& p : crewpoints::SharingStatus().editors)
        out += (out.empty() ? "" : " ") + std::to_string(p.player) + (p.granted ? "+" : "-");
    return out;
}
static bool Lists(int player) {
    const auto s = crewpoints::SharingStatus();
    return std::any_of(s.projects.begin(),s.projects.end(),[&](const auto& p) { return p.first == player; });
}
static bool Reminded() {
    const bool shown = !strcmp(g_hud.msg,l10n::UiNoticeCrewShareAgain.text[0]);
    g_hud.msg[0] = 0;
    return shown;
}
static void Clear() {
    crewpoints::Reset();
    crewpoints::shareAgain.clear();
    crewpoints::shareReminder = false;
    syncsteam::hints = {}; syncsteam::hintPlayer = -1;
    inbox.clear(); lines.clear(); account = 0;
}

struct Machine { void** table; double x, z; };
static void* At(double* p, uintptr_t m) {
    const auto& v = *reinterpret_cast<Machine*>(m);
    p[0] = v.x; p[1] = 0; p[2] = v.z;
    return p;
}
}

template <class Load>
static int TestCrewRejoin(Load& load, bool& online, int& player) {
    using namespace rejoin;
    using Choice = mapview::SourceChoice;
    const auto file = [](const char* slot, const char* suffix) { return persave::File(SitesDir(),"sample",slot,suffix); };
    const auto read = [](const std::string& path) {
        std::ifstream stream(W(path),std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream),{});
    };
    const auto road = [](double z) {
        independent::Project p;
        auto& f = p.Create(0,false);
        f.pts = {{0,z,10,0,p.nextId++},{60,z,11,0,p.nextId++}};
        return p;
    };
    const auto choose = [](Choice c) { g_sourceClick = c; ProjectKey(0); };
    const auto wrote = [](const char* save) {
        std::ofstream(W(g_logPath),std::ios::binary | std::ios::app) << "save: wrote x/saves/" << save << ".save at tick 10\n";
        g_followAt = 0;
        return FollowSave();
    };
    Clear();
    std::string error;
    online = true;

    {   // A host on a new site: first save, then the different case of a slot that already has S&D data.
        player = 0; account = 1;
        load("");
        syncsteam::hints.Line("net: hosting on Steam as 1");
        choose(Choice::Points);
        REQUIRE(g_independent && StoreProject(road(0),error));
        g_editor.project = road(0);
        Step(player,{},5);
        auto s = crewpoints::SharingStatus();
        REQUIRE(s.firstSave && s.needsSave && !s.ready && !s.again);
        MapEdit(Menu("points_share",true));
        REQUIRE(!crewpoints::sharing);
        REQUIRE(wrote("rejoin_first"));
        Step(player,{},5);
        s = crewpoints::SharingStatus();
        REQUIRE(!s.firstSave && !s.needsSave && s.ready && !s.active && g_projectPath == file("rejoin_first","_points.sdpoints"));
        Clear(); account = 1;
        PutFile(file("rejoin_taken","_points.sdpoints"),independent::Encode(road(900)),false);
        const auto taken = read(file("rejoin_taken","_points.sdpoints"));
        load("");
        syncsteam::hints.Line("net: hosting on Steam as 1");
        choose(Choice::Points);
        REQUIRE(g_independent && StoreProject(road(0),error));
        REQUIRE(wrote("rejoin_taken"));
        Step(player,{},5);
        s = crewpoints::SharingStatus();
        REQUIRE(!s.firstSave && s.needsSave && !s.ready && read(file("rejoin_taken","_points.sdpoints")) == taken);
        MapEdit(Menu("points_share",true));
        REQUIRE(!crewpoints::sharing);
        Clear();
        puts("PASS first save unlocks sharing, an occupied slot stays an unlinked draft");
    }

    const auto hostFile = file("rejoin_host","_points.sdpoints");
    const auto hostBytes = independent::Encode(road(0));
    PutFile(hostFile,hostBytes,false);
    PutFile(file("rejoin_host",project_draft::SourceSuffix),"points\n",false);
    {   // The host's side of the report: a guest leaves, returns in another slot and has not shared again yet.
        player = 0; account = 1;
        load("rejoin_host");
        syncsteam::hints.Line("net: hosting on Steam as 1");
        REQUIRE(g_independent && g_projectPath == hostFile);
        Remote a{5}, b{6}, c{7};
        a.Join(2,52); b.Join(3,63);
        Step(player,{&a,&b});
        auto s = crewpoints::SharingStatus();
        crew::Shared got;
        REQUIRE(s.connected == 2 && s.projects.empty() && !s.active && Grants() == "2- 3-" && !a.Received(got));
        MapEdit(Menu("points_edit",true));
        REQUIRE(Grants() == "2- 3-");                // no grants before sharing
        MapEdit(Menu("points_share",true));
        a.Share(road(200));
        Step(player,{&a,&b});
        REQUIRE(a.Received(got) && independent::Encode(got.project) == hostBytes && b.Received(got));
        REQUIRE(g_design.f.size() == 2 && Lists(2) && !Lists(3) && Grants() == "2- 3-");

        // Allow all acts on the players the menu listed, not on whoever is connected when the click arrives.
        auto all = Menu("points_edit",true);
        b.Leave();
        Step(player,{&a},5);
        b.Join(3,64); c.Join(4,74);
        Step(player,{&a,&b,&c});
        REQUIRE(Grants() == "2- 3- 4-");
        MapEdit(all);
        Step(player,{&a,&b,&c});
        REQUIRE(Grants() == "2+ 3- 4-" && a.Me()->Editable() && !b.Me()->Editable() && !c.Me()->Editable());
        MapEdit(Menu("points_edit",true));
        Step(player,{&a,&b,&c});
        REQUIRE(Grants() == "2+ 3+ 4+" && b.Me()->Editable() && c.Me()->Editable());
        auto one = Menu("points_edit",false);
        one.editConnections = {one.editConnections[1]};
        MapEdit(one);
        Step(player,{&a,&b,&c});
        REQUIRE(Grants() == "2+ 3- 4+" && !b.Me()->Editable() && a.Me()->Editable() && c.Me()->Editable());
        auto none = Menu("points_edit",false);
        c.Leave();
        Step(player,{&a,&b},5);
        c.Join(4,75);
        Step(player,{&a,&b,&c});
        REQUIRE(Grants() == "2+ 3- 4-");             // a returning player starts view only, others keep theirs
        MapEdit(none);
        Step(player,{&a,&b,&c});
        REQUIRE(Grants() == "2- 3- 4-" && !a.Me()->Editable() && a.Received(got) && !crewpoints::SharingStatus().edits);
        b.Leave(); c.Leave();
        puts("PASS allow all and revoke all act on the listed players only, new and returning players start view only");

        MapEdit(Menu("points_edit",true));
        a.Leave();
        Step(player,{&a},5);
        REQUIRE(g_design.f.size() == 1 && !crewpoints::SharingStatus().connected);
        a.Join(5,55);
        Step(player,{&a});
        s = crewpoints::SharingStatus();
        REQUIRE(g_design.f.size() == 1 && s.connected == 1 && s.projects.empty() && Grants() == "5-");
        REQUIRE(s.active && !s.again && a.Received(got));     // the host never left, so its own share continues
        a.Share(road(200));
        Step(player,{&a});
        REQUIRE(g_design.f.size() == 2 && g_design.f[1].Code() == "P5:R01" && Lists(5) && Grants() == "5-");

        // A new lobby on the same save needs the host's consent again, and says so once.
        g_hud.msg[0] = 0;
        syncsteam::hints.Line("net: hosting on Steam as 1");
        Step(player,{&a});
        s = crewpoints::SharingStatus();
        // The other player's share is announced again after the reminder. The menu keeps its own note either way.
        REQUIRE(!s.active && s.again && !a.Received(got) && strstr(g_hud.msg,"shared S&D points"));
        a.wire.Publish({});
        syncsteam::hints.Line("net: hosting on Steam as 1");
        MapEdit(Menu("points_share",true));          // a click that arrives after the change is not consent
        Step(player,{&a},1);
        REQUIRE(!crewpoints::sharing && !a.Received(got));
        Step(player,{&a});
        REQUIRE(Reminded() && crewpoints::SharingStatus().again);
        Step(player,{&a});
        REQUIRE(!Reminded());                        // once per change
        MapEdit(Menu("points_share",true));
        Step(player,{&a});
        REQUIRE(a.Received(got) && !crewpoints::SharingStatus().again);
        MapEdit(Menu("points_share",false));
        Step(player,{&a});
        REQUIRE(!a.Received(got) && !crewpoints::SharingStatus().again && !Reminded());
        REQUIRE(read(hostFile) == hostBytes);
        Clear();
        puts("PASS host sees a rejoined guest as connected without a project until that guest shares again");
    }

    {   // The guest's side. Same lobby, another slot: the project returns, consent does not.
        constexpr uint64_t hostId = 76561190000000001ull;
        Remote host{hostId};
        const auto join = [&](int slot, int lobby, uint32_t handle) {
            player = slot;
            load("");
            FixtureJoin(slot,lobby,hostId);
            host.Join(0,handle);
            g_hud.msg[0] = 0;
        };
        const auto leave = [&] {
            host.Leave();
            syncsteam::hints.Line("net: left the session, 0.00 s to send what was queued");
            player = -1;
            crewpoints::Poll(now += 16);
        };
        account = 4242;
        join(2,601,11);
        choose(Choice::Points);
        REQUIRE(g_independent && crewpoints::projectGuest && StoreProject(road(300),error));
        g_editor.project = road(300);
        ++crewpoints::projectRevision;
        const auto guestFile = g_projectPath, guestBytes = read(guestFile);
        crew::Shared got;
        Step(player,{&host});
        REQUIRE(host.Me() && host.Me()->live && !host.Received(got) && !crewpoints::SharingStatus().again);
        MapEdit(Menu("points_share",true));
        MapEdit(Menu("drivers",true));
        Step(player,{&host});
        REQUIRE(host.Received(got) && got.player == 2 && independent::Encode(got.project) == guestBytes);

        leave();
        join(5,601,12);
        Step(player,{&host});
        auto s = crewpoints::SharingStatus();
        REQUIRE(!g_independent && !s.active && s.again && !s.drivers && Reminded() && !host.Received(got));
        choose(Choice::Points);
        REQUIRE(g_independent && g_projectPath == guestFile && independent::Encode(g_editor.project) == guestBytes);
        Step(player,{&host});
        s = crewpoints::SharingStatus();
        REQUIRE(s.ready && !s.active && s.again && !Reminded() && !host.Received(got));
        MapEdit(Menu("points_share",true));
        Step(player,{&host});
        REQUIRE(host.Received(got) && got.player == 5 && independent::Encode(got.project) == guestBytes);
        REQUIRE(!crewpoints::SharingStatus().again);

        // A short drop that keeps the site loaded and changes the slot again.
        player = 3;
        syncsteam::hints.Line("net: back with the host as player 3 after 1.2 s");
        syncsteam::hintPlayer = 3;
        host.Leave(); host.Join(0,13);
        Step(player,{&host});
        s = crewpoints::SharingStatus();
        REQUIRE(g_independent && g_projectPath == guestFile && !s.active && s.again && s.ready && Reminded() && !host.Received(got));
        MapEdit(Menu("points_share",true));
        Step(player,{&host});
        REQUIRE(host.Received(got) && got.player == 3);

        // Another lobby has its own project. Nothing suggests sharing the earlier one there.
        leave();
        join(2,602,14);
        choose(Choice::Points);
        Step(player,{&host});
        s = crewpoints::SharingStatus();
        REQUIRE(g_projectPath != guestFile && g_editor.project.features.empty() && !s.active && !s.again && !Reminded());
        REQUIRE(!host.Received(got));
        // Back in the first lobby the reminder is still true. Turning sharing off by hand ends it.
        leave();
        join(4,601,15);
        choose(Choice::Points);
        Step(player,{&host});
        REQUIRE(g_projectPath == guestFile && crewpoints::SharingStatus().again && Reminded());
        MapEdit(Menu("points_share",true));
        MapEdit(Menu("points_share",false));
        leave();
        join(2,601,16);
        choose(Choice::Points);
        Step(player,{&host});
        REQUIRE(!crewpoints::SharingStatus().again && !Reminded() && !host.Received(got));
        REQUIRE(read(guestFile) == guestBytes && read(hostFile) == hostBytes);
        // Steam friend joins have a host but no lobby line. Each join must
        // stay separate even when the same player returns in the same slot.
        const auto overlay = [&](size_t offset, uint32_t handle) {
            leave();
            player = 1;
            load("");
            syncsteam::hintPlayer = player;
            syncsteam::hints.offset = offset;
            syncsteam::hints.Line("steam: a friend asked to join " + std::to_string(hostId));
            syncsteam::hints.Line("net: joined " + std::to_string(hostId) + " as player 1 in 0.1 s", "run.overlay.log");
            host.Join(0,handle);
            g_mapOpen = offset == 200;
            choose(Choice::Points);
            g_mapOpen = false;
            Step(player,{&host});
        };
        overlay(100,17);
        auto original = road(420);
        original.features[0].pts.push_back({90,430,11,0,original.nextId++});
        original.features[0].crown = 2;
        bank::SetLegWidth(original.widths,0,1,2,bank::SeenSides(3,5));
        REQUIRE(g_independent && StoreProject(original,error));
        g_editor.project = original;
        const auto earlier = g_projectPath, bytes = read(earlier);
        overlay(200,18);
        REQUIRE(g_independent && g_projectPath != earlier && g_editor.project.features.empty());
        REQUIRE(g_map.importOpen && g_map.importRecovery && g_map.importAll);
        using E = mapview::MapEvent;
        E scan{E::ImportScan}; scan.area = 2;
        MapEdit(scan);
        const auto found = std::find(g_impPaths.begin(),g_impPaths.end(),earlier);
        REQUIRE(found != g_impPaths.end());
        E add{E::Import}; add.stake = size_t(found-g_impPaths.begin());
        MapEdit(add);
        REQUIRE(g_impArm && g_impList[add.stake].previewOther == 3 && g_editor.project.features.empty());
        MapEdit(Menu("points_share",true));
        REQUIRE(crewpoints::sharing);
        MapEdit(add);
        REQUIRE(!g_impArm && g_editor.project.features.empty());
        MapEdit(Menu("points_share",false));
        MapEdit(scan);
        MapEdit(add);
        REQUIRE(g_impArm);
        MapEdit(add);
        Step(player,{&host});
        REQUIRE(!host.Received(got) && !crewpoints::sharing && g_editor.project.features.size()==1);
        const auto recovered = g_editor.project.features.front();
        REQUIRE(recovered.pts.size()==3 && recovered.crown==2);
        REQUIRE(bank::LegSides(g_editor.project.widths,recovered.area,recovered.pts[0].id,recovered.pts[1].id,6)==bank::SeenSides(3,5));
        REQUIRE(read(earlier)==bytes && read(g_projectPath)==independent::Encode(g_editor.project));
        MapEdit(E{E::Undo});
        REQUIRE(g_editor.project.features.empty() && read(earlier)==bytes);
        MapEdit(scan);
        REQUIRE(std::find(g_impPaths.begin(),g_impPaths.end(),g_projectPath)==g_impPaths.end());
        MapEdit(add);
        REQUIRE(g_impArm);
        overlay(300,19);
        MapEdit(add); MapEdit(add);
        REQUIRE(!g_impArm && g_editor.project.features.empty() && read(earlier)==bytes);
        puts("PASS Steam overlay guest recovery is explicit, private, undoable and scoped to one join");
        Clear();
        puts("PASS same lobby and a new slot restore the guest project, sharing waits for fresh consent and explains itself");
    }

    {   // Driver labels from the seat reader to the map symbol, with two parked dozers and a guest in another slot.
        player = 0; account = 1;
        load("rejoin_host");
        syncsteam::hints.Line("net: hosting on Steam as 1");
        const auto& b = dtg::kStaging;
        const auto oldBuild = std::exchange(dtg::g_b,&b);
        void *vehicle[33]{}, *walker[33]{};
        vehicle[31] = walker[31] = reinterpret_cast<void*>(&At);
        Machine first{vehicle,10,0}, second{vehicle,40,0}, people[8];
        for (auto& p : people) p = {walker,0,0};
        uintptr_t list[10]{uintptr_t(&first)};
        for (int i = 0; i < 8; ++i) list[i+1] = uintptr_t(&people[i]);
        list[9] = uintptr_t(&second);
        std::vector<unsigned char> bytes(std::max({b.mach,b.seat,b.player,b.walkers,dtg::g_gridOff+dtg::g_gridShift})+0x200);
        const auto put = [&](uint32_t off, auto v) { memcpy(bytes.data()+off,&v,sizeof v); };
        put(b.mach,uintptr_t(list)); put(b.mach+8,uint64_t(10));
        put(b.walkers,int64_t(1)); put(b.player,0); put(b.seat,1); put(b.seat+4,2);
        const auto oldSite = std::exchange(g_site,uintptr_t(bytes.data()));
        MLApi local = *ml;
        const auto oldApi = std::exchange(ml,&local);
        static const Machine* secondDozer;
        static int simulator;
        secondDozer = &second; simulator = -1;
        local.version = 5;
        local.Controlled = [](uintptr_t s) { return dtg::MachineAt(s,*reinterpret_cast<int*>(s+dtg::kStaging.seat)); };
        local.MachineName = [](uintptr_t m, char* out, int n) {
            return snprintf(out,size_t(n),"%s",reinterpret_cast<const Machine*>(m) == secondDozer ? "dozer_2" : "dozer");
        };
        local.Simulator = [](uintptr_t, uintptr_t) { return simulator; };
        const auto one = driver_seats::Identify(0,"dozer"), two = driver_seats::Identify(9,"dozer_2");
        Remote guest{5};
        vehicle_markers::MapFleet fleet;
        const auto label = [&](const Machine& m) {  // what the map would print beside this machine, -2 if not drawn
            const auto* f = fleet.Read(g_site,ml,{0,0},now,crewpoints::drivers);
            if (f) for (const auto& v : f->others) if (v.x == m.x) return v.driver;
            return -2;
        };
        const auto sit = [&](int index) { put(b.seat,index); };
        driver_seats::Machine seen;
        guest.Join(2,52);
        guest.machine = two;
        // Neither side alone is enough.
        guest.seats = true;
        Step(player,{&guest});
        REQUIRE(label(second) == -1 && !guest.Seat(seen));
        guest.seats = false;
        MapEdit(Menu("drivers",true));
        Step(player,{&guest});
        REQUIRE(crewpoints::shareSeats && label(second) == -1 && !guest.Seat(seen));
        guest.seats = true;
        Step(player,{&guest});
        REQUIRE(label(second) == 2 && label(first) == -1 && guest.Seat(seen) && !seen.Valid());   // the host is on foot
        sit(0);
        Step(player,{&guest});
        REQUIRE(label(second) == 2 && guest.Seat(seen) && seen == one);
        // Swap seats, passing through a moment where both claim one machine.
        sit(9);
        Step(player,{&guest});
        REQUIRE(label(first) == -1 && guest.Seat(seen) && seen == two);
        guest.machine = one;
        Step(player,{&guest});
        REQUIRE(label(first) == 2 && guest.Seat(seen) && seen == two);
        guest.machine = {};
        Step(player,{&guest});
        REQUIRE(label(first) == -1);
        guest.machine = one;
        sit(1);
        Step(player,{&guest});
        REQUIRE(label(first) == 2 && label(second) == -1 && guest.Seat(seen) && !seen.Valid());
        simulator = 1;                              // the loader reports another player's PC running it
        now += 200;
        REQUIRE(label(first) == -1);
        simulator = -1;
        // A dropped guest loses the label at once. The new join starts opted out, whatever its slot.
        guest.Leave();
        Step(player,{&guest},2);
        now += 200;
        REQUIRE(label(first) == -1);
        guest.Join(4,54);
        guest.machine = one;
        Step(player,{&guest});
        REQUIRE(crewpoints::shareSeats && label(first) == -1 && !guest.Seat(seen));
        guest.seats = true;
        Step(player,{&guest});
        REQUIRE(label(first) == 4);
        MapEdit(Menu("drivers",false));
        REQUIRE(crewpoints::drivers == driver_seats::Roster{});
        now += 200;
        REQUIRE(label(first) == -1);
        Step(player,{&guest});
        REQUIRE(!guest.Seat(seen) && !crewpoints::sharing);
        ml = oldApi; g_site = oldSite; dtg::g_b = oldBuild;
        Clear();
        puts("PASS driver labels need both players, follow seats, swaps and feet, and end with the connection");
    }
    online = false; player = 0;
    return 0;
}
