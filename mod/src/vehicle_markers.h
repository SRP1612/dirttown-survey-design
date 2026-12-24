// Live map symbols. No game pointers or input handling. The seated glyph is a
// location and direction indicator, never a scaled clearance measurement.
#pragma once
#include <cmath>
#include <cstdio>
#include <string_view>
#include <vector>

namespace vehicle_markers {
struct Point { double x, z; };

// What to call a machine. The site's list also holds buckets, pipes and hook
// bodies, which are not machines. Stock IDs are from F8 dumps and data.pack.
enum class Kind : unsigned char {
    Haul, Dump, Loader, Excavator, Pickup, Dozer, Grader, Compactor, Bike, Trailer, Station, Crusher, Screener, Feeder,
    Named,      // a mod's machine: its own ID is the only name known for it
    Unknown,    // no readable ID
    Tool,       // a stock attachment or load, never drawn
};
struct Machine {
    double x = 0, z = 0;
    Kind kind = Kind::Unknown;
    char name[28] = "";     // Named only: the ID with spaces, shortened to fit a label
};

inline Kind Stock(std::string_view id) {
    static constexpr struct { std::string_view id; Kind kind; } stock[] = {
        {"hauler",Kind::Haul}, {"hooklift",Kind::Dump}, {"large_loader",Kind::Loader}, {"medium_loader",Kind::Loader},
        {"excavator",Kind::Excavator}, {"truck",Kind::Pickup}, {"dozer",Kind::Dozer}, {"grader",Kind::Grader},
        {"compactor",Kind::Compactor}, {"dirtbike",Kind::Bike}, {"trailer",Kind::Trailer}, {"bale_trailer",Kind::Trailer},
        {"forward_station",Kind::Station}, {"wheeled_crusher",Kind::Crusher}, {"screener",Kind::Screener}, {"feeder",Kind::Feeder},
        {"truck_forward_station",Kind::Tool}, {"hooklift_tipper",Kind::Tool}, {"breaker",Kind::Tool}, {"rock_claw",Kind::Tool},
        {"forks",Kind::Tool}, {"pipe",Kind::Tool}, {"pipe_small",Kind::Tool}, {"excavator_bucket",Kind::Tool},
        {"planing_bucket",Kind::Tool}, {"rock_bucket",Kind::Tool}, {"large_loader_bucket",Kind::Tool}, {"medium_loader_bucket",Kind::Tool}};
    for (const auto& s : stock) if (id == s.id) return s.kind;
    // A second machine's own bucket carries the number inside: "large_loader_2_bucket".
    for (std::string_view tail : {"_own_bucket", "_bucket"}) if (id.ends_with(tail)) {
        id.remove_suffix(tail.size());
        const auto last = id.find_last_not_of("0123456789");
        if (last != id.npos && last + 1 < id.size() && id[last] == '_') id = id.substr(0,last);
        for (const auto& s : stock) if (id == s.id && s.kind < Kind::Named) return Kind::Tool;
        break;
    }
    return Kind::Unknown;
}

// "dozer_2" and "delivered_dozer" are both a dozer. Only a stock ID loses its
// number, because "x_797" may be a model rather than the 797th x.
inline void Identify(std::string_view id, Machine& m) {
    m.kind = Kind::Unknown; m.name[0] = 0;
    if (id.starts_with("delivered_")) id.remove_prefix(10);
    if (id.empty()) return;
    m.kind = Stock(id);
    if (m.kind != Kind::Unknown) return;
    const auto last = id.find_last_not_of("0123456789");
    if (last != id.npos && last + 1 < id.size() && id[last] == '_') m.kind = Stock(id.substr(0,last));
    if (m.kind != Kind::Unknown) return;
    bool letter = false;
    for (const char c : id) {
        const bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        letter |= alpha;
        if (!alpha && !(c >= '0' && c <= '9') && c != '_' && c != '-' && c != '.' && c != ' ') return;
    }
    if (!letter) return;
    constexpr size_t room = sizeof m.name - 1;
    if (id.size() <= room) snprintf(m.name,sizeof m.name,"%.*s",int(id.size()),id.data());
    else snprintf(m.name,sizeof m.name,"%.*s...",int(room-3),id.data());
    for (char* c = m.name; *c; ++c) if (*c == '_') *c = ' ';
    m.kind = Kind::Named;
}

struct Snapshot {
    std::vector<Machine> others;
    bool seated = false, directed = false;
    float fx = 0, fz = 0;

    // The vehicle's local +Z in plan, independent of chase camera and travel.
    bool Direction(const float q[4]) {
        const float norm = q[0]*q[0] + q[1]*q[1] + q[2]*q[2] + q[3]*q[3];
        if (!(std::abs(norm - 1) < .01f)) return false;
        const float x = 2*(q[0]*q[2] + q[3]*q[1]), z = norm - 2*(q[0]*q[0] + q[1]*q[1]);
        const float length = std::hypot(x,z);
        if (!(length > .01f)) return false;
        fx = x / length; fz = z / length;
        return true;
    }
};

// Coalesce at screen scale. Panning and zooming never change the site data.
struct Visible {
    static constexpr int limit = 96;
    static constexpr float gap = 23;                 // a symbol and its halo, in paper units
    struct Mark { double x, y; const Machine* machine; int more; };   // more: others merged into this symbol
    Mark marks[limit];
    int count = 0;

    bool Add(double x, double y, float scale, const Machine* machine = nullptr) {
        for (int i = 0; i < count; ++i)
            if (std::abs(x-marks[i].x) < gap*scale && std::abs(y-marks[i].y) < gap*scale) { ++marks[i].more; return false; }
        if (count == limit) return false;
        marks[count++] = {x,y,machine,0};
        return true;
    }
};
} // namespace vehicle_markers
