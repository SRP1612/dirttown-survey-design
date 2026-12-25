// loop_test.cpp - loop.h (closed road order, tidy, file), and a closed road through align.h / bank.h / stakeout.h
#include <array>
#include "../src/bank.h"
#include "../src/design_tools.h"
#include "../src/profile.h"
#include "../src/ramp.h"
#include "../src/validate.h"
#include <cstdio>

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail++; } } while (0)

// n sticks on a circle of radius r (placing order going round), height y
static std::vector<loop::Pt> Ring(int n, double r, const std::vector<int>& placing = {}) {
    std::vector<loop::Pt> p;
    for (int i = 0; i < n; i++) {
        const int k = placing.empty() ? i : placing[i];
        const double t = 2 * align::kPi * k / n;
        p.push_back({r * std::cos(t), r * std::sin(t), uint32_t(10 + i)});
    }
    return p;
}

// The longest leg can end at a sharp reversal or a straight stick. If the
// opposite bend wants that entire leg, the virtual seam must still be interior.
static void CheckSeam(std::vector<stake::P> points, align::State lastState) {
    for (size_t i = 0; i < points.size(); ++i) {
        points[i].n = int(i + 1);
        points[i].id = uint32_t(i + 1);
    }
    for (int order = 0; order < 2; ++order) {
        std::reverse(points.begin(), points.end());
        stake::Feature f;
        f.closed = true; f.area = 0; f.name = "Red road"; f.pts = points;
        const auto a = align::Build(f, 0, [](const stake::P&) { return 15.; }, 5);
        CHECK(a.closed && a.pts.size() == 6 && a.bends.size() == 4);
        bool sharpOrStraight = false;
        for (size_t i = 1; i < a.pts.size(); ++i)
            CHECK(std::hypot(a.pts[i].x - a.pts[i-1].x, a.pts[i].z - a.pts[i-1].z) > 1e-6);
        for (const auto& b : a.bends) {
            CHECK(std::isfinite(b.R) && std::isfinite(b.delta) && std::isfinite(b.fitR));
            if (b.id == 4) sharpOrStraight = b.st == lastState;
        }
        CHECK(sharpOrStraight);
        auto valid = [](const stake::P& p) {
            return std::isfinite(p.x) && std::isfinite(p.z) && std::isfinite(p.y);
        };
        CHECK(std::all_of(a.path.begin(), a.path.end(), valid));
        CHECK(std::all_of(a.rings.begin(), a.rings.end(), [&](const align::Ring& r) { return valid(r.p); }));
        const auto surface = bank::Make(a, 4., 20.);
        CHECK(surface.closed && surface.total > 0 && std::isfinite(surface.total));
        const auto chart = profile::Build(f, nullptr, nullptr, 1, &surface);
        CHECK(chart.sticks.size() == 5 && chart.samples.size() > 1);
        CHECK(std::all_of(chart.samples.begin(), chart.samples.end(), [](const profile::Sample& q) {
            return std::isfinite(q.x) && std::isfinite(q.z) && std::isfinite(q.proposed) && std::isfinite(q.chain);
        }));
        bank::Edge left, right;
        CHECK(bank::Edges(surface, 0, 3, &left, &right) && std::isfinite(left.x) && std::isfinite(right.z));
        if (lastState == align::Straight) {
            // An 11 m leg narrows to 3 m at the straight post (0, 0).
            // Splitting it for a loop must not crush the taper to 0.1 mm.
            const auto road = bank::Make(a, nullptr, 0, 1, nullptr, {11, 3, 3, 3, 11});
            for (double x : {-1., -.01, 0., .01, 1.}) {
                bank::Where location;
                CHECK(bank::Locate(road, x, 0, &location) && location.d < 1e-6);
                CHECK(std::fabs(bank::WidthAt(road, location.s, 6) - (7 + 2 * x)) < 1e-5);
            }
        }
    }
}

