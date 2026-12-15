// gap_test.cpp - the game's 0.5 m minimum gap kept on moves (src/gap.h)
#include "../src/gap.h"
#include <cstdio>

static int g_fail = 0;
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

int main() {
    using namespace gap;
    // the 2026-12-14 blue pad: B7 dragged to 0.31 m from B6, B8 to 0.16 m from B2 (undo of Clear All lost both)
    const std::vector<Pt> blue = {{357.231, 160.109}, {350.658, 163.441}, {360.784, 183.600}};
    double x = 357.0, z = 160.321; int hit = -1;
    True("0.31 m from B6, a drag: pushed out", Keep(blue, 0.5, true, &x, &z, &hit) == Moved && hit == 0);
    True("  now at least 0.5 m from every stick", TooClose(blue, 0.5, x, z) < 0);
    True("  along the line it came from (west of B6)", x < 357.231 && std::fabs(std::hypot(x - 357.231, z - 160.109) - 0.52) < 1e-9);
    x = 350.82; z = 163.45;
    True("0.16 m from B2, a snap: refused", Keep(blue, 0.5, false, &x, &z, &hit) == Refused && hit == 1 && x == 350.82);
    x = 355.0; z = 170.0;
    True("far from every stick: as asked", Keep(blue, 0.5, true, &x, &z, &hit) == Ok && hit == -1 && x == 355.0);
    x = 357.231; z = 160.109;
    True("right on top of a stick: pushed east", Keep(blue, 0.5, true, &x, &z) == Moved && x > 357.231 && std::fabs(z - 160.109) < 1e-9);
    // between two sticks 0.8 m apart: pushed from one into the other, then out again, ending clear of both
    const std::vector<Pt> pair = {{0, 0}, {0.8, 0}};
    x = 0.4; z = 0.1;
    True("between two sticks 0.8 m apart: ends clear of both", Keep(pair, 0.5, true, &x, &z) == Moved && TooClose(pair, 0.5, x, z) < 0);
    // boxed in: a ring of sticks 0.6 m apart round the spot; there is no room within reach
    std::vector<Pt> ring;
    for (int i = 0; i < 12; i++) for (int r = 1; r <= 3; r++) ring.push_back({0.45 * r * std::cos(i * 0.5236), 0.45 * r * std::sin(i * 0.5236)});
    x = 0; z = 0;
    const Result rr = Keep(ring, 0.5, true, &x, &z);
    True("boxed in: refused, or clear of every stick", rr == Refused || TooClose(ring, 0.5, x, z) < 0);
    x = 1; z = 1;
    True("gap 0 (not read): no check", Keep(blue, 0, true, &x, &z) == Ok);
    printf(g_fail ? "%d FAILED\n" : "gap: all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
