#pragma once

// Feed the same log parser as the real guest, after a site reset clears its hints.
static void FixtureJoin(int player, int lobby=77, uint64_t host=76561190000000001ull) {
    syncsteam::hintPlayer=player;
    syncsteam::hints.Line("net: lobby " + std::to_string(lobby) + " names host " + std::to_string(host));
    syncsteam::hints.Line("net: joined " + std::to_string(host) + " as player " + std::to_string(player) + " in 0.1 s");
}
// Included by the integration fixture, which owns the temporary output root,
// session callback and log reader. The snapshot uses the game's live stake layout.
template <class Load>
static int TestCrewSaveIsolation(const std::string& root, Load& load, bool& online, int& player) {
    const auto file = [](const char* slot, const char* suffix) {
        return persave::File(SitesDir(), "sample", slot, suffix);
    };
    const auto read = [](const std::string& path) {
        std::ifstream stream(W(path), std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    const auto projectBytes = [](float height) {
        independent::Project project;
        auto& road = project.Create(0, false);
        road.pts = {{0, 0, height, 0, project.nextId++}, {12, 0, height, 0, project.nextId++}};
        return independent::Encode(project);
    };
    static constexpr const char* kLocal = "crew_local";
    static constexpr const char* kOccupied = "crew_occupied";
    static constexpr const char* kNew = "crew_new";
    static constexpr const char* kProject = "_points.sdpoints";
    static constexpr const char* kSource = project_draft::SourceSuffix;
    static constexpr const char* kOwners = "_owners.txt";
    const auto local = projectBytes(11);
    const auto occupied = projectBytes(22);
    const auto draft = projectBytes(33);
    REQUIRE(!local.empty() && !occupied.empty() && !draft.empty());
    online = false;
    player = 0;
    // Create the pending draft through the editor's real writer. Leave without
    // a game save so the draft remains recoverable from its original log.
    load("");
    g_sourceClick = mapview::SourceChoice::Points;
    ProjectKey(0);
    REQUIRE(g_independent && !g_sourceDraft.empty());
    independent::Project draftProject;
    std::string error;
    REQUIRE(independent::Decode(draft, &draftProject, &error) && StoreProject(draftProject, error));
    const auto draftPath = U8(g_projectDraft.c_str());
    const auto draftSource = U8(g_sourceDraft.c_str());
    REQUIRE(!draftPath.empty() && read(draftPath) == draft && read(draftSource) == "points\n");

    PutFile(file(kLocal, kProject), local, false);
    PutFile(file(kLocal, kSource), "points\n", false);
    PutFile(file(kOccupied, kProject), occupied, false);
    PutFile(file(kOccupied, kSource), "configured\n", false);
    PutFile(file(kLocal, "_curve_bank.txt"), "4294967298 2\n", false);
    PutFile(file(kOccupied, "_curve_bank.txt"), "4294967298 3\n", false);
    owners::Table ownerTable;
    ownerTable.on = true;
    ownerTable.mask[0] = 1u << 4;
    const auto localOwners = owners::Serialise(ownerTable);
    ownerTable.mask[0] = 1u << 6;
    const auto occupiedOwners = owners::Serialise(ownerTable);
    PutFile(file(kLocal, kOwners), localOwners, false);
    PutFile(file(kOccupied, kOwners), occupiedOwners, false);
    const auto preserved = [&] {
        return read(draftPath) == draft && read(draftSource) == "points\n" &&
            read(file(kLocal, kProject)) == local && read(file(kLocal, kSource)) == "points\n" &&
            read(file(kOccupied, kProject)) == occupied && read(file(kOccupied, kSource)) == "configured\n" &&
            read(file(kLocal, "_curve_bank.txt")) == "4294967298 2\n" &&
            read(file(kOccupied, "_curve_bank.txt")) == "4294967298 3\n" &&
            read(file(kLocal, kOwners)) == localOwners && read(file(kOccupied, kOwners)) == occupiedOwners &&
            !Exists(file(kNew, kProject)) && !Exists(file(kNew, kSource)) &&
            !Exists(file(kNew, "_curve_bank.txt")) && !Exists(file(kNew, kOwners));
    };
    load(kLocal);
    REQUIRE(g_saveSolo && g_independent && independent::Encode(g_editor.project) == local && preserved());

    // Each peer has its own game stick array. The guest accepts changes to
    // road inputs via the production attachment reader and Frame::Live.
    stake::Stick road[] = {{0,0,10,10,0,1}, {12,0,10,10,0,2}, {12,10,11,11,0,3}};
    Area areas[kGameAreas]{};
    for (auto& area : areas) area = {1,1,0,0,0};
    const auto end = uintptr_t(std::end(road));
    areas[0] = {1,4,uintptr_t(road),end,end};
    std::vector<stake::Stick> groups[8];
    groups[0].assign(std::begin(road), std::end(road));
    const auto layout = design_sync::Identify(groups, 0xff);
    REQUIRE(layout.signature);
    const auto useGameStakes = [&] {
        g_live = g_fromSticks = true;
        g_areas = uintptr_t(areas);
        g_pruneAt = 0;
    };
    const auto frame = [&](auto action) {
        coop::Frame scope;
        if (!LiveSticks(&g_design, &g_liveSig, &scope)) return false;
        RefreshGeometry();
        scope.Ready();
        return action();
    };
    const auto observe = [] { return true; };
    const auto append = [](const char* line) {
        std::ofstream(W(g_logPath), std::ios::binary | std::ios::app) << line;
        g_followAt = 0;
    };
    const auto attachment = root + "\\crew-save-isolation.sdsync";
    const auto acceptRevision = [&](unsigned revision, double hostBank) {
        const double localBank = g_bankE.at((1ull << 32) | 2);
        design_sync::Snapshot host;
        host.code = "12345678";
        host.site = design_sync::Digest(g_atSite);
        host.layout = layout.signature;
        host.revision = revision;
        host.geometry = 1;
        host.view.banks[(1ull << 32) | 2] = hostBank;
        const auto bytes = design_sync::Encode(host);
        PutFile(attachment, bytes, false);
        coop::Start("open", attachment);
        REQUIRE(frame(observe) && coop::io.Flush(5000));
        REQUIRE(frame([&] {
            if (!coop::viewing || coop::state.revision != revision || !Guest()) return false;
            if (g_bankE.at((1ull << 32) | 2) != hostBank) return false;
            // Try named player actions during the overlay. The refusal must
            // happen before in-memory mutation or writing local sidecars.
            if (ApplyTypedHeight(0, 2, 2, 16) || !g_undo.Empty()) return false;
            g_sourceClick = mapview::SourceChoice::Points;
            ProjectKey(0);
            ApplySetting("curve radius", "9");
            return !g_independent && g_curveR == host.view.radius && road[1].mark == 10;
        }));
        REQUIRE(!coop::viewing && g_bankE.at((1ull << 32) | 2) == localBank);
        REQUIRE(read(attachment) == bytes && preserved());
        return 0;
    };
    online = true;
    player = 4;
    ProjectKey(0); // A solo project was already attached before the role changed.
    REQUIRE(g_saveSolo && !g_independent && Guest());
    useGameStakes();
    REQUIRE(acceptRevision(1, 24) == 0);
    append("save: wrote x/saves/crew_local.save at tick 10\n");
    REQUIRE(FollowSave() && g_atSave == kLocal && preserved());
    append("save: wrote x/saves/crew_occupied.save at tick 11\n");
    REQUIRE(!FollowSave() && g_atSave == kLocal && preserved());

    // Drop the view during reconnect and reattach in a new guest slot.
    player = -1;
    REQUIRE(frame(observe) && !coop::Active() && Guest());
    player = 6;
    load(kLocal);
    REQUIRE(!g_saveSolo && !g_independent && Guest());
    useGameStakes();
    REQUIRE(acceptRevision(2, 35) == 0);
    append("save: wrote x/saves/crew_occupied.save at tick 20\n");
    REQUIRE(FollowSave() && g_atSave == kOccupied && !g_saveSolo);
    REQUIRE(frame(observe) && !coop::Active() && preserved());
    // Simulate a local owner panel still pointing at the old slot during
    // a role change. The cached write path must be skipped too.
    const auto cachedFile = mpown::g_file;
    mpown::g_file = file(kOccupied, kOwners);
    append("save: wrote x/saves/crew_new.save at tick 30\n");
    REQUIRE(FollowSave() && g_atSave == kNew && !g_saveSolo);
    REQUIRE(mpown::g_file == file(kOccupied, kOwners));
    mpown::g_file = cachedFile;
    REQUIRE(g_saveQ.Flush(5000) && g_saveQ.TakeFailures().empty() && preserved());

    // A host still carries its own rules when saving to another slot.
    player = 0;
    PutFile(file("crew_host", kOwners), localOwners, false);
    load("crew_host");
    REQUIRE(!Guest() && g_saveSolo && g_attachedOnline);
    append("save: wrote x/saves/crew_host_copy.save at tick 40\n");
    REQUIRE(FollowSave() && g_atSave == "crew_host_copy");
    REQUIRE(read(file("crew_host", kOwners)) == localOwners &&
            read(file("crew_host_copy", kOwners)) == localOwners);

    // Copy live stakes to the player's own project without entering the guest request path.
    // The host and guest see the same three marks but must never share the destination.
    const auto copyRoad = [&](bool guest) {
        useGameStakes();
        REQUIRE(frame(observe) && g_design.Stakes() == 3);
        g_mapOpen = g_map.edit = true;
        mapview::MapEvent copy{mapview::MapEvent::CopyStakesToProject};
        copy.refs = {{0,0}};
        if (guest) { copy.area = -2; copy.refs = {{0,1},{0,3}}; }
        const auto dest = guest ? crewpoints::GuestPath() : file("crew_host_copy", kProject);
        REQUIRE(!dest.empty() && !Exists(dest));
        crewpoints::sharing.emplace();
        MapEdit(copy);
        REQUIRE(!Exists(dest) && !g_projectLoaded);
        crewpoints::sharing.reset();
        g_map.edit = false;
        MapEdit(copy);
        REQUIRE(!Exists(dest));
        g_map.edit = true;
        if (guest) {
            auto bad = copy;
            bad.refs.back().id = 999;
            MapEdit(bad);
            REQUIRE(!Exists(dest) && g_editor.undo.empty());
            bad = copy; bad.area = 0;
            MapEdit(bad);
            REQUIRE(!Exists(dest) && g_editor.undo.empty());
        }
        MapEdit(copy);
        REQUIRE(crewpoints::RoleMatches() && g_projectPath == dest && g_editor.undo.size() == 1);
        REQUIRE(g_editor.project.features.size() == 1 && !g_editor.project.features.front().pad);
        REQUIRE(g_editor.project.features.front().pts.size() == (guest ? 2 : 3));
        REQUIRE(!guest_edit::run && !guest_edit::planning && !crewpoints::sharing && g_undo.Empty());
        REQUIRE(g_design.Stakes() == 3 && !memcmp(road,groups[0].data(),sizeof road) && preserved());
        const auto bytes = independent::Encode(g_editor.project);
        REQUIRE(!bytes.empty() && read(dest) == bytes);
        g_sourceClick = mapview::SourceChoice::Points;
        ProjectKey(0);
        REQUIRE(g_independent && g_design.Stakes() == (guest ? 2 : 3));
        g_map.edit = true;
        MapEdit(mapview::MapEvent{mapview::MapEvent::Undo});
        REQUIRE(g_editor.project.features.empty() && g_editor.undo.empty());
        MapEdit(mapview::MapEvent{mapview::MapEvent::Redo});
        REQUIRE(read(dest) == bytes && preserved());
        return 0;
    };
    REQUIRE(copyRoad(false) == 0);
    const auto hostCopy = read(file("crew_host_copy", kProject));
    player = 2;
    load("");
    FixtureJoin(player,503);
    REQUIRE(copyRoad(true) == 0);
    const auto guestCopy = g_projectPath;
    load("");
    FixtureJoin(player,503);
    REQUIRE(LoadProject() && g_projectPath == guestCopy && g_editor.project.features.size() == 1);
    REQUIRE(g_editor.project.features.front().pts.size() == 2 && read(file("crew_host_copy", kProject)) == hostCopy);
    puts("PASS private game stake copy, host and guest files, rejected stale selection, Undo, Redo and reload");

    // Confirm the original project still opens and the occupied slot still
    // presents its own source preference and project after leaving the crew.
    online = false;
    player = 0;
    load(kLocal);
    REQUIRE(g_saveSolo && g_independent && independent::Encode(g_editor.project) == local);
    load(kOccupied);
    REQUIRE(g_saveSolo && !g_independent && !g_areas);
    REQUIRE(LoadProject() && independent::Encode(g_editor.project) == occupied && preserved());

    // A solo copy appends to an existing file. A later external edit must win over a stale copy.
    const auto soloPath = file("solo_copy", kProject);
    PutFile(soloPath, local, false);
    load("solo_copy");
    useGameStakes();
    REQUIRE(frame(observe));
    g_mapOpen = g_map.edit = true;
    mapview::MapEvent soloCopy{mapview::MapEvent::CopyStakesToProject};
    soloCopy.refs = {{0,0}};
    MapEdit(soloCopy);
    REQUIRE(g_editor.project.features.size() == 2 && g_editor.undo.size() == 1);
    const auto priorCopy = independent::Encode(g_editor.project);
    REQUIRE(read(soloPath) == priorCopy);
    PutFile(soloPath, occupied, false);
    MapEdit(soloCopy);
    REQUIRE(read(soloPath) == occupied && independent::Encode(g_editor.project) == priorCopy && g_editor.undo.size() == 1);
    puts("PASS game stakes append to a solo project, external file changes prevent a stale commit");

    // Same host, same map, same account. Only the world differs.
    online = true;
    const auto joinWorld = [&](int lobby, int number) {
        player = number;
        load("");
        FixtureJoin(number,lobby);
        REQUIRE(!g_independent && !g_projectLoaded);
        g_sourceClick = mapview::SourceChoice::Points;
        ProjectKey(0);
        REQUIRE(g_independent && crewpoints::projectGuest && crewpoints::RoleMatches());
        return 0;
    };
    REQUIRE(joinWorld(501, 2) == 0 && g_editor.project.features.empty());
    const auto firstWorld = g_projectPath;
    independent::Project guestProject;
    REQUIRE(independent::Decode(local, &guestProject, &error) && StoreProject(guestProject, error));
    REQUIRE(read(firstWorld) == local);
    // The file every earlier build shared between all of this host's worlds.
    const auto name = firstWorld.find_last_of('\\') + 1;
    const auto legacy = firstWorld.substr(0, name + 16) + "_points.sdpoints";
    std::ofstream(W(legacy), std::ios::binary) << occupied;
    REQUIRE(joinWorld(502, 2) == 0);
    REQUIRE(g_projectPath != firstWorld && g_editor.project.features.empty() && !Exists(g_projectPath));
    REQUIRE(independent::Decode(draft, &guestProject, &error) && StoreProject(guestProject, error));
    const auto secondWorld = g_projectPath;
    REQUIRE(read(secondWorld) == draft && read(firstWorld) == local && read(legacy) == occupied);
    // Rejoining either world restores it, even with another player number.
    REQUIRE(joinWorld(501, 5) == 0 && g_projectPath == firstWorld && independent::Encode(g_editor.project) == local);
    REQUIRE(joinWorld(502, 3) == 0 && g_projectPath == secondWorld && independent::Encode(g_editor.project) == draft);
    // An unidentified world must not open or edit any project.
    syncsteam::hints.Line("net: joined 76561190000000009 as player 3 in 0.1 s");
    REQUIRE(crewpoints::GuestPath().empty() && !PrepareProjectMutation());
    REQUIRE(read(secondWorld) == draft && read(firstWorld) == local && read(legacy) == occupied && preserved());
    syncsteam::hints = {}; syncsteam::hintPlayer = -1;
    online = false;
    player = 0;
    load(kLocal);
    REQUIRE(g_saveSolo && g_independent && independent::Encode(g_editor.project) == local && preserved());
    puts("PASS guest points stay with the world joined, new lobby starts empty, rejoin restores, older file kept");
    puts("PASS crew reconnect and guest Save As preserve local projects, source choices, banks, owners and pending draft");
    return 0;
}
