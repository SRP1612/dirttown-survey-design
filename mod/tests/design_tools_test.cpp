// design_tools_test.cpp - the road / pad builders, free colour, snaps and placement locks (src/design_tools.h)
#include "../src/design_tools.h"
#include <cstdio>

static int g_fail = 0, g_n = 0;
#define CHECK(c) do { g_n++; if (!(c)) { g_fail++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static bool Near(double a, double b, double tol = 1e-6) { return std::fabs(a - b) <= tol; }

using namespace dtools;

// sticks: Red road along z = 0 (x 0, 20, 40 at 10, 11, 12 m), Blue road along z = 20 (x 0, 40 at 9 m)
static stake::Design World() {
    stake::Design d;
    d.f.push_back({"Red road", false, {{0, 0, 10, 1, 1}, {20, 0, 11, 2, 2}, {40, 0, 12, 3, 3}}, 0});
    d.f.push_back({"Blue road", false, {{0, 20, 9, 1, 1}, {40, 20, 9, 2, 2}}, 1});
    return d;
}
static bool Ground(double x, double, double* y) { *y = 5 + 0.1 * x; return true; }

static const SnapCandidate* Find(const std::vector<SnapCandidate>& v, SnapKind k) {
    for (auto& s : v) if (s.kind == k) return &s;
    return nullptr;
}
static SnapCtx Ctx(const stake::Design& d) {
    SnapCtx c; c.design = &d; c.colour = 2; c.roadHalf = 4; c.reach = 3; c.ground = Ground;
    return c;
}

static void TestColour() {
    stake::Design d;
    CHECK(FirstFreeColour(d) == 0);
    d = World();
    std::string why;
    CHECK(FirstFreeColour(d) == 2);                                  // Red and Blue used: Yellow
    CHECK(FirstFreeColour(d, 5) == 5);                               // override
    CHECK(FirstFreeColour(d, 1, 0, &why) == -1 && why.find("Blue") == 0 && why.find("already") != std::string::npos);
    CHECK(FirstFreeColour(d, 3, 1u << 3, &why) == -1 && why.find("locked") != std::string::npos);
    CHECK(FirstFreeColour(d, -1, 1u << 2) == 3);                      // Yellow locked: next free
    CHECK(FirstFreeColour(d, 9, 0, &why) == -1);
    // all eight in use: a clear message naming them
    stake::Design full;
    for (int a = 0; a < 8; a++) full.f.push_back({"x", false, {{double(a), 0, 1, 1, 1}}, a});
    CHECK(FirstFreeColour(full, -1, 0, &why) == -1);
    CHECK(why.find("All 8 colours are in use") == 0 && why.find("Red") != std::string::npos && why.find("Cyan") != std::string::npos);
    {   // S&D allocates the lowest free slot and extends only open roads.
        stake::Design project;
        for (int a = 0; a < 65; ++a) {
            auto& f = project.f.emplace_back();
            f.area = a; f.elementId = uint32_t(a + 1);
            f.pts = {{double(a), 0, 1, 1, f.elementId}};
        }
        CHECK(FirstFreeColour(project, -1, 0, &why, true) == 65);
        const auto target = ResolveColour(project, 64, true, 0, &why, true);
        CHECK(target.area == 64 && target.extend);
        CHECK(ResolveColour(project, 64, false, 0, &why, true).area == -1);
        project.f.back().closed = true;
        CHECK(ResolveColour(project, 64, true, 0, &why, true).area == -1);
        project.f.back().closed = false; project.f.back().pad = true;
        CHECK(ResolveColour(project, 64, true, 0, &why, true).area == -1);
        project.f.erase(project.f.begin() + 1);
        CHECK(FirstFreeColour(project, -1, 0xFFu, &why, true) == 1);
        CHECK(PlantLabel(64, true, 3, true, true) == "Extend S&D road (3)");
    }
    // every free colour locked
    CHECK(FirstFreeColour(d, -1, 0xFFu, &why) == -1 && why.find("locked") != std::string::npos);
    // a colour with a feature of no sticks counts as free
    stake::Design e; e.f.push_back({"Red road", false, {}, 0});
    CHECK(FirstFreeColour(e) == 0);
    // continuing a road: an existing road colour; a pad can't be continued, a pad tool can't draw into a used colour
    Target t = ResolveColour(d, 0, true, 0, &why);
    CHECK(t.area == 0 && t.extend);
    t = ResolveColour(d, -1, true, 0, &why); CHECK(t.area == 2 && !t.extend);
    t = ResolveColour(d, 0, false, 0, &why); CHECK(t.area == -1 && why.find("pad") != std::string::npos);
    stake::Design padw; padw.f.push_back({"Green pad", true, {{0, 0, 1, 1, 1}, {5, 0, 1, 2, 2}, {5, 5, 1, 3, 3}}, 3});
    t = ResolveColour(padw, 3, true, 0, &why); CHECK(t.area == -1 && why.find("is a pad") != std::string::npos);
    t = ResolveColour(d, 0, true, 1u << 0, &why); CHECK(t.area == -1 && why.find("locked") != std::string::npos);
    PlantPoint end{}; CHECK(RoadEnd(d, 0, &end) && Near(end.x, 40) && Near(end.y, 12) && !RoadEnd(d, 4, &end));
    CHECK(PlantLabel(3, false, 4) == "New Green pad (4)" && PlantLabel(0, true, 5) == "New Red road (5)" && PlantLabel(0, true, 3, true) == "Extend Red road (3)");
}

