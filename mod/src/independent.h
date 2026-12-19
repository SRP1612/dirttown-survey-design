// independent.h - Authoring data and versioned storage for S&D's own designs.
// P::id is a project-wide identity. Order, not distance, defines a road.
// Only the display copy may renumber or rearrange points to shape a pad.
#pragma once
#include "stakeout.h"
#include "bank.h"
#include "road_strip.h"
#include <charconv>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <set>
#include <sstream>

namespace independent {

inline constexpr double kTolerance = 1e-5;

struct Project {
    std::vector<stake::Feature> features;
    uint32_t nextId = 1;
};

inline bool Validate(const Project& project, std::string* error = nullptr) {
    if (error) error->clear();
    auto fail = [&](const std::string& reason) { if (error) *error = reason; return false; };
    if (!project.nextId) return fail("Invalid next point ID");
    std::set<uint32_t> ids;
    bool used[8] = {};
    for (const auto& f : project.features) {
        if (f.area < 0 || f.area >= 8 || used[f.area]) return fail("Invalid or repeated feature colour");
        used[f.area] = true;
        if (f.name.find_first_of("\r\n\0", 0, 3) != std::string::npos) return fail("Invalid feature name");
        if (f.pts.empty() || f.pts.size() > size_t((std::numeric_limits<int>::max)()) ||
            (f.closed && f.pts.size() < 3)) return fail("Invalid feature point count");
        if (f.closed && f.pad) return fail("Only a road can be marked as a loop");
        if (f.chain || f.unlinked || f.tieStartId || f.tieEndId || f.capStart || f.capEnd)
            return fail("This project version supports one chain per colour");
        if (!f.cut.empty() || (!f.shapedPad && (!f.tri.empty() || f.ring))) return fail("Unexpected pad geometry");

        // Only coincident points WITHIN one feature are ambiguous. A fresh
        // spatial index for each feature permits exact snaps across colours.
        constexpr double tol = kTolerance;
        std::map<std::pair<int64_t, int64_t>, std::vector<const stake::P*>> cells;
        for (const auto& p : f.pts) {
            if (!p.id || p.id >= project.nextId || !ids.insert(p.id).second)
                return fail("Missing, duplicate or stale point ID");
            // Reject out-of-world values before conversion to a spatial cell.
            if (!(std::abs(p.x) <= 1e5 && std::abs(p.z) <= 1e5 && std::abs(p.y) <= 1e5))
                return fail("Invalid point coordinates or height");
            auto optional = [](double v) { return v == -1 || (std::isfinite(v) && v >= 0); };
            if (!std::isfinite(p.r) || p.r < 0 || !optional(p.b) || p.b > bank::kMaxBankPct ||
                !optional(p.grade) || !optional(p.gradeRadius)) return fail("Invalid bend or grade setting");
            const auto x = int64_t(std::floor(p.x / tol)), z = int64_t(std::floor(p.z / tol));
            for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
                const auto it = cells.find({x+i, z+j});
                if (it != cells.end()) for (auto q : it->second)
                    if (std::hypot(p.x - q->x, p.z - q->z) <= tol)
                        return fail("Two points in the same feature have the same position");
            }
            cells[{x,z}].push_back(&p);
        }
        if (f.shapedPad) {
            if (!f.pad || (f.ring && f.ring != f.pts.size())) return fail("Invalid strip perimeter");
            // Regenerate from the perimeter alone. Never dereference untrusted indices.
            stake::Feature mesh;
            mesh.pts = f.pts;
            if (!road_strip::Mesh(&mesh, error)) return false;
            if (mesh.tri != f.tri) return fail("Strip faces do not match the neighbouring edge pairs");
        }
    }
    return true;
}

