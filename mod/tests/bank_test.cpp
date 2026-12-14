// bank_test.cpp - the curved + banked road surface (src/bank.h)
#include <array>
#include "../src/bank.h"
#include <cstdio>

static int g_fail = 0;
static void Near(const char* what, double got, double want, double tol = 1e-6) {
    const bool ok = std::fabs(got - want) <= tol;
    if (!ok) g_fail++;
    printf("%s %-58s %.5f (want %.5f)\n", ok ? "ok  " : "FAIL", what, got, want);
}
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static stake::Feature F(std::initializer_list<std::array<double, 3>> v) {
    stake::Feature f; f.name = "Black road"; f.area = 4; int n = 0;
    for (auto& q : v) { stake::P p{q[0], q[1], q[2]}; p.n = ++n; p.id = n + 1; f.pts.push_back(p); }
    return f;
}
static align::Alignment A(const stake::Feature& f, double R) { return align::Build(f, 0, [&](const stake::P&) { return R; }, 5); }
static double H(const bank::Surface& s, double x, double z) { double h = NAN; bank::Height(s, x, z, &h); return h; }

int main() {
    // a 90 degree bend: east along z = 0 (level 10), then +z (10 -> 12 over 20 m). R 10: PC (10, 0), PT (20, 10),
    // centre (10, 10); turn +1. The arc rises evenly from 10.0 at the PC to 11.0 at the PT.
    const auto al = A(F({{0, 0, 10}, {20, 0, 10}, {20, 20, 12}}), 10);
    True("one curved bend", al.bends.size() == 1 && al.bends[0].st == align::Ok && al.bends[0].turn == 1);
    {
        const bank::Surface s = bank::Make(al, 0, 20);
        True("curved", s.Curved());
        Near("level: on the arc at its middle", H(s, 10 + 7.0710678, 10 - 7.0710678), 10.5);
        Near("level: 3 m outside the arc's middle", H(s, 10 + 9.1923882, 10 - 9.1923882), 10.5);
        Near("level: at the PC", H(s, 10, 0), 10.0);
        Near("level: at the PT", H(s, 20, 10), 11.0);
        Near("level: tangent 2 m beside the PC side", H(s, 5, -2), 10.0);
        Near("level: past the end the grade carries on (+0.1 x 10 m)", H(s, 20, 30), 13.0);
        Near("level: before the start (level leg)", H(s, -40, 1), 10.0);
        // the chord would put (17.07, 2.93) on the straight legs' corner blend; the arc is 2.93 m in from the corner
        Near("level: on the leg after the PT (grade 0.1)", H(s, 20, 15), 11.5);
    }
    {
        const bank::Surface s = bank::Make(al, 4, 20);
        Near("bank 4%: arc middle unchanged on the centreline", H(s, 10 + 7.0710678, 10 - 7.0710678), 10.5);
        Near("bank 4%: 1 m outside the arc is 4 cm higher", H(s, 10 + 7.7781746, 10 - 7.7781746), 10.54);
        Near("bank 4%: 1 m inside the arc is 4 cm lower", H(s, 10 + 6.3639610, 10 - 6.3639610), 10.46);
        Near("bank 4%: tangent 5 m before the PC, 1 m outside (75 %)", H(s, 5, -1), 10.03);
        Near("bank 4%: tangent 5 m before the PC, 1 m inside", H(s, 5, 1), 9.97);
        Near("bank 4%: 25 m before the PC: level again", H(s, -15, -1), 10.0);
        Near("bank 4%: cross at the PC is full", bank::Cross(s, 10), -0.04);
        Near("bank 4%: cross 10 m after the PT is half", bank::Cross(s, 10 + 10 * align::kPi / 2 + 10), -0.02);
        double h, gx, gz;
        True("gradient", bank::HeightGrad(s, 5, 0, &h, &gx, &gz));
        Near("gradient: along the level tangent, dh/dx", gx, 0.0, 1e-4);
        Near("gradient: across, dh/dz = -0.03 (outside, -z, higher)", gz, -0.03, 1e-4);
        True("gradient: null outputs are fine", bank::HeightGrad(s, 5, 0, &h, nullptr, nullptr));
        // no jumps: walk the area around the road in 5 cm steps; the surface is continuous within 5 m of it (nearer the
        // curve's centre the arc's grade steepens by R / r, as stations bunch up)
        double worst = 0;
        for (double z = -8; z <= 8; z += 0.5)
            for (double x = -5; x < 28; x += 0.05) {
                bank::Where w; double a, b;
                if (!bank::Height(s, x, z, &a, &w) || w.d > 5 || !bank::Height(s, x + 0.05, z, &b)) continue;
                worst = std::max(worst, std::fabs(b - a));
            }
        for (double x = -5; x <= 28; x += 0.5)
            for (double z = -8; z < 28; z += 0.05) {
                bank::Where w; double a, b;
                if (!bank::Height(s, x, z, &a, &w) || w.d > 5 || !bank::Height(s, x, z + 0.05, &b)) continue;
                worst = std::max(worst, std::fabs(b - a));
            }
        True("continuous: no step over 1 cm per 5 cm within 5 m of the road", worst < 0.01);
        printf("     (largest change per 5 cm: %.4f m)\n", worst);
        // the drawing: ticks on the high side, the outside of the curve
        auto t = bank::Ticks(s, 2);
        True("ticks drawn", !t.empty());
        bool outside = true;
        for (auto& k : t) {
            // on the arc the high side points away from the centre (10, 10); on the tangents away from it too
            const double ox = k.x - 10, oz = k.z - 10;
            if (ox * k.hx + oz * k.hz <= 0) outside = false;
        }
        True("ticks: every tick points to the outside of the curve", outside);
        Near("ticks: the road starts 10 m before the PC: half bank there", t.front().f, 0.5);
        Near("ticks: full bank mid-curve", t[t.size() / 2].f, 1.0);
    }
    {   // reverse curves (left then right) with 10 m of tangent between: level at the middle of it
        const auto r = A(F({{0, 0, 10}, {30, 0, 10}, {30, 30, 10}, {60, 30, 10}}), 10);
        True("reverse: two curved bends, turns +1 and -1",
             r.bends.size() == 2 && r.bends[0].turn == 1 && r.bends[1].turn == -1 && r.bends[0].st == align::Ok && r.bends[1].st == align::Ok);
        const bank::Surface s = bank::Make(r, 5, 20);
        bank::Where w; double h;
        bank::Height(s, 30, 15, &h, &w);
        Near("reverse: cross-slope at the middle of the short tangent", bank::Cross(s, w.s), 0.0, 1e-9);
        Near("reverse: first curve full bank", bank::Cross(s, s.cv[0].sPC + 1), -0.05);
        Near("reverse: second curve full bank, other side", bank::Cross(s, s.cv[1].sPC + 1), 0.05);
    }
    {   // a straight road and a too-tight bend: nothing curved, the hook leaves them to the game
        const auto st = A(F({{0, 0, 10}, {10, 0, 10}, {20, 0, 11}}), 10);
        True("straight road: not curved", !bank::Make(st, 4, 20).Curved());
        const auto ti = A(F({{0, 0, 10}, {1, 0, 10}, {1, 1, 10}}), 10);
        True("too tight: not curved", !bank::Make(ti, 4, 20).Curved());
        True("one stick: no surface", bank::Make(A(F({{0, 0, 10}}), 10), 4, 20).el.empty());
    }
    {   // bad settings are clamped
        const bank::Surface s = bank::Make(al, NAN, -5);
        Near("NaN bank is 0", s.e, 0);
        Near("negative runoff is 0", s.runoff, 0);
        const bank::Surface t = bank::Make(al, 4, 0);
        Near("runoff 0: tangent right before the PC is level", bank::Cross(t, 9.9), 0);
    }
    printf(g_fail ? "%d FAILED\n" : "all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
