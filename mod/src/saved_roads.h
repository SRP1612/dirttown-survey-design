// saved_roads.h - Per-site private Saved roads shelf and bounded Recently cleared
// recovery for Survey and Design (DT-0433 / DT-0435).
//
// Pure C++20 logic: no ImGui, no Win32, no game globals.
//
// Storage model:
//   <output>\site_data\<site_slug>\saved_roads.sdshelf
//   * Local to the current site only; rejects empty, "site", traversal (".."),
//     path separators, and control characters so arbitrary file paths are impossible.
//   * Each entry embeds a validated 1-road independent::Project encoded via
//     independent::Encode (format v3..v15, automatically preserving coordinates,
//     order, loop, bend radii, banks, grade breaks, whole-road & asymmetric per-leg
//     widths, crown, per-leg straight crossfalls `falls`, saved ramps, and display
//     colour).
//   * Finished-design invariant: ClearRoughStage() clears stake::Feature::rough
//     without altering
//     any other field.
//   * Single-road scope: forks and pad joins are explicitly detached on capture
//     and flagged (`hadJunctions = true`) so restoring one road never silently
//     reattaches to moved or deleted unrelated elements.
//   * Non-destructive restores:
//       - S&D points: appends into a free display slot (never overwrites existing
//         elements or locks); one Undo step removes the restored road.
//       - Game stakes: plants ONLY into an empty, unlocked, permitted colour
//         (never overwrites an occupied colour); revalidates live stakes before
//         planting; one Undo step removes the planted stakes.
#pragma once
#include "independent.h"
#include "independent_share.h"
#include "stake_convert.h"
#include "design_names.h"
#include "persave.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace saved_roads {

inline constexpr unsigned kShelfVersion = 1;
inline constexpr size_t kMaxSaved = 64;
inline constexpr size_t kMaxRecent = 12;
inline constexpr size_t kMaxGroundSamples = 32;
inline constexpr const char* kShelfFilename = "saved_roads.sdshelf";

inline void ClearRoughStage(stake::Feature& feature) { feature.rough = false; }

// Strictly validate a site slug before constructing any path under site_data\.
// Disallows empty, unknown ("site"), path separators, drive letters, "..",
// whitespace, and non-ASCII/control characters.
inline bool ValidSiteSlug(std::string_view slug) {
    if (slug.empty() || slug == "site" || slug.size() > 128) return false;
    if (slug.find("..") != std::string_view::npos) return false;
    for (unsigned char c : slug) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

inline std::string ShelfPath(const std::string& sitesDir, const std::string& siteSlug) {
    if (sitesDir.empty() || !ValidSiteSlug(siteSlug)) return {};
    return sitesDir + "\\" + siteSlug + "\\" + kShelfFilename;
}

enum class SourceKind : unsigned {
    Project = 0,     // Captured from S&D points
    GameStakes = 1,  // Captured from Game stakes
};

struct GroundSample {
    double x = 0, z = 0, g = 0;
    bool operator==(const GroundSample&) const = default;
};

struct SavedRoad {
    uint64_t id = 0;
    std::string name;
    int64_t savedAt = 0;            // Unix seconds (0 if unknown)
    SourceKind source = SourceKind::Project;
    std::string originSite;         // Validated site slug
    std::string originSave;         // Save slug at capture time, required for Update
    uint32_t originElementId = 0;   // S&D elementId at capture (0 for Game stakes)
    int originArea = -1;            // Original display slot or 0..7 game colour
    stake::ShareMap map;            // Terrain grid metadata when known
    std::vector<GroundSample> groundSamples;
    bool hadJunctions = false;      // True if forks or pad joins were detached on save
    bool closed = false;
    size_t pointCount = 0;
    double lengthM = 0;
    double crownPct = 0;
    double maxBankPct = 0;
    bool hasCustomWidths = false;
    bool hasLegFalls = false;
    uint64_t geometryHash = 0;      // Canonical geometry/design hash (ignores ID/slot/name/rough)
    std::string encodedProject;     // Validated 1-road independent::Encode(...) payload
};

struct Shelf {
    uint64_t nextId = 1;
    std::vector<SavedRoad> saved;   // Explicit user-saved roads (newest or insertion order, capped at kMaxSaved)
    std::vector<SavedRoad> recent;  // Bounded Recently cleared recovery ring (newest first, capped at kMaxRecent)
};

// Metadata supplied by the caller when capturing a live road.
struct CaptureMeta {
    std::string siteSlug;
    std::string saveSlug;
    std::string customName;         // Optional override; falls back to road name / code / colour
    int64_t nowUnix = 0;
    stake::ShareMap map;
    std::function<bool(double, double, double*)> ground; // Optional (x, z, &g) sampler for TerrainFit
};

// ------------------------------------------------------------------ canonical hashing & geometry helpers

namespace detail {

inline void HashBytes(uint64_t& h, const void* data, size_t n) {
    const auto* p = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < n; ++i) {
        h ^= p[i];
        h *= 1099511628211ull;
    }
}

inline void HashU64(uint64_t& h, uint64_t v) { HashBytes(h, &v, sizeof v); }
inline void HashI64(uint64_t& h, int64_t v) { HashBytes(h, &v, sizeof v); }

// Quantize doubles to 1e-5 (0.01 mm / 0.00001%) with -0.0 normalized to +0.0
// so minor floating-point formatting noise never causes false "Changed" alerts.
inline void HashQuant(uint64_t& h, double v, double scale = 1e5) {
    if (!std::isfinite(v)) { HashI64(h, (std::numeric_limits<int64_t>::min)()); return; }
    double q = std::round(v * scale);
    if (q == 0.0) q = 0.0;
    HashI64(h, static_cast<int64_t>(q));
}

inline double RoadLength(const stake::Feature& f) {
    if (f.pts.size() < 2) return 0;
    double total = 0;
    for (size_t i = 1; i < f.pts.size(); ++i)
        total += std::hypot(f.pts[i].x - f.pts[i - 1].x, f.pts[i].z - f.pts[i - 1].z);
    if (f.closed && f.pts.size() >= 3)
        total += std::hypot(f.pts.front().x - f.pts.back().x, f.pts.front().z - f.pts.back().z);
    return total;
}

inline std::vector<GroundSample> SampleGround(const stake::Feature& f,
                                              const std::function<bool(double, double, double*)>& ground) {
    std::vector<GroundSample> out;
    if (!ground || f.pts.empty()) return out;
    const size_t n = f.pts.size();
    const size_t step = n > kMaxGroundSamples ? (n + kMaxGroundSamples - 1) / kMaxGroundSamples : 1;
    for (size_t i = 0; i < n && out.size() < kMaxGroundSamples; i += step) {
        double g = 0;
        if (ground(f.pts[i].x, f.pts[i].z, &g) && std::isfinite(g) && std::fabs(g) < 1e4)
            out.push_back({f.pts[i].x, f.pts[i].z, g});
    }
    return out;
}

inline std::string LowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) out += persave::LowerAscii(c);
    return out;
}

inline bool ValidSlugToken(std::string_view s) {
    if (s.empty() || s.size() > 160) return false;
    for (unsigned char c : s) {
        if (c < 33 || c >= 127 || c == '\\' || c == '/') return false;
    }
    return true;
}

inline bool ValidateSingleRoadProject(const independent::Project& p, std::string* error = nullptr) {
    auto fail = [&](const char* why) { if (error) *error = why; return false; };
    if (!independent::Validate(p, error)) return false;
    if (p.features.size() != 1) return fail("Saved road must contain exactly one road");
    const auto& f = p.features.front();
    if (f.pad || f.shapedPad) return fail("Saved roads store road alignments only, not pads");
    if (f.area != 0) return fail("Non-canonical saved road slot");
    if (f.pts.size() < 2) return fail("A saved road needs at least two points");
    if (!p.forks.empty() || !p.pads.empty() || !p.locks.empty())
        return fail("Saved roads cannot store cross-element forks, pad joins or locks");
    return true;
}

} // namespace detail

