// Exercises the real Windows callback, UTF-8 JSON and filesystem without a running game.
#include "../src/evidence.h"
#include <cassert>
#include <limits>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using evidence::Object;
static std::string Read(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    assert(in);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

static void Configure(const fs::path& dir, bool on = true, const char* commit = "test123") {
    evidence::Configure(on, dir.wstring(), "0.8.2", "0.2.0", "game123", commit);
}

static double Bench(const fs::path& dir, bool on) {
    using namespace std::chrono;
    Configure(dir, on);
    double total = 0;
    for (int batch = 0; batch < 8; ++batch) {
        auto begin = steady_clock::now();
        for (int i = 0; i < 128; ++i) {
            if (evidence::Enabled())
                evidence::Event("move", Object{}.Add("id", i).Add("before", 2.75).Add("after", 3.5));
        }
        total += duration<double, std::micro>(steady_clock::now() - begin).count();
        assert(evidence::Flush());
    }
    return total / 1024;
}

int main() {
    auto root = fs::temp_directory_path() / ("survey_evidence_" + std::to_string(evidence::detail::Now()));
    if (!fs::create_directory(root)) return 1;
    const auto dir = root / L"evidence_\u00e9";
    assert(!evidence::Enabled());
    evidence::Event("off");
    evidence::Capture({});
    assert(!fs::exists(dir));
    assert(Object{}.Add("x", std::numeric_limits<double>::infinity()).Add("y", -1.25)
        .Add("flag", false).Add("empty", nullptr).Json() == R"({"x":null,"y":-1.25,"flag":false,"empty":null})");
    assert(evidence::Quote("a\"b\\c\n") == R"("a\"b\\c\u000a")");
    Configure(dir);
    evidence::Event("move", Object{}.Add("x", 2).Add("name", "R5"));
    Configure(dir); // repeated settings refresh must not start a second session
    evidence::Event("perf", Object{}.Add("fps", 60));
    for (int i=0;i<20;++i) assert(evidence::Debug("debug_loader",Object{}.Add("mono_ms",50*i),65536));
    evidence::Capture(Object{}.Add("settings", Object{}.Add("edit", true)).Raw("points", "[1,2]"));
    Configure(dir, false);  // no waiting required to finish writes under the original id
    evidence::Event("disabled");
    assert(evidence::Flush());
    std::string journal, snapshot;
    for (auto& file : fs::directory_iterator(dir)) {
        if (file.path().extension() == ".jsonl") { assert(journal.empty()); journal = Read(file.path()); }
        else { assert(file.path().extension() == ".json" && snapshot.empty()); snapshot = Read(file.path()); }
    }
    assert(journal.find("\"seq\":1") < journal.find("\"seq\":2"));
    assert(journal.find("\"seq\":3") != std::string::npos && journal.find("disabled") == std::string::npos);
    assert(snapshot.find("\"event\":\"capture\"") != std::string::npos);
    assert(snapshot.find("\"recent_actions\":[{") < snapshot.find("\"event\":\"move\""));
    assert(snapshot.find("\"event\":\"perf\"") == std::string::npos);
    assert(journal.find("debug_loader") != std::string::npos && snapshot.find("debug_loader")==std::string::npos);
    assert(snapshot.find("\"event\":\"move\"") != std::string::npos);
    assert(snapshot.find("\"settings\":{\"edit\":true},\"points\":[1,2]") != std::string::npos);
    assert(snapshot.find("\"timestamp\":") != std::string::npos && snapshot.find("\"unix_ms\":") != std::string::npos);

    Configure(dir);
    Configure(dir, true, "changed");
    std::vector<std::thread> producers;
    for (int n = 0; n < 4; ++n)
        producers.emplace_back([] { for (int i = 0; i < 32; ++i) evidence::Event("ramp", Object{}.Add("step", i)); });
    for (auto& p : producers) p.join();
    evidence::Capture({});
    assert(evidence::Flush());
    int sessions = 0;
    for (auto& file : fs::directory_iterator(dir)) {
        auto s = Read(file.path());
        if (s.find("changed") == std::string::npos) continue;
        assert(s.find("\"seq\":129") != std::string::npos);
        assert(s.find("\"seq\":113,") != std::string::npos && s.find("move") == std::string::npos);
        if (file.path().extension() == ".json") assert(s.find("\"seq\":112,") == std::string::npos);
        else ++sessions;
    }
    assert(sessions == 1);
    const double off = Bench(dir, false), on = Bench(dir, true);
    printf("Evidence producer time per simulated action, 1024 actions (us): off %.4f, on %.4f\n", off, on);
    assert(evidence::Dropped() == 0);
    evidence::Event("oversize", Object{}.Add("value", std::string(4 * 1024 * 1024, 'x')));
    assert(evidence::Dropped() == 1);
    const auto invalid = root / "blocking-file";
    std::ofstream(invalid) << "not a directory";
    Configure(invalid);
    evidence::Event("bad-output");
    assert(evidence::Flush() && evidence::Dropped() == 2);
    assert(Read(invalid) == "not a directory");
    Configure(dir, false);
    fs::remove_all(root);
    puts("ok evidence journal, snapshots, toggles, parallel producers, backlog and disk errors");
    return 0;
}
