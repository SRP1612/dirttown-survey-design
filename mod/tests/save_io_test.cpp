// save_io_test.cpp - the single-writer queue behind `async save io` (save_io.h): ordering, coalescing, flush, error
// reporting, retries, and no loss when the worker is gone at shutdown. No game, no files: a fake Exec records the work.
#include "../src/save_io.h"
#include <atomic>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("   FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)
using namespace saveio;

static Job W(const char* p, const char* d) { Job j; j.kind = Kind::Write; j.path = p; j.data = d; return j; }
static Job D(const char* p) { Job j; j.kind = Kind::Delete; j.path = p; return j; }

// a fake disk: path -> content, plus the order the jobs ran in
struct Disk {
    std::mutex m;
    std::map<std::string, std::string> files;
    std::vector<std::string> log;               // "w path=data", "d path", "c from>to", "t path"
    int failFirst = 0;                          // the next N exec calls fail
    std::string failPath;                       // exec always fails for this path
    int calls = 0;
    Exec Make() {
        return [this](const Job& j, std::string* err) {
            std::lock_guard<std::mutex> lk(m);
            calls++;
            if (failFirst > 0) { failFirst--; *err = "disk busy"; return false; }
            if (!failPath.empty() && j.path == failPath) { *err = "access denied"; return false; }
            if (j.kind == Kind::Write) { files[j.path] = j.data; log.push_back("w " + j.path + "=" + j.data); }
            else if (j.kind == Kind::Delete) { files.erase(j.path); log.push_back("d " + j.path); }
            else if (j.kind == Kind::Copy) { files[j.path] = files[j.from]; log.push_back("c " + j.from + ">" + j.path); }
            else { if (!j.run || !j.run(err)) return false; log.push_back("t " + j.path); }
            return true;
        };
    }
};

