// saved_roads_test.cpp - Regression suite for per-site Saved roads shelf and
// Recently cleared recovery (DT-0433 / DT-0435).
// Pure native C++20 test: no ImGui, no Win32, no game globals.
// Auto-discovered by mod/tests/native_tests.py once integrated into mod/tests/.
#include "../src/saved_roads.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace saved_roads;

static stake::P Pt(independent::Project& p, double x, double z, double y = 10.0) {
    return {x, z, y, 0, p.nextId++};
}

static stake::ShareMap TestMap() {
    return {256, 256, -128, -128, 1.0};
}

static bool FlatGround(double x, double z, double* y) {
    if (std::fabs(x) > 128 || std::fabs(z) > 128) return false;
    *y = 10.0;
    return true;
}

static bool ShiftedGround(double x, double z, double* y) {
    if (std::fabs(x) > 128 || std::fabs(z) > 128) return false;
    *y = 25.0; // 15 m away -> TerrainFit::kOther
    return true;
}

static void TestPathSafety() {
    assert(ValidSiteSlug("flower_hill"));
    assert(ValidSiteSlug("workshop_27535554"));
    assert(ValidSiteSlug("custom-map-01"));

    assert(!ValidSiteSlug(""));
    assert(!ValidSiteSlug("site"));
    assert(!ValidSiteSlug(".."));
    assert(!ValidSiteSlug("../other"));
    assert(!ValidSiteSlug("a/b"));
    assert(!ValidSiteSlug("a\\b"));
    assert(!ValidSiteSlug("C:flower_hill"));
    assert(!ValidSiteSlug("flower hill"));
    assert(!ValidSiteSlug("UpperCase"));
    assert(!ValidSiteSlug(std::string(129, 'a')));

    assert(ShelfPath("C:\\cfg\\site_data", "flower_hill") == "C:\\cfg\\site_data\\flower_hill\\saved_roads.sdshelf");
    assert(ShelfPath("", "flower_hill").empty());
    assert(ShelfPath("C:\\cfg\\site_data", "../escape").empty());
    assert(ShelfPath("C:\\cfg\\site_data", "site").empty());
    puts("PASS saved_roads path safety");
}

static void TestRoughExtensionHook() {
    stake::Feature feature;
    feature.rough = true;
    feature.crown = 3.0;
    ClearRoughStage(feature);
    assert(!feature.rough && feature.crown == 3.0);
    puts("PASS saved_roads rough-stage extension hook");
}

