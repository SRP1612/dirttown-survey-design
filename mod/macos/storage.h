#pragma once
#include "project.h"
#include "geometry.h"
#include <cmath>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>

namespace macsurvey {
namespace storage {
namespace fs = std::filesystem;
constexpr char legacy[] = "SurveyMac 1 8bc760ee0dcf";
constexpr char header[] = "SurveyMac 2 8bc760ee0dcf";

template<size_t N> bool nameOK(const char (&name)[N]) {
    for (unsigned char c : name) {
        if (!c) return true;
        if (c < 32 || c == 127) return false;
    }
    return false;
}

template<size_t N> bool readName(std::istream& in, char (&out)[N]) {
    std::string text;
    if ((in >> std::ws).peek() != '"' || !(in >> std::quoted(text)) ||
        text.size() >= N || text.find(char(0)) != std::string::npos) return false;
    std::memcpy(out, text.c_str(), text.size()+1);
    return nameOK(out);
}

inline bool fail(char* error, size_t capacity, const char* reason) {
    if (error && capacity) std::snprintf(error, capacity, "%s", reason);
    return false;
}

inline fs::path path(const char* directory, int slot) {
    if (!directory || !*directory || slot < 1 || slot > 9) return {};
    return fs::path(directory) / ("survey-" + std::to_string(slot) + ".txt");
}

inline bool valid(const Project& p) {
    if (!nameOK(p.featureName) || !std::isfinite(p.eastGrade) || !std::isfinite(p.northGrade) ||
        std::abs(p.eastGrade)>100 || std::abs(p.northGrade)>100 ||
        ((!p.hasDesign || !p.count) && (p.eastGrade || p.northGrade))) return false;
    if (p.road ? (p.closed || p.count<2 || p.hasDesign || !std::isfinite(p.roadWidth) ||
                  p.roadWidth<.01 || p.roadWidth>25) : p.roadWidth!=0) return false;
    if (p.count < 0 || p.count > maxPoints || (!p.count && !p.hasDesign) ||
        !std::isfinite(p.design) || std::abs(p.design) > 1e7) return false;
    for (int i = 0; i < p.count; ++i) {
        const auto& v = p.points[i];
        if (!nameOK(v.name)) return false;
        for (double value : {v.x, v.z, v.ground})
            if (!std::isfinite(value) || std::abs(value) > 1e6) return false;
        if (i && p.points[i - 1].x == v.x && p.points[i - 1].z == v.z) return false;
    }
    return !p.closed || validBoundary(p);
}

// Detect accidental changes, including truncated but otherwise plausible numbers.
inline uint32_t checksum(std::string_view bytes) {
    uint32_t h = 2166136261u;
    for (unsigned char c : bytes) h = (h ^ c) * 16777619u;
    return h;
}

inline std::string encode(const Project& p) {
    std::ostringstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10)
        << header << '\n' << p.count << ' ' << p.closed << ' ' << p.hasDesign << ' ' << p.design
        << ' ' << p.eastGrade << ' ' << p.northGrade << ' ' << p.road << ' ' << p.roadWidth
        << ' ' << std::quoted(p.featureName) << '\n';
    for (int i = 0; i < p.count; ++i) {
        const auto& v = p.points[i];
        out << v.x << ' ' << v.z << ' ' << v.ground << ' ' << std::quoted(v.name) << '\n';
    }
    std::string data = out.str();
    return data + "END " + std::to_string(checksum(data)) + "\n";
}

inline bool read(const fs::path& file, Project& result) {
    if (!fs::is_regular_file(fs::symlink_status(file))) return false;
    // Bound memory and work even if the file was replaced externally.
    char bytes[32768];
    std::ifstream input(file, std::ios::binary);
    input.read(bytes, sizeof bytes);
    if (!input.eof() || input.bad() || input.gcount() <= 0) return false;
    const std::string data(bytes, static_cast<size_t>(input.gcount()));
    const size_t end = data.rfind("\nEND ");
    if (end == std::string::npos) return false;
    const auto expected = checksum(std::string_view(data).substr(0, end + 1));
    if (data.substr(end + 1) != "END " + std::to_string(expected) + "\n") return false;
    std::istringstream in(data.substr(0, end + 1));
    in.imbue(std::locale::classic());
    Project p{};
    std::string line;
    if (!std::getline(in, line) || (line != header && line != legacy) ||
        !(in >> p.count >> p.closed >> p.hasDesign >> p.design) || p.count < 0 || p.count > maxPoints)
        return false;
    if (line == header && (!(in >> p.eastGrade >> p.northGrade >> p.road >> p.roadWidth)
                           || !readName(in,p.featureName))) return false;
    for (int i = 0; i < p.count; ++i) {
        auto& v = p.points[i];
        if (!(in >> v.x >> v.z >> v.ground) || (line == header && !readName(in,v.name))) return false;
    }
    if (!(in >> std::ws).eof() || !valid(p)) return false;
    result = p;
    return true;
}

// An exclusive directory gives each slot one writer. Never reuse a stale
// staging area or truncate a file someone has placed at its location.
struct Stage {
    fs::path dir, next, previous;
    explicit Stage(const fs::path& file)
        : dir(fs::path(file) += ".saving"), next(dir / "next"), previous(dir / "previous") {}
    ~Stage() {
        if (!owned) return;
        std::error_code ec;
        fs::remove(next, ec);
        fs::remove(previous, ec);
        fs::remove(dir, ec);
    }
    bool owned = false;
};
} // namespace storage

