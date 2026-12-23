// volumes_test.cpp - volumes.h against shapes with known answers (run_tests.bat)
#include "../src/volumes.h"
#include "../src/proj.h"
#include <thread>
#include <algorithm>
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
        Begin("road sections keep site ownership and exclude end caps in either selection order");
        stake::Design d;
        d.f = {Feat("road", false, {{0,0,12},{10,0,12},{20,0,12},{30,0,12}}), Rect("yard",12,-3,15,3,11)};
        vol::Params p; p.roadHalf = 2; p.density = 1.75;
        const auto g = Plane(10,0,0);
        const auto site = Run(d,g,p);
        vol::Job j; j.Start(d,p,&d);
        d.f.clear();    // both control and projected geometry copied
        while (j.Running()) j.Step(g,17);
        const auto& r = j.Result();
        vol::Totals mid, reverse, all;
        Check("site unchanged", site.total.fill == r.total.fill && site.samples == r.samples);
        Check("linked road", r.Section(0,1,2,&mid) && r.Section(0,2,1,&reverse) && r.Section(0,0,3,&all));
        Check("same both ways", mid.cells == reverse.cells && mid.fill == reverse.fill);
        Near("pad owns 3 m of the 10 m section", mid.area, 28);
        Near("fill", mid.fill, 56); Near("tonnes", mid.fillTonnes, 98);
        Near("depth", mid.maxFill, 2); Near("no rounded caps", all.area, 108);
        Check("invalid selections", !r.Section(1,0,1,&mid) && !r.Section(0,1,1,&mid) &&
              !r.Section(2,0,1,&mid) && !r.Section(0,0,4,&mid) && !r.Section(0,0,1,nullptr));
        j.Cancel();
        Check("cancel clears sections", !j.Result().Section(0,0,1,&all));
        End();
    }
    {
        Begin("section includes slope cells and clipping without extra terrain queries");
        stake::Design d; d.f = {Feat("road",false,{{0,0,12},{10,0,12},{20,0,12}})};
        vol::Params p; p.roadHalf = 2; p.fillSlope = 2; p.maxReach = 1;
        const vol::Ground g = [](float x, float z, float* y) { *y = 10; return x < 10 || z < 2; };
        const auto site = Run(d,g,p);
        vol::Job j; j.Start(d,p,&d);
        while (j.Running()) j.Step(g,1);
        vol::Totals a, b;
        const auto& r = j.Result();
        Check("site unchanged", r.total.fill == site.total.fill && r.samples == site.samples);
        Check("both sections", r.Section(0,0,1,&a) && r.Section(0,1,2,&b));
        Near("slope area", a.slopeArea, 20);
        Near("fill includes two truncated batters", a.fill, 80 + 20 * 1.75);
        Check("clipping and band loss assigned by station", a.clipped == 40 && !a.missingBand &&
              b.clipped == 20 && b.missingBand == 40);
        End();
    }
    {
        Begin("remaining sections exclude tolerance-sized work and track missing ground");
        stake::Design d; d.f = {Feat("road",false,{{0,0,10},{3,0,10},{6,0,10}})};
        vol::Params p; p.roadHalf = 1; p.remaining = true; p.tolerance = .1;
        vol::Job j; j.Start(d,p,&d);
        const vol::Ground g = [](float x, float, float* y) {
            *y = x < 2 ? 10.05f : x < 3 ? 11.f : 8.f;
            return x >= 1;
        };
        while (j.Running()) j.Step(g,11);
        vol::Totals a,b;
        Check("both sections", j.Result().Section(0,0,1,&a) && j.Result().Section(0,1,2,&b));
        Check("one third missing", a.cells == 24 && a.missing == 8 && !b.missing);
        Near("completion", a.Completion(), 50); Near("cut", a.cut, 2);
        Near("cut weight", a.cutTonnes, 3.2); Near("fill", b.fill, 12);
        End();
    }
    {
        Begin("a projected bend splits at the middle of its arc and follows the graded surface");
        stake::Design d; d.f = {Feat("road",false,{{0,0,10},{20,0,10},{20,20,10}})};
        const auto fit = align::Build(d.f[0],0,[](const stake::P&){ return 10.; },5);
        const auto pj = proj::Build(d,{bank::Make(fit,0,20)},1);
        const auto& cuts = pj.sections[0];
        Check("three boundaries", cuts.size() == 3 && cuts[0] == 0 && cuts[1] == 26 && cuts[2] == 52);
        vol::Params p; p.roadHalf = 2;
        vol::Job j;
        j.SetExact([](int,double,double,double* y){ *y = 11; return true; });
        j.Start(pj.d,p,&d,&pj.sections);
        while (j.Running()) j.Step(Plane(10,0,0),1000);
        vol::Totals first,last,all;
        const auto& r = j.Result();
        Check("forward and reverse", r.Section(0,0,1,&first) && r.Section(0,2,1,&last) && r.Section(0,2,0,&all));
        const double half = (10 + PI * 2.5) * 4;
        Near("first half", first.fill, half, 4); Near("last half", last.fill, half, 4);
        Near("no overlap", first.fill + last.fill, all.fill);
        Near("arc length, not chords", all.fill, 2 * half);
        End();
    }
    {
        Begin("tied roads keep one boundary per control, even when a join curve uses the whole lead-in");
        // The other road runs along z, so each tie meets this one at a right angle.
        struct Case { const char* name; bool start, end, anchor; double radius, lead; };
        for (const Case& c : {Case{"start", true, false, false, 5, 30}, Case{"end", false, true, false, 5, 30},
                              Case{"start, whole lead-in", true, false, false, 15, 15},
                              Case{"start, reduced curve", true, false, false, 15, 6},
                              Case{"end, whole lead-in", false, true, false, 15, 15},
                              Case{"both, whole lead-in", true, true, false, 15, 6},
                              Case{"game anchor", false, false, true, 5, 0},
                              Case{"game anchor and start", true, false, true, 5, 30}}) {
            stake::Design d; d.f = {Feat("road",false,{{0,0,11},{40,0,11},{80,0,11}})};
            auto fitted = d.f[0];
            if (c.anchor) { d.f[0].tieStartId = 99; fitted.pts.insert(fitted.pts.begin(), stake::P{0,-6,11}); }
            align::Tie a, b;
            a.on = c.start; b.on = c.end; a.dz = b.dz = 1; a.avail = b.avail = c.lead;
            const auto fit = align::Build(fitted,0,[&](const stake::P&){ return c.radius; },5,2,a,b);
            Check(c.name, fit.tieStart == c.start && fit.tieEnd == c.end);
            const auto pj = proj::Build(d,{bank::Make(fit,0,20)},1);
            // Joining trims the virtual lead-in away. The controls must survive that too.
            std::vector<double> trimmed;
            proj::Centreline(pj.surf[0],1,true,false,&trimmed);
            Check(c.name, pj.sections[0].size() == 3 && trimmed.size() == (c.anchor ? 4u : 3u));
            vol::Params p; p.roadHalf = 2;
            vol::Job j; j.Start(pj.d,p,&d,&pj.sections);
            while (j.Running()) j.Step(Plane(10,0,0),1000);
            vol::Totals first,last,all;
            const auto& r = j.Result();
            Check(c.name, r.Section(0,0,1,&first) && r.Section(0,1,2,&last) && r.Section(0,0,2,&all));
            // 40 m x 4 m x 1 m. A section starts at the middle of its join curve, so a tied end is shorter.
            Near(c.name, first.fill, 160, c.start || c.anchor ? 12 : 1);
            Near(c.name, last.fill, 160, c.end ? 12 : 1);
            Near(c.name, first.fill + last.fill, all.fill);
        }
        End();
    }
    {
        Begin("no section estimate on a loop, disconnected points or a collapsed leg");
        stake::Design d; d.f = {Feat("road",false,{{0,0,10},{3,0,10},{3,3,10}})};
        vol::Job j; vol::Totals t;
        d.f[0].closed = true; j.Start(d,def,&d);
        Check("loop", !j.Result().Section(0,0,1,&t));
        d.f[0].closed = false; d.f[0].unlinked = true; j.Start(d,def,&d);
        Check("unlinked", !j.Result().Section(0,0,1,&t));
        d.f[0].unlinked = false; d.f[0].pts[1] = d.f[0].pts[0]; j.Start(d,def,&d);
        Check("collapsed", !j.Result().Section(0,0,1,&t));
        End();
    }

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
        Begin("same-sign reentry does not restart daylight in cursor, rows or quantities");
        stake::Design d; d.f = {Rect("pad", 0, 0, 10, 10, 10)};
        for (double ratio : {2., 3.}) for (int sign : {-1, 1}) {
            vol::Params p = def; p.cell = 0.5; p.cutSlope = p.fillSlope = ratio; p.maxReach = 8;
            size_t reads = 0;
            vol::Ground g = [&](float x, float, float* y) {
                ++reads;
                *y = 10 + sign * (1 + std::clamp(3 * (x - 14), 0.f, 3.f));
                return true;
            };
            const auto control = Run(d, Plane(10 + sign, 0, 0), p);
            vol::Job job; job.Start(d, p);
            bool bounded = true;
            while (job.Running()) {
                reads = 0;
                job.Step(g, 1);
                bounded &= reads <= 1;
            }
            Check("one read per step", bounded);
            Near("cut", job.Result().total.cut, control.total.cut);
            Near("fill", job.Result().total.fill, control.total.fill);
            Check("no false clipping", job.Result().total.clipped == 0);
            vol::Surface::Row row;
            const auto& surface = job.Design();
            surface.PrepareRow(5, row);
            vol::Hit hit;
            Check("continuous slope inside daylight", surface.At(11, 5, g, &hit) && hit.slope &&
                  surface.AtRow(11, row, g, &hit) && hit.slope);
            Check("no slope past daylight", !surface.At(15.5, 5, g, &hit) && !surface.AtRow(15.5, row, g, &hit));
            vol::Ground missing = [&](float x, float z, float* y) { return (x < 10.4f || x > 10.6f) && g(x, z, y); };
            Check("missing intervening terrain breaks the trace", !surface.At(11, 5, missing, &hit));
            Check("missing section counted as band loss", Run(d, missing, p).total.missingBand > 0);
        }
        End();
    }
    {
        Begin("slope that never meets the ground is reported as clipped");
        stake::Design d; d.f = {Rect("pad", 0, 0, 10, 10, 30)};
        vol::Params p = def; p.fillSlope = 2; p.maxReach = 5;
        auto r = Run(d, Plane(10, 0, 0), p);
        Check("clipped > 0", r.total.clipped > 0);
        d.f = {Rect("pad", 0, 0, 10, 10, 12.4)};
        Check("daylight inside the last grid ring is not clipping", Run(d, Plane(10, 0, 0), p).total.clipped == 0);
        vol::Job job; job.Start(d,p);
        size_t reads = 0;
        vol::Ground slow = [&](float, float, float* y) {
            ++reads;
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
            *y = 10;
            return true;
        };
        job.Step(slow, 0);
        Check("zero read budget stays zero", reads == 0);
        for (int i = 0; reads == 0 && i < 1000 && job.Running(); ++i) job.Step(slow, 1000, 1);
        Check("time limit checked between slow reads", reads == 1);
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
        Begin("ground change uses the last measured heights, including off-grade terrain");
        stake::Design d; d.f = {Rect("pad", 0, 0, 20, 20, 10)};
        vol::Params p; p.cell = 0.5; p.remaining = true;
        auto terrain = [](float x, float z, float* y) { *y = 7.f + x * .125f - z * .25f; return x >= 1; };
        vol::Job job;
        job.Start(d, p);
        while (job.Running()) job.Step(terrain, 123);
        const auto& r = job.Result();
        const auto same = r.CheckGround(terrain, .03);
        Check("all fixed probes match and no missing cell was sampled", r.seen == 1520 && same.checked == 512 && !same.changed);
        auto raised = [&](float x, float z, float* y) { terrain(x,z,y); *y += .125f; return true; };
        Check("at tolerance is unchanged", r.CheckGround(raised, .125).changed == 0);
        Check("above tolerance counts", r.CheckGround(raised, .03).changed == 512);
        Check("checking never replaces the baseline", !r.CheckGround(terrain, .03).changed);
        Check("missing reader has no comparisons", !r.CheckGround({}, .03).checked);
        Check("invalid reads are unavailable", !r.CheckGround([](float, float, float* y) { *y = NAN; return true; }, .03).checked);
        job.Start(d, p);
        while (job.Running()) job.Step(raised, 17);
        Check("refresh establishes a new baseline", job.Result().CheckGround(raised, .03).changed == 0);
        const auto lower = job.Result().CheckGround(terrain, .03);
        Check("lower ground counts and missing reads are excluded", lower.checked > 0 && lower.checked < 512 && lower.changed == lower.checked);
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

    {
        Begin("completion before any digging is the share of cells already within tolerance (QS-3)");
        stake::Design d; d.f = {Rect("pad", 0, 0, 2, 2, 10)};
        vol::Params p; p.cell = 0.5; p.tolerance = 0.10; p.remaining = true;
        vol::Job j; j.Start(d, p);
        auto ground = [](float x, float, float* y) { *y = x < 0.5f ? 10.05f : 12.0f; return true; };   // one column of four of cells is within 10 cm
        while (j.Running()) j.Step(ground, 1000);
        Check("undug: completion = within-tolerance share", j.Result().total.cells == 16 && std::fabs(j.Result().total.Completion() - 25.0) < 0.001);
        End();
    }

    {
        // Surface::At is the reference; PrepareRow + AtRow (the map overlay's row-filtered path) must give the same
        // bool, feature, slope, y, out, the same ground reads (x, z in order) and the same exact reads.
        Begin("row-filtered AtRow == At: pads, roads, ties, rounded ends, ground, slopes, exact, boundaries");
        stake::Design d;
        stake::Feature trimmed = Feat("trimmed pad", true, {{30, 0, 12}, {40, 0, 12}, {40, 10, 12.5}, {30, 10, 12.5}, {60, 5, 14}});
        trimmed.tri = {{0, 1, 2}, {0, 2, 3}};                 // the long triangle to the far stick is cut
        trimmed.cut = {{1, 4, 2}};
        d.f = {Rect("pad a", 0, 0, 10, 10, 11), Rect("pad b", 5, 5, 15, 12, 13), trimmed,
               Feat("road over pad", false, {{-5, 5, 10.5}, {25, 5, 10.5}}),
               Feat("bend", false, {{-10, 20, 11}, {30, 20, 12}, {30, 40, 12.5}}),
               Feat("tie west", false, {{50, 30, 11}, {50, 50, 11}}), Feat("tie east", false, {{58, 30, 12}, {58, 50, 12}}),
               Feat("diagonal", false, {{0, 50, 10}, {20, 58, 11.5}}),
               Feat("loop", false, {{70, 0, 11}, {80, 0, 11.5}, {80, 8, 12}}), Rect("pad d", 90, 20, 94, 24, 12)};
        d.f[8].closed = true;
        d.f.push_back(Feat("single", false, {{-20, -10, 11}}));          // no legs
        d.f.push_back(Feat("bad", false, {{NAN, 0, 11}, {5, 5, 11}, {9, 9, 11}}));   // a non-finite leg is dropped
        const double RH = 4, REACH = 15;
        std::vector<double> xs, zs;
        for (double x = -30; x <= 100; x += 0.5) xs.push_back(x);
        for (double z = -20; z <= 70; z += 0.5) zs.push_back(z);
        for (auto& f : d.f)
            for (auto& q : f.pts) {
                if (!std::isfinite(q.x) || !std::isfinite(q.z)) continue;
                for (double o : {0.0, 0.01, 1e-9, RH, RH + 1e-9, REACH, REACH + 1e-9, RH + REACH, RH + REACH + 1e-9, 0.01 + REACH, 0.01 + REACH + 1e-8, 0.01 + REACH + 1e-7}) {
                    for (double sg : {-1.0, 1.0}) { xs.push_back(q.x + sg * o); zs.push_back(q.z + sg * o); }
                }
            }
        xs.push_back(54); zs.push_back(40);                      // the tie roads' midline, and a point on it
        std::sort(xs.begin(), xs.end()); xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
        std::sort(zs.begin(), zs.end()); zs.erase(std::unique(zs.begin(), zs.end()), zs.end());

        struct Case { const char* name; double cut, fill; };
        const Case slopeModes[] = {{"slopes off", 0, 0}, {"cut+fill", 2, 2}, {"fill only", 0, 2}, {"cut only", 1.5, 0}};
        const int groundModes = 5;   // plane, false strip, NaN strip, no ground at all, a plane that crosses the pad heights
        long compared = 0, bad = 0;
        for (const auto& sm : slopeModes)
            for (int gm = 0; gm < groundModes; gm++)
                for (int ex = 0; ex < 2; ex++) {
                    vol::Params p; p.roadHalf = RH; p.maxReach = REACH; p.cutSlope = sm.cut; p.fillSlope = sm.fill;
                    vol::Surface s; s.Set(d, p);
                    if (ex) s.SetExact([](int f, double x, double z, double* y) {
                        if (f < 3) return false;                         // pads: no exact height
                        if (x > 60 && x < 62) { *y = NAN; return true; }   // a NaN answer falls back to the line's height
                        *y = 11.25 + 0.01 * x - 0.005 * z + f * 0.01; return true;
                    });
                    std::vector<float> readsAt, readsRow;
                    auto base = Plane(11.5, 0.05, 0.02);
                    auto make = [&](std::vector<float>* log) -> vol::Ground {
                        if (gm == 3) return vol::Ground();
                        return [&base, gm, log](float x, float z, float* y) {
                            log->push_back(x); log->push_back(z);
                            if (gm == 1 && x >= 20 && x <= 25) return false;
                            if (gm == 2 && z >= 12 && z <= 16) { *y = NAN; return true; }
                            if (gm == 4) { *y = 12 + 2 * std::sin(0.3 * x) * std::cos(0.2 * z); return true; }
                            return base(x, z, y);
                        };
                    };
                    const vol::Ground gAt = make(&readsAt), gRow = make(&readsRow);
                    vol::Surface::Row row;                                // one Row for the whole sweep, as the overlay will keep it
                    for (size_t zi = 0; zi < zs.size(); zi++) {
                        const double z = zs[zi];
                        s.PrepareRow(z, row);
                        for (int pass = 0; pass < 2; pass++)              // left to right, then right to left on the same prepared row
                            for (size_t k = 0; k < xs.size(); k++) {
                                const double x = pass ? xs[xs.size() - 1 - k] : xs[k];
                                readsAt.clear(); readsRow.clear();
                                vol::Hit ha, hr;
                                ha.feature = 77; hr.feature = 77;          // stale values must be overwritten the same way
                                const bool a = s.At(x, z, gAt, &ha), b = s.AtRow(x, row, gRow, &hr);
                                compared++;
                                const bool same = a == b && ha.feature == hr.feature && ha.slope == hr.slope &&
                                                  ((std::isnan(ha.y) && std::isnan(hr.y)) || ha.y == hr.y) && ha.out == hr.out && readsAt == readsRow;
                                if (!same && bad++ < 5)
                                    printf("      %s ground %d exact %d at (%.9g, %.9g): At %d f%d s%d y%.9g out%.9g reads %zu | Row %d f%d s%d y%.9g out%.9g reads %zu\n", sm.name, gm, ex, x, z,
                                           a, ha.feature, ha.slope, ha.y, ha.out, readsAt.size() / 2, b, hr.feature, hr.slope, hr.y, hr.out, readsRow.size() / 2);
                            }
                    }
                }
        Check("every point identical", bad == 0);
        Check("swept something", compared > 1000000);
        // the sweep reaches every kind of answer (so a vacuous pass is impossible)
        {
            vol::Params p; p.roadHalf = RH; p.maxReach = REACH; p.cutSlope = 2; p.fillSlope = 2;
            vol::Surface s; s.Set(d, p);
            vol::Surface::Row row;
            int top[16] = {}, slope = 0, none = 0;
            for (double z : zs) { s.PrepareRow(z, row); for (double x : xs) { vol::Hit h; if (!s.AtRow(x, row, Plane(11.5, 0.05, 0.02), &h)) none++; else if (h.slope) slope++; else top[h.feature]++; } }
            Check("pads and roads all hit", top[0] > 0 && top[1] > 0 && top[2] > 0 && top[3] > 0 && top[4] > 0 && top[5] > 0 && top[6] > 0 && top[7] > 0 && top[8] > 0 && top[9] > 0);
            Check("slopes and misses occur", slope > 1000 && none > 1000);
        }
        End();
    }

    printf("volumes: %d of %d tests passed\n", g_tests - g_fails, g_tests);
    return g_fails ? 1 : 0;
}
