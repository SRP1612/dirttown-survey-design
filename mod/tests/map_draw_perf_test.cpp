// map_draw_perf_test.cpp - what the map window costs per frame on the REAL mapview::Draw path (map_perf_test.cpp only
// times a synthetic grid + contour loop). A headless Dear ImGui context with no renderer, a realistic design (about 300
// sticks: straight, curved, serpentine and loop roads, three pads) and every layer on. Each frame runs the real
// ImGui::NewFrame -> mapview::Draw -> ImGui::Render, so the cost of building the draw lists (what the game's ImGui
// backend then uploads) is included; the timer hooks of mapview::MapState::timer give the per-layer split.
//
// Not measured (no game, no GPU): the ImGui DX backend's upload / present, the game's own ground lookup (here a cheap
// formula), and the game's frame. Frame times are therefore a floor for the player's per-frame cost, a regression
// signal rather than an absolute: the budgets below catch only gross regressions (about 10x the usual figures).
//
// mapview_test.bat-style build: map_draw_perf_test.bat (run_tests.bat calls it). Set MAP_PERF_SCALE=<x> to scale every
// budget (a slow or loaded machine); MAP_PERF_QUIET=1 hides the table.
#include "modloader.h"
#include "paper.h"
#include "imgui_internal.h"
#include "../src/stakeout.h"
#include "../src/align.h"
#include "../src/bank.h"
#include "../src/proj.h"
#include "../src/contours.h"
#include "../src/mapview.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static int g_fails = 0, g_checks = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
#define CHECKF(c, ...) do { g_checks++; if (!(c)) { g_fails++; printf("FAIL line %d: %s  ", __LINE__, #c); printf(__VA_ARGS__); printf("\n"); } } while (0)

static double NowMs() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static double g_scale = 1;
static bool g_quiet = false;
static double g_worst = 0;
static int g_maxVtx = 0;

// ---- the scene -------------------------------------------------------------------------------------------------------
static bool Ground(float x, float z, float* y) {
    if (std::fabs(x) > 500 || std::fabs(z) > 500) return false;                   // the map's edge
    *y = float(20 + 6 * std::sin(x * 0.011) + 5 * std::cos(z * 0.013) + 0.02 * x + 0.6 * std::sin(x * 0.15) * std::cos(z * 0.12));
    return true;
}
static double G(double x, double z) { float y = 0; Ground(float(x), float(z), &y); return y; }

struct Scene {
    stake::Design d;
    std::vector<align::Alignment> al;
    std::vector<bank::Surface> banks;
    proj::Projection pj;
    uint32_t nextId = 1;
    size_t sticks = 0;

    std::vector<stake::Stick> Pts(size_t n, double (*xf)(double, double, size_t), double (*zf)(double, double, size_t), double a, double b, double lift) {
        std::vector<stake::Stick> s;
        for (size_t i = 0; i < n; i++) {
            const double x = xf(a, b, i), z = zf(a, b, i);
            const float mark = float(G(x, z) + lift * std::sin(double(i) * 0.4) + 0.3);
            stake::Stick k{float(x), float(z), mark, mark, 0, nextId++};
            s.push_back(k);
        }
        return s;
    }
    void Road(int colour, std::vector<stake::Stick> s, bool loop = false) {
        sticks += s.size();
        std::vector<uint32_t> ids; for (auto& k : s) ids.push_back(k.id);
        stake::AddArea(d, colour, false, s.data(), s.size(), loop ? &ids : nullptr);
    }
    void Pad(int colour, const std::vector<std::pair<double, double>>& xy, double lift) {
        std::vector<stake::Stick> s;
        for (auto& p : xy) { const float m = float(G(p.first, p.second) + lift); s.push_back({float(p.first), float(p.second), m, m, 0, nextId++}); }
        sticks += s.size();
        stake::AddArea(d, colour, true, s.data(), s.size());
    }