static void TestPlacement() {
    {
        PlantPoint prev{0, 0, 6.853};
        const auto raw = Place(&prev, 10, 0, 6.949, Locks(), Ground);
        const auto draft = NativeReadout(raw, &prev, true), extending = NativeReadout(raw, &prev, false);
        CHECK(Near(raw.y, 6.949) && Near(draft.y, 6.94) && Near(draft.cutFill, raw.ground - 6.94));
        CHECK(Near(draft.grade, .8, 1e-5) && Near(extending.grade, .87, 1e-5));
        CHECK(Near(NativeMark(-6.853), -6.86) && Near(NativeMark(-6.949), -6.94));
        CHECK(!NativeReadout(Place(nullptr, 1, 1, 4.017, {}), nullptr, false).haveFrom);
    }
    PlantPoint from{0, 0, 10};
    Placement p = Place(&from, 30, -40, 12, Locks(), Ground);            // 3-4-5: 50 m north-east
    CHECK(Near(p.length, 50) && Near(p.grade, 4) && Near(p.bearing, Deg(std::atan2(30, 40))));
    CHECK(p.haveGround && Near(p.ground, 8) && Near(p.cutFill, 8 - 12));                // design 4 m above the ground: fill
    Locks lk; lk.length = true; lk.lengthM = 25;
    p = Place(&from, 30, -40, 12, lk, Ground);                              // same direction, 25 m
    CHECK(Near(p.length, 25) && Near(p.x, 15) && Near(p.z, -20) && p.moved && Near(p.grade, 8));
    lk = Locks(); lk.bearing = true; lk.bearingDeg = 90;                    // due east: keep the cursor's distance along it
    p = Place(&from, 30, -40, 12, lk, Ground);
    CHECK(Near(p.x, 30) && Near(p.z, 0) && Near(p.bearing, 90) && Near(p.length, 30));
    lk.length = true; lk.lengthM = 12;
    p = Place(&from, 30, -40, 12, lk, Ground);
    CHECK(Near(p.x, 12) && Near(p.z, 0) && Near(p.length, 12));
    lk = Locks(); lk.grade = true; lk.gradePct = -5;                         // grade lock sets the height
    p = Place(&from, 30, -40, 99, lk, Ground);
    CHECK(Near(p.y, 10 - 2.5) && Near(p.grade, -5));
    lk.elev = true; lk.elevM = 20;                                          // elevation wins over grade
    p = Place(&from, 30, -40, 99, lk, Ground);
    CHECK(Near(p.y, 20) && Near(p.grade, 20.0));
    // the first point: only the elevation can be locked
    lk = Locks(); lk.elev = true; lk.elevM = 7; lk.length = true; lk.lengthM = 3;
    p = Place(nullptr, 5, 5, 99, lk, Ground);
    CHECK(!p.haveFrom && Near(p.y, 7) && Near(p.x, 5) && Near(p.length, 0));
    CHECK(Locks().Any() == false && lk.Any());
    // no ground function: no cut / fill
    p = Place(&from, 1, 1, 10, Locks()); CHECK(!p.haveGround);
}