// Version 1 stores only authoring data, plus the explicit faces of a baked strip.
// No display indices or live-game records. Classic decimal notation preserves
// double coordinates across machines with different system locales.
inline std::string Encode(const Project& project) {
    if (!Validate(project)) return {};
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10);
    out << "SDPROJECT 1 " << project.nextId << ' ' << project.features.size() << '\n';
    for (const auto& f : project.features) {
        out << (f.shapedPad ? "strip" : f.pad ? "pad" : "road") << ' ' << f.area << ' ' << f.closed << ' '
            << f.pts.size() << ' ' << f.ring << ' ' << f.tri.size() << ' ' << std::quoted(f.name) << '\n';
        for (const auto& p : f.pts)
            out << "p " << p.id << ' ' << p.x << ' ' << p.z << ' ' << p.y << ' ' << p.r << ' ' << p.b
                << ' ' << p.grade << ' ' << p.gradeRadius << '\n';
        for (const auto& t : f.tri) out << "t " << t[0] << ' ' << t[1] << ' ' << t[2] << '\n';
    }
    out << "end\n";
    return out.str();
}

// Require a complete numeric token. In particular, unsigned extraction via
// iostreams alone would silently accept a negative ID as a large unsigned ID.
template<class T> inline bool Number(std::istream& in, T& value) {
    std::string token;
    if (!(in >> token)) return false;
    const auto end = token.data() + token.size();
    const auto r = std::from_chars(token.data(), end, value);
    return r.ec == std::errc{} && r.ptr == end;
}

inline bool Decode(const std::string& text, Project* out, std::string* error = nullptr) {
    auto fail = [&](const char* reason) { if (error) *error = reason; return false; };
    if (!out) return fail("Missing project destination");
    std::istringstream in(text);
    in.imbue(std::locale::classic());
    Project project;
    std::string tag;
    size_t count = 0;
    if (!(in >> tag) || tag != "SDPROJECT" || !(in >> tag) || tag != "1" ||
        !Number(in, project.nextId) || !Number(in, count) || count > 8) return fail("Invalid project header or version");
    for (size_t i = 0; i < count; ++i) {
        auto& f = project.features.emplace_back();
        unsigned closed;
        size_t n, faces;
        if (!(in >> tag) || (tag != "road" && tag != "pad" && tag != "strip") ||
            !Number(in, f.area) || !Number(in, closed) || closed > 1 ||
            !Number(in, n) || !Number(in, f.ring) || !Number(in, faces) ||
            !(in >> std::ws) || in.peek() != '"' || !(in >> std::quoted(f.name)) ||
            !std::isspace(char(in.peek()), std::locale::classic())) return fail("Invalid feature header");
        f.pad = tag != "road";
        f.shapedPad = tag == "strip";
        f.closed = closed != 0;
        // Never allocate from an untrusted count. Consume each record first.
        for (size_t j = 0; j < n; ++j) {
            stake::P p{};
            if (!(in >> tag) || tag != "p" || !Number(in, p.id) ||
                !Number(in, p.x) || !Number(in, p.z) || !Number(in, p.y) ||
                !Number(in, p.r) || !Number(in, p.b) || !Number(in, p.grade) || !Number(in, p.gradeRadius))
                return fail("Invalid or incomplete point");
            f.pts.push_back(p);
        }
        for (size_t j = 0; j < faces; ++j) {
            std::array<int,3> t{};
            if (!(in >> tag) || tag != "t" || !Number(in, t[0]) || !Number(in, t[1]) || !Number(in, t[2]))
                return fail("Invalid or incomplete strip triangle");
            f.tri.push_back(t);
        }
    }
    if (!(in >> tag) || tag != "end" || in >> tag) return fail("Missing project end or unexpected additional data");
    if (!Validate(project, error)) return false;
    *out = std::move(project);
    return true;
}

inline stake::Design Design(const Project& project) {
    stake::Design d;
    d.file = "S&D project";
    if (!Validate(project, &d.error)) return d;
    d.f = project.features;
    for (auto& f : d.f) {
        if (f.name.empty()) f.name = std::string(stake::kStickCol[f.area]) + (f.pad ? " pad" : " road");
        for (size_t i = 0; i < f.pts.size(); ++i) {
            f.pts[i].idx = int(i);
            f.pts[i].n = int(i + 1);
        }
        if (f.pad && !f.shapedPad) stake::ShapePad(f);
    }
    return d;
}

} // namespace independent
