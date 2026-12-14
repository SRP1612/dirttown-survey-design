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
    printf(g_fail ? "ramp_test: %d FAILED\n" : "ramp_test: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