static void TestProjectCaptureCrossfallAndRoundTrip() {
    independent::Project proj;
    proj.features.reserve(3);
    // Unrelated locked pad that must remain untouched everywhere.
    auto& pad = proj.Create(0, true);
    pad.name = "Loading pad";
    pad.pts = {Pt(proj, -40, -40, 10), Pt(proj, -20, -40, 10),
               Pt(proj, -20, -20, 10), Pt(proj, -40, -20, 10)};
    proj.locks.insert(pad.elementId);

    // Rich finished road with curves, bank, grade overrides, asymmetric widths,
    // crown, per-leg crossfalls, saved ramp, and a fork to another road.
    auto& road = proj.Create(3, false);
    road.name = "North haul";
    road.displayColour = 5;
    road.rough = true;
    road.crown = 2.5;
    auto p1 = Pt(proj, 0, 0, 10.0);
    auto p2 = Pt(proj, 30, 0, 11.5); p2.r = 18.0; p2.b = 6.0; p2.grade = 8.0;
    auto p3 = Pt(proj, 60, 20, 13.0); p3.r = 22.0; p3.b = 0.0; p3.gradeRadius = 40.0;
    auto p4 = Pt(proj, 90, 20, 13.0);
    road.pts = {p1, p2, p3, p4};
    proj.widths[bank::RoadWidthKey(3, 0, 0)] = bank::Width{7.0, 0.0};
    bank::SetLegWidth(proj.widths, 3, p2.id, p3.id, bank::SeenSides(3.0, 6.0)); // uneven passing bay
    stake::SetFall(road.falls, p1.id, p2.id, {stake::FallMode::Right, 2.0});
    stake::SetFall(road.falls, p2.id, p3.id, {stake::FallMode::Level, 0.0});
    stake::SetFall(road.falls, p3.id, p4.id, {stake::FallMode::Left, 3.0});

    // Attach a fork to another road to confirm junctions are detached cleanly on save.
    auto& branch = proj.Create(4, false);
    branch.name = "Spur";
    auto b1 = Pt(proj, 30, 0, 11.5);
    auto b2 = Pt(proj, 30, -30, 10.0);
    branch.pts = {b1, b2};
    proj.forks.push_back({p2.id, b1.id, p1.id, 12.0, 0.15, false});

    // Saved ramp on road
    stretches::Stretch ramp{};
    ramp.area = 3;
    ramp.fromId = p1.id;
    ramp.toId = p3.id;
    ramp.gradePct = 5.0;
    ramp.points = {{p1.id, p1.x, p1.z, p1.y}, {p2.id, p2.x, p2.z, p2.y}, {p3.id, p3.x, p3.z, p3.y}};
    proj.ramps.push_back(ramp);
    independent::RefreshRamps(proj);
    assert(independent::Validate(proj));

    CaptureMeta meta;
    meta.siteSlug = "flower_hill";
    meta.saveSlug = "flower_hill_7";
    meta.nowUnix = 1766750000;
    meta.map = TestMap();
    meta.ground = FlatGround;

    SavedRoad entry;
    std::string err;
    // Pad cannot be saved as a road.
    assert(!CaptureFromProject(proj, pad.elementId, meta, entry, err) && !err.empty());
    // Unknown site refused.
    CaptureMeta badMeta = meta;
    badMeta.siteSlug = "site";
    assert(!CaptureFromProject(proj, road.elementId, badMeta, entry, err) && !err.empty());

    assert(CaptureFromProject(proj, road.elementId, meta, entry, err));
    assert(entry.name == "North haul");
    assert(entry.hadJunctions);
    assert(entry.hasCustomWidths);
    assert(entry.hasLegFalls);
    assert(entry.pointCount == 4);
    assert(std::fabs(entry.crownPct - 2.5) < 1e-9);
    assert(std::fabs(entry.maxBankPct - 6.0) < 1e-9);
    assert(!entry.groundSamples.empty());

    // Put on shelf, serialize to text (and test CRLF round-trip), decode back.
    Shelf shelf;
    uint64_t savedId = 0;
    assert(SaveToShelf(shelf, entry, 0, savedId, err) && savedId == 1);
    const std::string encoded = EncodeShelf(shelf);
    assert(!encoded.empty());

    std::string crlf;
    for (char c : encoded) { if (c == '\n') crlf += '\r'; crlf += c; }

    Shelf decoded, decodedCrlf;
    assert(DecodeShelf(encoded, &decoded, &err));
    assert(DecodeShelf(crlf, &decodedCrlf, &err));
    assert(decoded.saved.size() == 1 && decodedCrlf.saved.size() == 1);
    assert(decoded.saved[0].geometryHash == entry.geometryHash);
    assert(decodedCrlf.saved[0].geometryHash == entry.geometryHash);

    // Verify all road fields survived round-trip.
    independent::Project roadProj;
    assert(DecodeRoad(decoded.saved[0], roadProj, err));
    const auto& rf = roadProj.features.front();
    assert(!rf.rough && rf.pts.size() == 4 && rf.displayColour == 5 && std::fabs(rf.crown - 2.5) < 1e-9);
    assert(rf.pts[1].r == 18.0 && rf.pts[1].b == 6.0 && rf.pts[1].grade == 8.0);
    assert(rf.pts[2].r == 22.0 && rf.pts[2].b == 0.0 && rf.pts[2].gradeRadius == 40.0);
    assert(roadProj.forks.empty() && roadProj.pads.empty() && roadProj.locks.empty());
    assert(roadProj.ramps.size() == 1);
    assert(bank::LegWidth(roadProj.widths, 0, 0, 0, 0) == 7.0);
    const auto bay = bank::LegSides(roadProj.widths, 0, rf.pts[1].id, rf.pts[2].id, 0);
    assert(std::fabs(bay.Right() - 3.0) < 1e-6 && std::fabs(bay.Left() - 6.0) < 1e-6);
    assert(stake::LegFall(rf.falls, rf.pts[0].id, rf.pts[1].id) == (stake::Fall{stake::FallMode::Right, 2.0}));
    assert(stake::LegFall(rf.falls, rf.pts[1].id, rf.pts[2].id) == (stake::Fall{stake::FallMode::Level, 0.0}));
    assert(stake::LegFall(rf.falls, rf.pts[2].id, rf.pts[3].id) == (stake::Fall{stake::FallMode::Left, 3.0}));
    puts("PASS saved_roads S&D capture, crossfall, uneven widths and CRLF round-trip");
}