// Canonical geometry/design hash of a single road. Ignores elementId, slot,
// name, displayColour and rough stage so restored roads match their shelf entry.
inline uint64_t GeometryHash(const stake::Feature& f, const bank::RoadWidths& widths,
                             const std::vector<stretches::Stretch>& ramps = {}) {
    uint64_t h = 14695981039346656037ull;
    detail::HashU64(h, 0x524F414430303031ull); // "ROAD0001"
    detail::HashU64(h, f.closed ? 1u : 0u);
    detail::HashQuant(h, f.crown);
    detail::HashU64(h, f.pts.size());
    for (const auto& q : f.pts) {
        detail::HashQuant(h, q.x);
        detail::HashQuant(h, q.z);
        detail::HashQuant(h, q.y);
        detail::HashQuant(h, q.r);
        detail::HashQuant(h, q.b);
        detail::HashQuant(h, q.grade);
        detail::HashQuant(h, q.gradeRadius);
    }
    // Whole-road default width (0 = unset / use mod default)
    const double baseW = bank::LegWidth(widths, f.area, 0, 0, bank::RoadDefaultWidth(widths, f, 0.0));
    detail::HashQuant(h, baseW);
    // Per-leg widths and crossfalls in travel order (independent of point IDs)
    const size_t legs = f.pts.size() >= 2 ? (f.closed ? f.pts.size() : f.pts.size() - 1) : 0;
    detail::HashU64(h, legs);
    for (size_t i = 0; i < legs; ++i) {
        const uint32_t a = f.pts[i].id;
        const uint32_t b = f.pts[(i + 1) % f.pts.size()].id;
        const auto w = (a && b) ? bank::LegSides(widths, f.area, a, b, 0.0) : bank::Width{};
        detail::HashQuant(h, w.total);
        detail::HashQuant(h, w.shift);
        const auto fall = (a && b) ? stake::LegFall(f.falls, a, b) : stake::Fall{};
        detail::HashU64(h, static_cast<uint64_t>(fall.mode));
        detail::HashQuant(h, fall.pct);
        // Only a chosen taper counts, so roads saved before tapers keep their hash.
        if (const double m = (a && b) ? stake::LegTaper(f.tapers, a, b) : 0; m != 0) {
            detail::HashU64(h, 0x5441504552ull); // "TAPER"
            detail::HashQuant(h, m);
        }
    }
    // Saved ramps attached to this road (coordinates & grade, independent of IDs)
    detail::HashU64(h, ramps.size());
    for (const auto& r : ramps) {
        detail::HashQuant(h, r.gradePct);
        detail::HashU64(h, r.edited ? 1u : 0u);
        detail::HashU64(h, r.points.size());
        for (const auto& q : r.points) {
            detail::HashQuant(h, q.x);
            detail::HashQuant(h, q.z);
            detail::HashQuant(h, q.y);
        }
    }
    return h;
}

inline uint64_t GeometryHash(const independent::Project& singleRoad) {
    if (singleRoad.features.empty()) return 0;
    return GeometryHash(singleRoad.features.front(), singleRoad.widths, singleRoad.ramps);
}

// Decode a SavedRoad's embedded single-road project and validate all invariants.
inline bool DecodeRoad(const SavedRoad& entry, independent::Project& out, std::string& error) {
    error.clear();
    independent::Project decoded;
    if (entry.encodedProject.empty()) {
        error = "Saved road has no design data.";
        return false;
    }
    if (!independent::Decode(entry.encodedProject, &decoded, &error)) return false;
    if (!detail::ValidateSingleRoadProject(decoded, &error)) return false;
    ClearRoughStage(decoded.features.front());
    out = std::move(decoded);
    return true;
}

// ------------------------------------------------------------------ capture from S&D points or Game stakes

inline void PopulateSummary(SavedRoad& out, const independent::Project& singleRoad) {
    const auto& f = singleRoad.features.front();
    out.closed = f.closed;
    out.pointCount = f.pts.size();
    out.lengthM = detail::RoadLength(f);
    out.crownPct = f.crown;
    double maxBank = 0;
    for (const auto& q : f.pts) if (q.b > maxBank) maxBank = q.b;
    out.maxBankPct = maxBank;
    out.hasCustomWidths = !singleRoad.widths.empty();
    out.hasLegFalls = !f.falls.empty();
    out.geometryHash = GeometryHash(singleRoad);
}

// Extract one road element from an S&D project into a self-contained finished SavedRoad.
// Preserves coordinates, point order, loop, bend radii, banks, grade breaks, whole-road
// and per-leg asymmetric widths, crown, per-leg crossfalls, saved ramps, and display colour.
// Detaches forks/pad joins cleanly and records hadJunctions. Never modifies the source project.
inline bool CaptureFromProject(const independent::Project& project, uint32_t elementId,
                               const CaptureMeta& meta, SavedRoad& out, std::string& error) {
    error.clear();
    if (!ValidSiteSlug(meta.siteSlug)) {
        error = "Waiting for the game to identify the site before saving a road.";
        return false;
    }
    const stake::Feature* src = nullptr;
    for (const auto& f : project.features) {
        if (f.elementId == elementId) { src = &f; break; }
    }
    if (!src) { error = "Select a road to save."; return false; }
    if (src->pad || src->shapedPad) { error = "Only roads can be saved to Saved roads."; return false; }
    if (src->pts.size() < 2) { error = "A saved road needs at least two points."; return false; }

    independent::Project single;
    auto& dst = single.Create(0, false);
    dst.closed = src->closed;
    dst.displayColour = src->displayColour;
    dst.crown = src->crown;
    ClearRoughStage(dst);

    std::string chosenName = design_names::Clean(meta.customName);
    if (chosenName.empty()) chosenName = design_names::Clean(src->name);
    if (chosenName.empty()) chosenName = src->Code().empty() ? "Road" : src->Code();
    dst.name = chosenName;

    std::map<uint32_t, uint32_t> idMap;
    std::set<uint32_t> oldIds;
    dst.pts.reserve(src->pts.size());
    for (const auto& p : src->pts) {
        stake::P copy = p;
        copy.id = single.nextId++;
        copy.n = 0;
        copy.idx = -1;
        copy.projectedHalf = 0;
        copy.projectedShift = 0;
        idMap[p.id] = copy.id;
        oldIds.insert(p.id);
        dst.pts.push_back(copy);
    }

    // Remap per-leg straight crossfalls preserving physical direction across ID remaps.
    if (!src->falls.empty()) {
        independent::ForLegs(*src, [&](uint32_t a, uint32_t b) {
            const auto fall = stake::LegFall(src->falls, a, b);
            if (fall.mode != stake::FallMode::Automatic) {
                stake::SetFall(dst.falls, idMap.at(a), idMap.at(b), fall);
            }
        });
    }

    if (!src->tapers.empty()) independent::ForLegs(*src, [&](uint32_t a, uint32_t b) {
        stake::SetTaper(dst.tapers, idMap.at(a), idMap.at(b), stake::LegTaper(src->tapers, a, b));
    });

    // Remap whole-road default width and per-leg widths (preserving asymmetric shift direction).
    if (!project.widths.empty()) {
        const auto baseIt = project.widths.find(bank::RoadWidthKey(src->area, 0, 0));
        if (baseIt != project.widths.end()) {
            single.widths[bank::RoadWidthKey(0, 0, 0)] = baseIt->second;
        }
        independent::ForLegs(*src, [&](uint32_t a, uint32_t b) {
            const auto key = bank::RoadWidthKey(src->area, a, b);
            if (project.widths.contains(key)) {
                const auto sides = bank::LegSides(project.widths, src->area, a, b, 0.0);
                bank::SetLegWidth(single.widths, 0, idMap.at(a), idMap.at(b), sides);
            }
        });
    }

    // Remap saved ramps that belong exclusively to this road.
    for (const auto& ramp : project.ramps) {
        if (ramp.area != src->area) continue;
        bool allInRoad = !ramp.points.empty();
        for (const auto& rp : ramp.points) {
            if (!idMap.contains(rp.id)) { allInRoad = false; break; }
        }
        if (!allInRoad) continue;
        stretches::Stretch copy = ramp;
        copy.area = 0;
        copy.fromId = idMap.at(ramp.fromId);
        copy.toId = idMap.at(ramp.toId);
        for (auto& rp : copy.points) rp.id = idMap.at(rp.id);
        single.ramps.push_back(std::move(copy));
    }
    independent::RefreshRamps(single);

    // Note detached forks or pad transitions without importing external elements.
    bool hadJunctions = false;
    for (const auto& lk : project.forks) {
        if (oldIds.contains(lk.main) || oldIds.contains(lk.tip)) { hadJunctions = true; break; }
    }
    if (!hadJunctions) {
        for (const auto& lk : project.pads) {
            if (oldIds.contains(lk.tip)) { hadJunctions = true; break; }
        }
    }

    if (!detail::ValidateSingleRoadProject(single, &error)) return false;
    const std::string encoded = independent::Encode(single);
    if (encoded.empty()) { error = "Could not encode the selected road."; return false; }

    SavedRoad entry;
    entry.name = chosenName;
    entry.savedAt = meta.nowUnix;
    entry.source = SourceKind::Project;
    entry.originSite = meta.siteSlug;
    entry.originSave = meta.saveSlug;
    entry.originElementId = src->elementId;
    entry.originArea = src->area;
    entry.map = meta.map;
    entry.groundSamples = detail::SampleGround(dst, meta.ground);
    entry.hadJunctions = hadJunctions;
    entry.encodedProject = encoded;
    PopulateSummary(entry, single);
    out = std::move(entry);
    return true;
}