static void TestRoad() {
    const std::vector<gap::Pt> none;
    // 3 points apart: fine; one inside the gap of the previous one: refused with the point number
    std::vector<PlantPoint> r = {{0, 0, 10}, {10, 0, 10.5}, {20, 5, 11}};
    Built b = BuildRoad(r, 0, 0.5, none);
    CHECK(b.ok && b.pts.size() == 3);
    r.push_back({20.2, 5.1, 11});
    b = BuildRoad(r, 0, 0.5, none);
    CHECK(!b.ok && b.why.find("Point 4") == 0 && b.why.find("already placed") != std::string::npos);
    CHECK(!BuildRoad({{0, 0, 1}}, 0, 0.5).ok);                              // one point is not a road
    CHECK(BuildRoad({{0, 0, 1}}, 4, 0.5).ok);                               // ... but continuing a road may add one
    std::vector<gap::Pt> st = {{10, 0.3}};
    b = BuildRoad(r, 0, 0.5, st); CHECK(!b.ok && b.why.find("existing stick") != std::string::npos);
    // 256 sticks a colour
    std::vector<PlantPoint> many;
    for (int i = 0; i < 20; i++) many.push_back({double(i) * 2, 0, 1});
    CHECK(BuildRoad(many, 236, 0.5).ok);
    b = BuildRoad(many, 237, 0.5); CHECK(!b.ok && b.why.find("256") != std::string::npos);
    CHECK(RoadPointWhy(none, many, 236, 0.5, 100, 100).find("256") != std::string::npos);
    CHECK(RoadPointWhy(none, many, 0, 0.5, 100, 100).empty());
    CHECK(!RoadPointWhy(none, many, 0, 0.5, 2.1, 0).empty());              // 0.1 m from a drawn point
    std::vector<PlantPoint> nan = {{0, 0, 1}, {5, 0, kNaN}};
    CHECK(!BuildRoad(nan, 0, 0.5).ok);

    // insert a point on a segment
    std::vector<PlantPoint> line = {{0, 0, 10}, {20, 0, 12}, {40, 10, 12}};
    std::string why;
    int at = InsertOnLine(&line, 10, 3, 0.5, &why);
    CHECK(at == 1 && line.size() == 4 && Near(line[1].x, 10) && Near(line[1].z, 0) && Near(line[1].y, 11));
    at = InsertOnLine(&line, 0.2, 1, 0.5, &why);                            // on top of the first stick
    CHECK(at == -1 && line.size() == 4 && !why.empty());
    at = InsertOnLine(&line, 30, 1, 0.5, &why, 253);                        // 253 + 4 + 1 > 256
    CHECK(at == -1 && why.find("256") != std::string::npos);
    std::vector<PlantPoint> one = {{0, 0, 1}};
    CHECK(InsertOnLine(&one, 1, 1, 0.5, &why) == -1);

    // reverse, match, even grade
    std::vector<PlantPoint> rv = {{0, 0, 1}, {10, 0, 2}, {20, 0, 5}};
    Reverse(&rv); CHECK(Near(rv[0].x, 20) && Near(rv[2].x, 0) && Near(rv[0].y, 5));
    MatchElevation(&rv, 1, 9); CHECK(Near(rv[1].y, 9));
    MatchElevation(&rv, 10, 9);                                              // out of range: nothing
    EvenGrade(&rv); CHECK(Near(rv[1].y, 3) && Near(rv[0].y, 5) && Near(rv[2].y, 1));

    // parallel offset: a road going north has its left on the west
    std::vector<PlantPoint> north = {{0, 0, 10}, {0, -20, 11}, {0, -40, 12}};
    auto ring = ParallelOffset({{0,0,0},{20,0,0},{20,20,0},{0,20,0}}, 2, 0.5, true);
    CHECK(ring.ok && ring.pts.size() == 4 && Near(ring.pts[0].x, -2) && Near(ring.pts[0].z, -2));
    b = ParallelOffset(north, 6, 0.5);
    CHECK(b.ok && b.pts.size() == 3 && Near(b.pts[0].x, -6) && Near(b.pts[1].x, -6) && Near(b.pts[2].z, -40) && Near(b.pts[1].y, 11));
    b = ParallelOffset(north, -6, 0.5);
    CHECK(b.ok && Near(b.pts[0].x, 6));
    // a right-angle bend: the mitred corner is offset by `off` from both legs
    std::vector<PlantPoint> bend = {{0, 0, 1}, {20, 0, 1}, {20, -20, 1}};   // east then north
    b = ParallelOffset(bend, 4, 0.5);                                       // left of the travel: north of the first leg, west of the second
    CHECK(b.ok && Near(b.pts[0].z, -4) && Near(b.pts[1].x, 16) && Near(b.pts[1].z, -4) && Near(b.pts[2].x, 16));
    CHECK(!ParallelOffset(north, 0.1, 0.5).ok);                              // smaller than the gap
    CHECK(!ParallelOffset({{0, 0, 1}}, 5, 0.5).ok);
    b = ParallelOffset({{0, 0, 1}, {0, 0, 1}, {0, 0, 1}}, 5, 5, true);     // W6-9: a loop says it needs 3 sticks
    CHECK(!b.ok && b.why.find("a loop needs 3") != std::string::npos);
    CHECK(ParallelOffset({{0, 0, 1}, {1, 0, 1}}, 5, 5).why.find("under 2 sticks") != std::string::npos);
    // a tight inside bend collapses points within the gap of the one before
    std::vector<PlantPoint> tight = {{0, 0, 1}, {1, 0, 1}, {1.2, 0.8, 1}, {1.2, 1.6, 1}};
    b = ParallelOffset(tight, 3, 0.5);
    CHECK(!b.ok || b.pts.size() <= tight.size());
}