int main() {
    {   // ordering: different paths run in push order; the first Push says "start a worker", later ones do not
        Queue q; Disk d;
        CHECK(q.Push(W("a", "1")));
        CHECK(!q.Push(W("b", "2")));
        CHECK(!q.Push(W("c", "3")));
        CHECK(q.Size() == 3);
        Work(q, d.Make());
        CHECK(d.log.size() == 3 && d.log[0] == "w a=1" && d.log[1] == "w b=2" && d.log[2] == "w c=3");
        CHECK(!q.Busy() && q.Size() == 0);
        CHECK(q.Push(W("a", "4")));                 // the worker ended: the next Push asks for a new one
    }
    {   // coalescing: last write wins, only the newest content is written, and it keeps the order of the LAST request
        Queue q; Disk d;
        q.Push(W("a", "old")); q.Push(W("b", "x")); q.Push(W("a", "new"));
        CHECK(q.Size() == 2);
        Work(q, d.Make());
        CHECK(d.log.size() == 2 && d.log[0] == "w b=x" && d.log[1] == "w a=new");
        CHECK(d.files["a"] == "new");
        const Stats s = q.GetStats();
        CHECK(s.pushed == 3 && s.coalesced == 1 && s.written == 2 && s.failed == 0);
        for (int i = 0; i < 100; i++) q.Push(W("hot", std::to_string(i).c_str()));   // a burst of edits: one write
        CHECK(q.Size() == 1);
        d.log.clear(); Work(q, d.Make());
        CHECK(d.log.size() == 1 && d.files["hot"] == "99");
    }
    {   // a delete replaces a queued write (and the reverse): the newest request decides
        Queue q; Disk d; d.files["a"] = "disk";
        q.Push(W("a", "1")); q.Push(D("a"));
        CHECK(q.Pending("a") == Last::Gone && q.Pending("zzz") == Last::None);
        q.Push(W("b", "1")); CHECK(q.Pending("b") == Last::Exists);
        q.Push(D("b")); q.Push(W("b", "2")); CHECK(q.Pending("b") == Last::Exists);
        Work(q, d.Make());
        CHECK(d.files.count("a") == 0 && d.files["b"] == "2");
        CHECK(q.Pending("a") == Last::None);
    }
    {   // a copy and a task keep their place and report through the same path
        Queue q; Disk d; d.files["g.dteg"] = "grid";
        Job c; c.kind = Kind::Copy; c.from = "g.dteg"; c.path = "g.dteg.bak";
        bool ran = false;
        Job t; t.kind = Kind::Task; t.path = "g.dteg"; t.run = [&ran](std::string*) { ran = true; return true; };
        q.Push(c); q.Push(t);
        Work(q, d.Make());
        CHECK(d.files["g.dteg.bak"] == "grid" && ran);
        CHECK(d.log.size() == 2 && d.log[0] == "c g.dteg>g.dteg.bak" && d.log[1] == "t g.dteg");
        Job bad; bad.kind = Kind::Task; bad.path = "x"; bad.run = [](std::string* e) { *e = "disk full"; return false; };
        q.Push(bad); Work(q, d.Make(), 1);
        auto f = q.TakeFailures();
        CHECK(f.size() == 1 && f[0].path == "x" && f[0].error == "disk full");
    }
    {   // errors: retried, then reported once; a failing path does not stop the others
        Queue q; Disk d; d.failFirst = 2;
        q.Push(W("a", "1"));
        Work(q, d.Make(), 3, 1);                     // fails twice, third try lands
        CHECK(d.files["a"] == "1" && q.TakeFailures().empty() && d.calls == 3);
        Queue q2; Disk d2; d2.failPath = "bad";
        q2.Push(W("bad", "1")); q2.Push(W("good", "2"));
        Work(q2, d2.Make(), 2, 1);
        CHECK(d2.files.count("bad") == 0 && d2.files["good"] == "2");
        auto f = q2.TakeFailures();
        CHECK(f.size() == 1 && f[0].path == "bad" && f[0].error == "access denied");
        CHECK(q2.TakeFailures().empty());            // reported once
        CHECK(q2.GetStats().failed == 1 && q2.GetStats().written == 1);
        Queue q3; Disk d3;
        Exec thrower = [](const Job&, std::string*) -> bool { throw 1; };
        q3.Push(W("a", "1")); Work(q3, thrower, 1, 1);
        auto f3 = q3.TakeFailures();
        CHECK(f3.size() == 1 && f3[0].error == "exception while writing");
        Queue q4;                                    // more failures than the cap: the oldest drop, the count says so
        Disk d4; d4.failPath = "p";
        for (int i = 0; i < 40; i++) { q4.Push(W("p", "x")); Work(q4, d4.Make(), 1, 1); }
        CHECK(q4.TakeFailures().size() == 16 && q4.GetStats().dropped == 24);
    }
    {   // flush: returns once the worker has run everything; times out when the disk is stuck
        Queue q; Disk d; std::atomic<bool> release{false};
        Exec slow = [&](const Job& j, std::string* e) { while (!release.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1)); return d.Make()(j, e); };
        q.Push(W("a", "1")); q.Push(W("b", "2"));
        std::thread w([&] { Work(q, slow); });
        CHECK(!q.Flush(30));                         // stuck: the game must not hang
        CHECK(q.Busy());
        release = true;
        CHECK(q.Flush(5000));
        CHECK(d.files["a"] == "1" && d.files["b"] == "2" && !q.Busy());
        w.join();
        CHECK(q.Flush(1));                           // empty: at once
    }
    {   // a Push while the worker runs is picked up by it (no second worker), and ends only after the last job
        Queue q; Disk d; std::atomic<int> stage{0};
        Exec gate = [&](const Job& j, std::string* e) { if (j.path == "a") { stage = 1; while (stage.load() != 2) std::this_thread::sleep_for(std::chrono::milliseconds(1)); } return d.Make()(j, e); };
        CHECK(q.Push(W("a", "1")));
        std::thread w([&] { Work(q, gate); });
        while (stage.load() != 1) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(!q.Push(W("b", "2")));                 // the worker is mid-job: no new worker wanted
        CHECK(q.Pending("a") == Last::Exists);       // the running job counts
        stage = 2; w.join();
        CHECK(d.files["a"] == "1" && d.files["b"] == "2");
        CHECK(q.Push(W("c", "3")));                  // it ended: a new one is wanted
    }
    {   // same path twice while it runs: the running write finishes, then the newest runs (never overlapping, never lost)
        Queue q; Disk d; std::atomic<int> stage{0};
        Exec gate = [&](const Job& j, std::string* e) { if (j.data == "1") { stage = 1; while (stage.load() != 2) std::this_thread::sleep_for(std::chrono::milliseconds(1)); } return d.Make()(j, e); };
        q.Push(W("a", "1"));
        std::thread w([&] { Work(q, gate); });
        while (stage.load() != 1) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        q.Push(W("a", "2")); q.Push(W("a", "3"));
        stage = 2; w.join();
        CHECK(d.log.size() == 2 && d.log[0] == "w a=1" && d.log[1] == "w a=3" && d.files["a"] == "3");
    }
    {   // shutdown with the worker dead: the job it was running and everything queued still land
        Queue q; Disk d;
        q.Push(W("a", "1")); q.Push(W("b", "2")); q.Push(W("c", "3"));
        Job taken; CHECK(q.Next(&taken) && taken.path == "a");   // the worker took "a" and was killed before Finish
        CHECK(q.Busy() && q.Size() == 3);
        CHECK(q.DrainNow(d.Make()) == 3);
        CHECK(d.files["a"] == "1" && d.files["b"] == "2" && d.files["c"] == "3");
        CHECK(!q.Busy() && q.Pending("a") == Last::None);
        CHECK(q.Push(W("d", "4")));                  // and a worker could start again
        Queue empty; CHECK(empty.DrainNow(d.Make()) == 0);
        Queue q2; Disk d2; d2.failPath = "b";        // a failure at shutdown is kept, the rest still lands
        q2.Push(W("b", "1")); q2.Push(W("c", "2"));
        CHECK(q2.DrainNow(d2.Make(), 2) == 2 && d2.files["c"] == "2" && q2.TakeFailures().size() == 1);
    }
    {   // many writers, one worker: every path ends with its newest content (no loss under contention)
        Queue q; Disk d; std::mutex wm; std::vector<std::thread> workers;
        std::vector<std::thread> ts;
        for (int t = 0; t < 4; t++) ts.emplace_back([&, t] {
            for (int i = 0; i < 200; i++) {
                const bool start = q.Push(W(("f" + std::to_string(t)).c_str(), std::to_string(i).c_str()));
                if (start) { std::lock_guard<std::mutex> lk(wm); workers.emplace_back([&] { Work(q, d.Make()); }); }
            }
        });
        for (auto& t : ts) t.join();
        CHECK(q.Flush(5000));
        for (auto& w : workers) w.join();
        for (int t = 0; t < 4; t++) CHECK(d.files["f" + std::to_string(t)] == "199");
        CHECK(q.GetStats().pushed == 800);
    }
    if (g_fail) { printf("save_io: %d FAILED\n", g_fail); return 1; }
    puts("save_io: all passed");
    return 0;
}