static void TestLiveMatchDriftAndProjectRestore() {
    independent::Project proj;
    proj.features.reserve(3);
    auto& pad = proj.Create(0, true);
    pad.name = "Yard";
    pad.pts = {Pt(proj, -50, -50, 10), Pt(proj, -30, -50, 10), Pt(proj, -30, -30, 10)};
    proj.locks.insert(pad.elementId);

    auto& road = proj.Create(1, false);
    road.name = "Main haul";
    road.crown = 2.0;
    auto a = Pt(proj, 0, 0, 10), b = Pt(proj, 40, 0, 12), c = Pt(proj, 80, 10, 12);
    b.r = 25; b.b = 5;
    road.pts = {a, b, c};
    stake::SetFall(road.falls, a.id, b.id, {stake::FallMode::Left, 2.0});

    CaptureMeta meta{"flower_hill", "flower_hill_1", "", 1766750100, TestMap(), FlatGround};
    SavedRoad entry;
    std::string err;
    assert(CaptureFromProject(proj, road.elementId, meta, entry, err));

    Shelf shelf;
    uint64_t id = 0;
    assert(SaveToShelf(shelf, entry, 0, id, err));
    const auto& saved = shelf.saved.front();

    // Exact match: Find works, duplicate restore refused.
    auto m = MatchLiveProject(saved, proj, "flower_hill");
    assert(m.status == LiveStatus::Exact && m.elementId == road.elementId && m.area == 1);
    ProjectRestorePlan plan;
    assert(!PlanProjectRestore(saved, false, proj, "flower_hill", TestMap(), FlatGround, true, false, plan, err));
    assert(err.find("Find") != std::string::npos);

    // Wrong site & wrong terrain refused.
    assert(MatchLiveProject(saved, proj, "other_site").status == LiveStatus::WrongSite);
    assert(!PlanProjectRestore(saved, false, proj, "other_site", TestMap(), FlatGround, true, true, plan, err));
    assert(!PlanProjectRestore(saved, false, proj, "flower_hill", TestMap(), ShiftedGround, true, true, plan, err));

    // Modify live road crown -> detected as Modified.
    proj.features[1].crown = 0.0;
    m = MatchLiveProject(saved, proj, "flower_hill");
    assert(m.status == LiveStatus::Modified && m.elementId == road.elementId);
    assert(!PlanProjectRestore(saved, false, proj, "flower_hill", TestMap(), FlatGround, true, false, plan, err));
    // Explicit copy restore allowed while live modified road stays untouched.
    assert(PlanProjectRestore(saved, false, proj, "flower_hill", TestMap(), FlatGround, true, true, plan, err));
    assert(plan.targetSlot == 2); // slot 0 = Yard, slot 1 = live modified road -> slot 2 free

    // Clear the live road completely -> status Missing -> restore into free slot 1.
    const auto originalId = road.elementId;
    proj.features.erase(proj.features.begin() + 1);
    assert(MatchLiveProject(saved, proj, "flower_hill").status == LiveStatus::Missing);

    // View mode refused.
    assert(!PlanProjectRestore(saved, false, proj, "flower_hill", TestMap(), FlatGround, false, false, plan, err));
    // Edit mode succeeds.
    assert(PlanProjectRestore(saved, false, proj, "flower_hill", TestMap(), FlatGround, true, false, plan, err));
    assert(plan.targetSlot == 1 && plan.pointCount == 3);
    assert(RevalidateProjectRestore(plan, shelf, proj, "flower_hill", err));

    // Mutating project invalidates confirmation digest.
    independent::Project mutated = proj;
    mutated.features.front().pts.front().y += .02;
    assert(!RevalidateProjectRestore(plan, shelf, mutated, "flower_hill", err));
    mutated = proj;
    auto& extra = mutated.Create(1, false);
    extra.pts = {Pt(mutated, -10, -10, 10), Pt(mutated, -10, 10, 10)};
    assert(!RevalidateProjectRestore(plan, shelf, mutated, "flower_hill", err));

    // Apply restore via independent::AppendProject (the exact path Editor uses).
    independent::Project single;
    assert(independent::Decode(plan.encodedSingleRoad, &single, &err));
    assert(independent::AppendProject(proj, single, err));
    assert(proj.features.size() == 2);
    assert(proj.locks.contains(pad.elementId)); // unrelated locked pad untouched
    // Restored road has new elementId/point IDs, yet matches shelf as Exact!
    const auto afterMatch = MatchLiveProject(saved, proj, "flower_hill");
    assert(afterMatch.status == LiveStatus::Exact && afterMatch.elementId != originalId);
    // Verify crossfall direction survived AppendProject ID remap.
    const auto& restored = proj.features.back();
    assert(std::fabs(restored.crown - 2.0) < 1e-9);
    assert(stake::LegFall(restored.falls, restored.pts[0].id, restored.pts[1].id) ==
           (stake::Fall{stake::FallMode::Left, 2.0}));
    puts("PASS saved_roads live match, drift detection, revalidation and S&D restore");
}