static void TestPad() {
    const std::vector<gap::Pt> none;
    // two opposite corners, axis-aligned: 4 sticks round the outline
    const std::vector<PlantPoint> rc = PadRect({0, 0, 0}, {10, -6, 0});
    CHECK(rc.size() == 4);
    CHECK(Near(rc[0].x, 0) && Near(rc[0].z, 0) && Near(rc[2].x, 10) && Near(rc[2].z, -6));
    CHECK(Near(rc[1].x, 0) && Near(rc[1].z, -6) && Near(rc[3].x, 10) && Near(rc[3].z, 0));
    CHECK(Near(PolyArea(rc), 60));
    // level from the first point
    PadElev e; e.mode = PadMode::Level; e.y0 = 8.5;
    Built b = BuildPad(rc, e, 0.5, none);
    CHECK(b.ok && b.pts.size() == 4 && Near(b.pts[0].y, 8.5) && Near(b.pts[2].y, 8.5) && Near(b.area, 60) && b.note.empty());
    // sloped: 10 % rising east (bearing 90) from the first corner
    e.mode = PadMode::Slope; e.y0 = 10; e.ox = 0; e.oz = 0; e.gradePct = 10; e.dirDeg = 90;
    b = BuildPad(rc, e, 0.5, none);
    CHECK(b.ok && Near(b.pts[0].y, 10) && Near(b.pts[1].y, 10) && Near(b.pts[2].y, 11) && Near(b.pts[3].y, 11));
    e.dirDeg = 0; e.gradePct = -5;                                         // falling north (5 % downhill to the north)
    b = BuildPad(rc, e, 0.5, none);
    CHECK(b.ok && Near(b.pts[1].y, 10 - 0.05 * 6) && Near(b.pts[0].y, 10));
    // offset from an existing design height
    e.mode = PadMode::Offset; e.offset = 0.5;
    e.designAt = [](double x, double, double* y) { *y = 20 + x; return true; };
    b = BuildPad(rc, e, 0.5, none);
    CHECK(b.ok && Near(b.pts[0].y, 20.5) && Near(b.pts[2].y, 30.5));
    e.designAt = [](double x, double, double* y) { if (x > 5) return false; *y = 3; return true; };
    b = BuildPad(rc, e, 0.5, none);
    CHECK(!b.ok && b.why.find("No existing design under corner") == 0);
    CHECK(std::string(PadModeName(PadMode::Slope)) == "sloped");
    // a rotated rectangle (sides along bearing 45)
    const std::vector<PlantPoint> rr = PadRect({0, 0, 0}, {10, 0, 0}, 45);
    CHECK(Near(PolyArea(rr), 50, 1e-6));                                    // a 7.07 x 7.07 square
    // too small
    e.mode = PadMode::Level; e.y0 = 1;
    b = BuildPad(PadRect({0, 0, 0}, {0.2, 0.2, 0}), e, 0.5, none);
    CHECK(!b.ok && b.why.find("Corner") == 0);
    b = BuildPad(PadRect({0, 0, 0}, {10, 0, 0}), e, 0.5, none);              // a line: no area (and corners on top of each other)
    CHECK(!b.ok);
    // existing stick near a corner
    std::vector<gap::Pt> st = {{10, -6.2}};
    b = BuildPad(rc, e, 0.5, st); CHECK(!b.ok && b.why.find("Corner 3") == 0);
    // freeform: a triangle, a concave arrow, a bow-tie, two points
    std::vector<PlantPoint> tri = {{0, 0, 0}, {10, 0, 0}, {5, -8, 0}};
    b = BuildPad(tri, e, 0.5, none); CHECK(b.ok && b.pts.size() == 3 && Near(b.area, 40) && b.note.empty());
    std::vector<PlantPoint> arrow = {{0, 0, 0}, {10, 0, 0}, {10, -10, 0}, {5, -4, 0}, {0, -10, 0}};
    b = BuildPad(arrow, e, 0.5, none); CHECK(b.ok && b.note.find("convex hull") != std::string::npos && !IsConvex(arrow));
    std::vector<PlantPoint> bow = {{0, 0, 0}, {10, -10, 0}, {10, 0, 0}, {0, -10, 0}};
    b = BuildPad(bow, e, 0.5, none); CHECK(!b.ok && b.why.find("cross") != std::string::npos);
    CHECK(!BuildPad({{0, 0, 0}, {5, 0, 0}}, e, 0.5, none).ok);
    CHECK(IsConvex(rc) && IsConvex(tri));
    std::vector<PlantPoint> line3 = {{0, 0, 0}, {5, 0, 0}, {10, 0, 0}};
    b = BuildPad(line3, e, 0.5, none); CHECK(!b.ok && b.why.find("no area") != std::string::npos);
}

