#define NOMINMAX
#include "../src/session_stats.h"
#include <cassert>
#include <cstdio>

int main() {
    using namespace session;
    Reset();
    window.scene = "map";
    costs.io = 0.5;
    window.Add(50, 1, 2);
    assert(window.Summary("A", "1").Json().find("low_1_fps") == std::string::npos);
    for (int i = 1; i < 100; ++i) window.Add(10, 1, 2);
    assert(window.spikes == 1 && window.peak == 50 && window.spikeMod == 3.5);
    assert(window.Summary("A", "1").Json().find("\"spike_mod_ms\":3.5") != std::string::npos);
    assert(window.Summary("A", "1").Json().find("\"low_1_fps\":20") != std::string::npos);
    window.Add(30, 1, 2);
    assert(window.Summary("A", "1").Json().find("\"low_1_fps\":25") != std::string::npos);
    costs.io = 10;
    ramped = undone = true;
    Reset();
    assert(window.intervals.empty() && !costs.io && !ramped && !undone);
    puts("session_stats: ok");
}
