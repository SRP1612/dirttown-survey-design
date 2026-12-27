// save_io.h - a single-writer job queue for the mod's save-related disk I/O (Wave 6, items 6.2a/6.2c/6.2d).
// Pure standard C++ (no Win32, no game, no ImGui) so it is unit-tested without the game (save_io_test.cpp).
//
// The game thread builds a job (the file's whole new content, already serialised; or a delete; or a copy; or an opaque
// task over copied data) and Push()es it; ONE worker thread runs Work(), which pops jobs in order and executes them
// through an Exec the caller supplies (the mod's Exec writes `<path>.tmp` and renames it over `<path>`).
//   * Coalescing: a job for a path that already waits in the queue REPLACES it (last write wins) and moves to the back,
//     so the files land in the order of their latest request and only the newest content is ever written.
//   * Ordering: jobs for different paths run in push order; jobs for one path never overlap (one worker).
//   * Flush(): waits until nothing is queued and nothing is running (the game thread calls it on a game save, a site
//     change and a load, so no later read sees an older file).
//   * Errors: a job that fails (after `tries` attempts) is recorded; the game thread TakeFailures() and tells the player.
// The worker never touches game memory: a job carries copies only.
#pragma once
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace saveio {

enum class Kind { Write, Delete, Copy, Task };

struct Job {
    Kind kind = Kind::Write;
    std::string path;                                   // the file written / deleted / copied TO; the coalescing key
    std::string data;                                   // Write: the new content
    std::string from;                                   // Copy: the source
    std::function<bool(std::string* err)> run;          // Task: opaque work over data it owns (a copy of a grid, ...)
    bool carryCrLf = false;                             // Write: store "\n" as "\r\n" (the text files the mod used to write in text mode)
    std::function<bool()> current;                     // copied context only, never read game memory on a worker
    bool createOnly = false;                            // Write: refuse a destination that already exists at rename time
};

struct Failure { std::string path, error; };
struct Stats { size_t pushed = 0, coalesced = 0, written = 0, failed = 0, dropped = 0; };

// what the queue will leave at a path once everything queued has run: nothing queued, a file, or no file
enum class Last { None, Exists, Gone };

using Exec = std::function<bool(const Job&, std::string* err)>;

class Queue {
public:
    // Queue a job. Returns true when no worker is active: the caller must start one (Work) or, if it cannot, run Work itself.
    bool Push(Job j) {
        std::lock_guard<std::mutex> lk(m_);
        stats_.pushed++;
        // A copy or task can observe any earlier write. Never coalesce across it.
        if (j.kind == Kind::Write || j.kind == Kind::Delete) {
            for (auto it = q_.end(); it != q_.begin();) {
                --it;
                if (it->kind == Kind::Copy || it->kind == Kind::Task) break;
                if (it->path == j.path) {
                    q_.erase(it);
                    stats_.coalesced++;
                    break;
                }
            }
        }
        q_.push_back(std::move(j));
        const bool start = !active_;
        active_ = true;
        return start;
    }
    // Worker: take the oldest job (it becomes the running job). False, and the worker is no longer active, when empty:
    // the check and the flag change are one step under the lock, so a Push never misses a worker that is about to exit.
    bool Next(Job* out) {
        std::unique_lock<std::mutex> lk(m_);
        if (q_.empty()) { active_ = false; running_ = false; idle_.notify_all(); return false; }
        *out = std::move(q_.front()); q_.pop_front();
        inflight_ = out->path; deleting_ = out->kind == Kind::Delete; running_ = true;
        return true;
    }
    // Worker: the job it took is done (ok) or has failed for good (err).
    void Finish(const Job& j, bool ok, const std::string& err) {
        std::lock_guard<std::mutex> lk(m_);
        running_ = false; inflight_.clear();
        if (ok) stats_.written++;
        else {
            stats_.failed++;
            if (failures_.size() >= kMaxFailures) { failures_.erase(failures_.begin()); stats_.dropped++; }
            failures_.push_back({j.path, err});
        }
        idle_.notify_all();
    }
    // Wait until nothing is queued and nothing runs. False on timeout (the game must not hang on a stuck disk).
    bool Flush(unsigned timeoutMs) {
        std::unique_lock<std::mutex> lk(m_);
        return idle_.wait_for(lk, std::chrono::milliseconds(timeoutMs), [this] { return q_.empty() && !running_; });
    }
    bool Busy() const { std::lock_guard<std::mutex> lk(m_); return !q_.empty() || running_; }
    size_t Size() const { std::lock_guard<std::mutex> lk(m_); return q_.size() + (running_ ? 1 : 0); }
    // What a reader of `path` should assume about it once the queue has run (the newest queued job decides).
    // A queued Copy counts as Exists even though the executor writes nothing when its source is missing (W6-10):
    // do not ask about a Copy destination (e.g. a .bak) and rely on it.
    Last Pending(const std::string& path) const {
        std::lock_guard<std::mutex> lk(m_);
        for (auto it = q_.rbegin(); it != q_.rend(); ++it)
            if (it->path == path) return it->kind == Kind::Delete ? Last::Gone : Last::Exists;
        if (running_ && inflight_ == path) return deleting_ ? Last::Gone : Last::Exists;
        return Last::None;
    }
    // The failures since the last call (the game thread tells the player once).
    std::vector<Failure> TakeFailures() {
        std::lock_guard<std::mutex> lk(m_);
        std::vector<Failure> r; r.swap(failures_);
        return r;
    }
    Stats GetStats() const { std::lock_guard<std::mutex> lk(m_); return stats_; }
private:
    static constexpr size_t kMaxFailures = 16;
    mutable std::mutex m_;
    std::condition_variable idle_;
    std::deque<Job> q_;
    std::string inflight_;
    bool deleting_ = false;
    bool active_ = false, running_ = false;
    std::vector<Failure> failures_;
    Stats stats_;
};

// The worker body: runs until the queue is empty (then the thread ends; the next Push says "start one"). Each job gets
// `tries` attempts (a virus scanner or OneDrive can hold a file for a moment), `retryMs` apart.
inline void Work(Queue& q, const Exec& exec, int tries = 3, unsigned retryMs = 40) {
    Job j;
    while (q.Next(&j)) {
        std::string err; bool ok = false;
        for (int t = 0; t < tries && !ok; t++) {
            if (t) std::this_thread::sleep_for(std::chrono::milliseconds(retryMs));
            err.clear();
            try { ok = exec(j, &err); } catch (...) { ok = false; err = "exception while writing"; }
        }
        q.Finish(j, ok, err);
    }
}

}  // namespace saveio