// Extract one road feature from live Game stakes into a self-contained finished SavedRoad.
// Caller supplies the live road Feature (with chosen radii/banks/grade overrides populated on
// each point P, matching LiveShare()), the active g_roadWidths map, and optional colour name.
inline bool CaptureFromNative(const stake::Feature& road, const bank::RoadWidths& nativeWidths,
                              const std::string& colourName, const CaptureMeta& meta,
                              SavedRoad& out, std::string& error) {
    error.clear();
    if (!ValidSiteSlug(meta.siteSlug)) {
        error = "Waiting for the game to identify the site before saving a road.";
        return false;
    }
    if (road.pad || road.shapedPad || road.unlinked) {
        error = "Only connected roads can be saved to Saved roads.";
        return false;
    }
    if (road.area < 0 || road.area >= 8) {
        error = "Choose a live Game stakes road to save.";
        return false;
    }
    if (road.pts.size() < 2) {
        error = "A saved road needs at least two points.";
        return false;
    }

    independent::Project single;
    auto& dst = single.Create(0, false);
    dst.closed = road.closed && road.pts.size() >= 3;
    dst.crown = road.crown;
    ClearRoughStage(dst);

    std::string chosenName = design_names::Clean(meta.customName);
    if (chosenName.empty()) chosenName = design_names::Clean(colourName);
    if (chosenName.empty()) chosenName = std::string(stake::kStickCol[road.area]) + " road";
    dst.name = chosenName;

    std::map<uint32_t, uint32_t> idMap;
    dst.pts.reserve(road.pts.size());
    for (const auto& p : road.pts) {
        stake::P copy{};
        copy.x = p.x;
        copy.z = p.z;
        copy.y = p.y;
        copy.r = (std::isfinite(p.r) && p.r > 0) ? p.r : 0;
        copy.b = (std::isfinite(p.b) && p.b >= 0) ? std::clamp(p.b, 0.0, bank::kMaxBankPct) : -1;
        copy.grade = (std::isfinite(p.grade) && p.grade >= 0) ? p.grade : -1;
        copy.gradeRadius = (std::isfinite(p.gradeRadius) && p.gradeRadius >= 0) ? p.gradeRadius : -1;
        copy.id = single.nextId++;
        if (p.id) idMap[p.id] = copy.id;
        dst.pts.push_back(copy);
    }

    // Preserve any per-leg crossfalls if attached to the feature.
    if (!road.falls.empty()) {
        for (size_t i = 0; i < road.pts.size(); ++i) {
            const size_t next = i + 1;
            if (next >= road.pts.size() && !dst.closed) break;
            const auto& pa = road.pts[i];
            const auto& pb = road.pts[next % road.pts.size()];
            if (!pa.id || !pb.id) continue;
            const auto fall = stake::LegFall(road.falls, pa.id, pb.id);
            if (fall.mode != stake::FallMode::Automatic) {
                stake::SetFall(dst.falls, dst.pts[i].id, dst.pts[next % dst.pts.size()].id, fall);
            }
        }
    }

    // Preserve Game stakes whole-road default width and per-leg (including uneven-side) widths.
    if (!nativeWidths.empty()) {
        const double defW = bank::RoadDefaultWidth(nativeWidths, road, 0.0);
        if (defW >= settings_spec::kMinRoadWidthM && defW <= settings_spec::kMaxRoadWidthM) {
            single.widths[bank::RoadWidthKey(0, 0, 0)] = bank::Width{defW, 0.0};
        }
        const size_t legs = dst.closed ? road.pts.size() : road.pts.size() - 1;
        for (size_t i = 0; i < legs; ++i) {
            const uint32_t oldA = road.pts[i].id;
            const uint32_t oldB = road.pts[(i + 1) % road.pts.size()].id;
            if (!oldA || !oldB || oldA == oldB) continue;
            if (!nativeWidths.contains(bank::RoadWidthKey(road.area, oldA, oldB))) continue;
            const auto sides = bank::LegSides(nativeWidths, road.area, oldA, oldB, 0.0);
            if (sides.total >= settings_spec::kMinRoadWidthM && sides.total <= settings_spec::kMaxRoadWidthM &&
                bank::ValidSides(sides)) {
                bank::SetLegWidth(single.widths, 0, dst.pts[i].id, dst.pts[(i + 1) % dst.pts.size()].id, sides);
            }
        }
    }

    if (!detail::ValidateSingleRoadProject(single, &error)) return false;
    const std::string encoded = independent::Encode(single);
    if (encoded.empty()) { error = "Could not encode the selected Game stakes road."; return false; }

    SavedRoad entry;
    entry.name = chosenName;
    entry.savedAt = meta.nowUnix;
    entry.source = SourceKind::GameStakes;
    entry.originSite = meta.siteSlug;
    entry.originSave = meta.saveSlug;
    entry.originElementId = 0;
    entry.originArea = road.area;
    entry.map = meta.map;
    entry.groundSamples = detail::SampleGround(dst, meta.ground);
    entry.hadJunctions = (road.tieStartId != 0 || road.tieEndId != 0);
    entry.encodedProject = encoded;
    PopulateSummary(entry, single);
    out = std::move(entry);
    return true;
}

// ------------------------------------------------------------------ shelf management (bounded, collision-safe)

inline const SavedRoad* FindSavedById(const Shelf& shelf, uint64_t id) {
    for (const auto& r : shelf.saved) if (r.id == id) return &r;
    return nullptr;
}
inline SavedRoad* FindSavedById(Shelf& shelf, uint64_t id) {
    for (auto& r : shelf.saved) if (r.id == id) return &r;
    return nullptr;
}
inline const SavedRoad* FindRecentById(const Shelf& shelf, uint64_t id) {
    for (const auto& r : shelf.recent) if (r.id == id) return &r;
    return nullptr;
}
inline const SavedRoad* FindAnyById(const Shelf& shelf, uint64_t id, bool* isRecent = nullptr) {
    if (const auto* r = FindSavedById(shelf, id)) { if (isRecent) *isRecent = false; return r; }
    if (const auto* r = FindRecentById(shelf, id)) { if (isRecent) *isRecent = true; return r; }
    return nullptr;
}

inline const SavedRoad* FindSavedByName(const Shelf& shelf, std::string_view name) {
    const std::string want = detail::LowerAscii(design_names::Clean(std::string(name)));
    if (want.empty()) return nullptr;
    for (const auto& r : shelf.saved) {
        if (detail::LowerAscii(r.name) == want) return &r;
    }
    return nullptr;
}

// Generate a collision-free name ("North haul 2", "North haul 3", ...) within design_names::kMaxBytes.
inline std::string UniqueName(const Shelf& shelf, const std::string& base) {
    std::string clean = design_names::Clean(base);
    if (clean.empty()) clean = "Road";
    if (!FindSavedByName(shelf, clean)) return clean;
    for (int n = 2; n < 1000; ++n) {
        const std::string suffix = " " + std::to_string(n);
        std::string stem = clean;
        if (stem.size() + suffix.size() > design_names::kMaxBytes) {
            size_t cut = design_names::kMaxBytes - suffix.size();
            while (cut > 0 && ((unsigned char)stem[cut] & 0xC0) == 0x80) --cut;
            stem.resize(cut);
            while (!stem.empty() && stem.back() == ' ') stem.pop_back();
        }
        std::string candidate = design_names::Clean(stem + suffix);
        if (!candidate.empty() && !FindSavedByName(shelf, candidate)) return candidate;
    }
    return clean;
}

