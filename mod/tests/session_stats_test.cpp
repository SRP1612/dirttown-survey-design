#define NOMINMAX
#include "../src/session_stats.h"
#include <cassert>
#include <cstdio>

int main() {
    using namespace session;
    CaptureKey key;
    assert(key.Pressed(false, true, 0));       // released during the game dump
    assert(!key.Pressed(true, true, 20));
    assert(!key.Pressed(false, false, 40));
    assert(key.Pressed(true, false, 6000));    // polling fallback without ImGui
    assert(!key.Pressed(false, false, 6010));
    assert(!key.Pressed(false, true, 6500));   // delayed copy of the same tap
    assert(!key.Pressed(false, true, 9000));   // held, no repeat
    assert(!key.Pressed(false, false, 9100));
    assert(key.Pressed(true, true, 12000));
    Reset();
    window.scene = "map";
    costs.io = 0.5;
    window.Add(50, 1, 2);
    assert(window.Summary("A", "1").Json().find("low_1_fps") == std::string::npos);
    for (int i = 1; i < 100; ++i) window.Add(10, 1, 2);
    assert(window.spikes == 1 && window.peak == 50 && window.spikeIo == 0.5 && window.spikeMod == 3);
    assert(window.Summary("A", "1").Json().find("\"spike_mod_ms\":3") != std::string::npos);
    assert(window.Summary("A", "1").Json().find("\"low_1_fps\":20") != std::string::npos);
    window.Add(30, 1, 2);
    assert(window.Summary("A", "1").Json().find("\"low_1_fps\":25") != std::string::npos);
    costs.io = 10;
    ramped = undone = true;
    Reset();
    assert(window.intervals.empty() && !costs.io && !ramped && !undone);

    // Nested I/O scopes contribute only through the outer timer.
    {
        Timer outer{costs.io};
        outer.start = Now() - 10;
        { Timer inner{costs.io}; assert(inner.start == 0); }
        assert(costs.io == 0);
    }
    assert(costs.io >= 10);
    Reset();

    // Hitch threshold: strictly over 100 ms; the frame's share is the delta since the last frame.
    auto& h = hitches;
    costs.tint = 3; costs.map = 5;
    assert(!h.Check(100.0) && h.frame.tint == 3 && h.logged == 0);     // exactly 100 ms is not a spike
    h.Sync();
    costs.tint += 40; costs.map += 60; costs.ground += 7; costs.io += 2.5; costs.fp += 1; costs.mp += 0.5;
    assert(h.Check(250.0) && h.logged == 1);
    assert(h.frame.tint == 40 && h.frame.map == 60 && h.frame.ground == 7 && h.frame.io == 2.5);
    assert(!h.Check(0) && !h.Check(-5) && !h.Check(99.9));                 // no interval / normal frames
    assert(h.frame.tint == 0 && h.frame.map == 0);                         // nothing new since the spike
    // Record format: the reader in dev/evidence.py depends on these names.
    h.Check(250.0);
    h.frame = {}; h.frame.tint = 40; h.frame.map = 60; h.frame.ground = 7; h.frame.io = 2.5; h.frame.fp = 1; h.frame.mp = 0.5;
    const std::string j = h.Record(250, 4, 66, "map/3").Json();
    for (const char* f : {"\"scene\":\"map/3\"", "\"frame_ms\":250", "\"mod_ms\":70", "\"game_ms\":180",
                          "\"threshold_ms\":100", "\"layers\":{\"ground_ms\":7,\"design_ms\":0,\"contours_ms\":0,\"tint_ms\":40}",
                          "\"hooks\":{\"update_ms\":4,\"draw_ms\":66,\"map_ms\":60,\"world_ms\":0,\"first_person_ms\":1,"
                          "\"multiplayer_ms\":0.5,\"io_ms\":2.5,\"capture_ms\":0}", "\"n\":2", "\"suppressed\":0"})
        if (j.find(f) == std::string::npos) { printf("missing %s in %s\n", f, j.c_str()); return 1; }
    // The mod can be slower than the interval it sits in (first frame after a load): game share clamps at 0.
    assert(h.Record(120, 150, 0, "").Json().find("\"game_ms\":0") != std::string::npos);
    // A perf window that resets the counters must not produce negative shares after Sync.
    costs.map += 9; h.Check(10); costs = {}; h.Sync(); costs.map = 2;
    assert(!h.Check(10) && h.frame.map == 2);
    // Cap: at most kHitchCap records per session, the rest counted.
    Reset();
    for (unsigned i = 0; i < kHitchCap + 5; ++i) h.Check(150);
    assert(h.logged == kHitchCap && h.suppressed == 5);
    assert(h.Record(150, 1, 1, "").Json().find("\"suppressed\":5") != std::string::npos);
    Reset();
    assert(h.logged == 0 && h.suppressed == 0);
    puts("session_stats: ok");
}