inline bool slotExists(const char* directory, int slot) {
    try {
        const auto file = storage::path(directory, slot);
        return !file.empty() && storage::fs::exists(storage::fs::symlink_status(file));
    } catch (...) {
        return true; // Require confirmation if the slot cannot be inspected.
    }
}

inline bool loadProject(const char* directory, int slot, Project& project, char* error, size_t capacity) {
    if (error && capacity) *error = 0;
    try {
        const auto file = storage::path(directory, slot);
        if (file.empty()) return storage::fail(error, capacity, "Invalid project folder or slot");
        if (!slotExists(directory, slot)) return storage::fail(error, capacity, "Empty project slot");
        if (!storage::read(file, project))
            return storage::fail(error, capacity, "Damaged or incompatible project");
        return true;
    } catch (...) {
        return storage::fail(error, capacity, "Cannot read project");
    }
}

inline bool saveProject(const char* directory, int slot, const Project& project, char* error, size_t capacity) {
    namespace fs = storage::fs;
    if (error && capacity) *error = 0;
    try {
        const auto file = storage::path(directory, slot);
        if (file.empty()) return storage::fail(error, capacity, "Invalid project folder or slot");
        if (!storage::valid(project)) return storage::fail(error, capacity, "Empty or invalid project");
        fs::create_directories(file.parent_path());
        if (!fs::is_directory(fs::symlink_status(file.parent_path())))
            return storage::fail(error, capacity, "Invalid project folder");
        storage::Stage stage(file);
        stage.owned = fs::create_directory(stage.dir);
        if (!stage.owned) return storage::fail(error, capacity, "Slot busy. Try another slot.");
        std::ofstream output(stage.next, std::ios::binary);
        output << storage::encode(project);
        output.close();
        Project check{};
        if (!output || !storage::read(stage.next, check))
            return storage::fail(error, capacity, "Project write failed");
        if (slotExists(directory, slot)) {
            if (!storage::read(file, check))
                return storage::fail(error, capacity, "Incompatible slot. Use another slot.");
            fs::path backup = file;
            backup += ".bak";
            if (fs::exists(fs::symlink_status(backup)) && !storage::read(backup, check))
                return storage::fail(error, capacity, "Backup protected. Use another slot.");
            fs::copy_file(file, stage.previous);
            if (!storage::read(stage.previous, check))
                return storage::fail(error, capacity, "Could not verify backup");
            fs::rename(stage.previous, backup);
        }
        // Same filesystem. An unsuccessful rename leaves the original intact.
        fs::rename(stage.next, file);
        return true;
    } catch (...) {
        return storage::fail(error, capacity, "Project save failed. Check disk and permissions.");
    }
}
} // namespace macsurvey