namespace detail {
inline bool SamePlanAlignment(const stake::Feature& a, const stake::Feature& b, double xyTol) {
    if (a.pts.size() != b.pts.size() || a.pts.empty()) return false;
    const size_t n = a.pts.size();
    auto forward = [&]() {
        for (size_t i = 0; i < n; ++i)
            if (std::hypot(a.pts[i].x - b.pts[i].x, a.pts[i].z - b.pts[i].z) > xyTol) return false;
        return true;
    };
    if (forward()) return true;
    for (size_t i = 0; i < n; ++i)
        if (std::hypot(a.pts[i].x - b.pts[n - 1 - i].x, a.pts[i].z - b.pts[n - 1 - i].z) > xyTol) return false;
    return true;
}

} // namespace detail

// The shelf spans saves. A live match can offer Find across saves, but Update
// requires the same known save, source and plan. Never pick by list order.
struct UpdateTarget {
    uint64_t id = 0, previousHash = 0, liveHash = 0;
    std::string site, save, previousName;
    SourceKind source = SourceKind::Project;
    uint32_t element = 0;
    int area = -1;
    bool operator==(const UpdateTarget&) const = default;
};

inline UpdateTarget PlanUpdate(const Shelf& shelf, const SavedRoad& live) {
    if (live.originSave.empty() || !ValidSiteSlug(live.originSite)) return {};
    independent::Project after;
    std::string error;
    if (!DecodeRoad(live,after,error)) return {};
    const auto hash = GeometryHash(after);
    const SavedRoad* best = nullptr;
    int priority = 0;
    for (const auto& saved : shelf.saved) {
        if (saved.originSite != live.originSite || saved.originSave != live.originSave ||
            saved.source != live.source) continue;
        independent::Project before;
        if (!DecodeRoad(saved,before,error) ||
            !detail::SamePlanAlignment(before.features.front(),after.features.front(),.05)) continue;
        const int rank = saved.geometryHash == hash ? 2 : 1;
        if (rank == priority) best = nullptr; // two equally good versions need a new named entry
        if (rank > priority) { best = &saved; priority = rank; }
    }
    if (!best) return {};
    return {best->id,best->geometryHash,hash,live.originSite,live.originSave,best->name,
            live.source,live.originElementId,live.originArea};
}

struct UpdateConfirmation {
    UpdateTarget target;
    std::string name;
    double until = 0;
    bool confirmed = false;
    bool Armed(const UpdateTarget& current, const std::string& desired, double now) const {
        return current.id && target == current && name == desired && now < until;
    }
    bool Click(const UpdateTarget& current, const std::string& desired, double now) {
        if (Armed(current,desired,now)) { confirmed = true; return true; }
        *this = {current,desired,now+4.,false};
        return false;
    }
};

// Add a new saved road or explicitly update an existing saved entry by ID.
// Never silently overwrites a different entry that happens to share a name.
inline bool SaveToShelf(Shelf& shelf, SavedRoad entry, uint64_t updateId,
                        uint64_t& outId, std::string& error,
                        const UpdateConfirmation* review = nullptr, double now = 0) {
    error.clear();
    entry.name = design_names::Clean(entry.name);
    if (entry.name.empty()) { error = "Enter a name for the saved road."; return false; }
    independent::Project check;
    if (!DecodeRoad(entry, check, error)) return false;

    if (updateId != 0) {
        // Recompute against the freshly captured selection, not the last frame.
        if (!review || !review->confirmed || review->target.id != updateId ||
            !review->Armed(PlanUpdate(shelf,entry),entry.name,now)) {
            error = "Saved road or selection changed. Review the named entry again.";
            return false;
        }
        auto* existing = FindSavedById(shelf, updateId);
        if (!existing) { error = "That saved road is no longer on the shelf."; return false; }
        if (const auto* clash = FindSavedByName(shelf, entry.name); clash && clash->id != updateId) {
            error = "Another saved road already uses that name. Choose another name.";
            return false;
        }
        entry.id = updateId;
        *existing = std::move(entry);
        outId = updateId;
        return true;
    }

    if (FindSavedByName(shelf, entry.name)) {
        error = "A saved road with that name already exists. Use Update or choose a new name.";
        return false;
    }
    if (shelf.saved.size() >= kMaxSaved) {
        error = "Saved roads shelf is full (64 roads). Remove an older entry first.";
        return false;
    }
    if (!shelf.nextId) shelf.nextId = 1;
    entry.id = shelf.nextId++;
    outId = entry.id;
    shelf.saved.insert(shelf.saved.begin(), std::move(entry));
    return true;
}

// The writer only sees an accepted action. Restore the in-memory state
// if publication of the atomic shelf file fails.
template<class Write>
inline bool SaveReviewed(Shelf& shelf, SavedRoad entry, uint64_t updateId,
                         const UpdateConfirmation& review, double now,
                         std::string& error, Write persist) {
    Shelf candidate = shelf;
    uint64_t id = 0;
    if (!SaveToShelf(candidate,std::move(entry),updateId,id,error,&review,now)) return false;
    std::swap(candidate,shelf);
    if (persist(error)) return true;
    std::swap(candidate,shelf);
    return false;
}

inline bool RemoveFromShelf(Shelf& shelf, uint64_t id, bool fromRecent = false) {
    auto& list = fromRecent ? shelf.recent : shelf.saved;
    const size_t before = list.size();
    std::erase_if(list, [&](const SavedRoad& r) { return r.id == id; });
    return list.size() != before;
}

// Record a road that was just cleared by S&D into the bounded Recently cleared ring.
// Deduplicates by geometryHash (moving an identical cleared road to the front) and
// bounds the list to kMaxRecent. Returns the recorded ID, or zero on rejection.
inline uint64_t RecordCleared(Shelf& shelf, SavedRoad entry) {
    independent::Project check;
    std::string ignored;
    if (!DecodeRoad(entry, check, ignored)) return 0;
    // If an identical road is already in Recently cleared, refresh its timestamp and move to front.
    for (auto it = shelf.recent.begin(); it != shelf.recent.end(); ++it) {
        if (it->geometryHash == entry.geometryHash && it->originSite == entry.originSite) {
            entry.id = it->id;
            shelf.recent.erase(it);
            shelf.recent.insert(shelf.recent.begin(), std::move(entry));
            return shelf.recent.front().id;
        }
    }
    if (!shelf.nextId) shelf.nextId = 1;
    entry.id = shelf.nextId++;
    shelf.recent.insert(shelf.recent.begin(), std::move(entry));
    if (shelf.recent.size() > kMaxRecent) shelf.recent.resize(kMaxRecent);
    return shelf.recent.front().id;
}

// Count only distinct entries from this operation that survive the cap.
// Roll back the in-memory ring if the existing guarded writer refuses publication.
template<class Write>
inline size_t KeepClearedRoads(Shelf& shelf, std::vector<SavedRoad> entries,
                              bool& writeFailed, Write persist) {
    Shelf candidate;
    candidate.nextId = shelf.nextId;
    candidate.recent = shelf.recent;
    std::set<uint64_t> recorded;
    for (auto& entry : entries)
        if (const auto id = RecordCleared(candidate, std::move(entry))) recorded.insert(id);
    writeFailed = false;
    if (recorded.empty()) return 0;
    const auto kept = std::count_if(candidate.recent.begin(), candidate.recent.end(),
        [&](const auto& road) { return recorded.count(road.id) != 0; });
    std::swap(shelf.nextId, candidate.nextId);
    shelf.recent.swap(candidate.recent);
    std::string error;
    if (persist(error)) return kept;
    std::swap(shelf.nextId, candidate.nextId);
    shelf.recent.swap(candidate.recent);
    writeFailed = true;
    return 0;
}

inline bool ClearedNativeColour(const SavedRoad& road, std::string_view site,
                                std::string_view save, unsigned completeMask, unsigned occupiedMask) {
    if (road.originSite != site || road.originSave != save || road.originArea < 0 || road.originArea >= 8)
        return false;
    const unsigned bit = 1u << road.originArea;
    return (completeMask & bit) && !(occupiedMask & bit);
}

// Promote a Recently cleared entry to the permanent Saved roads list with a safe unique name.
inline bool PromoteRecent(Shelf& shelf, uint64_t recentId, const std::string& preferredName,
                          uint64_t& outSavedId, std::string& error) {
    error.clear();
    const auto* rec = FindRecentById(shelf, recentId);
    if (!rec) { error = "That cleared road is no longer available."; return false; }
    SavedRoad copy = *rec;
    copy.name = preferredName.empty() ? UniqueName(shelf, copy.name) : design_names::Clean(preferredName);
    if (!SaveToShelf(shelf, std::move(copy), 0, outSavedId, error)) return false;
    RemoveFromShelf(shelf, recentId, true);
    return true;
}

