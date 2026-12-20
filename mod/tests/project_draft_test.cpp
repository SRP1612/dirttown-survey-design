#define NOMINMAX
#include "../src/project_draft.h"
#include "../src/independent.h"
#include <cassert>
#include <sstream>

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    using namespace project_draft;
    const std::string load = "site 'Flower Hill' loaded in 2821 ms\r\n";
    const std::string wrote = "save: wrote C:\\profile/saves/flower_hill.11.save at tick 2674, 14 machine(s)\r\n";
    const std::string menu = "main menu\r\nsite 'start' loaded in 429 ms\r\n";
    const auto offset = menu.size();
    const auto run = menu + load + "leave: Leave site at tick 2674\r\n" + wrote + menu;
    const std::string second = "save: wrote test/another.save at tick 2675\n";
    const std::string history = menu + load + wrote;
    const std::string batch = history + second + wrote;
    const std::vector<std::string> expected{"another", "flower_hill_11"};
    const WriteCursor start(history, 7, history.size());
    {
        auto cursor = start;
        const auto partial = batch.substr(0, batch.size() - 1);
        const WriteCursor through(partial, 7, history.size() + second.size());
        assert(cursor.Advance(partial, through) == std::vector<std::string>{"another"});
        assert(cursor.Advance(partial, through).empty());
        const WriteCursor complete(batch, 7, batch.size());
        assert(cursor.Advance(batch, complete) == std::vector<std::string>{"flower_hill_11"});
        std::istringstream onDisk(batch + second + "save: wrote test/incomplete.save");
        assert(cursor.Finish(onDisk) == std::vector<std::string>{"another"});
    }
    {
        auto cursor = start;
        assert(cursor.Advance(batch, WriteCursor(batch, 8, batch.size())).empty());
        std::istringstream differentRun(batch + second);
        assert(cursor.Finish(differentRun).empty());
        std::istringstream truncated(load);
        assert(start.Finish(truncated).empty());
        const auto replacement = std::string(history.size(), '.') + second;
        std::istringstream replaced(replacement);
        assert(start.Finish(replaced).empty());
        cursor = start;
        assert(cursor.Advance(replacement, WriteCursor(replacement, 7, replacement.size())).empty());
        std::istringstream malformed(history + "save: wrote invalid\r\n" + second);
        assert(start.Finish(malformed) == std::vector<std::string>{"another"});
    }
    for (auto boundary : {menu, load, std::string("save: loaded from other.save\r\n")}) {
        std::istringstream in(load + boundary + wrote);
        assert(FirstSave(in, 0).empty());
        const auto stopped = batch + boundary + second;
        auto cursor = start;
        assert(cursor.Advance(stopped, WriteCursor(stopped, 7, stopped.size())) == expected);
        std::istringstream late(stopped + wrote);
        assert(cursor.Finish(late).empty());
        std::istringstream exit(stopped);
        assert(start.Finish(exit) == expected);
    }
    std::istringstream partial(load + "save: wrote wrong.save");
    assert(FirstSave(partial, 0).empty());
    const auto folder = fs::temp_directory_path() / ("sd-draft-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
    assert(fs::create_directory(folder));
    const auto log = folder / "run.20261219-222011.37020.log";
    const auto draft = Path(folder, log, offset);
    const auto saved = folder / "flower_hill_11_points.sdpoints";
    const auto choice = folder / ("flower_hill_11" + std::string(SourceSuffix));
    const auto pendingChoice = fs::path(draft).replace_extension(L".source");
    assert(fs::create_directory(draft.parent_path()));
    assert(!WantsPoints(choice));
    independent::Project p;
    auto& road = p.Create(0, false);
    road.pts = {{10, 15, 7, 0, p.nextId++}, {12, 24, 8, 0, p.nextId++}};
    const auto data = independent::Encode(p);
    assert(!data.empty());
    std::ofstream(draft, std::ios::binary) << data;
    assert(!Recover(folder, folder, "flower_hill_11")); // no log yet
    std::ofstream(log, std::ios::binary) << run;
    assert(!Recover(folder, folder, ""));
    assert(!Recover(folder, folder, "flower_hill_12"));
    std::ofstream(saved) << "existing";
    assert(!Finish(draft, folder) && fs::exists(draft) && fs::file_size(saved) == 8);
    fs::remove(saved);
    assert(Recover(folder, folder, "flower_hill_11"));
    assert(!fs::exists(draft) && !WantsPoints(choice)); // previous preview without preferences
    {
        std::ifstream f(saved, std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(f)), {});
        independent::Project copy;
        assert(bytes == data && independent::Decode(bytes, &copy) && copy.features[0].pts.size() == 2);
    }
    fs::remove(saved);
    std::ofstream(draft, std::ios::binary) << data;
    std::ofstream(pendingChoice) << "points\n";
    assert(Finish(draft, folder) && fs::exists(saved)); // menu frame before shutdown
    assert(WantsPoints(choice) && !fs::exists(pendingChoice));
    fs::remove(saved); fs::remove(choice);
    std::ofstream(draft, std::ios::binary) << data;
    std::ofstream(pendingChoice) << "configured\n"; // switched back before first save
    assert(Recover(folder, folder, "flower_hill_11"));
    assert(fs::exists(saved) && fs::exists(choice) && !WantsPoints(choice));
    fs::remove(saved); fs::remove(choice);
    std::ofstream(pendingChoice) << "points\n"; // first save before drawing
    assert(!Recover(folder, folder, "flower_hill_12"));
    assert(Recover(folder, folder, "flower_hill_11"));
    assert(!fs::exists(saved) && WantsPoints(choice));
    std::ofstream(choice) << "points broken";
    assert(!WantsPoints(choice));
    fs::remove(choice); fs::remove(log); fs::remove(draft.parent_path()); fs::remove(folder);
    if (argc == 2) {
        std::ifstream in(argv[1], std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)), {});
        const auto pos = bytes.find("site 'Flower Hill' loaded in");
        assert(pos != std::string::npos);
        std::istringstream replay(bytes);
        assert(FirstSave(replay, pos) == "flower_hill_11");
        puts("Flower Hill leave-site log replay passed");
    }
    puts("project draft tests passed");
}
