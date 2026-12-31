#pragma once
#include "exchange.h"
#include <cassert>

namespace macsurvey {
inline void exchangeTests(const char* directory) {
    for (auto text : {"3.4m", "-1.0e", "1e-5000", "+8", "0x10", "nan", "inf", "1e5000", "--5", "1,5"}) {
        std::istringstream in(text);
        double v = 0;
        assert(!independent::Number(in,v));
    }
    std::istringstream exponents("-2.5e+1 1E-2 .125 -0");
    for (double expected : {-25., .01, .125, 0.}) {
        double v{};
        assert(independent::Number(exponents,v) && v == expected);
    }
    namespace fs = std::filesystem;
    const auto folder = fs::path(directory) / "exchange";
    const auto dir = folder.string();
    const auto file = folder / "survey-1.sdpoints";
    char status[128]{};
    Project p{}, result{};
    p.count = 3;
    p.points[0] = {12, 52, 33.125, "corner"};
    p.points[1] = {16, 52, 31.75};
    p.points[2] = {16, 49, 32.0};
    std::strcpy(p.featureName, "Area \"A\" / S&D");
    auto save = [&] { return exportWindows(dir.c_str(), 1, p, status, sizeof status); };
    auto load = [&] { return importWindows(dir.c_str(), 1, result, status, sizeof status); };
    auto read = [&] {
        std::ifstream input(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    auto write = [&](const std::string& bytes) {
        std::ofstream output(file, std::ios::binary);
        output << bytes;
        assert(output);
    };
    assert(!load() && save() && fs::is_regular_file(file));
    independent::Project windows;
    const auto original = read();
    assert(independent::Decode(original, &windows) && windows.features.size() == 1);
    assert(windows.features.front().name == p.featureName && windows.widths.empty());
    assert(load() && !result.closed && !result.road && result.points[0].ground == 33.125);
    assert(result.points[1].x == 16 && result.points[2].z == 49);
    p.road = true;
    p.roadWidth = 5.75;
    assert(!save() && read() == original);
    fs::remove(file);
    assert(save() && independent::Decode(read(), &windows));
    assert(bank::LegWidth(windows.widths,0,0,0,-1) == 5.75);
    assert(load() && result.road && result.roadWidth == 5.75 && !std::strcmp(result.featureName,p.featureName));
    fs::remove(file);
    p.road = false;
    p.roadWidth = 0;
    p.closed = p.hasDesign = true;
    p.design = 30;
    p.eastGrade = 2;
    p.northGrade = -3;
    assert(save() && independent::Decode(read(), &windows));
    const auto& pad = windows.features.front();
    assert(pad.pad && pad.drawnOutline && pad.pts[0].y == 30 && pad.pts[1].y == 30.08);
    assert(std::abs(pad.pts[2].y-29.99) < 1e-10 && p.points[0].ground == 33.125);
    assert(load() && result.closed && !result.hasDesign && result.points[1].ground == 30.08);

    // Exercise actual independent::Encode -> importer as well as the reverse.
    windows = {};
    auto& f = windows.Create(3,false);
    f.name = "Road";
    f.pts = {{1,2,3,0,10}, {11,9,4,0,12}, {1,12,5,0,7}};
    windows.nextId = 13;
    windows.widths[{3,0,0}] = bank::Width{7};
    write(independent::Encode(windows));
    assert(load() && result.roadWidth == 7 && result.points[2].ground == 5);
    auto reject = [&](const std::string& bytes) {
        assert(!bytes.empty());
        write(bytes);
        assert(!load() && *status && result.roadWidth == 7 && result.points[2].ground == 5);
    };
    windows.widths[{3,10,12}] = bank::Width{6};
    reject(independent::Encode(windows));
    windows.widths.clear();
    f.pts.front().r = 10;
    reject(independent::Encode(windows));
    f.pts.front().r = 0;
    windows.locks.insert(f.elementId);
    reject(independent::Encode(windows));
    windows.locks.clear();
    windows.Create(1,false).pts.push_back({12,24,36,0,6});
    reject(independent::Encode(windows));
    reject("SDPROJECT 99 1 1 0\nend\n");
    reject(original.substr(0, original.size()-4));
    reject(original + "unexpected");
    reject(std::string(65537,'x'));
    assert(!exportWindows(dir.c_str(),10,p,status,sizeof status));
    std::puts("M012 Windows codec, names, ordered points, width, pad grades and safe rejection passed.");
}
}