// ------------------------------------------------------------------ serialization (atomic, strict)

inline std::string EncodeShelf(const Shelf& shelf) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10);
    out << "SDSHELF " << kShelfVersion << ' ' << shelf.nextId << ' '
        << shelf.saved.size() << ' ' << shelf.recent.size() << '\n';

    auto writeEntry = [&](const char* kindTag, const SavedRoad& r) -> bool {
        if (!r.id || r.id >= shelf.nextId || !ValidSiteSlug(r.originSite)) return false;
        if (r.name.empty() || r.name.find_first_of("\r\n\0", 0, 3) != std::string::npos) return false;
        independent::Project check;
        std::string err;
        if (!DecodeRoad(r, check, err)) return false;
        const std::string canonical = independent::Encode(check);
        if (canonical.empty() || canonical.size() > (2u << 20)) return false;
        const std::string saveTok = r.originSave.empty() ? "-" : r.originSave;
        if (!detail::ValidSlugToken(saveTok)) return false;

        out << kindTag << ' ' << r.id << ' ' << r.savedAt << ' ' << unsigned(r.source) << ' '
            << r.originSite << ' ' << saveTok << ' ' << r.originElementId << ' ' << r.originArea << ' '
            << (r.hadJunctions ? 1 : 0) << ' ' << std::quoted(r.name) << '\n';
        if (r.map.Known()) {
            out << "map " << r.map.w << ' ' << r.map.h << ' ' << r.map.ox << ' '
                << r.map.oz << ' ' << r.map.cell << '\n';
        } else {
            out << "map 0 0 0 0 0\n";
        }
        const size_t sampleCount = std::min(r.groundSamples.size(), kMaxGroundSamples);
        out << "ground " << sampleCount << '\n';
        for (size_t i = 0; i < sampleCount; ++i) {
            const auto& s = r.groundSamples[i];
            out << "gs " << s.x << ' ' << s.z << ' ' << s.g << '\n';
        }
        out << "road_begin\n";
        out << canonical;
        if (canonical.back() != '\n') out << '\n';
        out << "road_end\n";
        return true;
    };

    for (const auto& r : shelf.saved) if (!writeEntry("saved", r)) return {};
    for (const auto& r : shelf.recent) if (!writeEntry("recent", r)) return {};
    out << "end\n";
    return out.str();
}

inline bool DecodeShelf(const std::string& text, Shelf* out, std::string* error = nullptr) {
    auto fail = [&](const char* why) { if (error) *error = why; return false; };
    if (!out) return fail("Missing shelf destination");
    std::istringstream in(text);
    in.imbue(std::locale::classic());

    std::string tag;
    unsigned version = 0;
    uint64_t nextId = 0;
    size_t savedCount = 0, recentCount = 0;
    if (!(in >> tag) || tag != "SDSHELF" || !independent::Number(in, version) ||
        version < 1 || version > kShelfVersion ||
        !independent::Number(in, nextId) || !nextId ||
        !independent::Number(in, savedCount) || savedCount > kMaxSaved ||
        !independent::Number(in, recentCount) || recentCount > kMaxRecent) {
        return fail("Invalid saved roads header or unsupported version");
    }

    Shelf parsed;
    parsed.nextId = nextId;
    std::set<uint64_t> seenIds;
    std::set<std::string> seenSavedNames;

    auto readEntry = [&](const char* expectedTag, bool isSaved, std::vector<SavedRoad>& dest) -> bool {
        SavedRoad r;
        unsigned srcKind = 0, hadJunc = 0;
        std::string saveTok;
        if (!(in >> tag) || tag != expectedTag ||
            !independent::Number(in, r.id) || !r.id || r.id >= nextId || !seenIds.insert(r.id).second ||
            !independent::Number(in, r.savedAt) ||
            !independent::Number(in, srcKind) || srcKind > unsigned(SourceKind::GameStakes) ||
            !(in >> r.originSite) || !ValidSiteSlug(r.originSite) ||
            !(in >> saveTok) || !detail::ValidSlugToken(saveTok) ||
            !independent::Number(in, r.originElementId) ||
            !independent::Number(in, r.originArea) || r.originArea < -1 ||
            !independent::Number(in, hadJunc) || hadJunc > 1 ||
            !(in >> std::ws) || in.peek() != '"' || !(in >> std::quoted(r.name))) {
            return fail("Invalid saved road record header");
        }
        r.source = SourceKind(srcKind);
        r.originSave = (saveTok == "-") ? std::string{} : saveTok;
        r.hadJunctions = hadJunc != 0;
        r.name = design_names::Clean(r.name);
        if (r.name.empty()) return fail("Saved road has an empty name");
        if (isSaved && !seenSavedNames.insert(detail::LowerAscii(r.name)).second)
            return fail("Duplicate saved road name in shelf");

        if (!(in >> tag) || tag != "map" ||
            !independent::Number(in, r.map.w) || !independent::Number(in, r.map.h) ||
            !independent::Number(in, r.map.ox) || !independent::Number(in, r.map.oz) ||
            !independent::Number(in, r.map.cell)) {
            return fail("Invalid saved road map metadata");
        }
        if (r.map.w < 0 || r.map.h < 0 || r.map.w >= 1000000 || r.map.h >= 1000000 ||
            !std::isfinite(r.map.cell) || r.map.cell < 0) {
            return fail("Out-of-range saved road map metadata");
        }

        size_t sampleCount = 0;
        if (!(in >> tag) || tag != "ground" || !independent::Number(in, sampleCount) ||
            sampleCount > kMaxGroundSamples) {
            return fail("Invalid saved road ground sample count");
        }
        for (size_t i = 0; i < sampleCount; ++i) {
            GroundSample gs;
            if (!(in >> tag) || tag != "gs" ||
                !independent::Number(in, gs.x) || !independent::Number(in, gs.z) || !independent::Number(in, gs.g) ||
                !std::isfinite(gs.x) || !std::isfinite(gs.z) || !std::isfinite(gs.g) ||
                std::fabs(gs.x) > 1e5 || std::fabs(gs.z) > 1e5 || std::fabs(gs.g) > 1e4) {
                return fail("Invalid saved road ground sample");
            }
            r.groundSamples.push_back(gs);
        }

        if (!(in >> tag) || tag != "road_begin") {
            return fail("Invalid saved road payload header");
        }
        std::string rest;
        std::getline(in, rest);
        if (!rest.empty() && rest.back() == '\r') rest.pop_back();
        if (!rest.empty()) return fail("Unexpected tokens after road_begin");

        std::string payload;
        bool closedBlock = false;
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line == "road_end") { closedBlock = true; break; }
            if (payload.size() + line.size() + 1 > (2u << 20))
                return fail("Saved road payload exceeds size limit");
            payload += line;
            payload += '\n';
        }
        if (!closedBlock || payload.empty()) return fail("Truncated or missing road_end marker");

        independent::Project decoded;
        std::string decErr;
        r.encodedProject = std::move(payload);
        if (!DecodeRoad(r, decoded, decErr)) {
            if (error) *error = decErr;
            return false;
        }
        PopulateSummary(r, decoded);
        dest.push_back(std::move(r));
        return true;
    };

    for (size_t i = 0; i < savedCount; ++i) if (!readEntry("saved", true, parsed.saved)) return false;
    for (size_t i = 0; i < recentCount; ++i) if (!readEntry("recent", false, parsed.recent)) return false;
    if (!(in >> tag) || tag != "end" || (in >> tag))
        return fail("Missing shelf end marker or unexpected trailing data");

    *out = std::move(parsed);
    return true;
}

// ------------------------------------------------------------------ terrain check & live matching

template <class GroundFn>
inline stake::Fit CheckTerrain(const SavedRoad& entry, const stake::ShareMap& here, GroundFn&& ground) {
    stake::Share synthetic;
    synthetic.map = entry.map;
    if (!entry.groundSamples.empty()) {
        for (const auto& s : entry.groundSamples) {
            stake::ShareStick k;
            k.x = s.x; k.z = s.z; k.y = 0; k.g = s.g; k.road = true;
            synthetic.sticks.push_back(k);
        }
    } else {
        independent::Project p;
        std::string err;
        if (DecodeRoad(entry, p, err)) {
            for (const auto& q : p.features.front().pts) {
                stake::ShareStick k;
                k.x = q.x; k.z = q.z; k.y = q.y; k.road = true;
                synthetic.sticks.push_back(k);
            }
        }
    }
    return stake::TerrainFit(synthetic, here, std::forward<GroundFn>(ground));
}

