// loop_test.cpp - loop.h (closed road order, tidy, file), and a closed road through align.h / bank.h / stakeout.h
#include <array>
#include "../src/bank.h"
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

int main() {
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

    if (g_fail) { printf("%d FAILED\n", g_fail); return 1; }
    printf("loop_test: all passed\n");
    return 0;
}
