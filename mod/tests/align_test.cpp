#include <array>
#include "../src/align.h"
#include <cstdio>
static stake::Feature F(std::initializer_list<std::array<double,3>> v) {
    stake::Feature f; f.name = "Black road"; f.area = 4; int n = 0;
    for (auto& q : v) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = n + 1; f.pts.push_back(p); }
    return f;
}
static void Show(const char* t, const stake::Feature& f, double R) {
    auto a = align::Build(f, 0, [&](const stake::P&) { return R; }, 5);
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
}