static void TestNativeCaptureAndRestoreGuards() {
    stake::Feature nativeRoad;
    nativeRoad.area = 2; // Blue
    nativeRoad.pad = false;
    nativeRoad.closed = true;
    nativeRoad.pts = {
        {0, 0, 10, 1, 101, 15.0, 4.0, -1, 6.0, -1},
        {30, 0, 11, 2, 102, 20.0, 5.0, -1, -1, 30.0},
        {15, 25, 10, 3, 103, 12.0, 3.0, -1, -1, -1},
    };
    bank::RoadWidths nativeWidths;
    nativeWidths[bank::RoadWidthKey(2, 101, 101)] = bank::Width{8.0, 0.0};
    bank::SetLegWidth(nativeWidths, 2, 101, 102, bank::SeenSides(3.5, 5.5));

    CaptureMeta meta{"flower_hill", "flower_hill_2", "", 1766750200, TestMap(), FlatGround};
    SavedRoad entry;
    std::string err;
    assert(CaptureFromNative(nativeRoad, nativeWidths, "Loop haul", meta, entry, err));
    assert(entry.name == "Loop haul" && entry.closed && entry.hasCustomWidths);

    Shelf shelf;
    uint64_t id = 0;
    assert(SaveToShelf(shelf, entry, 0, id, err));
    const auto& saved = shelf.saved.front();

    // Live native match detects exact road (including reverse open check and loop exact check).
    stake::Design liveDesign;
    liveDesign.f.push_back(nativeRoad);
    assert(MatchLiveNative(saved, liveDesign, nativeWidths, "flower_hill").status == LiveStatus::Exact);

    // Clear Blue -> simulate Blue reused for another pad, Red locked, Green empty & unlocked!
    const unsigned occupied = (1u << 2);  // Blue occupied!
    const unsigned locked = (1u << 0);    // Red locked!
    const unsigned allowedAll = 0xFF;
    std::vector<gap::Pt> fixed = {{-40, -40}, {-35, -40}};

    NativeRestorePlan plan;
    // Explicitly asking for occupied Blue MUST be refused (no silent overwrite!).
    assert(!PlanNativeRestore(saved, false, "flower_hill", "flower_hill_2", TestMap(), FlatGround,
                              2, occupied, locked, allowedAll, fixed, 0.5, true, false, plan, err));
    assert(err.find("already has sticks") != std::string::npos);

    // Asking for locked Red MUST be refused.
    assert(!PlanNativeRestore(saved, false, "flower_hill", "flower_hill_2", TestMap(), FlatGround,
                              0, occupied, locked, allowedAll, fixed, 0.5, true, false, plan, err));
    assert(err.find("locked") != std::string::npos);

    // Guest forbidden colour MUST be refused (no new permissions!).
    const unsigned guestAllowed = (1u << 5); // only colour 5 allowed
    assert(!PlanNativeRestore(saved, false, "flower_hill", "flower_hill_2", TestMap(), FlatGround,
                              1, occupied, locked, guestAllowed, fixed, 0.5, true, true, plan, err));
    assert(err.find("not permitted") != std::string::npos);

    // Even an allowed empty colour cannot be restored by a guest.
    assert(!PlanNativeRestore(saved, false, "flower_hill", "flower_hill_2", TestMap(), FlatGround,
                              -1, occupied, locked, guestAllowed, fixed, 0.5, true, true, plan, err));
    // The host can limit a restore to one permitted destination.
    assert(PlanNativeRestore(saved, false, "flower_hill", "flower_hill_2", TestMap(), FlatGround,
                              -1, occupied, locked, guestAllowed, fixed, 0.5, true, false, plan, err));
    assert(plan.colour == 5 && plan.pointCount == 3 && plan.share.loop[5]);
    assert(plan.roadDefaultWidth == 8.0 && plan.legWidths.size() == 1);

    // All 8 colours occupied -> refused cleanly.
    assert(!PlanNativeRestore(saved, false, "flower_hill", "flower_hill_2", TestMap(), FlatGround,
                              -1, 0xFF, 0, 0xFF, fixed, 0.5, true, false, plan, err));

    // Spacing collision with a fixed stake -> refused before planting.
    std::vector<gap::Pt> tooClose = {{0.1, 0.1}};
    assert(!PlanNativeRestore(saved, false, "flower_hill", "flower_hill_2", TestMap(), FlatGround,
                              1, occupied, locked, allowedAll, tooClose, 0.5, true, false, plan, err));

    // Valid auto restore picks Green (colour 1), skips locked Red (0) and occupied Blue (2).
    assert(PlanNativeRestore(saved, false, "flower_hill", "flower_hill_2", TestMap(), FlatGround,
                              -1, occupied, locked, allowedAll, fixed, 0.5, true, false, plan, err));
    assert(plan.colour == 1);
    assert(RevalidateNativeRestore(plan, shelf, "flower_hill", "flower_hill_2",
                                   occupied, locked, allowedAll, fixed, 0.5, true, err));

    // Revalidation fails if Green becomes occupied or save changes before confirmation.
    assert(!RevalidateNativeRestore(plan, shelf, "flower_hill", "flower_hill_2",
                                    occupied | (1u << 1), locked, allowedAll, fixed, 0.5, true, err));
    assert(!RevalidateNativeRestore(plan, shelf, "flower_hill", "flower_hill_9",
                                    occupied, locked, allowedAll, fixed, 0.5, true, err));

    // Post-plant width restoration helper maps indices to newly planted stick IDs.
    bank::RoadWidths restoredWidths;
    const size_t applied = ApplyRestoredNativeWidths(restoredWidths, 1, {501, 502, 503}, plan);
    assert(applied == 4); // 3 default entries + 1 uneven leg
    const auto legW = bank::LegSides(restoredWidths, 1, 501, 502, 0.0);
    assert(std::fabs(legW.Right() - 3.5) < 1e-6 && std::fabs(legW.Left() - 5.5) < 1e-6);

    // Crown & crossfall must go through S&D points to retain geometry.
    independent::Project crowned;
    auto& cr = crowned.Create(0, false);
    cr.name = "Crowned";
    cr.crown = 3.0;
    auto c1 = Pt(crowned, 0, 0, 10), c2 = Pt(crowned, 20, 0, 10);
    cr.pts = {c1, c2};
    stake::SetFall(cr.falls, c1.id, c2.id, {stake::FallMode::Right, 2.0});
    SavedRoad crEntry;
    assert(CaptureFromProject(crowned, cr.elementId, meta, crEntry, err));
    assert(!PlanNativeRestore(crEntry, false, "flower_hill", "flower_hill_2", TestMap(), FlatGround,
                             1, 0, 0, 0xFF, fixed, 0.5, true, false, plan, err));
    assert(err.find("crown or crossfall") != std::string::npos);
    puts("PASS saved_roads Game stakes capture, empty-colour/permission guards and revalidation");
}

