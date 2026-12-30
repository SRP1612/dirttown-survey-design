// Beta seat observations are for display only. No ownership or control decisions.
#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace driver_seats {
inline constexpr int slots = 8;
struct Machine {
    uint32_t index = UINT32_MAX;
    uint64_t model = 0;
    bool Valid() const { return index < 4096 && model; }
    bool operator==(const Machine&) const = default;
};
// Both the site index and the full machine ID must match. Never compare
// process addresses, shortened map labels or the nearest position.
inline Machine Identify(uint32_t index, std::string_view id) {
    if (id.empty() || id.size()>200 || index>=4096) return {};
    uint64_t h=14695981039346656037ull;
    for (unsigned char c : id) { h ^= c; h *= 1099511628211ull; }
    return {index,h};
}
struct Report {
    uint64_t site = 0;
    int player = -1;
    Machine machine;
};
struct Roster {
    std::array<Machine,slots> seats{};
    std::array<unsigned,slots> claims{};
    void Add(const Report& r) {
        if (r.player < 0 || r.player >= slots) return;
        ++claims[r.player];
        seats[r.player]=r.machine;
    }
    int Driver(Machine m) const {
        if (!m.Valid()) return -1;
        int match=-1;
        for (int i=0; i<slots; ++i) {
            if (claims[i]>1) return -1; // disputed player numbers make the roster ambiguous
            if (seats[i].index!=m.index) continue;
            if (match>=0 || seats[i]!=m) return -1;
            match=i;
        }
        return match;
    }
    bool operator==(const Roster&) const = default;
};
} // namespace driver_seats
