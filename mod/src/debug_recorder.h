// Debug mode only. Frame-thread samples own their values, never game pointers.
// Persist a sparse overview plus full-rate context around markers via the journal.
#pragma once
#include "evidence.h"

namespace recorder {
using evidence::Object;
struct Recorder {
    struct Sample { uint64_t tick; std::string json; };
    std::deque<Sample> history;
    size_t budget = 0;
    unsigned interval = 200;
    uint64_t next = 0, overview = 0, through = 0, nextLoader = 0;
    bool offPlane = false;
    std::string state;
    // Only explicit bookmarks can arm a dump. Never carry a request into
    // another save, site or recording session.
    struct BookmarkDump {
        HWND window = nullptr;          // waiting for the shortcut modifiers to lift
        uint64_t releaseBy = 0;
        uint64_t sent = 0;              // waiting for the game's own log entry
    } dump;

    bool Enabled() const { return budget != 0; }
    void ResetContext() {
        history.clear();
        next = overview = through = nextLoader = 0;
        dump = {};
        offPlane = false;
        state.clear();
    }
    bool Write(const char* event, const Object& data) const {
        return evidence::Debug(event, data, budget);
    }
    void State(const Object& data) {
        if (data.fields == state) return;
        state = data.fields;
        Write("debug_state", data);
    }
    bool Due(uint64_t now) const { return Enabled() && now >= next; }
    void Trim(uint64_t now) {
        while (!history.empty() && now - history.front().tick > 30000) history.pop_front();
    }
    void Record(uint64_t now, Object data) {
        if (!Due(now)) return;
        next = now + interval;
        Trim(now);
        data.Add("sample_ms", evidence::detail::Now() / 10000 - 11644473600000ULL);
        history.push_back({now, data.Json()});
        if (now >= overview || now <= through) {
            Write("debug_sample", data);
            overview = now + 1000;
        }
    }
    bool Mark(uint64_t now, const char* event, const char* reason, std::string_view request = {}) {
        if (!Enabled()) return false;
        Trim(now);
        std::string samples = "[";
        for (const auto& sample : history) {
            if (samples.size() > 1) samples += ',';
            samples += sample.json;
        }
        through = now + 5000;
        Object data;
        data.Add("reason", reason);
        if (!request.empty()) data.Add("request_id",request);
        return Write(event, data.Raw("history", samples + "]"));
    }
    void Deviation(uint64_t now, bool outside) {
        if (outside && !offPlane) Mark(now, "debug_alert", "off plane");
        offPlane = outside;
    }
};
inline Recorder debug;
} // namespace recorder