    Scene() {
        // 0 Red: a long straight road, 80 sticks
        Road(0, Pts(80, [](double, double, size_t i) { return -300.0 + 7.6 * double(i); }, [](double, double, size_t) { return -150.0; }, 0, 0, 0.8));
        // 1 Blue: a curved road (a serpentine of 100 sticks: real bends of 20 to 40 m radius)
        Road(1, Pts(100, [](double, double, size_t i) { return -300.0 + 6.0 * double(i); }, [](double, double, size_t i) { return 60 + 55 * std::sin((-300.0 + 6.0 * double(i)) * 0.03); }, 0, 0, 0.6));
        // 3 Green: a loop road (an ellipse of 48 sticks)
        Road(3, Pts(48, [](double, double, size_t i) { return -150 + 110 * std::cos(double(i) * 6.283185307 / 48); }, [](double, double, size_t i) { return 220 + 70 * std::sin(double(i) * 6.283185307 / 48); }, 0, 0, 0.5), true);
        // 4 Black: a zigzag, 40 sticks
        Road(4, Pts(40, [](double, double, size_t i) { return 120.0 + 9.0 * double(i); }, [](double, double, size_t i) { return 100.0 + ((i / 5) % 2 ? 1 : -1) * 4.0 * double(i % 5) ; }, 0, 0, 1.0));
        // 5 Purple: a short branch, 14 sticks
        Road(5, Pts(14, [](double, double, size_t i) { return 40.0 + 12.0 * double(i); }, [](double, double, size_t i) { return -140.0 + 14.0 * double(i); }, 0, 0, 0.4));
        // 2 Yellow pad: 5 x 5 sticks (a pad with sticks inside: the Delaunay top)
        { std::vector<std::pair<double, double>> p; for (int i = 0; i < 5; i++) for (int j = 0; j < 5; j++) p.push_back({150.0 + 8 * i, 180.0 + 8 * j}); Pad(2, p, 0.5); }
        // 6 Pink pad: a ring of 12 and 3 inside
        { std::vector<std::pair<double, double>> p; for (int i = 0; i < 12; i++) p.push_back({240 + 22 * std::cos(i * 0.5236), -60 + 18 * std::sin(i * 0.5236)}); p.push_back({240, -60}); p.push_back({248, -55}); p.push_back({232, -66}); Pad(6, p, 0.2); }
        // 7 Cyan pad: a rectangle
        Pad(7, {{-260, -80}, {-220, -80}, {-220, -50}, {-260, -50}}, 0.0);

        // alignments and banked surfaces as the mod builds them (curves on)
        for (size_t i = 0; i < d.f.size(); i++) {
            const auto& ft = d.f[i];
            if (ft.pad || ft.pts.size() < 3) continue;
            al.push_back(align::Build(ft, i, [](const stake::P&) { return 15.0; }, 5.0));
        }
        for (auto& a : al) banks.push_back(bank::Make(a, 4.0, 20, 0.67));
        pj = proj::Build(d, banks, 1.0);
    }
};

// ---- the harness -----------------------------------------------------------------------------------------------------
struct Sample { double total = 0, ground = 0, design = 0, contours = 0, tint = 0; int vtx = 0, idx = 0; };
struct Stat { double med = 0, p95 = 0, max = 0, mean = 0; };
static Stat Of(std::vector<double> v) {
    Stat s; if (v.empty()) return s;
    std::sort(v.begin(), v.end());
    s.med = v[v.size() / 2]; s.p95 = v[std::min(v.size() - 1, size_t(double(v.size()) * 0.95))]; s.max = v.back();
    double t = 0; for (double x : v) t += x; s.mean = t / double(v.size());
    return s;
}
static Stat Col(const std::vector<Sample>& s, double Sample::*f) { std::vector<double> v; for (auto& x : s) v.push_back(x.*f); return Of(v); }
static double Other(const Sample& s) { return std::max(0.0, s.total - s.ground - s.design - s.contours - s.tint); }

struct Rig {
    Scene sc;
    mapview::MapState st;
    mapview::MapInput in;
    bool open = true;
    Sample acc;                                        // the layer timers add into this

    Rig() {
        in.design = &sc.d; in.aligns = &sc.al; in.banks = &sc.banks; in.roadWidth = 6;
        in.selected = 3;
        in.e0 = 1000; in.n0 = 5000; in.roadHalf = 4; in.site = 7;
        in.ground = Ground;
        in.exact = [this](size_t f, double x, double z, double* y) { return sc.pj.Height(f, x, z, y); };
        in.surface = &sc.pj.d; in.surfaceSig = 1;
        in.cutSlope = in.fillSlope = 2; in.slopeReach = 15;
        in.have = true; in.px = 20; in.pz = 40; in.heading = 90; in.headingOk = true;
        st.site = in.site; st.placed = true; st.follow = false; View(2.0, 0, 40);
        st.timer.now = NowMs; st.timer.ground = &acc.ground; st.timer.design = &acc.design; st.timer.contours = &acc.contours; st.timer.tint = &acc.tint;
    }
    void View(double ppm, double cx, double cz) { st.ppm = ppm; st.cx = cx; st.cz = cz; }
    void Layers(bool contours, bool proposed, bool tint, int shade, bool cf) { st.contours = contours; st.proposed = proposed; st.tint = tint; st.shade = shade; st.cfContours = cf; }

