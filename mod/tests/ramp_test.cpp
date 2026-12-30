// ramp_test.cpp - ramping part of a road (ramp.h): the marked range, chainage, the ends kept, the 0.02 m snap
#include "../src/ramp.h"
#include <cstdio>
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("   FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)
static bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
struct P { double x, z, y; uint32_t id; };
int main() {
    using namespace ramp;
    // a road in its order: 0 -> 10 m east, then 30 m north (a bend), then 10 m east; ids 11..15
    const std::vector<P> road = {{0, 0, 100, 11}, {10, 0, 99, 12}, {10, -30, 97, 13}, {20, -30, 50, 14}, {30, -30, 104, 15}};
    {   // whole road (the old behaviour): first to last, by chainage, ends kept
        Plan p = Make(road, 0, 4);
        CHECK(p.ok && p.lo == 0 && p.hi == 4 && Near(p.len, 60) && Near(p.y0, 100) && Near(p.y1, 104));
        CHECK(p.to.size() == 3);
        CHECK(p.to[0].first == 1 && Near(p.to[0].second, 100 + 4 * 10 / 60.0));
        CHECK(p.to[1].first == 2 && Near(p.to[1].second, 100 + 4 * 40 / 60.0));
        CHECK(p.to[2].first == 3 && Near(p.to[2].second, 100 + 4 * 50 / 60.0));
        CHECK(Near(p.Grade(), 4 / 60.0));
    }
    {   // a range: only the sticks between change; chainage follows the bend, not the straight line
        Plan p = Make(road, 1, 3);
        CHECK(p.ok && p.lo == 1 && p.hi == 3 && Near(p.len, 40) && Near(p.y0, 99) && Near(p.y1, 50));
        CHECK(p.to.size() == 1 && p.to[0].first == 2 && Near(p.to[0].second, 99 + (50 - 99) * 30 / 40.0));
        for (auto& t : p.to) CHECK(t.first > 1 && t.first < 3);   // 0, 1 (from), 3 (to) and 4 untouched
    }
    {   // reversed: the same result
        Plan a = Make(road, 0, 3), b = Make(road, 3, 0);
        CHECK(a.ok && b.ok && a.lo == b.lo && a.hi == b.hi && a.to.size() == b.to.size() && a.to.size() == 2);
        for (size_t k = 0; k < a.to.size(); k++) CHECK(a.to[k].first == b.to[k].first && Near(a.to[k].second, b.to[k].second));
        CHECK(Near(a.to[0].second, 100 + (50 - 100) * 10 / 50.0) && Near(a.to[1].second, 100 + (50 - 100) * 40 / 50.0));
        CHECK(Near(b.Grade(), -1.0));
    }
    {   // nothing to do: the same stick, neighbours, off the road, sticks on top of each other
        Plan p = Make(road, 2, 2);
        CHECK(!p.ok && p.to.empty());
        p = Make(road, 2, 3);
        CHECK(!p.ok && p.to.empty());
        p = Make(road, 3, 2);
        CHECK(!p.ok && p.to.empty());
        p = Make(road, 0, 9);
        CHECK(!p.ok && p.to.empty());
        const std::vector<P> heap = {{5, 5, 1, 1}, {5, 5, 2, 2}, {5, 5, 3, 3}};
        p = Make(heap, 0, 2);
        CHECK(!p.ok && p.to.empty());
        p = Make(std::vector<P>{}, 0, 0);
        CHECK(!p.ok);
    }
    {   // inclusive range on the ends of the road
        Plan p = Make(road, 4, 2);
        CHECK(p.ok && p.lo == 2 && p.hi == 4 && p.to.size() == 1 && p.to[0].first == 3 && Near(p.to[0].second, 100.5));
    }
    {   // the game's 0.02 m steps (the mod snaps each height on writing, from that stick's base)
        CHECK(Near(Snap(100.6666, 0), 100.66, 1e-9));
        CHECK(Near(Snap(100.671, 0), 100.68, 1e-9));
        CHECK(Near(Snap(10.005, 0.003), 10.003, 1e-9));
        CHECK(Near(Snap(-1.011, 0), -1.02, 1e-9) || Near(Snap(-1.011, 0), -1.00, 1e-9));
        CHECK(Near(Snap(5, 5), 5));
        Plan p = Make(road, 0, 4);
        for (auto& t : p.to) CHECK(std::fabs(Snap(t.second, 0) - t.second) <= 0.01 + 1e-9);
    }
    {   // the marks
        Mark m;
        CHECK(!Any(m) && !Full(m));
        Put(m, 3, 12, false);
        CHECK(Any(m) && !Full(m) && m.area == 3 && m.from == 12);
        Put(m, 3, 14, true);
        CHECK(Full(m) && m.to == 14);
        Put(m, 3, 14, false);                             // TO's stick as FROM: TO is dropped
        CHECK(m.from == 14 && m.to == 0);
        Put(m, 3, 12, true);
        CHECK(m.from == 14 && m.to == 12);
        Put(m, 5, 99, true);                              // another colour: a new range
        CHECK(m.area == 5 && m.from == 0 && m.to == 99);
        Put(m, -1, 7, false); Put(m, 5, 0, false);        // nothing to mark
        CHECK(m.area == 5 && m.from == 0 && m.to == 99);
        CHECK(!Follow(m, 5) && !Follow(m, -1) && Any(m));
        CHECK(Follow(m, 2) && !Any(m) && m.area == -1);
    }
    {   // Ctrl+click: FROM, TO, then FROM again
        Mark m;
        Click(m, 1, 11);
        CHECK(m.area == 1 && m.from == 11 && !m.to);
        Click(m, 1, 11);                                  // same stick: nothing
        CHECK(m.from == 11 && !m.to);
        Click(m, 1, 13);
        CHECK(Full(m) && m.from == 11 && m.to == 13);
        Click(m, 1, 15);
        CHECK(m.from == 15 && !m.to);
        Click(m, 2, 40);                                  // another colour
        CHECK(m.area == 2 && m.from == 40 && !m.to);
    }
    {   // finding the marked sticks, and dropping gone ones
        CHECK(Find(road, 13) == 2 && Find(road, 99) == -1 && Find(road, 0) == -1);
        Mark m; Put(m, 0, 12, false); Put(m, 0, 99, true);
        auto has = [&](uint32_t id) { return Find(road, id) >= 0; };
        CHECK(Prune(m, has) && m.from == 12 && !m.to && m.area == 0);
        CHECK(!Prune(m, has));
        Put(m, 0, 98, false);                             // FROM moved to a gone stick
        CHECK(Prune(m, has) && !Any(m) && m.area == -1);
    }
    {   // the preview: each stick's change, marked versus applied, the biggest move
        std::vector<P> r = road;                          // heights 100, 99, 97, 50, 104
        Preview v = Make2(r, 0, 4);
        const Preview reverse = Make2(r, 4, 0);
        CHECK(Near(v.markedGrade, 4 / 60.0) && Near(reverse.markedGrade, -4 / 60.0));
        CHECK(reverse.plan.to == v.plan.to);
        CHECK(v.ok && v.between == 3 && v.moves.size() == 3 && !v.applied);
        CHECK(Near(v.moves[0].by, (100 + 4 * 10 / 60.0) - 99) && v.moves[0].index == 1);
        CHECK(v.maxAt == 3 && Near(v.maxMove, std::fabs(50 - (100 + 4 * 50 / 60.0))));        // stick 3 is the one 53 m off
        for (auto& t : v.plan.to) r[t.first].y = t.second;                        // apply it
        v = Make2(r, 0, 4);
        CHECK(v.ok && v.applied && v.moves.empty() && v.maxErr < 1e-9);
        r[2].y += 0.011;                                                           // one stick 1.1 cm off the line: not applied
        v = Make2(r, 0, 4);
        CHECK(v.ok && !v.applied && v.moves.size() == 1 && v.moves[0].index == 2);
        r[2].y -= 0.0015; v = Make2(r, 0, 4);                                      // 0.95 cm: within a game step
        CHECK(v.applied && v.moves.size() == 1);
        v = Make2(r, 2, 3);
        CHECK(!v.ok && !v.applied && v.moves.empty());                            // nothing between: no plan
        CHECK(!MakeWhole(std::vector<P>{road[0], road[1]}).ok);
        CHECK(MakeWhole(road).ok);
    }
    {   // the gate: a move over 3 m is shown first, applied the second time; anything else applies at once
        Gate g; const double t0 = 100;
        std::vector<P> pts{{0,0,10,11},{10,0,12.9,12},{20,0,9,13},{30,0,10,14},{40,0,10,15}};
        auto ask = [&](double t, uint32_t to = 15) {
            return Allow(g,1,11,to,pts,Make2(pts,0,Find(pts,to)),t);
        };
        CHECK(ask(t0) && !g.armed);
        pts[1].y = 22.9;
        CHECK(!ask(t0) && Armed(g,t0+1));
        CHECK(ask(t0+5) && !g.armed);
        CHECK(!ask(t0+6));
        CHECK(!ask(t0+7,14) && g.to == 14);                            // different range
        pts.insert(pts.begin()+2, P{15,0,10,16});
        CHECK(!ask(t0+8,14));                                         // point count
        pts[1].y = 23.5;
        CHECK(!ask(t0+9,14));                                         // maximum movement
        pts[3].y = 11;
        CHECK(!ask(t0+10,14));                                        // same maximum, another stick moves the other way
        pts[3].x = 21;
        CHECK(!ask(t0+11,14));                                        // different chainage
        pts[3].id = 17;
        CHECK(!ask(t0+12,14));                                        // replacement at the same coordinates
        CHECK(!ask(t0+40,14));                                        // expired
        pts.back().y = 7;                                             // outside the range
        CHECK(ask(t0+41,14));
        pts.back().y = 10;
        pts[1].y = 13;
        CHECK(Allow(g,1,0,0,pts,MakeWhole(pts),t0) && !g.armed);        // exactly 3 m
        pts[1].y = 13.01;
        CHECK(!Allow(g,1,0,0,pts,MakeWhole(pts),t0) && g.from == 0);
        for (auto& q : pts) q.id += 100;
        CHECK(!Allow(g,1,0,0,pts,MakeWhole(pts),t0+1));                // another whole road of this colour
        CHECK(Allow(g,1,0,0,pts,MakeWhole(pts),t0+2));
    }
    printf(g_fail ? "ramp_test: %d FAILED\n" : "ramp_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
