#pragma once

// Local, ordered ground shots in game coordinates. Only the view converts units.
namespace macsurvey {
inline constexpr int maxPoints = 128;
struct Point { double x, z, ground; };
struct Project {
    Point points[maxPoints]{};
    int count = 0;
    bool closed = false;
    bool hasDesign = false;
    double design = 0;
};
}
