// Standalone project round trips, validation and projection into the map.
#include "../src/independent_fork.h"
#include <cassert>
#include <cstdio>

using independent::Project;
static stake::P point(Project& p, double x, double z, double y = 0) {
    return {x, z, y, 0, p.nextId++};
}
static void rejected(const Project& p) {
    std::string err;
    assert(!Validate(p, &err) && !err.empty() && Encode(p).empty());
}
static void malformed(const std::string& text) {
    Project before;
    before.nextId = 77;
    std::string err;
    assert(!Decode(text, &before, &err) && !err.empty());
    assert(before.nextId == 77 && before.features.empty());
}
static Project roundTrip(const Project& p) {
    const auto text = Encode(p);
    Project q;
    assert(!text.empty() && Decode(text, &q) && text == Encode(q));
    return q;
}
static void ManyElements() {
    Project p;
    for (int i = 0; i < 72; ++i) {
        assert(FirstFreeSlot(p) == i);
        auto& f = p.Create(i, true);
        f.pts = {point(p, i, 0)};
        assert(ProjectVersion(p) == (i < 8 ? 3 : 4));
    }
    const auto oldId = p.features[65].elementId;
    p.features.erase(p.features.begin()+3);
    assert(FirstFreeSlot(p) == 3 && independent::FirstFreeSlot(Design(p)) == 3);
    assert(p.features[64].area == 65 && p.features[64].elementId == oldId);
    auto& replacement = p.Create(FirstFreeSlot(p), false);
    replacement.pts = {point(p,0,0)};
    assert(replacement.elementId == 73 && replacement.area == 3);
    auto copy = roundTrip(p);
    assert(copy.features[64].elementId == oldId && FirstFreeSlot(copy) == 72);
    copy.features.back().area = 65;
    rejected(copy);

    // Only two elements, but neither slot fits a legacy colour or bit mask.
    // Loading, allocating and fitting a fork must scale with the actual count.
    Project sparse;
    auto& main = sparse.Create(65, false);
    main.pts = {point(sparse,-40,0,10),point(sparse,0,0,10),point(sparse,40,0,10)};
    const int high = (std::numeric_limits<int>::max)();
    auto& branch = sparse.Create(high, false);
    branch.pts = {point(sparse,0,0,10),point(sparse,0,45,6)};
    sparse.forks.push_back({2,4});
    auto text = Encode(sparse);
    unsigned version = 0;
    assert(Decode(text,&copy,nullptr,&version) && version == 4);
    assert(FirstFreeSlot(copy) == 0 && copy.features.back().area == high);
    junction::Fork fit;
    assert(FitFork(copy,copy.forks.front(),{},&fit));
    assert(fit.branch.surface.area == high && fit.main.surface.area == 65);
    text.replace(0,11,"SDPROJECT 3");
    malformed(text);
    malformed("SDPROJECT 4 3 3 999999999999999999 end");
    malformed("SDPROJECT 4 2 2 1 pad 1 2147483648 0 1 0 0 \"\" p 1 0 1 2 0 -1 -1 -1 forks 0 end");
    puts("PASS dynamic elements, sparse display slots, v4 fork reload and slot reuse");
}
static void PadConnections() {
    Project p;
    // Two entrances share a yard. The authored heights remain independent.
    p.Create(17, false).pts = {point(p,0,0,11),point(p,30,0,11),point(p,60,0,11)};
    p.Create(65, true).pts = {point(p,-20,-20,10),point(p,0,-20,10),
                              point(p,0,20,10),point(p,-20,20,10)};
    p.Create(1, false).pts = {point(p,-80,0,10),point(p,-20,0,10)};
    assert(ProjectVersion(p) == 4 && roundTrip(p).pads.empty());
    p.pads = {{1,2},{9,2,20,.15}};
    std::swap(p.features[0],p.features[1]);
    auto copy = roundTrip(p);
    assert(ProjectVersion(copy) == 5 && copy.pads.size() == 2);
    assert(copy.pads[1].length == 20 && copy.pads[1].gradeLimit == .15);
    for (size_t i = 0; i < copy.pads.size(); ++i) {
        independent::PadRef r;
        const auto& link = copy.pads[i];
        assert(ResolvePad(copy,link,r) && r.pad == 0 && r.road == i+1 && r.atEnd == (i == 1));
        junction::PadTransition fit;
        assert(FitPad(copy,link,{},&fit));
        double y;
        assert(fit.Height(i ? -20 : 0,0,&y) && std::abs(y-10) < 1e-6);
    }
    assert(copy.features[1].pts.front().y == 11 && !copy.features[0].shapedPad);
    copy.features[1].pts.front().x = -1;
    assert(Validate(copy)); // An endpoint can also lie inside a pad.
    copy.features[1].pts.front().x = .1;
    rejected(copy);
    copy = p; copy.pads[0].tip = 2; rejected(copy); // interior road point
    copy = p; copy.pads[0].pad = 1; rejected(copy); // other element is a road
    copy = p; copy.pads[0].pad = 65; rejected(copy); // slot is not an ID
    copy = p; copy.pads[0].gradeLimit = 0; rejected(copy);
    copy = p; copy.pads[0].length = -1; rejected(copy);
    copy = p; copy.pads[0].length = INFINITY; rejected(copy);
    copy = p; copy.pads.push_back(copy.pads.front()); rejected(copy);
    copy = p; copy.features[1].closed = true; rejected(copy);
    copy = p; copy.features[0].pts.resize(2); rejected(copy);
    copy = p;
    copy.Create(2, false).pts = {point(copy,30,0,11),point(copy,30,50,11)};
    copy.forks.push_back({2,10});
    rejected(copy); // through road is already joined to the yard
    copy.pads.erase(copy.pads.begin());
    assert(roundTrip(copy).forks.size() == 1);
    copy.pads.clear();
    assert(ProjectVersion(copy) == 4);
    const auto text = Encode(p);
    const auto header = text.substr(0,text.find("pads "));
    malformed(header + "end\n");
    malformed(header + "pads 0\nend\n");
    malformed(header + "pads 1\njoin 1 2 0\nend\n");
    malformed(header + "pads 1\njoin -1 2 0 .2\nend\n");
    malformed(header + "pads 4294967295\nend\n");
    malformed("SDPROJECT 4" + text.substr(11));
    puts("PASS v5 road and pad identities, shared yard, fitting, invalid links and version fallback");
}
static void SavedRamps() {
    Project p;
    auto& f = p.Create(65,false);
    f.pts={point(p,0,0,1),point(p,10,0,2),point(p,20,0,3)};
    p.ramps.push_back({65,3,1,-10,"",false,{{3,20,0,3},{2,10,0,2},{1,0,0,1}}});
    auto saved = Encode(p);
    assert(ProjectVersion(p)==8 && saved.find("ramps 1\n")!=std::string::npos);
    auto copy=roundTrip(p);
    assert(copy.ramps.size()==1 && copy.ramps[0].label.find("R01")!=std::string::npos);
    assert(stretches::NextFrom(copy.ramps,65)==1);
    saved.replace(saved.find("rp 2"),4,"rp 9");
    malformed(saved);
    f.area=99;
    RefreshRamps(p);
    assert(stretches::NextFrom(p.ramps,99)==1 && !stretches::NextFrom(p.ramps,65));
    f.pts[1].y=2.001;
    RefreshRamps(p);
    assert(roundTrip(p).ramps[0].edited && !stretches::NextFrom(p.ramps,99));
    f.pts.pop_back();
    RefreshRamps(p);
    assert(p.ramps.empty() && ProjectVersion(p)==4);
    puts("PASS project ramp reload, stale IDs, slot reassignment, edit history and pruning");
}