int main() {
    // A four-stick Flower Hill loop after moving the far corner to the player.
    CheckSeam({{88.53258,142.25198,8}, {99.64369,142.25198,8.04},
               {82.53503,152.87906,7.98}, {88.53258,132.79166,8.18}}, align::Sharp);
    CheckSeam({{20,0,8}, {12,8,8.04}, {-4,0,7.98}, {0,0,8.18}}, align::Straight);

    // The curve takes all of its approach, so its PC is exactly at the
    // width change. The two traversal directions must agree at the join.
    {
        stake::Feature f;
        f.pts = {{0,0,1}, {8,0,1}, {12,0,1}, {12,20,1}};
        std::vector<bank::Width> widths = {4, 12, 8};
        for (int order = 0; order < 2; ++order) {
            const auto a = align::Build(f, 0, [](const stake::P&) { return 10.; }, 5);
            const auto road = bank::Make(a, nullptr, 0, 1, nullptr, widths);
            bank::Where at;
            CHECK(bank::Locate(road, 8, 0, &at) && at.d < 1e-6);
            CHECK(std::fabs(bank::WidthAt(road, at.s, 6) - 8) < 1e-6);
            std::reverse(f.pts.begin(), f.pts.end());
            std::reverse(widths.begin(), widths.end());
        }
    }

    // placing order round the ring: kept as it is, no crossings
    auto p = Ring(8, 30);
    auto o = loop::Order(p, {});
    for (size_t i = 0; i < o.size(); i++) CHECK(o[i] == i);
    CHECK(loop::Crossings(p, o) == 0);

    // placed out of order: the placing order crosses itself, Tidy finds the ring
    auto q = Ring(8, 30, {0, 4, 1, 5, 2, 6, 3, 7});
    auto oq = loop::Order(q, {});
    CHECK(loop::Crossings(q, oq) > 0);
    auto t = loop::Tidy(q);
    CHECK(loop::Crossings(q, t) == 0);
    CHECK(t[0] == 0);                                          // starts at the first placed stick
    CHECK(std::fabs(loop::Length(q, t) - loop::Length(p, o)) < 1e-6);

    // a stored order survives; a new stick slots in beside its neighbours; a deleted one drops out
    auto ids = loop::Ids(p, o);
    auto p2 = p; p2.push_back({30 * std::cos(align::kPi / 8), 30 * std::sin(align::kPi / 8), 99});   // between sticks 0 and 1
    auto o2 = loop::Order(p2, ids);
    CHECK(o2.size() == 9 && o2[0] == 0 && o2[1] == 8 && o2[2] == 1);
    auto p3 = p; p3.erase(p3.begin() + 3);
    auto o3 = loop::Order(p3, ids);
    CHECK(o3.size() == 7 && loop::Crossings(p3, o3) == 0);

    // Later swaps with the next stick, the last with the first
    std::vector<uint32_t> v = {1, 2, 3, 4};
    CHECK(loop::Later(v, 2) && v[1] == 3 && v[2] == 2);
    CHECK(loop::Later(v, 4) && v[0] == 4 && v[3] == 1);
    CHECK(!loop::Later(v, 77));
    // a stale loop: none of its sticks left (a new road planted in the colour); one left or nothing to go on: not stale
    CHECK(loop::Stale({1, 2, 3}, {7, 8, 9}));
    CHECK(!loop::Stale({1, 2, 3}, {7, 2, 9}) && !loop::Stale({}, {7}) && !loop::Stale({1, 2}, {}));

    // file round trip
    loop::Set s; s.on[2] = true; s.ids[2] = {5, 6, 7}; s.on[7] = true;
    auto r = loop::Read(loop::Write(s));
    CHECK(r.on[2] && r.on[7] && !r.on[0] && r.ids[2].size() == 3 && r.ids[2][2] == 7 && r.ids[7].empty());
    CHECK(!loop::Read("junk\n9 1 2\n").Any());

    // a closed road from live sticks: 8 sticks on a 30 m ring, the game would have made it an open road
    std::vector<stake::Stick> st;
    for (auto& k : p) st.push_back({float(k.x), float(k.z), 10.f, 10.f, 0, k.id});
    stake::Design d; std::vector<uint32_t> none;
    stake::AddArea(d, 1, false, st.data(), st.size(), &none);
    stake::AddArea(d, 2, false, st.data(), st.size());          // the same sticks, the game's order
    CHECK(d.f[0].closed && !d.f[1].closed);
    CHECK(stake::Legs(d.f[0]).size() == 8 && stake::Legs(d.f[1]).size() == 7);
    for (size_t i = 0; i < 8; i++) CHECK(d.f[0].pts[i].id == p[i].id && d.f[0].pts[i].n == int(i + 1));

    auto al = align::Build(d.f[0], 0, [](const stake::P&) { return 15.0; }, 5);
    CHECK(al.closed && al.bends.size() == 8);                  // every stick a bend
    int curved = 0; for (auto& b : al.bends) if (b.st == align::Ok || b.st == align::Reduced) curved++;
    CHECK(curved == 8);
    CHECK(std::hypot(al.path.front().x - al.path.back().x, al.path.front().z - al.path.back().z) < 1e-6);
    auto bs = bank::Make(al, 0.0, 20);
    // every point of the ring is within a few cm of the surface's centreline, and the height is the sticks' 10 m
    double worst = 0, worstH = 0;
    for (int k = 0; k < 360; k++) {
        const double a = 2 * align::kPi * k / 360, x = 29.5 * std::cos(a), z = 29.5 * std::sin(a);
        bank::Where w; double h = 0;
        CHECK(bank::Height(bs, x, z, &h, &w));
        worst = std::max(worst, w.d); worstH = std::max(worstH, std::fabs(h - 10));
    }
    printf("closed ring: worst distance to centreline %.2f m, worst height error %.4f m\n", worst, worstH);
    CHECK(worst < 2.0 && worstH < 1e-6);
    // the open road on the same sticks cuts across: the far side of the ring is not on it
    bank::Where w; double h;
    auto alOpen = align::Build(d.f[1], 1, [](const stake::P&) { return 15.0; }, 5);
    auto bsOpen = bank::Make(alOpen, 0.0, 20);
    int off = 0;
    for (int k = 0; k < 360; k++) {
        const double a = 2 * align::kPi * k / 360;
        if (bank::Height(bsOpen, 29.5 * std::cos(a), 29.5 * std::sin(a), &h, &w) && w.d > 3) off++;
    }
    printf("open road on the same sticks: %d of 360 ring points more than 3 m off it\n", off);
    CHECK(off > 0);

    // a sloped loop: heights follow the sticks round, across the seam too, without a jump
    for (size_t i = 0; i < st.size(); i++) { st[i].mark = float(10 + (i < 4 ? i : 8 - i)); st[i].base = st[i].mark; }
    stake::Design d2; stake::AddArea(d2, 1, false, st.data(), st.size(), &none);
    auto al2 = align::Build(d2.f[0], 0, [](const stake::P&) { return 15.0; }, 5);
    auto bs2 = bank::Make(al2, 0.0, 20);
    double jump = 0, prev = NAN;
    for (int k = 0; k <= 3600; k++) {
        const double a = 2 * align::kPi * k / 3600;
        CHECK(bank::Height(bs2, 30 * std::cos(a), 30 * std::sin(a), &h));
        if (std::isfinite(prev)) jump = std::max(jump, std::fabs(h - prev));
        prev = h;
    }
    printf("sloped loop: largest step between points 5 cm apart %.4f m\n", jump);
    CHECK(jump < 0.05);


    // ---- Wave 5: a loop against the Wave 1-4 code (wrap-around legs, edges, CHECK DESIGN, profile, New Road, undo)
    {
        // a 40 m square loop, placed round: R1 (0,0) R2 (40,0) R3 (40,40) R4 (0,40); the closing leg R4 -> R1 runs along x = 0
        stake::Stick sq[4] = {{0, 0, 10, 10, 0, 21}, {40, 0, 10, 10, 0, 22}, {40, 40, 10, 10, 0, 23}, {0, 40, 10, 10, 0, 24}};
        stake::Design ds; std::vector<uint32_t> none;
        stake::AddArea(ds, 0, false, sq, 4, &none);
        const stake::Feature& L = ds.f[0];
        CHECK(L.closed && L.pts.size() == 4);
        auto legs = stake::Legs(L);
        CHECK(legs.size() == 4 && legs.back().first == 3 && legs.back().second == 0);   // the wrap-around leg
        double y = 0; std::string on;
        CHECK(stake::Elevation(ds, 0.5, 20, 2, &y, &on) && std::fabs(y - 10) < 1e-9);  // on the closing leg only

        // the stored order wins over the placing order; a stick the stored list does not name goes in where it adds least
        std::vector<loop::Pt> lp = {{0, 0, 21}, {40, 0, 22}, {40, 40, 23}, {0, 40, 24}};
        auto o = loop::Order(lp, {21, 24, 23, 22});              // the other way round
        CHECK(o.size() == 4 && o[1] == 3 && o[2] == 2 && o[3] == 1);
        // undo of a delete: the stick comes back through the game with a NEW id (undo.h). The order kept the others;
        // the re-planted one slots back between the same neighbours (here mid closing leg: between R4 and R1)
        std::vector<loop::Pt> lu = {{0, 0, 21}, {40, 0, 22}, {40, 40, 23}, {0, 40, 24}, {0, 20, 99}};
        auto ou = loop::Order(lu, {21, 22, 23, 24});
        CHECK(ou.size() == 5 && ou[4] == 4 && loop::Crossings(lu, ou) == 0);
        lu[4] = {20, -2, 98};                                     // ... and one beside the first leg: between R1 and R2
        ou = loop::Order(lu, {21, 22, 23, 24});
        CHECK(ou.size() == 5 && ou[0] == 0 && ou[1] == 4 && ou[2] == 1);

        // the edges at the seam: the road's edge lines meet where the loop closes (no gap, no jump)
        auto al = align::Build(L, 0, [](const stake::P&) { return 10.0; }, 5);
        auto bs = bank::Make(al, 0.0, 20);
        bank::Edge l0, r0, l1, r1;
        CHECK(al.closed && bs.total > 100);
        CHECK(bank::Edges(bs, 0, 3, &l0, &r0) && bank::Edges(bs, bs.total, 3, &l1, &r1));
        CHECK(std::hypot(l0.x - l1.x, l0.z - l1.z) < 0.05 && std::hypot(r0.x - r1.x, r0.z - r1.z) < 0.05);
        CHECK(std::fabs(l0.y - l1.y) < 1e-6 && std::fabs(r0.y - r1.y) < 1e-6);
        double worst = 0; bank::Edge pl, pr;                        // and nowhere along the loop do the edges jump
        for (int k = 0; k <= 2000; k++) {
            bank::Edge a, b;
            if (!bank::Edges(bs, bs.total * k / 2000, 3, &a, &b)) { worst = 1e9; break; }
            if (k) worst = std::max(worst, std::max(std::hypot(a.x - pl.x, a.z - pl.z), std::hypot(b.x - pr.x, b.z - pr.z)));
            pl = a; pr = b;
        }
        printf("square loop: %.1f m round, largest edge step %.3f m\n", bs.total, worst);
        CHECK(worst < 0.5);

        // CHECK DESIGN: the closing leg's grade, a bend at the first stick, no "ends" near another road
        stake::Stick st2[4] = {sq[0], sq[1], sq[2], sq[3]};
        st2[3].mark = 20;                                           // R4 10 m up: R3-R4 and R4-R1 are 25 %
        stake::Design dv; stake::AddArea(dv, 0, false, st2, 4, &none);
        stake::Stick bl[2] = {{-1.5f, -1.5f, 10, 10, 0, 31}, {-30, -30, 10, 10, 0, 32}};   // Blue ends 2 m from R1
        stake::AddArea(dv, 1, false, bl, 2);
        validate::Input vi; vi.design = &dv; vi.settings.vehicleMinRadius = 12; vi.settings.minGap = 0;
        vi.settings.gradeOkPct = 10; vi.settings.gradeMaxPct = 15;
        vi.bendRadius = [](size_t f, size_t) { return f == 0 ? 8.0 : 0.0; };
        auto rep = validate::Check(vi);
        int closing = 0, bends = 0, loopEnds = 0, blueEnd = 0;
        for (auto& f : rep.findings) {
            if (f.code == "grade-max" && f.refs.size() == 2 && f.refs[0].id == 24 && f.refs[1].id == 21) closing++;
            if (f.code == "bend-radius" && f.refs.size() == 1 && f.refs[0].area == 0) bends++;
            if ((f.code == "join-near-miss" || f.code == "join-height") && f.refs.size() == 1 && f.refs[0].area == 0) loopEnds++;
            if (f.code == "join-near-miss" && f.refs.size() == 1 && f.refs[0].id == 31) blueEnd++;
        }
        CHECK(closing == 1);                                        // R4 -> R1 is checked
        CHECK(bends == 4);                                          // every stick of a loop is a bend, R1 and R4 too
        CHECK(loopEnds == 0);                                       // a loop has no ends to join
        CHECK(blueEnd == 1);                                        // another road's end near the loop still is
        CHECK(!rep.Has("road-short"));

        // PROFILE: on round the closing leg, back to R1 at the loop's full length
        auto pr0 = profile::Build(L, nullptr, nullptr, 2);
        CHECK(pr0.sticks.size() == 5 && pr0.sticks.back().id == 21 && std::fabs(pr0.sticks.back().chain - 160) < 1e-6);
        CHECK(pr0.grades.size() == 4 && std::fabs(pr0.samples.back().chain - 160) < 1e-6);

        // New Road: a loop's colour cannot be continued (no end), and its closing leg snaps like any leg; no endpoints
        std::string why;
        auto t = dtools::ResolveColour(ds, 0, true, 0, &why);
        CHECK(t.area < 0 && why.find("loop road") != std::string::npos);
        dtools::SnapCtx c; c.design = &ds; c.colour = 2; c.minGap = 0.5;
        c.ground = [](double, double, double* gy) { *gy = 5; return true; };
        auto cands = dtools::FindSnaps(c, 1.5, 12);                 // beside the closing leg (an open road has no leg here)
        CHECK(!cands.empty() && cands[0].kind == dtools::SnapKind::Centreline && std::fabs(cands[0].x) < 1e-6 && std::fabs(cands[0].z - 12) < 1e-6);
        cands = dtools::FindSnaps(c, 0.3, 0.3);                     // at R1: a stick, not a road end
        bool endpoint = false; for (auto& k : cands) endpoint = endpoint || k.kind == dtools::SnapKind::Endpoint;
        CHECK(!endpoint && cands[0].kind == dtools::SnapKind::Stick);
    }


    // ---- R-LOOP-1: a load settling must not overwrite this save's loop order with the last save's sticks
    {
        loop::Set ls; ls.on[0] = true; ls.ids[0] = {21, 24, 23, 22};   // this save: a hand-fixed order (the other way round)
        // the last save's Red sticks are still read for a moment: built in their own order, none of this save's ids
        stake::Stick old[4] = {{0, 0, 5, 5, 0, 7}, {9, 0, 5, 5, 0, 8}, {9, 9, 5, 5, 0, 9}, {0, 9, 5, 5, 0, 6}};
        stake::Design dOld; stake::AddArea(dOld, 0, false, old, 4, &ls.ids[0]);
        std::vector<uint32_t> built; for (auto& q : dOld.f[0].pts) built.push_back(q.id);
        CHECK(!loop::Sync(ls, 0, built, true));                  // settling: kept
        CHECK((ls.ids[0] == std::vector<uint32_t>{21, 24, 23, 22}));
        CHECK(loop::StaleIds(ls.ids[0], old, 4));                 // (and LiveSticks' stale check would drop it: it waits too)
        // then this save's sticks: built in the stored order, nothing to write
        stake::Stick cur[4] = {{0, 0, 10, 10, 0, 21}, {40, 0, 10, 10, 0, 22}, {40, 40, 10, 10, 0, 23}, {0, 40, 10, 10, 0, 24}};
        stake::Design dCur; stake::AddArea(dCur, 0, false, cur, 4, &ls.ids[0]);
        built.clear(); for (auto& q : dCur.f[0].pts) built.push_back(q.id);
        CHECK((built == std::vector<uint32_t>{21, 24, 23, 22}) && !loop::Sync(ls, 0, built, false));
        CHECK(!loop::StaleIds(ls.ids[0], cur, 4));
        // once settled a real change is kept: a stick added is slotted in (a deleted one stays held for undo: below)
        built = {21, 24, 25, 23, 22};
        CHECK(loop::Sync(ls, 0, built, false) && ls.ids[0] == built);
        CHECK(!loop::Sync(ls, 3, built, false));                  // not a loop colour: nothing
        // StaleIds agrees with Stale
        CHECK(!loop::StaleIds(std::vector<uint32_t>{}, cur, 4) && !loop::StaleIds(ls.ids[0], cur, 0));
    }

    // ---- R-LOOP-4: a ramp on a loop runs between FROM and TO in the loop's stick order (R1, R2 ...), never across the
    // seam (the last stick back to the first); TO before FROM is the same stretch (lo..hi)
    {
        stake::Stick sq[6]; for (int i = 0; i < 6; i++) { const double t = 2 * align::kPi * i / 6; sq[i] = {float(30 * std::cos(t)), float(30 * std::sin(t)), float(10 + i), float(10 + i), 0, uint32_t(40 + i)}; }
        stake::Design dr; std::vector<uint32_t> none; stake::AddArea(dr, 0, false, sq, 6, &none);
        const auto& pts = dr.f[0].pts;
        auto fw = ramp::Make2(pts, 1, 4), bw = ramp::Make2(pts, 4, 1);
        CHECK(fw.ok && bw.ok && fw.plan.lo == 1 && fw.plan.hi == 4 && bw.plan.lo == 1 && bw.plan.hi == 4);
        CHECK(fw.plan.to.size() == 2 && fw.plan.to[0].first == 2 && fw.plan.to[1].first == 3);   // R3, R4 between: not R6, R1
        auto seam = ramp::Make2(pts, 5, 0);                       // R6 to R1 are neighbours across the seam: the ramp runs
        CHECK(seam.ok && seam.plan.to.size() == 4);               // the long way, R2..R5 between (stick order, not the seam)
    }


    // ---- Gemini round 2, confirmed loop items
    {
        // #11: undo of a delete puts the stick back in its slot; undo of CLEAR keeps the loop
        loop::Set ls; ls.on[0] = true; ls.ids[0] = {1, 2, 3, 4, 5};
        CHECK((loop::Merge({1, 2, 3, 4, 5}, {1, 2, 4, 5}) == std::vector<uint32_t>{1, 2, 3, 4, 5}));   // 3 deleted: kept in place
        CHECK((loop::Merge({1, 2, 3, 4, 5}, {1, 2, 4, 6, 5}) == std::vector<uint32_t>{1, 2, 3, 4, 6, 5}));   // and a new one slotted in
        CHECK((loop::Merge({1, 2, 3}, {}) == std::vector<uint32_t>{1, 2, 3}));
        CHECK(!loop::Sync(ls, 0, {1, 2, 4, 5}, false));          // a delete alone: nothing to write, 3 still held
        CHECK(loop::Remap(ls, 0, 3, 9) && (ls.ids[0] == std::vector<uint32_t>{1, 2, 9, 4, 5}));
        CHECK(!loop::Remap(ls, 0, 77, 78) && !loop::Remap(ls, 3, 1, 8));
        // the replanted stick 9 sits where it adds least BETWEEN 4 AND 5, but the loop keeps it between 2 and 4
        std::vector<loop::Pt> pp = {{0, 0, 1}, {10, 0, 2}, {20, 10, 4}, {10, 20, 5}, {19, 11, 9}};
        auto oo = loop::Order(pp, ls.ids[0]);
        CHECK(oo.size() == 5 && pp[oo[2]].id == 9 && pp[oo[1]].id == 2 && pp[oo[3]].id == 4);
        loop::Set cl; cl.on[2] = true; cl.ids[2] = {11, 12, 13, 14};   // CLEAR on a loop, then undo: new ids for all four
        const uint32_t nw[4] = {31, 32, 33, 34};
        for (int k = 0; k < 4; k++) loop::Remap(cl, 2, 11 + k, nw[k]);
        struct Id { uint32_t id; } now[4] = {{31}, {32}, {33}, {34}};
        CHECK(!loop::StaleIds(cl.ids[2], now, 4) && (cl.ids[2] == std::vector<uint32_t>{31, 32, 33, 34}));
        // the game saved: deleted ids go; an empty colour keeps them (undo of CLEAR across a save)
        loop::Set pr; pr.on[1] = true; pr.ids[1] = {1, 2, 3};
        CHECK(loop::Prune(pr, 1, {1, 3}) && (pr.ids[1] == std::vector<uint32_t>{1, 3}));
        CHECK(!loop::Prune(pr, 1, {}) && pr.ids[1].size() == 2);
        // #10: loops come from the save's own file, beside its radii
        CHECK(loop::FileBeside("C:\\x\\site\\s1_curve_radii.txt") == "C:\\x\\site\\s1_loops.txt" && loop::FileBeside("junk.txt").empty());

        stake::Stick sq[4] = {{0, 0, 10, 10, 0, 21}, {40, 0, 11, 11, 0, 22}, {40, 40, 12, 12, 0, 23}, {0, 40, 13, 13, 0, 24}};
        stake::Design ds; std::vector<uint32_t> none; stake::AddArea(ds, 0, false, sq, 4, &none);
        const stake::Feature& L = ds.f[0];
        // #13: the LandXML line closes, the csv lists each stick once
        std::vector<stake::P> line, every;
        stake::ExportPoints(L, &line, &every);
        CHECK(line.size() == 5 && line.back().id == 21 && every.size() == 4);
        stake::Design dOpen; stake::AddArea(dOpen, 1, false, sq, 4);
        stake::ExportPoints(dOpen.f[0], &line, &every);
        CHECK(line.size() == 4 && every.size() == 4);
        stake::Design dPad; stake::AddArea(dPad, 2, true, sq, 4);
        stake::ExportPoints(dPad.f[0], &line, &every);
        CHECK(line.size() == 5 && every.size() == 4);
        // #8: a stretch from R1 is shaded from chainage 0, not from the closing leg's repeat of R1
        auto road = profile::Build(L, nullptr, nullptr, 2);
        double x0, x1;
        CHECK(profile::StretchSpan(road, 21, 23, &x0, &x1) && x0 == 0 && std::fabs(x1 - 80) < 1e-6);
        CHECK(!profile::StretchSpan(road, 21, 99, &x0, &x1));
        // #26 (part): a too-tight bend beside the seam names a real stick round the loop, never "R0"
        stake::Stick tri[3] = {{0, 0, 10, 10, 0, 51}, {12, 0, 10, 10, 0, 52}, {6, 9, 10, 10, 0, 53}};
        stake::Design dt; stake::AddArea(dt, 0, false, tri, 3, &none);
        auto at = align::Build(dt.f[0], 0, [](const stake::P&) { return 200.0; }, 5, 50);
        int tight = 0, r0 = 0;
        for (auto& b : at.bends) if (b.st == align::Tight) { tight++; if (b.note.find("R0 ") != std::string::npos) r0++; }
        printf("tight loop: %d tight bend(s)\n", tight);
        CHECK(tight > 0 && r0 == 0);
    }


    // #26: the cross-slope runs on across a loop's seam: run-offs longer than the seam leg's tangent
    {
        stake::Stick sq[4] = {{0, 0, 10, 10, 0, 61}, {40, 0, 10, 10, 0, 62}, {40, 40, 10, 10, 0, 63}, {0, 40, 10, 10, 0, 64}};
        stake::Design ds; std::vector<uint32_t> none; stake::AddArea(ds, 0, false, sq, 4, &none);
        auto al = align::Build(ds.f[0], 0, [](const stake::P&) { return 10.0; }, 5);
        auto bs = bank::Make(al, 6.0, 40.0);
        CHECK(bs.closed && bs.Banked());
        const double a0 = bank::Cross(bs, 1e-6), a1 = bank::Cross(bs, bs.total - 1e-6);
        bank::Surface open = bs; open.closed = false;
        const double o0 = bank::Cross(open, 1e-6), o1 = bank::Cross(open, bs.total - 1e-6);
        printf("seam cross-slope: loop %.4f / %.4f, unwrapped %.4f / %.4f\n", a0, a1, o0, o1);
        CHECK(std::fabs(a0 - a1) < 1e-6);                         // no step at the seam
        CHECK(std::fabs(a0) > 0.01);                              // the run-offs do reach it (the test bites: unwrapped below)
        CHECK(std::fabs(o0 - a0) > 1e-3 || std::fabs(o1 - a1) > 1e-3);
        double jump = 0, prev = NAN;                              // and nowhere round the loop a step
        for (int k = 0; k <= 4000; k++) { const double q = bank::Cross(bs, bs.total * k / 4000); if (std::isfinite(prev)) jump = std::max(jump, std::fabs(q - prev)); prev = q; }
        CHECK(jump < 0.005);
    }

    if (g_fail) { printf("%d FAILED\n", g_fail); return 1; }
    printf("loop_test: all passed\n");
    return 0;
}
