// Time the AddLiveArea loop used by the live design after a stick edit. Compile with /O2.
#include "../src/stakeout.h"
#include <chrono>
#include <cstdio>
#include <random>
int main() {
    std::array<std::array<stake::Stick, 256>, 8> areas{};
    std::mt19937 rng(29);
    std::uniform_real_distribution<float> jitter(-2, 2);
    for (int c = 0; c < 8; ++c)
        for (int i = 0; i < 256; ++i)
            areas[c][i] = {float(c*200 + i%16*8) + jitter(rng), float(i/16*8) + jitter(rng), 1, 1, 0, unsigned(i+1)};
    const auto original = areas;
    for (bool move : {false, true}) for (int count : {1, 4, 8}) {
        areas = original;
        stake::Design previous;
        std::vector<double> samples;
        size_t triangles = 0;
        for (int run = -5; run < 100; ++run) {
            if (move) areas[0][0].x += .02f;
            else areas[0][0].mark += .02f;
            auto start = std::chrono::steady_clock::now();
            stake::Design design;
            design.file = "the game (live)";
            for (int c = 0; c < count; ++c)
                stake::AddLiveArea(design, previous, c, true, areas[c].data(), areas[c].size());
            previous = std::move(design);
            auto elapsed = std::chrono::steady_clock::now() - start;
            triangles = 0;
            for (const auto& f : previous.f) triangles += f.tri.size();
            if (run >= 0) samples.push_back(std::chrono::duration<double, std::milli>(elapsed).count());
        }
        std::sort(samples.begin(), samples.end());
        printf("%s, pads=%d: median %.3f p95 %.3f max %.3f ms, %zu triangles\n", move ? "move" : "height", count, (samples[49]+samples[50])/2, samples[94], samples.back(), triangles);
    }
}