enum class LiveStatus {
    Missing,    // Not found in the active design (safe to restore)
    Exact,      // Live road matches saved geometry & design parameters (Find, no duplicate)
    Modified,   // Live road matches identity/alignment but differs in geometry/crown/bank/widths/falls
    WrongSite,  // Belongs to a different site or incompatible terrain
};

struct LiveMatch {
    LiveStatus status = LiveStatus::Missing;
    int area = -1;
    uint32_t elementId = 0;
    size_t featureIndex = SIZE_MAX;
    std::string label;
};

namespace detail {

inline bool SameNativeGeometry(const stake::Feature& saved, const bank::RoadWidths& savedWidths,
                               const stake::Feature& live, const bank::RoadWidths& liveWidths) {
    if (saved.pts.size() != live.pts.size() || saved.closed != live.closed) return false;
    if (saved.crown > 0 || !saved.falls.empty()) return false; // Game stakes cannot carry crown/crossfall
    if (!saved.tapers.empty()) return false; // nor a chosen width taper
    const size_t n = saved.pts.size();
    const double sw = bank::LegWidth(savedWidths, saved.area, 0, 0, 0.0);
    const double lw = bank::RoadDefaultWidth(liveWidths, live, 0.0);
    if (std::fabs(sw - lw) > 0.01) return false;
    auto checkOrder = [&](bool rev) {
        for (size_t i = 0; i < n; ++i) {
            const auto& a = saved.pts[i];
            const auto& b = live.pts[rev ? (n - 1 - i) : i];
            if (std::hypot(double(float(a.x)) - b.x, double(float(a.z)) - b.z) > 0.02) return false;
            if (std::fabs(dtools::NativeMark(a.y) - dtools::NativeMark(b.y)) > 0.001) return false;
            if (std::fabs(a.r - b.r) > 0.01) return false;
            if ((a.b < 0) != (b.b < 0) || (a.b >= 0 && std::fabs(a.b - b.b) > 0.01)) return false;
            if ((a.grade < 0) != (b.grade < 0) || (a.grade >= 0 && std::fabs(a.grade - b.grade) > 0.01)) return false;
            if ((a.gradeRadius < 0) != (b.gradeRadius < 0) || (a.gradeRadius >= 0 && std::fabs(a.gradeRadius - b.gradeRadius) > 0.01)) return false;
        }
        const size_t legs = saved.closed ? n : n - 1;
        for (size_t i = 0; i < legs; ++i) {
            const size_t j = (i + 1) % n;
            const auto a = saved.pts[i].id, b = saved.pts[j].id;
            const size_t li = rev ? (n - 1 - i) : i;
            const size_t lj = rev ? (n - 1 - j) : j;
            const auto la = live.pts[li].id, lb = live.pts[lj].id;
            const auto ws = bank::LegSides(savedWidths, saved.area, a, b, 0.0);
            const auto wl = (la && lb) ? bank::LegSides(liveWidths, live.area, la, lb, 0.0) : bank::Width{};
            if (std::fabs(ws.total - wl.total) > 0.01 || std::fabs(ws.shift - wl.shift) > 0.01) return false;
        }
        return true;
    };
    return checkOrder(false) || (!saved.closed && checkOrder(true));
}

} // namespace detail

// Match a SavedRoad against an active S&D points project.
inline LiveMatch MatchLiveProject(const SavedRoad& entry, const independent::Project& project,
                                  const std::string& currentSite) {
    LiveMatch m;
    if (!currentSite.empty() && entry.originSite != currentSite) {
        m.status = LiveStatus::WrongSite;
        return m;
    }
    independent::Project decoded;
    std::string err;
    if (!DecodeRoad(entry, decoded, err)) return m;
    const auto& savedFeat = decoded.features.front();

    auto featureRamps = [&](int area) {
        std::vector<stretches::Stretch> out;
        for (const auto& r : project.ramps) if (r.area == area) out.push_back(r);
        return out;
    };

    // 1. Exact geometry match anywhere in the project (even after restore into a new slot/ID).
    for (size_t i = 0; i < project.features.size(); ++i) {
        const auto& f = project.features[i];
        if (f.pad || f.shapedPad) continue;
        if (GeometryHash(f, project.widths, featureRamps(f.area)) == entry.geometryHash) {
            m.status = LiveStatus::Exact;
            m.area = f.area;
            m.elementId = f.elementId;
            m.featureIndex = i;
            m.label = f.Code();
            return m;
        }
    }
    // Element IDs restart in each project and save names can be reused.
    // Only an actual alignment match can identify a modified live road.
    for (size_t i = 0; i < project.features.size(); ++i) {
        const auto& f = project.features[i];
        if (f.pad || f.shapedPad) continue;
        if (detail::SamePlanAlignment(savedFeat, f, 0.05)) {
            m.status = LiveStatus::Modified;
            m.area = f.area;
            m.elementId = f.elementId;
            m.featureIndex = i;
            m.label = f.Code();
            return m;
        }
    }
    return m;
}

// Match a SavedRoad against live Game stakes.
inline LiveMatch MatchLiveNative(const SavedRoad& entry, const stake::Design& liveDesign,
                                 const bank::RoadWidths& nativeWidths, const std::string& currentSite) {
    LiveMatch m;
    if (!currentSite.empty() && entry.originSite != currentSite) {
        m.status = LiveStatus::WrongSite;
        return m;
    }
    independent::Project decoded;
    std::string err;
    if (!DecodeRoad(entry, decoded, err)) return m;
    const auto& savedFeat = decoded.features.front();

    for (size_t i = 0; i < liveDesign.f.size(); ++i) {
        const auto& f = liveDesign.f[i];
        if (f.pad || f.unlinked || f.area < 0 || f.area >= 8) continue;
        if (detail::SameNativeGeometry(savedFeat, decoded.widths, f, nativeWidths)) {
            m.status = LiveStatus::Exact;
            m.area = f.area;
            m.featureIndex = i;
            m.label = stake::kStickCol[f.area];
            return m;
        }
    }
    for (size_t i = 0; i < liveDesign.f.size(); ++i) {
        const auto& f = liveDesign.f[i];
        if (f.pad || f.unlinked || f.area < 0 || f.area >= 8) continue;
        if (detail::SamePlanAlignment(savedFeat, f, 0.05)) {
            m.status = LiveStatus::Modified;
            m.area = f.area;
            m.featureIndex = i;
            m.label = stake::kStickCol[f.area];
            return m;
        }
    }
    return m;
}

// ------------------------------------------------------------------ confirmation digest & restore planning

inline uint64_t ProjectStateDigest(const independent::Project& project) {
    uint64_t h = 14695981039346656037ull;
    const auto bytes = independent::Encode(project);
    detail::HashBytes(h, bytes.data(), bytes.size());
    return h;
}

struct ProjectRestorePlan {
    uint64_t entryId = 0;
    bool fromRecent = false;
    uint64_t entryHash = 0;
    uint64_t projectDigest = 0;
    std::string siteSlug;
    int targetSlot = -1;
    std::string roadName;
    size_t pointCount = 0;
    std::string encodedSingleRoad;
    std::vector<std::string> notes;
    int terrainVerdict = 0; // 0 = unsure, 1 = same, -1 = other
};

