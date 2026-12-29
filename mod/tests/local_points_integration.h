#pragma once
// The host and guest can each edit their own project without exchanging S&D data.
template <class Load>
static int TestLocalPoints(Load& load, bool& online, int& player) {
    using Choice = mapview::SourceChoice;
    const auto read = [](const std::string& path) {
        std::ifstream stream(W(path), std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    const auto road = [](independent::Project& p, double z, double y) {
        auto& f = p.Create(independent::FirstFreeSlot(p.features), false);
        for (double x : {0., 60., 120.}) f.pts.push_back({x, z + (x == 60 ? 25 : 0), y, 0, p.nextId++});
        return f.elementId;
    };
    const auto choose = [](Choice c) { g_sourceClick = c; ProjectKey(0); };
    const double oldWidth = g_roadWidth;
    const bool oldCurves = g_curves;
    g_curves = true; g_roadWidth = 6;

    // The host's points stay with the save, solo or hosting.
    online = false; player = 0;
    load("crew_points");
    choose(Choice::Points);
    REQUIRE(g_independent && !localpoints::projectGuest);
    independent::Project mine;
    std::string error;
    road(mine, 0, 10);
    REQUIRE(StoreProject(mine, error));
    g_editor.project = mine;
    const auto saved = g_projectPath;
    online = true; player = 0;
    ProjectKey(0);
    REQUIRE(g_independent && g_projectPath == saved && PrepareProjectMutation());
    load("crew_points");
    REQUIRE(g_saveSolo && g_attachedOnline && g_independent && independent::Encode(g_editor.project) == independent::Encode(mine));
    REQUIRE(NativeSlotReady() && !strcmp(g_lastNativeSlotCheck, "multiplayer"));   // host stake edits keep their old check
    mapview::MapEvent raise{mapview::MapEvent::SetHeight};
    raise.refs = {{0, 1}}; raise.y = 12;
    REQUIRE(ProjectEdit(raise) && g_editor.project.features[0].pts[0].y == 12 && read(saved) == g_projectBytes);
    const auto hostBytes = read(saved);

    // Player 2 joins a host. Their points go in a file of their own, never with a save.
    player = 2;
    load("crew_points");
    REQUIRE(!g_independent && !g_projectLoaded && !g_saveSolo);
    choose(Choice::Points);
    REQUIRE(!g_independent);                                    // the host is not identified yet
    syncsteam::hintPlayer = 2; syncsteam::hints.player = 2; syncsteam::hints.host = 76561190000000001ull;
    choose(Choice::Points);
    REQUIRE(g_independent && localpoints::projectGuest && g_editor.project.features.empty());
    REQUIRE(g_projectPath.find("\\guest\\") != std::string::npos && g_projectPath.find("76561190000000001") == std::string::npos);
    mapview::MapEvent add{mapview::MapEvent::Add};
    add.area = 0; add.road = true; add.x = 5; add.z = -60; add.y = 8;
    REQUIRE(ProjectEdit(add) && g_editor.project.features.size() == 1);
    const auto guestFile = g_projectPath, guestBytes = read(guestFile);
    REQUIRE(guestBytes == g_projectBytes && read(saved) == hostBytes);

    add.x = 45;
    REQUIRE(ProjectEdit(add) && g_editor.project.features[0].pts.size() == 2 && TrackingElement() == 1);
    add.x = 85;
    REQUIRE(ProjectEdit(add) && g_design.f.size() == 1);
    RefreshGeometry();
    REQUIRE(SelectedTrackingTarget().error.empty() && SelectedTrackingTarget().road);
    REQUIRE(read(saved) == hostBytes);
    const auto kept = read(guestFile);
    choose(Choice::Configured);
    REQUIRE(!g_independent);
    // Losing the number leaves the view, and it returns with the number.
    choose(Choice::Points);
    REQUIRE(g_independent && g_design.f.size() == 1);
    player = -1;
    ProjectKey(0);
    REQUIRE(!g_independent && g_restorePoints && !PrepareProjectMutation());
    player = 2;
    ProjectKey(0);
    REQUIRE(g_independent && localpoints::projectGuest);
    // Leaving the session never turns a guest's file into the save's project.
    online = false;
    ProjectKey(0);
    REQUIRE(!g_independent);
    REQUIRE(read(guestFile) == kept);
    load("crew_points");
    REQUIRE(!localpoints::projectGuest && g_projectPath == saved && read(saved) == hostBytes && read(guestFile) == kept);
    // Back with the same host: the guest's points are still there. Another host starts empty.
    online = true; player = 5;
    syncsteam::hintPlayer = 5; syncsteam::hints.player = 5; syncsteam::hints.host = 76561190000000001ull;
    load("crew_points");
    syncsteam::hintPlayer = 5; syncsteam::hints.player = 5; syncsteam::hints.host = 76561190000000001ull;
    choose(Choice::Points);
    REQUIRE(g_independent && g_projectPath == guestFile && independent::Encode(g_editor.project) == kept);
    syncsteam::hints.host = 76561190000000002ull;
    REQUIRE(!PrepareProjectMutation());
    ProjectKey(0);
    REQUIRE(!g_independent);
    choose(Choice::Points);
    REQUIRE(g_independent && g_projectPath != guestFile && g_editor.project.features.empty() && read(guestFile) == kept);
    choose(Choice::Configured);
    syncsteam::hints = {}; syncsteam::hintPlayer = -1;
    online = false; player = 0;
    load("crew_points");
    choose(Choice::Configured);
    g_curves = oldCurves; g_roadWidth = oldWidth;
    puts("PASS S&D points in a session: private host and guest files, local road, rejoining and changing hosts");
    return 0;
}
