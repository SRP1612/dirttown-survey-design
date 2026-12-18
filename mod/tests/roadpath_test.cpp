// roadpath_test.cpp - standalone tests for roadpath.h, stakeout.h multi-chain & share round-trip, and bladehook.h multi-chain blending
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../src/roadpath.h"
#include "../src/stakeout.h"
#include "../src/bladehook.h"
#include <cstdio>
#include <cstdlib>

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)

int main() {
    using namespace roadpath;

    // 1. SeedFromOrder + BreakLeg splits an open chain into two disjoint chains.
    {
        ColourPath cp;
        SeedFromOrder(cp, {1, 2, 3, 4});
        CHECK(cp.manual && cp.chains.size() == 1);
        std::string msg;
        CHECK(BreakLeg(cp, 2, 3, &msg));
        CHECK(cp.chains.size() == 2);
        CHECK(cp.chains[0].ids == (std::vector<uint32_t>{1, 2}));
        CHECK(cp.chains[1].ids == (std::vector<uint32_t>{3, 4}));
    }

    // 2. Connect merges two endpoints, or attaches T-junction to interior stick, or closes loop.
    {
        ColourPath cp;
        SeedFromOrder(cp, {1, 2, 3, 4});
        CHECK(BreakLeg(cp, 2, 3));
        // Merge back: connect 2 -> 3
        CHECK(Connect(cp, 2, 3));
        CHECK(cp.chains.size() == 1);
        CHECK(cp.chains[0].ids == (std::vector<uint32_t>{1, 2, 3, 4}));
        // Close into loop: connect 1 -> 4
        CHECK(Connect(cp, 1, 4));
        CHECK(cp.chains.size() == 1 && cp.chains[0].closed);
        // Break closing leg opens it back
        CHECK(BreakLeg(cp, 4, 1));
        CHECK(cp.chains.size() == 1 && !cp.chains[0].closed);

        // Start a branch [5, 6] and attach stick 5 to interior trunk stick 2 -> T-junction
        cp.chains.push_back(Chain{{5, 6}, false, 0, 0, false, false});
        CHECK(Connect(cp, 5, 2));
        CHECK(cp.chains.size() == 2);
        CHECK(cp.chains[1].tieStartId == 2);
        CHECK(DetachTie(cp, 5));
        CHECK(cp.chains[1].tieStartId == 0);
    }

    // 3. SetAutoSnap(false) detaches interior stick and splits chain; SetAutoSnap(true) re-enables.
    {
        ColourPath cp;
        SeedFromOrder(cp, {1, 2, 3, 4});
        cp.chains.push_back(Chain{{5, 6}, false, 2, 0, false, false});
        CHECK(SetAutoSnap(cp, 2, false));
        CHECK(HasId(cp.unlinked, 2));
        CHECK(cp.chains.size() == 3); // [1], [3,4], [5,6]
        CHECK(cp.chains[2].tieStartId == 0); // tie to unlinked stick cleared
        CHECK(SetAutoSnap(cp, 2, true));
        CHECK(!HasId(cp.unlinked, 2));
    }

    // 4. Smart Auto-Append in Resolve: nearby stick appends to open endpoint; far stick starts new chain; capped end skipped.
    {
        ColourPath cp;
        SeedFromOrder(cp, {1, 2});
        std::vector<Pt> pts = {
            {0, 0, 1}, {10, 0, 2},
            {20, 0, 3},      // 10 m from stick 2 -> auto-appends
            {200, 0, 4},     // > 50 m from endpoints -> starts new chain [4]
            {210, 0, 5},     // 10 m from stick 4 -> auto-appends to [4, 5]
        };
        Resolved r = Resolve(pts, cp);
        CHECK(r.chains.size() == 2);
        CHECK(r.chains[0].indices == (std::vector<size_t>{0, 1, 2}));
        CHECK(r.chains[1].indices == (std::vector<size_t>{3, 4}));

        // Cap stick 2 -> stick 3 should instead append to stick 1 (20 m) if within 50 m; cap stick 1 too -> starts new chain
        bool capped = false;
        CHECK(ToggleCap(cp, 2, &capped) && capped);
        CHECK(ToggleCap(cp, 1, &capped) && capped);
        Resolved r2 = Resolve(pts, cp);
        CHECK(r2.chains.size() == 3);
        CHECK(r2.chains[0].indices == (std::vector<size_t>{0, 1}));
        CHECK(r2.chains[1].indices == (std::vector<size_t>{2}));
        CHECK(r2.chains[2].indices == (std::vector<size_t>{3, 4}));
    }

    // 5. Disjoint stick ownership + Sync + Remap + Prune + Write/Read round-trip.
    {
        Set s;
        SeedFromOrder(s.col[0], {1, 2, 3});
        s.col[0].chains.push_back(Chain{{4, 5}, false, 2, 0, false, true});
        s.col[0].unlinked.push_back(6);

        const std::string text = Write(s);
        Set s2 = Read(text);
        CHECK(s == s2);

        CHECK(Remap(s2, 0, 2, 22));
        CHECK(s2.col[0].chains[0].ids == (std::vector<uint32_t>{1, 22, 3}));
        CHECK(s2.col[0].chains[1].tieStartId == 22);

        CHECK(Prune(s2, 0, {1, 22, 3, 4, 5}));
        CHECK(s2.col[0].unlinked.empty());
    }

    // 6. Legacy loop::Set migration round-trip.
    {
        loop::Set ls;
        ls.on[2] = true;
        ls.ids[2] = {10, 11, 12, 13};
        Set s = FromLoops(ls);
        CHECK(s.col[2].IsLegacyLoop());
        loop::Set ls2 = ToLoops(s);
        CHECK(ls2.on[2] && ls2.ids[2] == ls.ids[2]);
    }

    // 7. stake::AddArea emits disjoint chains + unlinked feature; ShareText/ReadShare/ShareDesign round-trips them.
    {
        stake::Stick st[6] = {
            {0, 0, 10, 10, 0, 1}, {20, 0, 10, 10, 0, 2}, {40, 0, 10, 10, 0, 3},
            {20, 15, 11, 11, 0, 4}, {20, 30, 12, 12, 0, 5},
            {90, 90, 5, 5, 0, 6},
        };
        ColourPath cp;
        SeedFromOrder(cp, {1, 2, 3});
        cp.chains.push_back(Chain{{4, 5}, false, 2, 0, false, true});
        cp.unlinked.push_back(6);
        stake::Design d;
        stake::AddArea(d, 0, false, st, 6, nullptr, &cp);
        CHECK(d.f.size() == 3);
        CHECK(d.f[0].pts.size() == 3 && !d.f[0].unlinked && d.f[0].chain == 0);
        CHECK(d.f[1].pts.size() == 2 && d.f[1].tieStartId == 2 && d.f[1].capEnd && d.f[1].chain == 1);
        CHECK(d.f[2].pts.size() == 1 && d.f[2].unlinked && stake::Legs(d.f[2]).empty());
        CHECK(d.Stakes() == 6); // disjoint ownership invariant: 6 sticks total

        // Share round-trip
        stake::Share sh;
        sh.manualPath[0] = true;
        for (int i = 0; i < 6; i++) sh.sticks.push_back({0, true, st[i].x, st[i].z, st[i].mark});
        sh.chains.push_back({0, false, -1, -1, false, false, {0, 1, 2}});
        sh.chains.push_back({0, false, 1, -1, false, true, {3, 4}});
        sh.unlinked[0] = {5};
        const std::string txt = stake::ShareText(sh);
        stake::Share sh2; std::string err;
        CHECK(stake::ReadShare(txt, &sh2, &err));
        CHECK(sh2.manualPath[0] && sh2.chains.size() == 2 && sh2.unlinked[0].size() == 1);
        CHECK(sh2.chains[1].tieStart == 1 && sh2.chains[1].capEnd);
        stake::Design sd = stake::ShareDesign(sh2);
        CHECK(sd.f.size() == 3 && sd.Stakes() == 6);
        CHECK(sd.f[1].tieStartId == sd.f[0].pts[1].id);
        CHECK(sd.f[2].unlinked);
    }

    // 8. blade::RoadHeightGrad smoothly evaluates multi-chain same-colour road (trunk + branch).
    {
        stake::Feature trunk; trunk.area = 0; trunk.pts = {{0, 0, 10}, {40, 0, 10}};
        stake::Feature branch; branch.area = 0; branch.pts = {{20, 0, 10}, {20, 30, 16}};
        blade::Snap::A a;
        a.on = true; a.customPath = true;
        a.s = bank::Make(align::Build(trunk, 0, [](const stake::P&) { return 0.0; }, 5), 0, 20);
        a.extra.push_back(bank::Make(align::Build(branch, 1, [](const stake::P&) { return 0.0; }, 5), 0, 20));
        double h = 0, gx = 0, gz = 0;
        // On trunk away from branch: h = 10
        CHECK(blade::RoadHeightGrad(a, 5.0, 5.0, 0.0, &h, &gx, &gz) && std::fabs(h - 10.0) < 1e-6);
        // On branch away from trunk (z = 20 -> 10 + 6*(20/30) = 14): h = 14
        CHECK(blade::RoadHeightGrad(a, 5.0, 20.0, 20.0, &h, &gx, &gz) && std::fabs(h - 14.0) < 1e-6);
        // Right at T-junction (20, 0): smooth, finite, h = 10
        CHECK(blade::RoadHeightGrad(a, 5.0, 20.0, 0.0, &h, &gx, &gz) && std::fabs(h - 10.0) < 1e-6);
    }

    if (g_fail) { fprintf(stderr, "%d failure(s)\n", g_fail); return 1; }
    printf("roadpath_test: all passed\n");
    return 0;
}
