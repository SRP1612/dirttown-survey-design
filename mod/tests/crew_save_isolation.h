#pragma once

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
    staging5::fixture::PublishMockRole(int(online),player);
    // Create the pending draft through the editor's real writer. Leave without
    // a game save so the draft remains recoverable from its original log.
    load("",false,true);
    g_sourceClick = mapview::SourceChoice::Points;
    ProjectKey(0);
    REQUIRE(g_independent && !g_sourceDraft.empty());
    independent::Project draftProject;
    std::string error;
    REQUIRE(independent::Decode(draft, &draftProject, &error) && StoreProject(draftProject, error));
    const auto draftPath = U8(g_projectDraft.c_str());
    const auto draftSource = U8(g_sourceDraft.c_str());
    REQUIRE(!draftPath.empty() && read(draftPath) == draft && read(draftSource) == "points\n");

    SeedInput(file(kLocal, kProject), local, false);
    SeedInput(file(kLocal, kSource), "points\n", false);
    SeedInput(file(kOccupied, kProject), occupied, false);
    SeedInput(file(kOccupied, kSource), "configured\n", false);
    SeedInput(file(kLocal, "_curve_bank.txt"), "4294967298 2\n", false);
    SeedInput(file(kOccupied, "_curve_bank.txt"), "4294967298 3\n", false);
    owners::Table ownerTable;
    ownerTable.on = true;
    ownerTable.mask[0] = 1u << 4;
    const auto localOwners = owners::Serialise(ownerTable);
    ownerTable.mask[0] = 1u << 6;
    const auto occupiedOwners = owners::Serialise(ownerTable);
    SeedInput(file(kLocal, kOwners), localOwners, false);
    SeedInput(file(kOccupied, kOwners), occupiedOwners, false);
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
    REQUIRE(dtg::g_areasOff && dtg::g_areasOff+sizeof(Area)*kGameAreas<=0x18000);
    auto* areas=reinterpret_cast<Area*>(g_site+dtg::g_areasOff);
    for (int i=0;i<kGameAreas;++i) areas[i]={1,1,0,0,0};
    const auto end = uintptr_t(std::end(road));
    areas[0] = CountedFixture(1,4,uintptr_t(road),end,end);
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
        SeedInput(attachment, bytes, false);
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
    staging5::fixture::PublishMockRole(int(online),player);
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
    staging5::fixture::PublishMockRole(int(online),player);
    REQUIRE(frame(observe) && !coop::Active() && Guest());
    player = 6;
    staging5::fixture::PublishMockRole(int(online),player);
    load(kLocal);
    REQUIRE(!g_saveSolo && !g_independent && Guest());
    useGameStakes();
    REQUIRE(acceptRevision(2, 35) == 0);
    namespace mock=staging5::fixture;
    auto observeRename=[&](const std::string& name) {
        mock::observed.save=name;
        mock::published=staging5::Resolve(mock::Evidence(g_site));
        g_followAt=0;
    };
    const auto oldGuest=dtg::bound;
    const auto before=g_saveQ.GetStats().pushed;
    observeRename(kOccupied); // the provider can arrive before the write
    REQUIRE(!FollowSave() && g_atSave==kLocal && !SaveGate()() && preserved());
    append("save: wrote x/saves/crew_occupied.save at tick 20\n");
    REQUIRE(FollowSave() && g_atSave == kOccupied && !g_saveSolo);
    REQUIRE(dtg::bound==mock::observed && g_projectOwner==dtg::bound && dtg::bound.load==oldGuest.load);
    REQUIRE(!SaveGate()() && !ProjectGate(true)() && g_saveQ.GetStats().pushed==before);
    REQUIRE(frame(observe) && !coop::Active() && preserved());
    // Simulate a local owner panel still pointing at the old slot during
    // a role change. The cached write path must be skipped too.
    const auto cachedFile = mpown::g_file;
    mpown::g_file = file(kOccupied, kOwners);
    append("save: wrote x/saves/crew_new.save at tick 30\n");
    REQUIRE(!FollowSave() && g_atSave==kOccupied && preserved());
    observeRename(kNew);
    REQUIRE(FollowSave() && g_atSave == kNew && !g_saveSolo);
    REQUIRE(mpown::g_file == file(kOccupied, kOwners));
    REQUIRE(dtg::bound==mock::observed && g_saveQ.GetStats().pushed==before && !SaveGate()());
    mpown::g_file = cachedFile;
    REQUIRE(g_saveQ.Flush(5000) && g_saveQ.TakeFailures().empty() && preserved());

    // A host still carries its own rules when saving to another slot.
    player = 0;
    staging5::fixture::PublishMockRole(int(online),player);
    SeedInput(file("crew_host", kOwners), localOwners, false);
    load("crew_host");
    REQUIRE(!Guest() && !g_saveSolo);
    const auto oldGate=SaveGate();
    const auto oldShelf=ProjectGate(true);
    REQUIRE(oldGate() && oldShelf());
    append("save: wrote x/saves/crew_host_copy.save at tick 40\n");
    REQUIRE(!FollowSave() && g_atSave=="crew_host" && !oldGate() && !oldShelf());
    observeRename("crew_host_copy");
    mock::scanned=false;
    REQUIRE(!FollowSave() && !Exists(file("crew_host_copy",kOwners)));
    mock::scanned=true; g_followAt=0;
    const auto target=mock::observed;
    ++mock::observed.generation;
    REQUIRE(!FollowSave() && !Exists(file("crew_host_copy",kOwners)));
    mock::observed=target;
    g_areas=g_site+dtg::g_areasOff+sizeof(Area); g_followAt=0;
    REQUIRE(!FollowSave() && !Exists(file("crew_host_copy",kOwners)));
    g_areas=0;
    saveio::Job job; job.path="rename barrier"; job.kind=saveio::Kind::Task;
    job.run=[](std::string*) { return true; };
    REQUIRE(g_saveQ.Push(std::move(job)));
    g_followAt=0; REQUIRE(!FollowSave() && !Exists(file("crew_host_copy",kOwners)));
    saveio::Work(g_saveQ,ExecIo);
    g_followAt=0;
    REQUIRE(FollowSave() && g_atSave == "crew_host_copy");
    REQUIRE(dtg::bound==mock::observed && g_projectOwner==dtg::bound && !oldGate() && !oldShelf());
    REQUIRE(SaveGate()() && ProjectGate(true)());
    SyncSavedRoadsShelf();
    std::string shelfError;
    REQUIRE(PersistSavedRoadsShelf(shelfError) && ShelfCurrent());
    const auto after=g_saveQ.GetStats().pushed;
    g_followAt=0; REQUIRE(FollowSave() && g_saveQ.GetStats().pushed==after);
    puts("PASS confirmed Guest and Host rename, both orders, no Guest writes, stale gates, areas, queue, no-byte retry, Host shelf");
    REQUIRE(read(file("crew_host", kOwners)) == localOwners &&
            read(file("crew_host_copy", kOwners)) == localOwners);

    // Confirm the original project still opens and the occupied slot still
    // presents its own source preference and project after leaving the crew.
    online = false;
    player = 0;
    staging5::fixture::PublishMockRole(int(online),player);
    load(kLocal);
    REQUIRE(g_saveSolo && g_independent && independent::Encode(g_editor.project) == local);
    load(kOccupied);
    REQUIRE(g_saveSolo && !g_independent && !g_areas);
    REQUIRE(LoadProject() && independent::Encode(g_editor.project) == occupied && preserved());
    puts("PASS crew reconnect and guest Save As preserve local projects, source choices, banks, owners and pending draft");
    return 0;
}