static void TestNameCollisionsAndRecentlyCleared() {
    Shelf shelf;
    CaptureMeta meta{"flower_hill", "s1", "", 1766750300, TestMap(), FlatGround};
    std::string err;

    auto makeRoad = [&](const char* name, double offset) {
        independent::Project p;
        auto& r = p.Create(0, false);
        r.name = name;
        r.pts = {Pt(p, offset, 0, 10), Pt(p, offset + 20, 0, 10)};
        SavedRoad out;
        assert(CaptureFromProject(p, r.elementId, meta, out, err));
        return out;
    };

    uint64_t id1 = 0, id2 = 0;
    assert(SaveToShelf(shelf, makeRoad("Haul", 0), 0, id1, err));
    // Duplicate name (case-insensitive) refused without explicit updateId.
    assert(!SaveToShelf(shelf, makeRoad("haul", 10), 0, id2, err));
    // UniqueName produces collision-free name.
    assert(UniqueName(shelf, "Haul") == "Haul 2");
    auto r2 = makeRoad("Haul 2", 10);
    assert(SaveToShelf(shelf, r2, 0, id2, err) && id2 != id1);
    // Explicit update of id1 cannot steal id2's name.
    auto badUpd = makeRoad("Haul 2", 5);
    assert(!SaveToShelf(shelf, badUpd, id1, id1, err));
    // Explicit update of id1 with its own name succeeds cleanly.
    auto goodUpd = makeRoad("Haul", 0);
    UpdateConfirmation review;
    assert(!review.Click(PlanUpdate(shelf,goodUpd),"Haul",1));
    assert(review.Click(PlanUpdate(shelf,goodUpd),"Haul",2));
    assert(SaveToShelf(shelf, goodUpd, id1, id1, err, &review, 2));

    // Bounded Recently cleared ring: deduplicates identical road & caps at kMaxRecent.
    for (size_t i = 0; i < kMaxRecent + 5; ++i) {
        assert(RecordCleared(shelf, makeRoad(("Cleared " + std::to_string(i)).c_str(), double(i * 50))));
    }
    assert(shelf.recent.size() == kMaxRecent);
    // Duplicate cleared road moves to front without growing list.
    const uint64_t oldestId = shelf.recent.back().id;
    auto dup = shelf.recent.back();
    assert(RecordCleared(shelf, dup));
    assert(shelf.recent.size() == kMaxRecent && shelf.recent.front().id == oldestId);

    Shelf recovery;
    std::vector<SavedRoad> batch;
    for (size_t i = 0; i < kMaxRecent + 2; ++i)
        batch.push_back(makeRoad("Batch", double(i * 50)));
    auto refreshed = batch.back();
    refreshed.originSave = "other_save";
    batch.push_back(refreshed);
    batch.emplace_back(); // Capture failed.
    bool failed = false;
    const auto accept = [](std::string&) { return true; };
    assert(KeepClearedRoads(recovery, batch, failed, accept) == kMaxRecent && !failed);
    assert(recovery.recent.size() == kMaxRecent && recovery.recent.front().originSave == "other_save");
    assert(recovery.recent.back().geometryHash == batch[2].geometryHash);
    Shelf reloaded;
    assert(DecodeShelf(EncodeShelf(recovery), &reloaded, &err));
    assert(reloaded.recent.front().originSave == "other_save");
    assert(KeepClearedRoads(recovery, {refreshed, refreshed}, failed, accept) == 1 && !failed);
    const auto beforeFailure = EncodeShelf(recovery);
    const auto refuse = [](std::string&) { return false; };
    assert(KeepClearedRoads(recovery, {makeRoad("New", 35)}, failed, refuse) == 0 && failed);
    assert(EncodeShelf(recovery) == beforeFailure);
    assert(KeepClearedRoads(recovery, {SavedRoad{}}, failed, refuse) == 0 && !failed);

    // One refused colour does not suppress the cleared colour from the same batch.
    auto cleared = batch.front();
    cleared.originArea = 0;
    auto refused = cleared;
    refused.originArea = 1;
    const unsigned complete = 0b11u & ~0b10u;
    assert(ClearedNativeColour(cleared, cleared.originSite, cleared.originSave, complete, 0b10u));
    assert(!ClearedNativeColour(refused, cleared.originSite, cleared.originSave, complete, 0));
    assert(!ClearedNativeColour(cleared, cleared.originSite, cleared.originSave, complete, 1));
    assert(!ClearedNativeColour(cleared, cleared.originSite, "other_save", complete, 0));
    assert(!ClearedNativeColour(cleared, "other_site", cleared.originSave, complete, 0));
    assert(!ClearedNativeColour(cleared, cleared.originSite, cleared.originSave, 0, 0));

    // Promote from Recently cleared to permanent Saved list.
    uint64_t promotedId = 0;
    assert(PromoteRecent(shelf, oldestId, "", promotedId, err));
    assert(FindSavedById(shelf, promotedId) != nullptr);
    assert(FindRecentById(shelf, oldestId) == nullptr);
    puts("PASS saved_roads name collision guards and bounded Recently cleared ring");
}

