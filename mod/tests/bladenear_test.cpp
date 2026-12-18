// bladenear_test.cpp - the "Nearest" hold colour (src/bladehook.h NearRoad): a curved road keeps the hold within
// reach of its centreline; anywhere else (a pad beside it, past its ends, the game's sticks changed) the game decides.
// The layout is the 2026-12-14 session's: the red road's 4 sticks (F8 dumps, road order) and the D11's positions.
#ifndef NOMINMAX
#define NOMINMAX
#endif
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

struct Probe {
    float z, centre = 0, left = 0, right = 0, grid = 0;
    bool invalidate = false;
    int area = 0;
};
static void* Read(void* out, void* game, void*) {
    auto& p = *(Probe*)out;
    auto* g = (uint8_t*)game;
    auto sample = [&](int site, float z, float* y) {
        auto fn = (blade::GradFn)blade::kHooks[site];
        if (!fn(g + 0x1618 + p.area * 32, g + 0x1710 + p.area * 96, g + 0x1A3C,
                10, z, y, nullptr, nullptr)) ++g_fail;
    };
    sample(2, p.z, &p.centre);
    sample(0, p.z, &p.grid);
    if (p.invalidate) blade::Publish(std::make_shared<blade::Snap>(*blade::g_snap));
    sample(3, p.z - 2, &p.left);
    sample(4, p.z + 2, &p.right);
    return out;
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

    // A flat road at 10 m, and a pad at 20 m covering the entire shoulder.
    float step = .02f; memcpy(mem.data() + 0x1A3C, &step, 4);
    auto road = [&](double z, double y) {
        f.pts = {{0,z,y},{20,z,y}};
        return bank::Make(align::Build(f, 0, [](const stake::P&) { return 0.; }, 5), 0, 20);
    };
    a.pad = false; a.count = 2; a.s = road(0,10); setArea(0,1,2);
    b.pad = b.on = true; b.count = 3; setArea(1,0,3);
    b.p = padtrim::Make({{0,0,20},{20,0,20},{10,20,20}}, {{0,1,2}});
    blade::Publish(std::make_shared<blade::Snap>(sn));
    blade::g_on = true; blade::originalRead = Read;
    std::vector<uint8_t> machine(0x600);
    auto probe = [&](float z, int colour = -1, int area = 0, bool invalidate = false) {
        memcpy(machine.data() + 0x5DC, &colour, 4);
        Probe p{z}; p.invalidate = invalidate; p.area = area;
        blade::ReadHook(&p, mem.data(), machine.data());
        if (blade::current || p.grid != (area ? 20 : 10)) ++g_fail;
        return p;
    };
    for (int i = 0; i <= 100; ++i) {
        const float z = 4 + i * .01f;
        const auto p = probe(z);
        if (!(p.centre >= 10 && p.centre <= 20) || p.left != p.centre || p.right != p.centre ||
            p.centre != probe(z,-1,1).centre || p.centre != probe(z).centre ||
            (i && (p.centre < probe(z-.01f).centre || p.centre - probe(z-.01f).centre > .151f))) ++g_fail;
    }
    Is("road edge", int(probe(4).centre), 10);
    Is("half shoulder", int(probe(4.5f).centre), 15);
    Is("beyond shoulder follows pad despite cached road", int(probe(6).centre), 20);
    Is("fixed road stays exact", int(probe(4.5f,0).centre), 10);
    Is("fixed pad stays exact", int(probe(4.5f,1,1).centre), 20);
    Is("republished snapshot cancels end weights", int(probe(4.5f,-1,0,true).left), 10);
    blade::Readout end{g};
    Is("half metre before road end blends with pad", blade::Weights(end,sn,0,19.5,0), 1);
    Is("equal shares at half metre", int(end.weight[1]*100), 50);
    for (int site : {2,3,4})
        blade::g_orig[site] = [](const void* st, const void* ca, const void* ctx, float, float,
                                float* h, float*, float*) {
            uintptr_t base; int colour;
            if (!blade::Identify(st,ca,ctx,&base,&colour) || colour != 1) return false;
            *h = 24;
            return true;
        };
    b.on = false;
    blade::Publish(std::make_shared<blade::Snap>(sn));
    Is("untrimmed pad uses chained sampler", int(probe(4.5f).centre), 17);
    b.on = true;
    setArea(1,0,4);
    Is("changed pad count invalidates blend", int(probe(4.5f).centre), 10);
    b.pad = false; b.count = 2; b.s = road(4,20); setArea(1,1,2);
    blade::Publish(std::make_shared<blade::Snap>(sn));
    Is("two roads equal distance", int(probe(2).centre), 15);
    Is("road tie independent of cached colour", int(probe(2,-1,1).centre), 15);
    Is("nearer second road", int(probe(2.5f).centre), 20);
    Is("reverse crossing", int(probe(1.5f,-1,1).centre), 10);
    blade::g_on = false; blade::Publish(nullptr);
    printf(g_fail ? "%d FAILED\n" : "bladenear: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