    Sample Frame() {
        acc = Sample();
        const double t0 = NowMs();
        ImGui::NewFrame();
        mapview::Draw(st, in, &open);
        ImGui::Render();
        Sample s = acc; s.total = NowMs() - t0;
        if (const ImDrawData* dd = ImGui::GetDrawData()) { s.vtx = dd->TotalVtxCount; s.idx = dd->TotalIdxCount; }
        g_worst = std::max(g_worst, s.total);
        g_maxVtx = std::max(g_maxVtx, s.vtx);
        return s;
    }
    // a cache still filling or waiting to be traced (a layer that is off keeps its dirty flag; that is not work)
    bool Busy() const {
        return st.groundNext.left > 0 || st.designNext.left > 0 || (st.contours && st.egDirty) || (st.proposed && st.fgDirty) || (st.cfContours && st.cfDirty);
    }
    // frames until the caches are full and the contours traced (cold open, or after the view changed); the samples go in `out`
    int Settle(std::vector<Sample>* out = nullptr, int cap = 20000) {
        int quiet = 0, n = 0;
        while (n < cap && quiet < 3) { Sample s = Frame(); if (out) out->push_back(s); ++n; quiet = Busy() ? 0 : quiet + 1; }
        return n;
    }
    std::vector<Sample> Steady(int n) { std::vector<Sample> v; for (int i = 0; i < n; i++) v.push_back(Frame()); return v; }
    ImVec2 Mid() const { return ImVec2((st.canvasMin.x + st.canvasMax.x) * 0.5f, (st.canvasMin.y + st.canvasMax.y) * 0.5f); }
};

static void Row(const char* name, const std::vector<Sample>& s, int frames = -1) {
    if (g_quiet) return;
    const Stat t = Col(s, &Sample::total), g = Col(s, &Sample::ground), d = Col(s, &Sample::design), c = Col(s, &Sample::contours), ti = Col(s, &Sample::tint);
    std::vector<double> o; int vtx = 0; for (auto& x : s) { o.push_back(Other(x)); vtx = std::max(vtx, x.vtx); }
    const Stat ot = Of(o);
    printf("  %-34s %4d  %7.2f %7.2f %7.2f | %6.2f %6.2f %6.2f %6.2f %6.2f | %7d\n", name, frames >= 0 ? frames : int(s.size()),
           t.med, t.p95, t.max, g.med, d.med, c.med, ti.med, ot.med, vtx);
}
static void Header(const char* title) {
    if (g_quiet) return;
    printf("\n%s\n  %-34s %4s  %7s %7s %7s | %6s %6s %6s %6s %6s | %7s\n", title, "case", "n", "med ms", "p95", "max", "ground", "design", "contrs", "tint", "other", "vtx");
}

// every cell of the finished design grid against Surface::At (the reference, no row filtering) on the same ground grid
static bool GridMatchesSurface(Rig& r, int* finite) {
    bool matches = r.st.design.w && r.st.design.left == 0;
    const vol::Ground ground = [&r](float x, float z, float* y) { double g; if (!r.st.ground.At(x, z, &g)) return false; *y = float(g); return true; };
    for (size_t i = 0; i < r.st.design.Size(); ++i) {
        vol::Hit hit; const bool got = r.st.surf.At(r.st.design.X(int(i % r.st.design.w)), r.st.design.Z(int(i / r.st.design.w)), ground, &hit);
        const float actual = r.st.design.y[i];
        if (got) { ++*finite; matches &= std::isfinite(actual) && actual == float(hit.y); }
        else matches &= !std::isfinite(actual);
    }
    return matches;
}

// every layer on: what a player editing a road with the cut / fill tint sees
static void AllOn(Rig& r) { r.Layers(true, true, true, 1, true); r.st.curves = true; r.st.unfinished = false; }

