// Frame-thread counters for opt-in playtests. Separate the cost of preparing an F8
// snapshot from the interval containing the game's own dump and screenshot.
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>
#include "evidence.h"

namespace session {
// The game's dump can block the frame long enough to miss a physical tap.
// ImGui also reports queued key events. Treat the two sources as a single
// press, even if the queued event arrives a few frames after the live key.
struct CaptureKey {
    bool held = false;
    uint64_t next = 0;
    bool Pressed(bool physical, bool queued, uint64_t now) {
        const bool down = physical || queued;
        const bool edge = down && !held;
        held = down;
        if (!edge || now < next) return false;
        next = now + 1000;
        return true;
    }
};
inline bool record = false, guided = false, ramped = false, undone = false;
inline double Now() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
// Render callbacks may run on a different thread. Charge each completed scope to
// the next sample, independently of the frame-thread update and draw totals.
struct DepthStage {
    std::atomic<int64_t> ns{};
    double TakeMs() { return ns.exchange(0, std::memory_order_relaxed) / 1e6; }
};
inline DepthStage depthPrepare, depthUpload, depthDraw;
struct DepthTimer {
    using Clock = std::chrono::steady_clock;
    DepthStage& stage;
    bool enabled = evidence::Enabled();
    Clock::time_point start = enabled ? Clock::now() : Clock::time_point{};
    ~DepthTimer() {
        if (enabled) stage.ns.fetch_add(std::chrono::duration_cast<std::chrono::nanoseconds>(
            Clock::now() - start).count(), std::memory_order_relaxed);
    }
};
struct DepthSample {
    double prepare = 0, upload = 0, draw = 0;
    static DepthSample Take() { return {depthPrepare.TakeMs(), depthUpload.TakeMs(), depthDraw.TakeMs()}; }
    void Write(evidence::Object& o, double n = 1) const {
        o.Add("depth_prepare_ms", prepare/n).Add("depth_upload_ms", upload/n).Add("depth_draw_ms", draw/n);
    }
};
struct Counters {
    // Layers (ground..tint) are inside `map`; `map`, `world`, `fp`, `mp` and `capture` are inside the draw half;
    // `controllers` and `startup` (vehicle discovery) are inside the update half.
    // `io` (save/design file work) can fall in either half.
    double ground = 0, design = 0, contours = 0, tint = 0, world = 0, io = 0, capture = 0, map = 0, fp = 0, mp = 0,
           controllers = 0, startup = 0;
    unsigned rebuilds = 0;
    DepthSample depth;
};
// Timers write to the current frame only. Its scene is known after the frame finishes.
inline Counters costs;
struct Timer {
    double& cost;
    inline static thread_local unsigned ioDepth = 0;
    bool io = false;
    double start = 0;
    explicit Timer(double& c) : cost(c), io(&c == &costs.io) {
        if (io && ioDepth++) return;  // Nested I/O belongs to the outer scope.
        if (evidence::Enabled()) start = Now();
    }
    ~Timer() { if (start) cost += Now() - start; if (io) --ioDepth; }
};
struct Window {
    std::vector<double> intervals;
    double elapsed = 0, update = 0, draw = 0, peak = 0;
    unsigned spikes = 0;
    Counters totals;
    DepthSample depthPeak;
    double spikeUpdate = 0, spikeDraw = 0, spikeIo = 0, spikeMod = 0;
    std::string scene;
    void Add(double frame, double u, double d, const Counters& c) {
        intervals.push_back(frame);
        elapsed += frame;
        update += u; draw += d;
        peak = std::max(peak, frame);
        totals.rebuilds += c.rebuilds;
        totals.world += c.world; totals.ground += c.ground; totals.design += c.design;
        totals.contours += c.contours; totals.tint += c.tint;
        totals.io += c.io; totals.capture += c.capture;
        totals.depth.prepare += c.depth.prepare;
        totals.depth.upload += c.depth.upload;
        totals.depth.draw += c.depth.draw;
        // A short stall can disappear in the mean and still be below the hitch threshold.
        depthPeak.prepare = std::max(depthPeak.prepare, c.depth.prepare);
        depthPeak.upload = std::max(depthPeak.upload, c.depth.upload);
        depthPeak.draw = std::max(depthPeak.draw, c.depth.draw);
        if (frame > 32) { ++spikes; spikeUpdate += u; spikeDraw += d; spikeIo += c.io; spikeMod += u + d; }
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
         .Add("frames", t.size()).Add("rebuilds", totals.rebuilds).Add("spikes_32ms", spikes)
         .Add("frame_max_ms", peak).Add("update_ms", update/n).Add("draw_ms", draw/n)
         .Add("world_ms", totals.world/n).Add("ground_ms", totals.ground/n).Add("design_ms", totals.design/n)
         .Add("contours_ms", totals.contours/n).Add("tint_ms", totals.tint/n)
         .Add("io_ms", totals.io/n).Add("capture_ms", totals.capture)
         .Add("spike_update_ms", spikeUpdate).Add("spike_draw_ms", spikeDraw)
         .Add("spike_io_ms", spikeIo).Add("spike_mod_ms", spikeMod);
        totals.depth.Write(o, n);
        o.Add("depth_prepare_max_ms", depthPeak.prepare).Add("depth_upload_max_ms", depthPeak.upload)
         .Add("depth_draw_max_ms", depthPeak.draw);
        if (elapsed > 0) o.Add("fps", 1000.0*n/elapsed);
        if (worst > 0 && t.size() >= 100) o.Add("low_1_fps", 1000.0*tail/worst);
        return o;
    }
};
inline Window window;

// Build a record only for a frame slower than kHitchMs. Event() queues it for the background writer,
// so the frame thread never touches the disk. At most kHitchCap records per session; later ones are counted.
inline constexpr double kHitchMs = 100;
inline constexpr unsigned kHitchCap = 600;
struct Hitches {
    unsigned logged = 0, suppressed = 0;
    // frameMs = interval since the previous frame ended. True when this frame is a spike to write with Record().
    bool Check(double frameMs) {
        if (!(frameMs > kHitchMs)) return false;
        if (logged >= kHitchCap) { ++suppressed; return false; }
        ++logged;
        return true;
    }
    evidence::Object Record(double frameMs, double update, double draw, const std::string& scene, const Counters& c) const {
        const double mod = update + draw;
        evidence::Object layers, hooks;
        layers.Add("ground_ms", c.ground).Add("design_ms", c.design).Add("contours_ms", c.contours).Add("tint_ms", c.tint);
        hooks.Add("update_ms", update).Add("draw_ms", draw).Add("map_ms", c.map).Add("world_ms", c.world)
             .Add("first_person_ms", c.fp).Add("multiplayer_ms", c.mp).Add("io_ms", c.io).Add("capture_ms", c.capture)
             .Add("controllers_ms", c.controllers).Add("startup_ms", c.startup);
        c.depth.Write(hooks);
        evidence::Object o;
        o.Add("scene", scene).Add("frame_ms", frameMs).Add("mod_ms", mod)
         .Add("game_ms", std::max(0.0, frameMs - mod)).Add("threshold_ms", kHitchMs)
         .Add("layers", layers).Add("hooks", hooks).Add("n", logged).Add("suppressed", suppressed);
        return o;
    }
};
inline Hitches hitches;

// Finish the old scene before attributing any part of the current frame. Snapshots and
// perf records summarize completed intervals only, including at a five-second boundary.
template<class Emit>
inline void FinishFrame(const char* scene, double frame, double update, double draw,
                        const std::string& site, const std::string& save, Emit emit) {
    auto sample = std::exchange(costs, Counters{});
    sample.depth = DepthSample::Take();
    if (frame <= 0) return;
    if (window.scene != scene) {
        if (window.intervals.size() >= 100) emit("perf", window.Summary(site, save));
        window = {};
        window.scene = scene;
    }
    if (hitches.Check(frame)) {
        emit("hitch", hitches.Record(frame, update, draw, window.scene, sample));
    } else if (frame > kHitchMs && hitches.suppressed == 1) {
        // No further hitch records are written, so the last one cannot report the overflow.
        emit("hitch_limit", evidence::Object{}.Add("limit", kHitchCap));
    }
    window.Add(frame, update, draw, sample);
    if (window.elapsed >= 5000 || window.intervals.size() >= 8192) {
        emit("perf", window.Summary(site, save));
        window = {};
    }
}
inline void Reset() { DepthSample::Take(); costs = {}; window = {}; hitches = {}; ramped = undone = false; }
}
