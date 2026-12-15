// overlay_row_bench.cpp - W6.8 benchmark (not a test, not in run_tests.bat): the design-overlay fill (mapview::UpdateDesign,
// the "design" layer timer) on a cold open, on the sparse perf scene (map_draw_perf_test.cpp's) and a dense east-west road
// scene, side slopes on and off. Built and run by overlay_row_bench.bat; N runs per case (3 warm-ups first), reporting
//   frames   frames until every cache has settled (median of the runs)
//   total    design-layer ms over the whole cold open (median, [min..max] of the runs)
//   frame    per-frame design-layer ms over every run's filling frames: median / p95 / max
//   cells    cells of the finished design grid; ns/cell = median total / cells (the fill, the grid, the surface build: all of it)
// and, once, the raw cost of one std::chrono::steady_clock::now() (the fill polls it after every sample).
// Set OVERLAY_BENCH_RUNS=<n> (default 15).
#define main perf_test_main
#include "map_draw_perf_test.cpp"
#undef main

static void Dense(Rig& r) {
    Scene& s = r.sc;
    s.d = stake::Design(); s.al.clear(); s.banks.clear(); s.nextId = 1; s.sticks = 0;
    // a 600 m east-west road of 200 legs, wobbling +-8 m, and three overlapping pads over the same z band
    s.Road(0, s.Pts(201, [](double, double, size_t i) { return -300.0 + 3.0 * double(i); },
                    [](double, double, size_t i) { return 8 * std::sin((-300.0 + 3.0 * double(i)) * 0.04); }, 0, 0, 0.6));
    s.Pad(2, {{-120, -12}, {-20, -12}, {-20, 12}, {-120, 12}}, 0.5);
    s.Pad(7, {{-70, -10}, {40, -10}, {40, 14}, {-70, 14}}, 0.3);
    s.Pad(6, {{0, -14}, {110, -14}, {110, 10}, {0, 10}}, 0.1);
    for (size_t i = 0; i < s.d.f.size(); i++) {
        const auto& ft = s.d.f[i];
        if (ft.pad || ft.pts.size() < 3) continue;
        s.al.push_back(align::Build(ft, i, [](const stake::P&) { return 15.0; }, 5.0));
    }
    for (auto& a : s.al) s.banks.push_back(bank::Make(a, 4.0, 20, 0.67));
    s.pj = proj::Build(s.d, s.banks, 1.0);
}

int main() {
    int runs = 15;
    if (const char* s = std::getenv("OVERLAY_BENCH_RUNS")) { const int v = std::atoi(s); if (v > 0) runs = v; }
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; io.DisplaySize = ImVec2(1920, 1080); io.DeltaTime = 1.0f / 60;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures | ImGuiBackendFlags_RendererHasVtxOffset;
    { Rig warm; for (int i = 0; i < 3; i++) warm.Frame(); }
    {
        const double t0 = NowMs(); volatile long sink = 0;
        for (int i = 0; i < 2000000; i++) sink = sink + std::chrono::steady_clock::now().time_since_epoch().count();
        printf("steady_clock::now(): %.1f ns a call\n", (NowMs() - t0) * 1e6 / 2000000);
    }
    printf("%-8s %-10s %6s | %6s | %-26s | %-26s | %s\n", "scene", "slopes", "prims", "frames", "total ms med [min..max]", "frame ms med / p95 / max", "cells, ns/cell");
    for (int dense = 0; dense < 2; dense++)
        for (int slopes = 0; slopes < 2; slopes++) {
            std::vector<double> total, frames, perFrame; size_t prims = 0, cells = 0;
            for (int run = -3; run < runs; run++) {
                Rig r;
                if (dense) Dense(r);
                r.in.cutSlope = r.in.fillSlope = slopes ? 2 : 0; r.in.slopeReach = slopes ? 15 : 0;
                AllOn(r);
                std::vector<Sample> s; const int n = r.Settle(&s);
                if (run < 0) continue;
                cells = r.st.design.Size(); prims = 0; for (auto& f : r.st.surf.Features()) prims += f.pts.size();
                double t = 0; for (auto& x : s) { t += x.design; if (x.design >= 0.1) perFrame.push_back(x.design); }
                total.push_back(t); frames.push_back(n);
            }
            const Stat t = Of(total), f = Of(perFrame), fr = Of(frames);
            printf("%-8s %-10s %6zu | %6.0f | %8.1f [%6.1f..%6.1f]   | %6.2f / %6.2f / %6.2f   | %zu, %.0f\n", dense ? "dense" : "sparse", slopes ? "2:1 r15" : "off", prims, fr.med,
                   t.med, *std::min_element(total.begin(), total.end()), t.max, f.med, f.p95, f.max, cells, t.med * 1e6 / double(cells));
        }
    ImGui::DestroyContext();
    return 0;
}