static void TestNamedUpdates() {
    independent::Project a;
    auto& road = a.Create(0,false);
    road.name = "Live default";
    road.pts = {Pt(a,0,0),Pt(a,30,0)};
    CaptureMeta meta{"flower_hill","save_a","Final haul",1,TestMap(),FlatGround};
    std::string err;
    auto capture = [&](const independent::Project& p) {
        SavedRoad r;
        assert(CaptureFromProject(p,1,meta,r,err));
        return r;
    };
    Shelf shelf;
    uint64_t id=0,other=0;
    auto first = capture(a);
    assert(SaveToShelf(shelf,first,0,id,err));
    auto b = a;
    for (auto& q : b.features.front().pts) q.z += 50;
    for (const std::string save : {"save_b","save_a",""}) {
        meta.saveSlug = save;
        const auto live = capture(b);
        assert(live.originElementId == first.originElementId);
        assert(MatchLiveProject(first,b,meta.siteSlug).status == LiveStatus::Missing);
        assert(!PlanUpdate(shelf,live).id);
        if (save!="save_a") assert(!PlanUpdate(shelf,capture(a)).id);
    }
    meta.saveSlug="save_a";
    meta.customName.clear();
    a.features[0].crown=2;
    auto changed=capture(a);
    const auto target=PlanUpdate(shelf,changed);
    assert(target.id==id && target.previousName=="Final haul" && changed.name=="Live default");
    changed.name=target.previousName;
    UpdateConfirmation review;
    int writes=0;
    auto persist = [&](std::string&) { ++writes; return true; };
    auto refuse = [&](const SavedRoad& r,double now) {
        const auto before=EncodeShelf(shelf);
        const int count=writes;
        assert(!SaveReviewed(shelf,r,id,review,now,err,persist));
        assert(EncodeShelf(shelf)==before && writes==count);
    };
    assert(!review.Click(target,changed.name,1));
    refuse(changed,1);
    assert(review.Click(target,changed.name,2));
    refuse(changed,6);
    refuse(capture(b),2);
    auto stale=changed; stale.originSave="save_b"; refuse(stale,2);
    stale=changed; stale.source=SourceKind::GameStakes; refuse(stale,2);
    stale=changed; stale.name="Surprise"; refuse(stale,2);
    a.features[0].crown=3;
    stale=capture(a); stale.name=target.previousName; refuse(stale,2);
    const auto before=EncodeShelf(shelf);
    assert(!SaveReviewed(shelf,changed,id,review,2,err,[](std::string&){return false;}));
    assert(before==EncodeShelf(shelf));
    assert(SaveReviewed(shelf,changed,id,review,2,err,persist) && writes==1);
    assert(shelf.saved.front().name=="Final haul" && shelf.saved.front().crownPct==2);
    refuse(changed,2); // stale previous geometry
    auto second=stale; second.name="Version two";
    assert(SaveToShelf(shelf,second,0,other,err));
    assert(PlanUpdate(shelf,changed).id==id); // newest is modified, older is exact
    assert(PlanUpdate(shelf,second).id==other);
    assert(!PlanUpdate(shelf,first).id); // two equally plausible changed versions
    assert(!review.Click(PlanUpdate(shelf,first),first.name,3));
    refuse(first,3);
    puts("PASS saved_roads cross-save ID reuse, named updates, ambiguous versions and stale previews");
}

