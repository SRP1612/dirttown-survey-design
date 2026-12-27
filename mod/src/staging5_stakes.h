// Staging5, Steam 27700264. Contract for *copied* survey data only.
// No game layout, pointer reads, subscriptions, edits or inferred save identity.
// SDK v5 provides no producer. Do not stamp an unverified array with the current site.
#pragma once
#include "staging5.h"
#include "stakeout.h"
#include <array>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace staging5::stakes {
// One observer per session. Require independent load and sample serials, including
// same-address reloads. Save is a full identity, never a basename or display slug.
struct Stamp {
    std::string game;
    uintptr_t site = 0; // opaque ML_FRAME argument, never dereferenced
    std::string map, save;
    uint64_t load = 0, sample = 0;
    bool operator==(const Stamp&) const = default;
};

struct Area {
    Stamp origin;
    unsigned colour = 8, mode = 2;
    uint32_t next = 0, count = 0;
    std::vector<stake::Stick> points;
};
using Snapshot = std::array<Area, 8>;

class Reader {
    Stamp last;
    bool requireLoad = false;
public:
    // before/after are independent of the provider's per-colour origin.
    // Publish a complete owned copy or nothing. Never cache even one previous area.
    std::optional<Snapshot> Read(const Stamp& before, std::span<const Area> areas, const Stamp& after) {
        if (!before.site || before.game != staging5::id || before.map.empty() || before.map == "site" ||
            before.map == "start" || before.save.empty() || before.save == "~unsaved" ||
            !before.load || !before.sample) {
            requireLoad = true;
            return {};
        }
        if (before.load < last.load || before.sample <= last.sample) return {};
        if (before.load == last.load &&
            (requireLoad || before.site != last.site || before.map != last.map || before.save != last.save)) {
            requireLoad = true;
            return {};
        }
        last = before; // consume this observation even if its data is missing or torn
        requireLoad = before != after;
        if (requireLoad || areas.size() != 8) return {};
        for (size_t i = 0; i < areas.size(); ++i) {
            const Area& a = areas[i];
            if (a.origin != before || a.colour != i || a.mode > 1 || !a.next || a.next > 1000000 ||
                a.count > 4096 || a.points.size() != a.count) return {};
            std::set<uint32_t> ids;
            for (const auto& p : a.points)
                if (!p.id || !stake::StickOk(p, a.next) || !ids.insert(p.id).second) return {};
        }
        Snapshot result;
        std::copy(areas.begin(), areas.end(), result.begin());
        return result;
    }
};
} // namespace staging5::stakes
