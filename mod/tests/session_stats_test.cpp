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
    window.Add(50, 1, 2, costs);
    assert(window.Summary("A", "1").Json().find("low_1_fps") == std::string::npos);
    for (int i = 1; i < 100; ++i) window.Add(10, 1, 2, {});
    assert(window.spikes == 1 && window.peak == 50 && window.spikeIo == 0.5 && window.spikeMod == 3);
    assert(window.Summary("A", "1").Json().find("\"spike_mod_ms\":3") != std::string::npos);
    assert(window.Summary("A", "1").Json().find("\"low_1_fps\":20") != std::string::npos);
    window.Add(30, 1, 2, {});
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

    // A hitch belongs to the scene drawn on that frame. Its costs must not leak into
    // the outgoing window, even if the new frame is the first one to rebuild a layer.
    std::vector<std::string> events;
    auto tick = [&](const char* scene, double ms) {
        FinishFrame(scene, ms, 1, 2, "A", "1", [&](const char* type, const evidence::Object& event) {
            events.push_back(std::string(type) + " " + event.Json());
        });
    };
    costs.world = 99;
    tick("world", 0);                           // startup has no measured interval
    assert(!costs.world && window.intervals.empty());
    for (int i = 0; i < 100; ++i) { costs.world = 0.5; tick("world", 10); }
    costs.design = 7; costs.io = 4; costs.rebuilds = 1; costs.capture = 2;
    tick("map", 150);
    assert(events.size() == 2);
    assert(events[0].starts_with("perf ") && events[0].find(R"("scene":"world")") != std::string::npos);
    assert(events[0].find(R"("world_ms":0.5)") != std::string::npos && events[0].find(R"("design_ms":0,)") != std::string::npos);
    assert(events[0].find(R"("rebuilds":0)") != std::string::npos && events[0].find(R"("io_ms":0,)") != std::string::npos);
    assert(events[1].starts_with("hitch ") && events[1].find(R"("scene":"map")") != std::string::npos);
    assert(events[1].find(R"("design_ms":7)") != std::string::npos && events[1].find(R"("io_ms":4)") != std::string::npos);
    assert(window.totals.design == 7 && window.totals.rebuilds == 1 && window.spikeIo == 4);
    for (int i = 0; i < 485; ++i) tick("map", 10);
    assert(events.size() == 3 && events.back().find(R"("scene":"map")") != std::string::npos);
    assert(events.back().find(R"("capture_ms":2)") != std::string::npos && events.back().find(R"("spike_io_ms":4)") != std::string::npos);
    assert(window.intervals.empty());
    tick("map", 151);
    assert(events.size() == 4 && events.back().find(R"("scene":"map")") != std::string::npos);
    assert(events.back().find(R"("io_ms":0,)") != std::string::npos && window.totals.design == 0);
    costs.world = 3;
    tick("world", 101);                         // a short window is discarded
    assert(events.size() == 5 && events.back().find(R"("scene":"world")") != std::string::npos);
    assert(window.totals.world == 3 && window.intervals.size() == 1);
    Reset();

    auto& h = hitches;
    assert(!h.Check(100.0) && h.logged == 0);     // exactly 100 ms is not a spike
    assert(h.Check(250.0) && h.logged == 1);
    assert(!h.Check(0) && !h.Check(-5) && !h.Check(99.9));
    // Record format: the reader in dev/evidence.py depends on these names.
    h.Check(250.0);
    costs.tint = 40; costs.map = 60; costs.ground = 7; costs.io = 2.5; costs.fp = 1; costs.mp = 0.5;
    costs.controllers = 1.5; costs.startup = 0.25;
    const std::string j = h.Record(250, 4, 66, "map/3", costs).Json();
    for (const char* f : {"\"scene\":\"map/3\"", "\"frame_ms\":250", "\"mod_ms\":70", "\"game_ms\":180",
                          "\"threshold_ms\":100", "\"layers\":{\"ground_ms\":7,\"design_ms\":0,\"contours_ms\":0,\"tint_ms\":40}",
                          "\"hooks\":{\"update_ms\":4,\"draw_ms\":66,\"map_ms\":60,\"world_ms\":0,\"first_person_ms\":1,"
                          "\"multiplayer_ms\":0.5,\"io_ms\":2.5,\"capture_ms\":0,\"controllers_ms\":1.5,\"startup_ms\":0.25}", "\"n\":2", "\"suppressed\":0"})
        if (j.find(f) == std::string::npos) { printf("missing %s in %s\n", f, j.c_str()); return 1; }
    // The mod can be slower than the interval it sits in (first frame after a load): game share clamps at 0.
    assert(h.Record(120, 150, 0, "", {}).Json().find("\"game_ms\":0") != std::string::npos);
    // Cap: at most kHitchCap records per session, the rest counted.
    Reset();
    events.clear();
    for (unsigned i = 0; i < kHitchCap; ++i) h.Check(150);
    assert(h.suppressed == 0);
    tick("world", 150);
    tick("world", 10);
    for (int i = 0; i < 4; ++i) tick("world", 150);
    assert(events.size() == 1 && events.front().starts_with("hitch_limit "));
    assert(h.logged == kHitchCap && h.suppressed == 5);
    assert(h.Record(150, 1, 1, "", {}).Json().find("\"suppressed\":5") != std::string::npos);
    Reset();
    assert(h.logged == 0 && h.suppressed == 0);
    puts("session_stats: ok");
}
