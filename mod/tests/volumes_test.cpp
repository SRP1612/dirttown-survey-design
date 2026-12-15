// volumes_test.cpp - volumes.h against shapes with known answers (run_tests.bat)
#include "../src/volumes.h"
#include <array>
#include <cstdio>

static const double PI = 3.14159265358979;
static int g_fails = 0, g_tests = 0;
static bool g_ok = true;
static const char* g_name = "";

static void Begin(const char* name) { g_name = name; g_ok = true; g_tests++; }
static void End() { printf("%s  %s\n", g_ok ? "PASS" : "FAIL", g_name); if (!g_ok) g_fails++; }
static void Near(const char* what, double got, double want, double pct = 1.0) {
    double tol = std::max(std::fabs(want) * pct / 100, 0.05);
    if (std::fabs(got - want) > tol) { printf("      %s: got %.4f, want %.4f\n", what, got, want); g_ok = false; }
}
static void Check(const char* what, bool v) { if (!v) { printf("      %s\n", what); g_ok = false; } }

using V = std::array<double, 3>;   // x, z, y
static stake::Feature Feat(const char* name, bool pad, std::initializer_list<V> v) {
    stake::Feature f; f.name = name; f.pad = pad;
    for (auto& q : v) f.pts.push_back({q[0], q[1], q[2]});
    return f;
}
static stake::Feature Rect(const char* name, double x0, double z0, double x1, double z1, double y) {
    return Feat(name, true, {{x0, z0, y}, {x1, z0, y}, {x1, z1, y}, {x0, z1, y}});
}
static vol::Ground Plane(double y0, double sx, double sz) {
    return [=](float x, float z, float* y) { *y = float(y0 + sx * x + sz * z); return true; };
}
static vol::Report Run(const stake::Design& d, const vol::Ground& g, const vol::Params& p = vol::Params(), size_t budget = 2000) {
    vol::Job j;
    j.Start(d, p);
    while (j.Running()) j.Step(g, budget);
    return j.Result();
}

