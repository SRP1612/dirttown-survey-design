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
    {   // A guest's file belongs to the world joined, not to its host and map.
        const std::string a = "76561190000000001";
        const uint64_t hostA = 76561190000000001ull, hostB = 76561190000000002ull;
        const auto file = GuestFile(hostA, "lobby 101");
        assert(file == GuestFile(hostA, "lobby 101") && file != GuestFile(hostA, "lobby 102"));
        assert(file != GuestFile(hostB, "lobby 101") && file.ends_with("_points.sdpoints"));
        assert(file.find(a) == file.npos);
        assert(file.size() == 16 + 1 + 16 + 16);                             // an older host-only name is 32
        assert(GuestFile(hostA, "").empty() && GuestFile(0, "lobby 101").empty());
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
    {
        const auto guests = folder / "guest";
        assert(fs::create_directory(guests));
        const auto mine = guests / GuestFile(1, "lobby 1"), legacy = guests / (GuestFile(1, "lobby 1").substr(0, 16) + "_points.sdpoints");
        assert(!OtherGuestFiles(mine));
        std::ofstream(mine) << "mine";
        std::ofstream(guests / GuestFile(2, "lobby 1")) << "another host";
        assert(!EarlierGuestFile(mine, mine));
        assert(!EarlierGuestFile(mine, folder / GuestFile(1, "lobby 2")));
        assert(!EarlierGuestFile(mine, guests / (mine.filename().string().substr(0,17) + "other.sdpoints")));
        assert(EarlierGuestFile(mine, guests / GuestFile(1, "join run.example.log 315")));
        assert(!OtherGuestFiles(mine));
        std::ofstream(legacy) << "older";
        assert(OtherGuestFiles(mine));
    }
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
    // Exit after the first autosave. The prior run deleted this native slot.
    const auto prior = folder / "run.20261219-210011.37019.log";
    const std::string deleted = "save: deleted C:\\profile/saves/flower_hill.11.save\r\n";
    std::ofstream(prior, std::ios::binary) << wrote << deleted;
    std::ofstream(saved) << "old road";
    std::ofstream(choice) << "points\n";
    const auto earlier = fs::file_time_type::clock::now() - std::chrono::hours(1);
    fs::last_write_time(saved, earlier);
    fs::last_write_time(choice, earlier);
    std::ofstream(draft, std::ios::binary) << data;
    std::ofstream(pendingChoice) << "points\n";
    assert(Recover(folder, folder, "flower_hill_11"));
    assert(fs::file_size(saved) == data.size() && WantsPoints(choice));
    const auto archive = folder / "retired" / draft.stem();
    assert(fs::file_size(archive / saved.filename()) == 8);
    assert(!Recover(folder, folder, "flower_hill_11"));
    // A stale pending draft must not fill a slot after a later delete.
    std::ofstream(draft) << "stale";
    const auto newer = folder / "run.20261219-230011.37021.log";
    std::ofstream(newer, std::ios::binary) << wrote << deleted << menu << load << wrote;
    const auto next = Path(folder, newer, wrote.size()+deleted.size()+offset);
    assert(History(folder, "flower_hill_11").first == next.stem());
    assert(!Finish(draft, folder));
    // A failed archive must put the old project back before giving up.
    fs::remove(choice);
    fs::create_directory(choice);
    assert(!Retire(folder, "flower_hill_11", next.stem()));
    assert(fs::file_size(saved) == data.size() && fs::is_directory(choice));
    fs::remove(choice);
    // The named design was edited after the draft. Never displace it on recovery.
    std::ofstream(next) << "pending";
    fs::last_write_time(next, earlier);
    assert(!Finish(next, folder) && fs::file_size(saved) == data.size());
    // A Save As from an already loaded game is not a new game.
    std::ofstream(newer, std::ios::binary) << deleted << "save: loaded from test/other.save\n" << load << wrote;
    assert(History(folder, "flower_hill_11").first.empty());
    std::ofstream(newer, std::ios::binary) << deleted << load << second << wrote;
    assert(History(folder, "flower_hill_11").first.empty());
    std::ofstream(newer, std::ios::binary) << deleted << load << wrote.substr(0, wrote.size()-1);
    assert(History(folder, "flower_hill_11").first.empty());
    fs::remove_all(folder);
    if (argc == 2) {
        std::ifstream in(argv[1], std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(in)), {});
        const auto pos = bytes.find("site 'Flower Hill' loaded in");
        assert(pos != std::string::npos);
        std::istringstream replay(bytes);
        assert(FirstSave(replay, pos) == "flower_hill_11");
        puts("Flower Hill leave-site log replay passed");
    }
    if (argc == 4) {
        const auto birth = History(fs::path(argv[1]), argv[2]);
        assert(birth.deleted && birth.first == fs::path(argv[3]));
        puts("slot history replay passed");
    }
    puts("project draft tests passed");
}