// #57: a pad's drawn outline is saved as format 9 (the pad's loop flag), read back, and refused on roads and strips
static void DrawnOutlinePads() {
    Project p;
    auto& pad = p.Create(0, true);
    for (auto [x, z] : {std::pair{0., 0.}, {20., 0.}, {20., 10.}, {10., 10.}, {10., 20.}, {0., 20.}}) pad.pts.push_back(point(p, x, z, 5));
    const auto hull = Encode(p);
    assert(hull.starts_with("SDPROJECT 3 "));
    p.features[0].drawnOutline = true;
    const auto drawn = Encode(p);
    assert(drawn.starts_with("SDPROJECT 9 ") && drawn.find("pad 1 0 1 6 ") != std::string::npos);
    auto q = roundTrip(p);
    assert(q.features[0].drawnOutline && !q.features[0].closed);
    const auto design = independent::Design(q);
    assert(design.f[0].ring == 6 && design.f[0].tri.size() == 4 && !design.f[0].outlineCrossed);
    Project old;
    assert(Decode(hull, &old) && !old.features[0].drawnOutline && !old.features[0].closed);
    auto& road = p.Create(1, false);
    road.pts = {point(p, 50, 0), point(p, 60, 0)};
    road.drawnOutline = true;
    rejected(p);
    p.features.pop_back();
    // #57: inside points: the outline count is saved in ring as format 10, and refused on hull pads and older formats
    p.features[0].pts.push_back(point(p, 5, 5, 7));
    p.features[0].ring = 6;
    const auto inside = Encode(p);
    assert(inside.starts_with("SDPROJECT 10 ") && inside.find("pad 1 0 1 7 6 ") != std::string::npos);
    auto r = roundTrip(p);
    assert(r.features[0].ring == 6 && r.features[0].drawnOutline);
    const auto d = independent::Design(r);
    double y;
    assert(d.f[0].ring == 6 && d.f[0].tri.size() == 6 && stake::PadTop(d.f[0], 5, 5, &y) && std::fabs(y - 7) < 1e-9);
    Project v9;
    assert(!Decode("SDPROJECT 9" + inside.substr(12), &v9));
    p.features[0].ring = 7;                              // an outline count that is every point
    rejected(p);
    p.features[0].ring = 6; p.features[0].drawnOutline = false;   // a hull pad remembers its drawn outline
    assert(roundTrip(p).features[0].ring == 6);
}
static void TrimProjectPads() {
    Project p;
    auto& pad = p.Create(17, true);
    pad.pts = {point(p,0,0,5), point(p,4,0,5), point(p,4,4,5), point(p,0,4,5), point(p,20,2,5)};
    const auto original = Encode(p);
    const auto whole = Design(p);
    double y;
    assert(stake::PadTop(whole.f[0],10,2,&y));
    stake::g_padMaxEdge = 6;
    const auto trimmed = Design(roundTrip(p));
    const auto& f = trimmed.f[0];
    assert(stake::Trimmed(f) && f.tri.size() == 2 && f.cut.size() == 1);
    assert(stake::PadTop(f,2,2,&y) && std::abs(y-5)<1e-6);
    assert(!stake::PadTop(f,10,2,&y));
    assert(Encode(p) == original);
    stake::g_padMaxEdge = 2; // no triangles would survive: same fallback as stakes
    assert(Design(p).f[0].tri == whole.f[0].tri);
    stake::g_padMaxEdge = 0;
    const auto restored = Design(p);
    assert(restored.f[0].tri == whole.f[0].tri && stake::PadTop(restored.f[0],10,2,&y));
    puts("PASS project pad trimming, height footprint, fallback and restoration");
}