static void TestMalformedShelfRejectedAtomically() {
    Shelf original;
    original.nextId = 42;
    auto checkBad = [&](const std::string& text) {
        Shelf copy = original;
        std::string err;
        assert(!DecodeShelf(text, &copy, &err) && !err.empty());
        assert(copy.nextId == 42 && copy.saved.empty() && copy.recent.empty());
    };

    checkBad("");
    checkBad("NOTASHELF 1 1 0 0 end\n");
    checkBad("SDSHELF 0 1 0 0 end\n");
    checkBad("SDSHELF 99 1 0 0 end\n");
    checkBad("SDSHELF 1 0 0 0 end\n");
    checkBad("SDSHELF 1 10 999 0 end\n");       // savedCount > kMaxSaved
    checkBad("SDSHELF 1 10 0 99 end\n");        // recentCount > kMaxRecent
    checkBad("SDSHELF 1 1 0 0\n");              // missing end
    checkBad("SDSHELF 1 1 0 0\nend\nextra\n");  // trailing garbage
    // Hostile site slug traversal
    checkBad(
        "SDSHELF 1 2 1 0\n"
        "saved 1 0 0 ../evil - 0 0 0 \"Bad\"\n"
        "map 0 0 0 0 0\nground 0\nroad_begin\n"
        "SDPROJECT 3 2 3 1\nroad 1 0 0 2 0 0 \"Bad\"\np 1 0 0 0 0 -1 -1 -1\np 2 10 0 0 0 -1 -1 -1\nforks 0\nend\n"
        "road_end\nend\n");
    // Embedded pad inside road slot must be rejected
    checkBad(
        "SDSHELF 1 2 1 0\n"
        "saved 1 0 0 flower_hill - 0 0 0 \"Pad\"\n"
        "map 0 0 0 0 0\nground 0\nroad_begin\n"
        "SDPROJECT 3 2 4 1\npad 1 0 0 3 0 0 \"Pad\"\np 1 0 0 0 0 -1 -1 -1\np 2 10 0 0 0 -1 -1 -1\np 3 0 10 0 0 -1 -1 -1\nforks 0\nend\n"
        "road_end\nend\n");
    // Truncated payload missing road_end
    checkBad(
        "SDSHELF 1 2 1 0\n"
        "saved 1 0 0 flower_hill - 0 0 0 \"Cut\"\n"
        "map 0 0 0 0 0\nground 0\nroad_begin\n"
        "SDPROJECT 3 2 3 1\n");
    puts("PASS saved_roads malformed/hostile input rejection");
}

int main() {
    TestPathSafety();
    TestRoughExtensionHook();
    TestProjectCaptureCrossfallAndRoundTrip();
    TestLiveMatchDriftAndProjectRestore();
    TestNativeCaptureAndRestoreGuards();
    TestNameCollisionsAndRecentlyCleared();
    TestNamedUpdates();
    TestMalformedShelfRejectedAtomically();
    puts("ALL saved_roads_test checks passed");
    return 0;
}