static void CheckRoadEdgeWork() {
    Rig r;
    r.Layers(false, false, false, 0, false);
    r.in.ground = {};                                     // isolate edge reads from the grids and footer
    r.in.have = false;
    r.in.selected = size_t(-1);
    r.st.curves = r.st.tintOrig = true;
    ImGui::GetIO().AddMousePosEvent(-1000, -1000);
    int originalReads = 0;
    r.in.original = [&](float x, float z, float* y) {
        ++originalReads;
        return Ground(x, z, y);
    };
    auto reads = [&] { originalReads = 0; r.Frame(); return originalReads; };
    r.View(20, 5000, 5000);
    CHECK(reads() == 0);                                  // bank geometry is present but wholly outside the view
    r.View(20, 0, -150);
    const int visible = reads();
    int eager = 0;
    for (const auto& road : r.sc.banks) if (road.roadEnd > road.roadStart) {
        const int n = std::clamp(int((road.roadEnd - road.roadStart) * r.st.ppm / (4 * paper::S())), 2, 4000);
        eager += 2 * (n + 1);                             // one ground read per edge per station before culling
    }
    CHECKF(visible > 0 && visible < eager / 4, "close view: %d original reads, eager baseline %d", visible, eager);
    CHECK(reads() == visible);                            // steady view, fresh ground samples each frame
    r.st.curves = false;
    CHECK(reads() == 0);
    r.st.curves = true; r.st.tintOrig = false;
    CHECK(reads() == 0);                                  // live ground mode does not read the original snapshot
    r.st.tintOrig = true;
    CHECK(reads() == visible);
    if (!g_quiet) printf("  bank edges: %d original reads in steady close view (eager %d), 0 offscreen\n", visible, eager);
}