// Preview restoring ONE saved road into an S&D points project. Never mutates `project`.
template <class GroundFn>
inline bool PlanProjectRestore(const SavedRoad& entry, bool fromRecent,
                               const independent::Project& project,
                               const std::string& currentSite,
                               const stake::ShareMap& currentMap,
                               GroundFn&& ground,
                               bool canEdit, bool allowDuplicate,
                               ProjectRestorePlan& plan, std::string& error) {
    plan = {};
    error.clear();
    if (!canEdit) {
        error = "Switch to Edit mode in solo S&D points to restore a saved road.";
        return false;
    }
    if (!ValidSiteSlug(currentSite)) {
        error = "Waiting for the game to identify the site.";
        return false;
    }
    if (entry.originSite != currentSite) {
        error = "This saved road belongs to another site.";
        return false;
    }
    const auto fit = CheckTerrain(entry, currentMap, std::forward<GroundFn>(ground));
    if (fit.verdict == stake::Fit::kOther) {
        error = "This saved road does not match the current site terrain.";
        return false;
    }
    const auto match = MatchLiveProject(entry, project, currentSite);
    if (match.status == LiveStatus::Exact) {
        error = "This road is already live (" + match.label + "). Use Find instead of creating a duplicate.";
        return false;
    }
    if (match.status == LiveStatus::Modified && !allowDuplicate) {
        error = "A modified version of this road is live (" + match.label + "). Use Find, Update saved, or Restore copy.";
        return false;
    }
    independent::Project single;
    if (!DecodeRoad(entry, single, error)) return false;
    auto& feat = single.features.front();
    ClearRoughStage(feat);
    feat.name = entry.name;

    const int freeSlot = independent::FirstFreeSlot(project);
    if (freeSlot < 0) {
        error = "No free S&D display slot is available.";
        return false;
    }
    feat.area = freeSlot;
    // Re-key widths from slot 0 to freeSlot so AppendProject places it directly in freeSlot.
    bank::RoadWidths rekeyed;
    for (const auto& [k, w] : single.widths) {
        auto [slot, a, b] = k;
        rekeyed[bank::RoadWidthKey(freeSlot, a, b)] = w;
    }
    single.widths.swap(rekeyed);
    for (auto& ramp : single.ramps) ramp.area = freeSlot;
    independent::RefreshRamps(single);

    // Dry-run AppendProject on a copy to guarantee validation passes before previewing.
    independent::Project candidate = project;
    if (!independent::AppendProject(candidate, single, error)) return false;

    const std::string encoded = independent::Encode(single);
    if (encoded.empty()) { error = "Could not prepare saved road for restore."; return false; }

    plan.entryId = entry.id;
    plan.fromRecent = fromRecent;
    plan.entryHash = entry.geometryHash;
    plan.projectDigest = ProjectStateDigest(project);
    plan.siteSlug = currentSite;
    plan.targetSlot = freeSlot;
    plan.roadName = entry.name;
    plan.pointCount = feat.pts.size();
    plan.encodedSingleRoad = encoded;
    plan.terrainVerdict = fit.verdict == stake::Fit::kSame ? 1 : 0;
    if (fit.verdict == stake::Fit::kUnsure) plan.notes.push_back("Terrain match uncertain. Check this road against current ground.");
    if (entry.hadJunctions)
        plan.notes.push_back("Fitted junctions were detached when saved; restored as an independent road.");
    if (match.status == LiveStatus::Modified)
        plan.notes.push_back("Restores as a separate copy; " + match.label + " stays unchanged.");
    return true;
}

// Revalidate a previewed S&D points restore before committing through independent::Editor.
inline bool RevalidateProjectRestore(const ProjectRestorePlan& plan, const Shelf& shelf,
                                     const independent::Project& project,
                                     const std::string& currentSite, std::string& error) {
    error.clear();
    if (plan.siteSlug != currentSite) {
        error = "Restore cancelled: the site changed. Preview again.";
        return false;
    }
    const SavedRoad* entry = plan.fromRecent ? FindRecentById(shelf, plan.entryId)
                                             : FindSavedById(shelf, plan.entryId);
    if (!entry || entry->name != plan.roadName || entry->geometryHash != plan.entryHash) {
        error = "Restore cancelled: the saved road changed. Preview again.";
        return false;
    }
    if (ProjectStateDigest(project) != plan.projectDigest) {
        error = "Restore cancelled: the S&D project changed since preview. Review again.";
        return false;
    }
    if (independent::FirstFreeSlot(project) != plan.targetSlot) {
        error = "Restore cancelled: display slots changed. Preview again.";
        return false;
    }
    return true;
}

// Per-leg width instruction indexed by planted stick order (0..N-1) so Game stakes
// restores can re-apply custom road and leg widths after planting completes.
struct NativeLegWidth {
    size_t fromIdx = 0;
    size_t toIdx = 0;
    bank::Width sides;
};

struct NativeRestorePlan {
    uint64_t entryId = 0;
    bool fromRecent = false;
    uint64_t entryHash = 0;
    std::string siteSlug;
    std::string saveSlug;
    int colour = -1;
    std::string roadName;
    size_t pointCount = 0;
    stake::Share share;
    double roadDefaultWidth = 0;
    std::vector<NativeLegWidth> legWidths;
    std::vector<std::string> notes;
    int terrainVerdict = 0; // 0 = unsure, 1 = same, -1 = other
    double terrainMedian = std::numeric_limits<double>::quiet_NaN();
};

// Choose the safest empty, unlocked, permitted Game stakes colour without ever
// touching an occupied colour.
inline int PickEmptyNativeColour(int preferred, unsigned occupiedMask,
                                 unsigned lockedMask, unsigned allowedMask) {
    auto ok = [&](int c) {
        if (c < 0 || c >= 8) return false;
        const unsigned bit = 1u << c;
        return !(occupiedMask & bit) && !(lockedMask & bit) && (allowedMask & bit);
    };
    if (ok(preferred)) return preferred;
    for (int c = 0; c < 8; ++c) if (ok(c)) return c;
    return -1;
}

// Preview restoring ONE saved road into an EMPTY, UNLOCKED, PERMITTED Game stakes colour.
// Never replaces an occupied colour and enforces all native stake limits (256 sticks,
// native coordinate range, 0.5 m spacing vs fixed sticks and self, and permissions).
template <class GroundFn>
inline bool PlanNativeRestore(const SavedRoad& entry, bool fromRecent,
                              const std::string& currentSite, const std::string& currentSave,
                              const stake::ShareMap& currentMap, GroundFn&& ground,
                              int requestedColour, unsigned occupiedMask, unsigned lockedMask,
                              unsigned allowedMask, const std::vector<gap::Pt>& fixedSticks,
                              double minGap, bool canEdit, bool isGuest,
                              NativeRestorePlan& plan, std::string& error) {
    plan = {};
    error.clear();
    if (isGuest) { error = "Guest restores to Game stakes are not permitted."; return false; }
    if (!canEdit) {
        error = "Switch to Edit mode to restore a saved road to Game stakes.";
        return false;
    }
    if (!ValidSiteSlug(currentSite)) {
        error = "Waiting for the game to identify the site.";
        return false;
    }
    if (entry.originSite != currentSite) {
        error = "This saved road belongs to another site.";
        return false;
    }
    const auto fit = CheckTerrain(entry, currentMap, std::forward<GroundFn>(ground));
    if (fit.verdict == stake::Fit::kOther) {
        error = "This saved road does not match the current site terrain.";
        return false;
    }

    int colour = requestedColour;
    if (colour >= 0) {
        if (colour >= 8) { error = "Choose a valid game colour."; return false; }
        const unsigned bit = 1u << colour;
        if (occupiedMask & bit) {
            error = std::string(stake::kStickCol[colour]) +
                    " already has sticks. Choose an empty colour so existing work is not replaced.";
            return false;
        }
        if (lockedMask & bit) {
            error = std::string(stake::kStickCol[colour]) +
                    " is locked. Unlock it or choose another empty colour.";
            return false;
        }
        if (!(allowedMask & bit)) {
            error = std::string(stake::kStickCol[colour]) +
                    " is not permitted by the host's group owner rules.";
            return false;
        }
    } else {
        colour = PickEmptyNativeColour(entry.originArea, occupiedMask, lockedMask, allowedMask);
        if (colour < 0) {
            error = isGuest
                ? "No empty, unlocked colour permitted by the host is available."
                : "No empty unlocked game colour is available. Clear or unlock a colour first.";
            return false;
        }
    }

    independent::Project single;
    if (!DecodeRoad(entry, single, error)) return false;
    const auto& f = single.features.front();

    if (f.crown > 0 || !f.falls.empty()) {
        error = "Game stakes cannot store crown or crossfall. Restore to S&D points and bake a roadway to a game pad.";
        return false;
    }
    stake_convert::Plan converted;
    if (!stake_convert::ToNative(single, {{f.elementId, colour}}, lockedMask, fixedSticks, minGap,
                                 converted, error)) {
        return false;
    }

    plan.entryId = entry.id;
    plan.fromRecent = fromRecent;
    plan.entryHash = entry.geometryHash;
    plan.siteSlug = currentSite;
    plan.saveSlug = currentSave;
    plan.colour = colour;
    plan.roadName = entry.name;
    plan.pointCount = converted.points;
    plan.share = std::move(converted.share);
    plan.terrainVerdict = fit.verdict == stake::Fit::kSame ? 1 : 0;
    plan.terrainMedian = fit.median;

    // Extract road default width and per-leg widths by stick index for post-plant restoration.
    plan.roadDefaultWidth = bank::LegWidth(single.widths, f.area, 0, 0, 0.0);
    const size_t n = f.pts.size();
    const size_t legs = f.closed ? n : n - 1;
    for (size_t i = 0; i < legs; ++i) {
        const size_t j = (i + 1) % n;
        const uint32_t a = f.pts[i].id, b = f.pts[j].id;
        if (!single.widths.contains(bank::RoadWidthKey(f.area, a, b))) continue;
        plan.legWidths.push_back({i, j, bank::LegSides(single.widths, f.area, a, b, 0.0)});
    }

    // Explicit, transparent lossy-conversion notes shown before confirmation.
    plan.notes = std::move(converted.notes);
    plan.notes.push_back("Game stakes use 2 cm elevation steps.");
    if (fit.verdict == stake::Fit::kUnsure) plan.notes.push_back("Terrain match uncertain. Check this road against current ground.");
    if (entry.hadJunctions)
        plan.notes.push_back("Fitted junctions were detached when saved.");
    if (plan.roadDefaultWidth > 0 || !plan.legWidths.empty())
        plan.notes.push_back("Custom road widths are restored per save after planting.");
    if (!f.tapers.empty())
        plan.notes.push_back("Width tapers stay in S&D. Game stakes use the usual 2 m ease.");
    return true;
}