static void TestSnaps() {
    {
        auto f = World().f[0]; f.pts[2].z = 20;
        auto open = RoadLine(f);
        CHECK(open.size() == 3);
        f.closed = true;
        auto closed = RoadLine(f);
        auto hit = NearestOnLine(closed, 20, 10);
        CHECK(closed.size() == 4 && hit.seg == 2 && Near(hit.x, 20) && Near(hit.z, 10));
    }
    {
        stake::Design loop;
        loop.f.push_back({"loop", false, {{0,0,0,1,1},{20,0,0,2,2},{20,20,0,3,3}}, 0});
        loop.f[0].closed = true;
        SnapCtx lc = Ctx(loop); lc.haveFrom = true; lc.from = {10,20,0};
        auto hits = FindSnaps(lc, 20, 20);
        auto stick = Find(hits, SnapKind::Stick);
        CHECK(stick && Near(stick->angleDeg, 45));
    }
    const stake::Design d = World();
    SnapCtx c = Ctx(d);
    // free only when snapping is off
    c.enabled = false;
    auto v = FindSnaps(c, 14, 1);
    CHECK(v.size() == 1 && v[0].kind == SnapKind::Free && v[0].valid && Near(v[0].y, 5 + 1.4));
    c.enabled = true;
    // the plain cursor point is always the last
    v = FindSnaps(c, 14, 1);
    CHECK(v.back().kind == SnapKind::Free);
    // centreline: height interpolated along the road
    const SnapCandidate* s = Find(v, SnapKind::Centreline);
    CHECK(s && Near(s->x, 14) && Near(s->z, 0) && Near(s->y, 10.7) && Near(s->dist, 1) && s->valid && s->area == 0);
    CHECK(v[0].kind == SnapKind::Centreline);                                // the nearest, best-ranked
    CHECK(s->label.find("Red road") == 0);
    // road edge: 4 m to either side of the centreline
    v = FindSnaps(c, 14, 4.5);
    s = Find(v, SnapKind::Edge);
    CHECK(s && Near(s->x, 14) && (Near(s->z, 4) || Near(s->z, -4)) && Near(s->y, 10.7) && s->label.find("edge") != std::string::npos);
    CHECK(!Find(v, SnapKind::Centreline));                                  // 4.5 m: out of reach
    // midpoint of a segment
    v = FindSnaps(c, 10, 2);
    s = Find(v, SnapKind::Midpoint);
    CHECK(s && Near(s->x, 10) && Near(s->z, 0) && Near(s->y, 10.5) && s->valid);
    CHECK(v[0].kind == SnapKind::Midpoint);                                  // beats the centreline at the same spot
    // an existing stick (the middle of the road): the target keeps the gap, beside the stick
    v = FindSnaps(c, 20.3, 1);
    s = Find(v, SnapKind::Stick);
    CHECK(s && s->valid && s->nudged && Near(std::hypot(s->x - 20, s->z - 0), 0.52, 1e-6) && Near(s->y, 11) && s->label == "Red road, stick 2");
    // a road end
    v = FindSnaps(c, 41, 0.5);
    s = Find(v, SnapKind::Endpoint);
    CHECK(s && s->valid && s->nudged && Near(s->y, 12) && s->label == "Red road, stick 3" && s->area == 0);
    CHECK(!Find(v, SnapKind::Stick));
    CHECK(v[0].kind == SnapKind::Endpoint);
    {   // Wave 7 D (DM-5): a colour hidden on the map gives no snaps; the gap still counts its sticks
        SnapCtx h = c; h.hidden = 1u << d.f[0].area;
        auto hv = FindSnaps(h, 20.2, 0.1);
        CHECK(!Find(hv, SnapKind::Stick) && !Find(hv, SnapKind::Centreline) && hv.back().kind == SnapKind::Free);
        CHECK(!hv.back().valid);                                             // the cursor point is still too near red 2
        h.hidden = 0; CHECK(Find(FindSnaps(h, 20.3, 1), SnapKind::Stick));
    }
    // a curve ring (from an alignment)
    std::vector<align::Alignment> al(1);
    al[0].area = 0; al[0].name = "Red road"; al[0].rings.push_back({{22, -8, 10.5}, 1, "own"});
    c.aligns = &al;
    v = FindSnaps(c, 22, -7);
    s = Find(v, SnapKind::Ring);
    CHECK(s && s->valid && Near(s->y, 10.5) && s->label.find("ring 1") != std::string::npos);
    {   // Hiding a project slot affects both its points and its alignment rings.
        auto expanded = d; expanded.f[0].area = 64; expanded.f[0].elementId = 7;
        auto rings = al; rings[0].area = 64;
        SnapCtx high = c; high.independent = true; high.colour = 0;
        high.design = &expanded; high.aligns = &rings;
        high.hidden.Set(0);
        auto hits = FindSnaps(high, 20.3, 1);
        const auto* point = Find(hits, SnapKind::Stick);
        CHECK(point && point->area == 64 && point->valid && point->x == 20);
        CHECK(Find(FindSnaps(high, 22, -7), SnapKind::Ring));
        high.hidden.Set(64);
        CHECK(!Find(FindSnaps(high, 20.3, 1), SnapKind::Stick));
        CHECK(!Find(FindSnaps(high, 22, -7), SnapKind::Ring));
    }
    {   // S&D points copy exact XYZ across colours, even at the game stick limit.
        SnapCtx own = c; own.independent = true; own.existing = kMaxSticks;
        auto snaps = FindSnaps(own, 41, 0.5);
        const auto* hit = Find(snaps, SnapKind::Endpoint);
        CHECK(hit && hit->valid && !hit->nudged && hit->x == 40 && hit->z == 0 && hit->y == 12);
        snaps = FindSnaps(own, 22, -7);
        hit = Find(snaps, SnapKind::Ring);
        CHECK(hit && hit->valid && !hit->nudged && hit->x == 22 && hit->z == -8 && hit->y == 10.5);
        own.road = false;
        snaps = FindSnaps(own, 20.3, 1);
        hit = Find(snaps, SnapKind::Stick);
        CHECK(hit && hit->valid && !hit->nudged && hit->x == 20 && hit->z == 0 && hit->y == 11);
        CHECK(FindSnaps(own, 20, 0).back().valid);
        own.colour = 0;
        CHECK(!FindSnaps(own, 20, 0).back().valid);
        const auto others = SpacingPoints(d, 2, true);
        CHECK(BuildRoad({{40,0,12},{40.1,0,12}}, kMaxSticks, 0.5, others, true).ok);
        CHECK(!BuildRoad({{40,0,12},{40,0,11}}, 0, 0.5, others, true).ok);
        CHECK(BuildPad({{40,0,12},{40.1,0,12},{40,3,12}}, {}, 0.5, others, true).ok);
    }
    c.aligns = nullptr;
    // perpendicular from the previous point, and the grid
    c.haveFrom = true; c.from = {12, 10, 8};
    v = FindSnaps(c, 12.3, 1.2);
    s = Find(v, SnapKind::Perpendicular);
    CHECK(s && Near(s->x, 12) && Near(s->z, 0) && Near(s->angleDeg, 90) && s->valid && Near(s->y, 10.6));
    CHECK(s && Near(s->gradePct, (10.6 - 8) / 10 * 100));
    // parallel to a road, from the previous point
    c.from = {5, 10, 8};
    v = FindSnaps(c, 25, 11);
    s = Find(v, SnapKind::Parallel);
    CHECK(s && Near(s->x, 25) && Near(s->z, 10) && Near(s->angleDeg, 0) && s->valid);
    int par = 0; for (auto& q : v) if (q.kind == SnapKind::Parallel && Near(q.x, 25)) par++;
    CHECK(par == 1);                                                         // the two roads' (and both ways') duplicates collapse
    c.haveFrom = false;
    // grid
    c.grid = 5;
    v = FindSnaps(c, 11, 8);
    s = Find(v, SnapKind::Grid);
    CHECK(s && Near(s->x, 10) && Near(s->z, 10) && s->valid && s->label == "Grid 5 m" && Near(s->y, 6));
    c.grid = 0; CHECK(!Find(FindSnaps(c, 11, 8), SnapKind::Grid));
    // nothing nearby: just the free point
    v = FindSnaps(c, 200, 200);
    CHECK(v.size() == 1 && v[0].kind == SnapKind::Free);
    // ground unknown and no own height: the free point is refused with a reason
    c.ground = nullptr;
    v = FindSnaps(c, 200, 200);
    CHECK(v.size() == 1 && !v[0].valid && v[0].why.find("No ground height") == 0);
    c.ground = Ground;
    // a pad's corners and its edges' midpoints
    stake::Design pd = d;
    pd.f.push_back({"Green pad", true, {{100, 0, 5, 1, 1}, {110, 0, 5, 2, 2}, {110, 10, 5, 3, 3}, {100, 10, 5, 4, 4}}, 3});
    SnapCtx pc = Ctx(pd);
    v = FindSnaps(pc, 105, 1.5);
    s = Find(v, SnapKind::Midpoint); CHECK(s && Near(s->x, 105) && Near(s->z, 0));
    v = FindSnaps(pc, 100.4, 9.5);
    s = Find(v, SnapKind::Stick); CHECK(s && s->label == "Green pad, stick 4" && Near(s->y, 5));
    CHECK(!Find(v, SnapKind::Endpoint));                                    // a pad has no ends
    {   // Pad triangulation starts the hull at #2. Map labels stay in placement order.
        stake::Design yard;
        yard.f.push_back({"Green pad", true, {{100, 10, 5, 1, 9}, {100, 0, 5, 2, 10},
            {110, 0, 5, 3, 11}, {110, 10, 5, 4, 12}}, 3});
        auto& pad = yard.f.front();
        const auto planted = pad.pts;
        stake::ShapePad(pad);
        CHECK(pad.pts[0].n == 2 && pad.pts[1].n == 3);
        auto snap = Ctx(yard);
        for (bool project : {false, true}) {
            snap.independent = project;
            pad.elementId = project ? 3 : 0;
            pad.name = project ? "P03 Quarry Yard" : "Green pad";
            for (const auto& p : planted) {
                const auto hits = FindSnaps(snap, p.x + 0.1, p.z);
                const auto* target = Find(hits, SnapKind::Stick);
                CHECK(target && target->label == pad.name + (project ? ", point " : ", stick ") + std::to_string(p.n));
                CHECK(target && target->nudged == !project && Near(target->z, p.z) && Near(target->x, p.x + (project ? 0 : 0.52)));
            }
        }
        pad.pts[1].n = 0;
        CHECK(detail::StickLabel(pad, 1) == "P03 Quarry Yard, point 2");
    }
    // a midpoint obeys the join angle like the centreline: its angle is measured to the snapped point, not the cursor
    SnapCtx mc = Ctx(d); mc.haveFrom = true; mc.from = {0, 5, 10};
    v = FindSnaps(mc, 10, 2);
    s = Find(v, SnapKind::Midpoint);
    CHECK(s && Near(s->x, 10) && Near(s->z, 0) && Near(s->angleDeg, std::atan2(5.0, 10.0) * 180 / 3.14159265358979323846, 1e-6));
    mc.from = {5, 0, 10};                                                    // heading straight along the road into its midpoint
    v = FindSnaps(mc, 10, 2);
    s = Find(v, SnapKind::Midpoint);
    CHECK(s && Near(s->angleDeg, 0, 1e-6) && !s->valid && s->why.find("Joins at") == 0);
    mc.road = false; v = FindSnaps(mc, 10, 2); s = Find(v, SnapKind::Midpoint);   // a pad has no join rule
    CHECK(s && s->valid);
    // after the locks: a snapped point that a length / bearing / height lock moved no longer claims the join
    mc.road = true; mc.from = {0, 5, 10};
    v = FindSnaps(mc, 10, 2); s = Find(v, SnapKind::Midpoint);
    PlantPoint fp{0, 5, 10};
    Locks noLock; Locks len; len.length = true; len.lengthM = 4; Locks elev; elev.elev = true; elev.elevM = 13;
    CHECK(s && SnapHolds(*s, Place(&fp, s->x, s->z, s->y, noLock)));           // no lock: still on the target
    CHECK(s && !SnapHolds(*s, Place(&fp, s->x, s->z, s->y, len)));            // length lock pulled it 6 m short
    CHECK(s && !SnapHolds(*s, Place(&fp, s->x, s->z, s->y, elev)));           // elevation lock: not the road's height there
    CHECK(SnapHolds(v.back(), Place(&fp, 3, 3, 0, len)));                     // a free point holds wherever it goes
}

