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
    printf("align: %d failed\n", bad);
    return bad ? 1 : 0;
}
