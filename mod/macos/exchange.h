#pragma once
// One independent Windows feature per file. Reuse its parser, validation
// and encoder so a future format cannot silently look like a simple line.
#include "storage.h"
#include "../src/independent.h"
#include <cstring>

namespace macsurvey {
namespace exchange {
namespace fs = std::filesystem;

inline fs::path path(const char* directory, int slot) {
    auto file = storage::path(directory, slot);
    if (!file.empty()) file.replace_extension(".sdpoints");
    return file;
}

inline bool convert(const independent::Project& source, Project& result, char* error, size_t capacity) {
    auto fail = [&](const char* message) { return storage::fail(error, capacity, message); };
    if (source.features.size() != 1) return fail("Export one Windows road or pad at a time.");
    const auto& f = source.features.front();
    if (f.pts.size() > maxPoints) return fail("Windows shape exceeds 128 points.");
    if (f.shapedPad || f.ring || f.closed) return fail("Baked pads, interior points and road loops are unsupported.");
    if (!source.forks.empty() || !source.pads.empty() || !source.ramps.empty() || !source.locks.empty())
        return fail("Remove joins, ramps and locks on a copy first.");
    if (f.crown || f.rough || !f.falls.empty() || !f.tapers.empty() || f.displayColour != -1)
        return fail("Custom colour, crown, rough, crossfall and taper settings are unsupported.");
    Project p{};
    if (f.name.size() >= sizeof p.featureName) return fail("Windows feature name exceeds 127 bytes.");
    std::memcpy(p.featureName, f.name.c_str(), f.name.size()+1);
    p.closed = f.pad;
    for (const auto& q : f.pts) {
        if (q.r != 0 || q.b != -1 || q.grade != -1 || q.gradeRadius != -1)
            return fail("Curves, bank and custom grade controls are unsupported.");
        p.points[p.count++] = {q.x, q.z, q.y};
    }
    if (f.pad) {
        auto shape = f;
        stake::ShapePad(shape);
        if (shape.ring != f.pts.size() || shape.outlineCrossed || !validBoundary(p))
            return fail("Use a simple pad with points in perimeter order and no interior points.");
    }
    if (!source.widths.empty()) {
        // A missing leg inherits the Windows default. Without a project
        // default, every leg must have an explicit and identical width.
        const double width = source.widths.begin()->second.total;
        for (const auto& item : source.widths)
            if (item.second.shift || item.second.total != width)
                return fail("Use one centred road width for every leg.");
        if (!source.widths.contains(bank::RoadWidthKey(f.area,0,0)) &&
            source.widths.size() != f.pts.size()-1)
            return fail("Missing leg widths. Set a uniform road width first.");
        p.road = true;
        p.roadWidth = width;
    }
    if (!storage::valid(p)) return fail("Invalid Mac project, name or geometry.");
    result = p;
    if (error && capacity)
        std::snprintf(error, capacity, "%s", p.closed ? "Pad imported as boundary points with Windows elevations." :
                      p.road ? "Imported a constant-width road." : "Imported a line. No explicit Windows width.");
    return true;
}
} // namespace exchange

inline bool importWindows(const char* directory, int slot, Project& result, char* error, size_t capacity) {
    namespace fs = std::filesystem;
    auto fail = [&](const char* message) { return storage::fail(error, capacity, message); };
    try {
        const auto file = exchange::path(directory, slot);
        if (file.empty() || !fs::is_regular_file(fs::symlink_status(file)))
            return fail("Missing .sdpoints file for this slot.");
        std::ifstream input(file, std::ios::binary);
        std::string bytes(65537, '\0');
        input.read(bytes.data(), bytes.size());
        if (!input.eof() || input.bad() || input.gcount() <= 0)
            return fail("Unreadable or oversized .sdpoints file (64 KiB limit).");
        bytes.resize(size_t(input.gcount()));
        independent::Project source;
        std::string reason;
        if (!independent::Decode(bytes, &source, &reason)) return fail(reason.c_str());
        return exchange::convert(source, result, error, capacity);
    } catch (...) {
        return fail("Could not read Windows file.");
    }
}

inline bool exportWindows(const char* directory, int slot, const Project& p, char* error, size_t capacity) {
    namespace fs = std::filesystem;
    auto fail = [&](const char* message) { return storage::fail(error, capacity, message); };
    try {
        const auto file = exchange::path(directory, slot);
        if (file.empty() || !p.count || !storage::valid(p)) return fail("Choose a valid slot and record points first.");
        if (fs::exists(fs::symlink_status(file))) return fail("File exists. Move the old .sdpoints file or change slots.");
        independent::Project target;
        auto& f = target.Create(0,p.closed);
        f.name = p.featureName;
        f.drawnOutline = p.closed;
        if (p.road) target.widths[{0,0,0}] = bank::Width{p.roadWidth};
        const bool plane = p.closed && p.hasDesign;
        for (int i = 0; i < p.count; ++i) {
            const auto& v = p.points[i];
            stake::P q{v.x, v.z, plane ? designAt(p,v.x,v.z) : v.ground};
            q.id = target.nextId++;
            f.pts.push_back(q);
        }
        const std::string bytes = independent::Encode(target);
        if (bytes.empty()) return fail("Invalid Windows geometry. Check coordinates, bounds and duplicate points.");
        Project check{};
        if (!exchange::convert(target, check, error, capacity)) return false;
        fs::create_directories(file.parent_path());
        if (!fs::is_directory(fs::symlink_status(file.parent_path()))) return fail("Invalid exchange folder.");
        storage::Stage stage(file);
        stage.owned = fs::create_directory(stage.dir);
        if (!stage.owned) return fail("Export busy. Try another slot.");
        std::ofstream output(stage.next, std::ios::binary);
        output << bytes;
        output.close();
        if (!output || fs::file_size(stage.next) != bytes.size()) return fail("Windows export incomplete.");
        // Publish complete bytes with an exclusive link. A competing export
        // cannot replace an existing file, even after our existence check.
        fs::create_hard_link(stage.next, file);
        if (error && capacity)
            std::snprintf(error, capacity, "survey-%d.sdpoints exported with %s heights. Point names stay local.",
                          slot, plane ? "design" : "point");
        return true;
    } catch (...) {
        return fail("Export failed. Check file, folder permissions and disk space.");
    }
}
} // namespace macsurvey