int main() {
    SavedRamps();
    TrimProjectPads();
    DrawnOutlinePads();
    puts("PASS drawn outline pads: format 9, round trip, roads refused");
    ManyElements();
    PadConnections();
    {
        stake::Feature tiny;
        tiny.pts = {{0,0,1},{.01,0,1},{1,0,1}};
        auto radius = [](const stake::P&) { return 15.; };
        assert(align::Build(tiny, 0, radius, 5).pts.size() == 2);
        const auto path = align::Build(tiny, 0, radius, 5, 2, {}, {}, independent::kTolerance);
        assert(path.pts.size() == 3 && path.pts[1].x == .01);
    }
    Project p;
    assert(roundTrip(p).features.empty());
    auto& road = p.Create(4, false);
    road.name = "Black road \"access\" \\ west";
    road.pts = {point(p, 4, -4, 9.871234567891234), point(p, 0, -10), point(p, 4.005, -4)};
    road.closed = true;
    auto& q = road.pts.front();
    q.r = 12.189346; q.b = 6.31159; q.grade = 5.00023; q.gradeRadius = 45.338;
    auto& pad = p.Create(1, true);
    pad.pts = {point(p,4,-4,9.871234567891234)};
    assert(Design(roundTrip(p)).f[1].pts.size() == 1);
    pad.pts.push_back(point(p,0,-10));
    assert(Design(roundTrip(p)).f[1].pts.size() == 2);
    pad.pts.push_back(point(p,15,-10));
    pad.pts.push_back(point(p,0,10));
    auto copy = roundTrip(p);
    const auto& a = copy.features.front().pts.front();
    assert(a.y == p.features[0].pts.front().y && a.y == copy.features[1].pts.front().y);
    assert(a.r == 12.189346 && a.b == 6.31159 && a.grade == 5.00023 && a.gradeRadius == 45.338);
    assert(copy.nextId == p.nextId && copy.features[0].closed && copy.features[0].name == p.features[0].name);
    const auto d = Design(copy);
    assert(d.f[0].area == 4 && d.f[0].pts[1].x == 0 && d.f[0].pts[2].x == 4.005);
    assert(d.f[1].name == "P02 Pad" && d.f[1].shapedPad && d.f[1].ring == 3);
    assert(d.f[1].pts.back().idx == 0 && d.f[1].pts.back().n == 1 && d.f[1].pts.back().id == pad.pts[0].id);
    assert(!copy.features[1].shapedPad && copy.features[1].pts[0].id == pad.pts[0].id);
    puts("PASS exact snaps across features, authoring order, double precision and display-only pad shaping");

    assert(d.f[0].Code() == "R01" && d.f[0].name.starts_with("R01 Black road"));
    copy = p;
    std::swap(copy.features[0].area,copy.features[1].area);
    std::swap(copy.features[0],copy.features[1]);
    copy.features[0].name = copy.features[1].name = "West";
    auto swapped = Design(roundTrip(copy));
    assert(swapped.f[0].name == "P02 West" && swapped.f[1].name == "R01 West");
    copy = p; copy.features[1].elementId = 1; rejected(copy);
    copy = p; copy.features[1].elementId = 0; rejected(copy);
    copy = p; copy.nextElementId = 2; rejected(copy);
    const std::string old = "4 2\nroad 7 0 2 0 0 \"\"\np 1 0 0 1 0 -1 -1 -1\np 2 1 0 1 0 -1 -1 -1\npad 3 0 1 0 0 \"Yard\"\np 3 0 0 1 0 -1 -1 -1\n";
    Project migrated;
    unsigned version = 0;
    assert(Decode("SDPROJECT 1 " + old + "end\n", &migrated, nullptr, &version) && version == 1);
    assert(Decode(Encode(migrated), &migrated, nullptr, &version) && version == 3);
    assert(migrated.nextElementId == 3 && Design(roundTrip(migrated)).f[1].name == "P02 Yard");
    assert(Decode("SDPROJECT 2 6 2\nroad 0 0 3 0 0 \"\"\np 1 0 0 1 0 -1 -1 -1\np 2 1 0 1 0 -1 -1 -1\np 3 2 0 1 0 -1 -1 -1\nroad 4 0 2 0 0 \"\"\np 4 1 0 1 0 -1 -1 -1\np 5 1 1 1 0 -1 -1 -1\nforks 1\nfork 2 4 0 0 .2\nend\n",&migrated));
    assert(roundTrip(migrated).forks[0].main == 2 && migrated.features[1].Code() == "R02");
    puts("PASS v1/v2 migration, forks, duplicate names, slot changes and stable element IDs");
    Project large;
    large.Create(0, false);
    for (int i = 0; i < 600; ++i) large.features[0].pts.push_back(point(large, i * 0.03, 0));
    assert(roundTrip(large).features.front().pts.size() == 600);
    copy = p; copy.nextId--; rejected(copy);
    copy = p; copy.nextId = 0; rejected(copy);
    copy = p; copy.features[1].pts[0].id = p.features[0].pts[0].id; rejected(copy);
    copy = p; copy.features[1].closed = true; rejected(copy);
    copy = p; copy.features[0].pts.resize(2); rejected(copy);
    copy = p; copy.features[1].area = 4; rejected(copy);
    copy = p; copy.features[1].area = -1; rejected(copy);
    copy = p; copy.features[1].pts[0].id = 0; rejected(copy);
    copy = p; copy.features[1].pts.push_back(point(copy, 4 - 0.000004,-4,100)); rejected(copy);
    copy = p; copy.features[0].pts[0].z = NAN; rejected(copy);
    copy = p; copy.features[0].pts[0].b = INFINITY; rejected(copy);
    copy = p; copy.features[0].pts[0].b = bank::kMaxBankPct;
    assert(roundTrip(copy).features[0].pts[0].b == bank::kMaxBankPct);
    copy.features[0].pts[0].b += 0.001; rejected(copy);
    copy = p; copy.features[0].pts[0].grade = -2; rejected(copy);
    const auto encoded = Encode(p);
    malformed(encoded.substr(0, encoded.size()-2));
    malformed(encoded.substr(0, encoded.size()/2));
    malformed(encoded + "more");
    malformed("SDPROJECT 2 1 0 end");
    malformed("SDPROJECT 1 -1 0 end");
    malformed("SDPROJECT 1 4294967296 0 end");
    malformed("SDPROJECT 1 3 1 pad 0 0 1 0 0 \"\" p 1 0 1 2 0 nan -1 -1 end");
    malformed("SDPROJECT 1 3 1 road 0 0 4294967295 0 0 \"\" end");
    puts("PASS more than 256 points, stale or duplicate IDs, bad geometry and transactional failures");

    Project strip;
    auto& mesh = strip.Create(2, true);
    mesh.pts = {point(strip, 0, 0),point(strip, 5, 0),point(strip, 8, 1),
                point(strip, 7, 3),point(strip, 5, 2),point(strip, 0, 2)};
    assert(road_strip::Mesh(&mesh, nullptr));
    stake::g_padMaxEdge = 4;
    for (size_t ring : {mesh.pts.size(), size_t(0)}) {
        mesh.ring = ring;
        const auto shown = Design(roundTrip(strip));
        assert(shown.f[0].ring == ring && shown.f[0].tri == mesh.tri && shown.f[0].shapedPad);
        double y;
        assert(!stake::PadTop(shown.f[0], 3, 2.2, &y));
    }
    stake::g_padMaxEdge = 0;
    copy = strip;
    copy.Create(0,false).pts = {point(copy,1,1),point(copy,-29,1)};
    copy.pads.push_back({copy.features[1].pts[0].id,copy.features[0].elementId});
    rejected(copy); // A strip has an explicit mesh and cannot serve as a yard.
    auto text = Encode(strip);
    text.replace(text.find("t 0 1 4"), 7, "t 0 1 99999");
    malformed(text);
    copy = strip; copy.features[0].tri[0][2] = 2; rejected(copy);
    copy = strip; copy.features[0].ring = 3; rejected(copy);
    copy = strip; copy.features[0].pts[4].z = -1; rejected(copy);
    puts("PASS explicit strip perimeter, concavity, neighbouring faces and bad indices");
}
