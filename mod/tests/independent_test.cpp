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
    assert(FirstFreeSlot(p) == 3 && FirstFreeSlot(Design(p)) == 3);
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
int main() {
    ManyElements();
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
    for (size_t ring : {mesh.pts.size(), size_t(0)}) {
        mesh.ring = ring;
        const auto shown = Design(roundTrip(strip));
        assert(shown.f[0].ring == ring && shown.f[0].tri == mesh.tri && shown.f[0].shapedPad);
        double y;
        assert(!stake::PadTop(shown.f[0], 3, 2.2, &y));
    }
    auto text = Encode(strip);
    text.replace(text.find("t 0 1 4"), 7, "t 0 1 99999");
    malformed(text);
    copy = strip; copy.features[0].tri[0][2] = 2; rejected(copy);
    copy = strip; copy.features[0].ring = 3; rejected(copy);
    copy = strip; copy.features[0].pts[4].z = -1; rejected(copy);
    puts("PASS explicit strip perimeter, concavity, neighbouring faces and bad indices");
}
