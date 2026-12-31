#pragma once

// Local, ordered ground shots in game coordinates. Only the view converts units.
namespace macsurvey {
inline constexpr int maxPoints = 128;
struct Point { double x, z, ground; char name[64]{}; };
struct Project {
    Point points[maxPoints]{};
    int count = 0;
    bool closed = false;
    bool hasDesign = false;
    double design = 0;
    double eastGrade = 0, northGrade = 0; // signed percent rise, anchored at P1
    bool road = false;
    double roadWidth = 0;
    char featureName[128]{};
};
inline double designAt(const Project& p, double x, double z) {
    if (!p.count) return p.design;
    return p.design + ((x - p.points[0].x) * p.eastGrade +
                       (p.points[0].z - z) * p.northGrade) / 100.;
}
}