// Revalidate a previewed Game stakes restore right before planting.
inline bool RevalidateNativeRestore(const NativeRestorePlan& plan, const Shelf& shelf,
                                    const std::string& currentSite, const std::string& currentSave,
                                    unsigned occupiedMask, unsigned lockedMask, unsigned allowedMask,
                                    const std::vector<gap::Pt>& fixedSticks, double minGap,
                                    bool canEdit, std::string& error) {
    error.clear();
    if (!canEdit) {
        error = "Restore cancelled: editing is no longer available.";
        return false;
    }
    if (plan.siteSlug != currentSite || plan.saveSlug != currentSave) {
        error = "Restore cancelled: the site or save changed. Preview again.";
        return false;
    }
    if (plan.colour < 0 || plan.colour >= 8) {
        error = "Restore cancelled: invalid destination colour.";
        return false;
    }
    const unsigned bit = 1u << plan.colour;
    if (occupiedMask & bit) {
        error = std::string("Restore cancelled: ") + stake::kStickCol[plan.colour] +
                " is no longer empty. Preview again.";
        return false;
    }
    if (lockedMask & bit) {
        error = std::string("Restore cancelled: ") + stake::kStickCol[plan.colour] +
                " is locked. Preview again.";
        return false;
    }
    if (!(allowedMask & bit)) {
        error = std::string("Restore cancelled: ") + stake::kStickCol[plan.colour] +
                " is no longer permitted by the host.";
        return false;
    }
    const SavedRoad* entry = plan.fromRecent ? FindRecentById(shelf, plan.entryId)
                                             : FindSavedById(shelf, plan.entryId);
    if (!entry || entry->name != plan.roadName || entry->geometryHash != plan.entryHash) {
        error = "Restore cancelled: the saved road changed. Preview again.";
        return false;
    }
    independent::Project single;
    if (!DecodeRoad(*entry, single, error)) return false;
    stake_convert::Plan recheck;
    if (!stake_convert::ToNative(single, {{single.features.front().elementId, plan.colour}},
                                 lockedMask, fixedSticks, minGap, recheck, error)) {
        error = "Restore cancelled: " + error;
        return false;
    }
    if (recheck.points != plan.pointCount || recheck.share.sticks.size() != plan.share.sticks.size()) {
        error = "Restore cancelled: the restore plan changed. Preview again.";
        return false;
    }
    return true;
}

// Helper for EndImport: apply saved road widths onto newly planted Game stakes stick IDs.
// Returns the number of width records applied (caller persists via SaveBank() if > 0).
inline size_t ApplyRestoredNativeWidths(bank::RoadWidths& target, int colour,
                                        const std::vector<uint32_t>& plantedIds,
                                        const NativeRestorePlan& plan) {
    if (colour < 0 || colour >= 8 || plantedIds.empty()) return 0;
    size_t applied = 0;
    if (plan.roadDefaultWidth >= settings_spec::kMinRoadWidthM &&
        plan.roadDefaultWidth <= settings_spec::kMaxRoadWidthM) {
        for (uint32_t id : plantedIds) {
            if (!id) continue;
            target[bank::RoadWidthKey(colour, id, id)] = bank::Width{plan.roadDefaultWidth, 0.0};
            ++applied;
        }
    }
    for (const auto& lw : plan.legWidths) {
        if (lw.fromIdx >= plantedIds.size() || lw.toIdx >= plantedIds.size()) continue;
        const uint32_t a = plantedIds[lw.fromIdx], b = plantedIds[lw.toIdx];
        if (!a || !b || a == b) continue;
        bank::SetLegWidth(target, colour, a, b, lw.sides);
        ++applied;
    }
    return applied;
}

// ------------------------------------------------------------------ UI data structs (pure data, no ImGui)

struct SavedRoadRow {
    uint64_t id = 0;
    bool recent = false;
    std::string name;
    int64_t savedAt = 0;
    SourceKind source = SourceKind::Project;
    size_t points = 0;
    double lengthM = 0;
    double crownPct = 0;
    double maxBankPct = 0;
    bool closed = false;
    bool hasCustomWidths = false;
    bool hasLegFalls = false;
    bool hadJunctions = false;
    LiveMatch live;
    std::string otherSourceHint; // Non-empty when live in the inactive source (S&D vs Game stakes)
    std::string originSave;
};

struct SavedRoadPreview {
    bool active = false;
    bool ok = false;
    uint64_t entryId = 0;
    bool fromRecent = false;
    bool toProject = true;       // true = S&D points free slot, false = Game stakes empty unlocked colour
    int destinationColour = -1;  // 0..7 for Game stakes, or free slot for S&D points
    double confirmUntil = 0;     // ImGui time deadline (auto-cancels after 15 s)
    std::string summary;
    std::string error;
    std::vector<std::string> notes;
};

enum class RecoveryProblem { None, ShelfUnreadable, WriteFailed, StakesUnreadable };
struct RecoveryReport {
    size_t eligible = 0;
    size_t kept = 0;
    RecoveryProblem problem = RecoveryProblem::None;
    bool clearAllIncomplete = false;
};

struct SavedRoadsInput {
    bool siteKnown = false;
    std::string siteSlug;
    bool canSave = false;        // True when a valid editable road is selected in current source
    bool canRestore = false;     // True when Edit mode & authority allow restoring into current source
    bool isGuest = false;
    unsigned occupiedMask = 0;   // Game stakes: bit = colour currently has sticks
    unsigned lockedMask = 0;     // Game stakes: bit = colour is locked
    unsigned allowedMask = 0xFF; // Game stakes: bit = permitted (0xFF for solo/host, host rules for guest)
    std::string selectedRoadDefaultName;
    UpdateTarget update;
    std::vector<SavedRoadRow> saved;
    std::vector<SavedRoadRow> recent;
    RecoveryReport recovery;
    std::string loadError;       // Non-empty if saved_roads.sdshelf could not be read
    std::string notice;          // Last saved-roads action result / refusal
};

struct SavedRoadsUiState {
    bool open = false;
    bool showRecent = false;
    char saveName[design_names::kMaxBytes + 1] = {};
    UpdateTarget lastTarget;
    UpdateConfirmation update;
    std::string lastDefaultName;
    int restoreColour = -1;      // -1 = auto empty unlocked colour, 0..7 = explicit empty unlocked colour
    uint64_t removeArmId = 0;
    bool removeArmRecent = false;
    double removeArmUntil = 0;
    SavedRoadPreview preview;

    void CancelPreview() {
        update = {};
        preview = {};
    }
    void Reset() {
        open = false;
        showRecent = false;
        saveName[0] = 0;
        lastTarget = {};
        update = {};
        lastDefaultName.clear();
        restoreColour = -1;
        removeArmId = 0;
        removeArmRecent = false;
        removeArmUntil = 0;
        preview = {};
    }
};

} // namespace saved_roads
