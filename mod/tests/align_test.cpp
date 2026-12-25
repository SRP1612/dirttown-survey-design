#include <array>
#include "../src/align.h"
#include <cstdio>
static stake::Feature F(std::initializer_list<std::array<double,3>> v) {
    stake::Feature f; f.name = "Black road"; f.area = 4; int n = 0;
    for (auto& q : v) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = n + 1; f.pts.push_back(p); }
    return f;
}
static void Show(const char* t, const stake::Feature& f, double R, align::Tie ts = {}, align::Tie te = {}) {
    auto a = align::Build(f, 0, [&](const stake::P&) { return R; }, 5, 2, ts, te);
    printf("== %s (R %g): %zu bends, %zu rings, warn %zu\n", t, R, a.bends.size(), a.rings.size(), a.warn.size());
    for (auto& w : a.warn) printf("   warn: %s\n", w.c_str());
    for (auto& b : a.bends) printf("   PI %d st %d delta %.1f R %.2f T %.2f L %.2f pc (%.2f,%.2f,%.2f) pt (%.2f,%.2f,%.2f) c (%.2f,%.2f) %s\n",
        b.n, b.st, b.delta*180/align::kPi, b.R, b.T, b.L, b.pc.x, b.pc.z, b.pc.y, b.pt.x, b.pt.z, b.pt.y, b.cx, b.cz, b.note.c_str());
    for (auto& r : a.rings) printf("   ring %d %s (%.2f, %.2f, %.2f) dist-to-centre-check\n", r.num, r.tag.c_str(), r.p.x, r.p.z, r.p.y);
}
int main() {
    Show("90 deg", F({{0,0,10},{20,0,10},{20,20,12}}), 10);
    Show("90 deg, R too big", F({{0,0,10},{20,0,10},{20,20,12}}), 50);
    Show("straight", F({{0,0,10},{10,0,10},{20,0,10}}), 10);
    Show("U-turn", F({{0,0,10},{20,0,10},{0,1,10}}), 10);
    Show("tight", F({{0,0,10},{1,0,10},{1,1,10}}), 10);
    Show("overlap", F({{0,0,10},{10,0,10},{10,0,10},{10,10,10}}), 5);
    Show("S two bends", F({{0,0,10},{20,0,10},{20,10,10},{40,10,10}}), 20);
    // a branch from a main road running east along z = 0 (grade +2 %): the branch starts on it at x = 30 and goes
    // north-east; tied, its first stick is a bend leaving the main road on a tangent (PC on z = 0, west of x = 30)
    align::Tie t; t.on = true; t.dx = 1; t.dz = 0; t.grade = 0.02; t.avail = 30; t.to = "Black road";
    Show("tie-in start", F({{30,0,10.6},{45,-15,11},{60,-15,11}}), 10, t);
    // the same branch arriving: its last stick on the main road, joining eastward
    align::Tie e; e.on = true; e.dx = 1; e.dz = 0; e.grade = 0.02; e.avail = 20; e.to = "Black road";
    Show("tie-in end", F({{0,-15,11},{15,-15,11},{30,0,10.6}}), 10, {}, e);
    Show("tie-in, 2 sticks", F({{30,0,10.6},{45,-15,11}}), 8, t);
    // every bend that is not straight has a radius for the design check: a curve's R, a tight bend's fitting radius, a sharp turn's
    int bad = 0;
    auto R = [](const stake::Feature& f, double want) { return align::Build(f, 0, [&](const stake::P&) { return want; }, 5, 2, {}, {}); };
    auto ok = R(F({{0,0,10},{20,0,10},{20,20,12}}), 10); if (ok.bends[0].st != align::Ok || ok.bends[0].fitR != ok.bends[0].R || !(ok.bends[0].fitR > 0)) { printf("FAIL ok fitR\n"); bad++; }
    auto ti = R(F({{0,0,10},{1,0,10},{1,1,10}}), 10); if (ti.bends[0].st != align::Tight || !(ti.bends[0].fitR > 0 && ti.bends[0].fitR < 2)) { printf("FAIL tight fitR %g\n", ti.bends[0].fitR); bad++; }
    auto sh = R(F({{0,0,10},{20,0,10},{0,1,10}}), 10); if (sh.bends[0].st != align::Sharp || !(sh.bends[0].fitR > 0 && sh.bends[0].fitR < 2)) { printf("FAIL sharp fitR %g\n", sh.bends[0].fitR); bad++; }
    auto st = R(F({{0,0,10},{10,0,10},{20,0,10}}), 10); if (st.bends[0].fitR != 0) { printf("FAIL straight fitR\n"); bad++; }
    // #54: the edit limit (capR) is what the fitter gives a bend asking for more, neighbours unchanged
    auto Rs = [](const stake::Feature& f, std::function<double(const stake::P&)> r) { return align::Build(f, 0, r, 5, 2, {}, {}); };
    auto near = [](double a, double b) { return std::fabs(a - b) < 1e-3; };
    {
        auto a = R(F({{0,0,10},{20,0,10},{20,20,12}}), 10);                     // 90 deg, 20 m legs: R 20 fits in full
        if (!near(a.bends[0].capR, 20)) { printf("FAIL cap 90 %g\n", a.bends[0].capR); bad++; }
        auto big = R(F({{0,0,10},{20,0,10},{20,20,12}}), 50);
        if (big.bends[0].st != align::Reduced || !near(big.bends[0].R, big.bends[0].capR)) { printf("FAIL cap reduced %g %g\n", big.bends[0].R, big.bends[0].capR); bad++; }
        double to = 50;                                                           // typed over the limit: stops at it
        if (align::LimitRadius(a.bends[0], 0, to) != align::RadiusEdit::Change || !near(to, 20)) { printf("FAIL typed clamp %g\n", to); bad++; }
        to = 25;                                                                  // a step up at the limit: nothing to do
        if (align::LimitRadius(big.bends[0], 1, to) != align::RadiusEdit::Limit) { printf("FAIL limit no-op\n"); bad++; }
        to = 15;                                                                  // a step down from a saved request over the limit
        if (align::LimitRadius(big.bends[0], -1, to) != align::RadiusEdit::Change || !near(to, 15) || !near(align::CurrentRadius(big.bends[0]), 20)) { printf("FAIL step down\n"); bad++; }
        if (align::StepRadius(12, 1, false) != 15 || align::StepRadius(12, -1, false) != 10 || align::StepRadius(12, 1, true) != 13 ||
            align::StepRadius(200, 1, false) != 200 || align::StepRadius(3, -1, false) != 3 || align::StepRadius(3.4, -1, true) != 3) { printf("FAIL step radius\n"); bad++; }
        to = 2;                                                                   // never under the smallest edit radius
        if (align::LimitRadius(a.bends[0], -1, to) != align::RadiusEdit::Change || !near(to, align::kMinEditR)) { printf("FAIL floor %g\n", to); bad++; }
    }
    {   // a shared 10 m leg: the neighbour keeps its 4 m tangent, so this bend may take the other 6
        const auto f = F({{0,0,10},{20,0,10},{20,10,10},{40,10,10}});
        auto a = Rs(f, [](const stake::P& q) { return q.n == 2 ? 4.0 : 4.0; });
        if (!near(a.bends[0].capR, 6)) { printf("FAIL shared cap %g\n", a.bends[0].capR); bad++; }
        auto at = Rs(f, [](const stake::P& q) { return q.n == 2 ? 6.0 : 4.0; });   // asking the limit: both in full
        if (at.bends[0].st != align::Ok || !near(at.bends[0].R, 6) || !near(at.bends[1].R, 4)) { printf("FAIL shared at cap %d %g %g\n", at.bends[0].st, at.bends[0].R, at.bends[1].R); bad++; }
        auto both = Rs(f, [](const stake::P&) { return 20.0; });                  // both over half the leg: half each
        if (!near(both.bends[0].capR, 5) || !near(both.bends[0].R, 5)) { printf("FAIL half cap %g\n", both.bends[0].capR); bad++; }
    }
    {   // too tight for the smallest edit radius: refused, the sticks must move
        auto t = R(F({{0,0,10},{1,0,10},{1,1,10}}), 10);
        double to = 5;
        if (align::LimitRadius(t.bends[0], 1, to) != align::RadiusEdit::NoFit) { printf("FAIL tight nofit\n"); bad++; }
        auto s = R(F({{0,0,10},{20,0,10},{0,1,10}}), 10);
        if (align::LimitRadius(s.bends[0], -1, to) != align::RadiusEdit::NoFit) { printf("FAIL sharp nofit\n"); bad++; }
        auto st2 = R(F({{0,0,10},{10,0,10},{20,0,10}}), 10);
        to = 80;                                                                  // straight: the request is kept for later
        if (align::LimitRadius(st2.bends[0], 1, to) != align::RadiusEdit::Change || to != 80) { printf("FAIL straight keep\n"); bad++; }
    }
    {   // a loop: every bend's limit is attained in full when asked for, the seam-side ones too
        stake::Feature f = F({{0,0,10},{60,0,10},{60,40,10},{0,40,10}}); f.closed = true;
        auto a = Rs(f, [](const stake::P&) { return 10.0; });
        for (size_t k = 0; k < a.bends.size(); k++) {
            const int n = a.bends[k].n; if (!n) continue;
            const double cap = a.bends[k].capR;
            auto at = Rs(f, [&](const stake::P& q) { return q.n == n ? cap : 10.0; });
            for (auto& b : at.bends) if (b.n == n && (b.st != align::Ok || !near(b.R, cap))) { printf("FAIL loop cap n%d st %d R %g cap %g\n", n, b.st, b.R, cap); bad++; }
        }
    }
    {   // Unequal requests on the longest leg used to split it 15/5 despite a 10/10 edit limit.
        auto f = F({{0,0,1},{20,0,1},{20,20,1},{0,20,1}}); f.closed = true;
        for (int first : {1, 2}) {
            auto build = [&](double r) { return Rs(f, [&](const stake::P& q) {
                return q.n == first ? r : q.n <= 2 ? 10. : 4.;
            }); };
            auto a = build(30);
            for (const auto& b : a.bends) if (b.n <= 2) {
                if (!near(b.R, 10) || !near(b.capR, 10)) { printf("FAIL loop seam split\n"); ++bad; }
                if (b.n != first) continue;
                double to = align::CurrentRadius(b) - 1;
                if (align::LimitRadius(b, -1, to) != align::RadiusEdit::Change || !near(to, 9)) ++bad;
                for (const auto& next : build(to).bends) if (next.n == first && !near(next.R, 9)) ++bad;
            }
        }
    }
    printf("align: %d failed\n", bad);
    return bad ? 1 : 0;
}