static void TestInvalid() {
    const stake::Design d = World();
    SnapCtx c = Ctx(d);
    c.haveFrom = true;
    // the same colour: a road cannot tie into itself
    c.colour = 0; c.from = {10, 10, 9};
    auto v = FindSnaps(c, 14, 1);
    const SnapCandidate* s = Find(v, SnapKind::Centreline);
    CHECK(s && !s->valid && s->why.find("Same colour (Red)") == 0);
    // a shallow join across the road
    c.colour = 2; c.from = {5, 1.5, 9};
    v = FindSnaps(c, 30, 0.5);
    s = Find(v, SnapKind::Centreline);
    CHECK(s && !s->valid && s->why.find("Joins at 3 deg") == 0 && s->why.find("shallower") != std::string::npos);
    // a steep one is fine
    c.from = {30, 12, 9};
    v = FindSnaps(c, 30.2, 0.4);
    s = Find(v, SnapKind::Centreline);
    CHECK(s && s->valid && s->angleDeg > 80);
    // too close to a stick (centreline spot beside a stick: the game's 0.5 m gap)
    c.from = {20, 10, 9};
    v = FindSnaps(c, 20.2, 0.5);
    s = Find(v, SnapKind::Centreline);
    CHECK(s && !s->valid && s->why.find("existing stick") != std::string::npos && s->why.find("0.5") != std::string::npos);
    const SnapCandidate* st = Find(v, SnapKind::Stick);
    CHECK(st && st->valid);                                                  // ... the stick snap itself is nudged and fine
    CHECK(v[0].kind == SnapKind::Stick);                                     // and ranks first
    // the road end: tangent is fine, across is fine, in between is refused
    c.from = {25, 0.3, 11};
    v = FindSnaps(c, 41, 0.5);
    s = Find(v, SnapKind::Endpoint);
    CHECK(s && s->valid && s->angleDeg < kTangentDeg);
    c.from = {30, 10, 11};
    v = FindSnaps(c, 41, 0.5);
    s = Find(v, SnapKind::Endpoint);
    CHECK(s && s->valid && Near(s->angleDeg, 45, 1e-6));
    c.from = {20, 3.5, 11};
    v = FindSnaps(c, 41, 0.5);
    s = Find(v, SnapKind::Endpoint);
    CHECK(s && !s->valid && s->why.find("neither tangent") != std::string::npos && s->angleDeg > kTangentDeg && s->angleDeg < kMinJoinDeg);
    // the previous point too close
    c.from = {41, 0.2, 11};
    v = FindSnaps(c, 45, 10);
    s = Find(v, SnapKind::Free);
    CHECK(s && s->valid);
    c.from = {45, 10.2, 11};
    v = FindSnaps(c, 45.1, 10);
    s = Find(v, SnapKind::Free);
    CHECK(s && !s->valid && s->why.find("previous point") != std::string::npos);
    // a grade limit
    c.from = {0, 10, 0}; c.maxGradePct = 10;
    v = FindSnaps(c, 20, 10);                                                // ground 7 m there: +7 over 20 m = 35 %
    s = Find(v, SnapKind::Free);
    CHECK(s && !s->valid && s->why.find("steeper than the 10.0% limit") != std::string::npos && Near(s->gradePct, 35));
    c.maxGradePct = 0;
    v = FindSnaps(c, 20, 10); CHECK(Find(v, SnapKind::Free)->valid);
    // a point on the one just drawn
    std::vector<PlantPoint> draft = {{60, 60, 1}};
    c.haveFrom = false; c.draft = &draft;
    v = FindSnaps(c, 60.2, 60);
    s = Find(v, SnapKind::Free); CHECK(s && !s->valid && s->why.find("already placed") != std::string::npos);
    // a full colour
    c.draft = nullptr; c.existing = 256;
    v = FindSnaps(c, 100, 100);
    s = Find(v, SnapKind::Free); CHECK(s && !s->valid && s->why.find("256") != std::string::npos);
    c.existing = 0;
    // pads have no join rules: the same colour and a shallow angle are not refused (their points just keep the gap)
    c.road = false; c.colour = 0; c.haveFrom = true; c.from = {5, 1.5, 9};
    v = FindSnaps(c, 30, 0.5);
    s = Find(v, SnapKind::Centreline); CHECK(s && s->valid);
}

