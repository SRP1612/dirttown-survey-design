// bendkeys_test.cpp - stale bend radius / bank keys (bendkeys.h): future ids, absent ids, design-file keys kept
#include "../src/bendkeys.h"
#include <cstdio>
static int g_fail = 0;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("   FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); g_fail++; } } while (0)
using namespace bendkeys;

static uint64_t K(int area, uint32_t id) { return (uint64_t(area + 1) << 32) | id; }
static uint64_t F(size_t fi, uint32_t n) { return (uint64_t(1000 + fi) << 32) | n; }

int main() {
    {   // the case seen in game: Red holds 1, 2, 4, 6 (next 7); a radii file kept id 13 = 200 m
        std::map<uint64_t, double> m{{K(0, 2), 150}, {K(0, 6), 25}, {K(0, 13), 200}};
        Colour c[8]; c[0] = {true, 7, {1, 2, 4, 6}};
        CHECK(Prune(m, c, kFuture) == 1);
        CHECK(m.size() == 2 && m.count(K(0, 2)) && m.count(K(0, 6)) && !m.count(K(0, 13)));
    }
    {   // kFuture keeps a deleted stick's key below next (undo may still want it; it never comes back by itself)
        std::map<uint64_t, double> m{{K(0, 3), 60}, {K(0, 5), 25}};
        Colour c[8]; c[0] = {true, 6, {1, 2, 4, 5}};
        CHECK(Prune(m, c, kFuture) == 0 && m.size() == 2);
        CHECK(Prune(m, c, kAbsent) == 1 && m.count(K(0, 5)) && !m.count(K(0, 3)));   // the save: id 3 is gone
    }
    {   // colours not read keep their keys; design-file keys are never touched
        std::map<uint64_t, double> m{{K(2, 40), 30}, {F(0, 40), 80}, {F(3, 1), 90}};
        Colour c[8]; for (auto& x : c) x = {true, 1, {}};
        c[2].known = false;
        CHECK(Prune(m, c, kAbsent) == 0 && m.size() == 3);
    }
    {   // an empty colour (cleared) at a save: all its keys go; next unknown (0) on kFuture drops nothing
        std::map<uint64_t, double> m{{K(4, 1), 10}, {K(4, 9), 12}, {K(5, 3), 20}};
        Colour c[8]; c[4] = {true, 10, {}}; c[5] = {true, 0, {}};
        CHECK(Prune(m, c, kFuture) == 0);
        CHECK(Prune(m, c, kAbsent) == 3 && m.empty());
    }
    {   // works for banks (same keys, another value type)
        std::map<uint64_t, double> bank{{K(1, 8), 4.5}, {K(1, 2), 3}};
        Colour c[8]; c[1] = {true, 5, {2}};
        CHECK(Prune(bank, c, kFuture) == 1 && bank.count(K(1, 2)));
    }
    printf(g_fail ? "bendkeys: %d FAILED\n" : "bendkeys: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
