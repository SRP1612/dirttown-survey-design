// Optional local playtest journal. Producers copy values while the game owns them.
// Only the background callback touches the filesystem, never game or loader state.
#pragma once

#include <windows.h>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace evidence {

inline std::string Quote(std::string_view s) {
    static constexpr char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() + 2);
    out += '"';
    for (unsigned char c : s) {
        if (c < 32) {
            out += "\\u00";
            out += hex[c >> 4];
            out += hex[c & 15];
        } else {
            if (c == '"' || c == '\\') out += '\\';
            out += char(c);
        }
    }
    out += '"';
    return out;
}

struct Object {
    std::string fields;
    // Raw accepts only JSON already produced by the recorder, e.g. arrays of Object::Json().
    Object& Raw(std::string_view key, std::string_view json) {
        if (!fields.empty()) fields += ',';
        fields += Quote(key);
        fields += ':';
        fields += json;
        return *this;
    }
    Object& Add(std::string_view key, std::string_view s) { return Raw(key, Quote(s)); }
    Object& Add(std::string_view key, const char* s) {
        return s ? Add(key, std::string_view(s)) : Raw(key, "null");
    }
    Object& Add(std::string_view key, bool value) { return Raw(key, value ? "true" : "false"); }
    Object& Add(std::string_view key, const Object& o) { return Raw(key, o.Json()); }
    template<typename T> requires std::is_arithmetic_v<T>
    Object& Add(std::string_view key, T value) {
        if constexpr (std::is_floating_point_v<T>) if (!std::isfinite(value)) return Raw(key, "null");
        char buf[64];
        const auto r = std::to_chars(buf, buf + sizeof buf, value);
        return Raw(key, std::string_view(buf, size_t(r.ptr - buf)));
    }
    std::string Json() const { return "{" + fields + "}"; }
};