static void TestCycle() {
    const stake::Design d = World();
    SnapCtx c = Ctx(d);
    auto v = FindSnaps(c, 10, 2);                                            // midpoint, centreline, ... free
    CHECK(v.size() >= 3);
    SnapPick pick;
    const SnapCandidate* a = PickSnap(v, &pick, 10, 2, false);
    CHECK(a == &v[0]);
    a = PickSnap(v, &pick, 10, 2, true);  CHECK(a == &v[1]);                 // Tab: the next
    a = PickSnap(v, &pick, 10.05, 2, false); CHECK(a == &v[1]);              // the cursor stayed: so did the choice
    a = PickSnap(v, &pick, 10.05, 2, true);  CHECK(a == &v[2]);
    for (size_t i = 3; i < v.size(); i++) a = PickSnap(v, &pick, 10.05, 2, true);
    CHECK(a == &v.back() && a->kind == SnapKind::Free);                      // Tab reaches the plain cursor point
    a = PickSnap(v, &pick, 10.05, 2, true);  CHECK(a == &v[0]);              // and wraps
    a = PickSnap(v, &pick, 10.05, 2, true);  CHECK(a == &v[1]);
    a = PickSnap(v, &pick, 12, 2, false);    CHECK(a == &v[0]);              // the cursor moved: back to the best
    pick.Reset(); CHECK(pick.idx == 0);
    CHECK(PickSnap(std::vector<SnapCandidate>(), &pick, 0, 0, true) == nullptr);
    for (int k = 0; k < 10; k++) CHECK(std::string(KindName(SnapKind(k))).size() > 0);
    CHECK(IsTie(SnapKind::Endpoint) && IsTie(SnapKind::Centreline) && !IsTie(SnapKind::Grid) && !IsTie(SnapKind::Parallel));
}

int main() {
    TestColour(); TestPlacement(); TestRoad(); TestPad(); TestSnaps(); TestInvalid(); TestCycle();
    printf("%d checks, %d failed\n", g_n, g_fail);
    return g_fail ? 1 : 0;
}
