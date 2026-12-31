#pragma once
#include "storage.h"
#include <cassert>

namespace macsurvey {
inline void storageTests(const char* directory) {
    namespace fs = std::filesystem;
    const auto root = fs::path(directory) / "slots";
    const std::string folder = root.string();
    const char* dir = folder.c_str();
    const auto file = root / "survey-1.txt";
    const auto backup = root / "survey-1.txt.bak";
    char error[96]{};
    Project p{};
    p.count = 3;
    p.points[0] = {0.125, 0, 31.00000000000001};
    p.points[1] = {4, 0, -0.1};
    p.points[2] = {-3, -6, 29};
    p.closed = p.hasDesign = true;
    p.design = 29.997123456789;
    auto save = [&](int slot) { return saveProject(dir, slot, p, error, sizeof error); };
    Project loaded{};
    auto load = [&](int slot) { return loadProject(dir, slot, loaded, error, sizeof error); };

    assert(!slotExists(dir, 1) && !load(1) && *error);
    assert(!save(0) && !save(10) && !load(-1));
    assert(!saveProject(nullptr, 1, p, nullptr, 0));
    assert(!fs::exists(root)); // Loading an empty slot never creates a project.
    fs::create_directories(root);
    const std::string v1 = "SurveyMac 1 8bc760ee0dcf\n3 1 1 52.25\n0 0 51\n10 0 50\n10 10 49\n";
    std::ofstream(root/"survey-2.txt",std::ios::binary) << v1 << "END " << storage::checksum(v1) << '\n';
    assert(load(2) && loaded.design == 52.25 && loaded.closed && !loaded.points[0].name[0]);
    loaded.northGrade = -2;
    loaded.eastGrade = 1;
    std::strcpy(loaded.points[2].name,"Gate \"B\"");
    std::strcpy(loaded.featureName,"New pad");
    assert(saveProject(dir,2,loaded,error,sizeof error));
    Project old{};
    assert(storage::read(root/"survey-2.txt.bak",old) && !old.northGrade && old.design == 52.25);
    assert(load(2) && loaded.northGrade == -2 && loaded.eastGrade == 1 &&
           !std::strcmp(loaded.featureName,"New pad") && !std::strcmp(loaded.points[2].name,"Gate \"B\""));
    loaded.closed = loaded.hasDesign = false;
    loaded.eastGrade = loaded.northGrade = 0;
    loaded.road = true;
    loaded.roadWidth = 6.125;
    assert(saveProject(dir,3,loaded,error,sizeof error) && load(3) && loaded.road && loaded.roadWidth == 6.125);
    assert(save(1) && !*error && slotExists(dir, 1) && !fs::exists(backup));
    assert(load(1) && loaded.count == 3 && loaded.hasDesign && loaded.closed);
    assert(loaded.design == p.design && loaded.points[0].ground == p.points[0].ground);
    assert(loaded.points[1].ground == -0.1 && loaded.points[2].z == -6);

    p.design = 25;
    assert(save(1));
    Project previous{};
    assert(storage::read(backup, previous) && previous.design == loaded.design);
    p.design = 27;
    assert(save(1) && load(1) && loaded.design == 27);
    assert(storage::read(backup, previous) && previous.design == 25);

    // Interrupted writes, blocked backup replacement and invalid data must
    // leave the most recent valid slot intact.
    p.design = 55;
    const auto busy = root / "survey-1.txt.saving";
    fs::create_directory(busy);
    assert(!save(1) && fs::exists(busy));
    fs::remove(busy);
    fs::rename(backup, root / "retained.txt");
    fs::create_directory(backup);
    assert(!save(1) && fs::is_directory(backup) && !fs::exists(busy));
    fs::remove(backup);
    std::ofstream(backup, std::ios::binary) << "unknown";
    assert(!save(1) && fs::file_size(backup) == 7 && load(1) && loaded.design == 27);
    fs::remove(backup);
    fs::rename(root / "retained.txt", backup);
    p.count = maxPoints + 1;
    assert(!save(1));
    p.count = 2;
    assert(!save(1)); // A closed two-point path is invalid.
    p.count = 3;
    p.design = std::numeric_limits<double>::infinity();
    assert(!save(1) && load(1) && loaded.design == 27);
    p.design = 55;

    auto invalid = [&](std::string bytes) {
        std::ofstream out(file, std::ios::binary);
        out << bytes;
        out.close();
        assert(out && !load(1) && *error && loaded.design == 27 && loaded.count == 3);
        assert(!save(1) && *error && fs::file_size(file) == bytes.size());
        assert(storage::read(backup, previous) && previous.design == 25);
    };
    const std::string valid = storage::encode(p);
    invalid(valid.substr(0, valid.size() - 2));
    invalid(valid + "extra");
    invalid(std::string(33000, 'x'));
    std::string edited = valid;
    edited[edited.find("55")] = '9';
    invalid(edited);
    // These have correct checksums but invalid versions, values or geometry.
    auto malformed = [&](std::string data) {
        invalid(data + "END " + std::to_string(storage::checksum(data)) + "\n");
    };
    malformed("SurveyMac 3 8bc760ee0dcf\n1 0 0 0\n1 2 3\n");
    malformed("SurveyMac 1 wrong-build\n1 0 0 0\n1 2 3\n");
    malformed(std::string(storage::header)+"\n1 0 1 5 -101 0 0 0 \"\"\n0 2 3 \"\"\n");
    malformed(std::string(storage::header)+"\n1 0 1 5 0 0 0 0 \"\"\n0 2 3 \"" + std::string(64,'a') + "\"\n");
    const std::string head = std::string(storage::legacy) + "\n";
    malformed(head + "129 0 0 0\n");
    malformed(head + "1 0 2 0\n1 2 3\n");
    malformed(head + "1 0 0 0\n1 2\n");
    malformed(head + "1 0 0 0\n1 nan 3\n");
    malformed(head + "1 0 0 0\n1 2 1000001\n");
    malformed(head + "4 1 0 0\n0 0 0\n2 2 0\n0 2 0\n2 0 0\n");
    assert(loaded.design == 27);

    p = {};
    p.count = maxPoints;
    for (int i = 0; i < p.count; ++i) p.points[i] = {i + 0.1, 1.25, -4.5678};
    assert(save(9) && load(9) && loaded.count == maxPoints && !loaded.hasDesign && !loaded.closed);
    assert(loaded.points[maxPoints - 1].x == p.points[maxPoints - 1].x);
    assert(!slotExists(dir, 8) && !load(8) && loaded.count == maxPoints);
    std::puts("M005 project round-trip, backup and invalid file checks passed.");
}
} // namespace macsurvey
