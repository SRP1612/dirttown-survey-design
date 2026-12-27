// road_section.h - a road cut across at one station: the survey line, both edges and the drawn surface between them.
// Read from the same bank::Surface that the ribbon, cut / fill, tracking and bakes use, so a one-sided width, a crown
// and a bend's transition show as they are. Nothing is stored or edited here.
// Sides are the player's, looking ahead from the road's first point (bank::SeenSides). bank.h's "left" is the other one.
// Pure maths: no game calls. Tested by tests/road_section_test.cpp.
#pragma once
#include "bank.h"

namespace road_section {

struct Side {
    double width = 0;             // from the survey line to this edge, m
    double rise = 0;              // the edge's height above the survey line, m (negative: it falls)
    bank::Edge edge;
    double Degrees() const { return width > 0 ? bank::PctToDeg(100 * rise / width) : 0; }
};
struct Point { double across = 0, y = 0; };   // metres to the right of the survey line, design height
struct Section {
    double station = 0;
    bank::Edge line;              // on the survey line
    Side left, right;
    std::vector<Point> top;       // the surface from the left edge to the right one, with a point on the survey line
};
// the fitted surface of a road joined to a pad or another road, which is not straight between its edges
using Height = std::function<bool(double x, double z, double* y)>;

// a station on the road itself: round a loop, else between its ends (a junction's tangents run on past them)
inline double OnRoad(const bank::Surface& s, double station) {
    if (s.closed && s.total > 0) {
        station = std::fmod(station, s.total);
        return station < 0 ? station + s.total : station;
    }
    return std::clamp(station, s.roadStart, std::max(s.roadStart, s.roadEnd > 0 ? s.roadEnd : s.total));
}

// width: the road's full width where the surface has none of its own (bank::WidthAt)
inline bool Cut(const bank::Surface& s, double station, double width, Section* out, const Height& joined = nullptr) {
    double x, z, y, tx, tz;
    if (!out || !std::isfinite(station)) return false;
    station = OnRoad(s, station);
    const bank::Width sides = bank::SidesAt(s, station, width);
    if (!(sides.total > 0) || !bank::At(s, station, &x, &z, &y, &tx, &tz)) return false;
    const bank::Lanes lanes = bank::LanesAt(s, station);
    auto at = [&](double across) {
        bank::Edge e{x - tz * across, z + tx * across, y + lanes.On(across) * across};
        double h;
        if (joined && joined(e.x, e.z, &h) && std::isfinite(h)) e.y = h;
        return e;
    };
    Section cut;
    cut.station = station;
    cut.line = at(0);
    if (!std::isfinite(cut.line.y)) return false;
    cut.left.width = sides.Right(); cut.right.width = sides.Left();
    cut.left.edge = at(-cut.left.width); cut.right.edge = at(cut.right.width);
    for (Side* side : {&cut.left, &cut.right}) side->rise = side->edge.y - cut.line.y;
    // Each lane is straight. Only a fitted surface needs more points.
    const int steps = joined ? 8 : 1;
    cut.top.reserve(size_t(2 * steps + 1));
    cut.top.push_back({-cut.left.width, cut.left.edge.y});
    for (int i = steps - 1; i > 0; --i) { const double a = -cut.left.width * i / steps; cut.top.push_back({a, at(a).y}); }
    cut.top.push_back({0, cut.line.y});
    for (int i = 1; i < steps; ++i) { const double a = cut.right.width * i / steps; cut.top.push_back({a, at(a).y}); }
    cut.top.push_back({cut.right.width, cut.right.edge.y});
    *out = std::move(cut);
    return true;
}

}  // namespace road_section