int main() {
    if (const char* s = std::getenv("MAP_PERF_SCALE")) { const double v = std::atof(s); if (v > 0) g_scale = v; }
    if (const char* q = std::getenv("MAP_PERF_QUIET")) g_quiet = q[0] == '1';

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; io.DisplaySize = ImVec2(1920, 1080); io.DeltaTime = 1.0f / 60;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    { Rig warm; for (int i = 0; i < 3; i++) warm.Frame(); }                        // the font atlas, the window: not what we time
    CheckRoadEdgeWork();

    // Compare the extra geometry drawn for interior pad faces, excluding
    // differences in toolbar text and point labels between design sources.
    int stakeIndices = 0;
    for (bool project : {false, true}) {
        Rig r;
        r.in.independent = project;
        r.Layers(false, false, false, 0, false);
        r.View(6, 166, 196);
        r.Settle();
        const int withFaces = r.Frame().idx;
        for (auto& f : r.sc.d.f) if (f.pad) f.tri.clear();
        const int extra = withFaces - r.Frame().idx;
        CHECK(extra > 0);
        if (!project) stakeIndices = extra;
        else CHECK(extra == stakeIndices);
    }

    // does the scene have what it should: roads (one curved, one a loop), pads, many sticks
    {
        Rig r;
        size_t pads = 0, roads = 0, loops = 0; for (auto& f : r.sc.d.f) { if (f.pad) pads++; else roads++; if (f.closed) loops++; }
        CHECK(pads == 3 && roads == 5 && loops == 1);
        CHECK(r.sc.sticks >= 300 && r.sc.d.Stakes() == r.sc.sticks);
        size_t curved = 0, closed = 0; for (auto& b : r.sc.banks) { if (b.Curved()) curved++; if (b.closed) closed++; }
        CHECKF(curved >= 2 && closed == 1, "curved surfaces %zu, loop surfaces %zu", curved, closed);
    }

    // ---- 1. cold open, every layer on: the frames until the grids and contours are done, and the worst one --------------
    Header("1. cold open (every layer on, zoomed out over the whole site)");
    std::vector<Sample> cold; int settleFrames;
    double coldWork;
    {
        Rig r; AllOn(r);
        settleFrames = r.Settle(&cold);
        coldWork = 0; for (auto& s : cold) coldWork += s.total;
        Row("cold open, all layers", cold);
        // the layers really ran: otherwise a fast frame would only mean the test measured nothing
        CHECK(r.st.ground.w > 0 && r.st.design.w > 0);
        CHECKF(r.st.egSegs.size() > 200 && r.st.fgSegs.size() > 100 && r.st.cfSegs.size() > 50, "contours %zu / %zu / %zu", r.st.egSegs.size(), r.st.fgSegs.size(), r.st.cfSegs.size());
        CHECK(!r.Busy());
        // The completed grid drives tint: compare every cell against the same exact surface.
        int finite = 0;
        const bool matches = GridMatchesSurface(r, &finite);
        CHECKF(matches && finite > 0, "completed tint grid matches surface (%d finite samples)", finite);
        if (!g_quiet) printf("  settled after %d frames, %.1f ms of work in all\n", settleFrames, coldWork);
    }

    // ---- 1b. what the cold open's cost is made of: the same open with one thing changed ---------------------------------
    // (the design layer samples the PROPOSED surface designPerFrame points a frame; its per-sample cost is the hitch)
    Header("1b. cold open variants (work = all frames until settled)");
    struct Variant { const char* name; bool p, t, cf; double slope; };
    const Variant variants[] = {
        {"proposed contours only", true, false, false, 2}, {"tint only (classic)", false, true, false, 2},
        {"all layers, side slopes off", true, true, true, 0}, {"all layers, side slopes 2:1", true, true, true, 2},
    };
    for (const Variant& v : variants) {
        Rig r; r.Layers(true, v.p, v.t, v.t ? 0 : 1, v.cf); r.in.cutSlope = r.in.fillSlope = v.slope; r.in.slopeReach = v.slope > 0 ? 15 : 0;
        std::vector<Sample> s; const int n = r.Settle(&s);
        double work = 0, worst = 0; for (auto& x : s) { work += x.total; worst = std::max(worst, x.total); }
        Row(v.name, s, n);
        if (!g_quiet) printf("      work %.0f ms, worst frame %.0f ms\n", work, worst);
    }

    // ---- 2. layer matrix: steady-state frame (nothing changing) per layer combination ------------------------------------
    Header("2. steady frames by layer set (the view still, 90 frames each)");
    struct Combo { const char* name; bool c, p, t; int shade; bool cf; map_perf::Detail detail; };
    const Combo combos[] = {
        {"bare (no layers)", false, false, false, 0, false, map_perf::Detail::Normal},
        {"existing contours", true, false, false, 0, false, map_perf::Detail::Normal},
        {"+ proposed contours", true, true, false, 0, false, map_perf::Detail::Normal},
        {"+ tint classic", true, true, true, 0, false, map_perf::Detail::Normal},
        {"+ tint smooth", true, true, true, 1, false, map_perf::Detail::Normal},
        {"+ tint bands", true, true, true, 2, false, map_perf::Detail::Normal},
        {"all (smooth + cut/fill contours)", true, true, true, 1, true, map_perf::Detail::Normal},
        {"all, detail Low", true, true, true, 1, true, map_perf::Detail::Low},
        {"all, detail High", true, true, true, 1, true, map_perf::Detail::High},
    };
    Stat steadyAll{}, steadyBare{};
    for (const Combo& c : combos) {
        Rig r; r.Layers(c.c, c.p, c.t, c.shade, c.cf); r.st.detail = c.detail;
        r.Settle();
        auto v = r.Steady(90);
        Row(c.name, v);
        const Stat t = Col(v, &Sample::total);
        if (!std::string(c.name).compare(0, 3, "all") && c.detail == map_perf::Detail::Normal) steadyAll = t;
        if (!std::string(c.name).compare(0, 4, "bare")) steadyBare = t;
    }

    // ---- 3. interaction: pan, zoom, hover, stick selected, with every layer on ------------------------------------------
    Header("3. interaction (every layer on)");
    Stat panS{}, zoomS{}, afterS{}, editS{};
    {
        Rig r; AllOn(r); r.Settle();
        ImGuiIO& o = ImGui::GetIO();
        // hover: the readout under the cursor (E / N / ground / design) on every frame
        o.AddMousePosEvent(r.Mid().x, r.Mid().y); r.Frame();
        std::vector<Sample> hov;
        for (int i = 0; i < 90; i++) { o.AddMousePosEvent(r.Mid().x + float(i % 40) * 3 - 60, r.Mid().y + float(i % 25) * 3 - 40); hov.push_back(r.Frame()); }
        Row("hover (cursor moving)", hov);
        // a drag pan: left button, 60 frames of 6 px, then the frames until the caches have caught up
        std::vector<Sample> pan;
        o.AddMousePosEvent(r.Mid().x, r.Mid().y); r.Frame();
        o.AddMouseButtonEvent(0, true); r.Frame();
        for (int i = 1; i <= 60; i++) { o.AddMousePosEvent(r.Mid().x + float(i) * 6, r.Mid().y + float(i % 7)); pan.push_back(r.Frame()); }
        o.AddMouseButtonEvent(0, false); pan.push_back(r.Frame());
        Row("pan: dragging (60 frames)", pan);
        panS = Col(pan, &Sample::total);
        std::vector<Sample> after; const int n = r.Settle(&after);
        Row("pan: settling after release", after, n);
        afterS = Col(after, &Sample::total);
        CHECK(!r.Busy());
        // wheel zoom in on the loop road, 12 notches
        std::vector<Sample> zoom;
        o.AddMousePosEvent(r.Mid().x, r.Mid().y); r.Frame();
        for (int i = 0; i < 12; i++) { o.AddMouseWheelEvent(0, i < 6 ? 1.0f : -1.0f); zoom.push_back(r.Frame()); }
        Row("wheel zoom in then out (12)", zoom);
        zoomS = Col(zoom, &Sample::total);
        std::vector<Sample> zafter; const int zn = r.Settle(&zafter);
        Row("zoom: settling", zafter, zn);
        // zoomed in on the loop road (the heaviest per-pixel layers: labels, ticks, bank edges)
        r.View(10, -150, 220); r.Settle();
        Row("zoomed in on the loop (10 px/m)", r.Steady(90));
        // edit mode with a stick selected: the selection panel and handles
        r.View(2.0, 0, 40); r.st.edit = true; r.in.selected = 20; r.Settle();
        Row("edit mode, stick selected", r.Steady(90));
        // a road edit: the design changes every frame (a stick dragged): the design is re-hashed, the surface rebuilt
        std::vector<Sample> ed; std::vector<double> rebuild;
        for (int i = 0; i < 12; i++) {
            r.sc.d.f[0].pts[10].z = float(-150 + (i % 8)); r.sc.d.f[0].pts[10].y = float(25 + (i % 5) * 0.1);   // the stick moves; the surface follows
            const double rebuildStart = NowMs();
            r.sc.al.clear(); r.sc.banks.clear();
            for (size_t k = 0; k < r.sc.d.f.size(); k++) { const auto& ft = r.sc.d.f[k]; if (!ft.pad && ft.pts.size() >= 3) r.sc.al.push_back(align::Build(ft, k, [](const stake::P&) { return 15.0; }, 5.0)); }
            for (auto& a : r.sc.al) r.sc.banks.push_back(bank::Make(a, 4.0, 20, 0.67));
            r.sc.pj = proj::Build(r.sc.d, r.sc.banks, 1.0); r.in.surfaceSig = 100 + uint64_t(i);
            rebuild.push_back(NowMs() - rebuildStart);
            ed.push_back(r.Frame());
        }
        Row("design edited: draw only (12)", ed);
        if (!g_quiet) { const Stat b = Of(rebuild); printf("  edit rebuild separately: median %.2f ms, p95 %.2f ms, max %.2f ms\n", b.med, b.p95, b.max); }
        editS = Col(ed, &Sample::total);
        const uint64_t oldHash = r.st.designHash;
        r.Settle();
        CHECK(!r.Busy() && r.st.designHash != oldHash && r.st.designHash == r.st.designNextHash);
        // the persisted fill row (MapState::designRow) must not outlive the surface it was cut from: the edited surface's grid
        // equals Surface::At cell for cell
        int editFinite = 0;
        const bool editMatches = GridMatchesSurface(r, &editFinite);
        CHECKF(editMatches && editFinite > 0, "grid after the design edit matches the edited surface (%d finite samples)", editFinite);
    }

    // ---- 3b. a full site of machines, close in and at the widest zoom ---------------------------------------------------
    {
        vehicle_markers::Snapshot fleet;
        for (int i = 0; i < 400; i++) {
            vehicle_markers::Machine m;
            static constexpr const char* ids[] = {"dozer", "hauler", "delivered_volvo_l350h", ""};
            vehicle_markers::Identify(ids[i % 4], m);
            m.x = -200 + 21.3 * (i % 20); m.z = -200 + 23.7 * (i / 20); fleet.others.push_back(m);
        }
        for (double ppm : {2.0, 0.1}) {
            Rig r; AllOn(r); r.View(ppm, 0, 40); r.Settle();
            const auto bare = r.Steady(60);
            r.in.liveVehicles = &fleet;
            const auto busy = r.Steady(60);
            Row(ppm > 1 ? "2 px/m, no machines" : "0.1 px/m, no machines", bare);
            Row(ppm > 1 ? "2 px/m, 400 machines" : "0.1 px/m, 400 machines", busy);
            const double extra = Col(busy, &Sample::total).med - Col(bare, &Sample::total).med;
            CHECKF(extra < 5 * g_scale, "400 machines add %.2f ms a frame", extra);
        }
    }

    // ---- 4. a fill cut off in the middle of a row, then the surface changes under it ------------------------------------
    // The fill row is kept across frames (MapState::designRow). Zoomed in, the grid's first row is inside the design; one
    // sample a frame leaves the fill in the middle of it, and the surface then gains a road along that very row: a row not
    // re-cut for the new surface would not see it. The finished grid must still equal Surface::At cell for cell.
    {
        Rig r; AllOn(r); r.View(6, 0, 0); r.Settle();
        r.st.designPerFrame = 1;
        r.in.surfaceSig++;                                  // a new surface (same shape): a fresh grid, filled one sample a frame
        int n = 0;
        while (n < 20000 && !(r.st.designNext.left > 0 && r.st.designNext.next > 0 && !r.st.designRow.ids.empty() && r.st.designRowSurf == r.st.surfHash)) { r.Frame(); n++; }
        CHECKF(n < 20000 && r.st.designNext.next < size_t(r.st.designNext.w), "fill is mid-way through its first row with primitives in it (%d frames)", n);
        const uint64_t before = r.st.surfHash;
        stake::Feature extra; extra.name = "extra road";           // a road along the very row the fill is cutting
        const auto& g = r.st.designNext;
        extra.pts = {{g.X(20), g.Z(0), 22.0}, {g.X(g.w - 20), g.Z(0), 22.0}};
        r.sc.pj.d.f.push_back(extra);
        r.in.surfaceSig++;
        r.Frame();
        CHECK(r.st.surfHash != before);
        r.st.designPerFrame = 4000;
        r.Settle();
        int finite = 0;
        const bool matches = GridMatchesSurface(r, &finite);
        CHECKF(matches && finite > 0, "grid after the surface changed mid-row matches the new surface (%d finite samples)", finite);
    }

    // ---- budgets: only gross regressions (6 to 30 times the usual figures on a busy machine: other work running makes
    // these timings vary by 2x between runs, so a tight limit would flake). Frames are CPU only (no GPU, no game);
    // on a slower machine run with MAP_PERF_SCALE=3 or so.
    const double kSteady = 50 * g_scale;      // ms: a steady frame, every layer on (a 60 fps frame is 16.7 ms; usual 2 to 4 ms)
    const double kBare = 25 * g_scale;        // ms: a steady frame with no layers (usual 1 to 2 ms)
    const double kWorst = 2000 * g_scale;     // ms: the worst single frame of any case (includes OS scheduling delays)
    const double kCold = 20000 * g_scale;     // ms: all the work of a cold open (includes the draw cost of each refill frame)
    const int kSettleFrames = int(300 * std::max(1.0, g_scale));            // frames to fill the caches on a cold open (usual 40)
    const int kVtx = 600000;                  // vertices in a frame (usual 130k; the game's backend takes 32-bit indices)
    const double worst = g_worst;
    CHECKF(steadyAll.med < kSteady, "steady frame, all layers: median %.2f ms > %.0f", steadyAll.med, kSteady);
    CHECKF(steadyBare.med < kBare, "steady frame, no layers: median %.2f ms > %.0f", steadyBare.med, kBare);
    CHECKF(worst < kWorst, "worst single frame %.2f ms > %.0f", worst, kWorst);
    CHECKF(settleFrames <= kSettleFrames, "cold open took %d frames > %d to settle", settleFrames, kSettleFrames);
    CHECKF(coldWork < kCold, "cold open work %.1f ms > %.0f", coldWork, kCold);
    CHECKF(g_maxVtx < kVtx, "vertices in a frame %d > %d", g_maxVtx, kVtx);
    // not a failure, a finding: the frames a player would see as a stall (the usual 16.7 ms frame is 60 fps)
    CHECKF(Col(cold, &Sample::total).max < 250 * g_scale, "refill worst frame %.2f ms > %.0f (MAP_PERF_SCALE)", Col(cold, &Sample::total).max, 250 * g_scale);

    if (g_fails) printf("Timing budget override: MAP_PERF_SCALE=<factor> (current %.2f).\n", g_scale);

    ImGui::DestroyContext();
    printf("\nmap_draw_perf: %d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