namespace detail {
namespace fs = std::filesystem;
inline std::atomic<bool> enabled{false};
inline std::atomic<unsigned long long> dropped{0};

inline ULONGLONG Now() {
    FILETIME ft;
    GetSystemTimePreciseAsFileTime(&ft);
    return (ULONGLONG(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

struct Session {
    fs::path dir;
    std::string id, metadata;
    size_t seq = 0, debugBytes = 0;
    bool debugFull = false;
    std::deque<std::string> recent;  // only touched by the writer
};
struct Entry {
    std::shared_ptr<Session> session;
    size_t seq;
    ULONGLONG time;
    std::string event, fields;
    bool capture;
};
struct State {
    std::mutex lock;
    std::condition_variable idle;
    std::shared_ptr<Session> active;
    std::deque<Entry> pending;
    size_t bytes = 0;
    bool writing = false;
};
inline State& Queue() { static State q; return q; }

inline Object Envelope(const Entry& e) {
    FILETIME ft{DWORD(e.time), DWORD(e.time >> 32)};
    SYSTEMTIME utc{}, local{};
    FileTimeToSystemTime(&ft, &utc);
    SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local);
    char stamp[48];
    std::snprintf(stamp, sizeof stamp, "%04d-%02d-%02dT%02d:%02d:%02d.%03d", local.wYear,
                  local.wMonth, local.wDay, local.wHour, local.wMinute, local.wSecond, local.wMilliseconds);
    Object row{e.session->metadata};
    row.Add("session", e.session->id).Add("seq", e.seq).Add("timestamp", stamp).Add("unix_ms", e.time / 10000 - 11644473600000ULL)
       .Add("event", e.event).Add("dropped", dropped.load());
    if (!e.fields.empty()) { row.fields += ','; row.fields += e.fields; }
    return row;
}

inline bool Snapshot(const Session& s, const std::string& id, Object row) {
    std::string recent = "[";
    for (auto& action : s.recent) {
        if (recent.size() > 1) recent += ',';
        recent += action;
    }
    row.Raw("recent_actions", recent + "]");
    // Publish only complete JSON. A reviewer can encounter a still-growing JSONL journal.
    const auto path = s.dir / (id + "_survey.json");
    auto temp = path;
    temp += ".tmp";
    std::ofstream out(temp, std::ios::binary);
    out << row.Json() << '\n';
    out.close();
    if (out && MoveFileW(temp.c_str(), path.c_str())) return true;
    DeleteFileW(temp.c_str());
    return false;
}

inline void Write(const std::deque<Entry>& batch) {
    std::ofstream out;
    Session* current = nullptr;
    for (const auto& e : batch) {
        auto& s = *e.session;
        if (current != &s) {
            current = &s;
            std::error_code ec;
            fs::create_directories(s.dir, ec);
            out = std::ofstream(s.dir / (s.id + ".jsonl"), std::ios::binary | std::ios::app);
        }
        Object row = Envelope(e);
        if (e.capture) {
            const auto id = s.id + "_" + std::to_string(e.seq);
            row.Add("capture_id", id);
            if (!Snapshot(s, id, row)) { ++dropped; row.Add("snapshot_missing", true); }
        }
        std::string json = row.Json();
        out << json << '\n';
        out.flush();
        if (!out) ++dropped;
        // Don't recursively copy previous captures or large geometry into the next snapshot.
        if (!e.capture && e.event != "perf" && e.event != "debug_loader" && json.size() <= 16384) {
            if (s.recent.size() == 16) s.recent.pop_front();
            s.recent.push_back(std::move(json));
        }
    }
}

inline void CALLBACK Drain(PTP_CALLBACK_INSTANCE instance, void* module) {
    // Keep the DLL mapped through the return instruction, including across a hot reload.
    FreeLibraryWhenCallbackReturns(instance, static_cast<HMODULE>(module));
    auto& q = Queue();
    for (;;) {
        std::deque<Entry> batch;
        {
            std::lock_guard guard(q.lock);
            if (q.pending.empty()) {
                q.writing = false;
                q.idle.notify_all();
                return;
            }
            batch.swap(q.pending);
            q.bytes = 0;
        }
        try { Write(batch); }
        catch (...) { dropped += batch.size(); }
    }
}

inline bool Record(std::string_view name, const Object& fields, bool capture, size_t budget = 0) {
    if (!enabled.load()) return false;
    auto& q = Queue();
    std::lock_guard guard(q.lock);
    if (!q.active) return false;
    auto& s = *q.active;
    // Charge debug-only records for their payload and a conservative upper bound
    // on the generated timestamp, sequence, session and other envelope fields.
    const size_t charge = name.size() + fields.fields.size() + s.metadata.size() + 512;
    if (budget && (s.debugFull || s.debugBytes + charge > budget)) {
        if (!s.debugFull) {
            s.debugFull = true;
            // Queue the limit notice through the normal journal below.
            name = "debug_limit";
        } else return false;
    }
    const auto seq = ++s.seq;
    // Bound both the per-record cost and the backlog when a disk stalls.
    const bool limit = budget && s.debugFull;
    const size_t bytes = name.size() + (limit ? 0 : fields.fields.size());
    if (q.pending.size() >= 512 || q.bytes + bytes > 4 * 1024 * 1024) { ++dropped; return false; }
    q.pending.push_back({q.active, seq, Now(), std::string(name), limit ? std::string{} : fields.fields, capture});
    if (budget && !limit) s.debugBytes += charge;
    q.bytes += bytes;
    if (q.writing) return !limit;
    HMODULE self = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&Drain), &self)
        && TrySubmitThreadpoolCallback(Drain, self, nullptr)) {
        q.writing = true;
    } else {
        if (self) FreeLibrary(self);
        ++dropped;
        q.pending.pop_back();
        q.bytes = 0;
        return false;
    }
    return !limit;
}
}  // namespace detail

inline bool Enabled() { return detail::enabled.load(); }
inline unsigned long long Dropped() { return detail::dropped.load(); }

// Called when settings change. Disabling does not wait for outstanding writes.
inline void Configure(bool enable, const std::wstring& dir, const std::string& modVersion,
                      const std::string& gameVersion, const std::string& gameBuild, const std::string& commit) {
    if (!enable && !Enabled()) return;
    auto& q = detail::Queue();
    std::lock_guard guard(q.lock);
    if (!enable || dir.empty()) {
        detail::enabled = false;
        q.active.reset();
        return;
    }
    Object meta;
    meta.Add("schema", 1).Add("mod_version", modVersion).Add("game_version", gameVersion)
        .Add("game_build", gameBuild).Add("commit", commit);
    if (q.active && q.active->dir == dir && q.active->metadata == meta.fields) return;
    auto s = std::make_shared<detail::Session>();
    s->dir = dir;
    s->id = std::to_string(detail::Now()) + "_" + std::to_string(GetCurrentProcessId());
    s->metadata = std::move(meta.fields);
    q.active = std::move(s);
    detail::enabled = true;
}

inline void Event(std::string_view name, const Object& fields = {}) { detail::Record(name, fields, false); }
inline bool Debug(std::string_view name, const Object& fields, size_t budget) {
    return budget && detail::Record(name, fields, false, budget);
}
inline void Capture(const Object& fields) { detail::Record("capture", fields, true); }

// For standalone tools/tests only. Never block a frame or wait under the loader lock in DllMain.
inline bool Flush(unsigned timeoutMs = 5000) {
    auto& q = detail::Queue();
    std::unique_lock lock(q.lock);
    return q.idle.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] { return !q.writing; });
}
}  // namespace evidence