int main() {
    const vol::Params def;

    {
        Begin("flat pad 1 m above flat ground: fill = area");
        stake::Design d; d.f = {Rect("GreenPad", 0, 0, 20, 10, 11)};
        auto r = Run(d, Plane(10, 0, 0));
        Near("area", r.total.area, 200); Near("fill", r.total.fill, 200); Near("cut", r.total.cut, 0);
        Near("net", r.total.Net(), -200); Near("maxFill", r.total.maxFill, 1); Near("maxCut", r.total.maxCut, 0);
        Near("fill tonnes", r.total.fillTonnes, 320); Near("tonnes", r.f[0].Tonnes(), 320);
        Check("no missing", r.total.missing == 0);
        Check("feature name", r.f.size() == 1 && r.f[0].name == "GreenPad" && r.f[0].pad);
        End();
    }
    {
        Begin("pad below a plane: all cut");
        stake::Design d; d.f = {Rect("pad", 0, 0, 20, 10, 10)};
        auto r = Run(d, Plane(10, 0.1, 0));                       // cut = 10 * integral 0..20 of 0.1 x
        Near("cut", r.total.cut, 200); Near("fill", r.total.fill, 0); Near("maxCut", r.total.maxCut, 1.975);
        End();
    }
    {
        Begin("pad across a slope: cut one side, fill the other");
        stake::Design d; d.f = {Rect("pad", -10, 0, 10, 10, 10)};
        auto r = Run(d, Plane(10, 0.1, 0));
        Near("cut", r.total.cut, 50); Near("fill", r.total.fill, 50); Near("net", r.total.Net(), 0);
        End();
    }
    {
        Begin("tilted (triangle-fan) pad parallel to a tilted ground, 0.5 m under it");
        stake::Design d;
        d.f = {Feat("pad", true, {{0, 0, 10}, {30, 0, 11.5}, {30, 20, 12.5}, {0, 20, 11}})};   // y = 10 + .05x + .05z
        auto r = Run(d, Plane(10.5, 0.05, 0.05));
        Near("area", r.total.area, 600); Near("cut", r.total.cut, 300); Near("fill", r.total.fill, 0);
        End();
    }
    {
        Begin("road graded 1 m below a 5 % slope (rounded ends)");
        stake::Design d; d.f = {Feat("BlackRoad", false, {{0, 0, 9}, {20, 0, 10}, {40, 0, 11}})};
        auto r = Run(d, Plane(10, 0.05, 0));
        double area = 40 * 8 + PI * 16;
        Near("area", r.total.area, area); Near("cut", r.total.cut, area); Near("fill", r.total.fill, 0);
        End();
    }
    {
        Begin("road along a side slope: equal cut and fill");
        stake::Design d; d.f = {Feat("road", false, {{0, 0, 10}, {40, 0, 10}})};
        auto r = Run(d, Plane(10, 0, 0.1));                       // 40 x 0.8 + the end caps' 0.1 * 2h^3/3
        double want = 40 * 0.8 + 0.1 * 2 * 64 / 3.0;
        Near("cut", r.total.cut, want); Near("fill", r.total.fill, want);
        End();
    }
    {
        Begin("pad overlapping a road: no double count, pad wins");
        stake::Design d;
        d.f = {Feat("road", false, {{-20, 0, 12}, {30, 0, 12}}), Rect("pad", 0, -5, 10, 5, 11)};
        vol::Params p = def; p.roadHalf = 2;
        auto r = Run(d, Plane(10, 0, 0), p);
        double roadOnly = 50 * 4 + PI * 4 - 10 * 4;
        Near("pad area", r.f[1].area, 100); Near("pad fill", r.f[1].fill, 100);
        Near("road area", r.f[0].area, roadOnly); Near("road fill", r.f[0].fill, roadOnly * 2);
        Near("total area", r.total.area, 100 + roadOnly); Near("total fill", r.total.fill, 100 + 2 * roadOnly);
        End();
    }
    {
        Begin("two overlapping pads: the first owns the overlap");
        stake::Design d; d.f = {Rect("a pad", 0, 0, 10, 10, 11), Rect("b pad", 5, 0, 15, 10, 13)};
        auto r = Run(d, Plane(10, 0, 0));
        Near("a fill", r.f[0].fill, 100); Near("b area", r.f[1].area, 50); Near("b fill", r.f[1].fill, 150);
        End();
    }
    {
        Begin("fill side slopes 2:1 round a pad on flat ground");
        stake::Design d; d.f = {Rect("pad", 0, 0, 20, 10, 11)};
        vol::Params p = def; p.fillSlope = 2; p.cutSlope = 1.5;
        auto r = Run(d, Plane(10, 0, 0), p);                      // top + 60 m of 2 x 1 triangle + a cone r 2 h 1
        Near("fill", r.total.fill, 200 + 60 * 1.0 + PI * 4 / 3); Near("cut", r.total.cut, 0);
        Near("slope area", r.total.slopeArea, 60 * 2 + PI * 4, 2); Near("area", r.total.area, 200);
        Near("maxFill", r.total.maxFill, 1);
        Check("daylights within reach", r.total.clipped == 0);
        End();
    }
    {
        Begin("cut side slopes 1.5:1 round a pad below flat ground");
        stake::Design d; d.f = {Rect("pad", 0, 0, 20, 10, 9)};
        vol::Params p = def; p.fillSlope = 2; p.cutSlope = 1.5;
        auto r = Run(d, Plane(10, 0, 0), p);
        Near("cut", r.total.cut, 200 + 60 * 0.75 + PI * 2.25 / 3); Near("fill", r.total.fill, 0);
        End();
    }
    {
        Begin("fill side slopes 2:1 along a road on flat ground");
        stake::Design d; d.f = {Feat("road", false, {{0, 0, 11}, {40, 0, 11}})};
        vol::Params p = def; p.fillSlope = 2;
        auto r = Run(d, Plane(10, 0, 0), p);                      // top + two 40 m prisms + the ends (solid of revolution)
        double ends = 2 * PI * (8 - 2 - 8 / 6.0);
        Near("fill", r.total.fill, (320 + PI * 16) + 80 + ends);
        End();
    }
    {
        Begin("side slopes off by default");
        stake::Design d; d.f = {Rect("pad", 0, 0, 20, 10, 11)};
        auto r = Run(d, Plane(10, 0, 0));
        Check("no slope area", r.total.slopeArea == 0);
        Check("only footprint cells sampled", r.samples == r.total.cells);
        End();
    }
    {
        Begin("fill slope meets rising ground: no second (cut) slope beyond it");
        stake::Design d; d.f = {Rect("pad", 0, 0, 20, 10, 10)};
        vol::Params p = def; p.fillSlope = 2; p.cutSlope = 2;
        vol::Ground g = [](float x, float, float* y) { *y = x <= 20.5f ? 9.0f : 16.0f; return true; };
        auto r = Run(d, g, p);
        Near("cut", r.total.cut, 0);
        End();
    }
    {
        Begin("slope that never meets the ground is reported as clipped");
        stake::Design d; d.f = {Rect("pad", 0, 0, 10, 10, 30)};
        vol::Params p = def; p.fillSlope = 2; p.maxReach = 5;
        auto r = Run(d, Plane(10, 0, 0), p);
        Check("clipped > 0", r.total.clipped > 0);
        End();
    }
    {
        Begin("NaN / failed ground readings counted as missing");
        stake::Design d; d.f = {Rect("pad", 0, 0, 20, 10, 11)};
        vol::Ground g = [](float x, float, float* y) {
            if (x < 3) return false;
            *y = x < 5 ? NAN : 10.0f;
            return true;
        };
        auto r = Run(d, g);
        Check("200 missing cells", r.total.missing == 200);
        Near("fill", r.total.fill, 150); Near("area", r.total.area, 200);
        Check("volumes finite", std::isfinite(r.total.fill) && std::isfinite(r.total.cut));
        End();
    }
    {
        Begin("incremental: budget kept, progress rises, same result; design copied at Start");
        stake::Design d;
        d.f = {Rect("pad", 0, 0, 20, 10, 11), Feat("road", false, {{20, 5, 11}, {60, 30, 13}, {90, 30, 12}})};
        vol::Params p = def; p.fillSlope = 2; p.cutSlope = 1;
        auto base = Plane(10.7, 0.03, -0.02);
        size_t calls = 0;
        vol::Ground g = [&](float x, float z, float* y) { calls++; return base(x, z, y); };
        auto whole = Run(d, g, p, SIZE_MAX);
        vol::Job j;
        Check("idle before Start", !j.Running() && !j.Done() && j.Progress() == 0);
        j.Start(d, p);
        d.f.clear();
        float last = 0; int steps = 0; bool inBudget = true, rises = true;
        while (j.Running()) {
            calls = 0;
            float pr = j.Step(g, 100);
            inBudget = inBudget && calls <= 100;
            rises = rises && pr >= last; last = pr;
            if (++steps > 100000) break;
        }
        const auto& r = j.Result();
        Check("done", j.Done() && j.Progress() == 1);
        Check("many steps", steps > 10);
        Check("never over 100 samples a step", inBudget);
        Check("progress rises", rises);
        Near("cut", r.total.cut, whole.total.cut, 0.001); Near("fill", r.total.fill, whole.total.fill, 0.001);
        Check("same samples", r.samples == whole.samples);
        End();
    }
    {
        Begin("top surface matches stake::Elevation, far-apart and diagonal features");
        stake::Design d;
        d.f = {Feat("road", false, {{0, 0, 10}, {80, 70, 14}, {90, 20, 12}}), Rect("pad", 40, 30, 60, 45, 11),
               Rect("far pad", 900, -700, 910, -690, 11)};
        vol::Surface s; s.Set(d, def);
        int diff = 0; double area = 0;
        for (double z = -10.25; z < 85; z += 0.5)
            for (double x = -10.25; x < 105; x += 0.5) {
                double y; std::string on; vol::Hit h;
                bool a = stake::Elevation(d, x, z, def.roadHalf, &y, &on), b = s.At(x, z, Plane(10, 0, 0), &h);
                if (a != b || (a && (std::fabs(y - h.y) > 1e-9 || on != d.f[h.feature].name))) diff++;
                if (a) area += 0.25;
            }
        Check("same answers", diff == 0);
        auto r = Run(d, Plane(10, 0, 0));
        Near("grid area", r.f[0].area + r.f[1].area, area, 0.001); Near("far pad", r.f[2].area, 100);
        End();
    }
    {
        Begin("nothing to measure, and an impossible size");
        stake::Design d;
        vol::Job j;
        Check("empty starts", j.Start(d) && j.Done() && j.Result().total.cells == 0);
        d.f = {Feat("road", false, {{0, 0, 1}})};
        Check("one point: no area", j.Start(d) && j.Done() && j.Result().f.size() == 1);
        d.f = {Feat("road", false, {{0, 0, 1}, {1e9, 1e9, 1}})};
        Check("too large refused", !j.Start(d) && !j.Running() && !j.Result().error.empty());
        End();
    }

    {
        Begin("completion excludes missing ground and honours tolerance and refresh");
        stake::Design d; d.f = {Rect("pad", 0, 0, 2, 2, 10)};
        vol::Params p; p.cell = 0.5;
        vol::Job original, current; original.Start(d, p); current.Start(d, p);
        auto ground = [](float x, float, float* y) { if (x < 0.5f) { *y = NAN; return true; } *y = x < 1 ? 10.0f : x < 1.5f ? 10.05f : 9.95f; return true; };
        while (original.Running()) original.Step(Plane(11, 0, 0), 1000);
        const auto before = original.Result();
        while (current.Running()) current.Step(ground, 1000);
        auto r = current.Result();
        Check("missing quarter", r.total.missing == 4 && r.total.cells == 16);
        Check("one third complete", std::fabs(r.total.Completion() - 100.0 / 3) < 0.001);
        Check("cut and fill", r.total.unfinishedCut == 4 && r.total.unfinishedFill == 4);
        p.tolerance = 0.10; current.Start(d, p); while (current.Running()) current.Step(ground, 1000);
        Check("all valid complete", current.Result().total.Completion() == 100);
        Check("estimate keeps tolerance-sized cut / fill", current.Result().total.cut > 0 && current.Result().total.fill > 0);
        p.remaining = true; current.Start(d, p); while (current.Running()) current.Step(ground, 1000);
        Check("remaining: within tolerance counts as done (no cut / fill)", current.Result().total.cut == 0 && current.Result().total.fill == 0);
        p.tolerance = 0.03; current.Start(d, p); while (current.Running()) current.Step(ground, 1000);
        Check("remaining outside tolerance still counts", current.Result().total.cut > 0 && current.Result().total.fill > 0);
        Check("original unchanged", original.Result().total.cut == before.total.cut && original.Result().total.cells == before.total.cells && original.Result().total.missing == before.total.missing);
        Check("classify", vol::Classify(11, 10, .03) == vol::Grade::Cut && vol::Classify(9, 10, .03) == vol::Grade::Fill && vol::Classify(10, 10, .03) == vol::Grade::OnGrade && vol::Classify(NAN, 10, .03) == vol::Grade::Missing);
        End();
    }

    printf("volumes: %d of %d tests passed\n", g_tests - g_fails, g_tests);
    return g_fails ? 1 : 0;
}
