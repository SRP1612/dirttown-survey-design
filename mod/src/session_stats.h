// Frame-thread counters for opt-in playtests. Separate the cost of preparing an F8
// snapshot from the interval containing the game's own dump and screenshot.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>
#include "evidence.h"

namespace session {
inline bool record = false, guided = false, ramped = false, undone = false;
inline double Now() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
struct Counters {
    double ground = 0, design = 0, contours = 0, tint = 0, world = 0, io = 0, capture = 0;
};
inline Counters costs;
struct Timer {
    double& cost;
    double start = evidence::Enabled() ? Now() : 0;
    ~Timer() { if (start) cost += Now() - start; }
};
struct Window {
    std::vector<double> intervals;
    double elapsed = 0, update = 0, draw = 0, peak = 0;
    unsigned spikes = 0, rebuilds = 0;
    double spikeUpdate = 0, spikeDraw = 0, spikeIo = 0, spikeMod = 0, lastIo = 0;
    std::string scene;
    void Add(double frame, double u, double d) {
        intervals.push_back(frame);
        elapsed += frame;
        update += u; draw += d;
        peak = std::max(peak, frame);
        const double frameIo = std::max(0.0, costs.io - lastIo);
        lastIo = costs.io;
        if (frame > 32) { ++spikes; spikeUpdate += u; spikeDraw += d; spikeIo += frameIo; spikeMod += u + d + frameIo; }
    }
    evidence::Object Summary(const std::string& site, const std::string& save) const {
        auto t = intervals;
        const size_t tail = (t.size() + 99) / 100;
        std::partial_sort(t.begin(), t.begin() + tail, t.end(), std::greater<double>());
        double worst = 0;
        for (size_t i = 0; i < tail; ++i) worst += t[i];
        const double n = double(std::max<size_t>(1, t.size()));
        evidence::Object o;
        o.Add("scene", scene).Add("site", site).Add("save", save).Add("recording", record)
         .Add("frames", t.size()).Add("rebuilds", rebuilds).Add("spikes_32ms", spikes)
         .Add("frame_max_ms", peak).Add("update_ms", update/n).Add("draw_ms", draw/n)
         .Add("world_ms", costs.world/n).Add("ground_ms", costs.ground/n).Add("design_ms", costs.design/n)
         .Add("contours_ms", costs.contours/n).Add("tint_ms", costs.tint/n)
         .Add("io_ms", costs.io/n).Add("capture_ms", costs.capture)
         .Add("spike_update_ms", spikeUpdate).Add("spike_draw_ms", spikeDraw)
         .Add("spike_io_ms", spikeIo).Add("spike_mod_ms", spikeMod);
        if (elapsed > 0) o.Add("fps", 1000.0*n/elapsed);
        if (worst > 0 && t.size() >= 100) o.Add("low_1_fps", 1000.0*tail/worst);
        return o;
    }
};
inline Window window;
inline void Reset() { costs = {}; window = {}; ramped = undone = false; }
}
