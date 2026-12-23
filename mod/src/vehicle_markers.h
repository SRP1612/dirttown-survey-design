// Live map symbols. No game pointers or input handling. The seated glyph is a
// location and direction indicator, never a scaled clearance measurement.
#pragma once
#include <cmath>
#include <vector>

namespace vehicle_markers {
struct Point { double x, z; };
struct Snapshot {
    std::vector<Point> others;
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
    Point points[limit];
    int count = 0;

    bool Add(double x, double y, float scale) {
        if (count == limit) return false;
        const double gap = 11 * scale;
        for (int i = 0; i < count; ++i)
            if (std::abs(x - points[i].x) < gap && std::abs(y - points[i].z) < gap) return false;
        points[count++] = {x,y};
        return true;
    }
};
} // namespace vehicle_markers
