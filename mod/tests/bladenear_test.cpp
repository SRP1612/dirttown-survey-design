// bladenear_test.cpp - the "Nearest" hold colour (src/bladehook.h NearRoad): a curved road keeps the hold within
// reach of its centreline; anywhere else (a pad beside it, past its ends, the game's sticks changed) the game decides.
// The layout is the 2026-12-14 session's: the red road's 4 sticks (F8 dumps, road order) and the D11's positions.
#include <array>
#include "../src/bladehook.h"
#include <cstdio>
#include <vector>

static int g_fail = 0;
static void Is(const char* what, int got, int want) {
    const bool ok = got == want;
    if (!ok) g_fail++;
    printf("%s %-62s %d (want %d)\n", ok ? "ok  " : "FAIL", what, got, want);
}

int main() {
    // the red road in road order (x, z, y); the bend at (357.9, 184.6) had R 200 in game, here every bend gets 60
    // so each one fits between its short neighbours (what matters is that the road is curved)
    stake::Feature f; f.name = "Red road"; f.area = 0;
    const std::array<double, 3> pts[] = {{288.953, 83.889, 12.0}, {327.468, 128.544, 17.1}, {357.926, 184.643, 28.48}, {361.580, 192.370, 30.46}};
    int n = 0;
    for (auto& q : pts) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = 100 + n; f.pts.push_back(p); }
    const auto al = align::Build(f, 0, [](const stake::P&) { return 60.0; }, 5);
    const bank::Surface s = bank::Make(al, 0, 20);
    if (!s.Curved()) { printf("FAIL the test road has no curve\n"); return 1; }

    // the game's stick object, as ReadArea reads it: area 0 a road of 4 sticks, the rebuild generation at +0x1A10
    std::vector<uint8_t> mem(0x1A20 + 4 * 24);
    const uintptr_t g = (uintptr_t)mem.data();
    auto setArea = [&](int area, uint8_t mode, size_t count) {
        uint8_t* blk = mem.data() + 0x1610 + area * 0x20;
        blk[0] = mode;
        const uintptr_t b = g + 0x1A20, e = b + count * 24;
        memcpy(blk + 8, &b, 8); memcpy(blk + 16, &e, 8);
    };
    auto setGen = [&](uint32_t gen) { memcpy(mem.data() + 0x1A10, &gen, 4); };
    setArea(0, 1, 4); setGen(7);

    blade::Snap sn; sn.g = g; sn.reach = 5;
    auto& a = sn.a[0]; a.on = true; a.pad = false; a.gen = 7; a.count = 4; a.s = s;

    Is("dozer at 23:26:23 (346.3, 169.1), game said blue: red road", blade::NearRoad(sn, 346.3f, 169.1f), 0);
    Is("dozer at 23:26:42 (347.0, 156.7), game said blue: red road", blade::NearRoad(sn, 347.0f, 156.7f), 0);
    Is("in the blue dugout (357.0, 160.3), 11 m off the road: the game's", blade::NearRoad(sn, 357.0f, 160.3f), -1);
    Is("far past the road's first stick (260, 50): the game's", blade::NearRoad(sn, 260.f, 50.f), -1);
    sn.reach = 2;
    Is("reach 2 m: (347.0, 156.7) is 3.7 m off: the game's", blade::NearRoad(sn, 347.0f, 156.7f), -1);
    sn.reach = 5;
    auto& b = sn.a[1]; b.gen = 7; b.count = 3; b.pad = true;
    setArea(1, 0, 3);
    b.p = padtrim::Make({{340,150,0},{355,150,0},{347,165,0}}, {{0,1,2}});
    blade::NearTrace t;
    Is("road interior wins over overlapping pad", blade::NearRoad(sn,347,156.7f,1,&t), 0);
    sn.reach = t.distance + 0.5;
    Is("extra metre yields to untrimmed pad", blade::NearRoad(sn,347,156.7f,1), -1);
    b.on = true;
    Is("extra metre yields to trimmed pad", blade::NearRoad(sn,347,156.7f,1), -1);
    b.p = {};
    Is("cut triangle cannot claim shoulder", blade::NearRoad(sn,347,156.7f,1), 0);
    sn.reach = 5;
    b = a; setArea(1, 1, 4);
    Is("equal curves respect game colour", blade::NearRoad(sn,347,156.7f,0), 0);
    b.on = false;
    f.pts.resize(2); f.pts[0].x = f.pts[1].x = 347;
    f.pts[0].z = 150; f.pts[1].z = 165;
    b.count = 2; setArea(1, 1, 2);
    b.s = bank::Make(align::Build(f, 0, [](const stake::P&) { return 0.0; }, 5), 0, 20);
    Is("closer straight road keeps game choice", blade::NearRoad(sn,347,156.7f,1), -1);
    Is("straight road beyond end cannot claim curve", blade::NearRoad(sn,346.3f,169.1f,1), 0);
    setGen(8);
    Is("the game rebuilt since the snapshot: the game's", blade::NearRoad(sn, 346.3f, 169.1f), -1);
    setGen(7); setArea(0, 0, 4);
    Is("the colour is a pad now: the game's", blade::NearRoad(sn, 346.3f, 169.1f), -1);
    setArea(0, 1, 4); a.pad = true;
    Is("a trimmed pad in the snapshot is not a road: the game's", blade::NearRoad(sn, 346.3f, 169.1f), -1);

    printf(g_fail ? "%d FAILED\n" : "bladenear: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
