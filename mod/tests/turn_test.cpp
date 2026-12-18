// turn_test.cpp - design vehicles, R min, offtracking, grade bands and scale-bar lengths (turn.h). No game needed.
#include "../src/turn.h"
#include <cstdio>

static int g_fails = 0, g_checks = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static bool Near(double a, double b, double tol = 1e-3) { return std::fabs(a - b) <= tol; }

int main() {
    using namespace turn;
    // presets by name, number, part of a name; unknown -> -1 (Make then takes the first)
    CHECK(Find("haul truck") == 0); CHECK(Find(" Haul Truck ") == 0); CHECK(Find("\"loader\"") == 2);
    CHECK(Find("3") == 2); CHECK(Find("5") == 4); CHECK(Find("6") == 5); CHECK(Find("7") == -1); CHECK(Find("0") == -1);
    CHECK(Find("dump") == 1); CHECK(Find("excavator") == 3); CHECK(Find("ute") == 4); CHECK(Find("") == -1);
    CHECK(Find("crane") == -1);
    CHECK(Find("dozer") == 5); CHECK(Find("Bulldozer") == 5); CHECK(Find("hooklift") == 1); CHECK(Find("hauler") == 0);
    CHECK(std::string(Make("crane", 0, 0, 0, 0).name) == "haul truck");

    // R min = L / tan(steer) + T / 2
    Vehicle v; v.name = "t"; v.wheelbase = 4; v.width = 2.5; v.length = 7.5; v.steer = 45;
    CHECK(Near(AxleRadius(v), 4.0)); CHECK(Near(MinRadius(v), 5.25));
    v.steer = 30; CHECK(Near(MinRadius(v), 4 / std::tan(kPi / 6) + 1.25));
    // swept circle: outer front corner, overhang (7.5 - 4) / 2 ahead of the front axle
    CHECK(Near(SweptRadius(v), std::hypot(4 / std::tan(kPi / 6) + 1.25, 4 + 1.75)));
    CHECK(SweptRadius(v) > MinRadius(v));
    // articulated: both axles on radial lines, so the outer front corner is only the overhang ahead of the front axle
    Vehicle art = v; art.articulated = true;
    const double ra = 2 / std::tan(kPi / 12);
    CHECK(Near(AxleRadius(art), ra));
    CHECK(Near(SweptRadius(art), std::hypot(ra + 1.25, 1.75)));
    // every preset: sane numbers
    for (int i = 0; i < kPresets; i++) {
        const Vehicle& p = kPreset[i];
        CHECK(MinRadius(p) >= 0); CHECK(MinRadius(p) < 20); CHECK(SweptRadius(p) > p.width / 2); CHECK(p.length >= p.wheelbase);
        printf("  %-11s L %.1f W %.1f len %.1f steer %2.0f%s: R min %.2f, swept R %.2f (circle %.1f)\n", p.name, p.wheelbase, p.width,
               p.length, p.steer, p.articulated ? " artic" : "", MinRadius(p), SweptRadius(p), 2 * SweptRadius(p));
    }
    // articulated: both axles on a circle of (L/2) / tan(angle/2); no offtracking
    const Vehicle& ld = kPreset[2];
    CHECK(ld.articulated); CHECK(Near(AxleRadius(ld), 1.76 / std::tan(20 * kPi / 180))); CHECK(Near(FrontAxleRadius(ld), AxleRadius(ld)));
    CHECK(Near(Offtrack(ld, 10), 0));
    // tracks: turn on the spot, never too tight, swept = half diagonal
    const Vehicle& ex = kPreset[3];
    CHECK(Pivots(ex)); CHECK(MinRadius(ex) == 0); CHECK(!TooTight(ex, 0.5)); CHECK(Near(SweptRadius(ex), 0.5 * std::hypot(4.7, 3.48)));
    const Vehicle& dz = kPreset[5];
    CHECK(std::string(dz.name) == "dozer"); CHECK(Pivots(dz)); CHECK(MinRadius(dz) == 0); CHECK(Near(dz.width, 4.08));

    // articulated with the hinge off the middle (the game's hauler: 1.325 m ahead, 3.025 m behind, 45 degrees):
    // front axle on (b + a cos g) / sin g, rear on (a + b cos g) / sin g; the hinge point is on both circles' common
    // centre, so Rf^2 + a^2 = Rr^2 + b^2
    const Vehicle& ht0 = kPreset[0];
    CHECK(ht0.articulated);
    {
        const double a = 1.325, b = 3.025, g = 45 * kPi / 180;
        const double rf = (b + a * std::cos(g)) / std::sin(g), rr = (a + b * std::cos(g)) / std::sin(g);
        CHECK(Near(FrontAxleRadius(ht0), rf)); CHECK(Near(AxleRadius(ht0), rr));
        CHECK(Near(rf * rf + a * a, rr * rr + b * b));
        CHECK(Near(MinRadius(ht0), std::max(rf, rr) + 2.86 / 2));
        CHECK(Near(SweptRadius(ht0), std::hypot(rf + 1.43, 1.915)));
        CHECK(Near(Offtrack(ht0, 10), 10 - std::sqrt(100 + a * a - b * b)));   // the rear runs inside
        Vehicle back = ht0; back.hinge = b / (a + b);                          // mirrored: the rear runs outside
        CHECK(Near(Offtrack(back, 10), std::fabs(10 - std::sqrt(100 + b * b - a * a))));
    }
    // the off-centre formulas give the centred one back with the hinge in the middle
    { Vehicle c = art; c.hinge = 0.5; CHECK(Near(AxleRadius(c), ra)); CHECK(Near(FrontAxleRadius(c), ra)); }
    // an override of the wheelbase or length drops the preset's own overhang (split evenly again)
    CHECK(Near(FrontOverhang(Make("pickup", 0, 0, 0, 0)), 0.88));
    CHECK(Near(FrontOverhang(Make("pickup", 0, 0, 6.6, 0)), (6.6 - 3.327) / 2));

    // overrides: > 0 replaces, 0 keeps the preset, silly values clamp
    Vehicle m = Make("dump truck", 5, 0, 0, 0);
    CHECK(Near(m.wheelbase, 5)); CHECK(Near(m.width, 2.49)); CHECK(Near(m.length, 8.26)); CHECK(Near(m.steer, 35));
    m = Make("dump truck", 0, 0, 0, 89); CHECK(Near(m.steer, 60));
    m = Make("dump truck", 12, 0, 3, 0); CHECK(m.length >= m.wheelbase);   // length never under the wheelbase
    m = Make("dump truck", -3, std::nan(""), 0, 0); CHECK(Near(m.wheelbase, 5.085)); CHECK(Near(m.width, 2.49));

    // offtracking R - sqrt(R^2 - L^2)
    CHECK(Near(Offtrack(10, 4), 10 - std::sqrt(84.0)));
    CHECK(Near(Offtrack(1000, 4), 0.008, 1e-3));
    CHECK(std::isnan(Offtrack(3, 4))); CHECK(std::isnan(Offtrack(0, 4)));
    const Vehicle& ht = kPreset[0];
    CHECK(TooTight(ht, 6)); CHECK(!TooTight(ht, 9)); CHECK(!TooTight(ht, MinRadius(ht) - 0.01)); CHECK(!TooTight(ht, 0));
    CHECK(BendNote(ht, 6).find("too tight") != std::string::npos);
    CHECK(BendNote(ht, 12).find("widen") != std::string::npos);
    CHECK(BendNote(ht, 500).empty());
    CHECK(BendNote(ld, 12).empty());                     // articulated, hinge in the middle: no widening
    printf("  %s\n  %s\n  bend 6: %s\n  bend 12: %s\n", Describe(ht).c_str(), Describe(ex).c_str(), BendNote(ht, 6).c_str(), BendNote(ht, 12).c_str());

    // grade bands: |grade| <= ok works, <= max at your own risk, else too steep
    const Grades g = MakeGrades(10, 15);
    CHECK(Classify(0, g) == Works); CHECK(Classify(10, g) == Works); CHECK(Classify(-10, g) == Works);
    CHECK(Classify(10.01, g) == Risky); CHECK(Classify(-14.9, g) == Risky); CHECK(Classify(15, g) == Risky);
    CHECK(Classify(15.1, g) == TooSteep); CHECK(Classify(-40, g) == TooSteep); CHECK(Classify(std::nan(""), g) == TooSteep);
    const Grades bad = MakeGrades(20, 8);                // max under ok: max = ok (no amber band)
    CHECK(Near(bad.okPct, 20)); CHECK(Near(bad.maxPct, 20)); CHECK(Classify(20.5, bad) == TooSteep);
    const Grades def = MakeGrades(0, -1); CHECK(Near(def.okPct, 15)); CHECK(Near(def.maxPct, 25));
    CHECK(std::string(BandName(Risky)) == "at your own risk"); CHECK(std::string(BandShort(Works)).empty());
    double pct = 0;
    CHECK(LegGrade(0, 10, 0, 20, 11.2, 0, &pct) && Near(pct, 6.0));
    CHECK(LegGrade(0, 10, 0, 3, 9.4, 4, &pct) && Near(pct, -12.0));
    CHECK(!LegGrade(0, 10, 0, 0, 12, 0.005, &pct));

    // scale bar: the biggest 1 / 2 / 5 x 10^n not over the room
    CHECK(Near(ScaleLength(90), 50)); CHECK(Near(ScaleLength(100), 100)); CHECK(Near(ScaleLength(199), 100));
    CHECK(Near(ScaleLength(200), 200)); CHECK(Near(ScaleLength(4.9), 2)); CHECK(Near(ScaleLength(5), 5));
    CHECK(Near(ScaleLength(1.3), 1)); CHECK(Near(ScaleLength(0.7), 0.5)); CHECK(Near(ScaleLength(0.05), 0.1));
    CHECK(Near(ScaleLength(2400), 2000)); CHECK(Near(ScaleLength(0), 1)); CHECK(Near(ScaleLength(std::nan("")), 1));

    printf("%d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
